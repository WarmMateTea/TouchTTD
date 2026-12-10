/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file goal_gui.cpp GUI for goals. */

#include "stdafx.h"
#include "industry.h"
#include "town.h"
#include "window_gui.h"
#include "strings_func.h"
#include "viewport_func.h"
#include "gui.h"
#include "goal_base.h"
#include "goal_gui.h"
#include "core/geometry_func.hpp"
#include "company_func.h"
#include "company_base.h"
#include "company_gui.h"
#include "story_base.h"
#include "command_func.h"
#include "goal_cmd.h"

#include "widgets/goal_widget.h"

#include "mobile_gui.h"
#include "mobile_skin.h"
#include "zoom_func.h"
#include "widgets/mobile_widget.h"

#include "table/strings.h"

#include "safeguards.h"

/** Goal list columns. */
enum GoalColumn : uint8_t {
	GC_GOAL = 0, ///< Goal text column.
	GC_PROGRESS, ///< Goal progress column.
};

/** Window for displaying goals. */
struct GoalListWindow : public Window {
	Scrollbar *vscroll = nullptr; ///< Reference to the scrollbar widget.

	GoalListWindow(WindowDesc &desc, WindowNumber window_number) : Window(desc)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_GOAL_SCROLLBAR);
		this->FinishInitNested(window_number);
		this->owner = this->window_number;
		NWidgetStacked *wi = this->GetWidget<NWidgetStacked>(WID_GOAL_SELECT_BUTTONS);
		wi->SetDisplayedPlane(window_number == CompanyID::Invalid() ? 1 : 0);
		this->OnInvalidateData(0);
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		if (widget != WID_GOAL_CAPTION) return this->Window::GetWidgetString(widget, stringid);

		if (this->window_number == CompanyID::Invalid()) {
			return GetString(STR_GOALS_SPECTATOR_CAPTION);
		}
		return GetString(STR_GOALS_CAPTION, this->window_number);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_GOAL_GLOBAL_BUTTON:
				ShowGoalsList(CompanyID::Invalid());
				break;

			case WID_GOAL_COMPANY_BUTTON:
				ShowGoalsList(_local_company);
				break;

			case WID_GOAL_LIST: {
				int y = this->vscroll->GetScrolledRowFromWidget(pt.y, this, WID_GOAL_LIST, WidgetDimensions::scaled.framerect.top);
				for (const Goal *s : Goal::Iterate()) {
					if (s->company == this->window_number) {
						if (y == 0) {
							this->HandleClick(s);
							return;
						}
						y--;
					}
				}
				break;
			}

			default:
				break;
		}
	}

	/**
	 * Handle clicking at a goal.
	 * @param s #Goal clicked at.
	 */
	void HandleClick(const Goal *s)
	{
		/* Determine dst coordinate for goal and try to scroll to it. */
		TileIndex xy;
		switch (s->type) {
			case GoalType::None: return;

			case GoalType::Company:
				/* s->dst here is not a tile, but a CompanyID.
				 * Show the window with the overview of the company instead. */
				ShowCompany((CompanyID)s->dst);
				return;

			case GoalType::Tile:
				if (!IsValidTile(s->dst)) return;
				xy = TileIndex{s->dst};
				break;

			case GoalType::Industry:
				if (!Industry::IsValidID(s->dst)) return;
				xy = Industry::Get(s->dst)->location.tile;
				break;

			case GoalType::Town:
				if (!Town::IsValidID(s->dst)) return;
				xy = Town::Get(s->dst)->xy;
				break;

			case GoalType::StoryPage: {
				if (!StoryPage::IsValidID(s->dst)) return;

				/* Verify that:
				 * - if global goal: story page must be global.
				 * - if company goal: story page must be global or of the same company.
				 */
				CompanyID goal_company = s->company;
				CompanyID story_company = StoryPage::Get(s->dst)->company;
				if (goal_company == CompanyID::Invalid() ? story_company != CompanyID::Invalid() : story_company != CompanyID::Invalid() && story_company != goal_company) return;

				ShowStoryBook(static_cast<CompanyID>(this->window_number), static_cast<StoryPageID>(s->dst));
				return;
			}

			default: NOT_REACHED();
		}

		if (IsCtrlPressed()) {
			ShowExtraViewportWindow(xy);
		} else {
			ScrollMainWindowToTile(xy);
		}
	}

	/**
	 * Count the number of lines in this window.
	 * @return the number of lines.
	 */
	uint CountLines()
	{
		/* Count number of (non) awarded goals. */
		uint num = 0;
		for (const Goal *s : Goal::Iterate()) {
			if (s->company == this->window_number) num++;
		}

		/* Count the 'none' lines. */
		if (num == 0) num = 1;

		return num;
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget != WID_GOAL_LIST) return;
		Dimension d = GetStringBoundingBox(STR_GOALS_NONE);

		resize.width = 1;
		fill.height = resize.height = d.height;

		d.height *= 5;
		d.width += WidgetDimensions::scaled.framerect.Horizontal();
		d.height += WidgetDimensions::scaled.framerect.Vertical();
		size = maxdim(size, d);
	}

	/**
	 * Draws a given column of the goal list.
	 * @param column Which column to draw.
	 * @param wid Pointer to the goal list widget.
	 * @param progress_col_width Width of the progress column.
	 */
	void DrawListColumn(GoalColumn column, NWidgetBase *wid, uint progress_col_width) const
	{
		/* Get column draw area. */
		Rect r = wid->GetCurrentRect().Shrink(WidgetDimensions::scaled.framerect);
		bool rtl = _current_text_dir == TD_RTL;

		int pos = -this->vscroll->GetPosition();
		const int cap = this->vscroll->GetCapacity();

		uint num = 0;
		for (const Goal *s : Goal::Iterate()) {
			if (s->company == this->window_number) {
				if (IsInsideMM(pos, 0, cap)) {
					switch (column) {
						case GC_GOAL: {
							/* Display the goal. */
							uint width_reduction = progress_col_width > 0 ? progress_col_width + WidgetDimensions::scaled.framerect.Horizontal() : 0;
							DrawString(r.Indent(width_reduction, !rtl), GetString(STR_GOALS_TEXT, s->text.GetDecodedString()));
							break;
						}

						case GC_PROGRESS:
							if (!s->progress.empty()) {
								StringID str = s->completed ? STR_GOALS_PROGRESS_COMPLETE : STR_GOALS_PROGRESS;
								DrawString(r.WithWidth(progress_col_width, !rtl), GetString(str, s->progress.GetDecodedString()), TextColour::FromString, AlignmentH::ForceRight);
							}
							break;
					}
					r.top += GetCharacterHeight(FontSize::Normal);
				}
				pos++;
				num++;
			}
		}

		if (num == 0) {
			if (column == GC_GOAL && IsInsideMM(pos, 0, cap)) {
				DrawString(r, STR_GOALS_NONE);
			}
		}
	}

	void OnPaint() override
	{
		this->DrawWidgets();

		if (this->IsShaded()) return; // Don't draw anything when the window is shaded.

		/* Calculate progress column width. */
		uint max_width = 0;
		for (const Goal *s : Goal::Iterate()) {
			if (!s->progress.empty()) {
				StringID str = s->completed ? STR_GOALS_PROGRESS_COMPLETE : STR_GOALS_PROGRESS;
				uint str_width = GetStringBoundingBox(GetString(str, s->progress.GetDecodedString())).width;
				if (str_width > max_width) max_width = str_width;
			}
		}

		NWidgetBase *wid = this->GetWidget<NWidgetBase>(WID_GOAL_LIST);
		uint progress_col_width = std::min(max_width, wid->current_x);

		/* Draw goal list. */
		this->DrawListColumn(GC_PROGRESS, wid, progress_col_width);
		this->DrawListColumn(GC_GOAL, wid, progress_col_width);

	}

	void OnResize() override
	{
		this->vscroll->SetCapacityFromWidget(this, WID_GOAL_LIST, WidgetDimensions::scaled.framerect.Vertical());
	}

	/**
	 * Some data on this window has become invalid.
	 * @param data Information about the changed data.
	 * @param gui_scope Whether the call is done from GUI scope. You may not do everything when not in GUI scope. See #InvalidateWindowData() for details.
	 */
	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->vscroll->SetCount(this->CountLines());
		this->SetWidgetDisabledState(WID_GOAL_COMPANY_BUTTON, _local_company == COMPANY_SPECTATOR);
		this->SetWidgetDirty(WID_GOAL_COMPANY_BUTTON);
		this->SetWidgetDirty(WID_GOAL_LIST);
	}
};

