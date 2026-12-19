/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_toolbar.h A construction toolbar of the mobile layout, shared by the landscape, water and airport
 * toolbars (round 5 design, batch 9). The rail and road toolbars predate it and keep their own copies.
 */

#ifndef MOBILE_TOOLBAR_H
#define MOBILE_TOOLBAR_H

#include "window_gui.h"
#include "mobile_build.h"
#include "widgets/mobile_widget.h"
#include "widgets/rail_widget.h"

/**
 * A construction toolbar of the mobile layout: in landscape one bar along the bottom of the map, in portrait two rows
 * replacing the dock. The status line, Turn, Cancel and Build/Undo/Show tools work as in the rail toolbar; the tools
 * are the derived toolbar's own buttons.
 */
struct MobileToolbarWindow : Window {
	const bool landscape; ///< One bar (landscape) rather than two rows (portrait).
	bool tools_hidden = false; ///< A sheet hides the tools and nothing is in progress.
	bool picker_was_open = false; ///< The picker was open at the last update (its hint changes with it).
	WidgetID last_tool = INVALID_WIDGET; ///< The tool selected last.

	MobileToolbarWindow(WindowDesc &desc, bool landscape) : Window(desc), landscape(landscape) {}

	void Close(int data = 0) override;
	void UpdateWidgetSize(WidgetID widget, Dimension &size, const Dimension &padding, Dimension &fill, Dimension &resize) override;
	Point OnInitialPosition(int16_t sm_width, int16_t sm_height, int window_number) override;
	std::string GetWidgetString(WidgetID widget, StringID stringid) const override;

	/** @return Whether a picker of this toolbar fills the sheet slot (the toolbar then shows only its status and Build). */
	virtual bool IsPickerOpen() const { return false; }

	/** @return Whether the open picker leaves the tool row in place (Brush: switching tools stays one tap away). */
	virtual bool PickerKeepsTools() const { return false; }

	/** @return The hint for the selected tool, shown while nothing is in review. */
	virtual StringID GetToolHint() const;

	/** @return The tool whose kind is Demolish, if any. */
	virtual WidgetID GetDemolishTool() const { return INVALID_WIDGET; }

	/** Open this toolbar again in the layout of the new orientation (closes this window). */
	virtual void Recreate() = 0;

	void UpdateMobileHint();
	void UpdateMobileWidgets();
	void DrawStatus(const Rect &r) const;
	bool OnMobileClick(WidgetID widget);
};

Window *GetMobileToolbar();

/** One cell of the More sheet: 68 tall, icon and label (round 10 design, 4). Empty: the window draws the used cells only. */
#define MOBILE_MORE_GRID_CELL(index) NWidget(WWT_EMPTY, Colours::Invalid, WID_RMORE_FIRST + (index)), SetMinimalSize(68, 68), SetFill(1, 0), SetResize(1, 0)

/**
 * The More sheet of the rail and road toolbars (round 10 design, 4): a title row with ✕, then 3 columns of cells, the
 * second and third rows shown when needed. As wide as the toolbar.
 */
#define MOBILE_MORE_GRID_WIDGETS \
	NWidget(WWT_PANEL, Colours::Grey), \
		NWidget(NWID_VERTICAL), SetPadding(6), SetPIP(0, 6, 0), \
			NWidget(NWID_HORIZONTAL), \
				NWidget(WWT_EMPTY, Colours::Invalid, WID_RMORE_TITLE), SetMinimalSize(0, 36), SetFill(1, 0), SetResize(1, 0), \
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RMORE_CLOSE), SetMinimalSize(36, 36), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW), \
			EndContainer(), \
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0), \
				MOBILE_MORE_GRID_CELL(0), MOBILE_MORE_GRID_CELL(1), MOBILE_MORE_GRID_CELL(2), \
			EndContainer(), \
			NWidget(NWID_SELECTION, Colours::Invalid, WID_RMORE_SEL_ROW2), \
				NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0), \
					MOBILE_MORE_GRID_CELL(3), MOBILE_MORE_GRID_CELL(4), MOBILE_MORE_GRID_CELL(5), \
				EndContainer(), \
			EndContainer(), \
			NWidget(NWID_SELECTION, Colours::Invalid, WID_RMORE_SEL_EXTRA), \
				NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0), \
					MOBILE_MORE_GRID_CELL(6), MOBILE_MORE_GRID_CELL(7), MOBILE_MORE_GRID_CELL(8), \
				EndContainer(), \
			EndContainer(), \
		EndContainer(), \
	EndContainer()

/** One tool button of a mobile toolbar. */
#define MOBILE_TOOLBAR_TOOL(widget, sprite, tip) NWidget(WWT_IMGBTN, Colours::Grey, widget), SetMinimalSize(52, 56), SetSpriteTip(sprite, tip)

