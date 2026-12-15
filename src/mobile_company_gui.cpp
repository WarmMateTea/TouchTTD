/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_company_gui.cpp The company's windows in the mobile layout: finances and the loan (round 5 design,
 * batch 6); the Companies tab, the company window with its colours and headquarters, and the League tab (batch 11).
 */

#include "stdafx.h"
#include "mobile_company_gui.h"
#include "mobile_gui.h"
#include "window_gui.h"
#include "window_func.h"
#include "command_func.h"
#include "company_base.h"
#include "company_func.h"
#include "economy_type.h"
#include "misc_cmd.h"
#include "strings_func.h"
#include "gfx_func.h"
#include "zoom_func.h"
#include "dropdown_type.h"
#include "dropdown_func.h"
#include "settings_type.h"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "timer/timer_game_economy.h"
#include "widgets/mobile_widget.h"
#include "company_cmd.h"
#include "company_gui.h"
#include "company_manager_face.h"
#include "livery.h"
#include "object_cmd.h"
#include "object_type.h"
#include "tilehighlight_func.h"
#include "textbuf_gui.h"
#include "highscore.h"
#include "graph_gui.h"
#include "economy_func.h"
#include "vehicle_type.h"
#include "sprite.h"
#include "viewport_func.h"
#include "core/enum_type.hpp"

#include "table/strings.h"
#include "table/sprites.h"

#include "mobile_build.h"
#include "mobile_terraform.h"

#include "mobile_skin.h"
#include "mobile_icons.h"

#include "safeguards.h"

static constexpr int GROUP_ROW = 32; ///< Height of a group row (and the profit row), in GUI pixels at 1x.
static constexpr int DETAIL_ROW = 24; ///< Height of a detail row, in GUI pixels at 1x.
static constexpr int VALUE_COLUMN = 76; ///< Width of a year's column, in GUI pixels at 1x.

/** A group of the finances table, and the desktop's categories under it. */
struct FinancesGroup {
	StringID name; ///< Its name.
	std::initializer_list<ExpensesType> items; ///< The categories added up.
};

/** The groups: Income, Running costs (with property maintenance and loan interest), Construction, New vehicles, Other. */
static const FinancesGroup _finances_groups[] = {
	{STR_MOBILE_FINANCES_INCOME, {ExpensesType::TrainRevenue, ExpensesType::RoadVehRevenue, ExpensesType::AircraftRevenue, ExpensesType::ShipRevenue}},
	{STR_MOBILE_FINANCES_RUNNING, {ExpensesType::TrainRun, ExpensesType::RoadVehRun, ExpensesType::AircraftRun, ExpensesType::ShipRun, ExpensesType::Property, ExpensesType::LoanInterest}},
	{STR_MOBILE_FINANCES_CONSTRUCTION, {ExpensesType::Construction}},
	{STR_MOBILE_FINANCES_NEW_VEHICLES, {ExpensesType::NewVehicles}},
	{STR_MOBILE_FINANCES_OTHER, {ExpensesType::Other}},
};

/** Entries of the Borrow and Repay dropdowns. */
enum LoanEntry : int { LOAN_ONE_STEP, LOAN_FIVE_STEPS, LOAN_ALL };

/** The company's finances: this year so far against another year, by group, and the loan. */
struct MobileFinancesWindow : Window {
	int compare = 1; ///< Year to compare with: 1 is last year, 2 the year before.
	std::array<bool, std::size(_finances_groups)> expanded{}; ///< Groups showing their categories.
	Scrollbar *vscroll = nullptr;

	/** One line of the table. */
	struct Row {
		int group; ///< The group.
		int item; ///< Category within the group; -1 for the group row, -2 for the profit row.
	};

