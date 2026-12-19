/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_touch.cpp Turns touch screen gestures into the mouse input the game understands.
 *
 * The video driver feeds finger events in; this translates them (see the round 1 design, section 6):
 *  - a tap clicks when the finger lifts, so sliding off or starting a drag cancels it;
 *  - a one-finger drag presses where the finger went down and follows it (panning the map, or dragging
 *    a construction); over a list it scrolls the list instead;
 *  - a long press shows the tooltip of the button under the finger, or the land information of the tile;
 *  - two fingers pan the map and zoom it in steps when pinched; a two-finger tap zooms out.
 * The mouse pointer leaves the window when the last finger lifts, so nothing "hovers" after a tap.
 */

#include "stdafx.h"
#include "mobile_touch.h"
#include "mobile_gui.h"
#include "settings_type.h"
#include "mobile_build.h"
#include "gfx_func.h"
#include "gui.h"
#include "window_gui.h"
#include "window_func.h"
#include "viewport_func.h"
#include "tilehighlight_func.h"
#include "zoom_func.h"
#include "strings_func.h"
#include "tile_map.h"
#include "blitter/factory.hpp"
#include "core/backup_type.hpp"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "openttd.h"

#include "widgets/smallmap_widget.h"
#include "widgets/mobile_widget.h"

#include "table/strings.h"

#ifdef __ANDROID__
#	include "os/android/android_bridge.h"
#endif

#include <deque>

#include "safeguards.h"

/** Constants from the design, in GUI pixels at 1x and milliseconds. */
static constexpr int TOUCH_SLOP = 6; ///< Movement below this is still a tap.
static constexpr std::chrono::milliseconds LONG_PRESS_TIME{450}; ///< Holding still this long is a long press.
static constexpr std::chrono::milliseconds TWO_FINGER_TAP_TIME{300}; ///< Two fingers down and up within this is a two-finger tap.
static constexpr float PINCH_STEP = 1.5f; ///< Finger distance ratio for one zoom step.

/** What the fingers are doing. */
enum class TouchMode : uint8_t {
	None, ///< No finger down.
	Pressed, ///< One finger down, not moved past the slop yet.
	Dragging, ///< One finger dragging with the (emulated) left button down.
	ListScroll, ///< One finger dragging over a scrollable list.
	MapPan, ///< One finger dragging over the minimap, which pans it.
	MainPan, ///< One finger dragging the main map while a construction tool is selected (gui.mobile_build_drag_pans).
	LongPress, ///< One finger held still; a tooltip or land information is shown.
	ItemDrag, ///< One finger held still on something a window picked up; moving drags it.
	Multi, ///< Two or more fingers: pan and zoom.
	Ignore, ///< The gesture was finished or cancelled; wait until all fingers lift.
};

/** A finger on the screen. */
struct Finger {
	Point pos; ///< Current position, in screen pixels.
};

static struct {
	TouchMode mode = TouchMode::None;
	std::map<int64_t, Finger> fingers; ///< The fingers down.
	Point start{}; ///< Where the gesture started.
	std::chrono::steady_clock::time_point start_time{}; ///< When the gesture started.
	bool long_press_checked = false; ///< The press was held long enough, but there was nothing to show for it.
	bool active = false; ///< The last input came from touch.

	/* List scrolling. */
	WindowClass list_cls = WindowClass::Invalid; ///< Window of the list.
	WindowNumber list_num{}; ///< Number of that window.
	WidgetID list_scrollbar = INVALID_WIDGET; ///< Scrollbar of the list.
	int list_start_pos = 0; ///< Scroll position when the drag started.
	int list_step = 1; ///< Pixels per row.
	WidgetID list_widget = INVALID_WIDGET; ///< The list itself (drawn shifted by #list_frac).
	int list_total = 0; ///< Pixels scrolled from the top of the list.
	int list_frac = 0; ///< Pixels into the top row: the list is drawn this much higher (smooth scrolling).
	int list_last_y = 0; ///< Finger position at the last move.
	std::chrono::steady_clock::time_point list_last_time{}; ///< Time of the last move.
	float list_velocity = 0; ///< Pixels per millisecond, the list moving down positive.
	bool list_flinging = false; ///< The finger lifted and the list glides on.

