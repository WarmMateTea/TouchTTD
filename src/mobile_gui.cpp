/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_gui.cpp The touch-first mobile layout: the app shell that replaces the main toolbar and the status bar.
 *
 * The shell is a set of small docked windows floating over the main viewport:
 *  - the status pill (pause, fast forward, date and money),
 *  - the hub dock (a left rail in landscape, a bottom bar in portrait),
 *  - the minimap button and the news banner,
 *  - the Build and Menu flyouts,
 *  - the hub sheets: a tab window plus an existing window docked in the "sheet slot" below it.
 *
 * RelocateMobileWindows() is the layout pass; it places all of them for the current screen size and orientation.
 */

#include "stdafx.h"
#include "mobile_gui.h"
#include "mobile_company_gui.h"
#include "mobile_network_gui.h"
#include "mobile_skin.h"
#include "mobile_vehicle_gui.h"
#include "group.h"
#include "mobile_icons.h"
#include "transparency.h"
#include "bridge.h"
#include "textbuf_gui.h"
#include "gui.h"
#include "window_gui.h"
#include "window_func.h"
#include "gfx_func.h"
#include "zoom_func.h"
#include "strings_func.h"
#include "command_func.h"
#include "string_func.h"
#include "misc_cmd.h"
#include "sound_func.h"
#include "company_base.h"
#include "company_func.h"
#include "company_gui.h"
#include "vehicle_gui.h"
#include "rail_gui.h"
#include "road.h"
#include "road_gui.h"
#include "terraform_gui.h"
#include "toolbar_gui.h"
#include "rail.h"
#include "mobile_build.h"
#include "mobile_settings_gui.h"
#include "error.h"
#include "tilehighlight_func.h"
#include "smallmap_gui.h"
#include "graph_gui.h"
#include "goal_gui.h"
#include "league_gui.h"
#include "news_gui.h"
#include "news_func.h"
#include "statusbar_gui.h"
#include "signs_func.h"
#include "transparency_gui.h"
#include "help_gui.h"
#include "fios.h"
#include "openttd.h"
#include "video/video_driver.hpp"
#include "settings_type.h"
#include "settings_gui.h"
#include "newgrf_config.h"
#include "dropdown_type.h"
#include "dropdown_func.h"
#include "ai/ai_gui.hpp"
#include "linkgraph/linkgraph_gui.h"
#include "network/network.h"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "timer/timer_game_calendar.h"
#include "core/backup_type.hpp"
#ifdef __ANDROID__
#	include "os/android/android_bridge.h"
#endif
#include "widgets/mobile_widget.h"
#include "widgets/airport_widget.h"
#include "dropdown_common_type.h"
#include "core/geometry_func.hpp"
#include "widgets/terraform_widget.h"
#include "mobile_terraform.h"
#include "widgets/dock_widget.h"
#include "mobile_toolbar.h"
#include "widgets/road_widget.h"
#include "widgets/rail_widget.h"

#include "table/strings.h"
#include "table/sprites.h"

#include "safeguards.h"

/** Construction categories reachable from the Build button. */
enum class BuildCategory : uint8_t {
	Rail,
	Road,
	Tram,
	Water,
	Air,
	Landscape,
	End,
};

/** The hubs that open a sheet. */
enum class MobileHub : uint8_t {
	World,
	Vehicles,
	Company,
	End,
};

/** One tab of a hub sheet. */
struct HubTab {
	StringID label; ///< Text on the tab button.
	WindowClass content; ///< Class of the window the tab opens.
	void (*open)(); ///< Opens the window.
	bool (*matches)(WindowClass cls) = nullptr; ///< Classes the tab may show besides \c content (the Graphs tab's graphs).

	/**
	 * Is a window of this class the tab's content?
	 * @param cls The class.
	 * @return \c true when it is.
	 */
	bool Shows(WindowClass cls) const
	{
		return cls == this->content || (this->matches != nullptr && this->matches(cls));
	}
};

/** Static description of a hub. */
struct HubInfo {
	StringID caption; ///< Name of the hub.
	Colours colour; ///< Colour of the tab window, matching its content.
	std::span<const HubTab> tabs; ///< The tabs.
};

static const HubTab _world_tabs[] = {
	{STR_MOBILE_TAB_TOWNS, WindowClass::TownDirectory, [] { ShowTownDirectory(); }},
	{STR_MOBILE_TAB_INDUSTRIES, WindowClass::IndustryDirectory, [] { ShowIndustryDirectory(); }},
	{STR_MOBILE_TAB_SUBSIDIES, WindowClass::SubsidyList, [] { ShowSubsidiesList(); }},
	{STR_MOBILE_TAB_STORY, WindowClass::StoryBook, [] { ShowStoryBook(_local_company); }},
	{STR_MOBILE_TAB_GOALS, WindowClass::GoalList, [] { ShowGoalsList(_local_company); }},
};

static const HubTab _vehicles_tabs[] = {
	{STR_MOBILE_TAB_TRAINS, WindowClass::TrainList, [] { ShowVehicleListWindow(_local_company, VehicleType::Train); }},
	{STR_MOBILE_TAB_ROAD, WindowClass::RoadVehicleList, [] { ShowVehicleListWindow(_local_company, VehicleType::Road); }},
	{STR_MOBILE_TAB_SHIPS, WindowClass::ShipList, [] { ShowVehicleListWindow(_local_company, VehicleType::Ship); }},
	{STR_MOBILE_TAB_AIRCRAFT, WindowClass::AircraftList, [] { ShowVehicleListWindow(_local_company, VehicleType::Aircraft); }},
};

static const HubTab _company_tabs[] = {
	{STR_MOBILE_TAB_FINANCES, WindowClass::Finances, [] { ShowCompanyFinances(_local_company); }},
	{STR_MOBILE_TAB_STATIONS, WindowClass::StationList, [] { ShowCompanyStations(_local_company); }},
	{STR_MOBILE_TAB_COMPANIES, WindowClass::MobileCompanies, [] { ShowMobileCompanies(); }},
	{STR_MOBILE_TAB_LEAGUE, WindowClass::CompanyLeague, [] { ShowFirstLeagueTable(); }},
	{STR_MOBILE_TAB_GRAPHS, WindowClass::OperatingProfitGraph, [] { ShowMobileGraph(); }, IsMobileGraphClass},
};

static const HubInfo _hubs[] = {
	{STR_MOBILE_DOCK_WORLD, Colours::Brown, _world_tabs},
	{STR_MOBILE_DOCK_VEHICLES, Colours::Grey, _vehicles_tabs},
	{STR_MOBILE_DOCK_COMPANY, Colours::Grey, _company_tabs},
};
static_assert(std::size(_hubs) == to_underlying(MobileHub::End));

static BuildCategory _last_build_category = BuildCategory::End; ///< Category the Build button reopens; End when none was used yet.
static std::array<uint8_t, to_underlying(MobileHub::End)> _last_hub_tab{}; ///< Last shown tab per hub.

/** What is currently docked in the sheet slot. */
struct SheetState {
	WindowClass content_cls = WindowClass::Invalid; ///< Class of the content window.
	WindowNumber content_num{}; ///< Number of the content window.
	WindowClass overlay_cls = WindowClass::Invalid; ///< Class of a window shown on top of the content (e.g. a town opened from the list).
	WindowNumber overlay_num{}; ///< Number of the overlay window.
	bool full = false; ///< Portrait only: full height instead of half height.
	int drag = 0; ///< Portrait: how far the finger has dragged the sheet's top (up negative) while it holds the grabber.
};
static SheetState _sheet;

/** Fixed sizes from the design, in GUI pixels at 1x. */
static constexpr int MOBILE_MARGIN = 4; ///< Gap between the shell windows and the screen edges.
static constexpr int MOBILE_SIDE_PANEL_WIDTH = 300; ///< Width of the landscape side panel.
static constexpr int MOBILE_SIDE_PANEL_WIDE = 360; ///< Width of the side panel on a screen at least #MOBILE_WIDE_SCREEN wide.
static constexpr int MOBILE_WIDE_SCREEN = 1100; ///< Screen width (GUI pixels) from which the side panel is wider (tablets).
static constexpr int MOBILE_TABLET_SHORT_SIDE = 520; ///< Short side (GUI pixels) from which portrait uses the landscape arrangement.
static constexpr int MOBILE_HALF_SHEET_HEIGHT = 400; ///< Height of the portrait half sheet.
static constexpr int MOBILE_MAP_STRIP = 48; ///< Map left visible above a full-height portrait sheet.
static constexpr int MOBILE_NEWS_WIDTH = 310; ///< Width of the landscape news banner.
static constexpr int MOBILE_NEWS_TOP_PORTRAIT = 48; ///< Top of the portrait news banner, below the status pill.

/**
 * Is the mobile layout in use?
 * @return \c true when the setting is on and a normal game is running.
 */
bool IsMobileLayout()
{
	return _settings_client.gui.mobile_layout && _game_mode == GameMode::Normal;
}

/**
 * Use the mobile layout for menus and dialogs? Unlike #IsMobileLayout(), also at the main menu.
 * @return \c true when the mobile layout setting is on, in a game or at the main menu.
 */
bool IsMobileMenus()
{
	return _settings_client.gui.mobile_layout && (_game_mode == GameMode::Normal || _game_mode == GameMode::Menu);
}

/**
 * Is the given window class one of the windows of the mobile shell?
 * @param cls The class to check.
 * @return \c true for the shell windows.
 */
bool IsMobileShellWindow(WindowClass cls)
{
	switch (cls) {
		case WindowClass::MobileStatus:
		case WindowClass::MobileDock:
		case WindowClass::MobileMinimap:
		case WindowClass::MobileTreeButton:
		case WindowClass::MobileHeightsButton:
		case WindowClass::MobileHeightsLegend:
		case WindowClass::MobileCornerButtons:
		case WindowClass::MobileBridgeChip:
		case WindowClass::MobileNews:
		case WindowClass::MobileBuildMenu:
		case WindowClass::MobileMenu:
		case WindowClass::MobileHubTabs:
		case WindowClass::MobileBuildLabel:
		case WindowClass::MobileError:
		case WindowClass::MobileSheetFiller:
		case WindowClass::MobileRailMore:
		case WindowClass::MobileToolCancel:
		case WindowClass::MobileStopsBar:
			return true;
		default:
			return false;
	}
}

static bool IsLandscape()
{
	return IsMobileLandscapeLayout();
}

/**
 * Does the mobile layout use its landscape arrangement (side panel, dock on the left)? In landscape, and also in
 * portrait on a big tablet: when the short side is at least 520 GUI pixels the bottom sheet would be too wide
 * (round 5 design §15.1).
 * @return \c true for the landscape arrangement.
 */
bool IsMobileLandscapeLayout()
{
	if (_screen.width > _screen.height) return true;
	return _screen.width * 100 / std::max(_gui_scale, 1) >= MOBILE_TABLET_SHORT_SIDE;
}

/**
 * Get the part of the screen not covered by system bars, the camera cutout or rounded corners, as the system reports it now.
 * @return The safe area, within the screen.
 */
static Rect GetSystemSafeArea()
{
	Rect screen{0, 0, _screen.width - 1, _screen.height - 1};
	Rect safe = VideoDriver::GetInstance() != nullptr ? VideoDriver::GetInstance()->GetSafeArea() : screen;
	safe.left = Clamp(safe.left, 0, screen.right);
	safe.top = Clamp(safe.top, 0, screen.bottom);
	safe.right = Clamp(safe.right, safe.left, screen.right);
	safe.bottom = Clamp(safe.bottom, safe.top, screen.bottom);
	return safe;
}

/** The safe area the shell is laid out in: it follows the system's safe area, sliding when system bars appear or disappear. */
static struct {
	bool valid = false; ///< Whether there was a first layout.
	Dimension screen{}; ///< Screen size of the last layout; a new size (rotation) moves without sliding.
	Rect from{}; ///< Where the slide started.
	Rect target{}; ///< Where the slide ends.
	Rect shown{}; ///< Where the shell is now.
	std::chrono::steady_clock::time_point start{}; ///< When the slide started.
	bool sliding = false; ///< Whether a slide is in progress.
} _safe;

static constexpr std::chrono::milliseconds SAFE_AREA_SLIDE_TIME{150}; ///< How long the shell takes to follow a system bar.

/** Follow the system's safe area: snap the first time and after a rotation, otherwise start a slide. */
static void UpdateSafeAreaTarget()
{
	Rect target = GetSystemSafeArea();
	Dimension screen{(uint)_screen.width, (uint)_screen.height};
	if (!_safe.valid || screen.width != _safe.screen.width || screen.height != _safe.screen.height) {
		_safe = {true, screen, target, target, target, {}, false};
		return;
	}
	if (target.left == _safe.target.left && target.top == _safe.target.top && target.right == _safe.target.right && target.bottom == _safe.target.bottom) return;
	_safe.from = _safe.shown;
	_safe.target = target;
	_safe.start = std::chrono::steady_clock::now();
	_safe.sliding = true;
}

/**
 * Get the part of the screen the shell may use: not under the system bars, the camera cutout or rounded corners.
 * While a system bar slides in or out, this slides along.
 * @return The safe area, within the screen.
 */
static Rect GetSafeArea()
{
	return _safe.valid ? _safe.shown : GetSystemSafeArea();
}

/**
 * The insets between the safe area and the screen edges. Chrome along an edge reaches the screen edge, with its buttons
 * kept inside the safe area: spacer widgets in the dock and the construction toolbars take these sizes.
 * @return The inset at each edge, in screen pixels.
 */
Rect GetMobileEdgeGaps()
{
	/* A floating shell stays inside the safe area: nothing reaches the edges. */
	if (MobileSkinFloatingShell()) return {};
	Rect safe = GetSafeArea();
	return {safe.left, safe.top, std::max(0, _screen.width - 1 - safe.right), std::max(0, _screen.height - 1 - safe.bottom)};
}

/** Advance the slide of the safe area, and move the shell with it. */
static const IntervalTimer<TimerWindow> _safe_area_slide = {std::chrono::milliseconds(15), [](auto) {
	if (!_safe.sliding) return;
	float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - _safe.start) / SAFE_AREA_SLIDE_TIME;
	if (t >= 1.0f) {
		_safe.shown = _safe.target;
		_safe.sliding = false;
	} else {
		/* Ease out: fast at first, settling at the end. */
		float e = 1.0f - (1.0f - t) * (1.0f - t);
		auto lerp = [e](int a, int b) { return a + static_cast<int>(std::lround((b - a) * e)); };
		_safe.shown = {lerp(_safe.from.left, _safe.target.left), lerp(_safe.from.top, _safe.target.top),
				lerp(_safe.from.right, _safe.target.right), lerp(_safe.from.bottom, _safe.target.bottom)};
	}
	RelocateMobileWindows();
}};

/**
 * Move a window, keeping its viewport (if any) in place relative to the window.
 * @param w The window.
 * @param x New left edge.
 * @param y New top edge.
 */
static void MoveWindowTo(Window *w, int x, int y)
{
	if (w->left == x && w->top == y) return;
	w->SetDirty();
	if (w->viewport != nullptr) {
		w->viewport->left += x - w->left;
		w->viewport->top += y - w->top;
	}
	w->left = x;
	w->top = y;
	w->SetDirty();
}

/**
 * Resize a window as close as possible to the given size, respecting its resize steps and minimal size.
 * @param w The window.
 * @param width Wanted width.
 * @param height Wanted height.
 */
static void FitWindowTo(Window *w, int width, int height)
{
	int dx = width - w->width;
	int dy = height - w->height;
	if (w->resize.step_width > 1) dx -= ((dx % (int)w->resize.step_width) + (int)w->resize.step_width) % (int)w->resize.step_width;
	if (w->resize.step_height > 1) dy -= ((dy % (int)w->resize.step_height) + (int)w->resize.step_height) % (int)w->resize.step_height;
	if (w->resize.step_width == 0) dx = 0;
	if (w->resize.step_height == 0) dy = 0;
	if (dx != 0 || dy != 0) ResizeWindow(w, dx, dy, false);
}

/**
 * Draw a button face with its icon above a small label.
 * @param r Rectangle of the button.
 * @param sprite Icon.
 * @param label Text below the icon.
 * @param lowered Whether the button is drawn pressed.
 * @param disabled Whether the button is disabled.
 * @param font_size Font of the label.
 * @param mono The mono icon to draw instead of the sprite in skins that use them; empty to look it up from the sprite.
 */
void DrawMobileIconButton(const Rect &r, SpriteID sprite, StringID label, bool lowered, bool disabled, FontSize font_size, std::string_view mono)
{
	int offset = lowered ? ScaleGUITrad(1) : 0;
	if (mono.empty() || !IsMobileSkinned() || !GetMobileSkin().mono_icons) mono = MobileMonoIcon(sprite);
	Dimension icon = mono.empty() || !HasMobileIcon(mono) ? GetSpriteSize(sprite) : Dimension(ScaleGUITrad(18), ScaleGUITrad(18));
	int text_height = GetCharacterHeight(font_size);
	int gap = ScaleGUITrad(2);
	int top = CentreBounds(r.top, r.bottom, icon.height + gap + text_height) + offset;
	Rect icon_rect{CentreBounds(r.left, r.right, icon.width) + offset, top, CentreBounds(r.left, r.right, icon.width) + offset + static_cast<int>(icon.width) - 1, top + static_cast<int>(icon.height) - 1};
	if (!MobileSkinDrawMonoIcon(mono, icon_rect, 18, lowered, disabled)) DrawSprite(sprite, disabled ? PALETTE_TO_GREY : PAL_NONE, icon_rect.left, top);
	DrawString(r.left + offset, r.right + offset, top + icon.height + gap, label, disabled ? TextColour::Grey : TextColour::White, AlignmentH::Centre, false, font_size);
}

/**
 * Draw the face of a construction toolbar's More button: "..." with "More" under it.
 * @param r The button.
 */
void DrawMobileMoreButton(const Rect &r)
{
	if (IsMobileSkinned() && GetMobileSkin().mono_icons && HasMobileIcon("more")) {
		DrawMobileIconButton(r, SPR_EMPTY, STR_MOBILE_TOOL_MORE, false, false, FontSize::Normal, "more");
		return;
	}
	int dots = GetCharacterHeight(FontSize::Normal);
	int text_height = GetCharacterHeight(FontSize::Normal);
	int top = CentreBounds(r.top, r.bottom, dots + text_height);
	DrawString(r.left, r.right, top, STR_MOBILE_RAIL_MORE, TextColour::White, AlignmentH::Centre);
	DrawString(r.left, r.right, top + dots, STR_MOBILE_TOOL_MORE, TextColour::White, AlignmentH::Centre, false, FontSize::Normal);
}

static void CloseMobileFlyouts()
{
	CloseWindowById(WindowClass::MobileBuildMenu, 0);
	CloseWindowById(WindowClass::MobileMenu, 0);
	CloseWindowById(WindowClass::MobileRailMore, 0);
}

static bool IsMobileFlyoutOpen()
{
	return FindWindowById(WindowClass::MobileBuildMenu, 0) != nullptr || FindWindowById(WindowClass::MobileMenu, 0) != nullptr || FindWindowById(WindowClass::MobileRailMore, 0) != nullptr;
}

/* --- Sheet slot --- */

static Window *GetSheetContent()
{
	if (_sheet.content_cls == WindowClass::Invalid) return nullptr;
	return FindWindowById(_sheet.content_cls, _sheet.content_num);
}

static Window *GetSheetOverlay()
{
	if (_sheet.overlay_cls == WindowClass::Invalid) return nullptr;
	return FindWindowById(_sheet.overlay_cls, _sheet.overlay_num);
}

static void CloseSheetContent()
{
	if (Window *w = GetSheetOverlay(); w != nullptr) w->Close();
	if (Window *w = GetSheetContent(); w != nullptr) w->Close();
	CloseWindowById(WindowClass::MobileSheetFiller, 0);
	_sheet.overlay_cls = WindowClass::Invalid;
	_sheet.content_cls = WindowClass::Invalid;
}

static bool IsSheetOpen()
{
	return FindWindowById(WindowClass::MobileHubTabs, 0) != nullptr || GetSheetContent() != nullptr;
}

/** Close the hub sheet: the tab window, its content and any overlay. */
static void CloseMobileSheet()
{
	CloseSheetContent();
	CloseWindowById(WindowClass::MobileHubTabs, 0);
}

/**
 * Open a window into the sheet slot as its content, replacing the current content.
 * @param cls Class of the window that \a open creates or brings to the front.
 * @param open Function opening the window.
 */
static bool _opening_sheet_content = false; ///< A hub tab is opening its content (see MobileShowFinancesInHub).

static void OpenSheetContent(WindowClass cls, void (*open)(), bool (*matches)(WindowClass cls) = nullptr)
{
	CloseSheetContent();
	_opening_sheet_content = true;
	open();
	_opening_sheet_content = false;

	/* The window that was just opened, or brought to the front, is the frontmost of its class. */
	for (Window *w : Window::IterateFromFront()) {
		if (w->window_class != cls && (matches == nullptr || !matches(w->window_class))) continue;
		_sheet.content_cls = w->window_class;
		_sheet.content_num = w->window_number;
		break;
	}
	RelocateMobileWindows();
}

/**
 * The bar along the bottom that replaces the dock in portrait: the construction toolbar, or the bar shown while adding
 * stops to a train.
 * @return The bar, or \c nullptr.
 */
/**
 * The construction toolbar of the mobile layout: rail, or road and tram.
 * @return The toolbar, or \c nullptr when none is open.
 */
Window *GetMobileConstructionToolbar()
{
	if (Window *w = GetMobileRailToolbar(); w != nullptr) return w;
	if (Window *w = GetMobileRoadToolbar(); w != nullptr) return w;
	return GetMobileToolbar();
}

static Window *GetMobileBottomBar()
{
	if (Window *w = GetMobileConstructionToolbar(); w != nullptr) return w;
	return FindWindowById(WindowClass::MobileStopsBar, 0);
}

/**
 * Where floating chrome at the top of the screen goes, for a horizontal span.
 * @param left Left edge of the span.
 * @param right Right edge of the span.
 * @param safe The safe area.
 * @return The top of the chrome.
 */
static int GetTopChromeY(int left, int right, const Rect &safe)
{
	int margin = ScaleGUITrad(MOBILE_MARGIN);
#ifdef __ANDROID__
	if (int y = AndroidGetTopChromeY(left, right, margin); y >= 0) return y;
#else
	(void)left;
	(void)right;
#endif
	return safe.top + margin;
}

/**
 * Is this one of the construction pickers shown in the sheet (signals, stations, stops, depots, waypoints, trees)?
 * @param cls The window's class.
 * @return \c true for a picker.
 */
static bool IsSheetPicker(WindowClass cls)
{
	switch (cls) {
		case WindowClass::BuildSignal:
		case WindowClass::BuildStation:
		case WindowClass::BuildBusStation:
		case WindowClass::BuildTruckStation:
		case WindowClass::BuildDepot:
		case WindowClass::BuildWaypoint:
		case WindowClass::BuildTrees:
		case WindowClass::MobileShapePicker:
		case WindowClass::MobileBrushPicker:
			return true;
		default:
			return false;
	}
}

/**
 * Get the rectangle of the sheet slot for the current orientation.
 * @return The slot, including the tab window at its top.
 */
/**
 * How tall a sheet's content would like to be: its smallest height, with its vertical list grown or shrunk to its
 * rows (round 9 design, 3.5: a short list leaves no blank well).
 * @param w The content window.
 * @return The height in pixels, or 0 when it has no list to go by.
 */
static int GetContentPreferredHeight(const Window *w)
{
	for (const auto &[index, nwid] : w->widget_lookup) {
		const NWidgetCore *list = dynamic_cast<const NWidgetCore *>(nwid);
		if (list == nullptr || list->type == NWID_VSCROLLBAR || list->GetScrollbarIndex() == INVALID_WIDGET) continue;
		const NWidgetScrollbar *sb = w->GetWidget<NWidgetScrollbar>(list->GetScrollbarIndex());
		if (sb == nullptr || sb->type != NWID_VSCROLLBAR) continue;
		/* Lists resize by rows (their count is rows) or by pixels (their count is pixels). */
		int step = std::max<int>(1, list->resize_y);
		int rows = std::max<int>(1, sb->GetCount());
		int want = rows * step + static_cast<int>(list->smallest_y % step); // The list's padding stays.
		return static_cast<int>(w->nested_root->smallest_y) - static_cast<int>(list->smallest_y) + want;
	}
	return 0;
}

static int GetBuildSheetWantedHeight(const Window *w);