	MobileFinancesWindow(WindowDesc &desc, CompanyID company) : Window(desc)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MFIN_SCROLL);
		this->window_number = company;
		this->UpdateCompare(false);
		/* The TrueType skins: the header and the table 16 from the sides, Borrow and Repay 12 (round 10 design, 3). */
		if (MobileSkinOneSurface()) {
			this->GetWidget<NWidgetBase>(WID_MFIN_YEAR)->parent->SetPadding(4, MOBILE_LIST_INSET, 4, MOBILE_LIST_INSET);
			this->GetWidget<NWidgetBase>(WID_MFIN_BORROW)->parent->SetPadding(8, 12, 8, 12);
		}
		this->FinishInitNested(company);
		this->owner = company;
		this->UpdateRows();
	}

	/** @return The company. */
	const Company *GetCompany() const
	{
		return Company::GetIfValid(static_cast<CompanyID>(this->window_number));
	}

	/**
	 * Years before this one that have figures: none in the company's first year, at most the two the game keeps.
	 * @return The number of earlier years.
	 */
	int GetPastYears() const
	{
		const Company *c = this->GetCompany();
		if (c == nullptr) return 0;
		return std::clamp((TimerGameEconomy::year - c->inaugurated_year).base(), 0, 2);
	}

	/**
	 * Compare with a year that has figures; in the first year there is none, so the second column goes
	 * (round 6 design §1.1).
	 * @param reinit Re-initialise the window when the column comes or goes.
	 */
	void UpdateCompare(bool reinit = true)
	{
		int past = this->GetPastYears();
		this->compare = std::clamp(this->compare, past > 0 ? 1 : 0, past);
		if (this->GetWidget<NWidgetStacked>(WID_MFIN_SEL_COMPARE)->SetDisplayedPlane(past > 0 ? 0 : SZSP_NONE) && reinit) this->ReInit();
	}

	/**
	 * A category's value in a year.
	 * @param period 0 for this year, 1 last year, 2 the year before.
	 * @param type The category.
	 * @return The value: income positive, costs negative.
	 */
	Money GetValue(int period, ExpensesType type) const
	{
		const Company *c = this->GetCompany();
		/* The game keeps costs positive and income negative; the table shows income as gains. */
		return c == nullptr ? Money{0} : -c->yearly_expenses[period][type];
	}

	/**
	 * A group's value in a year.
	 * @param period The year.
	 * @param group The group.
	 * @return The sum of its categories.
	 */
	Money GetGroupValue(int period, int group) const
	{
		Money sum = 0;
		for (ExpensesType type : _finances_groups[group].items) sum += this->GetValue(period, type);
		return sum;
	}

	/** @return The lines shown: group rows, the categories of expanded groups that aren't zero, and the profit row. */
	std::vector<Row> GetRows() const
	{
		std::vector<Row> rows;
		for (int g = 0; g < static_cast<int>(std::size(_finances_groups)); g++) {
			rows.push_back({g, -1});
			if (!this->expanded[g]) continue;
			int i = 0;
			for (ExpensesType type : _finances_groups[g].items) {
				if (this->GetValue(0, type) != 0 || this->GetValue(this->compare, type) != 0) rows.push_back({g, i});
				i++;
			}
		}
		rows.push_back({0, -2});
		return rows;
	}

	/**
	 * Height of a line.
	 * @param row The line.
	 * @return Its height in pixels.
	 */
	static int GetRowHeight(const Row &row)
	{
		return ScaleGUITrad(row.item >= 0 ? DETAIL_ROW : GROUP_ROW);
	}

	/** The table scrolls by pixel: its content is as tall as its lines. */
	void UpdateRows()
	{
		int height = 0;
		for (const Row &row : this->GetRows()) height += GetRowHeight(row);
		this->vscroll->SetCount(height);
		this->vscroll->SetStepSize(ScaleGUITrad(DETAIL_ROW));
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		switch (widget) {
			case WID_MFIN_TABLE:
				fill.height = resize.height = 1;
				size.height = 4 * ScaleGUITrad(GROUP_ROW);
				break;
			case WID_MFIN_LOAN:
				size.height = 2 * GetCharacterHeight(FontSize::Normal) + WidgetDimensions::scaled.framerect.Vertical();
				break;
			case WID_MFIN_YEAR:
			case WID_MFIN_COMPARE:
				size.width = std::max<uint>(size.width, ScaleGUITrad(VALUE_COLUMN));
				break;
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacityFromWidget(this, WID_MFIN_TABLE);
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		switch (widget) {
			case WID_MFIN_YEAR: return GetString(STR_MOBILE_FINANCES_SO_FAR, TimerGameEconomy::year);
			case WID_MFIN_COMPARE: return GetString(STR_JUST_INT, TimerGameEconomy::year - this->compare);
			/* Skins with mono icons: the ▾ is an icon (DrawWidget()), not the pixel font's arrow. */
			case WID_MFIN_BORROW: if (IsMobileSkinned() && GetMobileSkin().mono_icons) return GetString(STR_MOBILE_FINANCES_BORROW_PLAIN); break;
			case WID_MFIN_REPAY: if (IsMobileSkinned() && GetMobileSkin().mono_icons) return GetString(STR_MOBILE_FINANCES_REPAY_PLAIN); break;
			default: break;
		}
		return this->Window::GetWidgetString(widget, stringid);
	}

	/**
	 * Draw a value right-aligned in a column; negative values in red with a minus.
	 * @param left Left of the column.
	 * @param right Right of the column.
	 * @param y Top of the text.
	 * @param value The value.
	 * @param bold Draw the profit row's value.
	 */
	static void DrawValue(int left, int right, int y, Money value, bool bold)
	{
		if (value == 0) {
			DrawString(left, right, y, STR_MOBILE_FINANCES_DASH, TextColour::Black, AlignmentH::End);
			return;
		}
		std::string text = value < 0 ? GetString(STR_MOBILE_FINANCES_NEGATIVE, -value) : GetString(STR_JUST_CURRENCY_LONG, value);
		DrawString(left, right, y, text, value < 0 ? TextColour::Red : (bold ? TextColour::DarkGreen : TextColour::Black), AlignmentH::End, false, bold ? MobileBoldFont() : FontSize::Normal);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_MFIN_YEAR) {
			/* The header row: text.secondary, no band (round 8 design, 5). */
			DrawString(r.left, r.right, CentreBounds(r.top, r.bottom, GetCharacterHeight(FontSize::Normal)), this->GetWidgetString(widget, STR_NULL), MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Black), AlignmentH::End);
			return;
		}
		const Company *c = this->GetCompany();
		if (c == nullptr) return;
		int line = GetCharacterHeight(FontSize::Normal);
		bool rtl = _current_text_dir == TD_RTL;

		switch (widget) {
			case WID_MFIN_TABLE: {
				Rect tr = GetMobileListTextRect(r);
				/* Two value columns at the right, each as wide as the year labels above them. */
				int col = ScaleGUITrad(VALUE_COLUMN);
				/* One value column in the company's first year (no earlier year to compare with). */
				int columns = this->compare > 0 ? 2 : 1;
				Rect second = tr.WithWidth(col, !rtl);
				Rect first = columns == 2 ? tr.Indent(col + WidgetDimensions::scaled.hsep_wide, !rtl).WithWidth(col, !rtl) : second;
				Rect names = tr.Indent(columns * (col + WidgetDimensions::scaled.hsep_wide), !rtl);
				bool compare = columns == 2;

				int y = r.top + WidgetDimensions::scaled.framerect.top - this->vscroll->GetPosition();
				for (const Row &row : this->GetRows()) {
					int h = GetRowHeight(row);
					if (y + h <= r.top) {
						y += h;
						continue;
					}
					if (y >= r.bottom) break;
					int ty = CentreBounds(y, y + h, line);
					if (row.item == -2) {
						/* Profit: shaded, with the totals. */
						DrawMobileTotalRow(MobileSkinOneSurface() ? Rect{tr.left, y, tr.right, y + h - 1} : Rect{r.left, y, r.right, y + h - 1});
						Money now = 0;
						Money then = 0;
						for (int g = 0; g < static_cast<int>(std::size(_finances_groups)); g++) {
							now += this->GetGroupValue(0, g);
							then += this->GetGroupValue(this->compare, g);
						}
						/* Totals are bold (round 10 design, 9.2). */
						DrawString(names.left, names.right, ty, STR_MOBILE_FINANCES_PROFIT, TextColour::Black, AlignmentH::Start, false, MobileBoldFont());
						DrawValue(first.left, first.right, ty, now, true);
						if (compare) DrawValue(second.left, second.right, ty, then, true);
					} else if (row.item == -1) {
						const FinancesGroup &group = _finances_groups[row.group];
						bool can_expand = group.items.size() > 1;
						StringID arrow = !can_expand ? STR_EMPTY : (this->expanded[row.group] ? STR_MOBILE_FINANCES_OPEN : STR_MOBILE_FINANCES_CLOSED);
						Dimension ad = GetStringBoundingBox(STR_MOBILE_FINANCES_CLOSED);
						/* Mono icons in place of the pixel-font arrows (round 9 design, 2.4.5). */
						bool mono = can_expand && IsMobileSkinned() && GetMobileSkin().mono_icons && HasMobileIcon("next");
						if (mono) {
							Rect icon = names.WithWidth(ad.width, rtl).WithY(ty, ty + line - 1);
							DrawMobileIconCentred(this->expanded[row.group] ? "dropdown" : "next", icon, ScaleGUITrad(12), MobileSkinTextPixelColour(MobileSkinText::Primary));
						} else {
							DrawString(names.left, names.right, ty, arrow, TextColour::Black);
						}
						Rect name = names.Indent(ad.width + WidgetDimensions::scaled.hsep_normal, rtl);
						DrawString(name.left, name.right, ty, group.name, TextColour::Black);
						DrawValue(first.left, first.right, ty, this->GetGroupValue(0, row.group), false);
						if (compare) DrawValue(second.left, second.right, ty, this->GetGroupValue(this->compare, row.group), false);
						if (MobileSkinOneSurface()) {
							DrawMobileRowLine(tr.left, tr.right, y + h - 1);
						} else {
							DrawMobileRowLine(r.left, r.right, y + h - 1);
						}
					} else {
						ExpensesType type = *(_finances_groups[row.group].items.begin() + row.item);
						Rect name = names.Indent(ScaleGUITrad(24), rtl);
						/* The desktop's category names are gold; here they are text like the rest. */
						DrawString(name.left, name.right, ty, STR_FINANCES_SECTION_CONSTRUCTION + to_underlying(type), ExtendedTextColour{TextColour::Black, {ExtendedTextColourFlag::Forced, ExtendedTextColourFlag::NoShade}});
						DrawValue(first.left, first.right, ty, this->GetValue(0, type), false);
						if (compare) DrawValue(second.left, second.right, ty, this->GetValue(this->compare, type), false);
					}
					y += h;
				}
				break;
			}

			case WID_MFIN_BORROW:
			case WID_MFIN_REPAY: {
				if (!IsMobileSkinned() || !GetMobileSkin().mono_icons) break;
				/* ▾ after the centred label. */
				std::string label = this->GetWidgetString(widget, STR_NULL);
				int text_width = GetStringBoundingBox(label).width;
				int icon = ScaleGUITrad(12);
				int x = CentreBounds(r.left, r.right + 1, 0) + text_width / 2 + ScaleGUITrad(4);
				if (rtl) x = CentreBounds(r.left, r.right + 1, 0) - text_width / 2 - ScaleGUITrad(4) - icon;
				DrawMobileIconCentred("dropdown", Rect{x, r.top, x + icon - 1, r.bottom}, icon, MobileSkinTextPixelColour(MobileSkinText::Button));
				break;
			}

			case WID_MFIN_LOAN: {
				Rect tr = GetMobileListTextRect(r);
				DrawString(tr.left, tr.right, tr.top, GetString(STR_MOBILE_FINANCES_LOAN, c->current_loan, c->GetMaxLoan(), _settings_game.difficulty.initial_interest), TextColour::Black);
				DrawString(tr.left, tr.right, tr.top + line, GetString(STR_MOBILE_FINANCES_BALANCE, c->money), c->money < 0 ? TextColour::Red : TextColour::Black);
				break;
			}
		}
	}

	/**
	 * The amount of a Borrow or Repay entry.
	 * @param entry The entry.
	 * @param repay Repaying rather than borrowing.
	 * @return The amount.
	 */
	Money GetLoanAmount(LoanEntry entry, bool repay) const
	{
		const Company *c = this->GetCompany();
		switch (entry) {
			case LOAN_ONE_STEP: return LOAN_INTERVAL;
			case LOAN_FIVE_STEPS: return 5 * LOAN_INTERVAL;
			default: return repay ? c->current_loan : c->GetMaxLoan() - c->current_loan;
		}
	}

	/**
	 * Open the Borrow or Repay dropdown. Entries that can't be done are disabled and say why.
	 * @param repay Repaying rather than borrowing.
	 */
	void ShowLoanMenu(bool repay)
	{
		const Company *c = this->GetCompany();
		if (c == nullptr) return;
		DropDownList list;
		for (LoanEntry entry : {LOAN_ONE_STEP, LOAN_FIVE_STEPS, LOAN_ALL}) {
			Money amount = this->GetLoanAmount(entry, repay);
			std::string text;
			bool possible;
			if (repay) {
				possible = amount > 0 && amount <= c->current_loan && amount <= c->money;
				if (c->current_loan == 0) {
					text = GetString(STR_MOBILE_FINANCES_NO_LOAN);
				} else if (amount > c->current_loan) {
					text = GetString(STR_MOBILE_FINANCES_AMOUNT_MORE_THAN_LOAN, amount);
				} else if (amount > c->money) {
					text = GetString(STR_MOBILE_FINANCES_AMOUNT_NOT_ENOUGH, amount);
				} else {
					text = entry == LOAN_ALL ? GetString(STR_MOBILE_FINANCES_REPAY_ALL, amount) : GetString(STR_JUST_CURRENCY_LONG, amount);
				}
			} else {
				possible = amount > 0 && c->current_loan + amount <= c->GetMaxLoan();
				if (c->current_loan >= c->GetMaxLoan()) {
					text = GetString(STR_MOBILE_FINANCES_MAXIMUM_REACHED);
				} else if (!possible) {
					text = GetString(STR_MOBILE_FINANCES_AMOUNT_OVER_MAXIMUM, amount);
				} else {
					text = entry == LOAN_ALL ? GetString(STR_MOBILE_FINANCES_BORROW_MAX, amount) : GetString(STR_JUST_CURRENCY_LONG, amount);
				}
			}
			list.push_back(MakeDropDownListStringItem(std::move(text), entry, !possible));
		}
		ShowDropDownList(this, std::move(list), -1, repay ? WID_MFIN_REPAY : WID_MFIN_BORROW);
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		switch (widget) {
			case WID_MFIN_COMPARE:
				this->compare = index;
				this->UpdateRows();
				this->SetDirty();
				break;

			case WID_MFIN_BORROW:
			case WID_MFIN_REPAY: {
				/* Reversible both ways, so no confirmation. */
				bool repay = widget == WID_MFIN_REPAY;
				LoanEntry entry = static_cast<LoanEntry>(index);
				LoanCommand cmd = entry == LOAN_ALL ? LoanCommand::Max : LoanCommand::Amount;
				Money amount = entry == LOAN_ALL ? Money{0} : this->GetLoanAmount(entry, repay);
				if (repay) {
					Command<Commands::DecreaseLoan>::Post(STR_ERROR_CAN_T_REPAY_LOAN, cmd, amount);
				} else {
					Command<Commands::IncreaseLoan>::Post(STR_ERROR_CAN_T_BORROW_ANY_MORE_MONEY, cmd, amount);
				}
				break;
			}
		}
	}

	void OnClick(Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MFIN_BORROW: this->ShowLoanMenu(false); break;
			case WID_MFIN_REPAY: this->ShowLoanMenu(true); break;
			case WID_MFIN_COMPARE: {
				DropDownList list;
				for (int period = 1; period <= this->GetPastYears(); period++) {
					list.push_back(MakeDropDownListStringItem(GetString(STR_JUST_INT, TimerGameEconomy::year - period), period));
				}
				ShowDropDownList(this, std::move(list), this->compare, widget);
				break;
			}
			case WID_MFIN_TABLE: {
				/* A tap on a group row opens or folds its categories. */
				const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MFIN_TABLE);
				int y = nwid->pos_y + WidgetDimensions::scaled.framerect.top - this->vscroll->GetPosition();
				for (const Row &row : this->GetRows()) {
					int h = GetRowHeight(row);
					if (pt.y >= y && pt.y < y + h) {
						if (row.item == -1 && _finances_groups[row.group].items.size() > 1) {
							this->expanded[row.group] = !this->expanded[row.group];
							this->UpdateRows();
							this->SetDirty();
						}
						break;
					}
					y += h;
				}
				break;
			}
		}
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->UpdateCompare();
		this->UpdateRows();
		this->SetDirty();
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(1000), [this](auto) {
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_finances_widgets = {
	/* In the Company hub, whose tabs are the title. */
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL), SetPadding(4, 4 + MOBILE_TEXT_INSET, 4, 4), SetPIP(0, 4, 0),
			NWidget(NWID_SPACER), SetFill(1, 0), SetResize(1, 0),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MFIN_YEAR), SetMinimalSize(VALUE_COLUMN, 28),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MFIN_SEL_COMPARE),
				NWidget(WWT_DROPDOWN, Colours::Grey, WID_MFIN_COMPARE), SetMinimalSize(VALUE_COLUMN, 28), SetToolTip(STR_MOBILE_FINANCES_COMPARE_TOOLTIP),
			EndContainer(),
		EndContainer(),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MFIN_TABLE), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MFIN_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MFIN_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey, WID_MFIN_LOAN), SetFill(1, 0), SetResize(1, 0), EndContainer(),
	/* The footer takes the pixels the table's rows leave over, so no strip shows below it (round 9 design, 3.6). */
	NWidget(WWT_PANEL, Colours::Grey), SetResize(0, 1),
		NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MFIN_BORROW), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_FINANCES_BORROW, STR_FINANCES_BORROW_TOOLTIP),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MFIN_REPAY), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_FINANCES_REPAY, STR_FINANCES_REPAY_TOOLTIP),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_finances_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::Finances, WindowClass::None,
	{},
	_nested_mobile_finances_widgets
);