	/* Panning or zooming the minimap rather than the main map. */
	bool on_minimap = false; ///< The one- or two-finger gesture started on the minimap.
	Point last{}; ///< Finger position at the last minimap pan step.

	/* A window following a long press (#TouchMode::ItemDrag). */
	WindowClass drag_cls = WindowClass::Invalid; ///< The window.
	WindowNumber drag_num{}; ///< Its number.

	/* Two fingers. */
	Point mid{}; ///< Midpoint of the fingers.
	float baseline = 0; ///< Finger distance at the last zoom step.
	bool moved = false; ///< Whether the two-finger gesture panned or zoomed.
} _touch;

static Window *GetItemDragWindow();

/**
 * Did the last input come from the touch screen?
 * @return \c true when it did.
 */
bool IsTouchInputActive()
{
	return _touch.active;
}

/**
 * Is the press being handled a tap: a finger lifted without moving (the touch layer clicks on lift)? A drag presses
 * when it starts moving instead.
 * @return \c true during a tap's press; also \c true for a mouse click, which can't be told from a drag yet.
 */
bool IsTouchTapPress()
{
	return !_touch.active || _touch.mode == TouchMode::Pressed;
}

static void MoveCursor(Point pt)
{
	_cursor.in_window = true;
	_cursor.UpdateCursorPosition(pt.x, pt.y);
	HandleMouseEvents();
}

static void PressLeft(Point pt)
{
	MoveCursor(pt);
	_input_pressed.Set(ControlInput::Left);
	HandleMouseEvents();
}

static void ReleaseLeft(Point pt)
{
	_cursor.UpdateCursorPosition(pt.x, pt.y);
	_input_pressed.Reset(ControlInput::Left);
	_input_clicked.Reset(ControlInput::Left);
	HandleMouseEvents();
}

/** Nothing hovers after a touch: take the pointer out of the window and hide its sprite. */
static void LeaveWindow()
{
	_cursor.in_window = false;
	_cursor.dirty = true;
}

static int Distance(Point a, Point b)
{
	return std::max(abs(a.x - b.x), abs(a.y - b.y));
}

/**
 * Midpoint and spread of the fingers down.
 * @param[out] mid Their midpoint.
 * @return The distance between the first two.
 */
static float GetFingerSpread(Point &mid)
{
	auto it = _touch.fingers.begin();
	Point a = it->second.pos;
	Point b = std::next(it)->second.pos;
	mid = {(a.x + b.x) / 2, (a.y + b.y) / 2};
	float dx = a.x - b.x;
	float dy = a.y - b.y;
	return std::sqrt(dx * dx + dy * dy);
}

/**
 * Start a one-finger drag: scroll the list under the finger, or press the emulated left button where the drag started.
 * @param current Where the finger is now.
 */
/**
 * The minimap window, when a point is on its map.
 * @param pt The point.
 * @return The minimap window, or \c nullptr.
 */
static Window *GetMinimapAt(Point pt)
{
	Window *w = FindWindowFromPt(pt.x, pt.y);
	if (w == nullptr || w->window_class != WindowClass::SmallMap) return nullptr;
	const NWidgetCore *nw = w->nested_root->GetWidgetFromPos(pt.x - w->left, pt.y - w->top);
	return (nw != nullptr && nw->GetIndex() == WID_SM_MAP) ? w : nullptr;
}

/**
 * Pan the minimap by the movement of a finger: the map follows the finger.
 * @param from Previous finger position.
 * @param to New finger position.
 */
static void PanMinimap(Point from, Point to)
{
	Window *w = FindWindowById(WindowClass::SmallMap, 0);
	if (w == nullptr || (from.x == to.x && from.y == to.y)) return;
	w->OnScroll({from.x - to.x, from.y - to.y});
}