/** Widgets of the #GoalListWindow. */
static constexpr std::initializer_list<NWidgetPart> _nested_goals_list_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::Brown),
		NWidget(WWT_CAPTION, Colours::Brown, WID_GOAL_CAPTION),
		NWidget(NWID_SELECTION, Colours::Invalid, WID_GOAL_SELECT_BUTTONS),
			NWidget(WWT_PUSHTXTBTN, Colours::Brown, WID_GOAL_GLOBAL_BUTTON), SetMinimalSize(50, 0), SetStringTip(STR_GOALS_GLOBAL_BUTTON, STR_GOALS_GLOBAL_BUTTON_HELPTEXT),
			NWidget(WWT_PUSHTXTBTN, Colours::Brown, WID_GOAL_COMPANY_BUTTON), SetMinimalSize(50, 0), SetStringTip(STR_GOALS_COMPANY_BUTTON, STR_GOALS_COMPANY_BUTTON_HELPTEXT),
		EndContainer(),
		NWidget(WWT_SHADEBOX, Colours::Brown),
		NWidget(WWT_DEFSIZEBOX, Colours::Brown),
		NWidget(WWT_STICKYBOX, Colours::Brown),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Brown, WID_GOAL_LIST), SetToolTip(STR_GOALS_TOOLTIP_CLICK_ON_SERVICE_TO_CENTER), SetScrollbar(WID_GOAL_SCROLLBAR), SetResize(1, 1), SetMinimalTextLines(2, 0),
		EndContainer(),
		NWidget(NWID_VERTICAL),
			NWidget(NWID_VSCROLLBAR, Colours::Brown, WID_GOAL_SCROLLBAR),
			NWidget(WWT_RESIZEBOX, Colours::Brown),
		EndContainer(),
	EndContainer(),
};