/**
 * Show the company's finances in the sheet slot (the Company hub's Finances tab, or the status pill's money).
 * @param company The company.
 * @return The window.
 */
Window *ShowMobileFinances(CompanyID company)
{
	Window *w = BringWindowToFrontById(WindowClass::Finances, company);
	if (w == nullptr) w = new MobileFinancesWindow(_mobile_finances_desc, company);
	return w;
}

/* --- Companies tab --- */

static constexpr int COMPANY_ROW = 48; ///< Height of a company row, in GUI pixels at 1x.
/** Desktop strings drawn as plain text: their embedded colour codes are ignored. */
static const ExtendedTextColour PLAIN_BLACK{TextColour::Black, {ExtendedTextColourFlag::Forced, ExtendedTextColourFlag::NoShade}};

/**
 * Rows of a list widget that fit.
 * @param w The window.
 * @param widget The list.
 * @param row Height of a row.
 * @return The rows.
 */
static int GetCompanyRowCapacity(const Window *w, WidgetID widget, int row)
{
	const NWidgetBase *nwid = w->GetWidget<NWidgetBase>(widget);
	return std::max(1, (static_cast<int>(nwid->current_y) - static_cast<int>(WidgetDimensions::scaled.framerect.Vertical())) / row);
}

/**
 * Draw a company's icon at the start of a row and return the rest.
 * @param r The row, inset.
 * @param company The company.
 * @return The part of the row after the icon.
 */
