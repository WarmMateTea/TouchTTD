/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file dropdown.cpp Implementation of the dropdown widget. */

#include "stdafx.h"
#include "core/backup_type.hpp"
#include "dropdown_type.h"
#include "dropdown_func.h"
#include "stringfilter_type.h"
#include "querystring_gui.h"
#include "strings_func.h"
#include "sound_func.h"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "window_gui.h"
#include "window_func.h"
#include "zoom_func.h"
#include "mobile_gui.h"
#include "mobile_skin.h"

#include "widgets/dropdown_widget.h"

#include "table/strings.h"

#include "dropdown_common_type.h"

#include "safeguards.h"

/**
 * Creates new #DropDownListDividerItem.
 * @return Unique pointer to newly created drop down item.
 */
std::unique_ptr<DropDownListItem> MakeDropDownListDividerItem()
{
	return std::make_unique<DropDownListDividerItem>(-1);
}

/**
 * Creates new #DropDownListStringItem.
 * @param str The string to show on this item in the drop down menu.
 * @param value The value to use when the item becomes selected.
 * @param masked Whether the item should be masked out.
 * @param shaded Whether the item should be shaded.
 * @return Unique pointer to newly created drop down item.
 */
std::unique_ptr<DropDownListItem> MakeDropDownListStringItem(StringID str, int value, bool masked, bool shaded)
{
	return MakeDropDownListStringItem(GetString(str), value, masked, shaded);
}

/** @copydoc MakeDropDownListStringItem */
std::unique_ptr<DropDownListItem> MakeDropDownListStringItem(std::string &&str, int value, bool masked, bool shaded)
{
	return std::make_unique<DropDownListStringItem>(std::move(str), value, masked, shaded);
}

/**
 * Creates new #DropDownListIconItem.
 * @param sprite The sprite id to use as an icon on the side of the string.
 * @param palette The palette to use when drawing icon.
 * @param str The string to show on this item in the drop down menu.
 * @param value The value to use when the item becomes selected.
 * @param masked Whether the item should be masked out.
 * @param shaded Whether the item should be shaded.
 * @return Unique pointer to newly created drop down item.
 */
std::unique_ptr<DropDownListItem> MakeDropDownListIconItem(SpriteID sprite, PaletteID palette, StringID str, int value, bool masked, bool shaded)
{
	return std::make_unique<DropDownListIconItem>(sprite, palette, GetString(str), value, masked, shaded);
}

/**
 * @copydoc MakeDropDownListIconItem
 * @param dim The rect specifying what part from the sprite should be used as an icon.
 */
std::unique_ptr<DropDownListItem> MakeDropDownListIconItem(const Dimension &dim, SpriteID sprite, PaletteID palette, StringID str, int value, bool masked, bool shaded)
{
	return std::make_unique<DropDownListIconItem>(dim, sprite, palette, GetString(str), value, masked, shaded);
}

/**
 * Creates new #DropDownListCheckedItem.
 * @param checked Whether the tick before the string should be visible or not.
 * @param str The string to show on this item in the drop down menu.
 * @param value The value to use when the item becomes selected.
 * @param masked Whether the item should be masked out.
 * @param shaded Whether the item should be shaded.
 * @param indent By what factor the tick and string should be indent.
 * @return Unique pointer to newly created drop down item.
 */
std::unique_ptr<DropDownListItem> MakeDropDownListCheckedItem(bool checked, StringID str, int value, bool masked, bool shaded, uint indent)
{
	return std::make_unique<DropDownListCheckedItem>(indent, checked, GetString(str), value, masked, shaded);
}

static constexpr std::initializer_list<NWidgetPart> _nested_dropdown_menu_widgets = {
	NWidget(NWID_VERTICAL),
		NWidget(NWID_SELECTION, Colours::Invalid, WID_DM_TITLE_SEL),
			NWidget(WWT_PANEL, Colours::End, WID_DM_TITLE), SetFill(1, 0), SetResize(1, 0),
			EndContainer(),
		EndContainer(),
		NWidget(NWID_SELECTION, Colours::Invalid, WID_DM_FILTER_SEL),
			NWidget(WWT_PANEL, Colours::End, WID_DM_FILTER_PANEL),
				NWidget(WWT_EDITBOX, Colours::End, WID_DM_FILTER), SetResize(1, 0), SetFill(1, 0), SetPadding(2), SetStringTip(STR_LIST_FILTER_OSKTITLE, STR_LIST_FILTER_TOOLTIP),
			EndContainer(),
		EndContainer(),
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_PANEL, Colours::End, WID_DM_ITEMS), SetScrollbar(WID_DM_SCROLL),
			EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_DM_SHOW_SCROLL),
				NWidget(NWID_VSCROLLBAR, Colours::End, WID_DM_SCROLL),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