/**
 * Zoom the minimap one step around a point, as its mouse wheel does.
 * @param in Zoom in rather than out.
 * @param around The point.
 */
static void ZoomMinimap(bool in, Point around)
{
	Window *w = FindWindowById(WindowClass::SmallMap, 0);
	if (w == nullptr) return;
	_cursor.UpdateCursorPosition(around.x, around.y);
	w->OnMouseWheel(in ? -1 : 1, WID_SM_MAP);
}

/**
 * Pan the main map by a finger's movement.
 * @param from The finger's previous position.
 * @param to Its position now.
 */
static void PanMainMap(Point from, Point to)
{
	Window *main = GetMainWindow();
	if (main == nullptr || main->viewport == nullptr || (from.x == to.x && from.y == to.y)) return;
	ViewportData &vp = *main->viewport;
	vp.dest_scrollpos_x -= ScaleByZoom(to.x - from.x, vp.zoom);
	vp.dest_scrollpos_y -= ScaleByZoom(to.y - from.y, vp.zoom);
	vp.scrollpos_x = vp.dest_scrollpos_x;
	vp.scrollpos_y = vp.dest_scrollpos_y;
	main->SetDirty();
}

/**
 * Scroll a list to a pixel position: whole rows through its scrollbar, the rest as #_touch.list_frac, drawn shifted
 * (smooth scrolling, the user's request of 14 Dec).
 * @param w The list's window.
 * @param sb Its scrollbar.
 * @param total Pixels from the top of the list.
 */
static void SetListScroll(Window *w, Scrollbar *sb, int total)
{
	int step = std::max(1, _touch.list_step);
	int max_total = std::max(0, static_cast<int>(sb->GetCount()) - static_cast<int>(sb->GetCapacity())) * step;
	total = Clamp(total, 0, max_total);
	_touch.list_total = total;
	int frac = total % step;
	bool moved = sb->SetPosition(total / step);
	if (moved || frac != _touch.list_frac) {
		_touch.list_frac = frac;
		w->SetDirty();
	}
}

/** The finger lifted from a list: glide on while it was moving, then settle on a whole row. */
static const IntervalTimer<TimerWindow> _list_fling = {std::chrono::milliseconds(16), [](auto) {
	if (!_touch.list_flinging) return;
	Window *w = FindWindowById(_touch.list_cls, _touch.list_num);
	Scrollbar *sb = w != nullptr ? w->GetScrollbar(_touch.list_scrollbar) : nullptr;
	if (sb == nullptr) {
		_touch.list_flinging = false;
		_touch.list_frac = 0;
		return;
	}
	if (std::abs(_touch.list_velocity) > 0.05f) {
		int before = _touch.list_total;
		SetListScroll(w, sb, _touch.list_total + static_cast<int>(_touch.list_velocity * 16));
		_touch.list_velocity *= 0.92f;
		if (_touch.list_total == before) _touch.list_velocity = 0; // At an end.
		return;
	}
	/* Settle on the nearest whole row, a few pixels a frame. */
	int step = std::max(1, _touch.list_step);
	if (_touch.list_frac == 0) {
		_touch.list_flinging = false;
		return;
	}
	int target = _touch.list_frac * 2 >= step ? _touch.list_total + (step - _touch.list_frac) : _touch.list_total - _touch.list_frac;
	int delta = target - _touch.list_total;
	int move = std::clamp(delta / 3 + (delta > 0 ? 1 : -1), -step, step);
	SetListScroll(w, sb, std::abs(delta) <= 1 ? target : _touch.list_total + move);
}};

/**
 * Draw a widget, shifted by the smooth scrolling of its list when a finger (or a fling) is scrolling it: clipped to the
 * widget, its content moved up by the part of a row scrolled, with one row more so the bottom isn't empty.
 * @param w The window.
 * @param r The widget.
 * @param widget Its index.
 */