static Rect GetSheetSlot()
{
	const Window *dock = FindWindowById(WindowClass::MobileDock, 0);
	Rect safe = GetSafeArea();
	if (IsLandscape()) {
		int dock_right = dock != nullptr ? dock->left + dock->width : safe.left;
		int panel = _screen.width * 100 / std::max(_gui_scale, 1) >= MOBILE_WIDE_SCREEN ? MOBILE_SIDE_PANEL_WIDE : MOBILE_SIDE_PANEL_WIDTH;
		int gap = MobileSkinShellGap();
		int width = std::min(ScaleGUITrad(panel), safe.right + 1 - dock_right - 2 * gap);
		return {safe.right + 1 - width - gap, safe.top + gap, safe.right - gap, safe.bottom - gap};
	}

	/* Above the dock, or above the rail toolbar that replaces it in portrait. */
	const Window *toolbar = GetMobileBottomBar();
	int bottom = toolbar != nullptr ? toolbar->top : (dock != nullptr ? dock->top : safe.bottom + 1);
	/* A full sheet stops below the map strip and below any banner, so its title is never covered. */
	int sheet_top = safe.top + ScaleGUITrad(MOBILE_MAP_STRIP);
	/* At full height the sheet's top sits 12 below the pill (round 10 design, 9.5). */
	if (const Window *status = FindWindowById(WindowClass::MobileStatus, 0); status != nullptr) sheet_top = std::max(sheet_top, status->top + status->height + ScaleGUITrad(12));
	for (WindowClass cls : {WindowClass::MobileNews, WindowClass::MobileError, WindowClass::MobileTips}) {
		if (const Window *banner = FindWindowById(cls, 0); banner != nullptr) sheet_top = std::max(sheet_top, banner->top + banner->height);
	}
	int full_height = bottom - sheet_top;
	int height = _sheet.full ? full_height : std::min(ScaleGUITrad(MOBILE_HALF_SHEET_HEIGHT), full_height);
	/* A construction picker gets a sheet only as tall as its controls, so more map stays visible
	 * (round 6 design §1.7). Lists keep the half sheet: their smallest height is a few rows. */
	if (const Window *content = GetSheetContent(); content != nullptr && !_sheet.full && FindWindowById(WindowClass::MobileHubTabs, 0) == nullptr && IsSheetPicker(content->window_class)) {
		height = std::min(height, static_cast<int>(content->nested_root->smallest_y));
	}
	/* A list shorter than the half sheet: the sheet is only as tall as its rows (round 9 design, 3.5). */
	if (const Window *content = GetSheetContent(); content != nullptr && !_sheet.full && GetSheetOverlay() == nullptr) {
		if (int want = GetContentPreferredHeight(content); want > 0) {
			const Window *tabs = FindWindowById(WindowClass::MobileHubTabs, 0);
			int tabs_height = tabs != nullptr ? tabs->height : 0;
			/* Never below what the window can shrink to, or it would hang over the dock. */
			want = std::max(want, static_cast<int>(content->nested_root->smallest_y));
			height = std::min(height, want + tabs_height);
		}
	}
	/* The Build sheet is as tall as its content (round 9 design, 4). */
	if (const Window *content = GetSheetContent(); content != nullptr && content->window_class == WindowClass::MobileBuildSheet) {
		height = std::min(full_height, std::max(GetBuildSheetWantedHeight(content), static_cast<int>(content->nested_root->smallest_y)));
	}
	/* A vehicle's card is a short sheet that leaves the map visible (round 8 design, 3.4). */
	if (const Window *content = GetSheetContent(); content != nullptr && IsMobileVehicleCard(content)) {
		height = std::min(full_height, static_cast<int>(content->nested_root->smallest_y));
	}
	/* The TrueType skins: a list's rows come in steps; the sheet ends at its footer rather than with a filler below it
	 * (round 10 design, 3: nothing below the footer). */
	if (const Window *content = GetSheetContent(); content != nullptr && MobileSkinOneSurface() && content->resize.step_height > 1) {
		const Window *tabs = FindWindowById(WindowClass::MobileHubTabs, 0);
		int extra = height - (tabs != nullptr ? tabs->height : 0) - static_cast<int>(content->nested_root->smallest_y);
		if (extra > 0) height -= extra % static_cast<int>(content->resize.step_height);
	}
	/* The finger holds the grabber: the sheet's top follows it, between the map strip and a short sheet (the user,
	 * 14 Dec: the drawer only toggled on lift). */
	if (_sheet.drag != 0) height = Clamp(height - _sheet.drag, ScaleGUITrad(80), full_height);
	/* A floating shell's sheet sits 6 from the sides and above the bar (round 8 design, 4.4). */
	int gap = MobileSkinShellGap();
	return {safe.left + gap, bottom - height - gap, safe.right - gap, bottom - 1 - gap};
}

/* --- Build --- */

static SpriteID GetBuildCategorySprite(BuildCategory category)
{
	switch (category) {
		case BuildCategory::Road: return SPR_IMG_BUILDROAD;
		case BuildCategory::Tram: return SPR_IMG_BUILDTRAMS;
		case BuildCategory::Water: return SPR_IMG_BUILDWATER;
		case BuildCategory::Air: return SPR_IMG_BUILDAIR;
		case BuildCategory::Landscape: return SPR_IMG_LANDSCAPING;
		default: return SPR_IMG_BUILDRAIL;
	}
}

static bool IsBuildCategoryAvailable(BuildCategory category)
{
	if (!Company::IsValidID(_local_company)) return false;
	switch (category) {
		case BuildCategory::Road: return HasAnyRoadTypesAvail(_local_company, RoadTramType::Road);
		case BuildCategory::Tram: return HasAnyRoadTypesAvail(_local_company, RoadTramType::Tram);
		default: return true;
	}
}

static bool IsConstructionToolbarOpen()
{
	return FindWindowByClass(WindowClass::BuildToolbar) != nullptr || FindWindowById(WindowClass::ScenarioGenerateLandscape, 0) != nullptr;
}

static void CloseConstructionToolbars()
{
	ResetObjectToPlace();
	CloseWindowByClass(WindowClass::BuildToolbar);
	CloseWindowById(WindowClass::ScenarioGenerateLandscape, 0);
}

/**
 * Open the construction toolbar of a category, closing any other hub, flyout or toolbar.
 * @param category The category.
 */
static void OpenBuildCategory(BuildCategory category)
{
	if (!IsBuildCategoryAvailable(category)) return;

	CloseMobileFlyouts();
	CloseMobileSheet();
	CloseConstructionToolbars();

	switch (category) {
		case BuildCategory::Rail: ShowBuildRailToolbar(_last_built_railtype); break;
		case BuildCategory::Road: ShowBuildRoadToolbar(_last_built_roadtype); break;
		case BuildCategory::Tram: ShowBuildRoadToolbar(_last_built_tramtype); break;
		case BuildCategory::Water: ShowBuildDocksToolbar(); break;
		case BuildCategory::Air: ShowBuildAirToolbar(); break;
		case BuildCategory::Landscape: ShowTerraformToolbar(); break;
		default: NOT_REACHED();
	}
	_last_build_category = category;
	SetWindowDirty(WindowClass::MobileDock, 0);
	RelocateMobileWindows();
}

/* --- Status pill --- */

static bool _mobile_paused_away = false; ///< The TrueType skins: the pill says "Paused while you were away" (round 11 design, 3.1).

/** The status pill: pause, fast forward, and the date and money. */
struct MobileStatusWindow : Window {
	bool shown_away = false; ///< The pill was laid out for "Paused while you were away".

	MobileStatusWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
		this->SetWidgetDisabledState(WID_MS_PAUSE, _networking && !_network_server);
		this->SetWidgetDisabledState(WID_MS_FFWD, _networking);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		bool capsule = MobileSkinFloatingShell();
		switch (widget) {
			case WID_MS_PAD_LEFT: size = {capsule ? static_cast<uint>(ScaleGUITrad(4)) : 0u, 0}; return;
			case WID_MS_PAD_TOP: case WID_MS_PAD_BOTTOM: size = {0, capsule ? static_cast<uint>(ScaleGUITrad(4)) : 0u}; return;
			case WID_MS_PAUSE: case WID_MS_FFWD:
				if (capsule) size = {static_cast<uint>(ScaleGUITrad(32)), static_cast<uint>(ScaleGUITrad(32))};
				return;
			default: break;
		}
		if (widget != WID_MS_INFO) return;
		if (capsule) size.height = ScaleGUITrad(32);

		Dimension date = GetStringBoundingBox(GetString(STR_JUST_DATE_LONG, GetParamMaxValue(TimerGameCalendar::DateAtStartOfYear(CalendarTime::MAX_YEAR).base())));
		if (_mobile_paused_away) date = maxdim(date, GetStringBoundingBox(GetString(STR_MOBILE_STATUS_PAUSED_AWAY)));
		Dimension money = GetStringBoundingBox(GetString(STR_JUST_CURRENCY_LONG, GetParamMaxDigits(10)), MobileBoldFont());
		/* Date and money side by side on one line, in every skin (round 9 design, 3.7). */
		size.width = std::max<uint>(size.width, date.width + ScaleGUITrad(7) + money.width + ScaleGUITrad(7) + ScaleGUITrad(11));
		/* Glass and Night: room for the "2 queued" chip while constructions wait (round 10 design, 2). */
		if (capsule && GetMobileBuildQueueSize() > 0) size.width += GetQueueChipWidth() + ScaleGUITrad(8);
	}

	size_t shown_queue = 0; ///< The queue size the pill was laid out for (the chip comes and goes with it).

	/** @return The width of the queue chip. */
	static int GetQueueChipWidth()
	{
		return GetStringBoundingBox(GetString(STR_MOBILE_STATUS_QUEUED_CHIP, GetParamMaxDigits(2))).width + ScaleGUITrad(20);
	}

	mutable std::optional<Rect> queue_chip; ///< Where the queue chip was drawn, in window coordinates, if it was.

	/**
	 * The money line: the company's cash, or why there is none to show.
	 * @param[out] colour Its colour.
	 * @return The text.
	 */
	static std::string GetMoneyText(ExtendedTextColour &colour)
	{
		colour = TextColour::White;
		if (_local_company == COMPANY_SPECTATOR) return GetString(STR_STATUSBAR_SPECTATOR);
		if (_settings_game.difficulty.infinite_money) return GetString(STR_STATUSBAR_INFINITE_MONEY);
		const Company *c = Company::GetIfValid(_local_company);
		if (c == nullptr) return {};
		colour = c->money < 0 ? MobileSkinTextColour(MobileSkinText::Negative, TextColour::Red) : MobileSkinTextColour(MobileSkinText::Money, TextColour::Yellow);
		return GetString(STR_JUST_CURRENCY_LONG, c->money);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MS_INFO) return;

		Rect tr = r.Shrink(ScaleGUITrad(7), 0);
		int line_height = GetCharacterHeight(FontSize::Normal);
		/* One line: the date in text.secondary, then the money (round 8 design 4.1, every skin since round 9). */
		int y = CentreBounds(r.top, r.bottom, line_height);
		bool rtl = _current_text_dir == TD_RTL;
		/* While paused the date reads "Paused", so a game left paused (e.g. by leaving the app) is obvious. */
		std::string date = _pause_mode.Any() ? GetString(_mobile_paused_away ? STR_MOBILE_STATUS_PAUSED_AWAY : STR_MOBILE_STATUS_PAUSED) : GetString(STR_JUST_DATE_LONG, TimerGameCalendar::date);
		/* Constructions waiting for the game to run (round 9 design, 7); Glass and Night show them as a chip. */
		bool chip = MobileSkinFloatingShell() && GetMobileBuildQueueSize() > 0;
		if (_pause_mode.Any() && GetMobileBuildQueueSize() > 0 && !chip) date = GetString(STR_MOBILE_STATUS_PAUSED_QUEUED, GetMobileBuildQueueSize());
		ExtendedTextColour date_colour = _pause_mode.Any() ? ExtendedTextColour{TextColour::Yellow} : MobileSkinTextColour(MobileSkinText::Secondary, TextColour::White);
		int end = DrawString(tr.left, tr.right, y, date, date_colour); // The far end of the date: its right edge, or its left one right to left.
		ExtendedTextColour money_colour{TextColour::White};
		std::string money = GetMoneyText(money_colour);
		/* Money is bold (round 10 design, 9.2). */
		if (rtl) {
			end = DrawString(tr.left, end - ScaleGUITrad(7), y, money, money_colour, AlignmentH::Start, false, MobileBoldFont());
		} else {
			end = DrawString(end + ScaleGUITrad(7), tr.right, y, money, money_colour, AlignmentH::Start, false, MobileBoldFont());
		}

		/* Glass and Night: the queue as a chip after the money (round 10 design, 2); tapping it opens the queue. */
		this->queue_chip.reset();
		if (!chip) return;
		int h = ScaleGUITrad(24);
		int w = GetQueueChipWidth();
		int left = rtl ? end - ScaleGUITrad(8) - w : end + ScaleGUITrad(8);
		Rect c{left, CentreBounds(r.top, r.bottom + 1, h), left + w - 1, CentreBounds(r.top, r.bottom + 1, h) + h - 1};
		DrawMobileQueueChip(c);
		DrawString(c.left, c.right, CentreBounds(c.top, c.bottom + 1, line_height), GetString(STR_MOBILE_STATUS_QUEUED_CHIP, GetMobileBuildQueueSize()), TextColour::White, AlignmentH::Centre);
		this->queue_chip = c; // Widget rectangles are in window coordinates, as click points are.
	}

	void OnPaint() override
	{
		if (!MobileSkinFloatingShell()) {
			this->DrawWidgets();
			return;
		}
		/* Glass and Night: ONE capsule; inside it pause is a round soft button (select while paused), fast-forward
		 * round without fill (select while on), the date and money plain (round 10 design, 2). */
		DrawMobileCapsuleSurface({0, 0, this->width - 1, this->height - 1});
		if (!this->IsWidgetLowered(WID_MS_PAUSE)) {
			const NWidgetBase *pause = this->GetWidget<NWidgetBase>(WID_MS_PAUSE);
			DrawMobileSoftCircle(pause->GetCurrentRect());
		}
		AutoRestoreBackup capsule(_mobile_skin_capsule, true);
		AutoRestoreBackup ghost(_mobile_skin_ghost_buttons, true);
		this->DrawWidgets();
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override;

	/** Keep the toggles in sync with the game, and the money up to date. */
	const IntervalTimer<TimerWindow> refresh_interval = {std::chrono::milliseconds(30), [this](auto) {
		/* The queue chip comes and goes: lay the pill out again. */
		if ((GetMobileBuildQueueSize() > 0) != (this->shown_queue > 0) && MobileSkinFloatingShell()) {
			this->shown_queue = GetMobileBuildQueueSize();
			this->ReInit();
			RelocateMobileWindows();
		}
		this->shown_queue = GetMobileBuildQueueSize();
		/* "Paused while you were away" lasts until the game runs again (round 11 design, 3.1). */
		if (!_pause_mode.Any()) _mobile_paused_away = false;
		if (this->shown_away != _mobile_paused_away) {
			this->shown_away = _mobile_paused_away;
			this->ReInit();
			RelocateMobileWindows();
		}
		if (this->IsWidgetLowered(WID_MS_PAUSE) != _pause_mode.Any()) {
			this->ToggleWidgetLoweredState(WID_MS_PAUSE);
			/* Paused, the button shows what tapping it does: play. */
			this->GetWidget<NWidgetCore>(WID_MS_PAUSE)->SetSprite(_pause_mode.Any() ? SPR_IMG_PLAY_MUSIC : SPR_IMG_PAUSE);
			this->SetWidgetDirty(WID_MS_PAUSE);
			this->SetWidgetDirty(WID_MS_INFO);
		}
		if (this->IsWidgetLowered(WID_MS_FFWD) != (_game_speed != 100)) {
			this->ToggleWidgetLoweredState(WID_MS_FFWD);
			this->SetWidgetDirty(WID_MS_FFWD);
		}
	}};

	const IntervalTimer<TimerWindow> money_interval = {std::chrono::milliseconds(250), [this](auto) {
		this->SetWidgetDirty(WID_MS_INFO);
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_status_widgets = {
	/* Glass and Night: one capsule 40 tall, pause and fast-forward round 32 inside it (round 10 design, 2); the pads
	 * are empty in the other skins. */
	NWidget(NWID_VERTICAL),
		NWidget(WWT_EMPTY, Colours::Invalid, WID_MS_PAD_TOP), SetFill(1, 0),
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MS_PAD_LEFT), SetFill(0, 1),
			NWidget(WWT_IMGBTN, Colours::Grey, WID_MS_PAUSE), SetMinimalSize(40, 40), SetSpriteTip(SPR_IMG_PAUSE, STR_TOOLBAR_TOOLTIP_PAUSE_GAME),
			NWidget(WWT_IMGBTN, Colours::Grey, WID_MS_FFWD), SetMinimalSize(40, 40), SetSpriteTip(SPR_IMG_FASTFORWARD, STR_TOOLBAR_TOOLTIP_FORWARD),
			NWidget(WWT_PUSHBTN, Colours::Grey, WID_MS_INFO), SetMinimalSize(108, 40), SetToolTip(STR_MOBILE_STATUS_INFO_TOOLTIP),
		EndContainer(),
		NWidget(WWT_EMPTY, Colours::Invalid, WID_MS_PAD_BOTTOM), SetFill(1, 0),
	EndContainer(),
};

static WindowDesc _mobile_status_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileStatus, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_status_widgets
);

/* --- Hub sheets --- */

/**
 * Draw the title of a sheet: white, vertically centred, inset from the left edge.
 * @param r The title panel.
 * @param text The title.
 */
void DrawMobileTitle(const Rect &r, std::string_view text)
{
	Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
	/* The TrueType skins: 16 from the sheet's side (round 10 design, 3). */
	if (MobileSkinOneSurface()) tr = r.Shrink(ScaleGUITrad(MOBILE_LIST_INSET), 0);
	/* Window titles are bold (round 10 design, 9.2). */
	FontSize fs = MobileBoldFont();
	DrawString(tr.left, tr.right, CentreBounds(r.top, r.bottom, GetCharacterHeight(fs)), text, TextColour::White, AlignmentH::Start, false, fs);
}

/** The tab window at the top of a hub sheet. */
struct MobileHubTabsWindow : Window {
	MobileHub hub; ///< The hub shown.

	MobileHubTabsWindow(WindowDesc &desc, MobileHub hub) : Window(desc), hub(hub)
	{
		const HubInfo &info = _hubs[to_underlying(hub)];

		this->CreateNestedTree();
		for (WidgetID widget : {WID_MHUB_BACKGROUND, WID_MHUB_CAPTION, WID_MHUB_EXPAND, WID_MHUB_CLOSE}) {
			this->GetWidget<NWidgetCore>(widget)->colour = info.colour;
		}
		for (WidgetID widget = WID_MHUB_TAB_FIRST; widget <= WID_MHUB_TAB_LAST; ++widget) {
			this->GetWidget<NWidgetCore>(widget)->colour = info.colour;
		}
		for (size_t i = 0; i <= WID_MHUB_TAB_LAST - WID_MHUB_TAB_FIRST; ++i) {
			NWidgetCore *nwc = this->GetWidget<NWidgetCore>(WID_MHUB_TAB_FIRST + static_cast<WidgetID>(i));
			if (i < info.tabs.size()) nwc->SetString(info.tabs[i].label);
		}
		this->GetWidget<NWidgetStacked>(WID_MHUB_SEL_TAB5)->SetDisplayedPlane(info.tabs.size() > 4 ? 0 : SZSP_NONE);
		this->UpdateOrientation(false);
		this->FinishInitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	bool portrait = false; ///< Laid out for portrait: the title row has the grabber.

	/**
	 * Lay the title row out for the orientation: in portrait a grabber above the title, which a tap expands or
	 * collapses; no ▲ button any more (round 9 design, 3.4).
	 * @param reinit Whether the window is already initialised and needs re-initialising.
	 */
	void UpdateOrientation(bool reinit)
	{
		this->GetWidget<NWidgetStacked>(WID_MHUB_SEL_EXPAND)->SetDisplayedPlane(SZSP_NONE);
		bool portrait = !IsLandscape();
		if (portrait == this->portrait) return;
		this->portrait = portrait;
		if (reinit) this->ReInit();
	}

	/** @return Height of the grabber's strip above the title in portrait, in pixels. */
	static int GetGrabberStrip()
	{
		return ScaleGUITrad(10);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		/* The TrueType skins: a title row 36 tall, its ✕ round 36 and 8 from the right, inside the sheet (round 10 design, 3). */
		bool one_surface = MobileSkinOneSurface();
		if (widget == WID_MHUB_CAPTION && one_surface) size.height = ScaleGUITrad(36);
		if (widget == WID_MHUB_CAPTION && this->portrait) size.height += GetGrabberStrip();
		if (widget == WID_MHUB_CLOSE) {
			if (one_surface) size = {static_cast<uint>(ScaleGUITrad(36)), static_cast<uint>(ScaleGUITrad(36))};
			this->GetWidget<NWidgetBase>(WID_MHUB_CLOSE)->SetPadding(one_surface && this->portrait ? 10 : 0, one_surface ? 8 : 0, 0, 0);
		}
		if (widget >= WID_MHUB_TAB_FIRST && widget <= WID_MHUB_TAB_LAST && MobileSkinOneSurface()) {
			/* Segments 32 tall, of equal width when the widest fits that many times in the sheet. */
			size.height = ScaleGUITrad(32);
			const HubInfo &info = _hubs[to_underlying(this->hub)];
			uint widest = 0;
			uint total = 0;
			for (size_t i = 0; i < info.tabs.size(); ++i) {
				WidgetID tab = WID_MHUB_TAB_FIRST + static_cast<WidgetID>(i);
				uint w = GetStringBoundingBox(this->GetWidgetString(tab, this->GetWidget<NWidgetCore>(tab)->GetString())).width + padding.width;
				widest = std::max(widest, w);
				total += std::max<uint>(w, ScaleGUITrad(40));
			}
			widest = std::max<uint>(widest, ScaleGUITrad(56));
			int room = GetSheetSlot().Width() - ScaleGUITrad(2 * 12 + 2 * 3);
			/* Equal widths when they fit; else each tab as wide as its label, still in the track (the landscape slot);
			 * only when even that doesn't fit, the whole width without a track. */
			bool equal = static_cast<int>(widest * info.tabs.size()) <= room;
			bool fits = equal || static_cast<int>(total) <= room;
			if (equal) {
				size.width = widest;
			} else if (fits) {
				uint own = GetStringBoundingBox(this->GetWidgetString(widget, this->GetWidget<NWidgetCore>(widget)->GetString())).width + padding.width;
				size.width = std::max<uint>(own, ScaleGUITrad(40));
			}
			/* The segmented control, 12 from the sides, its track padded 3; when the tabs don't fit (the landscape
			 * slot) they take the whole width instead. Set here, as the containers are sized after their tabs. */
			if (widget == WID_MHUB_TAB_FIRST) {
				this->GetWidget<NWidgetBase>(WID_MHUB_TAB_TRACK)->SetPadding(0, fits ? 12 : 0, 0, fits ? 12 : 0);
				this->GetWidget<NWidgetBase>(WID_MHUB_TAB_ROW)->SetPadding(fits ? 3 : 0, fits ? 3 : 0, fits ? 3 : 0, fits ? 3 : 0);
			}
		}
	}

	void Close(int data = 0) override
	{
		CloseSheetContent();
		this->Window::Close(data);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		/* Classic: the open tab is a dark fill with white text, so it's obvious (round 9 design, 2.1.2). */
		if (widget >= WID_MHUB_TAB_FIRST && widget <= WID_MHUB_TAB_LAST && !IsMobileSkinned() && this->IsWidgetLowered(widget)) {
			GfxFillRect(r.Shrink(WidgetDimensions::scaled.bevel), PixelColour{MobileClassicColourIndex(0x3A3A3A)});
			DrawString(r.left, r.right, CentreBounds(r.top, r.bottom, GetCharacterHeight(FontSize::Normal)), this->GetWidget<NWidgetCore>(widget)->GetString(), TextColour::White, AlignmentH::Centre);
			return;
		}
		switch (widget) {
			case WID_MHUB_TAB_TRACK:
				/* The segmented control's track: white 6 %, radius 10 (round 10 design, 3). */
				if (MobileSkinOneSurface() && this->GetWidget<NWidgetBase>(WID_MHUB_TAB_ROW)->padding.top > 0) DrawMobileSegmentTrack(r);
				break;

			case WID_MHUB_CAPTION: {
				Rect title = r;
				if (this->portrait) {
					/* The grabber: 32x4, radius 2, centred above the title. */
					int w = ScaleGUITrad(32);
					int h = std::max(1, ScaleGUITrad(4));
					int x = CentreBounds(r.left, r.right + 1, w);
					int y = r.top + ScaleGUITrad(4);
					DrawMobileGrabber({x, y, x + w - 1, y + h - 1});
					title.top += GetGrabberStrip();
				}
				DrawMobileTitle(title, GetString(_hubs[to_underlying(this->hub)].caption));
				break;
			}

			case WID_MHUB_EXPAND: {
				SpriteID sprite = _sheet.full ? SPR_ARROW_DOWN : SPR_ARROW_UP;
				Dimension d = GetSpriteSize(sprite);
				DrawSprite(sprite, PAL_NONE, CentreBounds(r.left, r.right, d.width), CentreBounds(r.top, r.bottom, d.height));
				break;
			}
		}
	}

	int drag_start_y = 0; ///< Where a drag of the title row began (window coordinates).
	int drag_start_screen_y = 0; ///< The same, on the screen.

	bool OnDragStart(Point pt, WidgetID widget) override
	{
		/* Portrait: the grabber row follows the finger (round 9 design, 3.4); so does a vertical drag on the tabs, and a
		 * swipe never switches tabs (round 10 design, 9.6). */
		bool tabs = (widget >= WID_MHUB_TAB_FIRST && widget <= WID_MHUB_TAB_LAST) || widget == WID_MHUB_TAB_TRACK || widget == WID_MHUB_TAB_ROW;
		if (!this->portrait || (widget != WID_MHUB_CAPTION && !tabs)) return false;
		this->drag_start_y = pt.y;
		this->drag_start_screen_y = pt.y + this->top; // The window moves with the finger: measure on the screen.
		return true;
	}

	void OnLongPressMove(Point pt) override
	{
		/* The sheet follows the finger; where it ends is decided on lift. */
		int moved = pt.y + this->top - this->drag_start_screen_y;
		if (moved == _sheet.drag) return;
		_sheet.drag = moved;
		RelocateMobileWindows();
	}

	void OnLongPressEnd(Point pt, bool cancelled) override
	{
		int moved = pt.y + this->top - this->drag_start_screen_y;
		_sheet.drag = 0;
		if (cancelled) {
			RelocateMobileWindows();
			return;
		}
		int step = ScaleGUITrad(40);
		if (moved < -step) {
			/* Up: the full sheet. */
			_sheet.full = true;
		} else if (moved > step && _sheet.full) {
			/* Down from full: the half sheet. */
			_sheet.full = false;
		} else if (moved > step) {
			/* Down from half: away. */
			this->Close();
			RelocateMobileWindows();
			return;
		}
		/* A short drag springs back to where it was. */
		RelocateMobileWindows();
		this->SetDirty();
	}

	void OnPaint() override
	{
		uint8_t current = _last_hub_tab[to_underlying(this->hub)];
		bool showing_tab = GetSheetContent() != nullptr && _hubs[to_underlying(this->hub)].tabs[current].Shows(GetSheetContent()->window_class);
		for (WidgetID widget = WID_MHUB_TAB_FIRST; widget <= WID_MHUB_TAB_LAST; ++widget) {
			this->SetWidgetLoweredState(widget, showing_tab && widget - WID_MHUB_TAB_FIRST == current);
		}
		this->DrawWidgets();
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MHUB_CLOSE:
				this->Close();
				break;

			case WID_MHUB_CAPTION:
				/* Portrait: a tap on the title row expands or collapses the sheet. */
				if (!this->portrait) break;
				[[fallthrough]];
			case WID_MHUB_EXPAND:
				_sheet.full = !_sheet.full;
				RelocateMobileWindows();
				this->SetDirty();
				break;

			default:
				if (widget >= WID_MHUB_TAB_FIRST && widget <= WID_MHUB_TAB_LAST) this->OpenTab(widget - WID_MHUB_TAB_FIRST);
				break;
		}
	}

	/**
	 * Show a tab in the sheet slot.
	 * @param index Tab to show.
	 */
	void OpenTab(uint index)
	{
		const HubInfo &info = _hubs[to_underlying(this->hub)];
		if (index >= info.tabs.size()) return;
		_last_hub_tab[to_underlying(this->hub)] = index;
		OpenSheetContent(info.tabs[index].content, info.tabs[index].open, info.tabs[index].matches);
		this->SetDirty();
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		/* The Vehicles hub's tabs count the company's vehicles: "Trains 3" (round 8 design, 3.1). */
		if (this->hub == MobileHub::Vehicles && widget >= WID_MHUB_TAB_FIRST && widget <= WID_MHUB_TAB_FIRST + 3) {
			if (const Company *c = Company::GetIfValid(_local_company); c != nullptr) {
				VehicleType type = static_cast<VehicleType>(widget - WID_MHUB_TAB_FIRST);
				return GetString(STR_MOBILE_TAB_COUNT, stringid, c->group_all[type].num_vehicle);
			}
		}
		return this->Window::GetWidgetString(widget, stringid);
	}

	/** Reflect the content being closed by its own close box. */
	const IntervalTimer<TimerWindow> refresh_interval = {std::chrono::milliseconds(250), [this](auto) {
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_hub_tabs_widgets = {
	NWidget(WWT_PANEL, Colours::Grey, WID_MHUB_BACKGROUND),
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_PANEL, Colours::Grey, WID_MHUB_CAPTION), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MHUB_SEL_EXPAND),
				NWidget(WWT_PUSHBTN, Colours::Grey, WID_MHUB_EXPAND), SetMinimalSize(40, 40), SetToolTip(STR_MOBILE_HUB_EXPAND_TOOLTIP),
			EndContainer(),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MHUB_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_MOBILE_HUB_CLOSE_TOOLTIP),
		EndContainer(),
		NWidget(WWT_PANEL, Colours::Grey, WID_MHUB_TAB_TRACK), SetFill(1, 0), SetResize(1, 0),
			NWidget(NWID_HORIZONTAL, {}, WID_MHUB_TAB_ROW),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MHUB_TAB_FIRST + 0), SetMinimalSize(56, 40), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MHUB_TAB_FIRST + 1), SetMinimalSize(56, 40), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MHUB_TAB_FIRST + 2), SetMinimalSize(56, 40), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MHUB_TAB_FIRST + 3), SetMinimalSize(56, 40), SetFill(1, 0), SetResize(1, 0),
				NWidget(NWID_SELECTION, Colours::Invalid, WID_MHUB_SEL_TAB5),
					NWidget(WWT_TEXTBTN, Colours::Grey, WID_MHUB_TAB_FIRST + 4), SetMinimalSize(56, 40), SetFill(1, 0), SetResize(1, 0),
				EndContainer(),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_hub_tabs_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileHubTabs, WindowClass::None,
	{WindowDefaultFlag::NoFocus},
	_nested_mobile_hub_tabs_widgets
);