/** Height of a dropdown row in the mobile layout, in GUI pixels at 1x (round 10 design, 6). */
static constexpr int MOBILE_DROPDOWN_ROW_HEIGHT = 44;
/** Mobile layout: lists with more items than this are a bottom sheet rather than a list at their control (round 10 design, 6). */
static constexpr size_t MOBILE_DROPDOWN_SHORT_LIST = 6;

/**
 * Height of a dropdown row: the item's own height, or a finger-sized row in the mobile layout.
 * @param item The item.
 * @return The height in pixels.
 */
static uint GetDropDownItemHeight(const DropDownListItem &item)
{
	if (!IsMobileMenus() || item.Height() == 0) return item.Height();
	return std::max<uint>(item.Height(), ScaleGUITrad(MOBILE_DROPDOWN_ROW_HEIGHT));
}

/** Window description for dropdown menus. */
static WindowDesc _dropdown_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::DropdownMenu, WindowClass::None,
	{},
	_nested_dropdown_menu_widgets
);

/** Drop-down menu window */
/** Mobile layout: the open dropdown list, whose scrim darkens every other window (round 10 design, 6). */
static const Window *_mobile_scrim_list = nullptr;

struct DropdownWindow : Window {
	WidgetID parent_button{}; ///< Parent widget number where the window is dropped from.
	Rect wi_rect{}; ///< Rect of the button that opened the dropdown.
	DropDownList list{}; ///< List with dropdown menu items.
	int selected_result = 0; ///< Result value of the selected item in the list.
	int selected_click_result = -1; ///< Click result value, from the OnClick handler of the selected item.
	uint8_t click_delay = 0; ///< Timer to delay selection.
	bool drag_mode = true;
	bool above = false; ///< Set if the drop down list is above the drop down widget instead of below.
	DropDownOptions options; ///< Options for this drop down menu.
	int scrolling = 0; ///< If non-zero, auto-scroll the item list (one time).
	Point position{}; ///< Position of the topleft corner of the window.
	Scrollbar *vscroll = nullptr;
	std::string * const persistent_filter_text = nullptr; ///< Unmanaged pointer to string for retaining filter text.

	Dimension initial_dim{}; ///< Initial dimension of dropdown menu before filtering.
	Dimension items_dim{}; ///< Calculated cropped and padded dimension for the items widget.

	mutable StringFilter string_filter{}; ///< String filter for filter text.
	QueryString editbox; ///< Editbox for filter text.
	std::string title{}; ///< Mobile layout, portrait: the title of the sheet; empty for none.