void DrawMobileWidgetScrolled(const Window *w, const Rect &r, WidgetID widget)
{
	bool scrolled = _touch.list_frac != 0 && widget == _touch.list_widget && w->window_class == _touch.list_cls && w->window_number == _touch.list_num;
	if (!scrolled) {
		w->DrawWidget(r, widget);
		return;
	}
	Scrollbar *sb = const_cast<Window *>(w)->GetScrollbar(_touch.list_scrollbar);
	DrawPixelInfo *dpi = _cur_dpi;
	Rect clip{std::max(r.left, dpi->left), std::max(r.top, dpi->top), std::min(r.right, dpi->left + dpi->width - 1), std::min(r.bottom, dpi->top + dpi->height - 1)};
	if (sb == nullptr || clip.left > clip.right || clip.top > clip.bottom) {
		w->DrawWidget(r, widget);
		return;
	}
	DrawPixelInfo shifted = *dpi;
	shifted.dst_ptr = BlitterFactory::GetCurrentBlitter()->MoveTo(dpi->dst_ptr, clip.left - dpi->left, clip.top - dpi->top);
	shifted.left = clip.left;
	shifted.top = clip.top + _touch.list_frac;
	shifted.width = clip.Width();
	shifted.height = clip.Height();
	AutoRestoreBackup dpi_backup(_cur_dpi, &shifted);
	size_t capacity = sb->GetCapacity();
	sb->SetCapacity(capacity + 1);
	w->DrawWidget(r.WithHeight(r.Height() + _touch.list_step), widget);
	sb->SetCapacity(capacity);
}

static void StartDrag(Point current)
{
	/* On the minimap a finger pans it (a tap still moves the main map there). */
	if (GetMinimapAt(_touch.start) != nullptr) {
		_touch.mode = TouchMode::MapPan;
		_touch.last = _touch.start;
		PanMinimap(_touch.last, current);
		_touch.last = current;
		return;
	}

	/* A band 12 above a hub sheet's top edge grabs the sheet too (round 10 design, 9.5). */
	if (Window *tabs = FindWindowById(WindowClass::MobileHubTabs, 0); tabs != nullptr && _touch.start.y < tabs->top && _touch.start.y >= tabs->top - ScaleGUITrad(12) &&
			_touch.start.x >= tabs->left && _touch.start.x < tabs->left + tabs->width && tabs->OnDragStart({_touch.start.x - tabs->left, 0}, WID_MHUB_CAPTION)) {
		_touch.mode = TouchMode::ItemDrag;
		_touch.drag_cls = tabs->window_class;
		_touch.drag_num = tabs->window_number;
		tabs->OnLongPressMove({current.x - tabs->left, current.y - tabs->top});
		return;
	}

	Window *w = FindWindowFromPt(_touch.start.x, _touch.start.y);
	if (w != nullptr && w->window_class != WindowClass::MainWindow) {
		const NWidgetCore *nw = w->nested_root->GetWidgetFromPos(_touch.start.x - w->left, _touch.start.y - w->top);
		/* The window may pick something up right away (an order by its grip): then it follows the finger. */
		if (nw != nullptr && nw->GetIndex() >= 0 && w->OnDragStart({_touch.start.x - w->left, _touch.start.y - w->top}, nw->GetIndex())) {
			_touch.mode = TouchMode::ItemDrag;
			_touch.drag_cls = w->window_class;
			_touch.drag_num = w->window_number;
			MobileHapticTick(); // Picked up (an order by its grip).
			w->OnLongPressMove({current.x - w->left, current.y - w->top});
			return;
		}
		if (nw != nullptr && nw->GetScrollbarIndex() != INVALID_WIDGET) {
			Scrollbar *sb = w->GetScrollbar(nw->GetScrollbarIndex());
			if (sb != nullptr) {
				_touch.mode = TouchMode::ListScroll;
				_touch.list_cls = w->window_class;
				_touch.list_num = w->window_number;
				_touch.list_scrollbar = nw->GetScrollbarIndex();
				_touch.list_start_pos = sb->GetPosition();
				_touch.list_widget = nw->GetIndex();
				_touch.list_flinging = false;
				_touch.list_velocity = 0;
				_touch.list_last_y = current.y;
				_touch.list_last_time = std::chrono::steady_clock::now();
				/* Pixels per row: from the list's size and how many rows it shows (lists may resize by pixel). */
				_touch.list_step = sb->GetCapacity() > 0 ? std::max<int>(1, nw->current_y / sb->GetCapacity()) : std::max<int>(1, w->resize.step_height > 1 ? w->resize.step_height : GetCharacterHeight(FontSize::Normal));
				return;
			}
		}
		/* Elements act on lift, within the slop (round 10 design, 9.5): a drag that starts on a button, the pill or a
		 * tab is no press there, so it never opens anything. Scrollbars, viewports and the sliders of the game options
		 * and music windows still take a press and follow the finger. */
		bool follows = nw != nullptr && (nw->type == NWID_VSCROLLBAR || nw->type == NWID_HSCROLLBAR || nw->type == NWID_VIEWPORT);
		if (w->window_class == WindowClass::GameOptions || w->window_class == WindowClass::Music) follows = true;
		if (!follows) {
			_touch.mode = TouchMode::Ignore;
			return;
		}
	}

	/* With a construction tool and nothing in review, a drag on the map moves the map; a tap starts the construction,
	 * whose handles then stretch it (gui.mobile_build_drag_pans). In review, the build code decides: handles adjust,
	 * elsewhere the map pans. */
	if (w != nullptr && w->window_class == WindowClass::MainWindow && _settings_client.gui.mobile_build_drag_pans &&
			(_thd.place_mode & HT_DRAG_MASK) != HT_NONE && GetMobileBuildState() != MobileBuildState::Pending && !IsMobileBrushSelected()) {
		_touch.mode = TouchMode::MainPan;
		_touch.last = _touch.start;
		PanMainMap(_touch.last, current);
		_touch.last = current;
		return;
	}

	_touch.mode = TouchMode::Dragging;
	PressLeft(_touch.start);
	MoveCursor(current);
}