/**
 * Open a hub sheet on its last shown tab, or close it when it is already open.
 * @param hub The hub.
 */
static void ToggleMobileHub(MobileHub hub)
{
	CloseMobileFlyouts();

	const MobileHubTabsWindow *open = dynamic_cast<MobileHubTabsWindow *>(FindWindowById(WindowClass::MobileHubTabs, 0));
	bool was_open = open != nullptr && open->hub == hub;
	CloseMobileSheet();
	if (was_open) return;

	CloseConstructionToolbars();
	MobileHubTabsWindow *w = new MobileHubTabsWindow(_mobile_hub_tabs_desc, hub);
	w->OpenTab(_last_hub_tab[to_underlying(hub)]);
	SetWindowDirty(WindowClass::MobileDock, 0);
}

/**
 * Show the hub of the company on a given tab.
 * @param hub The hub.
 * @param tab The tab.
 */
static void ShowMobileHubTab(MobileHub hub, uint8_t tab)
{
	_last_hub_tab[to_underlying(hub)] = tab;
	MobileHubTabsWindow *open = dynamic_cast<MobileHubTabsWindow *>(FindWindowById(WindowClass::MobileHubTabs, 0));
	if (open != nullptr && open->hub == hub) {
		open->OpenTab(tab);
		return;
	}
	ToggleMobileHub(hub);
}

/**
 * Open the current tab of the open hub again, e.g. after the Graphs tab's graph was changed.
 * @return \c false when no hub is open.
 */
bool MobileReopenHubTab()
{
	MobileHubTabsWindow *open = dynamic_cast<MobileHubTabsWindow *>(FindWindowById(WindowClass::MobileHubTabs, 0));
	if (open == nullptr) return false;
	open->OpenTab(_last_hub_tab[to_underlying(open->hub)]);
	return true;
}

/**
 * Show the local company's finances as the Company hub's Finances tab, so the window opened from anywhere (the
 * year-end popup, a hotkey) lands in the sheet slot rather than floating.
 * @return \c false when the hub itself is opening the tab: the caller then makes the window.
 */
bool MobileShowFinancesInHub()
{
	if (_opening_sheet_content || _local_company == COMPANY_SPECTATOR) return false;
	ShowMobileHubTab(MobileHub::Company, 0);
	return true;
}


void MobileStatusWindow::OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count)
{
	switch (widget) {
		case WID_MS_PAUSE:
			if (Command<Commands::Pause>::Post(PauseMode::Normal, _pause_mode.None())) SndConfirmBeep();
			break;

		case WID_MS_FFWD:
			ChangeGameSpeed(_game_speed == 100);
			SndClickBeep();
			break;

		case WID_MS_INFO:
			/* While constructions wait, the pill shows them (round 9 design, 7); with a chip, only the chip does. */
			if (GetMobileBuildQueueSize() > 0 && (!this->queue_chip.has_value() || this->queue_chip->Contains(pt))) {
				ShowMobileBuildQueue();
				break;
			}
			if (_local_company != COMPANY_SPECTATOR) ShowMobileHubTab(MobileHub::Company, 0);
			break;
	}
}

/* --- Build flyout --- */

/** The flyout picking a construction category. */
struct MobileBuildMenuWindow : Window {
	static constexpr int RAILTYPE_ROW_HEIGHT = 40; ///< Height of a rail (or road) type row, in GUI pixels at 1x.

	/** A rail or road type in the list below the categories. */
	struct TypeRow {
		int type; ///< The RailType or RoadType.
		SpriteID sprite; ///< Its icon.
		StringID name; ///< Its name.
		Money cost; ///< Its cost per piece.
		bool available; ///< Whether the company can build it.
	};

	Window *toolbar; ///< The construction toolbar this was opened from, if any.
	std::vector<TypeRow> types; ///< Types listed: rail types for the rail toolbar, road or tram types for the road toolbar.
	bool road = false; ///< The types are road (or tram) types.

	MobileBuildMenuWindow(WindowDesc &desc, Window *toolbar = nullptr) : Window(desc), toolbar(toolbar)
	{
		const Company *company = Company::GetIfValid(_local_company);
		bool construction = toolbar != nullptr && toolbar->window_class == WindowClass::BuildToolbar;
		if (construction && toolbar->window_number == TransportType::Rail) {
			RailTypes used = GetRailTypes(true);
			used.Reset(_railtypes_hidden_mask);
			for (RailType rt : _sorted_railtypes) {
				if (!used.Test(rt)) continue;
				const RailTypeInfo *rti = GetRailTypeInfo(rt);
				this->types.push_back({rt, rti->gui_sprites.build_x_rail, rti->strings.menu_text, RailBuildCost(rt), company != nullptr && company->avail_railtypes.Test(rt)});
			}
		} else if (construction && toolbar->window_number == TransportType::Road) {
			/* Road types, or tram types, as the toolbar builds. */
			this->road = true;
			RoadTramType rtt = GetRoadTramType(GetCurrentRoadType());
			RoadTypes used = GetRoadTypes(true);
			used.Reset(_roadtypes_hidden_mask);
			for (RoadType rt : _sorted_roadtypes) {
				if (!used.Test(rt) || GetRoadTramType(rt) != rtt) continue;
				const RoadTypeInfo *rti = GetRoadTypeInfo(rt);
				this->types.push_back({rt, rti->gui_sprites.build_x_road, rti->strings.menu_text, RoadBuildCost(rt), company != nullptr && company->avail_roadtypes.Test(rt)});
			}
		}

		this->CreateNestedTree();
		this->GetWidget<NWidgetStacked>(WID_MB_SEL_RAILTYPES)->SetDisplayedPlane(this->types.empty() ? SZSP_NONE : 0);
		this->FinishInitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
		for (BuildCategory c = BuildCategory::Rail; c != BuildCategory::End; c = static_cast<BuildCategory>(to_underlying(c) + 1)) {
			this->SetWidgetDisabledState(WID_MB_RAIL + to_underlying(c), !IsBuildCategoryAvailable(c));
		}
		if (toolbar != nullptr) this->LowerWidget(WID_MB_RAIL + to_underlying(_last_build_category == BuildCategory::End ? BuildCategory::Rail : _last_build_category));
	}

	/**
	 * Is a listed type the one the toolbar builds now?
	 * @param row The type.
	 * @return \c true for the current type.
	 */
	bool IsCurrent(const TypeRow &row) const
	{
		return this->road ? row.type == GetCurrentRoadType() : row.type == GetCurrentRailType();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget != WID_MB_RAILTYPES) return;
		/* As wide as the longest row, so NewGRF type names aren't cut; at most the visible map width less 16. */
		uint longest = 0;
		for (const TypeRow &row : this->types) {
			uint width = GetSpriteSize(row.sprite).width + GetStringBoundingBox(row.name).width +
					GetStringBoundingBox(GetString(STR_JUST_CURRENCY_SHORT, row.cost)).width + 2 * WidgetDimensions::scaled.hsep_wide;
			longest = std::max(longest, width);
		}
		longest += WidgetDimensions::scaled.framerect.Horizontal() + padding.width;
		Rect map = GetMobileVisibleMapRect();
		uint cap = std::max<int>(ScaleGUITrad(176), map.Width() - ScaleGUITrad(16));
		size.width = std::max<uint>(size.width, std::min(std::max<uint>(longest, ScaleGUITrad(176)), cap));
		size.height = ScaleGUITrad(RAILTYPE_ROW_HEIGHT) * std::max<size_t>(1, this->types.size());
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		static const StringID labels[] = {STR_MOBILE_BUILD_RAIL, STR_MOBILE_BUILD_ROAD, STR_MOBILE_BUILD_TRAM, STR_MOBILE_BUILD_WATER, STR_MOBILE_BUILD_AIRPORT, STR_MOBILE_BUILD_LANDSCAPE};
		if (widget == WID_MB_RAILTYPES) {
			int row_height = ScaleGUITrad(RAILTYPE_ROW_HEIGHT);
			Rect row = r.WithHeight(row_height).Shrink(WidgetDimensions::scaled.framerect.left, 0);
			for (const TypeRow &type : this->types) {
				if (this->IsCurrent(type)) GfxFillRect(row, GetColourGradient(Colours::Grey, Shade::Lighter));
				Dimension icon = GetSpriteSize(type.sprite);
				DrawSprite(type.sprite, type.available ? PAL_NONE : PALETTE_TO_GREY, row.left, CentreBounds(row.top, row.bottom, icon.height));
				Rect text = row.Indent(icon.width + WidgetDimensions::scaled.hsep_wide, false);
				int y = CentreBounds(row.top, row.bottom, GetCharacterHeight(FontSize::Normal));
				TextColour colour = type.available ? TextColour::Black : TextColour::Grey;
				std::string cost = GetString(STR_JUST_CURRENCY_SHORT, type.cost);
				int cost_width = DrawString(text.left, text.right, y, cost, colour, AlignmentH::End);
				DrawString(text.left, cost_width - WidgetDimensions::scaled.hsep_wide, y, type.name, colour);
				row = row.Translate(0, row_height);
			}
			return;
		}
		if (widget < WID_MB_RAIL || widget > WID_MB_LANDSCAPE) return;
		DrawMobileIconButton(r, GetBuildCategorySprite(static_cast<BuildCategory>(widget - WID_MB_RAIL)), labels[widget - WID_MB_RAIL], this->IsWidgetLowered(widget), this->IsWidgetDisabled(widget));
	}

	void OnClick(Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_MB_RAILTYPES) {
			const NWidgetBase *list = this->GetWidget<NWidgetBase>(WID_MB_RAILTYPES);
			size_t index = (pt.y - list->pos_y) / ScaleGUITrad(RAILTYPE_ROW_HEIGHT);
			if (index >= this->types.size() || !this->types[index].available) return;
			int type = this->types[index].type;
			bool road = this->road;
			this->Close();
			/* Switch the open toolbar to the type; the tool and any selection in review stay. */
			if (road) {
				RoadType rt = static_cast<RoadType>(type);
				if (RoadTypeIsRoad(rt)) {
					_last_built_roadtype = rt;
				} else {
					_last_built_tramtype = rt;
				}
				ShowBuildRoadToolbar(rt);
			} else {
				_last_built_railtype = static_cast<RailType>(type);
				ShowBuildRailToolbar(static_cast<RailType>(type));
			}
			return;
		}
		if (widget < WID_MB_RAIL || widget > WID_MB_LANDSCAPE) return;
		BuildCategory category = static_cast<BuildCategory>(widget - WID_MB_RAIL);
		/* The category of the open toolbar just closes the flyout. */
		if (this->toolbar != nullptr) {
			bool same = false;
			if (this->toolbar->window_class == WindowClass::ScenarioGenerateLandscape) {
				same = category == BuildCategory::Landscape;
			} else if (this->toolbar->window_number == TransportType::Rail) {
				same = category == BuildCategory::Rail;
			} else if (this->toolbar->window_number == TransportType::Road) {
				same = category == (RoadTypeIsRoad(GetCurrentRoadType()) ? BuildCategory::Road : BuildCategory::Tram);
			} else if (this->toolbar->window_number == TransportType::Water) {
				same = category == BuildCategory::Water;
			} else if (this->toolbar->window_number == TransportType::Air) {
				same = category == BuildCategory::Air;
			}
			if (same) {
				this->Close();
				return;
			}
		}
		OpenBuildCategory(category);
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_build_menu_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_VERTICAL), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(NWID_HORIZONTAL), SetPIP(0, 4, 0),
				NWidget(WWT_PUSHBTN, Colours::Grey, WID_MB_RAIL), SetMinimalSize(56, 48), SetToolTip(STR_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TRACK),
				NWidget(WWT_PUSHBTN, Colours::Grey, WID_MB_ROAD), SetMinimalSize(56, 48), SetToolTip(STR_TOOLBAR_TOOLTIP_BUILD_ROADS),
				NWidget(WWT_PUSHBTN, Colours::Grey, WID_MB_TRAM), SetMinimalSize(56, 48), SetToolTip(STR_TOOLBAR_TOOLTIP_BUILD_TRAMWAYS),
			EndContainer(),
			NWidget(NWID_HORIZONTAL), SetPIP(0, 4, 0),
				NWidget(WWT_PUSHBTN, Colours::Grey, WID_MB_WATER), SetMinimalSize(56, 48), SetToolTip(STR_TOOLBAR_TOOLTIP_BUILD_SHIP_DOCKS),
				NWidget(WWT_PUSHBTN, Colours::Grey, WID_MB_AIR), SetMinimalSize(56, 48), SetToolTip(STR_TOOLBAR_TOOLTIP_BUILD_AIRPORTS),
				NWidget(WWT_PUSHBTN, Colours::Grey, WID_MB_LANDSCAPE), SetMinimalSize(56, 48), SetToolTip(STR_TOOLBAR_TOOLTIP_LANDSCAPING),
			EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MB_SEL_RAILTYPES),
				NWidget(WWT_INSET, Colours::Grey, WID_MB_RAILTYPES), SetFill(1, 0), SetToolTip(STR_MOBILE_BUILD_RAILTYPE_TOOLTIP), EndContainer(),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_build_menu_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileBuildMenu, WindowClass::None,
	{},
	_nested_mobile_build_menu_widgets
);

/* --- Build sheet --- */

/** What a tile of the Build sheet opens. */
/** One entry of the Build sheet (round 9 design, 4): a type, a kind of construction, or a recent type and tool. */
struct BuildSheetEntry {
	StringID section; ///< The section it's in.
	std::string name; ///< Its name.
	std::string description; ///< One line on what it is for.
	SpriteID sprite; ///< Its icon.
	BuildCategory category; ///< The toolbar it opens.
	int type = -1; ///< The rail, road or tram type, or -1.
	WidgetID tool = INVALID_WIDGET; ///< A tool to select in the toolbar, or INVALID_WIDGET.
	std::string_view mono{}; ///< Its mono icon for the skins that use them, or empty for the sprite.
	bool highlight = false; ///< The last one used: drawn in the selection colour.
};

/** A recently used type and tool, for the Build sheet's Recent section. */
struct MobileRecentTool {
	BuildCategory category; ///< The toolbar.
	int type; ///< The rail, road or tram type, or -1.
	WidgetID tool; ///< The tool.
	StringID label; ///< The tool's name.

	bool operator==(const MobileRecentTool &other) const { return this->category == other.category && this->type == other.type && this->tool == other.tool; }
};

static std::vector<MobileRecentTool> _mobile_recent_tools; ///< The last two type and tool pairs, newest first.

/**
 * A construction toolbar picked a tool: remember it, with the toolbar's type, for the Build sheet's Recent section.
 * @param toolbar The toolbar.
 * @param tool The tool.
 */
void NoteMobileRecentTool(const Window *toolbar, WidgetID tool)
{
	StringID label = GetMobileToolLabel(toolbar, tool);
	if (label == STR_NULL) return;
	MobileRecentTool recent{BuildCategory::Rail, -1, tool, label};
	if (toolbar->window_class == WindowClass::ScenarioGenerateLandscape) {
		recent.category = BuildCategory::Landscape;
	} else {
		switch (static_cast<TransportType>(toolbar->window_number)) {
			case TransportType::Rail: recent.category = BuildCategory::Rail; recent.type = _last_built_railtype; break;
			case TransportType::Road:
				recent.category = IsMobileTramToolbar() ? BuildCategory::Tram : BuildCategory::Road;
				recent.type = IsMobileTramToolbar() ? _last_built_tramtype : _last_built_roadtype;
				break;
			case TransportType::Water: recent.category = BuildCategory::Water; break;
			case TransportType::Air: recent.category = BuildCategory::Air; break;
			default: return;
		}
	}
	if (!_mobile_recent_tools.empty() && _mobile_recent_tools.front() == recent) return;
	std::erase(_mobile_recent_tools, recent);
	_mobile_recent_tools.insert(_mobile_recent_tools.begin(), recent);
	if (_mobile_recent_tools.size() > 2) _mobile_recent_tools.resize(2);
}

/** The Build sheet, version 2 (round 9 design, 4): rows of types and kinds of construction, recent ones first. */
struct MobileBuildSheetWindow : Window {
	static constexpr int ROW_HEIGHT = 48; ///< Height of an entry.
	static constexpr int HEADER_HEIGHT = 28; ///< Height of a section's header.
	static constexpr int GAP = 6; ///< Space between entries.
	static constexpr int ICON = 24; ///< The icon box.
	std::vector<BuildSheetEntry> entries; ///< The entries, section by section.
	std::vector<std::pair<StringID, std::string>> missing; ///< Per section: the types not yet available, as one line.
	Scrollbar *vscroll = nullptr;