static Rect DrawCompanyIconInRow(const Rect &r, CompanyID company)
{
	bool rtl = _current_text_dir == TD_RTL;
	Dimension d = GetSpriteSize(SPR_COMPANY_ICON);
	DrawCompanyIcon(company, rtl ? r.right - d.width + 1 : r.left, CentreBounds(r.top, r.bottom, d.height));
	return r.Indent(d.width + WidgetDimensions::scaled.hsep_wide, rtl);
}

/** The companies in the game, each with its value; a tap opens its window (round 5 design §13.1). */
struct MobileCompaniesWindow : Window {
	std::vector<CompanyID> companies; ///< The companies listed.
	Scrollbar *vscroll = nullptr;

	MobileCompaniesWindow(WindowDesc &desc) : Window(desc)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MCL_SCROLL);
		this->FinishInitNested(0);
		this->BuildList();
	}

	/** List the companies, the local one first. */
	void BuildList()
	{
		this->companies.clear();
		if (Company::IsValidID(_local_company)) this->companies.push_back(_local_company);
		for (const Company *c : Company::Iterate()) {
			if (c->index != _local_company) this->companies.push_back(c->index);
		}
		this->vscroll->SetCount(this->companies.size());
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		if (widget != WID_MCL_LIST) return;
		fill.height = resize.height = 1;
		size.height = 3 * ScaleGUITrad(COMPANY_ROW);
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetCompanyRowCapacity(this, WID_MCL_LIST, ScaleGUITrad(COMPANY_ROW)));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MCL_LIST) return;
		int line = GetCharacterHeight(FontSize::Normal);
		int row = ScaleGUITrad(COMPANY_ROW);
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		auto [first, last] = this->vscroll->GetVisibleRangeIterators(this->companies);
		for (auto it = first; it != last; ++it) {
			const Company *c = Company::GetIfValid(*it);
			if (c == nullptr) continue;
			Rect rr = tr.WithHeight(row);
			Rect text = DrawCompanyIconInRow(rr, c->index);
			int y = CentreBounds(rr.top, rr.bottom, 2 * line);
			DrawString(text.left, text.right, y, GetString(c->index == _local_company ? STR_MOBILE_COMPANIES_YOU : STR_COMPANY_NAME, c->index), TextColour::Black);
			DrawString(text.left, text.right, y + line, GetString(STR_MOBILE_COMPANIES_VALUE, CalculateCompanyValue(c)), TextColour::Black);
			DrawString(rr.left, rr.right, CentreBounds(rr.top, rr.bottom, line), STR_JUST_RIGHT_ARROW, TextColour::Black, AlignmentH::End);
			DrawMobileRowLine(r.left, r.right, rr.bottom);
			tr.top += row;
		}
	}

	void OnClick(Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget != WID_MCL_LIST) return;
		auto it = this->vscroll->GetScrolledItemFromWidget(this->companies, pt.y, this, WID_MCL_LIST, WidgetDimensions::scaled.framerect.top, ScaleGUITrad(COMPANY_ROW));
		if (it != this->companies.end()) ShowCompany(*it);
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->BuildList();
		this->SetDirty();
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(2000), [this](auto) {
		this->BuildList();
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_companies_widgets = {
	/* In the Company hub, whose tabs are the title. */
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MCL_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MCL_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MCL_SCROLL),
	EndContainer(),
};

static WindowDesc _mobile_companies_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::MobileCompanies, WindowClass::None,
	{},
	_nested_mobile_companies_widgets
);

/** Show the Companies tab's list. */
void ShowMobileCompanies()
{
	if (BringWindowToFrontById(WindowClass::MobileCompanies, 0) != nullptr) return;
	new MobileCompaniesWindow(_mobile_companies_desc);
}

/* --- Company window --- */

static const StringID _mobile_vehicle_count_strings[] = {
	STR_COMPANY_VIEW_TRAINS, STR_COMPANY_VIEW_ROAD_VEHICLES, STR_COMPANY_VIEW_SHIPS, STR_COMPANY_VIEW_AIRCRAFT,
};

/** End a review on the map: its footprint, and the levelling it offered (round 11 design, 1.6). */
static void ClearReviewHighlight()
{
	ClearFrozenTileHighlight();
	ClearMobileLevelPreview();
}

/** A company: president, founded, value, vehicles; for the own company colours, face and headquarters (§13.1). */
struct MobileCompanyWindow : Window {
	bool colours = false; ///< Showing the colours instead of the information.
	bool placing = false; ///< Placing the headquarters.
	TileIndex pending = INVALID_TILE; ///< Headquarters in review.
	Money estimate_cost = 0; ///< Cost of the headquarters in review.
	bool estimate_failed = false; ///< The headquarters in review can't be built.
	bool level_offer = false; ///< The ground isn't level: Build levels it first (round 11 design, 1.6).
	MobileLevelOffer level; ///< The levelling offered.
	std::string estimate_error; ///< Why not.
	int renaming = -1; ///< 0 the company, 1 the president, while the name query is open.

	MobileCompanyWindow(WindowDesc &desc, CompanyID company) : Window(desc)
	{
		this->CreateNestedTree();
		this->window_number = company;
		this->UpdatePlanes(false);
		this->FinishInitNested(company);
		this->owner = company;
	}

	/** @return The company. */
	const Company *GetCompany() const
	{
		return Company::GetIfValid(static_cast<CompanyID>(this->window_number));
	}

	/** @return Whether this is the local company. */
	bool IsOwn() const
	{
		return static_cast<CompanyID>(this->window_number) == _local_company;
	}