/**
 * A finger touched the screen.
 * @param finger Identifier of the finger.
 * @param x Screen x.
 * @param y Screen y.
 */
void TouchDown(int64_t finger, int x, int y)
{
	_touch.active = true;
	_touch.fingers[finger] = {{x, y}};

	if (_touch.fingers.size() == 1) {
		_touch.mode = TouchMode::Pressed;
		_touch.start = {x, y};
		_touch.start_time = std::chrono::steady_clock::now();
		_touch.long_press_checked = false;
		MoveCursor(_touch.start);
		return;
	}

	if (_touch.fingers.size() == 2) {
		/* A second finger ends the one-finger gesture: a drag is released where it was (a construction
		 * stays for review), a tap is cancelled. From now on the fingers pan and zoom. */
		switch (_touch.mode) {
			case TouchMode::Dragging: ReleaseLeft(_cursor.pos); break;
			case TouchMode::LongPress: _input_pressed.Reset(ControlInput::Right); HandleMouseEvents(); break;
			case TouchMode::ItemDrag:
				if (Window *w = GetItemDragWindow(); w != nullptr) w->OnLongPressEnd({}, true);
				_touch.drag_cls = WindowClass::Invalid;
				break;
			default: break;
		}
		_touch.mode = TouchMode::Multi;
		_touch.start_time = std::chrono::steady_clock::now();
		_touch.baseline = GetFingerSpread(_touch.mid);
		_touch.moved = false;
		/* Two fingers on the minimap pan and zoom the minimap instead of the main map. */
		_touch.on_minimap = GetMinimapAt(_touch.mid) != nullptr;
	}
}

/**
 * A finger moved.
 * @param finger Identifier of the finger.
 * @param x Screen x.
 * @param y Screen y.
 */