	MobileBuildSheetWindow(WindowDesc &desc) : Window(desc)
	{
		this->BuildEntries();
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MBS_SCROLL);
		this->FinishInitNested(0);
		this->vscroll->SetStepSize(GetCharacterHeight(FontSize::Normal));
	}

	void Close(int data = 0) override
	{
		_sheet.full = false;
		this->Window::Close(data);
	}

	/**
	 * The mono icon of an entry: the base rail, road and tram types have their own; NewGRF types keep their sprites.
	 * @param e The entry.
	 * @return The icon, or empty.
	 */
	static std::string_view GetEntryMonoIcon(const BuildSheetEntry &e)
	{
		if (e.category == BuildCategory::Rail && e.type >= 0 && e.tool == INVALID_WIDGET) {
			RailTypeLabel label = GetRailTypeInfo(static_cast<RailType>(e.type))->label;
			if (label == RAILTYPE_LABEL_RAIL) return "railway";
			if (label == RAILTYPE_LABEL_ELECTRIC) return "electrified";
			if (label == RAILTYPE_LABEL_MONO) return "monorail";
			if (label == RAILTYPE_LABEL_MAGLEV) return "maglev";
			return {};
		}
		if ((e.category == BuildCategory::Road || e.category == BuildCategory::Tram) && e.tool == INVALID_WIDGET) {
			if (e.type == ROADTYPE_ROAD) return "road";
			if (e.type == ROADTYPE_TRAM) return "tram";
			return {};
		}
		if (e.sprite == SPR_IMG_LANDSCAPING) return "raise";
		return MobileMonoIcon(e.sprite);
	}

	/** @return The line on what a rail type is for, or an empty string for NewGRF types. */
	static std::string GetRailDescription(const RailTypeInfo *rti)
	{
		if (rti->label == RAILTYPE_LABEL_RAIL) return GetString(STR_MOBILE_BUILD_SHEET_DESC_RAIL);
		if (rti->label == RAILTYPE_LABEL_ELECTRIC) return GetString(STR_MOBILE_BUILD_SHEET_DESC_ELRL);
		if (rti->label == RAILTYPE_LABEL_MONO) return GetString(STR_MOBILE_BUILD_SHEET_DESC_MONO);
		if (rti->label == RAILTYPE_LABEL_MAGLEV) return GetString(STR_MOBILE_BUILD_SHEET_DESC_MGLV);
		return {};
	}

	/** List the entries: recent first, then the available types and the other kinds of construction. */
	void BuildEntries()
	{
		this->entries.clear();
		this->missing.clear();
		const Company *c = Company::GetIfValid(_local_company);

		/* Recent: the last two type and tool pairs; the newest is the last used. */
		bool first = true;
		for (const MobileRecentTool &recent : _mobile_recent_tools) {
			if (!IsBuildCategoryAvailable(recent.category)) continue;
			BuildSheetEntry e{STR_MOBILE_BUILD_SHEET_H_RECENT, {}, {}, SPR_IMG_AUTORAIL, recent.category, recent.type, recent.tool};
			std::string type_name;
			switch (recent.category) {
				case BuildCategory::Rail: {
					const RailTypeInfo *rti = GetRailTypeInfo(static_cast<RailType>(recent.type));
					type_name = GetString(rti->strings.name);
					e.sprite = rti->gui_sprites.auto_rail;
					break;
				}
				case BuildCategory::Road: case BuildCategory::Tram: {
					const RoadTypeInfo *rti = GetRoadTypeInfo(static_cast<RoadType>(recent.type));
					type_name = GetString(rti->strings.name);
					e.sprite = rti->gui_sprites.auto_road;
					break;
				}
				case BuildCategory::Water: type_name = GetString(STR_MOBILE_BUILD_SHEET_WATER); e.sprite = SPR_IMG_BUILD_CANAL; break;
				case BuildCategory::Air: type_name = GetString(STR_MOBILE_BUILD_SHEET_AIRPORT); e.sprite = SPR_IMG_AIRPORT; break;
				default: type_name = GetString(STR_MOBILE_BUILD_SHEET_LANDSCAPING); e.sprite = SPR_IMG_LANDSCAPING; break;
			}
			e.name = GetString(STR_MOBILE_BUILD_SHEET_RECENT_ITEM, type_name, recent.label);
			if (first) e.description = GetString(STR_MOBILE_BUILD_SHEET_LAST_USED);
			e.highlight = first;
			first = false;
			this->entries.push_back(std::move(e));
		}

		/* Rail: the types the desktop's dropdown lists; the greyed ones as one line. */
		RailTypes rail = GetRailTypes(true);
		rail.Reset(_railtypes_hidden_mask);
		std::string later;
		for (RailType rt : _sorted_railtypes) {
			if (!rail.Test(rt)) continue;
			const RailTypeInfo *rti = GetRailTypeInfo(rt);
			if (c == nullptr || !c->avail_railtypes.Test(rt)) {
				if (!later.empty()) later += ", ";
				later += GetString(rti->strings.name);
				continue;
			}
			this->entries.push_back({STR_MOBILE_BUILD_SHEET_H_RAIL, GetString(rti->strings.name), GetRailDescription(rti), rti->gui_sprites.auto_rail, BuildCategory::Rail, rt});
		}
		if (!later.empty()) this->missing.emplace_back(STR_MOBILE_BUILD_SHEET_H_RAIL, GetString(STR_MOBILE_BUILD_SHEET_NOT_YET, later));

		/* Road and tram, the same way. */
		RoadTypes road = GetRoadTypes(true);
		road.Reset(_roadtypes_hidden_mask);
		later.clear();
		for (RoadTramType rtt : {RoadTramType::Road, RoadTramType::Tram}) {
			for (RoadType rt : _sorted_roadtypes) {
				if (!road.Test(rt) || GetRoadTramType(rt) != rtt) continue;
				const RoadTypeInfo *rti = GetRoadTypeInfo(rt);
				if (c == nullptr || !c->avail_roadtypes.Test(rt)) {
					if (!later.empty()) later += ", ";
					later += GetString(rti->strings.name);
					continue;
				}
				std::string what = rt == ROADTYPE_ROAD ? GetString(STR_MOBILE_BUILD_SHEET_DESC_ROAD) : (rt == ROADTYPE_TRAM ? GetString(STR_MOBILE_BUILD_SHEET_DESC_TRAM) : std::string{});
				this->entries.push_back({STR_MOBILE_BUILD_SHEET_H_ROAD, GetString(rti->strings.name), what, rti->gui_sprites.auto_road, rtt == RoadTramType::Road ? BuildCategory::Road : BuildCategory::Tram, rt});
			}
		}
		if (!later.empty()) this->missing.emplace_back(STR_MOBILE_BUILD_SHEET_H_ROAD, GetString(STR_MOBILE_BUILD_SHEET_NOT_YET, later));

		/* Water, air, land: one entry each; their tools are inside. */
		this->entries.push_back({STR_MOBILE_BUILD_SHEET_H_OTHER, GetString(STR_MOBILE_BUILD_SHEET_WATER), GetString(STR_MOBILE_BUILD_SHEET_DESC_WATER), SPR_IMG_BUILD_CANAL, BuildCategory::Water});
		this->entries.push_back({STR_MOBILE_BUILD_SHEET_H_OTHER, GetString(STR_MOBILE_BUILD_SHEET_AIRPORT), GetString(STR_MOBILE_BUILD_SHEET_DESC_AIRPORTS), SPR_IMG_AIRPORT, BuildCategory::Air});
		this->entries.push_back({STR_MOBILE_BUILD_SHEET_H_OTHER, GetString(STR_MOBILE_BUILD_SHEET_LANDSCAPING), GetString(STR_MOBILE_BUILD_SHEET_DESC_LANDSCAPING), SPR_IMG_LANDSCAPING, BuildCategory::Landscape});
		this->entries.push_back({STR_MOBILE_BUILD_SHEET_H_OTHER, GetString(STR_MOBILE_BUILD_SHEET_TREES), GetString(STR_MOBILE_BUILD_SHEET_DESC_TREES), SPR_IMG_PLANTTREES, BuildCategory::Landscape, -1, WID_TT_PLANT_TREES});
		std::erase_if(this->entries, [](const BuildSheetEntry &e) { return !IsBuildCategoryAvailable(e.category); });
		for (BuildSheetEntry &e : this->entries) e.mono = GetEntryMonoIcon(e);
	}

	/** @return Entries per row: 2 in portrait, 1 in the landscape sheet slot (round 9 design, 4). */
	int GetColumns() const
	{
		return IsMobileLandscapeLayout() ? 1 : 2;
	}

	/** Layout of the content: headers, entries and the "not yet available" lines, relative to its top. */
	struct Layout {
		std::vector<std::pair<int, StringID>> headers; ///< Each section's header: its top and title.
		std::vector<Rect> rects; ///< Each entry's rectangle.
		std::vector<std::pair<int, std::string>> notes; ///< The "not yet available" lines: top and text.
		int height = 0; ///< The whole height.
	};

	/**
	 * Lay the content out.
	 * @param width The list's inner width.
	 * @return The layout.
	 */
	Layout LayoutEntries(int width) const
	{
		Layout l;
		int cols = this->GetColumns();
		int gap = ScaleGUITrad(GAP);
		int tw = (width - (cols - 1) * gap) / cols;
		int th = ScaleGUITrad(ROW_HEIGHT);
		int line = GetCharacterHeight(FontSize::Normal);
		int y = 0;
		int col = 0;
		StringID section = STR_NULL;
		auto end_section = [&]() {
			if (col != 0) y += th + gap;
			col = 0;
			for (const auto &[s, text] : this->missing) {
				if (s != section) continue;
				l.notes.emplace_back(y, text);
				y += line + gap;
			}
		};
		for (const BuildSheetEntry &e : this->entries) {
			if (e.section != section) {
				if (section != STR_NULL) end_section();
				l.headers.emplace_back(y, e.section);
				y += ScaleGUITrad(HEADER_HEIGHT);
				section = e.section;
			}
			int x = (_current_text_dir == TD_RTL) ? width - (col + 1) * tw - col * gap : col * (tw + gap);
			l.rects.push_back({x, y, x + tw - 1, y + th - 1});
			if (++col == cols) {
				col = 0;
				y += th + gap;
			}
		}
		end_section();
		l.height = y + gap;
		return l;
	}

	/** @return The height of the content. */
	int GetContentHeight() const
	{
		const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MBS_LIST);
		return this->LayoutEntries(nwid->current_x - 2 * ScaleGUITrad(MOBILE_TEXT_INSET)).height;
	}

	/** @return How tall the whole sheet wants to be: the title and all its content (portrait: as tall as its content). */
	int GetWantedHeight() const
	{
		const NWidgetBase *title = this->GetWidget<NWidgetBase>(WID_MBS_TITLE);
		return static_cast<int>(title->current_y) + this->GetContentHeight() + ScaleGUITrad(GAP);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		if (widget == WID_MBS_TITLE) size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
		if (widget == WID_MBS_LIST) {
			fill.height = resize.height = 1;
			size.height = ScaleGUITrad(HEADER_HEIGHT + ROW_HEIGHT);
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacityFromWidget(this, WID_MBS_LIST);
		this->vscroll->SetCount(this->GetContentHeight());
	}

	/**
	 * Draw an entry: its icon box on the start side, the name (bold where the font has it) and its line.
	 * @param e The entry.
	 * @param r Its rectangle.
	 */
	void DrawEntry(const BuildSheetEntry &e, const Rect &r) const
	{
		/* The last used entry is in the selection colour; Classic has no such token: a dark fill, white text. */
		bool classic_select = e.highlight && !IsMobileSkinned();
		if (e.highlight || !MobileSkinDrawSoftRow(r)) {
			AutoRestoreBackup select(_mobile_skin_lowered_select, true);
			DrawFrameRect(r, Colours::Grey, e.highlight ? FrameFlags{FrameFlag::Lowered} : FrameFlags{});
		}
		if (classic_select) GfxFillRect(r.Shrink(WidgetDimensions::scaled.bevel), PixelColour{MobileClassicColourIndex(0x3A3A3A)});
		TextColour name_colour = classic_select ? TextColour::White : TextColour::Black;
		bool rtl = _current_text_dir == TD_RTL;
		Rect inner = r.Shrink(ScaleGUITrad(10), 0);
		Rect icon = inner.WithWidth(ScaleGUITrad(ICON), rtl);
		icon = icon.WithY(CentreBounds(r.top, r.bottom + 1, ScaleGUITrad(ICON)), CentreBounds(r.top, r.bottom + 1, ScaleGUITrad(ICON)) + ScaleGUITrad(ICON) - 1);
		bool mono = !e.mono.empty() && IsMobileSkinned() && GetMobileSkin().mono_icons && HasMobileIcon(e.mono);
		if (!mono || !MobileSkinDrawMonoIcon(e.mono, icon, 20, e.highlight, false)) {
			Dimension d = GetSpriteSize(e.sprite);
			DrawSprite(e.sprite, PAL_NONE, CentreBounds(icon.left, icon.right + 1, d.width), CentreBounds(icon.top, icon.bottom + 1, d.height));
		}
		Rect text = inner.Indent(ScaleGUITrad(ICON) + ScaleGUITrad(10), rtl);
		int line = GetCharacterHeight(FontSize::Normal);
		int small = GetCharacterHeight(FontSize::Small);
		bool two = !e.description.empty();
		int top = CentreBounds(r.top, r.bottom + 1, line + (two ? small : 0));
		DrawString(text.left, text.right, top, e.name, name_colour);
		if (two) DrawString(text.left, text.right, top + line, e.description, classic_select ? ExtendedTextColour{TextColour::Silver} : (e.highlight ? ExtendedTextColour{TextColour::White} : MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Grey)), AlignmentH::Start, false, FontSize::Small);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_MBS_TITLE) {
			DrawMobileTitle(r, GetString(STR_MOBILE_BUILD_SHEET_TITLE));
			return;
		}
		if (widget != WID_MBS_LIST) return;

		Rect inner = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		int top = r.top + ScaleGUITrad(GAP) - this->vscroll->GetPosition();
		Layout l = this->LayoutEntries(inner.Width());
		int small = GetCharacterHeight(FontSize::Small);
		for (const auto &[y, title] : l.headers) {
			int hy = top + y;
			if (hy + ScaleGUITrad(HEADER_HEIGHT) < r.top || hy > r.bottom) continue;
			DrawString(inner.left, inner.right, hy + ScaleGUITrad(HEADER_HEIGHT) - small - ScaleGUITrad(6), title, MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Grey), AlignmentH::Start, false, FontSize::Small);
		}
		for (const auto &[y, text] : l.notes) {
			int ny = top + y;
			if (ny > r.bottom) continue;
			DrawString(inner.left, inner.right, ny, text, MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Grey), AlignmentH::Start, false, FontSize::Small);
		}
		for (size_t i = 0; i < this->entries.size(); i++) {
			Rect tr = l.rects[i].Translate(inner.left, top);
			if (tr.bottom < r.top || tr.top > r.bottom) continue;
			this->DrawEntry(this->entries[i], tr);
		}
	}

	void OnClick(Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_MBS_CLOSE) {
			CloseMobileSheet();
			RelocateMobileWindows();
			return;
		}
		if (widget != WID_MBS_LIST) return;
		Rect r = this->GetWidget<NWidgetBase>(WID_MBS_LIST)->GetCurrentRect();
		Rect inner = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		int top = r.top + ScaleGUITrad(GAP) - this->vscroll->GetPosition();
		Layout l = this->LayoutEntries(inner.Width());
		for (size_t i = 0; i < this->entries.size(); i++) {
			if (!l.rects[i].Translate(inner.left, top).Contains(pt)) continue;
			OpenBuildSheetEntry(this->entries[i]);
			return;
		}
	}

	/**
	 * Open what an entry stands for: its toolbar, with its type and tool. Closes the sheet.
	 * @param e The entry.
	 */
	static void OpenBuildSheetEntry(const BuildSheetEntry &e)
	{
		switch (e.category) {
			case BuildCategory::Rail: if (e.type >= 0) _last_built_railtype = static_cast<RailType>(e.type); break;
			case BuildCategory::Road: if (e.type >= 0) _last_built_roadtype = static_cast<RoadType>(e.type); break;
			case BuildCategory::Tram: if (e.type >= 0) _last_built_tramtype = static_cast<RoadType>(e.type); break;
			default: break;
		}
		BuildSheetEntry copy = e; // The sheet closes, and with it this entry.
		OpenBuildCategory(copy.category);
		if (copy.tool == INVALID_WIDGET) return;
		if (Window *toolbar = GetMobileConstructionToolbar(); toolbar != nullptr) toolbar->OnClick({}, copy.tool, 1);
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::seconds(2), [this](auto) {
		/* New types become available as the years go by. */
		this->BuildEntries();
		this->vscroll->SetCount(this->GetContentHeight());
		this->SetDirty();
	}};
};

/**
 * The height a Build sheet wants (portrait: as tall as its content, round 9 design, 4).
 * @param w The Build sheet.
 * @return The height in pixels.
 */
static int GetBuildSheetWantedHeight(const Window *w)
{
	return static_cast<const MobileBuildSheetWindow *>(w)->GetWantedHeight();
}

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_build_sheet_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MBS_TITLE), SetMinimalSize(0, 44), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MBS_CLOSE), SetMinimalSize(44, 44), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MBS_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MBS_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MBS_SCROLL),
	EndContainer(),
};

static WindowDesc _mobile_build_sheet_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::MobileBuildSheet, WindowClass::None,
	{},
	_nested_mobile_build_sheet_widgets
);

/** Open the Build sheet: as tall as its content in portrait, in the side panel in landscape (round 9 design, 4). */
void ShowMobileBuildSheet()
{
	CloseMobileFlyouts();
	CloseMobileSheet();
	CloseConstructionToolbars();
	MobileShowInSheet(new MobileBuildSheetWindow(_mobile_build_sheet_desc));
	SetWindowDirty(WindowClass::MobileDock, 0);
}

/* --- Tool labels of the construction toolbars --- */

/**
 * The short name under a construction tool's icon (round 8 design, 1.2), also used in the More grid.
 * @param w The toolbar.
 * @param widget The tool.
 * @return The label, or STR_NULL for a widget that isn't a labelled tool.
 */
StringID GetMobileToolLabel(const Window *w, WidgetID widget)
{
	if (w == nullptr) return STR_NULL;
	if (w->window_class == WindowClass::ScenarioGenerateLandscape) {
		switch (widget) {
			case WID_TT_MOBILE_SHAPE: return STR_MOBILE_TOOL_SHAPE;
			case WID_TT_MOBILE_BRUSH: return STR_MOBILE_TOOL_BRUSH;
			case WID_TT_MOBILE_CORNER: return STR_MOBILE_TOOL_CORNER;
			case WID_TT_RAISE_LAND: return STR_MOBILE_TOOL_RAISE;
			case WID_TT_LOWER_LAND: return STR_MOBILE_TOOL_LOWER;
			case WID_TT_LEVEL_LAND: return STR_MOBILE_TOOL_LEVEL;
			case WID_TT_DEMOLISH: return STR_MOBILE_TOOL_DEMOLISH;
			case WID_TT_BUY_LAND: return STR_MOBILE_TOOL_BUY_LAND;
			case WID_TT_PLANT_TREES: return STR_MOBILE_BUILD_SHEET_TREES;
			case WID_TT_PLACE_SIGN: return STR_MOBILE_TOOL_SIGN;
			default: return STR_NULL;
		}
	}
	if (w->window_class != WindowClass::BuildToolbar) return STR_NULL;
	switch (static_cast<TransportType>(w->window_number)) {
		case TransportType::Rail:
			switch (widget) {
				case WID_RAT_AUTORAIL: return STR_MOBILE_TOOL_TRACK;
				case WID_RAT_BUILD_STATION: return STR_MOBILE_TOOL_STATION;
				case WID_RAT_BUILD_SIGNALS: return STR_MOBILE_TOOL_SIGNALS;
				case WID_RAT_BUILD_DEPOT: return STR_MOBILE_TOOL_DEPOT;
				case WID_RAT_BUILD_BRIDGE: return STR_MOBILE_RAIL_BRIDGE;
				case WID_RAT_BUILD_TUNNEL: return STR_MOBILE_RAIL_TUNNEL;
				case WID_RAT_DEMOLISH: return STR_MOBILE_TOOL_DEMOLISH;
				case WID_RAT_REMOVE: return STR_MOBILE_TOOL_REMOVE;
				case WID_RAT_BUILD_WAYPOINT: return STR_MOBILE_RAIL_WAYPOINT;
				case WID_RAT_CONVERT_RAIL: return STR_MOBILE_RAIL_CONVERT;
				case WID_RAT_CURVE: return STR_MOBILE_TOOL_CURVE;
				case WID_RAT_BUILD_NS: return STR_MOBILE_RAIL_NS;
				case WID_RAT_BUILD_EW: return STR_MOBILE_RAIL_EW;
				case WID_RAT_BUILD_X: return STR_MOBILE_RAIL_X;
				case WID_RAT_BUILD_Y: return STR_MOBILE_RAIL_Y;
				default: return STR_NULL;
			}
		case TransportType::Road: {
			bool road = !IsMobileTramToolbar();
			switch (widget) {
				case WID_ROT_AUTOROAD: return road ? STR_MOBILE_TOOL_ROAD : STR_MOBILE_TOOL_TRAM_TRACK;
				case WID_ROT_BUS_STATION: return road ? STR_MOBILE_TOOL_BUS_STOP : STR_MOBILE_TOOL_TRAM_STOP;
				case WID_ROT_TRUCK_STATION: return road ? STR_MOBILE_TOOL_LORRY_STOP : STR_MOBILE_TOOL_FREIGHT_STOP;
				case WID_ROT_DEPOT: return STR_MOBILE_TOOL_DEPOT;
				case WID_ROT_BUILD_BRIDGE: return STR_MOBILE_RAIL_BRIDGE;
				case WID_ROT_BUILD_TUNNEL: return STR_MOBILE_RAIL_TUNNEL;
				case WID_ROT_DEMOLISH: return STR_MOBILE_TOOL_DEMOLISH;
				case WID_ROT_REMOVE: return STR_MOBILE_TOOL_REMOVE;
				case WID_ROT_ONE_WAY: return STR_MOBILE_ROAD_ONE_WAY;
				case WID_ROT_CONVERT_ROAD: return STR_MOBILE_RAIL_CONVERT;
				case WID_ROT_ROAD_X: return road ? STR_MOBILE_ROAD_X : STR_MOBILE_RAIL_X;
				case WID_ROT_ROAD_Y: return road ? STR_MOBILE_ROAD_Y : STR_MOBILE_RAIL_Y;
				case WID_ROT_BUILD_WAYPOINT: return STR_MOBILE_RAIL_WAYPOINT;
				default: return STR_NULL;
			}
		}
		case TransportType::Water:
			switch (widget) {
				case WID_DT_CANAL: return STR_MOBILE_TOOL_CANAL;
				case WID_DT_LOCK: return STR_MOBILE_TOOL_LOCK;
				case WID_DT_STATION: return STR_MOBILE_TOOL_DOCK;
				case WID_DT_DEPOT: return STR_MOBILE_TOOL_SHIP_DEPOT;
				case WID_DT_BUOY: return STR_MOBILE_TOOL_BUOY;
				case WID_DT_BUILD_AQUEDUCT: return STR_MOBILE_TOOL_AQUEDUCT;
				case WID_DT_DEMOLISH: return STR_MOBILE_TOOL_DEMOLISH;
				default: return STR_NULL;
			}
		case TransportType::Air:
			switch (widget) {
				case WID_AT_AIRPORT: return STR_MOBILE_TOOL_AIRPORT;
				case WID_AT_DEMOLISH: return STR_MOBILE_TOOL_DEMOLISH;
				default: return STR_NULL;
			}
		default: return STR_NULL;
	}
}

/**
 * Widen a labelled construction tool so its label fits in the normal font (round 9 design, 3.1).
 * @param w The toolbar.
 * @param widget The widget being sized.
 * @param size Its size, widened when needed.
 */
void FitMobileToolLabel(const Window *w, WidgetID widget, Dimension &size)
{
	if (!IsMobileLayout()) return;
	/* Row 1 of a construction toolbar (round 10 design, 4): Build a capsule 88×40, the ✕ round 40, Exit with room
	 * for its ‹ icon. */
	const NWidgetCore *nwc = dynamic_cast<const NWidgetCore *>(w->GetWidget<NWidgetBase>(widget));
	if (nwc == nullptr) return;
	if (IsMobileCapsuleWidget(w, widget)) {
		bool build = nwc->colour == Colours::Green;
		if (build) {
			/* Its label changes with what it does: room for the longest, with the ✓ and the insets. */
			uint widest = 0;
			for (StringID label : {STR_MOBILE_BUILD_CONFIRM_BUILD, STR_MOBILE_BUILD_CONFIRM_REMOVE, STR_MOBILE_BUILD_CONFIRM_DEMOLISH, STR_MOBILE_BUILD_CONFIRM_CONVERT, STR_MOBILE_BUILD_CONFIRM_CHANGE, STR_MOBILE_BUILD_CONFIRM_QUEUE, STR_MOBILE_BUILD_CONFIRM_LEVEL}) {
				widest = std::max(widest, GetStringBoundingBox(label, MobileBoldFont()).width);
			}
			size.width = std::max<uint>({size.width, static_cast<uint>(ScaleGUITrad(88)), widest + ScaleGUITrad(16 + 6 + 2 * 14)});
		} else {
			size.width = ScaleGUITrad(40);
		}
		size.height = ScaleGUITrad(40);
		return;
	}
	if (nwc->GetString() == STR_MOBILE_BUILD_EXIT && IsMobileSkinned() && GetMobileSkin().mono_icons) {
		size.width = std::max<uint>(size.width, GetStringBoundingBox(STR_MOBILE_BUILD_EXIT).width + ScaleGUITrad(16 + 6 + 2 * 10));
		return;
	}
	StringID label = GetMobileToolLabel(w, widget);
	if (label == STR_NULL) return;
	size.width = std::max<uint>(size.width, GetStringBoundingBox(label).width + ScaleGUITrad(8));
}

/**
 * Is a widget drawn round in Glass and Night: the construction toolbars' Build, a capsule with ✓ (round 8 design,
 * 4.1), or a hub sheet's ✕ (round 10 design, 3)?
 * @param w The window.
 * @param widget The widget.
 * @return \c true for such a widget.
 */
bool IsMobileCapsuleWidget(const Window *w, WidgetID widget)
{
	if (w == nullptr || !MobileSkinFloatingShell()) return false;
	if (w->window_class == WindowClass::MobileHubTabs) return widget == WID_MHUB_CLOSE;
	if (w->window_class == WindowClass::MobileRailMore) return widget == WID_RMORE_CLOSE;
	/* A station picker's ✕ (round 10 design, 5), whichever picker it is. */
	if (w->window_class == WindowClass::BuildStation) {
		const NWidgetCore *nwc = dynamic_cast<const NWidgetCore *>(w->GetWidget<NWidgetBase>(widget));
		return nwc != nullptr && nwc->GetString() == STR_MOBILE_CROSS;
	}
	if (w->window_class != WindowClass::BuildToolbar && w->window_class != WindowClass::ScenarioGenerateLandscape) return false;
	/* Build, and the ✕ beside it, round 40 (round 10 design, 4). */
	if (w->window_number == TransportType::Rail && (widget == WID_RAT_CONFIRM || widget == WID_RAT_CANCEL)) return true;
	if (w->window_number == TransportType::Road && (widget == WID_ROT_CONFIRM || widget == WID_ROT_CANCEL)) return true;
	return widget == WID_MTB_CONFIRM || widget == WID_MTB_CANCEL;
}

/**
 * Is a widget drawn without fill unless selected: the tools and the hub's tabs in Glass and Night (round 9 design,
 * 2.4)? ✕, the type chip and Exit keep their fill.
 * @param w The window.
 * @param widget The widget.
 * @return \c true for such a widget.
 */
bool IsMobileGhostWidget(const Window *w, WidgetID widget)
{
	if (IsMobileSegmentWidget(w, widget)) return true;
	if (w == nullptr) return false;
	if (w->window_class == WindowClass::MobileHubTabs) return MobileSkinFloatingShell() && widget >= WID_MHUB_TAB_FIRST && widget <= WID_MHUB_TAB_LAST;
	/* The menu's rows are a list on one surface, not stacked boxes (the user, 14 Dec); Quit keeps its red. */
	if (w->window_class == WindowClass::MobileMenu) return MobileSkinOneSurface() && widget != WID_MM_QUIT_GAME;
	/* The construction tools: without fill in every TrueType skin, Flat too (round 10 design, 4). */
	return MobileSkinOneSurface() && GetMobileToolLabel(w, widget) != STR_NULL;
}