	/**
	 * Show the information or the colours, and the buttons that go with them.
	 * @param reinit Re-initialise the window when a plane changed.
	 */
	void UpdatePlanes(bool reinit = true)
	{
		bool changed = false;
		auto set_plane = [&](WidgetID widget, int plane) {
			NWidgetStacked *sel = this->GetWidget<NWidgetStacked>(widget);
			if (sel->shown_plane == plane) return;
			sel->SetDisplayedPlane(plane);
			changed = true;
		};
		bool own = this->IsOwn();
		set_plane(WID_MCO_SEL_RENAME, own ? 0 : SZSP_NONE);
		set_plane(WID_MCO_SEL_BODY, this->colours ? 1 : 0);
		set_plane(WID_MCO_SEL_BUTTONS, !own ? SZSP_HORIZONTAL : (this->placing ? 2 : (this->colours ? 1 : 0)));
		bool can_build = this->pending != INVALID_TILE && !this->estimate_failed;
		this->SetWidgetDisabledState(WID_MCO_BUILD, !can_build);
		this->GetWidget<NWidgetCore>(WID_MCO_BUILD)->colour = can_build ? Colours::Green : Colours::Grey;
		if (changed && reinit) {
			this->ReInit();
			RelocateMobileWindows();
		}
		this->SetDirty();
	}

	void Close(int data = 0) override
	{
		if (this->pending != INVALID_TILE) ClearReviewHighlight();
		if (this->placing) ResetObjectToPlace();
		this->Window::Close(data);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		int line = GetCharacterHeight(FontSize::Normal);
		switch (widget) {
			case WID_MCO_TITLE:
				size.height = std::max<uint>(size.height, line);
				break;
			case WID_MCO_INFO:
				size.height = std::max<uint>(size.height, 3 * line + WidgetDimensions::scaled.framerect.Vertical());
				break;
			case WID_MCO_DETAILS:
				fill.height = resize.height = 1;
				size.height = 3 * line + WidgetDimensions::scaled.framerect.Vertical();
				break;
			case WID_MCO_STATUS:
				size.height = std::max<uint>(size.height, 2 * line);
				break;
		}
	}