void TouchMove(int64_t finger, int x, int y)
{
	auto it = _touch.fingers.find(finger);
	if (it == _touch.fingers.end()) return;
	it->second.pos = {x, y};

	switch (_touch.mode) {
		case TouchMode::Pressed:
			if (Distance(_touch.start, {x, y}) > ScaleGUITrad(TOUCH_SLOP)) StartDrag({x, y});
			break;

		case TouchMode::Dragging:
			MoveCursor({x, y});
			break;

		case TouchMode::MapPan:
			PanMinimap(_touch.last, {x, y});
			_touch.last = {x, y};
			break;

		case TouchMode::MainPan:
			PanMainMap(_touch.last, {x, y});
			_touch.last = {x, y};
			break;

		case TouchMode::ItemDrag:
			if (Window *w = GetItemDragWindow(); w != nullptr) w->OnLongPressMove({x - w->left, y - w->top});
			break;

		case TouchMode::ListScroll: {
			Window *w = FindWindowById(_touch.list_cls, _touch.list_num);
			Scrollbar *sb = w != nullptr ? w->GetScrollbar(_touch.list_scrollbar) : nullptr;
			if (sb == nullptr) break;
			SetListScroll(w, sb, _touch.list_start_pos * _touch.list_step + (_touch.start.y - y));
			/* How fast the finger moves, for the fling when it lifts (smoothed). */
			auto now = std::chrono::steady_clock::now();
			float dt = std::max(1.0f, std::chrono::duration<float, std::milli>(now - _touch.list_last_time).count());
			_touch.list_velocity = 0.6f * _touch.list_velocity + 0.4f * (_touch.list_last_y - y) / dt;
			_touch.list_last_y = y;
			_touch.list_last_time = now;
			break;
		}

		case TouchMode::Multi: {
			if (_touch.fingers.size() < 2) break;
			Point mid;
			float spread = GetFingerSpread(mid);

			if (_touch.on_minimap) {
				if (Distance(mid, _touch.mid) > 0) _touch.moved = true;
				PanMinimap(_touch.mid, mid);
				_touch.mid = mid;
				if (_touch.baseline > 0 && (spread >= _touch.baseline * PINCH_STEP || spread <= _touch.baseline / PINCH_STEP)) {
					ZoomMinimap(spread > _touch.baseline, mid);
					_touch.baseline = spread;
					_touch.moved = true;
				}
				break;
			}

			/* Pan by the movement of the midpoint. */
			Window *main = GetMainWindow();
			if (main != nullptr && main->viewport != nullptr && (mid.x != _touch.mid.x || mid.y != _touch.mid.y)) {
				ViewportData &vp = *main->viewport;
				vp.dest_scrollpos_x -= ScaleByZoom(mid.x - _touch.mid.x, vp.zoom);
				vp.dest_scrollpos_y -= ScaleByZoom(mid.y - _touch.mid.y, vp.zoom);
				vp.scrollpos_x = vp.dest_scrollpos_x;
				vp.scrollpos_y = vp.dest_scrollpos_y;
				main->SetDirty();
				if (Distance(mid, _touch.mid) > 0) _touch.moved = true;
			}
			_touch.mid = mid;

			/* Zoom one step each time the fingers spread or pinch by the step ratio. */
			if (_touch.baseline > 0 && main != nullptr && (spread >= _touch.baseline * PINCH_STEP || spread <= _touch.baseline / PINCH_STEP)) {
				_cursor.UpdateCursorPosition(mid.x, mid.y);
				ZoomInOrOutToCursorWindow(spread > _touch.baseline, main);
				_touch.baseline = spread;
				_touch.moved = true;
			}
			break;
		}

		default:
			break;
	}
}

/**
 * A finger left the screen.
 * @param finger Identifier of the finger.
 * @param x Screen x.
 * @param y Screen y.
 */