	/**
	 * Create a dropdown menu.
	 * @param parent        Parent window.
	 * @param list          Dropdown item list.
	 * @param selected      Initial selected result of the list.
	 * @param button        Widget of the parent window doing the dropdown.
	 * @param wi_rect       Rect of the button that opened the dropdown.
	 * @param wi_colour     Colour of the parent widget.
	 * @param options Drop Down options for this menu.
	 * @param persistent_filter_text Optional pointer to string for retaining filter text.
	 */
	DropdownWindow(Window *parent, DropDownList &&list, int selected, WidgetID button, const Rect wi_rect, Colours wi_colour, DropDownOptions options, std::string * const persistent_filter_text)
			: Window(_dropdown_desc)
			, parent_button(button)
			, wi_rect(wi_rect)
			, list(std::move(list))
			, selected_result(selected)
			, options(options)
			, persistent_filter_text(persistent_filter_text)
			, editbox(60 * MAX_CHAR_LENGTH, 60)
	{
		assert(!this->list.empty());

		this->parent = parent;

		this->CreateNestedTree();

		this->GetWidget<NWidgetStacked>(WID_DM_FILTER_SEL)->SetDisplayedPlane(this->options.Test(DropDownOption::Filterable) ? 0 : SZSP_HORIZONTAL);
		this->GetWidget<NWidgetCore>(WID_DM_TITLE)->colour = wi_colour;
		/* Mobile layout: only a long list is a sheet, with a title; a short one opens at its control (round 10 design, 6). */
		if (IsMobileMenus() && this->IsMobileLongList()) this->title = GetButtonTitle(parent, button);
		/* A tap opens the list when the finger lifts: don't take that lift as a choice of the row under it. */
		if (IsMobileMenus()) this->drag_mode = false;
		/* Black 35 % over everything else while the list is open (round 10 design, 6). */
		if (IsMobileMenus()) {
			_mobile_scrim_list = this;
			MarkWholeScreenDirty();
		}
		this->GetWidget<NWidgetStacked>(WID_DM_TITLE_SEL)->SetDisplayedPlane(this->title.empty() ? SZSP_HORIZONTAL : 0);
		this->GetWidget<NWidgetCore>(WID_DM_FILTER_PANEL)->colour = wi_colour;
		this->GetWidget<NWidgetCore>(WID_DM_FILTER)->colour = wi_colour;
		this->GetWidget<NWidgetCore>(WID_DM_ITEMS)->colour = wi_colour;
		this->GetWidget<NWidgetCore>(WID_DM_SCROLL)->colour = wi_colour;
		this->vscroll = this->GetScrollbar(WID_DM_SCROLL);
		this->UpdateSizeAndPosition();

		this->querystrings[WID_DM_FILTER] = &this->editbox;

		this->FinishInitNested(0);

		if (this->options.Test(DropDownOption::Filterable)) {
			this->SetFocusedWidget(WID_DM_FILTER);
			if (this->persistent_filter_text != nullptr && !this->persistent_filter_text->empty()) {
				this->editbox.text.Assign(*this->persistent_filter_text);
				this->UpdateFilter();
			}
		}

		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void Close([[maybe_unused]] int data = 0) override
	{
		this->UnfocusFocusedWidget();
		if (_mobile_scrim_list == this) {
			_mobile_scrim_list = nullptr;
			MarkWholeScreenDirty();
		}

		/* Finish closing the dropdown, so it doesn't affect new window placement.
		 * Also mark it dirty in case the callback deals with the screen. (e.g. screenshots). */
		this->Window::Close();

		if (this->persistent_filter_text != nullptr) {
			*this->persistent_filter_text = this->editbox.text.GetText();
		}

		Point pt = _cursor.pos;
		pt.x -= this->parent->left;
		pt.y -= this->parent->top;
		this->parent->OnDropdownClose(pt, this->parent_button, this->selected_result, this->selected_click_result, this->options.Test(DropDownOption::InstantClose));

		/* Set flag on parent widget to indicate that we have just closed. */
		NWidgetCore *nwc = this->parent->GetWidget<NWidgetCore>(this->parent_button);
		if (nwc != nullptr) nwc->disp_flags.Set(NWidgetDisplayFlag::DropdownClosed);
	}

	void OnFocusLost(bool closing) override
	{
		if (!closing) {
			this->options.Reset(DropDownOption::InstantClose);

			/* Focus was taken by a child window, so stay open. */
			if (_focused_window != nullptr && _focused_window->parent == this) return;

			this->Close();
		}
	}

	/**
	 * Get height of filter edit panel.
	 * @return Height of filter edit panel, or zero if not filtering.
	 */
	/**
	 * The title of a portrait dropdown sheet: the label of the button that opened it (round 5 design, 3.6),
	 * or what the window names it (\c Window::GetMobileDropDownTitle()).
	 * A dropdown button shows the current value, so its tooltip is used; other buttons use their text, else their tooltip.
	 * @param parent The window with the button.
	 * @param button The button.
	 * @return The title; empty for none.
	 */
	static std::string GetButtonTitle(const Window *parent, WidgetID button)
	{
		if (std::string title = parent->GetMobileDropDownTitle(button); !title.empty()) return title;
		const NWidgetCore *nwc = parent->GetWidget<NWidgetCore>(button);
		if (nwc == nullptr) return {};
		StringID str = nwc->type == WWT_DROPDOWN ? INVALID_STRING_ID : nwc->GetString();
		if (str != INVALID_STRING_ID && str != STR_NULL && str != STR_EMPTY) {
			std::string text = parent->GetWidgetString(button, str);
			if (!text.empty()) return text;
		}
		StringID tip = nwc->GetToolTip();
		if (tip == INVALID_STRING_ID || tip == STR_NULL || tip == STR_EMPTY) return {};
		return GetString(tip);
	}

	/**
	 * Height of the portrait sheet's title row.
	 * @return The height in pixels; 0 without a title.
	 */
	uint GetTitleHeight() const
	{
		if (this->title.empty()) return 0;
		return ScaleGUITrad(MOBILE_DROPDOWN_ROW_HEIGHT);
	}

	uint GetFilterBoxHeight() const
	{
		if (!this->options.Test(DropDownOption::Filterable)) return 0;

		/* The edit panel widget does not exist yet so we don't know its real size. Calculate it instead. */
		return GetCharacterHeight(FontSize::Normal) + WidgetDimensions::scaled.fullbevel.Vertical() * 3;
	}

	/**
	 * Fit dropdown list into available height, rounding to average item size. Width is adjusted if scrollbar is present.
	 * @param[in,out] desired Desired dimensions of dropdown list.
	 * @param list Dimensions of the list itself, without padding or cropping.
	 * @param available_height Available height to fit list within.
	 */
	void FitAvailableHeight(Dimension &desired, const Dimension &list, uint available_height)
	{
		available_height -= this->GetFilterBoxHeight();

		if (desired.height < available_height) return;

		/* If the dropdown doesn't fully fit, we a need a dropdown. */
		uint avg_height = list.height / (uint)this->list.size();
		uint rows = std::max((available_height - WidgetDimensions::scaled.dropdownlist.Vertical()) / avg_height, 1U);

		desired.width = std::max(list.width, desired.width - NWidgetScrollbar::GetVerticalDimension().width);
		desired.height = rows * avg_height + WidgetDimensions::scaled.dropdownlist.Vertical();
	}

	/**
	 * Get the height of the dropdown list, excluding filtered items.
	 * @return Height of visible items in dropdown list.
	 */
	uint GetVisibleHeight() const
	{
		uint height = 0;
		for (const auto &item : this->list) {
			if (!this->FilterByText(*item)) continue;
			height += GetDropDownItemHeight(*item);
		}
		return height;
	}

	/**
	 * Update size and position of window to fit dropdown list into available space.
	 */
	void UpdateSizeAndPosition()
	{
		Rect button_rect = this->wi_rect.Translate(this->parent->left, this->parent->top);

		/* Get the dimensions required for the list. */
		Dimension list_dim = GetDropDownListDimension(this->list);

		/* Set up dimensions for the items widget. */
		Dimension widget_dim = list_dim;
		widget_dim.width += WidgetDimensions::scaled.dropdownlist.Horizontal();
		widget_dim.height += WidgetDimensions::scaled.dropdownlist.Vertical();

		/* Width should match at least the width of the parent widget. */
		widget_dim.width = std::max<uint>(widget_dim.width, button_rect.Width());

		if (IsMobileMenus() && this->UpdateMobileSizeAndPosition(widget_dim, list_dim)) return;

		/* Available height below (or above, if the dropdown is placed above the widget). */
		uint available_height_below = std::max(GetMainViewBottom() - button_rect.bottom - 1, 0);
		uint available_height_above = std::max(button_rect.top - 1 - GetMainViewTop(), 0);

		/* Is it better to place the dropdown above the widget? */
		if (widget_dim.height > available_height_below && available_height_above > available_height_below) {
			FitAvailableHeight(widget_dim, list_dim, available_height_above);
			this->above = true;
			this->position.y = button_rect.top - widget_dim.height - this->GetFilterBoxHeight();
			this->GetWidget<NWidgetCore>(WID_DM_FILTER_PANEL)->GetParentWidget<NWidgetVertical>()->bottom_up = true;
		} else {
			FitAvailableHeight(widget_dim, list_dim, available_height_below);
			this->above = false;
			this->position.y = button_rect.bottom + 1;
			this->GetWidget<NWidgetCore>(WID_DM_FILTER_PANEL)->GetParentWidget<NWidgetVertical>()->bottom_up = false;
		}

		if (_current_text_dir == TD_RTL) {
			/* In case the list is wider than the parent button, the list should be right aligned to the button and overflow to the left. */
			this->position.x = button_rect.right + 1 - (int)(widget_dim.width + (list_dim.height > widget_dim.height ? NWidgetScrollbar::GetVerticalDimension().width : 0));
		} else {
			this->position.x = button_rect.left;
		}

		this->initial_dim = widget_dim;
		this->items_dim = widget_dim;
		this->GetWidget<NWidgetStacked>(WID_DM_SHOW_SCROLL)->SetDisplayedPlane(list_dim.height > widget_dim.height ? 0 : SZSP_NONE);

		/* Capacity is the average number of items visible */
		this->vscroll->SetCapacity(widget_dim.height - WidgetDimensions::scaled.dropdownlist.Vertical());
		this->vscroll->SetStepSize(list_dim.height / this->list.size());
		this->vscroll->SetCount(this->GetVisibleHeight());

		/* If the dropdown is positioned above the parent widget, start selection at the bottom. */
		if (this->above) this->vscroll->SetPosition(INT_MAX);
	}

	/**
	 * Mobile layout: is the list long, so a bottom sheet rather than a list at its control (round 10 design, 6)?
	 * @return \c true for more than 6 items, or rows taller than half the screen.
	 */
	bool IsMobileLongList() const
	{
		if (this->list.size() > MOBILE_DROPDOWN_SHORT_LIST) return true;
		uint height = 0;
		for (const auto &item : this->list) height += GetDropDownItemHeight(*item);
		return height > static_cast<uint>(_screen.height / 2);
	}

	/**
	 * Mobile layout (round 10 design, 6): a short list opens at its control, 4 below it (or 4 above when it doesn't fit
	 * below), right edge on the control's right edge, as wide as the control or the longest item plus 56, at most the
	 * window's width less 20. A long list is a sheet along the bottom of the visible map, full width, scrolled to the
	 * chosen item.
	 * @param[in,out] widget_dim Size of the items widget.
	 * @param list_dim Size of the whole list.
	 * @return \c true when the position was set here.
	 */
	bool UpdateMobileSizeAndPosition(Dimension &widget_dim, const Dimension &list_dim)
	{
		Rect map = GetMobileVisibleMapRect();
		int row = ScaleGUITrad(MOBILE_DROPDOWN_ROW_HEIGHT);
		int pad = WidgetDimensions::scaled.dropdownlist.Vertical();
		this->above = false;
		this->GetWidget<NWidgetCore>(WID_DM_FILTER_PANEL)->GetParentWidget<NWidgetVertical>()->bottom_up = false;

		if (!this->IsMobileLongList()) {
			Rect button = this->wi_rect.Translate(this->parent->left, this->parent->top);
			int gap = ScaleGUITrad(4);
			int widest = std::max<int>(button.Width(), static_cast<int>(list_dim.width + WidgetDimensions::scaled.dropdownlist.Horizontal()) + ScaleGUITrad(56) - ScaleGUITrad(MOBILE_TEXT_INSET));
			int limit = std::max(button.Width(), std::min(this->parent->width, _screen.width) - ScaleGUITrad(20));
			widget_dim.width = std::min(widest, limit);
			int height = static_cast<int>(widget_dim.height) + static_cast<int>(this->GetFilterBoxHeight());
			/* The whole screen inside its edge insets: the control may be in a sheet, below the visible map. */
			Rect edges = GetMobileEdgeGaps();
			int below = (_screen.height - 1 - edges.bottom) - (button.bottom + gap);
			int above = (button.top - gap) - edges.top;
			if (height > below && above > below) {
				/* Above the control, bottom edge 4 above it. */
				if (height > above) widget_dim.height = std::max(1, (above - static_cast<int>(this->GetFilterBoxHeight()) - pad) / row) * row + pad;
				this->position.y = button.top - gap - static_cast<int>(widget_dim.height) - static_cast<int>(this->GetFilterBoxHeight());
			} else {
				if (height > below) widget_dim.height = std::max(1, (below - static_cast<int>(this->GetFilterBoxHeight()) - pad) / row) * row + pad;
				this->position.y = button.bottom + 1 + gap;
			}
			/* Right edge on the control's right edge, kept 8 inside the screen (not against its edge). */
			int margin = ScaleGUITrad(8);
			this->position.x = Clamp(button.right + 1 - static_cast<int>(widget_dim.width), margin, std::max(margin, _screen.width - margin - static_cast<int>(widget_dim.width)));
		} else {
			/* A long list: a sheet along the bottom of the visible map, full width. */
			int margin = ScaleGUITrad(8);
			widget_dim.width = std::max(map.Width() - 2 * margin, 0);
			uint max_height = std::min<uint>(_screen.height * 6 / 10, map.Height()) - this->GetTitleHeight();
			if (widget_dim.height > max_height) {
				uint rows = std::max<uint>((max_height - pad) / row, 1);
				widget_dim.height = rows * row + pad;
			}
			this->position.x = map.left + margin;
			this->position.y = map.bottom + 1 - static_cast<int>(widget_dim.height) - static_cast<int>(this->GetFilterBoxHeight()) - static_cast<int>(this->GetTitleHeight());
		}

		this->initial_dim = widget_dim;
		this->items_dim = widget_dim;
		this->GetWidget<NWidgetStacked>(WID_DM_SHOW_SCROLL)->SetDisplayedPlane(list_dim.height > widget_dim.height ? 0 : SZSP_NONE);
		this->vscroll->SetCapacity(widget_dim.height - pad);
		this->vscroll->SetStepSize(row);
		this->vscroll->SetCount(this->GetVisibleHeight());
		/* Scrolled to the chosen item. */
		int offset = 0;
		for (const auto &item : this->list) {
			if (item->result == this->selected_result) {
				this->vscroll->ScrollTowards(offset);
				break;
			}
			offset += GetDropDownItemHeight(*item);
		}
		return true;
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget == WID_DM_ITEMS) size = this->items_dim;
		if (widget == WID_DM_TITLE) size.height = std::max<uint>(size.height, this->GetTitleHeight());
	}