/** The status line, Turn, Cancel and Build (or Undo, or Show tools) of a mobile toolbar. */
#define MOBILE_TOOLBAR_CONFIRM_PARTS \
	NWidget(WWT_INSET, Colours::Grey, WID_MTB_STATUS), SetMinimalSize(120, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(), \
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MTB_SEL_ROTATE), \
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTB_ROTATE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_BUILD_ROTATE, STR_MOBILE_BUILD_ROTATE_TOOLTIP), \
	EndContainer(), \
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MTB_SEL_CANCEL), \
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTB_CANCEL), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_MOBILE_BUILD_CANCEL_TOOLTIP), \
	EndContainer(), \
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MTB_SEL_CONFIRM), \
		NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MTB_CONFIRM), SetMinimalSize(56, 40), SetStringTip(STR_MOBILE_BUILD_CONFIRM_BUILD, STR_MOBILE_BUILD_CONFIRM_TOOLTIP), \
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTB_UNDO), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_BUILD_UNDO, STR_MOBILE_BUILD_UNDO_TOOLTIP), \
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTB_SHOW_TOOLS), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_BUILD_SHOW_TOOLS, STR_MOBILE_BUILD_SHOW_TOOLS_TOOLTIP), \
	EndContainer()

/** Start of a landscape mobile toolbar, up to its tools (the category button first). */
#define MOBILE_TOOLBAR_LANDSCAPE_BEGIN(category_sprite) \
	NWidget(WWT_PANEL, Colours::Grey), \
		NWidget(NWID_HORIZONTAL), SetPadding(6), SetPIP(0, 6, 0), \
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MTB_SEL_TOOLS), \
				NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0), \
					MOBILE_TOOLBAR_TOOL(WID_MTB_CATEGORY, category_sprite, STR_MOBILE_TOOLBAR_CATEGORY_TOOLTIP), \
					NWidget(NWID_SPACER), SetMinimalSize(0, 0)

/** Start of a landscape mobile toolbar with no category button (Landscaping: land has no types, round 12 design, 1.3). */
#define MOBILE_TOOLBAR_LANDSCAPE_BEGIN_PLAIN \
	NWidget(WWT_PANEL, Colours::Grey), \
		NWidget(NWID_HORIZONTAL), SetPadding(6), SetPIP(0, 6, 0), \
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MTB_SEL_TOOLS), \
				NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0), \
					NWidget(NWID_SPACER), SetMinimalSize(0, 0)

/** End of a landscape mobile toolbar, after its tools. */
#define MOBILE_TOOLBAR_LANDSCAPE_END \
				EndContainer(), \
			EndContainer(), \
			MOBILE_TOOLBAR_CONFIRM_PARTS, \
		EndContainer(), \
		NWidget(WWT_EMPTY, Colours::Invalid, WID_MTB_GAP_BOTTOM), SetFill(1, 0), SetResize(1, 0), \
	EndContainer()

/** Start of a portrait mobile toolbar: row A (Exit, status, Cancel, Build), then row B up to its tools. */
#define MOBILE_TOOLBAR_PORTRAIT_BEGIN(category_sprite) \
	NWidget(WWT_PANEL, Colours::Grey), \
		NWidget(NWID_VERTICAL), SetPadding(6), SetPIP(0, 6, 0), \
			NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0), \
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTB_EXIT), SetMinimalSize(56, 40), SetStringTip(STR_MOBILE_BUILD_EXIT, STR_MOBILE_BUILD_EXIT_TOOLTIP), \
				MOBILE_TOOLBAR_CONFIRM_PARTS, \
			EndContainer(), \
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MTB_SEL_TOOLS), \
				/* Not equal sizes: each tool as wide as its label, the spare width shared, so a toolbar with many tools \
				 * (water: seven) still fits a phone held upright. */ \
				NWidget(NWID_HORIZONTAL), \
					MOBILE_TOOLBAR_TOOL(WID_MTB_CATEGORY, category_sprite, STR_MOBILE_TOOLBAR_CATEGORY_TOOLTIP), SetMinimalSize(40, 56), SetFill(1, 0), SetResize(1, 0)

/** Start of a portrait mobile toolbar with no category button: the tools share its width. */
#define MOBILE_TOOLBAR_PORTRAIT_BEGIN_PLAIN \
	NWidget(WWT_PANEL, Colours::Grey), \
		NWidget(NWID_VERTICAL), SetPadding(6), SetPIP(0, 6, 0), \
			NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0), \
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTB_EXIT), SetMinimalSize(56, 40), SetStringTip(STR_MOBILE_BUILD_EXIT, STR_MOBILE_BUILD_EXIT_TOOLTIP), \
				MOBILE_TOOLBAR_CONFIRM_PARTS, \
			EndContainer(), \
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MTB_SEL_TOOLS), \
				NWidget(NWID_HORIZONTAL)

/** End of a portrait mobile toolbar, after its tools (each with SetFill(1, 0), SetResize(1, 0)). */
#define MOBILE_TOOLBAR_PORTRAIT_END \
				EndContainer(), \
			EndContainer(), \
		EndContainer(), \
		NWidget(WWT_EMPTY, Colours::Invalid, WID_MTB_GAP_BOTTOM), SetFill(1, 0), SetResize(1, 0), \
	EndContainer()

#endif /* MOBILE_TOOLBAR_H */