void TouchUp(int64_t finger, int x, int y)
{
	if (_touch.fingers.erase(finger) == 0) return;

	switch (_touch.mode) {
		case TouchMode::Pressed:
			/* A tap: click on lift. */
			PressLeft({x, y});
			ReleaseLeft({x, y});
			break;

		case TouchMode::Dragging:
			ReleaseLeft({x, y});
			break;

		case TouchMode::ListScroll:
			/* Glide on, then settle on a row (smooth scrolling). A finger held still before lifting doesn't fling. */
			if (std::chrono::steady_clock::now() - _touch.list_last_time > std::chrono::milliseconds(80)) _touch.list_velocity = 0;
			_touch.list_flinging = true;
			break;

		case TouchMode::ItemDrag:
			if (Window *w = GetItemDragWindow(); w != nullptr) w->OnLongPressEnd({x - w->left, y - w->top}, false);
			_touch.drag_cls = WindowClass::Invalid;
			break;

		case TouchMode::LongPress:
			/* The tooltip shows while the right button is down; releasing it closes the tooltip, without a click. */
			_input_pressed.Reset(ControlInput::Right);
			HandleMouseEvents();
			break;

		case TouchMode::Multi:
			if (std::chrono::steady_clock::now() - _touch.start_time < TWO_FINGER_TAP_TIME && !_touch.moved) {
				/* Two-finger tap: zoom out around the fingers. */
				if (_touch.on_minimap) {
					ZoomMinimap(false, _touch.mid);
				} else if (Window *main = GetMainWindow(); main != nullptr) {
					_cursor.UpdateCursorPosition(_touch.mid.x, _touch.mid.y);
					ZoomInOrOutToCursorWindow(false, main);
				}
			}
			_touch.mode = TouchMode::Ignore;
			break;

		default:
			break;
	}

	if (_touch.fingers.empty()) {
		_touch.mode = TouchMode::None;
		LeaveWindow();
	} else if (_touch.mode != TouchMode::Multi) {
		_touch.mode = TouchMode::Ignore;
	}
}

/** All fingers were taken away by the system (e.g. a system gesture): cancel without clicking. */
void TouchCancel()
{
	if (_touch.mode == TouchMode::Dragging) ReleaseLeft(_cursor.pos);
	if (_touch.mode == TouchMode::LongPress) {
		_input_pressed.Reset(ControlInput::Right);
		HandleMouseEvents();
	}
	_touch.fingers.clear();
	_touch.mode = TouchMode::None;
	LeaveWindow();
}

/**
 * Show what a long press on a point shows: the tooltip of a button, or the land information of a tile.
 * @param pt The point.
 * @return \c true when something was shown.
 */
static bool ShowLongPress(Point pt)
{
	Window *w = FindWindowFromPt(pt.x, pt.y);
	if (w == nullptr) return false;

	if (w->window_class == WindowClass::MainWindow) {
		Point tile = GetTileBelowCursor();
		/* On a single pending track piece: the menu of pieces (round 9 design, 5). */
		if (tile.x != -1 && MobileBuildShowPieceMenu(TileVirtXY(tile.x, tile.y))) return true;
		/* On a queued construction: ask to take it out of the queue (round 10 design, 7). */
		if (tile.x != -1 && MobileBuildAskRemoveQueued(TileVirtXY(tile.x, tile.y))) return true;
		/* Building: holding still and then moving is a drag, so the long press is off. */
		if (_game_mode != GameMode::Normal || (_thd.place_mode & HT_DRAG_MASK) != HT_NONE) return false;
		if (tile.x == -1) return false;
		ShowLandInfo(TileVirtXY(tile.x, tile.y));
		return true;
	}

	NWidgetCore *nw = w->nested_root->GetWidgetFromPos(pt.x - w->left, pt.y - w->top);
	if (nw == nullptr) return false;
	Point wpt = {pt.x - w->left, pt.y - w->top};
	/* The window may pick something up to drag (e.g. an order to move it). */
	if (nw->GetIndex() >= 0 && w->OnLongPress(wpt, nw->GetIndex())) {
		_touch.drag_cls = w->window_class;
		_touch.drag_num = w->window_number;
		return true;
	}
	_input_pressed.Set(ControlInput::Right);
	if (nw->GetIndex() >= 0 && w->OnTooltip(wpt, nw->GetIndex(), TooltipCloseCondition::RightClick)) return true;
	if (nw->GetToolTip() == STR_NULL) {
		_input_pressed.Reset(ControlInput::Right);
		return false;
	}
	GuiShowTooltips(w, GetEncodedString(nw->GetToolTip()), TooltipCloseCondition::RightClick);
	return true;
}