/** Window definition for the goal listing window. */
static WindowDesc _goals_list_desc(
	WindowPosition::Automatic, "list_goals", 500, 127,
	WindowClass::GoalList, WindowClass::None,
	{},
	_nested_goals_list_widgets
);

/** The goals in the mobile layout: global goals, then the company's; a tap goes to a goal's place (round 5 design, 10.4). */
struct MobileGoalsWindow : Window {
	Scrollbar *vscroll = nullptr;

	/** A line of the list: a section header, a goal, or "None". */
	struct Row {
		StringID header = STR_NULL; ///< A header's text, or STR_NULL.
		const Goal *goal = nullptr; ///< The goal of a goal row.
	};

	MobileGoalsWindow(WindowDesc &desc, CompanyID company) : Window(desc)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MWL_SCROLL);
		this->FinishInitNested(company);
		this->UpdateCount();
	}

	/** @return The lines: global goals, then the company's (for a company). */
	std::vector<Row> GetRows() const
	{
		std::vector<Row> rows;
		CompanyID company = static_cast<CompanyID>(this->window_number);
		for (bool global : {true, false}) {
			if (!global && company == CompanyID::Invalid()) continue;
			rows.push_back({global ? STR_MOBILE_GOALS_GLOBAL : STR_MOBILE_GOALS_COMPANY});
			bool any = false;
			for (const Goal *g : Goal::Iterate()) {
				if (g->company != (global ? CompanyID::Invalid() : company)) continue;
				rows.push_back({STR_NULL, g});
				any = true;
			}
			if (!any) rows.push_back({STR_MOBILE_GOALS_NONE});
		}
		return rows;
	}

	/**
	 * Height of a line.
	 * @param row The line.
	 * @return Its height in pixels.
	 */
	static int GetRowHeight(const Row &row)
	{
		if (row.goal != nullptr) return ScaleGUITrad(48);
		/* The TrueType skins: "None" is a list row, 44 (round 10 design, 3); headers stay 32. */
		return ScaleGUITrad(MobileSkinOneSurface() && row.header == STR_MOBILE_GOALS_NONE ? MOBILE_LIST_ROW : 32);
	}

	void UpdateCount()
	{
		int height = 0;
		for (const Row &row : this->GetRows()) height += GetRowHeight(row);
		this->vscroll->SetCount(height);
		this->vscroll->SetStepSize(ScaleGUITrad(48));
	}

	/**
	 * Go to a goal's place, as the desktop's click does.
	 * @param g The goal.
	 */
	void GoTo(const Goal *g)
	{
		TileIndex xy = INVALID_TILE;
		switch (g->type) {
			case GoalType::Company: ShowCompany(static_cast<CompanyID>(g->dst)); return;
			case GoalType::Tile: if (IsValidTile(g->dst)) xy = TileIndex{g->dst}; break;
			case GoalType::Industry: if (Industry::IsValidID(g->dst)) xy = Industry::Get(g->dst)->location.tile; break;
			case GoalType::Town: if (Town::IsValidID(g->dst)) xy = Town::Get(g->dst)->xy; break;
			case GoalType::StoryPage:
				if (StoryPage::IsValidID(g->dst)) ShowStoryBook(static_cast<CompanyID>(this->window_number), static_cast<StoryPageID>(g->dst));
				return;
			default: return;
		}
		if (xy != INVALID_TILE) ScrollMainWindowToTile(xy);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		if (widget != WID_MWL_LIST) return;
		fill.height = resize.height = 1;
		size.height = 4 * ScaleGUITrad(48);
	}

	void OnResize() override
	{
		this->vscroll->SetCapacityFromWidget(this, WID_MWL_LIST);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MWL_LIST) return;
		Rect tr = GetMobileListTextRect(r);
		bool one_surface = MobileSkinOneSurface();
		bool after_item = false; ///< The row above was a goal or "None": a line goes between them (TrueType skins).
		int line = GetCharacterHeight(FontSize::Normal);
		const ExtendedTextColour black{TextColour::Black, {ExtendedTextColourFlag::Forced, ExtendedTextColourFlag::NoShade}};
		int y = tr.top - this->vscroll->GetPosition();
		for (const Row &row : this->GetRows()) {
			int h = GetRowHeight(row);
			if (y + h <= r.top) {
				y += h;
				continue;
			}
			if (y >= r.bottom) break;
			Rect rr = tr.WithY(y, y + h - 1);
			bool header = row.goal == nullptr && row.header != STR_MOBILE_GOALS_NONE;
			if (one_surface && !header && after_item) DrawMobileRowLine(rr.left, rr.right, rr.top);
			after_item = !header;
			if (row.goal == nullptr) {
				/* The TrueType skins: section headers in text.secondary (round 10 design, 3). */
				DrawString(rr.left, rr.right, CentreBounds(rr.top, rr.bottom, line), row.header, header && one_surface ? MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Black) : TextColour::Black);
			} else {
				int ty = CentreBounds(rr.top, rr.bottom, 2 * line);
				DrawString(rr.left, rr.right, ty, row.goal->text.GetDecodedString(), black);
				std::string progress = row.goal->progress.GetDecodedString();
				if (!progress.empty()) DrawString(rr.left, rr.right, ty + line, progress, row.goal->completed ? ExtendedTextColour{TextColour::DarkGreen, {ExtendedTextColourFlag::Forced, ExtendedTextColourFlag::NoShade}} : black);
			}
			if (!one_surface) GfxFillRect(r.left, rr.bottom, r.right, rr.bottom, GetColourGradient(Colours::Brown, Shade::Dark));
			y += h;
		}
	}

	void OnClick(Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget != WID_MWL_LIST) return;
		Rect tr = GetMobileListTextRect(this->GetWidget<NWidgetBase>(WID_MWL_LIST)->GetCurrentRect());
		int y = tr.top - this->vscroll->GetPosition();
		for (const Row &row : this->GetRows()) {
			int h = GetRowHeight(row);
			if (pt.y >= y && pt.y < y + h) {
				if (row.goal != nullptr) this->GoTo(row.goal);
				break;
			}
			y += h;
		}
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->UpdateCount();
		this->SetDirty();
	}
};