/**
 * Does a widget show its disabled state itself, so the generic disabled plate isn't drawn over it? Capsules (Build, ✕)
 * and the station picker's steppers (round 10 design, 4 and 5).
 * @param w The window.
 * @param widget The widget.
 * @return \c true for such a widget.
 */
bool MobileWidgetDrawsOwnDisabled(const Window *w, WidgetID widget)
{
	if (IsMobileCapsuleWidget(w, widget)) return true;
	if (w == nullptr || w->window_class != WindowClass::BuildStation) return false;
	return widget == WID_BRAS_TRACKS_MINUS || widget == WID_BRAS_TRACKS_PLUS || widget == WID_BRAS_LENGTH_MINUS || widget == WID_BRAS_LENGTH_PLUS;
}

/**
 * Whether a widget is a segment of a segmented control (the hub tabs in the TrueType skins; round 10 design, 3).
 * @param w The window.
 * @param widget The widget.
 * @return \c true for such a segment.
 */
bool IsMobileSegmentWidget(const Window *w, WidgetID widget)
{
	if (w == nullptr || !MobileSkinOneSurface()) return false;
	return w->window_class == WindowClass::MobileHubTabs && widget >= WID_MHUB_TAB_FIRST && widget <= WID_MHUB_TAB_LAST;
}

/* --- Type chip of the construction toolbars --- */

static constexpr int MOBILE_TYPE_CHIP_ELSE = -2; ///< Value of the type chip's last row, "Something else...".

/**
 * Draw a toolbar's type chip (round 8 design, 1.2): "RAIL TYPE" small, then the type's icon and name, and a ▾.
 * Drawn sunk, so it doesn't look like a tool.
 * @param r The chip.
 * @param heading "RAIL TYPE", "ROAD TYPE" or "TRAM TYPE".
 * @param sprite The type's icon.
 * @param name The type's name.
 */
void DrawMobileTypeChip(const Rect &r, StringID heading, SpriteID sprite, const std::string &name)
{
	bool rtl = _current_text_dir == TD_RTL;
	/* The TrueType skins: a soft chip, radius 12, its parts inside (round 10 design, 4). */
	bool soft = MobileSkinOneSurface();
	if (soft) {
		DrawMobileSoftFill(r, 12);
	} else {
		DrawFrameRect(r, Colours::Brown, FrameFlag::Lowered);
	}
	Rect tr = soft ? r.Shrink(ScaleGUITrad(6), ScaleGUITrad(4)) : r.Shrink(ScaleGUITrad(4), ScaleGUITrad(2));
	int small = GetCharacterHeight(FontSize::Small);
	int line = GetCharacterHeight(FontSize::Normal);
	Dimension d = GetSpriteSize(sprite);
	int block = small + std::max<int>(line, d.height);
	int top = CentreBounds(tr.top, tr.bottom + 1, block);
	DrawString(tr.left, tr.right, top, heading, ExtendedTextColour{TextColour::Grey, ExtendedTextColourFlag::NoShade}, AlignmentH::Start, false, FontSize::Small);
	int row = top + small;
	int rh = std::max<int>(line, d.height);
	std::string arrow = GetString(STR_MOBILE_CHIP_ARROW);
	int aw = GetStringBoundingBox(arrow).width;
	/* No pixel-font ▾ next to a TrueType font: the mono icon (round 9 design, 2.4.5). */
	bool mono = IsMobileSkinned() && GetMobileSkin().mono_icons && HasMobileIcon("dropdown");
	if (mono) {
		aw = ScaleGUITrad(14);
		Rect icon = tr.WithWidth(aw, !rtl).WithY(row, row + rh - 1);
		DrawMobileIconCentred("dropdown", icon, aw, MobileSkinTextPixelColour(MobileSkinText::Button));
	} else {
		DrawString(tr.left, tr.right, row + (rh - line) / 2, arrow, TextColour::Black, AlignmentH::End);
	}
	DrawSprite(sprite, PAL_NONE, rtl ? tr.right - d.width + 1 : tr.left, row + (rh - (int)d.height) / 2);
	Rect name_rect = tr.Indent(d.width + ScaleGUITrad(3), rtl).Indent(aw + ScaleGUITrad(2), !rtl);
	DrawString(name_rect.left, name_rect.right, row + (rh - line) / 2, name, TextColour::Black);
}

/**
 * Open a type chip's list: the types of the toolbar with what runs on them, then "Something else...".
 * @param toolbar The construction toolbar.
 * @param widget The chip.
 * @param road Road or tram types, else rail types.
 * @param rtt For road: road or tram.
 */
void ShowMobileTypeChipDropdown(Window *toolbar, WidgetID widget, bool road, RoadTramType rtt)
{
	const Company *c = Company::GetIfValid(_local_company);
	DropDownList list;
	if (road) {
		RoadTypes used = GetRoadTypes(true);
		used.Reset(_roadtypes_hidden_mask);
		Dimension d{};
		for (RoadType rt : _sorted_roadtypes) {
			if (used.Test(rt) && GetRoadTramType(rt) == rtt) d = maxdim(d, GetSpriteSize(GetRoadTypeInfo(rt)->gui_sprites.build_x_road));
		}
		for (RoadType rt : _sorted_roadtypes) {
			if (!used.Test(rt) || GetRoadTramType(rt) != rtt) continue;
			const RoadTypeInfo *rti = GetRoadTypeInfo(rt);
			list.push_back(std::make_unique<DropDownListIconItem>(d, rti->gui_sprites.build_x_road, PAL_NONE, GetString(rti->strings.name), rt, c == nullptr || !c->avail_roadtypes.Test(rt)));
		}
	} else {
		RailTypes used = GetRailTypes(true);
		used.Reset(_railtypes_hidden_mask);
		Dimension d{};
		for (RailType rt : _sorted_railtypes) {
			if (used.Test(rt)) d = maxdim(d, GetSpriteSize(GetRailTypeInfo(rt)->gui_sprites.build_x_rail));
		}
		for (RailType rt : _sorted_railtypes) {
			if (!used.Test(rt)) continue;
			const RailTypeInfo *rti = GetRailTypeInfo(rt);
			/* The base types say what runs on them; NewGRF types show their name only. */
			std::string text = GetString(rti->strings.name);
			StringID what = STR_NULL;
			if (rti->label == RAILTYPE_LABEL_RAIL) what = STR_MOBILE_CHIP_RAIL_WHAT_RAIL;
			if (rti->label == RAILTYPE_LABEL_ELECTRIC) what = STR_MOBILE_CHIP_RAIL_WHAT_ELRL;
			if (rti->label == RAILTYPE_LABEL_MONO) what = STR_MOBILE_CHIP_RAIL_WHAT_MONO;
			if (rti->label == RAILTYPE_LABEL_MAGLEV) what = STR_MOBILE_CHIP_RAIL_WHAT_MGLV;
			if (what != STR_NULL) text = GetString(STR_MOBILE_CHIP_TYPE_WITH_WHAT, text, what);
			list.push_back(std::make_unique<DropDownListIconItem>(d, rti->gui_sprites.build_x_rail, PAL_NONE, std::move(text), rt, c == nullptr || !c->avail_railtypes.Test(rt)));
		}
	}
	/* Changing category from inside a toolbar: in portrait the dock is hidden. */
	list.push_back(MakeDropDownListStringItem(STR_MOBILE_CHIP_SOMETHING_ELSE, MOBILE_TYPE_CHIP_ELSE));
	int selected = road ? static_cast<int>(GetCurrentRoadType()) : static_cast<int>(GetCurrentRailType());
	ShowDropDownList(toolbar, std::move(list), selected, widget);
}

/**
 * A row of a type chip's list was chosen.
 * @param index The row: a rail or road type, or "Something else...".
 * @param road Road or tram types, else rail types.
 */
void OnMobileTypeChipSelect(int index, bool road)
{
	if (index == MOBILE_TYPE_CHIP_ELSE) {
		ShowMobileBuildSheet();
		return;
	}
	/* Switch the open toolbar to the type; the tool and any selection in review stay. */
	if (road) {
		RoadType rt = static_cast<RoadType>(index);
		if (RoadTypeIsRoad(rt)) {
			_last_built_roadtype = rt;
		} else {
			_last_built_tramtype = rt;
		}
		ShowBuildRoadToolbar(rt);
	} else {
		_last_built_railtype = static_cast<RailType>(index);
		ShowBuildRailToolbar(static_cast<RailType>(index));
	}
}

/* --- Menu flyout --- */

/** Entries of the Map tools dropdown. */
enum class MapToolsEntry : uint8_t {
	ExtraViewport,
	SignList,
	LinkGraphLegend,
};

/** The game menu flyout. */
struct MobileMenuWindow : Window {
	MobileMenuWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
		/* Per-AI settings are not sent from the server to the clients, see the desktop toolbar. */
		this->SetWidgetDisabledState(WID_MM_SCRIPTS, _networking && !_network_server);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_MM_SEPARATOR) DrawMobileRowLine(r.left, r.right, r.top);
		/* Skins with mono icons: ▸ as an icon at the row's end, not the pixel font's. */
		if (widget == WID_MM_MAP_TOOLS && IsMobileSkinned() && GetMobileSkin().mono_icons) {
			int icon = ScaleGUITrad(14);
			Rect ir = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0).WithWidth(icon, _current_text_dir != TD_RTL);
			DrawMobileIconCentred("next", ir, icon, MobileSkinTextPixelColour(MobileSkinText::Button));
		}
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		if (widget == WID_MM_MAP_TOOLS && IsMobileSkinned() && GetMobileSkin().mono_icons) return GetString(STR_MOBILE_MENU_MAP_TOOLS_PLAIN);
		return this->Window::GetWidgetString(widget, stringid);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_MM_MAP_TOOLS) {
			DropDownList list;
			list.push_back(MakeDropDownListStringItem(STR_MAP_MENU_EXTRA_VIEWPORT, to_underlying(MapToolsEntry::ExtraViewport)));
			list.push_back(MakeDropDownListStringItem(STR_MAP_MENU_SIGN_LIST, to_underlying(MapToolsEntry::SignList)));
			list.push_back(MakeDropDownListStringItem(STR_MAP_MENU_LINGRAPH_LEGEND, to_underlying(MapToolsEntry::LinkGraphLegend)));
			ShowDropDownList(this, std::move(list), -1, widget);
			return;
		}

		/* Close the flyout first, so the window that opens gets the focus. */
		this->Close();
		switch (widget) {
			case WID_MM_MESSAGES: ShowMessageHistory(); break;
			case WID_MM_GAME_OPTIONS: ShowGameOptions(); break;
			case WID_MM_SETTINGS: ShowMobileSettings(); break;
			case WID_MM_SCRIPTS: ShowAIConfigWindow(); break;
			case WID_MM_NEWGRF: ShowNewGRFSettings(!_networking && _settings_client.gui.UserIsAllowedToChangeNewGRFs(), true, true, _grfconfig); break;
			case WID_MM_TRANSPARENCY: ShowTransparencyToolbar(); break;
			case WID_MM_SAVE: ShowSaveLoadDialog(AbstractFileType::Savegame, SaveLoadOperation::Save); break;
			case WID_MM_LOAD: ShowSaveLoadDialog(AbstractFileType::Savegame, SaveLoadOperation::Load); break;
			case WID_MM_MUSIC: ShowMusicWindow(); break;
			case WID_MM_HELP: ShowHelpWindow(); break;
			case WID_MM_ABOUT: ShowAboutWindow(); break;
			case WID_MM_QUIT:
			case WID_MM_QUIT_GAME:
				/* The queue isn't saved: say so first (round 9 design, 7). */
				if (GetMobileBuildQueueSize() > 0) {
					static WidgetID pending;
					pending = widget;
					ShowQuery(GetEncodedString(STR_MOBILE_QUEUE_DISCARD_CAPTION), GetEncodedString(STR_MOBILE_QUEUE_DISCARD_QUERY, GetMobileBuildQueueSize()), nullptr, [](Window *, bool yes) {
						if (!yes) return;
						ClearMobileBuildQueue();
						if (pending == WID_MM_QUIT) {
							AskExitToGameMenu();
						} else {
							AskExitGame();
						}
					}, false, STR_MOBILE_QUEUE_DISCARD_VERB);
					break;
				}
				if (widget == WID_MM_QUIT) {
					AskExitToGameMenu();
				} else {
					AskExitGame();
				}
				break;
		}
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget != WID_MM_MAP_TOOLS) return;
		this->Close();
		switch (static_cast<MapToolsEntry>(index)) {
			case MapToolsEntry::ExtraViewport: ShowExtraViewportWindow(); break;
			case MapToolsEntry::SignList: ShowSignList(); break;
			case MapToolsEntry::LinkGraphLegend: ShowLinkGraphLegend(); break;
		}
	}
};

/**
 * Make one row of the menu flyout.
 * @param widget The widget of the row.
 * @param string The text of the row.
 * @param colour The colour of the row.
 */
#define MOBILE_MENU_ROW(widget, string, colour) \
	NWidget(WWT_PUSHTXTBTN, colour, widget), SetMinimalSize(180, 40), SetFill(1, 0), SetStringTip(string), SetAlignment({AlignmentH::Start, AlignmentV::Middle})

/**
 * Exit to the main menu and Quit, apart from the rest (round 8 design, 7): a line with 12 above them, Exit a normal
 * button with red text, Quit red, 8 between them.
 */
#define MOBILE_MENU_EXIT_PAIR \
	NWidget(WWT_EMPTY, Colours::Invalid, WID_MM_SEPARATOR), SetMinimalSize(0, 13), SetFill(1, 0), \
	NWidget(NWID_VERTICAL), SetPIP(0, 8, 0), \
		MOBILE_MENU_ROW(WID_MM_QUIT, STR_MOBILE_MENU_QUIT_STOP, Colours::Grey), \
		MOBILE_MENU_ROW(WID_MM_QUIT_GAME, STR_MOBILE_MENU_QUIT_GAME, Colours::Red), \
	EndContainer()

/* The round 4 design, section 7: game options, AI/game scripts and NewGRFs moved into Settings; pause and speed stay in the pill. */
static constexpr std::initializer_list<NWidgetPart> _nested_mobile_menu_one_column_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_VERTICAL), SetPadding(4),
			MOBILE_MENU_ROW(WID_MM_SAVE, STR_FILE_MENU_SAVE_GAME, Colours::Grey),
			MOBILE_MENU_ROW(WID_MM_LOAD, STR_FILE_MENU_LOAD_GAME, Colours::Grey),
			MOBILE_MENU_ROW(WID_MM_SETTINGS, STR_MOBILE_MENU_SETTINGS, Colours::Grey),
			MOBILE_MENU_ROW(WID_MM_MESSAGES, STR_MOBILE_MENU_MESSAGES, Colours::Grey),
			MOBILE_MENU_ROW(WID_MM_MAP_TOOLS, STR_MOBILE_MENU_MAP_TOOLS, Colours::Grey),
			MOBILE_MENU_ROW(WID_MM_TRANSPARENCY, STR_SETTINGS_MENU_TRANSPARENCY_OPTIONS, Colours::Grey),
			MOBILE_MENU_ROW(WID_MM_HELP, STR_ABOUT_MENU_HELP, Colours::Grey),
			MOBILE_MENU_EXIT_PAIR,
		EndContainer(),
	EndContainer(),
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_menu_two_column_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(NWID_VERTICAL),
				MOBILE_MENU_ROW(WID_MM_SAVE, STR_FILE_MENU_SAVE_GAME, Colours::Grey),
				MOBILE_MENU_ROW(WID_MM_LOAD, STR_FILE_MENU_LOAD_GAME, Colours::Grey),
				MOBILE_MENU_ROW(WID_MM_MAP_TOOLS, STR_MOBILE_MENU_MAP_TOOLS, Colours::Grey),
				MOBILE_MENU_ROW(WID_MM_TRANSPARENCY, STR_SETTINGS_MENU_TRANSPARENCY_OPTIONS, Colours::Grey),
				NWidget(NWID_SPACER), SetMinimalSize(0, 40), SetFill(0, 1),
			EndContainer(),
			NWidget(NWID_VERTICAL),
				MOBILE_MENU_ROW(WID_MM_SETTINGS, STR_MOBILE_MENU_SETTINGS, Colours::Grey),
				MOBILE_MENU_ROW(WID_MM_MESSAGES, STR_MOBILE_MENU_MESSAGES, Colours::Grey),
				MOBILE_MENU_ROW(WID_MM_HELP, STR_ABOUT_MENU_HELP, Colours::Grey),
				MOBILE_MENU_EXIT_PAIR,
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

#undef MOBILE_MENU_EXIT_PAIR
#undef MOBILE_MENU_ROW

/** Menu flyout for portrait: one column, short enough to fit below the status pill. */
static WindowDesc _mobile_menu_portrait_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileMenu, WindowClass::None,
	{},
	_nested_mobile_menu_one_column_widgets
);

/** Menu flyout for landscape: two columns, so it fits without scrolling (variant B). */
static WindowDesc _mobile_menu_landscape_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileMenu, WindowClass::None,
	{},
	_nested_mobile_menu_two_column_widgets
);

/* --- Hub dock --- */

static void OnMobileBuildClick()
{
	if (FindWindowById(WindowClass::MobileBuildMenu, 0) != nullptr) {
		CloseMobileFlyouts();
		return;
	}
	if (FindWindowById(WindowClass::MobileBuildSheet, 0) != nullptr) {
		CloseMobileSheet();
		RelocateMobileWindows();
		return;
	}
	if (IsConstructionToolbarOpen()) {
		CloseConstructionToolbars();
		return;
	}

	/* The user kept round 1's behaviour (round 8 log): Build reopens the last toolbar; the Build sheet opens when
	 * there's none yet, it can't be built now, or "always open the picker" is on. */
	if (_last_build_category == BuildCategory::End || _settings_client.gui.mobile_build_picker || !IsBuildCategoryAvailable(_last_build_category)) {
		ShowMobileBuildSheet();
		return;
	}
	OpenBuildCategory(_last_build_category);
}

static void OnMobileMenuClick()
{
	bool was_open = FindWindowById(WindowClass::MobileMenu, 0) != nullptr;
	CloseMobileFlyouts();
	if (was_open) return;

	CloseMobileSheet();
	new MobileMenuWindow(IsLandscape() ? _mobile_menu_landscape_desc : _mobile_menu_portrait_desc);
	RelocateMobileWindows();
}

/** Stops the selected construction tool of toolbars without a Cancel of their own (road, landscaping, ...). */
struct MobileToolCancelWindow : Window {
	MobileToolCancelWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_MTC_CANCEL) ResetObjectToPlace();
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_tool_cancel_widgets = {
	NWidget(WWT_PUSHTXTBTN, Colours::Red, WID_MTC_CANCEL), SetMinimalSize(96, 40), SetStringTip(STR_MOBILE_TOOL_CANCEL, STR_MOBILE_TOOL_CANCEL_TOOLTIP),
};

static WindowDesc _mobile_tool_cancel_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileToolCancel, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_tool_cancel_widgets
);

/**
 * Should the floating Cancel show: a construction tool is selected, from a toolbar without a Cancel of its own.
 * @return \c true when it should show.
 */
static bool WantToolCancel()
{
	if ((_thd.place_mode & HT_DRAG_MASK) == HT_NONE) return false;
	const Window *w = _thd.GetCallbackWnd();
	/* Not for the construction toolbar (it has its own Cancel), nor while adding stops (the stops bar has Done). */
	/* Nor for Fund new industry, whose review footer has one. */
	/* Nor for the tree picker, whose landscape toolbar has one. */
	/* Nor while any construction toolbar is open: its bar's ✕ is the only Cancel (round 7 design, 1.1); that covers the
	 * station, dock and airport pickers placing for it. Nor for the headquarters, whose company window has a bar. */
	if (GetMobileConstructionToolbar() != nullptr) return false;
	return w != nullptr && w->window_class != WindowClass::MainWindow && w->window_class != WindowClass::VehicleView && w->window_class != WindowClass::BuildIndustry && w->window_class != WindowClass::BuildTrees && w->window_class != WindowClass::Company;
}

/** The hub dock: a left rail in landscape and a bottom bar in portrait, with the same widgets. */
struct MobileDockWindow : Window {
	const bool landscape; ///< Which of the two layouts this is.

	MobileDockWindow(WindowDesc &desc, bool landscape) : Window(desc), landscape(landscape)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
		this->UpdateButtonStates();
	}

	void OnPaint() override
	{
		/* Glass and Night: the hub buttons are icon and label only; the active hub and Build keep their fill. */
		AutoRestoreBackup ghost(_mobile_skin_ghost_buttons, MobileSkinFloatingShell());
		/* The active hub is the selection in every skin (round 9 design, 2.3). */
		AutoRestoreBackup select(_mobile_skin_lowered_select, true);
		this->DrawWidgets();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		Rect gaps = GetMobileEdgeGaps();
		switch (widget) {
			case WID_MD_GAP_LEFT: size = {static_cast<uint>(gaps.left), 0}; break;
			case WID_MD_GAP_TOP: size = {0, static_cast<uint>(gaps.top)}; break;
			case WID_MD_GAP_BOTTOM: size = {0, static_cast<uint>(gaps.bottom)}; break;
			/* Hub labels in the normal font: the rail is as wide as the widest (round 9 design, 3.1). */
			case WID_MD_COMPANY: case WID_MD_WORLD: case WID_MD_VEHICLES: case WID_MD_BUILD: case WID_MD_MENU: {
				static const StringID labels[] = {STR_MOBILE_DOCK_COMPANY, STR_MOBILE_DOCK_WORLD, STR_MOBILE_DOCK_VEHICLES, STR_MOBILE_DOCK_BUILD, STR_MOBILE_DOCK_MENU};
				uint width = 0;
				for (StringID label : labels) width = std::max(width, GetStringBoundingBox(label).width);
				size.width = std::max<uint>(size.width, width + ScaleGUITrad(8));
				break;
			}
			default: break;
		}
	}

	/** Lower the button of the hub or flyout that is open, and disable Build for spectators. */
	void UpdateButtonStates()
	{
		const MobileHubTabsWindow *hub = dynamic_cast<MobileHubTabsWindow *>(FindWindowById(WindowClass::MobileHubTabs, 0));
		bool changed = false;
		auto set_lowered = [&](WidgetID widget, bool lowered) {
			if (this->IsWidgetLowered(widget) == lowered) return;
			this->SetWidgetLoweredState(widget, lowered);
			changed = true;
		};
		set_lowered(WID_MD_MENU, FindWindowById(WindowClass::MobileMenu, 0) != nullptr);
		set_lowered(WID_MD_WORLD, hub != nullptr && hub->hub == MobileHub::World);
		set_lowered(WID_MD_VEHICLES, hub != nullptr && hub->hub == MobileHub::Vehicles);
		set_lowered(WID_MD_COMPANY, hub != nullptr && hub->hub == MobileHub::Company);
		set_lowered(WID_MD_BUILD, FindWindowById(WindowClass::MobileBuildMenu, 0) != nullptr || FindWindowById(WindowClass::MobileBuildSheet, 0) != nullptr || IsConstructionToolbarOpen());

		/* The floating Cancel follows the selected tool. */
		Window *cancel = FindWindowById(WindowClass::MobileToolCancel, 0);
		if (WantToolCancel() != (cancel != nullptr)) {
			if (cancel != nullptr) {
				cancel->Close();
			} else {
				new MobileToolCancelWindow(_mobile_tool_cancel_desc);
			}
			RelocateMobileWindows();
		}

		bool spectator = !Company::IsValidID(_local_company);
		if (this->IsWidgetDisabled(WID_MD_BUILD) != spectator) {
			this->SetWidgetDisabledState(WID_MD_BUILD, spectator);
			changed = true;
		}
		if (changed) this->SetDirty();
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		SpriteID sprite;
		StringID label;
		switch (widget) {
			case WID_MD_MENU: sprite = SPR_IMG_SETTINGS; label = STR_MOBILE_DOCK_MENU; break;
			case WID_MD_COMPANY: sprite = SPR_IMG_COMPANY_FINANCE; label = STR_MOBILE_DOCK_COMPANY; break;
			case WID_MD_WORLD: sprite = SPR_IMG_TOWN; label = STR_MOBILE_DOCK_WORLD; break;
			case WID_MD_VEHICLES: sprite = SPR_IMG_TRAINLIST; label = STR_MOBILE_DOCK_VEHICLES; break;
			case WID_MD_BUILD: sprite = GetBuildCategorySprite(_last_build_category); label = STR_MOBILE_DOCK_BUILD; break;
			default: return;
		}
		/* The menu button in the landscape rail is icon only; its label is in the tooltip. */
		if (widget == WID_MD_MENU && this->landscape) {
			Dimension d = GetSpriteSize(sprite);
			int offset = this->IsWidgetLowered(widget) ? ScaleGUITrad(1) : 0;
			if (IsMobileSkinned() && GetMobileSkin().mono_icons && MobileSkinDrawMonoIcon("menu", r.Translate(offset, offset), 18, this->IsWidgetLowered(widget), false)) return;
			DrawSprite(sprite, PAL_NONE, CentreBounds(r.left, r.right, d.width) + offset, CentreBounds(r.top, r.bottom, d.height) + offset);
			return;
		}
		/* Portrait buttons are about 68 pixels wide, room for the normal font; the 40 wide landscape rail keeps the small one. */
		static const std::string_view dock_icons[] = {"menu", "company", "world", "vehicles", "build"};
		std::string_view mono;
		switch (widget) {
			case WID_MD_MENU: mono = dock_icons[0]; break;
			case WID_MD_COMPANY: mono = dock_icons[1]; break;
			case WID_MD_WORLD: mono = dock_icons[2]; break;
			case WID_MD_VEHICLES: mono = dock_icons[3]; break;
			default: mono = dock_icons[4]; break;
		}
		DrawMobileIconButton(r, sprite, label, this->IsWidgetLowered(widget), this->IsWidgetDisabled(widget), FontSize::Normal, mono);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MD_MENU: OnMobileMenuClick(); break;
			case WID_MD_COMPANY: if (Company::IsValidID(_local_company)) ToggleMobileHub(MobileHub::Company); break;
			case WID_MD_WORLD: ToggleMobileHub(MobileHub::World); break;
			case WID_MD_VEHICLES: if (Company::IsValidID(_local_company)) ToggleMobileHub(MobileHub::Vehicles); break;
			case WID_MD_BUILD: OnMobileBuildClick(); break;
		}
		this->UpdateButtonStates();
	}

	const IntervalTimer<TimerWindow> refresh_interval = {std::chrono::milliseconds(30), [this](auto) {
		this->UpdateButtonStates();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_dock_landscape_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		/* The dock reaches the screen edges; its buttons stay inside the safe area. */
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MD_GAP_LEFT), SetFill(0, 1), SetResize(0, 1),
			NWidget(NWID_VERTICAL),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MD_GAP_TOP), SetFill(1, 0),
				NWidget(NWID_VERTICAL), SetPadding(4), SetPIP(0, 4, 0),
					NWidget(WWT_PANEL, Colours::Grey, WID_MD_MENU), SetMinimalSize(40, 40), SetToolTip(STR_MOBILE_DOCK_MENU_TOOLTIP), EndContainer(),
					NWidget(NWID_SPACER), SetFill(0, 1), SetResize(0, 1),
					NWidget(WWT_PANEL, Colours::Grey, WID_MD_COMPANY), SetMinimalSize(40, 44), SetToolTip(STR_MOBILE_DOCK_COMPANY_TOOLTIP), EndContainer(),
					NWidget(WWT_PANEL, Colours::Grey, WID_MD_WORLD), SetMinimalSize(40, 44), SetToolTip(STR_MOBILE_DOCK_WORLD_TOOLTIP), EndContainer(),
					NWidget(WWT_PANEL, Colours::Grey, WID_MD_VEHICLES), SetMinimalSize(40, 44), SetToolTip(STR_MOBILE_DOCK_VEHICLES_TOOLTIP), EndContainer(),
					NWidget(WWT_PANEL, Colours::Green, WID_MD_BUILD), SetMinimalSize(40, 52), SetToolTip(STR_MOBILE_DOCK_BUILD_TOOLTIP), EndContainer(),
				EndContainer(),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MD_GAP_BOTTOM), SetFill(1, 0),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_dock_portrait_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(4),
			NWidget(WWT_PANEL, Colours::Grey, WID_MD_WORLD), SetMinimalSize(64, 44), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_DOCK_WORLD_TOOLTIP), EndContainer(),
			NWidget(WWT_PANEL, Colours::Grey, WID_MD_VEHICLES), SetMinimalSize(64, 44), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_DOCK_VEHICLES_TOOLTIP), EndContainer(),
			NWidget(WWT_PANEL, Colours::Green, WID_MD_BUILD), SetMinimalSize(64, 44), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_DOCK_BUILD_TOOLTIP), EndContainer(),
			NWidget(WWT_PANEL, Colours::Grey, WID_MD_COMPANY), SetMinimalSize(64, 44), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_DOCK_COMPANY_TOOLTIP), EndContainer(),
			NWidget(WWT_PANEL, Colours::Grey, WID_MD_MENU), SetMinimalSize(64, 44), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_DOCK_MENU_TOOLTIP), EndContainer(),
		EndContainer(),
		/* The dock reaches the screen edge; its buttons stay inside the safe area. */
		NWidget(WWT_EMPTY, Colours::Invalid, WID_MD_GAP_BOTTOM), SetFill(1, 0), SetResize(1, 0),
	EndContainer(),
};