	Point OnInitialPosition([[maybe_unused]] int16_t sm_width, [[maybe_unused]] int16_t sm_height, [[maybe_unused]] int window_number) override
	{
		return this->position;
	}

	/**
	 * Find the dropdown item under the cursor.
	 * @param[out] result Selected item, if function returns \c true.
	 * @param[out] click_result Click result from OnClick of Selected item, if function returns \c true.
	 * @return Cursor points to a dropdown item.
	 */
	bool GetDropDownItem(int &result, int &click_result)
	{
		if (GetWidgetFromPos(this, _cursor.pos.x - this->left, _cursor.pos.y - this->top) < 0) return false;

		const Rect &r = this->GetWidget<NWidgetBase>(WID_DM_ITEMS)->GetCurrentRect().Shrink(WidgetDimensions::scaled.dropdownlist).Shrink(WidgetDimensions::scaled.dropdowntext, RectPadding::zero);
		int click_y = _cursor.pos.y - this->top - r.top;
		int y = -this->vscroll->GetPosition();
		int y_end = r.Height();

		for (const auto &item : this->list) {
			if (!this->FilterByText(*item)) continue;
			int item_height = GetDropDownItemHeight(*item);

			/* Skip items that are scrolled up */
			if (y > y_end) break;
			if (click_y >= y && click_y < y + item_height) {
				if (item->masked || !item->Selectable()) return false;
				result = item->result;
				click_result = item->OnClick(r.WithY(0, item_height - 1), {_cursor.pos.x - this->left, click_y - y});
				return true;
			}
			y += item_height;
		}

		return false;
	}