/* In the World hub, whose tabs are the title. */
static constexpr std::initializer_list<NWidgetPart> _nested_mobile_goals_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Brown, WID_MWL_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MWL_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Brown, WID_MWL_SCROLL),
	EndContainer(),
};

static WindowDesc _mobile_goals_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::GoalList, WindowClass::None,
	{},
	_nested_mobile_goals_widgets
);

/**
 * Open a goal list window.
 * @param company %Company to display the goals for, use #CompanyID::Invalid() to display global goals.
 */
void ShowGoalsList(CompanyID company)
{
	if (IsMobileLayout()) {
		if (!Company::IsValidID(company)) company = CompanyID::Invalid();
		if (BringWindowToFrontById(WindowClass::GoalList, company) == nullptr) new MobileGoalsWindow(_mobile_goals_desc, company);
		return;
	}
	if (!Company::IsValidID(company)) company = (CompanyID)CompanyID::Invalid();

	AllocateWindowDescFront<GoalListWindow>(_goals_list_desc, company);
}

/** Ask a question about a goal. */
struct GoalQuestionWindow : public Window {
	EncodedString question; ///< Question to ask (private copy).
	GoalQuestionButtons buttons; ///< Buttons to display.
	TextColour colour; ///< Colour of the question text.
	GoalQuestionType type; ///< The type of question.