static WindowDesc _mobile_dock_landscape_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileDock, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_dock_landscape_widgets
);

static WindowDesc _mobile_dock_portrait_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileDock, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_dock_portrait_widgets
);

/* --- Minimap button --- */

/** The button opening the map of the world in the sheet slot. */
struct MobileMinimapWindow : Window {
	MobileMinimapWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void OnPaint() override
	{
		/* Glass and Night: a round button (round 8 design, 4.1). */
		AutoRestoreBackup capsule(_mobile_skin_capsule, MobileSkinFloatingShell());
		this->DrawWidgets();
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget != WID_MMB_BUTTON) return;
		CloseMobileFlyouts();
		OpenSheetContent(WindowClass::SmallMap, [] { ShowSmallMap(); });
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_minimap_widgets = {
	NWidget(WWT_PUSHIMGBTN, Colours::Grey, WID_MMB_BUTTON), SetMinimalSize(40, 40), SetSpriteTip(SPR_IMG_SMALLMAP, STR_MOBILE_MINIMAP_TOOLTIP),
};

static WindowDesc _mobile_minimap_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileMinimap, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_minimap_widgets
);

/* --- Tree button --- */

static bool _mobile_trees_hidden_by_button = false; ///< The tree button hid the trees (they come back when it goes).

/** @return Whether the trees are hidden now: see-through or invisible. */
static bool AreTreesHidden()
{
	return IsTransparencySet(TransparencyOption::Trees);
}

/**
 * Hide or show the trees, the way the tree button does it.
 * @param hide Hide them.
 */
static void SetTreesHidden(bool hide)
{
	_transparency_opt.Set(TransparencyOption::Trees, hide);
	/* Invisible, or faintly visible: the game's see-through trees (Settings › Phone). */
	_invisibility_opt.Set(TransparencyOption::Trees, hide && _settings_client.gui.mobile_tree_hide_style == 0);
	_mobile_trees_hidden_by_button = hide;
	SetWindowDirty(WindowClass::MobileTreeButton, 0);
	SetWindowDirty(WindowClass::TransparencyToolbar, 0);
	MarkWholeScreenDirty();
}

static bool _mobile_trees_hidden_for_landscaping = false; ///< Landscaping hid the trees; they come back when it closes.

/**
 * Hide the trees while Landscaping is open, so the land shows; the tree button says so and can bring them back (round
 * 11 design, 1.1).
 * @param landscaping Whether Landscaping is open now.
 */
void SetMobileTreesHiddenForLandscaping(bool landscaping)
{
	if (landscaping && !AreTreesHidden()) {
		SetTreesHidden(true);
		_mobile_trees_hidden_for_landscaping = true;
	} else if (!landscaping && _mobile_trees_hidden_for_landscaping) {
		_mobile_trees_hidden_for_landscaping = false;
		if (AreTreesHidden()) SetTreesHidden(false);
	}
}

/** The map button that hides and shows the trees (the user's request, round 9). */
struct MobileTreeButtonWindow : Window {
	MobileTreeButtonWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void OnPaint() override
	{
		this->SetWidgetLoweredState(WID_MTRE_BUTTON, AreTreesHidden());
		AutoRestoreBackup capsule(_mobile_skin_capsule, MobileSkinFloatingShell());
		this->DrawWidgets();
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget != WID_MTRE_BUTTON) return;
		SetTreesHidden(!AreTreesHidden());
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_tree_button_widgets = {
	NWidget(WWT_IMGBTN, Colours::Grey, WID_MTRE_BUTTON), SetMinimalSize(40, 40), SetSpriteTip(SPR_IMG_PLANTTREES, STR_MOBILE_TREE_BUTTON_TOOLTIP),
};

static WindowDesc _mobile_tree_button_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileTreeButton, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_tree_button_widgets
);

/**
 * Show or remove the tree button for the current mode (Settings › Phone › tree button). When it goes away with the
 * trees it hid, they come back, so they can't stay hidden without a way to show them.
 * @return The button, or \c nullptr.
 */
static Window *UpdateMobileTreeButton()
{
	uint8_t when = _settings_client.gui.mobile_tree_button;
	bool show = _game_mode == GameMode::Normal && (when == 2 || (when == 1 && GetMobileConstructionToolbar() != nullptr));
	Window *w = FindWindowById(WindowClass::MobileTreeButton, 0);
	if (show && w == nullptr) w = new MobileTreeButtonWindow(_mobile_tree_button_desc);
	if (!show && w != nullptr) {
		w->Close();
		w = nullptr;
		if (_mobile_trees_hidden_by_button) SetTreesHidden(false);
	}
	return w;
}

/* --- Build queue --- */

/** The constructions queued while paused, in the sheet slot (round 9 design, 7). */
struct MobileBuildQueueWindow : Window {
	static constexpr int ROW = 52; ///< Height of a row.
	Scrollbar *vscroll = nullptr;
	size_t focus = SIZE_MAX; ///< The row of the queued item tapped on the map, highlighted; none when SIZE_MAX.

	/**
	 * Show an item: scroll to its row and highlight it (a tap on its ghost on the map; round 10 design, 7).
	 * @param index The item.
	 */
	void Focus(size_t index)
	{
		this->focus = index;
		this->vscroll->SetCount(GetMobileBuildQueueSize());
		this->vscroll->ScrollTowards(static_cast<int>(index));
		this->SetDirty();
	}

	MobileBuildQueueWindow(WindowDesc &desc) : Window(desc)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MBQ_SCROLL);
		this->FinishInitNested(0);
		/* The sheet is as tall as the rows it has (round 11 design, 3.4). */
		this->vscroll->SetCount(GetMobileBuildQueueSize());
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		switch (widget) {
			case WID_MBQ_LIST:
				/* One row at least; the sheet grows with the queue (round 11 design, 3.4: it was three rows tall for one). */
				fill.height = resize.height = ScaleGUITrad(ROW);
				size.height = ScaleGUITrad(ROW);
				break;
			case WID_MBQ_NOTE:
				/* The normal font: the small one was unreadable on the phone (round 11 design, 3.4). */
				size.height = GetCharacterHeight(FontSize::Normal) * 2 + ScaleGUITrad(8);
				break;
		}
	}

	void OnPaint() override
	{
		this->vscroll->SetCount(GetMobileBuildQueueSize());
		this->DrawWidgets();
	}

	void OnResize() override
	{
		this->vscroll->SetCapacityFromWidget(this, WID_MBQ_LIST);
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		if (widget == WID_MBQ_TITLE) return GetString(STR_MOBILE_QUEUE_TITLE, GetMobileBuildQueueSize());
		return this->Window::GetWidgetString(widget, stringid);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		switch (widget) {
			case WID_MBQ_TITLE:
				DrawMobileTitle(r, this->GetWidgetString(widget, STR_NULL));
				break;

			case WID_MBQ_LIST: {
				bool rtl = _current_text_dir == TD_RTL;
				int line = GetCharacterHeight(FontSize::Normal);
				Rect row = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0).WithHeight(ScaleGUITrad(ROW));
				for (size_t i = this->vscroll->GetPosition(); i < GetMobileBuildQueueSize() && row.top <= r.bottom; i++) {
					std::string text;
					Money cost;
					GetMobileBuildQueueItem(i, text, cost);
					if (i == this->focus) DrawMobileRowHighlight(row);
					/* The badge with the order, the construction, and ✕ to take it out. */
					int badge = ScaleGUITrad(24);
					Rect b = row.WithWidth(badge, rtl).WithY(CentreBounds(row.top, row.bottom + 1, badge), CentreBounds(row.top, row.bottom + 1, badge) + badge - 1);
					if (IsMobileSkinned()) {
						/* The map's round select badge (round 11 design, 3.4). */
						DrawMobileQueueBadge((b.left + b.right + 1) / 2, (b.top + b.bottom + 1) / 2, static_cast<int>(i + 1));
					} else {
						DrawMobileRowHighlight(b);
						DrawString(b.left, b.right, CentreBounds(b.top, b.bottom + 1, line), GetString(STR_JUST_INT, i + 1), TextColour::Black, AlignmentH::Centre);
					}
					Rect x = row.WithWidth(ScaleGUITrad(40), !rtl);
					if (!DrawMobileIconCentred("close", x, ScaleGUITrad(16), IsMobileSkinned() ? MobileSkinTextPixelColour(MobileSkinText::Secondary) : PC_BLACK)) {
						DrawString(x.left, x.right, CentreBounds(x.top, x.bottom + 1, line), STR_MOBILE_CROSS, TextColour::Black, AlignmentH::Centre);
					}
					Rect tr = row.Indent(badge + ScaleGUITrad(10), rtl).Indent(ScaleGUITrad(44), !rtl);
					/* An item over an earlier one may fail: say so on a second line (round 10 design, 7). */
					int arrow;
					std::string after;
					if (int overlap = GetMobileQueueOverlap(i); overlap > 0) {
						int small = GetCharacterHeight(FontSize::Small);
						int top = CentreBounds(row.top, row.bottom + 1, line + small);
						DrawString(tr.left, tr.right, top, text, TextColour::Black);
						DrawString(tr.left, tr.right, top + line, GetString(STR_MOBILE_QUEUE_OVERLAP, overlap), MobileSkinTextColour(MobileSkinText::Warning, TextColour::Orange), AlignmentH::Start, false, FontSize::Small);
					} else if (GetMobileBuildQueueArrow(i, arrow, after), arrow >= 0) {
						/* "Station 1 × 5 · Along ↗ · £1,650", the arrow drawn as in the picker (round 12 design, 2.3). */
						int y = CentreBounds(row.top, row.bottom + 1, line);
						int size = line * 3 / 4;
						int gap = ScaleGUITrad(4);
						int text_width = GetStringBoundingBox(text).width;
						DrawString(tr.left, tr.right, y, text, TextColour::Black);
						int ax = rtl ? tr.right - text_width - gap - size + 1 : tr.left + text_width + gap;
						DrawMobileAlongArrow(ax, y + (line - size) / 2, size, arrow == 1);
						if (rtl) {
							DrawString(tr.left, ax - gap, y, after, TextColour::Black, AlignmentH::Start);
						} else {
							DrawString(ax + size + gap, tr.right, y, after, TextColour::Black);
						}
					} else {
						DrawString(tr.left, tr.right, CentreBounds(row.top, row.bottom + 1, line), text, TextColour::Black);
					}
					DrawMobileRowLine(r.left, r.right, row.bottom);
					row = row.Translate(0, ScaleGUITrad(ROW));
				}
				break;
			}

			case WID_MBQ_NOTE: {
				const Company *c = Company::GetIfValid(_local_company);
				std::string note = GetString(STR_MOBILE_QUEUE_NOTE, GetMobileBuildQueueCost(), c != nullptr ? c->money : Money(0));
				DrawStringMultiLine(r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), ScaleGUITrad(4)), note, MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Black));
				break;
			}
		}
	}

	void OnClick(Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MBQ_CLOSE:
				CloseMobileSheet();
				RelocateMobileWindows();
				break;

			case WID_MBQ_LIST: {
				/* The ✕ at the end of a row takes it out. */
				Rect r = this->GetWidget<NWidgetBase>(WID_MBQ_LIST)->GetCurrentRect();
				size_t index = this->vscroll->GetPosition() + (pt.y - r.top) / ScaleGUITrad(ROW);
				Rect x = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0).WithWidth(ScaleGUITrad(48), _current_text_dir != TD_RTL);
				if (pt.x >= x.left && pt.x <= x.right) RemoveMobileBuildQueueItem(index);
				break;
			}

			case WID_MBQ_CLEAR:
				ShowQuery(GetEncodedString(STR_MOBILE_QUEUE_CLEAR_CAPTION), GetEncodedString(STR_MOBILE_QUEUE_CLEAR_QUERY, GetMobileBuildQueueSize()), this, [](Window *, bool yes) {
					if (yes) ClearMobileBuildQueue();
				}, false, STR_MOBILE_QUEUE_CLEAR_VERB);
				break;

			case WID_MBQ_RESUME:
				/* The queue runs as soon as the game is unpaused. */
				if (_pause_mode.Test(PauseMode::Normal)) Command<Commands::Pause>::Post(PauseMode::Normal, false);
				break;
		}
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_build_queue_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MBQ_TITLE), SetMinimalSize(0, 44), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MBQ_CLOSE), SetMinimalSize(44, 44), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MBQ_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MBQ_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MBQ_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey, WID_MBQ_NOTE), SetFill(1, 0), SetResize(1, 0), EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey), SetResize(0, 1),
		NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MBQ_CLEAR), SetMinimalSize(60, 44), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_QUEUE_CLEAR),
			NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MBQ_RESUME), SetMinimalSize(60, 44), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_QUEUE_RESUME),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_build_queue_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::MobileBuildQueue, WindowClass::None,
	{},
	_nested_mobile_build_queue_widgets
);

/** Open the queue sheet (from the pill while constructions wait, round 9 design, 7). */
void ShowMobileBuildQueue(size_t focus)
{
	if (GetMobileBuildQueueSize() == 0) return;
	MobileBuildQueueWindow *w = dynamic_cast<MobileBuildQueueWindow *>(FindWindowById(WindowClass::MobileBuildQueue, 0));
	if (w == nullptr) {
		w = new MobileBuildQueueWindow(_mobile_build_queue_desc);
		MobileShowInSheet(w);
	}
	if (focus != SIZE_MAX) w->Focus(focus);
	w->SetDirty();
}

/* --- Bridge chips --- */

/** A chip on the map for a bridge offered on a track line (round 9 design, 6): what it is, and a tap to change it. */
struct MobileBridgeChipWindow : Window {
	std::string title; ///< The bridge's name, or the crossing.
	std::string detail; ///< Its length, speed and cost, or "Tap to bridge instead".
	bool used = false; ///< A bridge is built there.
	bool blocked = false; ///< No bridge can cross there: the line can't be built.

	MobileBridgeChipWindow(WindowDesc &desc, size_t index) : Window(desc)
	{
		this->InitNested(static_cast<WindowNumber>(index));
		this->flags.Reset(WindowFlag::WhiteBorder);
		this->Refresh();
	}

	/** Take the span's state again. */
	void Refresh()
	{
		const MobileBridgeSpan *span = GetMobileBridgeSpan(this->window_number);
		if (span == nullptr) return;
		this->used = span->used;
		this->blocked = span->blocked;
		if (span->blocked) {
			this->title = GetString(STR_MOBILE_BRIDGE_CHIP_TOO_LONG);
		} else if (span->used) {
			this->title = GetString(GetBridgeSpec(span->bridge_type)->material);
		} else {
			StringID offer;
			switch (span->crossing) {
				case MobileCrossing::Road: offer = STR_MOBILE_BRIDGE_CHIP_OFFER_ROAD; break;
				case MobileCrossing::Valley: offer = STR_MOBILE_BRIDGE_CHIP_OFFER_VALLEY; break;
				default: offer = STR_MOBILE_BRIDGE_CHIP_OFFER_RAIL; break;
			}
			this->title = GetString(offer);
		}
		this->detail = GetMobileBridgeSpanDetail(this->window_number);
		this->SetDirty();
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MBC_CHIP) return;
		/* White, with a border in the selection colour for a bridge, amber for an offer, red where no bridge fits. */
		int px = std::max(1, ScaleGUITrad(2));
		GfxFillRect(r, this->blocked ? PixelColour{MobileClassicColourIndex(0xC93C3C)} : (this->used ? PixelColour{MobileClassicColourIndex(0x2F6FE0)} : PixelColour{MobileClassicColourIndex(0xF2A20C)}));
		GfxFillRect(r.Shrink(px), PC_WHITE);
		Rect tr = r.Shrink(px + ScaleGUITrad(6), px);
		int line = GetCharacterHeight(FontSize::Normal);
		int small = GetCharacterHeight(FontSize::Small);
		int top = CentreBounds(r.top, r.bottom + 1, line + small);
		Rect icon = tr.WithWidth(ScaleGUITrad(16), _current_text_dir != TD_RTL);
		/* No list to open where no bridge fits: a warning sign instead of ▾. */
		if (this->blocked) {
			DrawMobileIconCentred("warning", icon.WithY(top, top + line - 1), ScaleGUITrad(14), PixelColour{MobileClassicColourIndex(0xC93C3C)});
		} else {
			DrawMobileIconCentred("dropdown", icon.WithY(top, top + line - 1), ScaleGUITrad(12), PixelColour{MobileClassicColourIndex(0x1B2230)});
		}
		tr = tr.Indent(ScaleGUITrad(18), _current_text_dir != TD_RTL);
		DrawString(tr.left, tr.right, top, this->title, ExtendedTextColour{PixelColour{MobileClassicColourIndex(0x1B2230)}});
		DrawString(tr.left, tr.right, top + line, this->detail, ExtendedTextColour{PixelColour{MobileClassicColourIndex(0x4A5566)}}, AlignmentH::Start, false, FontSize::Small);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_MBC_CHIP) ShowMobileBridgeSpanList(this, WID_MBC_CHIP, this->window_number);
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget == WID_MBC_CHIP) MobileBuildSetSpanBridge(this->window_number, index);
	}

	/** Follow the span as the map moves. */
	const IntervalTimer<TimerWindow> follow = {std::chrono::milliseconds(30), [this](auto) {
		Point pt;
		if (!GetMobileBridgeSpanScreenPoint(this->window_number, pt)) return;
		/* Above the span, else the first place around it that keeps clear of the handles. */
		int reach = ScaleGUITrad(20);
		int gap = ScaleGUITrad(12);
		std::vector<Point> handles = GetMobileHandleScreenPoints();
		auto covers = [&](int cx, int cy) {
			return std::ranges::any_of(handles, [&](const Point &h) {
				return h.x + reach >= cx && h.x - reach < cx + this->width && h.y + reach >= cy && h.y - reach < cy + this->height;
			});
		};
		int above = pt.y - this->height - gap;
		int below = pt.y + gap;
		int centre = pt.x - this->width / 2;
		int side = this->width / 2 + reach;
		const Point candidates[] = {{centre, above}, {centre, below}, {centre - side, above}, {centre + side, above}, {centre - side, below}, {centre + side, below}};
		int x = centre;
		int y = above;
		for (const Point &c : candidates) {
			if (covers(c.x, c.y)) continue;
			x = c.x;
			y = c.y;
			break;
		}
		if (x != this->left || y != this->top) MoveWindowTo(this, x, y);
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_bridge_chip_widgets = {
	NWidget(WWT_EMPTY, Colours::Invalid, WID_MBC_CHIP), SetMinimalSize(170, 40),
};

static WindowDesc _mobile_bridge_chip_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileBridgeChip, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_bridge_chip_widgets
);

/** Show a chip for each bridge span of the track line in review, and none otherwise (round 9 design, 6). */
void UpdateMobileBridgeChips()
{
	size_t count = IsMobileLayout() ? GetMobileBridgeSpanCount() : 0;
	std::vector<Window *> old;
	for (Window *w : Window::Iterate()) {
		if (w->window_class == WindowClass::MobileBridgeChip) old.push_back(w);
	}
	for (Window *w : old) {
		if (static_cast<size_t>(w->window_number) >= count) w->Close();
	}
	for (size_t i = 0; i < count; i++) {
		MobileBridgeChipWindow *w = dynamic_cast<MobileBridgeChipWindow *>(FindWindowById(WindowClass::MobileBridgeChip, static_cast<WindowNumber>(i)));
		if (w == nullptr) w = new MobileBridgeChipWindow(_mobile_bridge_chip_desc, i);
		w->Refresh();
	}
}

/* --- News banner --- */

/** The news banner: the headline of the desktop status bar's ticker in its own window, shown for as long as the ticker runs. */
struct MobileNewsWindow : Window {
	static constexpr int TICKER_STOP = 1640; ///< Scrolling is finished when the counter reaches this value, as on the desktop status bar.
	int ticker_scroll = 0; ///< Position of the scrolling text.

	MobileNewsWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MN_TEXT) return;
		const NewsItem *ni = GetStatusbarNews();
		if (ni == nullptr) return;
		/* A static headline, truncated with an ellipsis: scrolling text is hard to read on a phone and starts empty. */
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		std::string headline = StrMakeValid(ni->GetStatusText(), StringValidationSetting::ReplaceTabCrNlWithSpace);
		DrawString(tr.left, tr.right, CentreBounds(r.top, r.bottom, GetCharacterHeight(FontSize::Normal)), headline, TextColour::Black);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MN_TEXT: ShowStatusbarNewsMessage(); break;
			case WID_MN_DISMISS: this->Close(); break;
		}
	}

	/** Restart the ticker for a new item. */
	void Restart()
	{
		this->ticker_scroll = 0;
		this->SetDirty();
	}

	const IntervalTimer<TimerWindow> ticker_scroll_interval = {std::chrono::milliseconds(15), [this](uint count) {
		if (_pause_mode.Any()) return;
		this->ticker_scroll += count;
		if (this->ticker_scroll >= TICKER_STOP) {
			this->Close();
			return;
		}
		this->SetWidgetDirty(WID_MN_TEXT);
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_news_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PUSHBTN, Colours::Yellow, WID_MN_TEXT), SetMinimalSize(120, 32), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_NEWS_TOOLTIP),
		NWidget(WWT_PUSHTXTBTN, Colours::Yellow, WID_MN_DISMISS), SetMinimalSize(40, 32), SetStringTip(STR_MOBILE_CROSS, STR_MOBILE_NEWS_DISMISS_TOOLTIP),
	EndContainer(),
};