	/**
	 * Filter individual dropdown item
	 * @param item Item to filter.
	 * @return true iff the item should appear in the filtered list.
	 */
	bool FilterByText(const DropDownListItem &item) const
	{
		/* Do not filter if the filter text box is empty */
		if (this->string_filter.IsEmpty()) return true;

		/* Filter table name */
		this->string_filter.ResetState();
		item.FilterText(this->string_filter);

		return this->string_filter.GetState();
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_DM_TITLE) {
			Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
			DrawString(tr.left, tr.right, CentreBounds(r.top, r.bottom, GetCharacterHeight(FontSize::Normal)), this->title, TextColour::White);
			return;
		}
		if (widget != WID_DM_ITEMS) return;

		Colours colour = this->GetWidget<NWidgetCore>(widget)->colour;

		Rect ir = r.Shrink(WidgetDimensions::scaled.dropdownlist);
		if (ir.Height() == 0) return;

		/* Setup a clipping rectangle... */
		DrawPixelInfo tmp_dpi;
		if (!FillDrawPixelInfo(&tmp_dpi, ir)) return;
		/* ...but keep coordinates relative to the window. */
		tmp_dpi.left += ir.left;
		tmp_dpi.top += ir.top;
		AutoRestoreBackup dpi_backup(_cur_dpi, &tmp_dpi);