	/**
	 * Draw a colour row: its label, then the colour's square and name.
	 * @param r The row.
	 * @param label The label.
	 * @param colour The colour.
	 */
	static void DrawColourRow(const Rect &r, StringID label, Colours colour)
	{
		bool rtl = _current_text_dir == TD_RTL;
		int line = GetCharacterHeight(FontSize::Normal);
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		int y = CentreBounds(r.top, r.bottom, line);
		DrawString(tr.left, tr.right, y, label, TextColour::Black);
		std::string name = GetString(STR_COLOUR_DARK_BLUE + to_underlying(colour));
		int name_width = GetStringBoundingBox(name).width;
		Rect arrow = tr.WithWidth(GetStringBoundingBox(STR_JUST_RIGHT_ARROW).width, !rtl);
		Rect text = tr.Indent(arrow.Width() + WidgetDimensions::scaled.hsep_wide, !rtl).WithWidth(name_width, !rtl);
		Dimension d = GetSpriteSize(SPR_SQUARE);
		Rect square = tr.Indent(arrow.Width() + name_width + 2 * WidgetDimensions::scaled.hsep_wide, !rtl).WithWidth(d.width, !rtl);
		DrawSprite(SPR_SQUARE, GetColourPalette(colour), square.left, CentreBounds(r.top, r.bottom, d.height));
		DrawString(text.left, text.right, y, name, TextColour::Black);
		DrawString(arrow.left, arrow.right, y, STR_JUST_RIGHT_ARROW, TextColour::Black);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		const Company *c = this->GetCompany();
		if (c == nullptr) return;
		int line = GetCharacterHeight(FontSize::Normal);
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		switch (widget) {
			case WID_MCO_TITLE: {
				Rect text = DrawCompanyIconInRow(r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0), c->index);
				DrawMobileTitle(text, GetString(STR_COMPANY_NAME, c->index));
				break;
			}

			case WID_MCO_FACE:
				DrawCompanyManagerFace(c->face, c->colour, r);
				break;

			case WID_MCO_INFO: {
				int y = CentreBounds(r.top, r.bottom, 3 * line);
				DrawString(tr.left, tr.right, y, GetString(STR_MOBILE_COMPANY_PRESIDENT, c->index), TextColour::Black);
				DrawString(tr.left, tr.right, y + line, GetString(STR_MOBILE_COMPANY_FOUNDED, c->inaugurated_year), TextColour::Black);
				DrawString(tr.left, tr.right, y + 2 * line, GetString(STR_MOBILE_COMPANY_VALUE, CalculateCompanyValue(c)), TextColour::Black);
				break;
			}

			case WID_MCO_DETAILS: {
				int y = tr.top;
				/* Headings in the secondary text colour, values in the primary one (round 7 design, 1.4). */
				DrawString(tr.left, tr.right, y, STR_MOBILE_COMPANY_VEHICLES, ExtendedTextColour{TextColour::Grey, ExtendedTextColourFlag::NoShade});
				y += line;
				bool any = false;
				for (VehicleType type : EnumRange(VehicleType::CompanyEnd)) {
					uint amount = c->group_all[type].num_vehicle;
					if (amount == 0 || y + line > r.bottom) continue;
					DrawString(tr.left, tr.right, y, GetString(_mobile_vehicle_count_strings[to_underlying(type)], amount), PLAIN_BLACK);
					y += line;
					any = true;
				}
				if (!any) DrawString(tr.left, tr.right, y, STR_MOBILE_COMPANY_VEHICLES_NONE, ExtendedTextColour{TextColour::Grey, ExtendedTextColourFlag::NoShade});
				break;
			}

			case WID_MCO_PRIMARY:
				DrawColourRow(r, STR_MOBILE_COMPANY_MAIN_COLOUR, c->livery[LiveryScheme::Default].colour1);
				break;

			case WID_MCO_SECONDARY:
				DrawColourRow(r, STR_MOBILE_COMPANY_SECOND_COLOUR, c->livery[LiveryScheme::Default].colour2);
				break;

			case WID_MCO_STATUS: {
				Rect sr = r.Shrink(WidgetDimensions::scaled.framerect);
				std::string text;
				TextColour colour = TextColour::Black;
				if (this->pending == INVALID_TILE) {
					text = GetString(STR_MOBILE_COMPANY_HQ_TAP);
				} else if (this->estimate_failed) {
					text = GetString(STR_MOBILE_BUILD_STATUS_ERROR, MobileCapitaliseError(this->estimate_error));
					colour = TextColour::Red;
				} else if (this->level_offer) {
					text = GetString(STR_MOBILE_LEVEL_OFFER_HQ, this->level.cost);
				} else {
					text = GetString(c->location_of_HQ == INVALID_TILE ? STR_MOBILE_COMPANY_HQ_BUILD : STR_MOBILE_COMPANY_HQ_MOVE, this->estimate_cost);
				}
				int h = std::min(2 * line, GetStringHeight(text, sr.Width()));
				DrawStringMultiLineWithClipping(sr.WithY(CentreBounds(r.top, r.bottom, h), CentreBounds(r.top, r.bottom, h) + h - 1), text, colour);
				break;
			}
		}
	}

	/** Estimate the headquarters in review. */
	void Estimate()
	{
		CommandResultCapture capture(true);
		Command<Commands::BuildObject>::Post(STR_ERROR_CAN_T_BUILD_COMPANY_HEADQUARTERS, this->pending, OBJECT_HQ, 0);
		this->estimate_failed = capture.failed;
		this->estimate_cost = capture.cost;
		this->estimate_error.clear();
		if (capture.failed) this->estimate_error = capture.error.empty() ? GetString(capture.error_summary) : capture.error.GetDecodedString();
		if (!this->estimate_failed && MobileBuildUnaffordable(this->estimate_cost, this->estimate_error)) this->estimate_failed = true;
		/* On uneven ground, Build can level it first (round 11 design, 1.6). */
		this->level_offer = false;
		ClearMobileLevelPreview();
		if (this->estimate_failed && this->estimate_error.find(GetString(STR_ERROR_FLAT_LAND_REQUIRED)) != std::string::npos &&
				MobileOfferLevelling(TileArea(this->pending, 2, 2), this->estimate_error, this->level)) {
			this->level_offer = true;
			this->estimate_failed = false;
			this->estimate_cost = this->level.cost;
		}
	}

	void OnPlaceObject([[maybe_unused]] Point pt, TileIndex tile) override
	{
		/* A tap puts the headquarters in review: its 2×2 footprint, its cost or error, then Build (round 6 §2.4). */
		this->pending = tile;
		this->Estimate();
		SetFrozenTileHighlight(tile, 2, 2);
		this->UpdatePlanes();
	}

	void OnPlaceObjectAbort() override
	{
		ClearReviewHighlight();
		this->placing = false;
		this->pending = INVALID_TILE;
		this->UpdatePlanes();
	}

	/** Build the headquarters in review. */
	void BuildPending()
	{
		if (this->level_offer) {
			/* Level first, then look again: in multiplayer the levelling is only sent, and Build waits for a second tap. */
			if (!LevelMobileGround(TileArea(this->pending, 2, 2), this->level.height)) return;
			this->Estimate();
			this->UpdatePlanes();
			if (this->estimate_failed || this->level_offer) return;
		}
		if (Command<Commands::BuildObject>::Post(STR_ERROR_CAN_T_BUILD_COMPANY_HEADQUARTERS, this->pending, OBJECT_HQ, 0)) {
			this->pending = INVALID_TILE;
			ClearReviewHighlight();
			ResetObjectToPlace();
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		const Company *c = this->GetCompany();
		if (c == nullptr) return;
		switch (widget) {
			case WID_MCO_CLOSE: this->Close(); break;
			case WID_MCO_RENAME: {
				DropDownList list;
				list.push_back(MakeDropDownListStringItem(STR_MOBILE_COMPANY_RENAME_COMPANY, 0));
				list.push_back(MakeDropDownListStringItem(STR_MOBILE_COMPANY_RENAME_PRESIDENT, 1));
				ShowDropDownList(this, std::move(list), -1, widget);
				break;
			}
			case WID_MCO_INFRASTRUCTURE: ShowCompanyInfrastructureWindow(c->index); break;
			case WID_MCO_COLOURS:
			case WID_MCO_DONE:
				this->colours = widget == WID_MCO_COLOURS;
				this->UpdatePlanes();
				break;
			case WID_MCO_FACE:
				/* Tapping the picture opens the face editor, the desktop window (round 7 design, 3.4). */
				if (c->index == _local_company) ShowCompanyManagerFaceWindow(this);
				break;
			case WID_MCO_FACE_BUTTON: {
				/* A new random face of the same style (round 6 design, 4.12: covers most uses of the face editor). */
				CompanyManagerFace face = c->face;
				RandomiseCompanyManagerFace(face, _interactive_random);
				Command<Commands::SetCompanyManagerFace>::Post(face.style, face.bits);
				break;
			}
			case WID_MCO_PRIMARY:
			case WID_MCO_SECONDARY: {
				bool primary = widget == WID_MCO_PRIMARY;
				const Livery &l = c->livery[LiveryScheme::Default];
				ShowDropDownList(this, BuildCompanyColourDropDown(c->index, primary), to_underlying(primary ? l.colour1 : l.colour2), widget);
				break;
			}
			case WID_MCO_HQ:
				this->placing = true;
				this->pending = INVALID_TILE;
				SetObjectToPlaceWnd(SPR_CURSOR_HQ, PAL_NONE, HT_RECT, this);
				SetTileSelectSize(2, 2);
				this->UpdatePlanes();
				break;
			case WID_MCO_CANCEL:
				if (this->pending != INVALID_TILE) {
					this->pending = INVALID_TILE;
					ClearReviewHighlight();
					this->UpdatePlanes();
				} else {
					ResetObjectToPlace();
				}
				break;
			case WID_MCO_BUILD:
				if (this->pending == INVALID_TILE || this->estimate_failed) break;
				if (c->location_of_HQ == INVALID_TILE) {
					this->BuildPending();
					break;
				}
				/* Moving removes the old building: ask first. */
				ShowQuery(GetEncodedString(STR_MOBILE_COMPANY_HQ_MOVE_TITLE), GetEncodedString(STR_MOBILE_COMPANY_HQ_MOVE_TEXT, this->estimate_cost), this, [](Window *w, bool confirmed) {
					if (confirmed) static_cast<MobileCompanyWindow *>(w)->BuildPending();
				}, false, STR_MOBILE_COMPANY_HQ_MOVE_VERB, false);
				break;
		}
	}

	std::string GetMobileDropDownTitle(WidgetID widget) const override
	{
		switch (widget) {
			case WID_MCO_PRIMARY: return GetString(STR_MOBILE_COMPANY_MAIN_COLOUR);
			case WID_MCO_SECONDARY: return GetString(STR_MOBILE_COMPANY_SECOND_COLOUR);
			default: return GetString(STR_COMPANY_NAME, this->window_number);
		}
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		const Company *c = this->GetCompany();
		if (c == nullptr) return;
		switch (widget) {
			case WID_MCO_RENAME:
				this->renaming = index;
				if (index == 0) {
					ShowQueryString(GetString(STR_COMPANY_NAME, c->index), STR_COMPANY_VIEW_COMPANY_NAME_QUERY_CAPTION, MAX_LENGTH_COMPANY_NAME_CHARS, this, CS_ALPHANUMERAL, {QueryStringFlag::EnableDefault, QueryStringFlag::LengthIsInChars});
				} else {
					ShowQueryString(GetString(STR_PRESIDENT_NAME, c->index), STR_COMPANY_VIEW_PRESIDENT_S_NAME_QUERY_CAPTION, MAX_LENGTH_PRESIDENT_NAME_CHARS, this, CS_ALPHANUMERAL, {QueryStringFlag::EnableDefault, QueryStringFlag::LengthIsInChars});
				}
				break;
			case WID_MCO_PRIMARY:
			case WID_MCO_SECONDARY:
				Command<Commands::SetCompanyColour>::Post(LiveryScheme::Default, widget == WID_MCO_PRIMARY, static_cast<Colours>(index));
				break;
		}
	}

	void OnQueryTextFinished(std::optional<std::string> str) override
	{
		int what = this->renaming;
		this->renaming = -1;
		if (!str.has_value()) return;
		if (what == 0) Command<Commands::RenameCompany>::Post(STR_ERROR_CAN_T_CHANGE_COMPANY_NAME, *str);
		if (what == 1) Command<Commands::RenamePresident>::Post(STR_ERROR_CAN_T_CHANGE_PRESIDENT, *str);
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		if (this->GetCompany() == nullptr) {
			this->Close();
			return;
		}
		this->SetDirty();
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(1000), [this](auto) {
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_company_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MCO_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(NWID_SELECTION, Colours::Invalid, WID_MCO_SEL_RENAME),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCO_RENAME), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_ORDERS_MENU, STR_MOBILE_COMPANY_MENU_TOOLTIP),
		EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCO_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MCO_SEL_BODY),
		/* The information. */
		NWidget(NWID_VERTICAL),
			NWidget(WWT_PANEL, Colours::Grey),
				NWidget(NWID_HORIZONTAL), SetPadding(4), SetPIP(0, 4, 0),
					NWidget(WWT_EMPTY, Colours::Invalid, WID_MCO_FACE), SetMinimalSize(92, 119), SetFill(0, 0),
					NWidget(WWT_EMPTY, Colours::Invalid, WID_MCO_INFO), SetFill(1, 1), SetResize(1, 0),
				EndContainer(),
			EndContainer(),
			NWidget(WWT_PANEL, Colours::Grey, WID_MCO_DETAILS), SetFill(1, 1), SetResize(1, 1), EndContainer(),
			NWidget(WWT_PANEL, Colours::Grey),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCO_INFRASTRUCTURE), SetMinimalSize(0, 32), SetFill(1, 0), SetResize(1, 0), SetPadding(4), SetStringTip(STR_MOBILE_COMPANY_INFRASTRUCTURE, STR_COMPANY_VIEW_INFRASTRUCTURE_TOOLTIP),
			EndContainer(),
		EndContainer(),
		/* The colours. */
		NWidget(NWID_VERTICAL),
			NWidget(WWT_PANEL, Colours::Grey, WID_MCO_PRIMARY), SetMinimalSize(0, 48), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_LIVERY_PRIMARY_TOOLTIP), EndContainer(),
			NWidget(WWT_PANEL, Colours::Grey, WID_MCO_SECONDARY), SetMinimalSize(0, 48), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_LIVERY_SECONDARY_TOOLTIP), EndContainer(),
			NWidget(WWT_PANEL, Colours::Grey), SetFill(1, 1), SetResize(1, 1), EndContainer(),
		EndContainer(),
	EndContainer(),
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MCO_SEL_BUTTONS),
		NWidget(WWT_PANEL, Colours::Grey),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(4), SetPIP(0, 4, 0),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCO_COLOURS), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_COMPANY_COLOURS, STR_COMPANY_VIEW_COLOUR_SCHEME_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCO_FACE_BUTTON), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_COMPANY_RANDOM_FACE, STR_FACE_NEW_FACE_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCO_HQ), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_COMPANY_HQ, STR_COMPANY_VIEW_BUILD_HQ_TOOLTIP),
			EndContainer(),
		EndContainer(),
		NWidget(WWT_PANEL, Colours::Grey),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCO_DONE), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetPadding(4), SetStringTip(STR_MOBILE_COMPANY_DONE),
		EndContainer(),
		NWidget(WWT_PANEL, Colours::Grey),
			NWidget(NWID_HORIZONTAL), SetPadding(4), SetPIP(0, 4, 0),
				NWidget(WWT_INSET, Colours::Grey, WID_MCO_STATUS), SetMinimalSize(120, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCO_CANCEL), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_MOBILE_BUILD_CANCEL_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MCO_BUILD), SetMinimalSize(56, 40), SetStringTip(STR_MOBILE_BUILD_CONFIRM_BUILD, STR_MOBILE_BUILD_CONFIRM_TOOLTIP),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_company_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::Company, WindowClass::None,
	{},
	_nested_mobile_company_widgets
);