static WindowDesc _mobile_news_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileNews, WindowClass::None,
	{WindowDefaultFlag::NoFocus},
	_nested_mobile_news_widgets
);

/** Show the news banner for the current ticker item, restarting it when it is already shown. */
void ShowMobileNewsBanner()
{
	if (MobileNewsWindow *w = dynamic_cast<MobileNewsWindow *>(FindWindowById(WindowClass::MobileNews, 0)); w != nullptr) {
		w->Restart();
		return;
	}
	new MobileNewsWindow(_mobile_news_desc);
	RelocateMobileWindows();
}

/** Hide the news banner. */
void CloseMobileNewsBanner()
{
	CloseWindowById(WindowClass::MobileNews, 0);
}

/**
 * Is the news banner showing a ticker item?
 * @return \c true while the banner is open.
 */
bool IsMobileNewsBannerShown()
{
	return FindWindowById(WindowClass::MobileNews, 0) != nullptr;
}

/* --- First-run tips --- */

/** The tips of a first game, in order (round 5 design §15.2). */
static const StringID _mobile_tips[] = {STR_MOBILE_TIP_1, STR_MOBILE_TIP_2, STR_MOBILE_TIP_3, STR_MOBILE_TIP_4};

/** A first-run tip in the news banner's place: Next (Got it on the last) and Skip tips. */
struct MobileTipsWindow : Window {
	uint tip = 0; ///< The tip shown.

	MobileTipsWindow(WindowDesc &desc) : Window(desc)
	{
		/* Continue where the last game left them (round 6 design §1.9). */
		this->tip = std::min<uint>(_settings_client.gui.mobile_tip_next, std::size(_mobile_tips) - 1);
		this->CreateNestedTree();
		this->UpdateLabel();
		this->FinishInitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	/** Next, or Got it on the last tip. */
	void UpdateLabel()
	{
		this->GetWidget<NWidgetCore>(WID_MTIP_NEXT)->SetString(this->tip + 1 < std::size(_mobile_tips) ? STR_MOBILE_TIP_NEXT : STR_MOBILE_TIP_GOT_IT);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget != WID_MTIP_TEXT) return;
		/* Room for the longest tip wrapped to the banner's narrowest width. */
		int width = ScaleGUITrad(MOBILE_NEWS_WIDTH - 2 * MOBILE_TEXT_INSET - 8);
		uint height = 0;
		for (StringID str : _mobile_tips) height = std::max<uint>(height, GetStringHeight(GetString(STR_MOBILE_TIP_TEXT, 1, std::size(_mobile_tips), str), width));
		size.height = std::max(size.height, height + WidgetDimensions::scaled.framerect.Vertical());
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MTIP_TEXT) return;
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		DrawStringMultiLine(tr, GetString(STR_MOBILE_TIP_TEXT, this->tip + 1, std::size(_mobile_tips), _mobile_tips[this->tip]), TextColour::Black, {AlignmentH::Start, AlignmentV::Middle});
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MTIP_SKIP:
				/* Turning them back on in Settings starts from the first tip. */
				_settings_client.gui.mobile_show_tips = false;
				_settings_client.gui.mobile_tip_next = 0;
				this->Close();
				break;

			case WID_MTIP_NEXT:
				if (this->tip + 1 >= std::size(_mobile_tips)) {
					/* Seen them all: first game only. */
					_settings_client.gui.mobile_show_tips = false;
					_settings_client.gui.mobile_tip_next = 0;
					this->Close();
					break;
				}
				this->tip++;
				_settings_client.gui.mobile_tip_next = static_cast<uint8_t>(this->tip);
				this->UpdateLabel();
				this->SetDirty();
				break;
		}
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_tips_widgets = {
	NWidget(WWT_PANEL, Colours::LightBlue),
		NWidget(NWID_VERTICAL), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MTIP_TEXT), SetFill(1, 0), SetResize(1, 0),
			NWidget(NWID_HORIZONTAL), SetPIP(0, 4, 0),
				NWidget(WWT_PUSHTXTBTN, Colours::LightBlue, WID_MTIP_SKIP), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_TIP_SKIP, STR_MOBILE_TIP_SKIP_TOOLTIP),
				NWidget(NWID_SPACER), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_PUSHTXTBTN, Colours::Blue, WID_MTIP_NEXT), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_TIP_NEXT),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_tips_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileTips, WindowClass::None,
	{WindowDefaultFlag::NoFocus},
	_nested_mobile_tips_widgets
);

/** Show the first-run tips, unless turned off (Settings › Phone › Show tips). */
void ShowMobileTips()
{
	if (!IsMobileLayout() || !_settings_client.gui.mobile_show_tips || _game_mode != GameMode::Normal) return;
	if (FindWindowById(WindowClass::MobileTips, 0) != nullptr) return;
	new MobileTipsWindow(_mobile_tips_desc);
	RelocateMobileWindows();
}

/* --- Layout pass --- */

/** Create the windows of the mobile shell, in place of the main toolbar and the status bar. */
void ShowMobileVitalWindows()
{
	/* ShowVitalWindows() can be called more than once, e.g. after world generation. */
	if (FindWindowById(WindowClass::MobileStatus, 0) == nullptr) new MobileStatusWindow(_mobile_status_desc);
	if (FindWindowById(WindowClass::MobileMinimap, 0) == nullptr) new MobileMinimapWindow(_mobile_minimap_desc);
	UpdateMobileChatButton();
	RelocateMobileWindows();
	ShowMobileTips();
}

/** Height of the sheet filler's panel; the layout pass resizes it. */
static constexpr std::initializer_list<NWidgetPart> _nested_mobile_sheet_filler_widgets = {
	NWidget(WWT_PANEL, Colours::Grey, 0), SetMinimalSize(1, 1), SetResize(1, 1), EndContainer(),
};

/** Fills the strip between a sheet's content and the end of the slot, so the sheet looks attached to the edge. */
struct MobileSheetFillerWindow : Window {
	MobileSheetFillerWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	/** The sheet's content can be closed by its own close box; lay out again when that happens. */
	const IntervalTimer<TimerWindow> check_interval = {std::chrono::milliseconds(250), [](auto) {
		if (!IsSheetOpen()) RelocateMobileWindows();
	}};
};

static WindowDesc _mobile_sheet_filler_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileSheetFiller, WindowClass::None,
	{WindowDefaultFlag::NoFocus},
	_nested_mobile_sheet_filler_widgets
);

/**
 * Fill the part of the sheet slot below the content.
 * @param slot The sheet slot.
 * @param content_bottom First row below the content.
 * @param colour Colour of the content.
 */
static void PlaceSheetFiller(const Rect &slot, int content_bottom, Colours colour)
{
	int gap = slot.bottom + 1 - content_bottom;
	Window *filler = FindWindowById(WindowClass::MobileSheetFiller, 0);
	if (gap <= 0) {
		if (filler != nullptr) filler->Close();
		return;
	}
	if (filler == nullptr) filler = new MobileSheetFillerWindow(_mobile_sheet_filler_desc);
	filler->GetWidget<NWidgetCore>(0)->colour = colour;
	FitWindowTo(filler, slot.Width(), gap);
	MoveWindowTo(filler, slot.left, content_bottom);
	filler->SetDirty();
}

/**
 * Get the colour of a window's outermost panel, to match the filler to it.
 * @param w The window.
 * @return Its colour.
 */
static Colours GetWindowColour(const Window *w)
{
	/* The widget in the bottom left corner is usually the window's background or its list. */
	const NWidgetCore *core = w->nested_root->GetWidgetFromPos(1, w->height - 2);
	return (core != nullptr && core->colour != Colours::Invalid) ? core->colour : Colours::Grey;
}

/**
 * Place all windows of the mobile shell for the current screen size and orientation.
 * Creates the dock in the right orientation when needed.
 */
void RelocateMobileWindows()
{
	if (!IsMobileLayout()) return;

	static bool busy = false; ///< Re-creating windows calls back into the layout pass; finish the outer pass only.
	if (busy) return;
	AutoRestoreBackup busy_guard(busy, true);

	bool landscape = IsLandscape();
	/* A skin may float the chrome further from the edges (Glass); 0 for Classic. */
	const int margin = ScaleGUITrad(MOBILE_MARGIN + MobileSkinChromeMargin());
	UpdateSafeAreaTarget();
	const Rect safe = GetSafeArea();

	/* The dock and the rail toolbar: open the other layout when the orientation changed. */
	MobileDockWindow *dock = dynamic_cast<MobileDockWindow *>(FindWindowById(WindowClass::MobileDock, 0));
	if (dock != nullptr && dock->landscape != landscape) {
		dock->Close();
		dock = nullptr;
		CloseMobileFlyouts();
	}
	if (dock == nullptr) dock = new MobileDockWindow(landscape ? _mobile_dock_landscape_desc : _mobile_dock_portrait_desc, landscape);
	Window *toolbar = GetMobileConstructionToolbar();
	MobileToolbarWindow *generic = dynamic_cast<MobileToolbarWindow *>(toolbar);
	bool toolbar_landscape = generic != nullptr ? generic->landscape : (IsMobileRailToolbarLandscape(toolbar) || IsMobileRoadToolbarLandscape(toolbar));
	if (toolbar != nullptr && toolbar_landscape != landscape) {
		if (generic != nullptr) {
			generic->Recreate();
		} else if (toolbar->window_number == TransportType::Rail) {
			RecreateMobileRailToolbar();
		} else {
			RecreateMobileRoadToolbar();
		}
		toolbar = GetMobileConstructionToolbar();
	}
	/* The bar shown while adding stops to a train takes the toolbar's place. */
	if (toolbar == nullptr) toolbar = FindWindowById(WindowClass::MobileStopsBar, 0);

	/* The dock and the toolbars reach the screen edges (their spacers fill the insets): resize them when the insets change. */
	static Rect last_gaps{};
	Rect gaps = GetMobileEdgeGaps();
	if (gaps.left != last_gaps.left || gaps.top != last_gaps.top || gaps.right != last_gaps.right || gaps.bottom != last_gaps.bottom) {
		last_gaps = gaps;
		dock->ReInit();
		if (toolbar != nullptr) toolbar->ReInit();
	}

	/* Glass and Night float the shell 6 inside the safe area (round 8 design, 4.1); the others reach the edges. */
	const int gap = MobileSkinShellGap();
	const bool floating = gap > 0;
	if (landscape) {
		FitWindowTo(dock, dock->width, floating ? safe.Height() - 2 * gap : _screen.height);
		MoveWindowTo(dock, floating ? safe.left + gap : 0, floating ? safe.top + gap : 0);
	} else {
		FitWindowTo(dock, safe.Width() - 2 * gap, dock->height);
		/* In portrait the rail toolbar replaces the dock. */
		int bottom = floating ? safe.bottom + 1 - gap : _screen.height;
		MoveWindowTo(dock, safe.left + gap, toolbar != nullptr ? _screen.height : bottom - dock->height);
	}
	if (!landscape && toolbar != nullptr) {
		FitWindowTo(toolbar, safe.Width() - 2 * gap, toolbar->height);
		MoveWindowTo(toolbar, safe.left + gap, (floating ? safe.bottom + 1 - gap : _screen.height) - toolbar->height);
	}
	int map_left = landscape ? dock->left + dock->width : safe.left;

	/* The sheet slot: the tab window at the top, the content and its overlay below. */
	int map_right = safe.right + 1;
	if (IsSheetOpen()) {
		Rect slot = GetSheetSlot();
		if (landscape) map_right = slot.left;

		int content_top = slot.top;
		Colours colour = Colours::Grey;
		MobileHubTabsWindow *tabs = dynamic_cast<MobileHubTabsWindow *>(FindWindowById(WindowClass::MobileHubTabs, 0));
		if (tabs != nullptr) {
			tabs->UpdateOrientation(true);
			FitWindowTo(tabs, slot.Width(), tabs->height);
			/* A vehicle page has its own header: the hub's title and tabs go away while it shows (round 8 design, 3.2). */
			const Window *overlay = GetSheetOverlay();
			bool hidden = overlay != nullptr && overlay->window_class == WindowClass::VehicleView;
			MoveWindowTo(tabs, slot.left, hidden ? _screen.height : slot.top);
			content_top += tabs->height;
			colour = _hubs[to_underlying(tabs->hub)].colour;
		}
		int content_bottom = content_top;
		for (Window *w : {GetSheetContent(), GetSheetOverlay()}) {
			if (w == nullptr) continue;
			/* The vehicle page covers the hub's title and type tabs: it has its own header (round 8 design, 3.2). */
			int top = (w == GetSheetOverlay() && w->window_class == WindowClass::VehicleView) ? slot.top : content_top;
			FitWindowTo(w, slot.Width(), slot.bottom + 1 - top);
			MoveWindowTo(w, slot.left, top);
			content_bottom = std::max(content_bottom, w->top + w->height);
			if (tabs == nullptr) colour = GetWindowColour(w);
		}
		PlaceSheetFiller(slot, content_bottom, colour);
	} else {
		CloseWindowById(WindowClass::MobileSheetFiller, 0);
	}

	if (landscape && toolbar != nullptr) {
		/* Its tools don't fit beside a sheet: let it switch to status, Cancel and Build only (it asks IsMobileSheetOpen()). */
		UpdateMobileRailToolbarPlanes(toolbar);
		UpdateMobileRoadToolbarPlanes(toolbar);
		if (MobileToolbarWindow *t = dynamic_cast<MobileToolbarWindow *>(toolbar); t != nullptr) t->UpdateMobileWidgets();
		/* Along the bottom of the map, between the dock and the sheet; tools that don't fit go into More. */
		FitMobileRailToolbarTools(toolbar, map_right - map_left - 2 * gap);
		FitMobileRoadToolbarTools(toolbar, map_right - map_left - 2 * gap);
		FitWindowTo(toolbar, map_right - map_left - 2 * gap, toolbar->height);
		MoveWindowTo(toolbar, map_left + gap, (floating ? safe.bottom + 1 - gap : _screen.height) - toolbar->height);
	}

	/* The floating chrome at the top: against the cutout's shape (and 8 from the rounded corners) where the platform says
	 * where it is; otherwise below the safe area's top. See the round 4 design, section 2.4. */
	int corner = ScaleGUITrad(8);
	if (Window *status = FindWindowById(WindowClass::MobileStatus, 0); status != nullptr) {
		int x = landscape ? map_left + margin : std::max(map_left + margin, corner);
		MoveWindowTo(status, x, GetTopChromeY(x, x + status->width - 1, safe));
	}

	/* The chat button, right of the status pill while online. */
	if (Window *chat = FindWindowById(WindowClass::MobileChatButton, 0); chat != nullptr) {
		if (Window *status = FindWindowById(WindowClass::MobileStatus, 0); status != nullptr) {
			MoveWindowTo(chat, status->left + status->width + margin, status->top);
		}
	}

	if (Window *minimap = FindWindowById(WindowClass::MobileMinimap, 0); minimap != nullptr) {
		/* Glass and Night: round buttons 6 from the right edge, the tree button 6 below (round 10 design, 2). */
		int button_margin = floating ? ScaleGUITrad(6) : margin;
		int x = landscape ? map_right - minimap->width - button_margin : std::min(map_right - minimap->width - button_margin, _screen.width - std::min(corner, button_margin) - minimap->width);
		MoveWindowTo(minimap, x, GetTopChromeY(x, x + minimap->width - 1, safe));
		/* The tree button sits under it, and the heights button under that (round 11 design, 1.2). */
		const Window *above = minimap;
		if (Window *trees = UpdateMobileTreeButton(); trees != nullptr) {
			MoveWindowTo(trees, minimap->left + (minimap->width - trees->width) / 2, minimap->top + minimap->height + button_margin);
			above = trees;
		}
		if (Window *heights = UpdateMobileHeightsButton(); heights != nullptr) {
			/* The button lines up with the ones above; "Heights on" sticks out to its left. */
			const NWidgetBase *button = heights->GetWidget<NWidgetBase>(WID_MHT_BUTTON);
			int left = minimap->left + (minimap->width - static_cast<int>(button->current_x)) / 2 - static_cast<int>(button->pos_x);
			MoveWindowTo(heights, left, above->top + above->height + button_margin);
		}
	}
	/* The heights legend: a chip at the top left, under the pill (round 11 design, 1.2). */
	if (Window *legend = FindWindowById(WindowClass::MobileHeightsLegend, 0); legend != nullptr) {
		if (const Window *status = FindWindowById(WindowClass::MobileStatus, 0); status != nullptr) {
			MoveWindowTo(legend, status->left, status->top + status->height + margin);
		}
	}

	/* The banners stack in that place: news, an error, then a tip. Always below the pill, never over it (round 8 design, 7). */
	int banner_top = landscape ? safe.top + margin : safe.top + ScaleGUITrad(MOBILE_NEWS_TOP_PORTRAIT);
	if (const Window *status = FindWindowById(WindowClass::MobileStatus, 0); status != nullptr && !landscape) banner_top = std::max(banner_top, status->top + status->height + margin);
	for (WindowClass cls : {WindowClass::MobileNews, WindowClass::MobileError, WindowClass::MobileTips}) {
		Window *banner = FindWindowById(cls, 0);
		if (banner == nullptr) continue;
		if (landscape) {
			int width = std::min(ScaleGUITrad(MOBILE_NEWS_WIDTH), map_right - map_left - ScaleGUITrad(16));
			FitWindowTo(banner, width, banner->height);
			MoveWindowTo(banner, CentreBounds(map_left, map_right, banner->width), banner_top);
		} else {
			FitWindowTo(banner, safe.Width() - 2 * margin, banner->height);
			MoveWindowTo(banner, safe.left + margin, banner_top);
		}
		banner_top += banner->height + margin;
	}

	/* The floating Cancel: bottom right of the visible map. */
	if (Window *cancel = FindWindowById(WindowClass::MobileToolCancel, 0); cancel != nullptr) {
		Rect map = GetMobileVisibleMapRect();
		MoveWindowTo(cancel, map.right + 1 - cancel->width - margin, map.bottom + 1 - cancel->height - margin);
	}

	/* The flyouts open next to their button. */
	if (Window *menu = FindWindowById(WindowClass::MobileMenu, 0); menu != nullptr) {
		const NWidgetBase *button = dock->GetWidget<NWidgetBase>(WID_MD_MENU);
		if (landscape) {
			MoveWindowTo(menu, map_left, std::min<int>(dock->top + button->pos_y, safe.bottom + 1 - menu->height));
		} else {
			MoveWindowTo(menu, safe.right + 1 - menu->width - margin, dock->top - menu->height);
		}
	}
	if (MobileBuildMenuWindow *build = dynamic_cast<MobileBuildMenuWindow *>(FindWindowById(WindowClass::MobileBuildMenu, 0)); build != nullptr) {
		if (build->toolbar != nullptr && build->toolbar == toolbar) {
			/* Above the toolbar's category button, left edges aligned. */
			WidgetID category = WID_RAT_CATEGORY;
			if (dynamic_cast<MobileToolbarWindow *>(toolbar) != nullptr) {
				category = WID_MTB_CATEGORY;
			} else if (toolbar->window_number == TransportType::Road) {
				category = WID_ROT_CATEGORY;
			}
			const NWidgetBase *button = toolbar->GetWidget<NWidgetBase>(category);
			int x = toolbar->left + (button != nullptr ? button->pos_x : 0);
			int y = toolbar->top + (button != nullptr ? (int)button->pos_y : 0);
			MoveWindowTo(build, Clamp(x, safe.left, std::max(safe.left, safe.right + 1 - build->width)), std::max(safe.top, y - build->height));
		} else {
			const NWidgetBase *button = dock->GetWidget<NWidgetBase>(WID_MD_BUILD);
			if (landscape) {
				MoveWindowTo(build, map_left, std::max<int>(safe.top, dock->top + button->pos_y + (int)button->current_y - build->height));
			} else {
				int x = dock->left + button->pos_x + ((int)button->current_x - build->width) / 2;
				MoveWindowTo(build, Clamp(x, safe.left, safe.right + 1 - build->width), dock->top - build->height);
			}
		}
	}

	/* A selection in review that a sheet now covers is scrolled back into view. */
	MobileBuildRevealPending();

	MarkWholeScreenDirty();
}

/**
 * Get the part of the map not covered by the mobile layout: without the dock, the status pill row,
 * the construction toolbar and the sheet slot.
 * @return The visible map area, in screen pixels.
 */
Rect GetMobileVisibleMapRect()
{
	Rect r = GetSafeArea();
	if (!IsMobileLayout()) return r;

	if (const Window *dock = FindWindowById(WindowClass::MobileDock, 0); dock != nullptr && dock->top < _screen.height) {
		if (IsLandscape()) {
			r.left = std::max(r.left, dock->left + dock->width);
		} else {
			r.bottom = std::min(r.bottom, dock->top - 1);
		}
	}
	if (const Window *status = FindWindowById(WindowClass::MobileStatus, 0); status != nullptr) {
		r.top = std::max(r.top, status->top + status->height + ScaleGUITrad(MOBILE_MARGIN));
	}
	if (const Window *toolbar = GetMobileBottomBar(); toolbar != nullptr) {
		r.bottom = std::min(r.bottom, toolbar->top - 1);
	}
	if (IsSheetOpen()) {
		Rect slot = GetSheetSlot();
		if (IsLandscape()) {
			r.right = std::min(r.right, slot.left - 1);
		} else {
			r.bottom = std::min(r.bottom, slot.top - 1);
		}
	}
	if (r.right < r.left) r.right = r.left;
	if (r.bottom < r.top) r.bottom = r.top;
	return r;
}

/**
 * How far the centre of the visible map is from the centre of the screen.
 * @return The offset in screen pixels; zero outside the mobile layout.
 */
Point GetMobileMapCentreOffset()
{
	if (!IsMobileLayout()) return {0, 0};
	Rect r = GetMobileVisibleMapRect();
	return {(r.left + r.right) / 2 - _screen.width / 2, (r.top + r.bottom) / 2 - _screen.height / 2};
}

/**
 * Show a window in the sheet slot, replacing the sheet's content; e.g. the bridge list.
 * @param w The window.
 */
void MobileShowInSheet(Window *w)
{
	if (w == nullptr || !IsMobileLayout()) return;
	CloseWindowById(WindowClass::MobileHubTabs, 0);
	if (Window *old = GetSheetContent(); old != nullptr && old != w) old->Close();
	_sheet.content_cls = w->window_class;
	_sheet.content_num = w->window_number;
	RelocateMobileWindows();
}

/** Close whatever fills the sheet slot (e.g. from the construction toolbar's "Show tools"). */
void CloseMobileSheetPublic()
{
	CloseMobileSheet();
	RelocateMobileWindows();
}

/**
 * Is the sheet slot in use?
 * @return \c true when a hub, a picker or an info window fills it.
 */
/**
 * The sheet slot on the screen, while a sheet is open (the skins round only its outer corners).
 * @param[out] r The slot.
 * @return \c false when no sheet is open.
 */
bool GetMobileSheetRect(Rect &r)
{
	if (!IsMobileLayout() || !IsSheetOpen()) return false;
	r = GetSheetSlot();
	return true;
}

bool IsMobileSheetOpen()
{
	return IsMobileLayout() && IsSheetOpen();
}

/**
 * Show an info window (a town, a station) in the sheet slot: over a hub's list when a hub is open, so closing it
 * returns to the list; otherwise as the sheet's content.
 * @param w The window.
 */
void MobileShowInfoWindow(Window *w)
{
	if (w == nullptr || !IsMobileLayout()) return;
	if (FindWindowById(WindowClass::MobileHubTabs, 0) != nullptr && GetSheetContent() != w) {
		MobileDockOverlayInSheet(w);
		return;
	}
	MobileShowInSheet(w);
}

/**
 * Open the Build flyout from a construction toolbar's category button; for rail it also lists the rail types.
 * @param toolbar The toolbar.
 * @param widget The category button.
 */
void ShowMobileBuildFlyoutForToolbar(Window *toolbar, [[maybe_unused]] WidgetID widget)
{
	if (FindWindowById(WindowClass::MobileBuildMenu, 0) != nullptr) {
		CloseMobileFlyouts();
		return;
	}
	CloseMobileFlyouts();
	new MobileBuildMenuWindow(_mobile_build_menu_desc, toolbar);
	RelocateMobileWindows();
}

/* --- Error banner --- */

/** Errors outside construction toolbars: a red banner where the news banner goes. */
struct MobileErrorWindow : Window {
	std::string text; ///< The error.
	bool resume = false; ///< A yellow "paused while you were away" banner; tapping it unpauses.