		int y = -this->vscroll->GetPosition();
		int y_end = ir.Height();

		for (const auto &item : this->list) {
			if (!this->FilterByText(*item)) continue;
			int item_height = GetDropDownItemHeight(*item);

			/* Skip items that are scrolled up */
			if (y > y_end) break;
			if (y > -item_height) {
				Rect full = ir.Translate(0, y).WithHeight(item_height);

				bool selected = (this->selected_result == item->result) && item->Selectable() && this->selected_click_result < 0;
				if (IsMobileMenus()) {
					/* Touch rows: the item centred in a tall row, inset from the left; the selected row with a tick, in
					 * select in the skins (round 10 design, 6), lowered in Classic. */
					if (selected) {
						AutoRestoreBackup select(_mobile_skin_lowered_select, true);
						DrawFrameRect(full, colour, FrameFlag::Lowered);
					}
					/* Inset at both ends: the ✓ isn't against the border (the user, 14 Dec). */
					Rect inner = full.Shrink(WidgetDimensions::scaled.dropdowntext, RectPadding::zero).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET + 4), 0);
					int pad = (item_height - static_cast<int>(item->Height())) / 2;
					inner.top += pad;
					inner.bottom = inner.top + item->Height() - 1;
					if (selected) {
						Dimension tick = GetStringBoundingBox(STR_JUST_CHECKMARK);
						DrawString(inner.left, inner.right, CentreBounds(full.top, full.bottom, tick.height), STR_JUST_CHECKMARK, TextColour::Black, AlignmentH::End);
						inner = inner.Indent(tick.width + WidgetDimensions::scaled.hsep_wide, _current_text_dir != TD_RTL);
					}
					item->Draw(full.WithY(inner.top, inner.bottom), inner, false, -1, colour);
				} else {
					if (selected) GfxFillRect(full, PC_BLACK);
					item->Draw(full, full.Shrink(WidgetDimensions::scaled.dropdowntext, RectPadding::zero), selected, selected ? this->selected_click_result : -1, colour);
				}
			}
			y += item_height;
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget != WID_DM_ITEMS) return;
		int result, click_result;
		if (this->GetDropDownItem(result, click_result)) {
			this->click_delay = 4;
			this->selected_result = result;
			this->selected_click_result = click_result;
			this->SetDirty();
		}
	}

	/** Rate limit how fast scrolling happens. */
	const IntervalTimer<TimerWindow> scroll_interval = {std::chrono::milliseconds(30), [this](auto) {
		if (this->scrolling == 0) return;

		if (this->vscroll->UpdatePosition(this->scrolling)) this->SetDirty();

		this->scrolling = 0;
	}};

	void OnMouseLoop() override
	{
		if (this->click_delay != 0 && --this->click_delay == 0) {
			/* Close the dropdown, so it doesn't affect new window placement.
			 * Also mark it dirty in case the callback deals with the screen. (e.g. screenshots). */
			if (!this->options.Test(DropDownOption::Persist)) this->Close();
			this->parent->OnDropdownSelect(this->parent_button, this->selected_result, this->selected_click_result);
			return;
		}

		if (this->drag_mode) {
			int result, click_result;

			if (!IsLeftButtonDown()) {
				this->drag_mode = false;
				if (!this->GetDropDownItem(result, click_result)) {
					if (this->options.Test(DropDownOption::InstantClose)) this->Close();
					return;
				}
				this->click_delay = 2;
			} else {
				if (_cursor.pos.y <= this->top + WidgetDimensions::scaled.dropdownlist.top) {
					/* Cursor is above the list, set scroll up */
					this->scrolling = -1;
					return;
				} else if (_cursor.pos.y >= this->top + this->height - WidgetDimensions::scaled.dropdownlist.bottom) {
					/* Cursor is below list, set scroll down */
					this->scrolling = 1;
					return;
				}

				if (!this->GetDropDownItem(result, click_result)) return;
			}

			if (this->selected_result != result || this->selected_click_result != click_result) {
				this->selected_result = result;
				this->selected_click_result = click_result;
				this->SetDirty();
			}
		}
	}

	void ReplaceList(DropDownList &&list, std::optional<int> selected_result)
	{
		this->list = std::move(list);
		if (selected_result.has_value()) this->selected_result = *selected_result;
		this->UpdateSizeAndPosition();
		this->ReInit();
		this->InitializePositionSize(this->position.x, this->position.y, this->nested_root->smallest_x, this->nested_root->smallest_y);
		this->FindWindowPlacementAndResize(this->window_desc.GetDefaultWidth(), this->window_desc.GetDefaultHeight(), true);
		this->SetDirty();
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(this->items_dim.height - WidgetDimensions::scaled.dropdownlist.Vertical());
	}

	/**
	 * Apply text filter to the items in the dropdown list, resizing the window as necessary.
	 */
	void UpdateFilter()
	{
		this->string_filter.SetFilterTerm(this->editbox.text.GetText());

		uint height = this->GetVisibleHeight();
		uint old_height = this->items_dim.height;
		this->items_dim.height = std::min(this->initial_dim.height, height + WidgetDimensions::scaled.dropdownlist.Vertical());
		this->vscroll->SetCount(height);

		if (old_height != this->items_dim.height) {
			this->ReInit();
			if (this->above) {
				/* Drop down list needs to be moved to near the parent drop down button. */
				Rect button_rect = this->wi_rect.Translate(this->parent->left, this->parent->top);
				this->top = button_rect.top - this->items_dim.height - this->GetFilterBoxHeight();
				this->SetDirty();
			}
		} else {
			this->SetDirty();
		}
	}

	void OnEditboxChanged(WidgetID wid) override
	{
		if (wid != WID_DM_FILTER) return;
		this->UpdateFilter();
	}
};