	/**
	 * Construct a new Goal Question Window.
	 * @param desc Window description.
	 * @param window_number Number for the window.
	 * @param type The type of question that is being asked.
	 * @param buttons Buttons to display.
	 * @param question Question to ask.
	 */
	GoalQuestionWindow(WindowDesc &desc, WindowNumber window_number, GoalQuestionType type, GoalQuestionButtons buttons, const EncodedString &question)
		: Window(desc), question(question), buttons(buttons), colour(type == GoalQuestionType::Error ? TextColour::White : TextColour::Black), type(type)
	{
		assert(this->buttons.Count() < 4);

		this->CreateNestedTree();
		if (this->buttons.None()) {
			this->GetWidget<NWidgetStacked>(WID_GQ_BUTTONS)->SetDisplayedPlane(SZSP_HORIZONTAL);
		} else {
			this->GetWidget<NWidgetStacked>(WID_GQ_BUTTONS)->SetDisplayedPlane(this->buttons.Count() - 1);
		}
		this->FinishInitNested(window_number);
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		switch (widget) {
			case WID_GQ_CAPTION:
				return GetString(STR_GOAL_QUESTION_CAPTION_QUESTION + to_underlying(this->type));

			case WID_GQ_BUTTON_1:
			case WID_GQ_BUTTON_2:
			case WID_GQ_BUTTON_3:
				return GetString(STR_GOAL_QUESTION_BUTTON_CANCEL + to_underlying(this->buttons.GetNthSetBit(widget - WID_GQ_BUTTON_1).value_or(GoalQuestionButton::Cancel)));

			default:
				return this->Window::GetWidgetString(widget, stringid);
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_GQ_BUTTON_1:
			case WID_GQ_BUTTON_2:
			case WID_GQ_BUTTON_3:
				Command<Commands::GoalQuestionAnswer>::Post(this->window_number, this->buttons.GetNthSetBit(widget - WID_GQ_BUTTON_1).value_or(GoalQuestionButton::Cancel));
				this->Close();
				break;
		}
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget != WID_GQ_QUESTION) return;

		size.height = GetStringHeight(this->question.GetDecodedString(), size.width);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_GQ_QUESTION) return;

		DrawStringMultiLine(r, this->question.GetDecodedString(), this->colour, {AlignmentH::Centre, AlignmentV::Top});
	}
};

/**
 * Widgets of the goal question window.
 * @tparam bg_colour Background colour.
 * @tparam btn_colour Button colour.
 * @tparam caption Window caption string.
 */