/**
 * Show a company's window in the sheet: over the Companies list when the hub is open.
 * @param company The company.
 */
void ShowMobileCompany(CompanyID company)
{
	Window *w = BringWindowToFrontById(WindowClass::Company, company);
	if (w == nullptr) w = new MobileCompanyWindow(_mobile_company_desc, company);
	MobileShowInfoWindow(w);
}

/* --- Performance rating --- */

/** The performance rating: a row per criterion with its points and a bar, and the total (round 6 design, 4.5). */
struct MobilePerformanceWindow : Window {
	static constexpr int ROW = 32; ///< Height of a criterion row, in GUI pixels at 1x.
	CompanyID company; ///< The company shown.
	Scrollbar *vscroll = nullptr;

	MobilePerformanceWindow(WindowDesc &desc) : Window(desc)
	{
		this->company = Company::IsValidID(_local_company) ? _local_company : CompanyID::Invalid();
		if (this->company == CompanyID::Invalid()) {
			for (const Company *c : Company::Iterate()) {
				this->company = c->index;
				break;
			}
		}
		/* _score_part is not saved: work it out now, as the desktop window does. */
		for (Company *c : Company::Iterate()) UpdateCompanyRatingAndValue(c, false);
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MPR_SCROLL);
		this->vscroll->SetCount(to_underlying(ScoreID::Total));
		this->GetWidget<NWidgetStacked>(WID_MPR_SEL_COMPANY)->SetDisplayedPlane(Company::GetNumItems() > 1 ? 0 : SZSP_HORIZONTAL);
		this->FinishInitNested(0);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		switch (widget) {
			case WID_MPR_TITLE: size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal)); break;
			case WID_MPR_LIST:
				/* Scrolls: under the hub's tabs in landscape there is room for only a few of the nine rows. */
				/* By the pixel, so the sheet is filled; whole rows are drawn (OnResize()). */
				fill.height = resize.height = 1;
				size.height = 3 * ScaleGUITrad(ROW);
				break;
			case WID_MPR_TOTAL: size.height = std::max<uint>(size.height, ScaleGUITrad(ROW)); break;
		}
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		if (widget == WID_MPR_COMPANY) return Company::IsValidID(this->company) ? GetString(STR_COMPANY_NAME, this->company) : std::string{};
		return this->Window::GetWidgetString(widget, stringid);
	}

	/**
	 * Draw one criterion: its name and details, the points, and a bar in the company colour under it.
	 * @param r The row.
	 * @param type The criterion.
	 */
	void DrawCriterion(const Rect &r, ScoreID type) const
	{
		const Company *c = Company::GetIfValid(this->company);
		if (c == nullptr) return;
		int line = GetCharacterHeight(FontSize::Normal);
		int64_t val = _score_part[this->company][type];
		int64_t needed = _score_info[type].needed;
		int max = _score_info[type].score;
		if (type == ScoreID::Total) {
			max = 0;
			for (ScoreID i : EnumRange(ScoreID::End)) max += _score_info[i].score;
			needed = SCORE_MAX;
		}
		int64_t clamped = Clamp<int64_t>(val, 0, needed);
		int points = type == ScoreID::Total ? static_cast<int>(val) : static_cast<int>(clamped * max / std::max<int64_t>(needed, 1));

		/* The amount against what is needed: money for some, a count for the others. The loan counts down. */
		std::string detail;
		int64_t shown = type == ScoreID::Loan ? needed - val : val;
		switch (type) {
			case ScoreID::Total: break;
			case ScoreID::MinProfit: case ScoreID::MinIncome: case ScoreID::MaxIncome: case ScoreID::Money: case ScoreID::Loan:
				detail = GetString(STR_MOBILE_PERFORMANCE_DETAIL_MONEY, shown, needed);
				break;
			default:
				detail = GetString(STR_MOBILE_PERFORMANCE_DETAIL_COUNT, shown, needed);
				break;
		}
		const ExtendedTextColour plain{TextColour::Black, {ExtendedTextColourFlag::Forced, ExtendedTextColourFlag::NoShade}};
		Rect tr = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		int bar_height = ScaleGUITrad(5);
		int y = CentreBounds(r.top, r.bottom, line + ScaleGUITrad(2) + bar_height);
		std::string label = GetString(STR_PERFORMANCE_DETAIL_VEHICLES + to_underlying(type));
		if (!detail.empty()) label += " " + detail;
		int points_right = DrawString(tr.left, tr.right, y, GetString(STR_MOBILE_PERFORMANCE_POINTS, points, max), TextColour::Black, AlignmentH::End);
		bool rtl = _current_text_dir == TD_RTL;
		DrawString(rtl ? points_right : tr.left, rtl ? tr.right : points_right - WidgetDimensions::scaled.hsep_wide, y, label, plain);
		/* The bar: filled in the company colour, the rest a dark well. */
		Rect bar = tr.WithY(y + line + ScaleGUITrad(2), y + line + ScaleGUITrad(2) + bar_height - 1);
		GfxFillRect(bar, GetColourGradient(Colours::Grey, Shade::Darker));
		int filled = static_cast<int>(clamped * bar.Width() / std::max<int64_t>(needed, 1));
		if (filled > 0) GfxFillRect(bar.WithWidth(filled, rtl), GetColourGradient(c->colour, Shade::Lighter));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		switch (widget) {
			case WID_MPR_TITLE:
				DrawMobileTitle(r, GetString(STR_MOBILE_PERFORMANCE_TITLE));
				break;
			case WID_MPR_LIST: {
				Rect row = r.WithHeight(ScaleGUITrad(ROW));
				int index = 0;
				for (ScoreID i : EnumRange(ScoreID::Begin, ScoreID::Total)) {
					if (index++ < this->vscroll->GetPosition()) continue;
					if (row.bottom > r.bottom) break;
					this->DrawCriterion(row, i);
					row = row.Translate(0, ScaleGUITrad(ROW));
				}
				break;
			}
			case WID_MPR_TOTAL:
				this->DrawCriterion(r, ScoreID::Total);
				break;
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MPR_CLOSE: this->Close(); break;
			case WID_MPR_COMPANY: {
				DropDownList list;
				for (const Company *c : Company::Iterate()) list.push_back(MakeDropDownListStringItem(GetString(STR_COMPANY_NAME, c->index), c->index.base()));
				ShowDropDownList(this, std::move(list), this->company.base(), widget);
				break;
			}
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(static_cast<int>(this->GetWidget<NWidgetBase>(WID_MPR_LIST)->current_y) / ScaleGUITrad(ROW));
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget != WID_MPR_COMPANY) return;
		this->company = static_cast<CompanyID>(index);
		this->SetDirty();
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::seconds(2), [this](auto) {
		for (Company *c : Company::Iterate()) UpdateCompanyRatingAndValue(c, false);
		if (!Company::IsValidID(this->company)) {
			this->Close();
			return;
		}
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_performance_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MPR_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MPR_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MPR_SEL_COMPANY),
		NWidget(WWT_PANEL, Colours::Grey),
			NWidget(WWT_DROPDOWN, Colours::Grey, WID_MPR_COMPANY), SetMinimalSize(0, 32), SetFill(1, 0), SetResize(1, 0), SetPadding(4), SetToolTip(STR_PERFORMANCE_DETAIL_SELECT_COMPANY_TOOLTIP),
		EndContainer(),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MPR_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MPR_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MPR_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey, WID_MPR_TOTAL), SetFill(1, 0), SetResize(1, 0), EndContainer(),
};