void ReplaceDropDownList(Window *parent, DropDownList &&list, std::optional<int> selected_result)
{
	DropdownWindow *ddw = dynamic_cast<DropdownWindow *>(parent->FindChildWindow(WindowClass::DropdownMenu));
	if (ddw != nullptr) ddw->ReplaceList(std::move(list), selected_result);
}

/**
 * Determine width and height required to fully display a DropDownList
 * @param list The list.
 * @return Dimension required to display the list.
 */
Dimension GetDropDownListDimension(const DropDownList &list)
{
	Dimension dim{};
	for (const auto &item : list) {
		dim.height += GetDropDownItemHeight(*item);
		dim.width = std::max(dim.width, item->Width());
	}
	dim.width += WidgetDimensions::scaled.dropdowntext.Horizontal();
	/* Mobile rows: inset text and room for the tick of the selected row. */
	if (IsMobileMenus()) dim.width += ScaleGUITrad(MOBILE_TEXT_INSET) + GetStringBoundingBox(STR_JUST_CHECKMARK).width + WidgetDimensions::scaled.hsep_wide;
	return dim;
}

/**
 * Show a drop down list.
 * @param w        Parent window for the list.
 * @param list     Prepopulated DropDownList.
 * @param selected The initially selected list item.
 * @param button   The widget which is passed to Window::OnDropdownSelect and OnDropdownClose.
 *                 Unless you override those functions, this should be then widget index of the dropdown button.
 * @param wi_rect  Coord of the parent drop down button, used to position the dropdown menu.
 * @param wi_colour Colour of the parent widget.
 * @param options Drop Down options for this menu.
 * @param persistent_filter_text Optional pointer to string for retaining filter text.
 */