template <Colours bg_colour, Colours btn_colour>
struct NestedGoalWidgets {
	static constexpr auto widgetparts = {
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_CLOSEBOX, bg_colour),
			NWidget(WWT_CAPTION, bg_colour, WID_GQ_CAPTION), SetStringTip(STR_NULL, STR_TOOLTIP_WINDOW_TITLE_DRAG_THIS),
		EndContainer(),
		NWidget(WWT_PANEL, bg_colour),
			NWidget(NWID_VERTICAL), SetPadding(WidgetDimensions::unscaled.modalpopup), SetPIP(0, WidgetDimensions::unscaled.vsep_wide, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_GQ_QUESTION), SetMinimalSize(300, 0), SetFill(1, 0),
				NWidget(NWID_SELECTION, Colours::Invalid, WID_GQ_BUTTONS),
					NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(85, WidgetDimensions::unscaled.hsep_wide, 85),
						NWidget(WWT_PUSHTXTBTN, btn_colour, WID_GQ_BUTTON_1), SetFill(1, 0),
					EndContainer(),
					NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(65, WidgetDimensions::unscaled.hsep_wide, 65),
						NWidget(WWT_PUSHTXTBTN, btn_colour, WID_GQ_BUTTON_1), SetFill(1, 0),
						NWidget(WWT_PUSHTXTBTN, btn_colour, WID_GQ_BUTTON_2), SetFill(1, 0),
					EndContainer(),
					NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(25, WidgetDimensions::unscaled.hsep_wide, 25),
						NWidget(WWT_PUSHTXTBTN, btn_colour, WID_GQ_BUTTON_1), SetFill(1, 0),
						NWidget(WWT_PUSHTXTBTN, btn_colour, WID_GQ_BUTTON_2), SetFill(1, 0),
						NWidget(WWT_PUSHTXTBTN, btn_colour, WID_GQ_BUTTON_3), SetFill(1, 0),
					EndContainer(),
				EndContainer(),
			EndContainer(),
		EndContainer(),
	};
};

static constexpr auto _nested_goal_question_widgets_question = NestedGoalWidgets<Colours::LightBlue, Colours::LightBlue>::widgetparts; ///< Widgets for a question.
static constexpr auto _nested_goal_question_widgets_info = NestedGoalWidgets<Colours::LightBlue, Colours::LightBlue>::widgetparts; ///< Widgets for a informational message.
static constexpr auto _nested_goal_question_widgets_warning = NestedGoalWidgets<Colours::Yellow, Colours::Yellow>::widgetparts; ///< Widgets for a warning message.
static constexpr auto _nested_goal_question_widgets_error = NestedGoalWidgets<Colours::Red, Colours::Yellow>::widgetparts; ///< Widgets for an error message.

/** Window definitions for the goal question windows. */
static EnumIndexArray<WindowDesc, GoalQuestionType, GoalQuestionType::End> _goal_question_list_desc{{{
	{
		WindowPosition::Center, {}, 0, 0,
		WindowClass::GoalQuestion, WindowClass::None,
		WindowDefaultFlag::Construction,
		_nested_goal_question_widgets_question,
	},
	{
		WindowPosition::Center, {}, 0, 0,
		WindowClass::GoalQuestion, WindowClass::None,
		WindowDefaultFlag::Construction,
		_nested_goal_question_widgets_info,
	},
	{
		WindowPosition::Center, {}, 0, 0,
		WindowClass::GoalQuestion, WindowClass::None,
		WindowDefaultFlag::Construction,
		_nested_goal_question_widgets_warning,
	},
	{
		WindowPosition::Center, {}, 0, 0,
		WindowClass::GoalQuestion, WindowClass::None,
		WindowDefaultFlag::Construction,
		_nested_goal_question_widgets_error,
	},
}}};

/**
 * Display a goal question.
 * @param id Window number to use.
 * @param type Type of question.
 * @param buttons Buttons to display.
 * @param question Question to ask.
 */
void ShowGoalQuestion(uint16_t id, GoalQuestionType type, GoalQuestionButtons buttons, const EncodedString &question)
{
	assert(type < GoalQuestionType::End);
	new GoalQuestionWindow(_goal_question_list_desc[type], id, type, buttons, question);
}