	MobileErrorWindow(WindowDesc &desc, std::string &&text, bool resume = false) : Window(desc), text(std::move(text)), resume(resume)
	{
		this->CreateNestedTree();
		if (resume) {
			this->GetWidget<NWidgetCore>(WID_MERR_TEXT)->colour = Colours::Yellow;
			this->GetWidget<NWidgetCore>(WID_MERR_DISMISS)->colour = Colours::Yellow;
		}
		this->FinishInitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		/* The "paused while you were away" banner is one line, 32 tall (round 8 design, 7); errors may take two. */
		if (widget == WID_MERR_TEXT && !this->resume) size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal) * 2 + padding.height);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MERR_TEXT) return;
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect);
		if (this->resume) {
			DrawString(tr.left, tr.right, CentreBounds(r.top, r.bottom, GetCharacterHeight(FontSize::Normal)), this->text, TextColour::Black, AlignmentH::Centre);
			return;
		}
		DrawStringMultiLineWithClipping(tr, this->text, this->resume ? TextColour::Black : TextColour::White, AlignmentH::Centre);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_MERR_TEXT && this->resume && _pause_mode.Test(PauseMode::Normal)) Command<Commands::Pause>::Post(PauseMode::Normal, false);
		if (widget == WID_MERR_TEXT || widget == WID_MERR_DISMISS) this->Close();
	}

	void Close([[maybe_unused]] int data = 0) override
	{
		this->Window::Close();
		/* At the main menu in portrait the panel sat below the banner; in a game a full sheet stopped below it. */
		if (_game_mode == GameMode::Menu) {
			RelocateMobileMainMenu();
		} else {
			RelocateMobileWindows();
		}
	}

	/**
	 * Show another error.
	 * @param text The error.
	 */
	void Replace(std::string &&text)
	{
		this->text = std::move(text);
		this->timeout.Reset();
		this->SetDirty();
	}

	/** Hide after the same time the desktop error window stays. */
	TimeoutTimer<TimerWindow> timeout = {std::chrono::seconds(std::max<int>(1, _settings_client.gui.errmsg_duration)), [this]() {
		this->Close();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_error_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PUSHBTN, Colours::Red, WID_MERR_TEXT), SetMinimalSize(120, 32), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_ERROR_TOOLTIP),
		NWidget(WWT_PUSHTXTBTN, Colours::Red, WID_MERR_DISMISS), SetMinimalSize(40, 32), SetStringTip(STR_MOBILE_CROSS, STR_MOBILE_ERROR_TOOLTIP),
	EndContainer(),
};

static WindowDesc _mobile_error_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileError, WindowClass::None,
	{WindowDefaultFlag::NoFocus},
	_nested_mobile_error_widgets
);

/**
 * Show an error the mobile way: in the construction toolbar's status line when one is open, otherwise in a red banner.
 * @param summary The summary ("Can't build ...").
 * @param detail The reason; may be empty.
 * @return \c true when the error was shown; \c false to show it in an error window as usual.
 */
bool ShowMobileError(const std::string &summary, const std::string &detail)
{
	if (!IsMobileLayout()) return false;
	std::string text = detail.empty() ? summary : (summary.empty() ? detail : summary + " " + detail);
	if (MobileBuildHandleError(detail.empty() ? summary : detail)) return true;

	if (MobileErrorWindow *w = dynamic_cast<MobileErrorWindow *>(FindWindowById(WindowClass::MobileError, 0)); w != nullptr) {
		w->Replace(std::move(text));
		return true;
	}
	new MobileErrorWindow(_mobile_error_desc, std::move(text));
	RelocateMobileWindows();
	return true;
}

/**
 * A warning at the main menu (e.g. missing sprites in the base graphics): the red banner, centred at the top.
 * @param text The warning.
 */
void ShowMobileMenuBanner(std::string &&text)
{
	CloseWindowById(WindowClass::MobileError, 0);
	Window *w = new MobileErrorWindow(_mobile_error_desc, std::move(text));
	PlaceMobileMenuBanner(w);
}

/**
 * Place the main menu's banner: centred at the top of the safe area, at most 480 wide.
 * @param w The banner.
 */
void PlaceMobileMenuBanner(Window *w)
{
	Rect safe = VideoDriver::GetInstance() != nullptr ? VideoDriver::GetInstance()->GetSafeArea() : Rect{0, 0, _screen.width - 1, _screen.height - 1};
	int left = safe.left;
	/* Landscape: beside the menu panel, which sits on the left. */
	if (const Window *menu = FindWindowById(WindowClass::SelectGame, 0); menu != nullptr && IsMobileLandscapeLayout()) left = menu->left + menu->width;
	int margin = ScaleGUITrad(MOBILE_MARGIN);
	int width = std::min(ScaleGUITrad(480), safe.right + 1 - left - 2 * margin);
	FitWindowTo(w, width, w->height);
	MoveWindowTo(w, CentreBounds(left, safe.right + 1, w->width), safe.top + margin);
}

/**
 * Say how the constructions queued while paused went (round 9 design, 7): yellow when all were built, red otherwise.
 * @param text The result.
 * @param failed Some of them failed.
 */
void ShowMobileQueueResult(const std::string &text, bool failed)
{
	if (!IsMobileLayout()) return;
	CloseWindowById(WindowClass::MobileError, 0);
	new MobileErrorWindow(_mobile_error_desc, std::string(text), !failed);
	RelocateMobileWindows();
}

/**
 * Tell the player the game waited for them. The TrueType skins say it in the pill until the game runs again (round 11
 * design, 3.1); the classic skins show a yellow banner, and tapping it continues the game.
 */
void ShowMobileResumeBanner()
{
	if (!IsMobileLayout() || _game_mode != GameMode::Normal || !_pause_mode.Test(PauseMode::Normal)) return;
	if (MobileSkinOneSurface()) {
		_mobile_paused_away = true;
		return;
	}
	CloseWindowById(WindowClass::MobileError, 0);
	new MobileErrorWindow(_mobile_error_desc, GetString(STR_MOBILE_RESUME_BANNER), true);
	RelocateMobileWindows();
}

/**
 * Close the flyouts when a tap lands outside them; the tap is consumed so it does not reach the map.
 * @param w The window under the tap.
 * @return \c true when the tap was consumed.
 */
bool MobileConsumeOutsideTap(const Window *w)
{
	if (!IsMobileMenus()) return false;
	/* A tap outside a confirmation cancels it. */
	if (Window *query = FindWindowByClass(WindowClass::ConfirmPopupQuery); query != nullptr && w != query && (w == nullptr || w->window_class != WindowClass::DropdownMenu)) {
		query->Close();
		return true;
	}
	if (!IsMobileLayout()) return false;
	if (w == nullptr || w->window_class == WindowClass::MobileMenu || w->window_class == WindowClass::MobileBuildMenu || w->window_class == WindowClass::MobileRailMore || w->window_class == WindowClass::DropdownMenu) return false;
	if (!IsMobileFlyoutOpen()) return false;

	CloseMobileFlyouts();
	SetWindowDirty(WindowClass::MobileDock, 0);
	return true;
}

/**
 * A tap on the map did nothing else: close one level of the open panel (round 8 design, 2; gui.mobile_tap_closes_panels).
 * The sheet's overlay (an information window) goes first, then the sheet; then the newspaper or the message history.
 * Nothing closes while a construction tool is in use or a dialog waits for an answer.
 * @return \c true when something was closed.
 */
bool MobileCloseOnMapTap()
{
	if (!IsMobileLayout() || !_settings_client.gui.mobile_tap_closes_panels) return false;
	if ((_thd.place_mode & HT_DRAG_MASK) != HT_NONE || GetMobileBuildState() == MobileBuildState::Pending || GetMobileBuildState() == MobileBuildState::BridgePicking) return false;
	/* Dialogs need an answer. */
	for (WindowClass cls : {WindowClass::ConfirmPopupQuery, WindowClass::QueryString, WindowClass::ErrorMessage, WindowClass::NetworkAskRelay, WindowClass::NetworkAskSurvey}) {
		if (FindWindowByClass(cls) != nullptr) return false;
	}

	/* With the keyboard up (the chat, a search box), the first tap only hides it (round 8 design, 2). */
	/* Map clicks are handled before the click moves the focus, so the edit box still has it here. */
	if (EditBoxInGlobalFocus() && !FocusedWindowIsConsole()) {
		_focused_window->UnfocusFocusedWidget();
		return true;
	}
	if (Window *overlay = GetSheetOverlay(); overlay != nullptr) {
		overlay->Close();
		_sheet.overlay_cls = WindowClass::Invalid;
		RelocateMobileWindows();
		return true;
	}
	if (IsSheetOpen()) {
		CloseMobileSheet();
		SetWindowDirty(WindowClass::MobileDock, 0);
		return true;
	}
	for (WindowClass cls : {WindowClass::MobileChat, WindowClass::News, WindowClass::MessageHistory}) {
		if (Window *w = FindWindowByClass(cls); w != nullptr) {
			w->Close();
			return true;
		}
	}
	return false;
}

/**
 * Handle the Android back button: close the topmost flyout, then the sheet, then leave build mode.
 * @return \c true when something was closed.
 */
bool MobileHandleBack()
{
	if (!IsMobileMenus()) return false;

	/* An open confirmation is cancelled; an open dropdown closes without changing anything. */
	if (Window *query = FindWindowByClass(WindowClass::ConfirmPopupQuery); query != nullptr) {
		query->Close();
		return true;
	}
	if (Window *dropdown = FindWindowByClass(WindowClass::DropdownMenu); dropdown != nullptr) {
		dropdown->Close();
		return true;
	}
	/* Full-screen pages: Back goes back a level, or closes them. */
	if (Window *settings = FindWindowById(WindowClass::MobileSettings, 0); settings != nullptr) {
		settings->OnClick({}, WID_MSET_BACK, 1);
		return true;
	}
	if (Window *new_game = FindWindowByClass(WindowClass::GenerateLandscape); new_game != nullptr && _game_mode == GameMode::Menu) {
		new_game->Close();
		return true;
	}
	if (Window *saveload = FindWindowById(WindowClass::SaveLoad, 0); saveload != nullptr && _game_mode == GameMode::Menu) {
		saveload->Close();
		return true;
	}
	if (!IsMobileLayout()) return false;

	if (IsMobileFlyoutOpen()) {
		CloseMobileFlyouts();
		return true;
	}
	/* In build mode: cancel the drag, then the selection in review, then drop the tool. */
	if (MobileBuildBack()) return true;
	if (Window *overlay = GetSheetOverlay(); overlay != nullptr) {
		overlay->Close();
		_sheet.overlay_cls = WindowClass::Invalid;
		return true;
	}
	if (IsSheetOpen()) {
		CloseMobileSheet();
		return true;
	}
	if (IsConstructionToolbarOpen()) {
		CloseConstructionToolbars();
		return true;
	}
	/* Nothing open: Back opens the menu (the user's request, 14 Dec), where Exit and Quit are. */
	if (_game_mode == GameMode::Normal) {
		OnMobileMenuClick();
		return true;
	}
	/* Back never leaves the game: that is "Exit to main menu" and "Quit game" (round 11 design, 2). */
	return true;
}

/**
 * Show a window on top of the sheet content, e.g. a town opened from the town list.
 * Closing it, or the sheet, returns to the content.
 * @param w The window to dock.
 */
void MobileDockOverlayInSheet(Window *w)
{
	if (w == nullptr || !IsMobileLayout() || !IsSheetOpen()) return;
	if (Window *old = GetSheetOverlay(); old != nullptr && old != w) old->Close();
	_sheet.overlay_cls = w->window_class;
	_sheet.overlay_num = w->window_number;
	RelocateMobileWindows();
}

/**
 * Position for windows that align to the main toolbar on desktop, such as construction toolbars.
 * @param window_width Width of the window.
 * @return Top-left corner, centred over the map below the status pill.
 */
Point GetMobileToolbarAlignedWindowPosition(int window_width)
{
	const Window *dock = FindWindowById(WindowClass::MobileDock, 0);
	Rect safe = GetSafeArea();
	int map_left = (dock != nullptr && IsLandscape()) ? dock->left + dock->width : safe.left;
	return {std::max(map_left, CentreBounds(map_left, safe.right + 1, window_width)), safe.top + ScaleGUITrad(MOBILE_MAP_STRIP)};
}

/**
 * Draw the warning sign that starts an error in a status line: the mono `warning` icon in the skin's warning colour
 * (red in Classic) in every skin, the size of the text (round 8 design, 7.1).
 * @param tr Where the status text goes.
 * @param r The status widget, to centre the sign in.
 * @return Where the text goes now, after the sign.
 */
Rect DrawMobileStatusWarning(const Rect &tr, const Rect &r)
{
	bool rtl = _current_text_dir == TD_RTL;
	int size = GetCharacterHeight(FontSize::Normal);
	ExtendedTextColour warning = MobileSkinTextColour(MobileSkinText::Warning, TextColour::Red);
	PixelColour colour = IsMobileSkinned() ? PixelColour{static_cast<uint8_t>(to_underlying(warning.colour))} : PC_RED;
	if (DrawMobileIcon("warning", rtl ? tr.right - size + 1 : tr.left, CentreBounds(r.top, r.bottom + 1, size), size, colour)) {
		return tr.Indent(size + WidgetDimensions::scaled.hsep_normal, rtl);
	}
	/* Without the icon sheet: the classic warning sprite. */
	Dimension d = GetSpriteSize(SPR_WARNING_SIGN);
	DrawSprite(SPR_WARNING_SIGN, PAL_NONE, rtl ? tr.right - d.width + 1 : tr.left, CentreBounds(r.top, r.bottom, d.height));
	return tr.Indent(d.width + WidgetDimensions::scaled.hsep_normal, rtl);
}

/**
 * Is a window the overlay shown in the sheet (a page over a hub's list)?
 * @param w The window.
 * @return \c true when it is.
 */
bool IsMobileSheetOverlay(const Window *w)
{
	return w != nullptr && GetSheetOverlay() == w;
}

/**
 * Make the portrait sheet full height or half height (a vehicle's card opens its page full height).
 * @param full Full height.
 */
void SetMobileSheetFull(bool full)
{
	_sheet.full = full;
}

/** Close the sheet with whatever it shows (a page's ✕, round 8 design, 3.2). */
void CloseMobileSheetFromPage()
{
	CloseMobileSheet();
}

/** @return The height of the soft keyboard in screen pixels; 0 when it's hidden, or there is none. */
int GetMobileKeyboardHeight()
{
#ifdef __ANDROID__
	return AndroidGetKeyboardHeight();
#else
	return 0;
#endif
}

/** Show or hide Android's navigation bar after the setting changed; its icons follow the skin (dark on a light skin). */
void ApplyMobileSystemBars()
{
#ifdef __ANDROID__
	AndroidApplySystemBars(_settings_client.gui.mobile_show_navigation_bar, IsMobileSkinLight());
#endif
}

/** Switch between the desktop and the mobile layout after the setting changed. */
void ApplyMobileLayoutSetting()
{
	if (_game_mode == GameMode::Menu) return;

	CloseMobileFlyouts();
	CloseMobileSheet();
	for (WindowClass cls : {WindowClass::MainToolbar, WindowClass::Statusbar, WindowClass::MobileStatus, WindowClass::MobileDock,
			WindowClass::MobileMinimap, WindowClass::MobileNews}) {
		CloseWindowById(cls, 0, true);
	}
	ShowVitalWindows();
	RelocateAllWindows(_screen.width, _screen.height);
	MarkWholeScreenDirty();
}

/**
 * The spacing of a list sheet in the TrueType skins (round 10 design, 3): the search row 10 below the tabs and 12 from
 * the sides, the footer text 16 from the sides. Call before FinishInitNested().
 * @param w The list window.
 * @param search A widget in the search row (its row gets the padding), or -1.
 * @param footer The footer text, or -1.
 */
void ApplyMobileListSpacing(Window *w, WidgetID search, WidgetID footer)
{
	if (!MobileSkinOneSurface()) return;
	if (search >= 0) {
		NWidgetBase *row = w->GetWidget<NWidgetBase>(search)->parent;
		if (row != nullptr) row->SetPadding(10, 12, 10, 12);
	}
	if (footer >= 0) w->GetWidget<NWidgetBase>(footer)->SetPadding(0, MOBILE_LIST_INSET, 0, MOBILE_LIST_INSET);
}

/**
 * The line above a list sheet's footer in the TrueType skins: `row.line` across the sheet (round 10 design, 3).
 * @param r The footer text widget (padded 16 from the sides).
 */
void DrawMobileListFooterLine(const Rect &r)
{
	if (!MobileSkinOneSurface()) return;
	int inset = ScaleGUITrad(MOBILE_LIST_INSET);
	DrawMobileRowLine(r.left - inset, r.right + inset, r.top);
}

/**
 * Where a sheet list's text goes: 16 from the sides in the TrueType skins (round 10 design, 3), the frame and 8 in the
 * others.
 * @param r The list widget.
 * @return The text area.
 */
Rect GetMobileListTextRect(const Rect &r)
{
	if (MobileSkinOneSurface()) return r.Shrink(ScaleGUITrad(MOBILE_LIST_INSET), WidgetDimensions::scaled.framerect.top, ScaleGUITrad(MOBILE_LIST_INSET), WidgetDimensions::scaled.framerect.bottom);
	return r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
}

/**
 * Draw a cell of a toolbar's More sheet (round 10 design, 4): one style for every cell, no fill; the tool in use in
 * select, radius 12. Classic keeps a button frame on every cell.
 * @param r The cell.
 * @param sprite The tool's icon.
 * @param label The tool's name.
 * @param active Whether the tool is in use.
 * @param disabled Whether the tool can't be used now.
 */
void DrawMobileMoreCell(const Rect &r, SpriteID sprite, StringID label, bool active, bool disabled, std::string_view mono)
{
	if (!MobileSkinOneSurface()) {
		DrawFrameRect(r, Colours::Grey, active ? FrameFlag::Lowered : FrameFlags{});
	} else if (active) {
		AutoRestoreBackup select(_mobile_skin_lowered_select, true);
		AutoRestoreBackup radius(_mobile_skin_radius, 12);
		DrawFrameRect(r, Colours::Grey, FrameFlag::Lowered);
	}
	DrawMobileIconButton(r, sprite, label, active, disabled, FontSize::Normal, mono);
}

/**
 * Place a toolbar's More sheet: as wide as the toolbar, directly above it (round 10 design, 4).
 * @param more The More sheet.
 * @param toolbar Its toolbar.
 */
void PlaceMobileMoreSheet(Window *more, const Window *toolbar)
{
	int gap = MobileSkinShellGap();
	FitWindowTo(more, toolbar->width, more->height);
	MoveWindowTo(more, toolbar->left, std::max(0, toolbar->top - more->height - gap));
}

/* --- Track piece menu --- */

/** The long-press menu of the six track pieces, as a 3×2 grid of their icons (round 10 design, 9.3). */
struct MobilePieceMenuWindow : Window {
	int current; ///< The piece in review.
	std::array<bool, 6> there; ///< Pieces already on the tile, which can't be chosen.
	Point anchor; ///< Where its bottom left corner goes: above the toolbar's status line.

	/** Icon of each piece, in the cycle's order: X, Y, then the corners top, right, bottom, left. */
	static inline const std::string_view icons[] = {"piece_x", "piece_y", "piece_n", "piece_e", "piece_s", "piece_w"};
	/** Name of each piece, in the cycle's order. */
	static inline const StringID names[] = {STR_MOBILE_PIECE_X, STR_MOBILE_PIECE_Y, STR_MOBILE_PIECE_TOP, STR_MOBILE_PIECE_RIGHT, STR_MOBILE_PIECE_BOTTOM, STR_MOBILE_PIECE_LEFT};

	MobilePieceMenuWindow(WindowDesc &desc, int current, const std::array<bool, 6> &there, Point anchor) : Window(desc), current(current), there(there), anchor(anchor)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	Point OnInitialPosition([[maybe_unused]] int16_t sm_width, int16_t sm_height, [[maybe_unused]] int window_number) override
	{
		return {Clamp(this->anchor.x, 0, std::max(0, _screen.width - sm_width)), std::max(0, this->anchor.y - sm_height)};
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget < WID_MPM_FIRST || widget > WID_MPM_LAST) return;
		int i = widget - WID_MPM_FIRST;
		bool chosen = i == this->current;
		bool disabled = this->there[i];
		/* One style for every cell, no fill; the piece in review in select (as More's cells). */
		if (chosen) {
			AutoRestoreBackup select(_mobile_skin_lowered_select, true);
			AutoRestoreBackup radius(_mobile_skin_radius, 12);
			DrawFrameRect(r, Colours::Grey, FrameFlag::Lowered);
		} else if (!MobileSkinOneSurface()) {
			DrawFrameRect(r, Colours::Grey, {});
		}
		int small = GetCharacterHeight(FontSize::Small);
		int icon = ScaleGUITrad(28);
		int gap = ScaleGUITrad(4);
		int top = CentreBounds(r.top, r.bottom + 1, icon + gap + small);
		int left = CentreBounds(r.left, r.right + 1, icon);
		Rect ir{left, top, left + icon - 1, top + icon - 1};
		if (!MobileSkinDrawMonoIcon(icons[i], ir, 28, chosen, disabled)) {
			DrawMobileIconCentred(icons[i], ir, icon, disabled ? PC_GREY : PC_BLACK);
		}
		DrawString(r.left, r.right, top + icon + gap, names[i], disabled ? TextColour::Grey : TextColour::Black, AlignmentH::Centre, false, FontSize::Small);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget < WID_MPM_FIRST || widget > WID_MPM_LAST) return;
		int i = widget - WID_MPM_FIRST;
		if (this->there[i]) return;
		this->Close();
		MobileBuildSetTrackPiece(i);
	}

	void OnFocusLost(bool closing) override
	{
		/* A tap anywhere else closes it, as a dropdown list. */
		if (!closing) this->Close();
	}
};

/** A cell of the piece menu: 68×68, icon and name. */
#define MOBILE_PIECE_CELL(index) NWidget(WWT_EMPTY, Colours::Invalid, WID_MPM_FIRST + (index)), SetMinimalSize(68, 68), SetFill(1, 0)

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_piece_menu_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_VERTICAL), SetPadding(6), SetPIP(0, 6, 0),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0),
				MOBILE_PIECE_CELL(0), MOBILE_PIECE_CELL(1), MOBILE_PIECE_CELL(2),
			EndContainer(),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0),
				MOBILE_PIECE_CELL(3), MOBILE_PIECE_CELL(4), MOBILE_PIECE_CELL(5),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

#undef MOBILE_PIECE_CELL

static WindowDesc _mobile_piece_menu_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobilePieceMenu, WindowClass::None,
	{},
	_nested_mobile_piece_menu_widgets
);

/**
 * Open the long-press menu of track pieces above a toolbar's status line (round 10 design, 9.3).
 * @param toolbar The construction toolbar.
 * @param status Its status line widget.
 * @param current The piece in review, in the cycle's order.
 * @param there Which pieces are already on the tile.
 */
void ShowMobilePieceMenu(const Window *toolbar, WidgetID status, int current, const std::array<bool, 6> &there)
{
	CloseWindowById(WindowClass::MobilePieceMenu, 0);
	const NWidgetBase *nwid = toolbar->GetWidget<NWidgetBase>(status);
	Point anchor{toolbar->left + (nwid != nullptr ? static_cast<int>(nwid->pos_x) : 0), toolbar->top - MobileSkinShellGap()};
	new MobilePieceMenuWindow(_mobile_piece_menu_desc, current, there, anchor);
}

/**
 * The mono icon of a widget whose sprite another tool shares (round 11 design: Shape, the heights button; Curve).
 * @param w The window.
 * @param widget The widget.
 * @return The icon, or empty for the sprite's own.
 */
std::string_view MobileWidgetMonoIcon(const Window *w, WidgetID widget)
{
	if (w == nullptr || !IsMobileSkinned() || !GetMobileSkin().mono_icons) return {};
	std::string_view icon;
	if (w->window_class == WindowClass::ScenarioGenerateLandscape && widget == WID_TT_MOBILE_SHAPE) icon = "shape";
	if (w->window_class == WindowClass::ScenarioGenerateLandscape && widget == WID_TT_MOBILE_BRUSH) icon = "brush";
	if (w->window_class == WindowClass::MobileHeightsButton && widget == WID_MHT_BUTTON) icon = "heights";
	if (w->window_class == WindowClass::BuildToolbar && w->window_number == TransportType::Rail && widget == WID_RAT_CURVE) icon = "curve";
	return !icon.empty() && HasMobileIcon(icon) ? icon : std::string_view{};
}

/**
 * The arrow of "Along ↗ / Along ↘", drawn because the fonts have no diagonal arrows (round 11 design, 3.5).
 * @param x Left edge.
 * @param y Top edge.
 * @param size Its width and height.
 * @param down Down and right (↘, a station along Y); else up and right (↗, along X).
 */
void DrawMobileAlongArrow(int x, int y, int size, bool down)
{
	PixelColour colour = IsMobileSkinned() ? MobileSkinTextPixelColour(MobileSkinText::Primary) : PC_BLACK;
	int thick = std::max(1, ScaleGUITrad(1) * 3 / 2);
	int head = std::max(2, size / 2);
	int x0 = x, x1 = x + size - 1;
	int y0 = down ? y : y + size - 1;
	int y1 = down ? y + size - 1 : y;
	int dy = down ? -1 : 1; // From the tip back along the shaft, vertically.
	GfxDrawLine(x0, y0, x1, y1, colour, thick);
	GfxDrawLine(x1, y1, x1 - head, y1, colour, thick);
	GfxDrawLine(x1, y1, x1, y1 + dy * head, colour, thick);
}