/** A short haptic tick (Android); nothing elsewhere. */
void MobileHapticTick()
{
#ifdef __ANDROID__
	AndroidHapticTick();
#endif
}

/** Called every input loop: detect long presses. */
void TouchTick()
{
	if (_touch.mode != TouchMode::Pressed || _touch.long_press_checked) return;
	if (std::chrono::steady_clock::now() - _touch.start_time < LONG_PRESS_TIME) return;

	/* With nothing to show, it stays a press: lifting still taps and moving still drags. */
	_touch.long_press_checked = true;
	_touch.drag_cls = WindowClass::Invalid;
	if (ShowLongPress(_touch.start)) {
		_touch.mode = _touch.drag_cls != WindowClass::Invalid ? TouchMode::ItemDrag : TouchMode::LongPress;
		MobileHapticTick();
	}
}

/**
 * The window following a long press, if it's still there.
 * @return The window, or \c nullptr.
 */
static Window *GetItemDragWindow()
{
	return _touch.drag_cls == WindowClass::Invalid ? nullptr : FindWindowById(_touch.drag_cls, _touch.drag_num);
}

/** A real mouse moved: the pointer and the hover highlight are for it again (round 12 design, 1.1). */
void MobileRealMouseMoved()
{
	if (!_touch.active || !_touch.fingers.empty()) return;
	_touch.active = false;
	_cursor.dirty = true;
}

/** One step of a scripted gesture (console `mobile_touch`): touch input for tests without a touch screen. */
struct ScriptedTouch {
	std::chrono::steady_clock::time_point at; ///< When it happens.
	int kind; ///< 0 down, 1 move, 2 up.
	int64_t finger; ///< The finger.
	Point pt; ///< Where.
};
static std::deque<ScriptedTouch> _scripted_touches; ///< Steps still to play.

/**
 * Queue a scripted gesture. It starts after a short delay, so the console that typed it has closed.
 * @param fingers The fingers' paths: each is a list of points, the first pressed, the last lifted; all have the same length.
 * @param duration How long the moves take.
 */
void QueueScriptedTouch(const std::vector<std::vector<Point>> &fingers, std::chrono::milliseconds duration)
{
	auto start = std::max(std::chrono::steady_clock::now() + std::chrono::milliseconds(700), _scripted_touches.empty() ? std::chrono::steady_clock::time_point{} : _scripted_touches.back().at + std::chrono::milliseconds(100));
	size_t steps = fingers.empty() ? 0 : fingers[0].size();
	for (size_t i = 0; i < steps; i++) {
		auto at = start + (steps > 1 ? duration * static_cast<int>(i) / static_cast<int>(steps - 1) : std::chrono::milliseconds(0));
		for (size_t f = 0; f < fingers.size(); f++) {
			int kind = i == 0 ? 0 : (i + 1 == steps ? 2 : 1);
			if (steps == 1) {
				_scripted_touches.push_back({at, 0, static_cast<int64_t>(f + 9000), fingers[f][i]});
				kind = 2;
				at += std::chrono::milliseconds(60);
			}
			_scripted_touches.push_back({at, kind, static_cast<int64_t>(f + 9000), fingers[f][i]});
		}
	}
}

static const IntervalTimer<TimerWindow> _scripted_touch_timer = {std::chrono::milliseconds(15), [](auto) {
	auto now = std::chrono::steady_clock::now();
	while (!_scripted_touches.empty() && _scripted_touches.front().at <= now) {
		ScriptedTouch t = _scripted_touches.front();
		_scripted_touches.pop_front();
		switch (t.kind) {
			case 0: TouchDown(t.finger, t.pt.x, t.pt.y); break;
			case 1: TouchMove(t.finger, t.pt.x, t.pt.y); break;
			default: TouchUp(t.finger, t.pt.x, t.pt.y); break;
		}
	}
}};

/** @return Whether a finger is on the screen. */
bool IsTouchFingerDown()
{
	return !_touch.fingers.empty();
}