void ShowDropDownListAt(Window *w, DropDownList &&list, int selected, WidgetID button, Rect wi_rect, Colours wi_colour, DropDownOptions options, std::string * const persistent_filter_text)
{
	CloseWindowByClass(WindowClass::DropdownMenu);
	/* A dropdown opened from a widget without a colour of its own (a list drawn by the window) is grey. */
	if (wi_colour >= Colours::End) wi_colour = Colours::Grey;
	new DropdownWindow(w, std::move(list), selected, button, wi_rect, wi_colour, options, persistent_filter_text);
}

/**
 * Show a drop down list.
 * @param w        Parent window for the list.
 * @param list     Prepopulated DropDownList.
 * @param selected The initially selected list item.
 * @param button   The widget within the parent window that is used to determine
 *                 the list's location.
 * @param width    Override the minimum width determined by the selected widget and list contents.
 * @param options Drop Down options for this menu.
 * @param persistent_filter_text Optional pointer to string for retaining filter text.
 */
void ShowDropDownList(Window *w, DropDownList &&list, int selected, WidgetID button, uint width, DropDownOptions options, std::string * const persistent_filter_text)
{
	/* Handle the beep of the player's click. */
	SndClickBeep();

	/* Our parent's button widget is used to determine where to place the drop
	 * down list window. */
	NWidgetCore *nwi = w->GetWidget<NWidgetCore>(button);
	Rect wi_rect      = nwi->GetCurrentRect();
	Colours wi_colour = nwi->colour;

	if ((nwi->type & WWT_MASK) == NWID_BUTTON_DROPDOWN) {
		nwi->disp_flags.Set(NWidgetDisplayFlag::DropdownActive);
	} else {
		nwi->SetLowered(true);
	}
	nwi->SetDirty(w);

	if (width != 0) {
		if (_current_text_dir == TD_RTL) {
			wi_rect.left = wi_rect.right + 1 - ScaleGUITrad(width);
		} else {
			wi_rect.right = wi_rect.left + ScaleGUITrad(width) - 1;
		}
	}

	ShowDropDownListAt(w, std::move(list), selected, button, wi_rect, wi_colour, options, persistent_filter_text);
}

/**
 * Show a dropdown menu window near a widget of the parent window.
 * The result code of the items is their index in the \a strings list.
 * @param w             Parent window that wants the dropdown menu.
 * @param strings       Menu list.
 * @param selected      Index of initial selected item.
 * @param button        Button widget number of the parent window \a w that wants the dropdown menu.
 * @param disabled_mask Bitmask for disabled items (items with their bit set are displayed, but not selectable in the dropdown list).
 * @param hidden_mask   Bitmask for hidden items (items with their bit set are not copied to the dropdown list).
 * @param width         Minimum width of the dropdown menu.
 * @param options Drop Down options for this menu
 * @param persistent_filter_text Optional pointer to string for retaining filter text.
 */
void ShowDropDownMenu(Window *w, std::span<const StringID> strings, int selected, WidgetID button, uint32_t disabled_mask, uint32_t hidden_mask, uint width, DropDownOptions options, std::string * const persistent_filter_text)
{
	DropDownList list;

	uint i = 0;
	for (auto string : strings) {
		if (!HasBit(hidden_mask, i)) {
			list.push_back(MakeDropDownListStringItem(string, i, HasBit(disabled_mask, i)));
		}
		++i;
	}

	if (!list.empty()) ShowDropDownList(w, std::move(list), selected, button, width, options, persistent_filter_text);
}

/**
 * Mobile layout: darken a window under an open dropdown list, at the end of its paint (round 10 design, 6). The list
 * isn't darkened, nor the control that opened it, so it stays above the scrim.
 * @param w The window just painted.
 */
void DrawMobileDropdownScrim(const Window *w)
{
	const DropdownWindow *list = static_cast<const DropdownWindow *>(_mobile_scrim_list);
	if (list == nullptr || w == list) return;
	Rect all{0, 0, w->width - 1, w->height - 1};
	if (w != list->parent) {
		DrawMobileScrim(all);
		return;
	}
	/* Around the control: above, below, left and right of it. */
	const Rect &c = list->wi_rect;
	DrawMobileScrim({all.left, all.top, all.right, c.top - 1});
	DrawMobileScrim({all.left, c.bottom + 1, all.right, all.bottom});
	DrawMobileScrim({all.left, c.top, c.left - 1, c.bottom});
	DrawMobileScrim({c.right + 1, c.top, all.right, c.bottom});
}