static WindowDesc _mobile_performance_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::PerformanceDetail, WindowClass::None,
	{},
	_nested_mobile_performance_widgets
);

/** Show the performance rating over the League list. */
void ShowMobilePerformance()
{
	CloseWindowById(WindowClass::PerformanceDetail, 0);
	Window *w = new MobilePerformanceWindow(_mobile_performance_desc);
	if (IsMobileSheetOpen()) {
		MobileDockOverlayInSheet(w);
	} else {
		MobileShowInSheet(w);
	}
}

/* --- League tab --- */

/** The companies ranked by performance, with their titles (§13.2). */
struct MobileLeagueWindow : Window {
	std::vector<CompanyID> companies; ///< The companies, best first.
	Scrollbar *vscroll = nullptr;

	MobileLeagueWindow(WindowDesc &desc) : Window(desc)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MLG_SCROLL);
		this->FinishInitNested(0);
		this->BuildList();
	}

	void BuildList()
	{
		this->companies.clear();
		for (const Company *c : Company::Iterate()) this->companies.push_back(c->index);
		std::ranges::stable_sort(this->companies, [](CompanyID a, CompanyID b) {
			return Company::Get(a)->old_economy[0].performance_history > Company::Get(b)->old_economy[0].performance_history;
		});
		this->vscroll->SetCount(this->companies.size());
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		if (widget != WID_MLG_LIST) return;
		fill.height = resize.height = 1;
		size.height = 3 * ScaleGUITrad(COMPANY_ROW);
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetCompanyRowCapacity(this, WID_MLG_LIST, ScaleGUITrad(COMPANY_ROW)));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MLG_LIST) return;
		bool rtl = _current_text_dir == TD_RTL;
		int line = GetCharacterHeight(FontSize::Normal);
		int row = ScaleGUITrad(COMPANY_ROW);
		int rank_width = GetStringBoundingBox(GetString(STR_MOBILE_LEAGUE_RANK, 15)).width;
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		int rank = this->vscroll->GetPosition();
		auto [first, last] = this->vscroll->GetVisibleRangeIterators(this->companies);
		for (auto it = first; it != last; ++it) {
			const Company *c = Company::GetIfValid(*it);
			rank++;
			if (c == nullptr) continue;
			Rect rr = tr.WithHeight(row);
			Rect rank_rect = rr.WithWidth(rank_width, rtl);
			DrawString(rank_rect.left, rank_rect.right, CentreBounds(rr.top, rr.bottom, line), GetString(STR_MOBILE_LEAGUE_RANK, rank), TextColour::Black, AlignmentH::End);
			Rect text = DrawCompanyIconInRow(rr.Indent(rank_width + WidgetDimensions::scaled.hsep_wide, rtl), c->index);
			int y = CentreBounds(rr.top, rr.bottom, 2 * line);
			int score = c->old_economy[0].performance_history;
			DrawString(text.left, text.right, y, GetString(c->index == _local_company ? STR_MOBILE_COMPANIES_YOU : STR_COMPANY_NAME, c->index), TextColour::Black);
			DrawString(text.left, text.right, y + line, GetString(STR_MOBILE_LEAGUE_TITLE, EndGameGetPerformanceTitleFromValue(score), score), TextColour::Black);
			DrawMobileRowLine(r.left, r.right, rr.bottom);
			tr.top += row;
		}
	}

	void OnClick(Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MLG_RATING:
				ShowMobilePerformance();
				break;
			case WID_MLG_LIST: {
				auto it = this->vscroll->GetScrolledItemFromWidget(this->companies, pt.y, this, WID_MLG_LIST, WidgetDimensions::scaled.framerect.top, ScaleGUITrad(COMPANY_ROW));
				if (it != this->companies.end()) ShowCompany(*it);
				break;
			}
		}
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->BuildList();
		this->SetDirty();
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(2000), [this](auto) {
		this->BuildList();
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_league_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MLG_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MLG_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MLG_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MLG_RATING), SetMinimalSize(0, 32), SetFill(1, 0), SetResize(1, 0), SetPadding(4), SetStringTip(STR_MOBILE_LEAGUE_RATING, STR_PERFORMANCE_DETAIL_KEY),
	EndContainer(),
};

static WindowDesc _mobile_league_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::CompanyLeague, WindowClass::None,
	{},
	_nested_mobile_league_widgets
);

/** Show the League tab's list. */
void ShowMobileLeague()
{
	if (BringWindowToFrontById(WindowClass::CompanyLeague, 0) != nullptr) return;
	new MobileLeagueWindow(_mobile_league_desc);
}
