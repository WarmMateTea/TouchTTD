/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_vehicle_gui.cpp From depot to running train in the mobile layout: the depot sheet, the New train view,
 * the train window with its orders and details, and adding stops by tapping stations. See the round 4 design, part A.
 *
 * These are new windows rather than other layouts of the desktop ones: the desktop depot, purchase list and orders
 * windows are built around drag and drop and many small buttons. They reuse the desktop's window classes (depot,
 * build vehicle, vehicle view), so the game's own invalidations reach them.
 */

#include "stdafx.h"
#include "mobile_vehicle_gui.h"
#include "mobile_gui.h"
#include "window_gui.h"
#include "window_func.h"
#include "command_func.h"
#include "company_func.h"
#include "company_base.h"
#include "depot_cmd.h"
#include "error.h"
#include "textbuf_gui.h"
#include "strings_func.h"
#include "string_func.h"
#include "gfx_func.h"
#include "zoom_func.h"
#include "viewport_func.h"
#include "tilehighlight_func.h"
#include "depot_map.h"
#include "rail_map.h"
#include "station_base.h"
#include "station_map.h"
#include "engine_base.h"
#include "engine_func.h"
#include "engine_gui.h"
#include "train.h"
#include "roadveh.h"
#include "road_map.h"
#include "aircraft.h"
#include "station_func.h"
#include "waypoint_base.h"
#include "road.h"
#include "articulated_vehicles.h"
#include "core/string_consumer.hpp"
#include "timetable.h"
#include "timetable_cmd.h"
#include "date_gui.h"
#include "timer/timer_game_tick.h"
#include "group.h"
#include "depot_base.h"
#include "mobile_skin.h"
#include "mobile_icons.h"
#include "group_cmd.h"
#include "autoreplace_func.h"
#include "autoreplace_cmd.h"
#include "settings_cmd.h"
#include "order_func.h"
#include "cargotype.h"
#include "train_cmd.h"
#include "vehicle_cmd.h"
#include "vehicle_func.h"
#include "vehicle_gui.h"
#include "order_base.h"
#include "order_cmd.h"
#include "dropdown_type.h"
#include "dropdown_func.h"
#include "settings_type.h"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "widgets/mobile_widget.h"

#include "table/strings.h"
#include "table/sprites.h"

#include "spritecache.h"

#include "debug.h"
#include "safeguards.h"

static constexpr int MOBILE_ROW = 48; ///< Height of list rows, in GUI pixels at 1x.
static constexpr int MOBILE_ORDER_ROW = 52; ///< Height of order rows, in GUI pixels at 1x (round 8 design, 3.3).
static constexpr int MOBILE_ORDER_GRIP = 28; ///< Width of an order row's grip, which drags the order at once.
static constexpr int MOBILE_TIMETABLE_ROW = 72; ///< Height of timetable rows: the stop's name, then the travel and wait chips.
static constexpr int MOBILE_TIMETABLE_CHIP = 40; ///< Height of the travel and wait chips.
static constexpr int MOBILE_STRIP_HEIGHT = 46; ///< Height of a composition strip (sprites and sell buttons), in GUI pixels at 1x.
static constexpr int DEPOT_ROW = 56; ///< Height of a depot row, in GUI pixels at 1x.

/**
 * How many whole rows a list shows. The lists resize by pixel, so their window fills the sheet slot exactly.
 * @param w The window.
 * @param widget The list.
 * @param row Height of a row.
 * @return The number of rows.
 */
static int GetRowCapacity(const Window *w, WidgetID widget, int row)
{
	const NWidgetBase *nwid = w->GetWidget<NWidgetBase>(widget);
	return std::max(1, (static_cast<int>(nwid->current_y) - static_cast<int>(WidgetDimensions::scaled.framerect.Vertical())) / row);
}

/** The train whose selling waits for the player's confirmation. */
static VehicleID _mobile_train_sell = VehicleID::Invalid();

/** The train that vehicles bought in the New train view are added to. */
static VehicleID _mobile_train_target = VehicleID::Invalid();

/** A road vehicle, ship or aircraft was just bought in the mobile buy view: its window opens adding stops. */
static bool _mobile_open_adding_stops = false;

/**
 * Callback of buying a vehicle in the New train view: the first engine becomes the train being built; later
 * vehicles are attached to its end (not relying on the "exactly one stopped train in the depot" rule of the desktop).
 */
void CcMobileBuildTrainPart(Commands, const CommandCost &result, VehicleID new_veh_id, uint, uint16_t, CargoArray, TileIndex tile, EngineID, bool, CargoType, ClientID)
{
	if (result.Failed()) return;

	const Train *target = Train::GetIfValid(_mobile_train_target);
	if (target == nullptr || !target->IsStoppedInDepot() || target->tile != tile) {
		const Train *t = Train::GetIfValid(new_veh_id);
		if (t != nullptr && t->IsFrontEngine()) _mobile_train_target = new_veh_id;
	} else if (new_veh_id != target->index) {
		Command<Commands::MoveRailVehicle>::Post(STR_ERROR_CAN_T_MOVE_VEHICLE, tile, new_veh_id, target->Last()->index, false);
	}
	InvalidateWindowClassesData(WindowClass::BuildVehicle, 0);
	InvalidateWindowClassesData(WindowClass::VehicleDepot, 0);
}

/* --- Shared drawing --- */

/**
 * Draw a train's vehicles side by side; optionally each (with its articulated parts) as a tappable cell of at least
 * 40×40 (round 5 design, section 3.2).
 * @param t The train (first vehicle).
 * @param r Where to draw.
 * @param cells Draw the vehicles as cells, and report where they are.
 * @param[out] out With \p cells, the cell of each vehicle.
 */
static void DrawTrainStrip(const Train *t, const Rect &r, bool cells, std::vector<std::pair<Rect, VehicleID>> *out)
{
	if (out != nullptr) out->clear();
	bool rtl = _current_text_dir == TD_RTL;
	int y = CentreBounds(r.top, r.bottom, 0);
	int x = rtl ? r.right : r.left;
	int min_cell = ScaleGUITrad(40);
	for (const Train *u = t; u != nullptr;) {
		/* A vehicle and its articulated parts. */
		int width = 0;
		for (const Train *part = u; part != nullptr && (part == u || part->IsArticulatedPart()); part = part->Next()) width += part->GetDisplayImageWidth();
		int cell = cells ? std::max(width, min_cell) : width;
		if (rtl ? x - cell < r.left : x + cell > r.right) {
			/* Out of room: the rest is "...". */
			DrawString(r.left, r.right, y - GetCharacterHeight(FontSize::Normal) / 2, STR_MOBILE_ELLIPSIS, TextColour::Black, AlignmentH::End);
			break;
		}
		Rect box{rtl ? x - cell + 1 : x, r.top, rtl ? x : x + cell - 1, r.bottom};
		if (cells) {
			DrawFrameRect(box, Colours::Grey, {});
			if (out != nullptr) out->emplace_back(box, u->index);
		}
		int px = rtl ? CentreBounds(box.left, box.right, 0) + width / 2 : CentreBounds(box.left, box.right, 0) - width / 2;
		const Train *part = u;
		for (; part != nullptr && (part == u || part->IsArticulatedPart()); part = part->Next()) {
			Point offset;
			int w = part->GetDisplayImageWidth(&offset);
			VehicleSpriteSeq seq;
			part->GetImage(rtl ? Direction::E : Direction::W, EngineImageType::InDepot, &seq);
			seq.Draw(px + (rtl ? -offset.x : offset.x), y + offset.y, GetVehiclePalette(part), false);
			px += rtl ? -w : w;
		}
		u = part;
		x += rtl ? -(cell + WidgetDimensions::scaled.hsep_normal) : cell + WidgetDimensions::scaled.hsep_normal;
	}
}

/**
 * Draw a vehicle as a strip: a train's vehicles side by side (see DrawTrainStrip()); any other vehicle (with its
 * articulated parts) as one cell.
 * @param v The vehicle (first part).
 * @param r Where to draw.
 * @param cells Draw the vehicle as a cell, and report where it is.
 * @param[out] out With \p cells, the cells.
 */
static void DrawVehicleStrip(const Vehicle *v, const Rect &r, bool cells, std::vector<std::pair<Rect, VehicleID>> *out)
{
	if (v->type == VehicleType::Train) {
		DrawTrainStrip(Train::From(v), r, cells, out);
		return;
	}
	if (out != nullptr) out->clear();
	bool rtl = _current_text_dir == TD_RTL;
	Rect box = r.WithWidth(std::min(r.Width(), ScaleGUITrad(cells ? 64 : 48)), rtl);
	if (cells) {
		DrawFrameRect(box, Colours::Grey, {});
		if (out != nullptr) out->emplace_back(box, v->index);
	}
	DrawVehicleImage(v, box.Shrink(ScaleGUITrad(4), 0), VehicleID::Invalid(), EngineImageType::InDepot, 0);
}

/**
 * Find the vehicle cell under a point.
 * @param cells The cells, as DrawTrainStrip() reported them, in window coordinates.
 * @param pt The point.
 * @return The vehicle, or \c VehicleID::Invalid().
 */
static VehicleID FindVehicleCell(const std::vector<std::pair<Rect, VehicleID>> &cells, Point pt)
{
	for (const auto &[r, id] : cells) {
		if (r.Contains(pt)) return id;
	}
	return VehicleID::Invalid();
}

/** Entries of a vehicle cell's menu. */
enum VehicleCellMenu : int { VCM_SELL, VCM_REFIT, VCM_DETAILS };

/**
 * Title of a vehicle cell's menu: the vehicle's model.
 * @param id The vehicle; may be invalid.
 * @return The title; empty for none.
 */
static std::string GetVehicleCellMenuTitle(VehicleID id)
{
	const Vehicle *v = Vehicle::GetIfValid(id);
	return v == nullptr ? std::string{} : GetString(STR_ENGINE_NAME, v->engine_type);
}

/**
 * Open a vehicle cell's menu: Sell (+£x), Refit, Details.
 * @param w The window.
 * @param widget The strip widget.
 * @param id The vehicle.
 */
static void ShowVehicleCellMenu(Window *w, WidgetID widget, VehicleID id)
{
	const Vehicle *v = Vehicle::GetIfValid(id);
	if (v == nullptr) return;
	Money value = 0;
	for (const Vehicle *part = v; part != nullptr && (part == v || part->IsArticulatedPart()); part = part->Next()) value += part->value;
	DropDownList list;
	list.push_back(MakeDropDownListStringItem(GetString(STR_MOBILE_VEHICLE_MENU_SELL, value), VCM_SELL, !v->IsStoppedInDepot()));
	list.push_back(MakeDropDownListStringItem(STR_MOBILE_VEHICLE_MENU_REFIT, VCM_REFIT));
	list.push_back(MakeDropDownListStringItem(STR_MOBILE_VEHICLE_MENU_DETAILS, VCM_DETAILS));
	ShowDropDownList(w, std::move(list), -1, widget);
}

/**
 * Sell one vehicle of a train. The engine sells the whole train, after asking.
 * @param parent Window asking.
 * @param id The vehicle.
 */
static void SellTrainVehicle(Window *parent, VehicleID id)
{
	if (const Vehicle *other = Vehicle::GetIfValid(id); other != nullptr && other->type != VehicleType::Train) {
		/* A road vehicle, ship or aircraft is sold whole. */
		Command<Commands::SellVehicle>::Post(GetCmdSellVehMsg(other), other->tile, other->index, true, false, ClientID::Invalid);
		return;
	}
	const Train *v = Train::GetIfValid(id);
	if (v == nullptr) return;
	if (v->IsFrontEngine() && v->Next() != nullptr) {
		_mobile_train_sell = v->index;
		ShowQuery(GetEncodedString(STR_MOBILE_TRAIN_SELL_TRAIN_TITLE), GetEncodedString(STR_MOBILE_TRAIN_SELL_TRAIN_TEXT), parent, [](Window *, bool confirmed) {
			if (!confirmed) return;
			if (const Train *t = Train::GetIfValid(_mobile_train_sell); t != nullptr) {
				Command<Commands::SellVehicle>::Post(STR_ERROR_CAN_T_SELL_TRAIN, t->tile, t->index, true, false, ClientID::Invalid);
			}
		}, false, STR_MOBILE_TRAIN_SELL_TRAIN_VERB);
		return;
	}
	Command<Commands::SellVehicle>::Post(STR_ERROR_CAN_T_SELL_TRAIN, v->tile, v->index, false, false, ClientID::Invalid);
}

/**
 * Summary of a train: vehicles, length, capacity and speed.
 * @param t The train.
 * @return The text.
 */
static std::string GetTrainSummary(const Train *t)
{
	uint vehicles = 0;
	CargoArray capacity{};
	for (const Train *u = t; u != nullptr; u = u->Next()) {
		if (!u->IsArticulatedPart()) vehicles++;
		if (IsValidCargoType(u->cargo_type)) capacity[u->cargo_type] += u->cargo_cap;
	}
	std::string cargo;
	for (CargoType c : EnumRange(NUM_CARGO)) {
		if (capacity[c] == 0) continue;
		if (!cargo.empty()) cargo += ", ";
		cargo += GetString(STR_JUST_CARGO, c, capacity[c]);
	}
	uint length = CeilDiv(t->gcache.cached_total_length, TILE_SIZE);
	return GetString(STR_MOBILE_TRAIN_SUMMARY, vehicles, length, cargo.empty() ? GetString(STR_MOBILE_TRAIN_NO_CARGO) : cargo, PackVelocity(t->GetDisplayMaxSpeed(), VehicleType::Train));
}

/**
 * Summary of a vehicle: for a train its vehicles, length, capacity and speed; otherwise capacity and speed.
 * @param v The vehicle.
 * @return The text.
 */
static std::string GetVehicleSummary(const Vehicle *v)
{
	if (v->type == VehicleType::Train) return GetTrainSummary(Train::From(v));
	CargoArray capacity{};
	for (const Vehicle *u = v; u != nullptr; u = u->Next()) {
		if (IsValidCargoType(u->cargo_type)) capacity[u->cargo_type] += u->cargo_cap;
	}
	std::string cargo;
	for (CargoType c : EnumRange(NUM_CARGO)) {
		if (capacity[c] == 0) continue;
		if (!cargo.empty()) cargo += ", ";
		cargo += GetString(STR_JUST_CARGO, c, capacity[c]);
	}
	return GetString(STR_MOBILE_VEHICLE_SUMMARY, cargo.empty() ? GetString(STR_MOBILE_TRAIN_NO_CARGO) : cargo, PackVelocity(v->GetDisplayMaxSpeed(), v->type));
}

/* --- Depot sheet --- */

/** The depot in the sheet slot: the vehicles in it, New and Clone (any vehicle type; round 5 design, 7.1). */
struct MobileDepotWindow : Window {
	VehicleType type; ///< The vehicles this depot (or hangar) serves.
	std::vector<const Vehicle *> chains; ///< Vehicles (and for trains free wagon chains) in the depot.
	Scrollbar *vscroll = nullptr;

	MobileDepotWindow(WindowDesc &desc, TileIndex tile, VehicleType type) : Window(desc), type(type)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MDEP_SCROLL);
		static const StringID new_labels[] = {STR_MOBILE_DEPOT_NEW_TRAIN, STR_MOBILE_DEPOT_NEW_ROAD_VEHICLE, STR_MOBILE_DEPOT_NEW_SHIP, STR_MOBILE_DEPOT_NEW_AIRCRAFT};
		this->GetWidget<NWidgetCore>(WID_MDEP_NEW)->SetString(new_labels[to_underlying(type)]);
		this->FinishInitNested(tile);
		this->owner = GetTileOwner(tile);
		this->BuildList();
	}

	void BuildList()
	{
		this->chains.clear();
		TileIndex tile = static_cast<TileIndex>(this->window_number);
		if (this->type == VehicleType::Train) {
			for (const Train *t : Train::Iterate()) {
				if (t->tile != tile || !t->IsInDepot() || t->Previous() != nullptr) continue;
				if (t->IsFrontEngine() || t->IsFreeWagon()) this->chains.push_back(t);
			}
		} else {
			for (const Vehicle *v : Vehicle::Iterate()) {
				if (v->type != this->type || !v->IsPrimaryVehicle() || v->tile != tile || !v->IsInDepot()) continue;
				this->chains.push_back(v);
			}
		}
		this->vscroll->SetCount(this->chains.size());
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->BuildList();
		this->SetDirty();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		if (widget == WID_MDEP_LIST) {
			/* Resize by pixel, so the window fills the sheet and the buttons sit on its bottom edge. */
			fill.height = resize.height = 1;
			size.height = 2 * ScaleGUITrad(DEPOT_ROW);
		}
		if (widget == WID_MDEP_TITLE) size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetRowCapacity(this, WID_MDEP_LIST, ScaleGUITrad(DEPOT_ROW)));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		switch (widget) {
			case WID_MDEP_TITLE:
				DrawMobileTitle(r, GetString(STR_DEPOT_NAME, this->type, GetDepotDestinationIndex(static_cast<TileIndex>(this->window_number))));
				break;

			case WID_MDEP_LIST: {
				Rect tr = r.Shrink(WidgetDimensions::scaled.framerect);
				if (this->chains.empty()) {
					DrawString(tr.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0), STR_MOBILE_DEPOT_EMPTY, TextColour::Black);
					break;
				}
				int row = ScaleGUITrad(DEPOT_ROW);
				auto [first, last] = this->vscroll->GetVisibleRangeIterators(this->chains);
				bool rtl = _current_text_dir == TD_RTL;
				for (auto it = first; it != last; ++it) {
					const Vehicle *t = *it;
					Rect rr = tr.WithHeight(row);
					Rect arrow = rr.WithWidth(ScaleGUITrad(40), !rtl);
					DrawString(arrow.left, arrow.right, CentreBounds(rr.top, rr.bottom, GetCharacterHeight(FontSize::Normal)), STR_JUST_RIGHT_ARROW, TextColour::Black, AlignmentH::Centre);
					Rect content = rr.Indent(ScaleGUITrad(40), !rtl).Indent(ScaleGUITrad(MOBILE_TEXT_INSET), rtl);
					int line = GetCharacterHeight(FontSize::Normal);
					Rect strip = content.WithHeight(rr.Height() - 2 * line);
					DrawVehicleStrip(t, strip, false, nullptr);
					int y = rr.bottom - 2 * line;
					if (t->IsPrimaryVehicle()) {
						DrawString(content.left, content.right, y, GetString(STR_MOBILE_TRAIN_NAME, t->index), TextColour::Black);
						bool no_orders = t->GetNumManualOrders() == 0;
						DrawString(content.left, content.right, y + line, no_orders ? STR_MOBILE_TRAIN_STOPPED_NO_ORDERS : STR_MOBILE_TRAIN_STOPPED, no_orders ? TextColour::Red : TextColour::Black);
					} else {
						DrawString(content.left, content.right, y + line, STR_MOBILE_DEPOT_FREE_WAGONS, TextColour::Black);
					}
					tr.top += row;
				}
				break;
			}
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MDEP_CLOSE: this->Close(); break;
			case WID_MDEP_NEW:
				_mobile_train_target = VehicleID::Invalid();
				ShowMobileNewTrainWindow(static_cast<TileIndex>(this->window_number), VehicleID::Invalid());
				break;
			case WID_MDEP_CLONE: {
				/* As on desktop: pick the vehicle to clone on the map or in a list. */
				static const CursorID cursors[] = {SPR_CURSOR_CLONE_TRAIN, SPR_CURSOR_CLONE_ROADVEH, SPR_CURSOR_CLONE_SHIP, SPR_CURSOR_CLONE_AIRPLANE};
				SetObjectToPlaceWnd(cursors[to_underlying(this->type)], PAL_NONE, HT_VEHICLE, this);
				break;
			}
			case WID_MDEP_LIST: {
				auto it = this->vscroll->GetScrolledItemFromWidget(this->chains, pt.y, this, WID_MDEP_LIST, WidgetDimensions::scaled.framerect.top, ScaleGUITrad(DEPOT_ROW));
				if (it == this->chains.end()) break;
				if ((*it)->IsPrimaryVehicle()) ShowMobileTrainWindow(*it);
				break;
			}
		}
	}

	bool OnVehicleSelect(const Vehicle *v) override
	{
		if (v->type != this->type) return false;
		Command<Commands::CloneVehicle>::Post(GetCmdBuildVehMsg(this->type), CcCloneVehicle, static_cast<TileIndex>(this->window_number), v->First()->index, false);
		ResetObjectToPlace();
		return true;
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(500), [this](auto) {
		this->BuildList();
		this->SetWidgetDirty(WID_MDEP_LIST);
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_depot_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MDEP_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MDEP_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MDEP_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MDEP_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MDEP_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MDEP_NEW), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_DEPOT_NEW_TRAIN, STR_DEPOT_TRAIN_NEW_VEHICLES_TOOLTIP),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MDEP_CLONE), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_DEPOT_CLONE, STR_DEPOT_CLONE_TRAIN_DEPOT_TOOLTIP),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_depot_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::VehicleDepot, WindowClass::None,
	{},
	_nested_mobile_depot_widgets
);

/**
 * Show a train depot in the sheet slot.
 * @param tile The depot.
 */
void ShowMobileDepotWindow(TileIndex tile, VehicleType type)
{
	Window *w = BringWindowToFrontById(WindowClass::VehicleDepot, tile);
	if (w == nullptr) w = new MobileDepotWindow(_mobile_depot_desc, tile, type);
	MobileShowInSheet(w);
}

/* --- New train --- */

/** Buying a train: engines first, then wagons, each attached to the train being built. */
struct MobileNewTrainWindow : Window {
	RailType railtype; ///< Rail type of the depot.
	bool wagons = false; ///< Showing wagons rather than engines.
	std::vector<EngineID> engines; ///< The list shown.
	Money spent = 0; ///< Money spent since the view opened.
	Money money_at_open = 0; ///< Company money when the view opened.
	mutable std::vector<std::pair<Rect, VehicleID>> cells; ///< Vehicle cells of the strip, in window coordinates.
	VehicleID cell_vehicle = VehicleID::Invalid(); ///< Vehicle whose cell menu is open.
	Scrollbar *vscroll = nullptr;

	MobileNewTrainWindow(WindowDesc &desc, TileIndex tile) : Window(desc), railtype(GetRailType(tile))
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MNT_SCROLL);
		this->FinishInitNested(tile);
		this->owner = _local_company;
		if (const Company *c = Company::GetIfValid(_local_company); c != nullptr) this->money_at_open = c->money;
		this->wagons = this->GetTarget() != nullptr;
		this->BuildList();
		this->UpdateButtons();
	}

	/** @return The train being built, when it is still in this depot. */
	const Train *GetTarget() const
	{
		const Train *t = Train::GetIfValid(_mobile_train_target);
		return (t != nullptr && t->tile == static_cast<TileIndex>(this->window_number) && t->IsStoppedInDepot()) ? t : nullptr;
	}

	void BuildList()
	{
		this->engines.clear();
		for (const Engine *e : Engine::IterateType(VehicleType::Train)) {
			if (e->IsVariantHidden(_local_company)) continue;
			const RailVehicleInfo &rvi = e->VehInfo<RailVehicleInfo>();
			if (!HasPowerOnRail(rvi.railtypes, this->railtype)) continue;
			if (!IsEngineBuildable(e->index, VehicleType::Train, _local_company)) continue;
			if ((rvi.railveh_type == RailVehicleType::Wagon) != this->wagons) continue;
			this->engines.push_back(e->index);
		}
		/* Cheapest first. */
		std::ranges::sort(this->engines, [](EngineID a, EngineID b) { return Engine::Get(a)->GetCost() < Engine::Get(b)->GetCost(); });
		this->vscroll->SetCount(this->engines.size());
	}

	void UpdateButtons()
	{
		bool has_engine = this->GetTarget() != nullptr;
		this->SetWidgetDisabledState(WID_MNT_TAB_WAGONS, !has_engine);
		this->SetWidgetDisabledState(WID_MNT_NEXT, !has_engine);
		this->GetWidget<NWidgetCore>(WID_MNT_NEXT)->colour = has_engine ? Colours::Green : Colours::Grey;
		this->SetWidgetLoweredState(WID_MNT_TAB_ENGINES, !this->wagons);
		this->SetWidgetLoweredState(WID_MNT_TAB_WAGONS, this->wagons);
		if (const Company *c = Company::GetIfValid(_local_company); c != nullptr) this->spent = std::max<Money>(0, this->money_at_open - c->money);
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		/* The first engine bought: show the wagons. */
		if (!this->wagons && this->GetTarget() != nullptr && data == 0) {
			this->wagons = true;
		}
		this->BuildList();
		this->UpdateButtons();
		this->SetDirty();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		switch (widget) {
			case WID_MNT_LIST:
				fill.height = resize.height = 1;
				size.height = 2 * ScaleGUITrad(MOBILE_ROW);
				break;
			case WID_MNT_STRIP:
				size.height = ScaleGUITrad(MOBILE_STRIP_HEIGHT);
				break;
			case WID_MNT_TITLE:
			case WID_MNT_SUMMARY:
			case WID_MNT_SPENT:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
				break;
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetRowCapacity(this, WID_MNT_LIST, ScaleGUITrad(MOBILE_ROW)));
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		switch (widget) {
			case WID_MNT_SPENT: return GetString(STR_MOBILE_TRAIN_SPENT, this->spent);
			default: return this->Window::GetWidgetString(widget, stringid);
		}
	}

	/**
	 * The "+ £price" button of a list row.
	 * @param row The row.
	 * @return The button.
	 */
	static Rect GetBuyButton(const Rect &row)
	{
		return row.WithWidth(ScaleGUITrad(80), _current_text_dir != TD_RTL).Shrink(ScaleGUITrad(2), ScaleGUITrad(4));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		switch (widget) {
			case WID_MNT_TITLE:
				DrawMobileTitle(r, GetString(STR_MOBILE_TRAIN_NEW_TITLE, GetRailTypeInfo(this->railtype)->strings.name));
				break;

			case WID_MNT_STRIP: {
				Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
				const Train *t = this->GetTarget();
				if (t == nullptr) {
					DrawString(tr.left, tr.right, CentreBounds(tr.top, tr.bottom, GetCharacterHeight(FontSize::Normal)), STR_MOBILE_TRAIN_BUY_ENGINE_FIRST, TextColour::Black);
					this->cells.clear();
				} else {
					DrawTrainStrip(t, tr, true, &this->cells);
				}
				break;
			}

			case WID_MNT_SUMMARY:
				if (const Train *t = this->GetTarget(); t != nullptr) {
					DrawString(r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0), GetTrainSummary(t), TextColour::Black);
				}
				break;

			case WID_MNT_LIST: {
				Rect tr = r.Shrink(WidgetDimensions::scaled.framerect);
				int row = ScaleGUITrad(MOBILE_ROW);
				bool rtl = _current_text_dir == TD_RTL;
				auto [first, last] = this->vscroll->GetVisibleRangeIterators(this->engines);
				for (auto it = first; it != last; ++it) {
					const Engine *e = Engine::Get(*it);
					Rect rr = tr.WithHeight(row);
					Rect buy = GetBuyButton(rr);
					DrawFrameRect(buy, Colours::Green, {});
					DrawString(buy.left, buy.right, CentreBounds(buy.top, buy.bottom, GetCharacterHeight(FontSize::Normal)), GetString(STR_MOBILE_TRAIN_BUY, e->GetCost()), TextColour::White, AlignmentH::Centre);

					int sprite_width = ScaleGUITrad(70);
					Rect sprite = rr.WithWidth(sprite_width, rtl);
					DrawTrainEngine(sprite.left, sprite.right, CentreBounds(sprite.left, sprite.right, 0), CentreBounds(rr.top, rr.bottom, 0), e->index, GetEnginePalette(e->index, _local_company), EngineImageType::Purchase);

					Rect text = rr.Indent(sprite_width, rtl).Indent(buy.Width() + WidgetDimensions::scaled.hsep_wide, !rtl);
					int line = GetCharacterHeight(FontSize::Normal);
					int y = CentreBounds(rr.top, rr.bottom, 2 * line);
					DrawString(text.left, text.right, y, GetString(STR_ENGINE_NAME, e->index), TextColour::Black);
					std::string key;
					if (this->wagons) {
						key = IsValidCargoType(e->GetDefaultCargoType()) ? GetString(STR_JUST_CARGO, e->GetDefaultCargoType(), e->GetDisplayDefaultCapacity()) : std::string{};
					} else {
						key = GetString(STR_MOBILE_TRAIN_ENGINE_LINE, PackVelocity(e->GetDisplayMaxSpeed(), VehicleType::Train), e->GetPower());
					}
					DrawString(text.left, text.right, y + line, key, TextColour::Black);
					tr.top += row;
				}
				break;
			}
		}
	}

	std::string GetMobileDropDownTitle(WidgetID) const override
	{
		return GetVehicleCellMenuTitle(this->cell_vehicle);
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget != WID_MNT_STRIP) return;
		const Vehicle *v = Vehicle::GetIfValid(this->cell_vehicle);
		if (v == nullptr) return;
		switch (index) {
			case VCM_SELL: SellTrainVehicle(this, v->index); break;
			case VCM_REFIT: ShowVehicleRefitWindow(v, INVALID_VEH_ORDER_ID, this, false); break;
			case VCM_DETAILS: ShowMobileTrainWindow(v->First(), false, true); break;
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		TileIndex tile = static_cast<TileIndex>(this->window_number);
		switch (widget) {
			case WID_MNT_CLOSE: this->Close(); break;
			case WID_MNT_BACK: ShowMobileDepotWindow(tile, VehicleType::Train); break;
			case WID_MNT_TAB_ENGINES:
			case WID_MNT_TAB_WAGONS:
				this->wagons = widget == WID_MNT_TAB_WAGONS;
				this->vscroll->SetPosition(0);
				this->BuildList();
				this->UpdateButtons();
				this->SetDirty();
				break;

			case WID_MNT_STRIP:
				this->cell_vehicle = FindVehicleCell(this->cells, pt);
				if (this->cell_vehicle != VehicleID::Invalid()) ShowVehicleCellMenu(this, widget, this->cell_vehicle);
				break;

			case WID_MNT_LIST: {
				auto it = this->vscroll->GetScrolledItemFromWidget(this->engines, pt.y, this, WID_MNT_LIST, WidgetDimensions::scaled.framerect.top, ScaleGUITrad(MOBILE_ROW));
				if (it == this->engines.end()) break;
				/* Only the "+ £x" button buys; the rest of the row is for reading. */
				const NWidgetBase *list = this->GetWidget<NWidgetBase>(WID_MNT_LIST);
				Rect rr = list->GetCurrentRect().Shrink(WidgetDimensions::scaled.framerect);
				if (!GetBuyButton(rr).WithY(0, INT32_MAX / 2).Contains({pt.x, 1})) break;
				const Engine *e = Engine::Get(*it);
				Command<Commands::BuildVehicle>::Post(GetCmdBuildVehMsg(VehicleType::Train), CcMobileBuildTrainPart, tile, e->index, true, e->GetDefaultCargoType(), ClientID::Invalid);
				break;
			}

			case WID_MNT_NEXT:
				if (const Train *t = this->GetTarget(); t != nullptr) {
					ShowMobileTrainWindow(t, true);
				}
				break;
		}
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(500), [this](auto) {
		this->UpdateButtons();
		this->SetWidgetDirty(WID_MNT_STRIP);
		this->SetWidgetDirty(WID_MNT_SUMMARY);
		this->SetWidgetDirty(WID_MNT_SPENT);
		this->SetWidgetDirty(WID_MNT_NEXT);
		this->SetWidgetDirty(WID_MNT_TAB_WAGONS);
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_new_train_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MNT_BACK), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_BACK, STR_MOBILE_BACK_TOOLTIP),
		NWidget(WWT_PANEL, Colours::Grey, WID_MNT_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MNT_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(WWT_EMPTY, Colours::Invalid, WID_MNT_STRIP), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_EMPTY, Colours::Invalid, WID_MNT_SUMMARY), SetFill(1, 0), SetResize(1, 0), SetPadding(0, 0, 4, 0),
	EndContainer(),
	NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
		NWidget(WWT_TEXTBTN, Colours::Grey, WID_MNT_TAB_ENGINES), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_TRAIN_TAB_ENGINES),
		NWidget(WWT_TEXTBTN, Colours::Grey, WID_MNT_TAB_WAGONS), SetMinimalSize(60, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_TRAIN_TAB_WAGONS),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MNT_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MNT_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MNT_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_TEXT, Colours::Invalid, WID_MNT_SPENT), SetFill(1, 1), SetResize(1, 0), SetPadding(0, MOBILE_TEXT_INSET, 0, MOBILE_TEXT_INSET),
			NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MNT_NEXT), SetMinimalSize(130, 40), SetStringTip(STR_MOBILE_TRAIN_NEXT_ORDERS),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_new_train_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::BuildVehicle, WindowClass::None,
	{},
	_nested_mobile_new_train_widgets
);

/** Buying a road vehicle, ship or aircraft: one list; "+ £x" buys a complete vehicle and opens its window (round 5 design, 7.1). */
struct MobileNewVehicleWindow : Window {
	VehicleType type; ///< What the depot builds.
	std::vector<EngineID> engines; ///< The list shown.
	Scrollbar *vscroll = nullptr;

	MobileNewVehicleWindow(WindowDesc &desc, TileIndex tile, VehicleType type) : Window(desc), type(type)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MNT_SCROLL);
		this->FinishInitNested(tile);
		this->owner = _local_company;
		this->BuildList();
	}

	void BuildList()
	{
		this->engines.clear();
		TileIndex tile = static_cast<TileIndex>(this->window_number);
		RoadType roadtype = INVALID_ROADTYPE;
		if (this->type == VehicleType::Road) {
			roadtype = GetRoadTypeRoad(tile);
			if (roadtype == INVALID_ROADTYPE) roadtype = GetRoadTypeTram(tile);
		}
		const Station *st = this->type == VehicleType::Aircraft ? Station::GetByTile(tile) : nullptr;
		for (const Engine *e : Engine::IterateType(this->type)) {
			if (e->IsVariantHidden(_local_company)) continue;
			if (!IsEngineBuildable(e->index, this->type, _local_company)) continue;
			/* As the desktop's purchase list: road vehicles for the depot's road type, aircraft the hangar's airport takes. */
			if (roadtype != INVALID_ROADTYPE && !HasPowerOnRoad(e->VehInfo<RoadVehicleInfo>().roadtype, roadtype)) continue;
			if (st != nullptr && !CanVehicleUseStation(e->index, st)) continue;
			this->engines.push_back(e->index);
		}
		std::ranges::sort(this->engines, [](EngineID a, EngineID b) { return Engine::Get(a)->GetCost() < Engine::Get(b)->GetCost(); });
		this->vscroll->SetCount(this->engines.size());
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->BuildList();
		this->SetDirty();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		switch (widget) {
			case WID_MNT_LIST:
				fill.height = resize.height = 1;
				size.height = 2 * ScaleGUITrad(MOBILE_ROW);
				break;
			case WID_MNT_TITLE:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
				break;
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetRowCapacity(this, WID_MNT_LIST, ScaleGUITrad(MOBILE_ROW)));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		switch (widget) {
			case WID_MNT_TITLE: {
				static const StringID titles[] = {STR_MOBILE_TRAIN_NEW_TITLE, STR_MOBILE_NEW_ROAD_VEHICLE, STR_MOBILE_NEW_SHIP, STR_MOBILE_NEW_AIRCRAFT};
				DrawMobileTitle(r, GetString(titles[to_underlying(this->type)]));
				break;
			}

			case WID_MNT_LIST: {
				Rect tr = r.Shrink(WidgetDimensions::scaled.framerect);
				if (this->engines.empty()) {
					DrawString(tr.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0), STR_MOBILE_NEW_VEHICLE_NONE, TextColour::Black);
					break;
				}
				int row = ScaleGUITrad(MOBILE_ROW);
				bool rtl = _current_text_dir == TD_RTL;
				int line = GetCharacterHeight(FontSize::Normal);
				auto [first, last] = this->vscroll->GetVisibleRangeIterators(this->engines);
				for (auto it = first; it != last; ++it) {
					const Engine *e = Engine::Get(*it);
					Rect rr = tr.WithHeight(row);
					Rect buy = MobileNewTrainWindow::GetBuyButton(rr);
					DrawFrameRect(buy, Colours::Green, {});
					DrawString(buy.left, buy.right, CentreBounds(buy.top, buy.bottom, line), GetString(STR_MOBILE_TRAIN_BUY, e->GetCost()), TextColour::White, AlignmentH::Centre);

					int sprite_width = ScaleGUITrad(70);
					Rect sprite = rr.WithWidth(sprite_width, rtl);
					int x = CentreBounds(sprite.left, sprite.right, 0);
					int y = CentreBounds(rr.top, rr.bottom, 0);
					PaletteID pal = GetEnginePalette(e->index, _local_company);
					switch (this->type) {
						case VehicleType::Road: DrawRoadVehEngine(sprite.left, sprite.right, x, y, e->index, pal, EngineImageType::Purchase); break;
						case VehicleType::Ship: DrawShipEngine(sprite.left, sprite.right, x, y, e->index, pal, EngineImageType::Purchase); break;
						case VehicleType::Aircraft: DrawAircraftEngine(sprite.left, sprite.right, x, y, e->index, pal, EngineImageType::Purchase); break;
						default: break;
					}

					Rect text = rr.Indent(sprite_width, rtl).Indent(buy.Width() + WidgetDimensions::scaled.hsep_wide, !rtl);
					int ty = CentreBounds(rr.top, rr.bottom, 2 * line);
					DrawString(text.left, text.right, ty, GetString(STR_ENGINE_NAME, e->index), TextColour::Black);
					std::string cargo = IsValidCargoType(e->GetDefaultCargoType()) ? GetString(STR_JUST_CARGO, e->GetDefaultCargoType(), e->GetDisplayDefaultCapacity()) : std::string{};
					DrawString(text.left, text.right, ty + line, GetString(STR_MOBILE_NEW_VEHICLE_LINE, cargo, PackVelocity(e->GetDisplayMaxSpeed(), this->type)), TextColour::Black);
					tr.top += row;
				}
				break;
			}
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		TileIndex tile = static_cast<TileIndex>(this->window_number);
		switch (widget) {
			case WID_MNT_CLOSE: this->Close(); break;
			case WID_MNT_BACK: ShowMobileDepotWindow(tile, this->type); break;
			case WID_MNT_LIST: {
				auto it = this->vscroll->GetScrolledItemFromWidget(this->engines, pt.y, this, WID_MNT_LIST, WidgetDimensions::scaled.framerect.top, ScaleGUITrad(MOBILE_ROW));
				if (it == this->engines.end()) break;
				/* Only the "+ £x" button buys; the rest of the row is for reading. */
				const NWidgetBase *list = this->GetWidget<NWidgetBase>(WID_MNT_LIST);
				Rect rr = list->GetCurrentRect().Shrink(WidgetDimensions::scaled.framerect);
				if (!MobileNewTrainWindow::GetBuyButton(rr).WithY(0, INT32_MAX / 2).Contains({pt.x, 1})) break;
				const Engine *e = Engine::Get(*it);
				_mobile_open_adding_stops = true;
				Command<Commands::BuildVehicle>::Post(GetCmdBuildVehMsg(this->type), CcBuildPrimaryVehicle, tile, e->index, true, e->GetDefaultCargoType(), ClientID::Invalid);
				break;
			}
		}
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_new_vehicle_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MNT_BACK), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_BACK, STR_MOBILE_BACK_TOOLTIP),
		NWidget(WWT_PANEL, Colours::Grey, WID_MNT_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MNT_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MNT_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MNT_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MNT_SCROLL),
	EndContainer(),
};

static WindowDesc _mobile_new_vehicle_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::BuildVehicle, WindowClass::None,
	{},
	_nested_mobile_new_vehicle_widgets
);

/**
 * Show the New train (or road vehicle, ship, aircraft) view for a depot in the sheet slot.
 * @param tile The depot.
 * @param target Train to add vehicles to, or \c VehicleID::Invalid() for a new train.
 */
void ShowMobileNewTrainWindow(TileIndex tile, VehicleID target)
{
	if (target != VehicleID::Invalid()) _mobile_train_target = target;
	CloseWindowById(WindowClass::BuildVehicle, tile);
	VehicleType type = GetDepotVehicleType(tile);
	if (type != VehicleType::Train) {
		MobileShowInSheet(new MobileNewVehicleWindow(_mobile_new_vehicle_desc, tile, type));
		return;
	}
	MobileShowInSheet(new MobileNewTrainWindow(_mobile_new_train_desc, tile));
}

/* --- Refit --- */

/** Changing what a vehicle carries: the cargoes it can take with their capacity, the cost, Refit (round 5 design, 7.3). */
struct MobileRefitWindow : Window {
	VehicleID vehicle; ///< The vehicle (for a train: the wagon or engine it was opened for).
	bool only_this; ///< A train: refit only this vehicle, not the whole train.
	std::vector<CargoType> cargoes; ///< The cargoes it can carry.
	CargoType selected = INVALID_CARGO; ///< The cargo picked.
	Scrollbar *vscroll = nullptr;

	MobileRefitWindow(WindowDesc &desc, const Vehicle *v, bool only_this) : Window(desc), vehicle(v->index), only_this(only_this)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MRF_SCROLL);
		/* The choice only matters for a train of more than one vehicle. */
		bool train = v->type == VehicleType::Train && (v->First()->Next() != nullptr);
		this->GetWidget<NWidgetStacked>(WID_MRF_SEL_SCOPE)->SetDisplayedPlane(train ? 0 : SZSP_HORIZONTAL);
		this->FinishInitNested(v->index);
		this->owner = v->owner;
		this->BuildList();
	}

	/** @return The vehicle refitted first: the one picked, or the train's front for the whole train. */
	const Vehicle *GetVehicle() const
	{
		const Vehicle *v = Vehicle::GetIfValid(this->vehicle);
		if (v == nullptr) return nullptr;
		return this->only_this ? v : v->First();
	}

	/** @return How many vehicles the command refits: 1 for only this one (with its articulated parts), else all. */
	uint8_t GetNumVehicles() const
	{
		return this->only_this ? 1 : 0;
	}

	void BuildList()
	{
		this->cargoes.clear();
		const Vehicle *v = this->GetVehicle();
		if (v == nullptr) return;
		CargoTypes mask{};
		for (const Vehicle *u = v; u != nullptr; u = u->Next()) {
			if (u != v && this->only_this && !u->IsArticulatedPart()) break;
			mask.Set(GetUnionOfArticulatedRefitMasks(u->engine_type, true));
		}
		for (const CargoSpec *cs : _sorted_cargo_specs) {
			if (mask.Test(cs->Index())) this->cargoes.push_back(cs->Index());
		}
		this->vscroll->SetCount(this->cargoes.size());
	}

	/**
	 * The capacity a refit to a cargo gives, and what it costs.
	 * @param cargo The cargo.
	 * @param[out] cost The cost.
	 * @return The capacity; 0 when the refit can't be done.
	 */
	uint GetRefitCapacity(CargoType cargo, Money &cost) const
	{
		const Vehicle *v = this->GetVehicle();
		cost = 0;
		if (v == nullptr) return 0;
		auto [result, capacity, mail_capacity, cargo_capacities] = Command<Commands::RefitVehicle>::Do(DoCommandFlag::QueryCost, v->index, cargo, 0, false, this->only_this, this->GetNumVehicles());
		if (result.Failed()) return 0;
		cost = result.GetCost();
		return capacity;
	}

	/**
	 * The current capacity of the refitted vehicles for their cargo.
	 * @param[out] cargo Their cargo.
	 * @return The capacity.
	 */
	uint GetCurrentCapacity(CargoType &cargo) const
	{
		const Vehicle *v = this->GetVehicle();
		cargo = INVALID_CARGO;
		uint capacity = 0;
		for (const Vehicle *u = v; u != nullptr; u = u->Next()) {
			if (u != v && this->only_this && !u->IsArticulatedPart()) break;
			if (u->cargo_cap == 0) continue;
			if (cargo == INVALID_CARGO) cargo = u->cargo_type;
			if (u->cargo_type == cargo) capacity += u->cargo_cap;
		}
		return capacity;
	}

	/** @return Whether the vehicle is where it can be refitted: stopped in a depot or hangar. */
	bool CanRefitNow() const
	{
		const Vehicle *v = this->GetVehicle();
		return v != nullptr && v->First()->IsStoppedInDepot();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		switch (widget) {
			case WID_MRF_LIST:
				fill.height = resize.height = 1;
				size.height = 3 * ScaleGUITrad(40);
				break;
			case WID_MRF_TITLE:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
				break;
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetRowCapacity(this, WID_MRF_LIST, ScaleGUITrad(40)));
	}

	void OnPaint() override
	{
		bool can = this->CanRefitNow();
		CargoType current;
		this->GetCurrentCapacity(current);
		this->SetWidgetDisabledState(WID_MRF_REFIT, !can || this->selected == INVALID_CARGO || this->selected == current);
		this->GetWidget<NWidgetCore>(WID_MRF_REFIT)->colour = this->IsWidgetDisabled(WID_MRF_REFIT) ? Colours::Grey : Colours::Green;
		this->SetWidgetLoweredState(WID_MRF_WHOLE, !this->only_this);
		this->SetWidgetLoweredState(WID_MRF_ONLY_THIS, this->only_this);
		this->DrawWidgets();
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		if (widget == WID_MRF_COST) {
			if (!this->CanRefitNow()) return GetString(STR_MOBILE_REFIT_STOP_IN_DEPOT);
			if (this->selected == INVALID_CARGO) return GetString(STR_MOBILE_REFIT_PICK);
			Money cost;
			this->GetRefitCapacity(this->selected, cost);
			return GetString(STR_MOBILE_REFIT_COST, cost);
		}
		return this->Window::GetWidgetString(widget, stringid);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		const Vehicle *v = Vehicle::GetIfValid(this->vehicle);
		if (v == nullptr) return;
		switch (widget) {
			case WID_MRF_TITLE:
				DrawMobileTitle(r, GetString(STR_MOBILE_REFIT_TITLE, this->only_this ? GetString(STR_ENGINE_NAME, v->engine_type) : GetString(STR_MOBILE_TRAIN_NAME, v->First()->index)));
				break;

			case WID_MRF_LIST: {
				Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
				bool can = this->CanRefitNow();
				CargoType current;
				uint current_capacity = this->GetCurrentCapacity(current);
				int row = ScaleGUITrad(40);
				int line = GetCharacterHeight(FontSize::Normal);
				bool rtl = _current_text_dir == TD_RTL;
				if (this->cargoes.empty()) {
					DrawString(tr.left, tr.right, tr.top + ScaleGUITrad(8), STR_MOBILE_REFIT_NONE, TextColour::Black);
					break;
				}
				auto [first, last] = this->vscroll->GetVisibleRangeIterators(this->cargoes);
				for (auto it = first; it != last; ++it) {
					CargoType cargo = *it;
					Rect rr = tr.WithHeight(row);
					if (cargo == this->selected) DrawFrameRect(rr.Shrink(-ScaleGUITrad(MOBILE_TEXT_INSET), 0), Colours::Grey, FrameFlag::Lowered);
					TextColour tc = can ? TextColour::Black : TextColour::Grey;
					int y = CentreBounds(rr.top, rr.bottom, line);
					/* The cargo's colour, its name, and the capacity it gives. */
					const CargoSpec *cs = CargoSpec::Get(cargo);
					int sq = line - ScaleGUITrad(2);
					Rect swatch = rr.WithWidth(sq, rtl).WithY(CentreBounds(rr.top, rr.bottom, sq), CentreBounds(rr.top, rr.bottom, sq) + sq - 1);
					GfxFillRect(swatch, PC_BLACK);
					GfxFillRect(swatch.Shrink(WidgetDimensions::scaled.bevel), cs->legend_colour);
					Rect text = rr.Indent(sq + WidgetDimensions::scaled.hsep_wide, rtl);
					std::string capacity;
					if (cargo == current) {
						capacity = GetString(STR_JUST_CARGO, current, current_capacity);
					} else {
						Money cost;
						uint cap = this->GetRefitCapacity(cargo, cost);
						capacity = current == INVALID_CARGO ? GetString(STR_JUST_CARGO, cargo, cap) : GetString(STR_MOBILE_REFIT_CAPACITY, GetString(STR_JUST_CARGO, current, current_capacity), GetString(STR_JUST_CARGO, cargo, cap));
					}
					DrawString(text.left, text.right, y, capacity, tc, AlignmentH::End);
					DrawString(text.left, text.right - GetStringBoundingBox(capacity).width - WidgetDimensions::scaled.hsep_wide, y, cs->name, cargo == current ? TextColour::DarkGreen : tc);
					tr.top += row;
				}
				break;
			}
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		const Vehicle *v = this->GetVehicle();
		if (v == nullptr) return;
		switch (widget) {
			case WID_MRF_BACK:
			case WID_MRF_CLOSE:
				this->Close();
				break;
			case WID_MRF_WHOLE:
			case WID_MRF_ONLY_THIS:
				this->only_this = widget == WID_MRF_ONLY_THIS;
				this->selected = INVALID_CARGO;
				this->BuildList();
				this->SetDirty();
				break;
			case WID_MRF_LIST: {
				if (!this->CanRefitNow()) break;
				auto it = this->vscroll->GetScrolledItemFromWidget(this->cargoes, pt.y, this, WID_MRF_LIST, WidgetDimensions::scaled.framerect.top, ScaleGUITrad(40));
				if (it == this->cargoes.end()) break;
				this->selected = *it;
				this->SetDirty();
				break;
			}
			case WID_MRF_REFIT:
				if (this->selected == INVALID_CARGO) break;
				if (Command<Commands::RefitVehicle>::Post(GetCmdRefitVehMsg(v), v->tile, v->index, this->selected, 0, false, this->only_this, this->GetNumVehicles())) {
					this->selected = INVALID_CARGO;
					this->SetDirty();
				}
				break;
		}
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(500), [this](auto) {
		if (Vehicle::GetIfValid(this->vehicle) == nullptr) {
			this->Close();
			return;
		}
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_refit_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MRF_BACK), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_BACK, STR_MOBILE_BACK_TOOLTIP),
		NWidget(WWT_PANEL, Colours::Grey, WID_MRF_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MRF_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MRF_SEL_SCOPE),
		NWidget(WWT_PANEL, Colours::Grey),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(4), SetPIP(0, 4, 0),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MRF_WHOLE), SetMinimalSize(60, 32), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_REFIT_WHOLE_TRAIN),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MRF_ONLY_THIS), SetMinimalSize(60, 32), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_REFIT_ONLY_THIS),
			EndContainer(),
		EndContainer(),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MRF_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MRF_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MRF_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_TEXT, Colours::Invalid, WID_MRF_COST), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetPadding(0, MOBILE_TEXT_INSET, 0, MOBILE_TEXT_INSET), SetTextStyle(TextColour::Black, FontSize::Normal), SetAlignment({AlignmentH::Start, AlignmentV::Middle}),
			NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MRF_REFIT), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_REFIT_REFIT),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_refit_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::VehicleRefit, WindowClass::None,
	{},
	_nested_mobile_refit_widgets
);

/**
 * Show the refit view over the window it was opened from, in the sheet slot.
 * @param v The vehicle (for a train: the wagon or engine tapped; only it is refitted unless the player picks the whole train).
 */
void ShowMobileRefitWindow(const Vehicle *v)
{
	CloseWindowByClass(WindowClass::VehicleRefit);
	bool only_this = v->type == VehicleType::Train && v->First()->Next() != nullptr;
	Window *w = new MobileRefitWindow(_mobile_refit_desc, v, only_this);
	MobileDockOverlayInSheet(w);
}

/* --- Train window --- */

/** The bar along the bottom while adding stops: what to do, and Done. */
struct MobileStopsBarWindow : Window {
	VehicleID vehicle; ///< The train getting stops.
	std::string message; ///< Error of the last tap, if any.

	MobileStopsBarWindow(WindowDesc &desc, VehicleID vehicle) : Window(desc), vehicle(vehicle)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget == WID_MSB_GAP_BOTTOM) size = {0, static_cast<uint>(GetMobileEdgeGaps().bottom)};
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MSB_STATUS) return;
		const Vehicle *v = Vehicle::GetIfValid(this->vehicle);
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(4), 0);
		int y = CentreBounds(r.top, r.bottom, GetCharacterHeight(FontSize::Normal));
		if (!this->message.empty()) {
			DrawString(tr.left, tr.right, y, GetString(STR_MOBILE_BUILD_STATUS_ERROR, this->message), TextColour::Red);
		} else if (v != nullptr) {
			DrawString(tr.left, tr.right, y, GetString(STR_MOBILE_ORDERS_TAP_STATION, v->GetNumManualOrders() + 1), TextColour::Black);
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_MSB_DONE) MobileStopAddingStops();
	}

	/**
	 * Show the result of the last tap.
	 * @param message Error, or empty.
	 */
	void SetMessage(std::string &&message)
	{
		this->message = std::move(message);
		this->SetDirty();
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_stops_bar_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_INSET, Colours::Grey, WID_MSB_STATUS), SetMinimalSize(120, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
			NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MSB_DONE), SetMinimalSize(70, 40), SetStringTip(STR_MOBILE_ORDERS_DONE, STR_MOBILE_ORDERS_DONE_TOOLTIP),
		EndContainer(),
		NWidget(WWT_EMPTY, Colours::Invalid, WID_MSB_GAP_BOTTOM), SetFill(1, 0), SetResize(1, 0),
	EndContainer(),
};

static WindowDesc _mobile_stops_bar_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileStopsBar, WindowClass::None,
	{WindowDefaultFlag::NoFocus},
	_nested_mobile_stops_bar_widgets
);

/** A train in the sheet slot: state and Start/Stop, its orders or details, and Show on map, Send to depot, Clone. */
/** A vehicle's state in a line (round 8 design, 3.1 and 3.2): what it does, and whether that is a problem. */
struct MobileVehicleStatus {
	std::string text; ///< "Heading to Lufield Valley", "Loading at ...", "Stopped in depot", ...
	bool moving = false; ///< It's on its way: its speed is worth showing.
	bool bad = false; ///< Stopped, broken down, lost, ...: drawn in the negative colour.
};

/**
 * The state of a vehicle, as the desktop vehicle window's status bar tells it, in the mobile layout's words.
 * @param v The vehicle (the front of a train).
 * @return The state.
 */
static MobileVehicleStatus GetMobileVehicleStatus(const Vehicle *v)
{
	if (v->vehstatus.Test(VehState::Crashed)) return {GetString(STR_MOBILE_VEHICLE_CRASHED), false, true};
	if (v->type != VehicleType::Aircraft && v->breakdown_ctr == 1) return {GetString(STR_MOBILE_VEHICLE_BROKEN_DOWN), false, true};
	if (v->vehstatus.Test(VehState::Stopped)) {
		if (v->IsStoppedInDepot()) return {GetString(STR_MOBILE_VEHICLE_STOPPED_IN_DEPOT), false, true};
		if (v->type == VehicleType::Train && Train::From(v)->gcache.cached_power == 0) return {GetString(STR_MOBILE_VEHICLE_NO_POWER), false, true};
		return {GetString(v->GetNumManualOrders() == 0 ? STR_MOBILE_TRAIN_STOPPED_NO_ORDERS : STR_MOBILE_TRAIN_STOPPED), false, true};
	}
	if (v->IsInDepot() && v->IsWaitingForUnbunching()) return {GetString(STR_MOBILE_VEHICLE_UNBUNCHING), false, false};
	if (v->type == VehicleType::Train && Train::From(v)->flags.Test(VehicleRailFlag::Stuck) && !v->current_order.IsType(OT_LOADING)) return {GetString(STR_MOBILE_VEHICLE_WAITING_PATH), false, true};
	if (v->type == VehicleType::Aircraft && Aircraft::From(v)->flags.Test(VehicleAirFlag::DestinationTooFar) && !v->current_order.IsType(OT_LOADING)) return {GetString(STR_MOBILE_VEHICLE_TOO_FAR), false, true};

	bool lost = v->vehicle_flags.Test(VehicleFlag::PathfinderLost);
	switch (v->current_order.GetType()) {
		case OT_GOTO_STATION:
			return {GetString(lost ? STR_MOBILE_VEHICLE_CANT_REACH : STR_MOBILE_TRAIN_HEADING_TO, v->current_order.GetDestination()), true, lost};
		case OT_GOTO_WAYPOINT:
			return {GetString(lost ? STR_MOBILE_VEHICLE_CANT_REACH_WAYPOINT : STR_MOBILE_VEHICLE_HEADING_TO_WAYPOINT, v->current_order.GetDestination()), true, lost};
		case OT_GOTO_DEPOT:
			return {GetString(lost ? STR_MOBILE_VEHICLE_CANT_REACH_DEPOT : STR_MOBILE_VEHICLE_HEADING_TO_DEPOT), true, lost};
		case OT_LOADING:
			return {GetString(STR_MOBILE_VEHICLE_LOADING_AT, v->last_station_visited), false, false};
		case OT_LEAVESTATION:
			if (v->type != VehicleType::Aircraft) return {GetString(STR_MOBILE_VEHICLE_LEAVING), true, false};
			[[fallthrough]];
		default:
			if (v->GetNumManualOrders() == 0) return {GetString(STR_MOBILE_VEHICLE_NO_ORDERS), true, false};
			return {GetString(STR_MOBILE_TRAIN_RUNNING), true, false};
	}
}

/**
 * A vehicle's state with its speed while it moves: "Heading to Lufield Valley · 58 km/h".
 * @param v The vehicle.
 * @param[out] bad Whether the state is a problem.
 * @return The line.
 */
static std::string GetMobileVehicleStatusLine(const Vehicle *v, bool &bad)
{
	MobileVehicleStatus status = GetMobileVehicleStatus(v);
	bad = status.bad;
	if (!status.moving) return status.text;
	return GetString(STR_MOBILE_VEHICLE_STATUS_SPEED, status.text, PackVelocity(v->GetDisplaySpeed(), v->type));
}

struct MobileTrainWindow : Window {
	bool details = true; ///< Showing the Overview tab (round 8 design, 3.2; the round 5 Details tab became part of it).
	bool engine_details = false; ///< Overview's "Engine details" page: the composition and a block per vehicle.
	bool cells_open = false; ///< Overview's Vehicles row shows the vehicle cells.
	bool card = false; ///< The short card a map tap opens in portrait (round 8 design, 3.4); the full page otherwise.
	int card_drag_y = -1; ///< Where a drag on the card started, to open the full page when it goes up.
	Scrollbar *overview_scroll = nullptr;
	bool timetable = false; ///< Showing the Timetable tab.
	VehicleOrderID timetable_order = 0; ///< Order whose travel or wait time is being typed.
	ModifyTimetableFlags timetable_mtf = MTF_WAIT_TIME; ///< Which time is being typed: travel or wait.
	bool querying_wait = false; ///< The text query is a timetable time, not a name.
	bool querying_start = false; ///< The text query is the start in seconds from now (timetables in seconds).

	/** Entries of the start date dropdown. */
	enum StartDateEntry : int { START_NOW, START_NEXT_MONTH, START_CHOOSE };
	VehicleID details_vehicle = VehicleID::Invalid(); ///< Vehicle whose details block the Details tab scrolls to.
	Scrollbar *timetable_scroll = nullptr;
	Scrollbar *details_scroll = nullptr;
	bool adding = false; ///< Adding stops: map taps on stations add orders.
	std::vector<StationID> chips; ///< Suggested stations while adding stops.
	size_t shown_chips = 0; ///< Number of suggestion rows the layout has room for.
	mutable std::vector<std::pair<Rect, VehicleID>> cells; ///< Vehicle cells of the details strip.
	VehicleID cell_vehicle = VehicleID::Invalid(); ///< Vehicle whose cell menu is open.
	Scrollbar *vscroll = nullptr;

	MobileTrainWindow(WindowDesc &desc, const Vehicle *v) : Window(desc)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MTR_ORDERS_SCROLL);
		this->timetable_scroll = this->GetScrollbar(WID_MTR_TIMETABLE_SCROLL);
		this->details_scroll = this->GetScrollbar(WID_MTR_DETAILS_SCROLL);
		this->overview_scroll = this->GetScrollbar(WID_MTR_OVERVIEW_SCROLL);
		this->FinishInitNested(v->index);
		this->owner = v->owner;
		this->UpdateState();
	}

	/** @return The vehicle (a train, road vehicle, ship or aircraft; round 5 design, 7.1). */
	const Vehicle *GetTrain() const { return Vehicle::GetIfValid(static_cast<VehicleID>(this->window_number)); }

	void Close(int data = 0) override
	{
		this->SetAdding(false);
		this->Window::Close(data);
	}

	/** Update the planes and buttons to the train's state. */
	void UpdateState()
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return;
		bool reinit = false;
		auto set_plane = [&](WidgetID widget, int plane) {
			NWidgetStacked *sel = this->GetWidget<NWidgetStacked>(widget);
			if (sel->shown_plane == plane) return;
			sel->SetDisplayedPlane(plane);
			reinit = true;
		};
		bool stopped = v->vehstatus.Test(VehState::Stopped);
		set_plane(WID_MTR_SEL_START, stopped ? 0 : 1);
		set_plane(WID_MTR_SEL_CONTENT, this->card ? 4 : (this->engine_details ? 3 : (this->details ? 1 : (this->timetable ? 2 : 0))));
		/* A footer per tab, pinned above the dock (round 8 design, 3.2): Orders, Timetable; Overview has none. */
		set_plane(WID_MTR_SEL_FOOTER, (this->card || this->details) ? SZSP_HORIZONTAL : (this->timetable ? 1 : 0));
		/* The card shows summaries instead of the tabs. */
		set_plane(WID_MTR_SEL_TABS, this->card ? SZSP_HORIZONTAL : 0);
		set_plane(WID_MTR_SEL_CHIPS, this->adding && !this->details && !this->timetable && !this->chips.empty() ? 0 : SZSP_HORIZONTAL);
		/* The suggestions panel is as tall as its rows. */
		if (this->shown_chips != this->chips.size()) {
			this->shown_chips = this->chips.size();
			reinit = true;
		}
		/* Start needs a route; disabled, it's grey rather than a dimmed green that reads as active. */
		bool can_start = v->GetNumManualOrders() >= 2 || !stopped;
		this->SetWidgetDisabledState(WID_MTR_START, !can_start);
		this->GetWidget<NWidgetCore>(WID_MTR_START)->colour = can_start ? Colours::Green : Colours::Grey;
		this->SetWidgetLoweredState(WID_MTR_FOLLOW, this->IsFollowed());
		this->SetWidgetLoweredState(WID_MTR_TAB_ORDERS, !this->details && !this->timetable);
		this->SetWidgetLoweredState(WID_MTR_TAB_DETAILS, this->details);
		this->SetWidgetLoweredState(WID_MTR_TAB_TIMETABLE, this->timetable);
		this->SetWidgetLoweredState(WID_MTR_AUTOFILL, v->vehicle_flags.Test(VehicleFlag::AutofillTimetable));
		this->timetable_scroll->SetCount(v->GetNumOrders());
		this->details_scroll->SetCount(this->GetDetailsHeight());
		this->details_scroll->SetStepSize(GetCharacterHeight(FontSize::Normal));
		this->overview_scroll->SetCount(this->GetOverviewHeight());
		this->overview_scroll->SetStepSize(GetCharacterHeight(FontSize::Normal));
		this->SetWidgetLoweredState(WID_MTR_ADD_STOPS, this->adding);
		this->vscroll->SetCount(v->GetNumOrders());
		if (reinit) {
			this->ReInit();
			RelocateMobileWindows();
		}
		this->SetDirty();
	}

	/**
	 * Can the vehicle stop at a station or waypoint? Ships also go to buoys.
	 * @param st The station or waypoint.
	 * @return \c true when it can be an order of the vehicle.
	 */
	bool CanStopAt(const BaseStation *st) const
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr || st == nullptr) return false;
		if (v->type == VehicleType::Ship && Waypoint::IsExpected(st) && st->facilities.Test(StationFacility::Dock)) return true;
		if (!Station::IsExpected(st) || st->owner != _local_company) return false;
		return CanVehicleUseStation(v, Station::From(st));
	}

	/** Suggested stations: the two most recently built stations the vehicle can use, then the one nearest the depot. */
	void UpdateChips()
	{
		this->chips.clear();
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return;
		std::vector<const Station *> own;
		for (const Station *st : Station::Iterate()) {
			if (this->CanStopAt(st)) own.push_back(st);
		}
		std::ranges::sort(own, [](const Station *a, const Station *b) { return a->build_date > b->build_date; });
		for (const Station *st : own) {
			if (this->chips.size() >= 2) break;
			this->chips.push_back(st->index);
		}
		const Station *nearest = nullptr;
		for (const Station *st : own) {
			if (std::ranges::find(this->chips, st->index) != this->chips.end()) continue;
			if (nearest == nullptr || DistanceManhattan(st->xy, v->tile) < DistanceManhattan(nearest->xy, v->tile)) nearest = st;
		}
		if (nearest != nullptr) this->chips.push_back(nearest->index);
	}

	/**
	 * Start or stop adding stops by tapping stations on the map.
	 * @param adding Whether to add stops.
	 */
	void SetAdding(bool adding)
	{
		if (this->adding == adding) return;
		this->adding = adding;
		if (adding) {
			this->details = false;
			this->engine_details = false;
			this->timetable = false;
			this->UpdateChips();
			SetObjectToPlaceWnd(SPR_CURSOR_MOUSE, PAL_NONE, HT_RECT, this);
			if (FindWindowById(WindowClass::MobileStopsBar, 0) == nullptr) new MobileStopsBarWindow(_mobile_stops_bar_desc, this->GetTrain()->index);
		} else {
			if (_thd.GetCallbackWnd() == this) ResetObjectToPlace();
			CloseWindowById(WindowClass::MobileStopsBar, 0);
		}
		this->UpdateState();
		RelocateMobileWindows();
	}

	void OnPlaceObjectAbort() override
	{
		this->adding = false;
		CloseWindowById(WindowClass::MobileStopsBar, 0);
		this->UpdateState();
		RelocateMobileWindows();
	}

	/**
	 * Add a station as the next stop.
	 * @param st The station.
	 */
	void AddStop(const BaseStation *st)
	{
		const Vehicle *v = this->GetTrain();
		MobileStopsBarWindow *bar = dynamic_cast<MobileStopsBarWindow *>(FindWindowById(WindowClass::MobileStopsBar, 0));
		if (v == nullptr || bar == nullptr) return;
		if (!this->CanStopAt(st)) {
			bar->SetMessage(GetString(STR_MOBILE_ORDERS_NOT_A_STATION));
			return;
		}
		/* The same station twice in a row is no route. */
		VehicleOrderID count = v->GetNumOrders();
		if (count > 0) {
			const Order *last = v->GetOrder(count - 1);
			if (last != nullptr && last->IsType(OT_GOTO_STATION) && last->GetDestination() == st->index) {
				bar->SetMessage(GetString(STR_MOBILE_ORDERS_ALREADY_PREVIOUS));
				return;
			}
		}
		Order order;
		if (Waypoint::IsExpected(st)) {
			order.MakeGoToWaypoint(st->index); // A buoy.
		} else {
			order.MakeGoToStation(st->index);
		}
		if (_settings_client.gui.new_nonstop && (v->type == VehicleType::Train || v->type == VehicleType::Road)) order.SetNonStopType(OrderNonStopFlag::NonStop);
		/* Where in the platform to stop is for trains only; other vehicles' orders must say "far end", as the desktop's do. */
		order.SetStopLocation(v->type == VehicleType::Train ? static_cast<OrderStopLocation>(_settings_client.gui.stop_location) : OrderStopLocation::FarEnd);
		bar->SetMessage({});
		Command<Commands::InsertOrder>::Post(STR_ERROR_CAN_T_INSERT_NEW_ORDER, v->tile, v->index, count, order);
		MarkTileDirtyByTile(st->xy);
	}

	void OnPlaceObject([[maybe_unused]] Point pt, TileIndex tile) override
	{
		this->AddStop(IsTileType(tile, TileType::Station) ? BaseStation::GetByTile(tile) : nullptr);
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->UpdateState();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		switch (widget) {
			case WID_MTR_ORDERS:
				fill.height = resize.height = 1;
				size.height = 2 * ScaleGUITrad(MOBILE_ORDER_ROW);
				break;
			case WID_MTR_STRIP:
				size.height = ScaleGUITrad(MOBILE_STRIP_HEIGHT);
				break;
			case WID_MTR_STATUS:
				/* The summary block: the vehicle's sprites, its state, speed and profits (round 8 design, 3.2). */
				size.height = std::max<uint>(size.height, ScaleGUITrad(78));
				break;
			case WID_MTR_OVERVIEW:
				fill.height = resize.height = 1;
				size.height = 2 * ScaleGUITrad(52);
				break;
			case WID_MTR_CARD:
				/* Three summary buttons (56) and the grabber. */
				size.height = ScaleGUITrad(4 + 56 + 20);
				break;
			case WID_MTR_CHIP_FIRST:
				size.height = static_cast<uint>(std::max<size_t>(1, this->chips.size())) * ScaleGUITrad(32);
				break;
			case WID_MTR_TITLE:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
				break;
			case WID_MTR_TIMETABLE:
				fill.height = resize.height = 1;
				size.height = 2 * ScaleGUITrad(MOBILE_TIMETABLE_ROW);
				break;
			case WID_MTR_DETAILS:
				fill.height = resize.height = 1;
				size.height = 3 * GetCharacterHeight(FontSize::Normal);
				break;
			case WID_MTR_SERVICE:
				size.height = std::max<uint>(size.height, ScaleGUITrad(40));
				break;
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetRowCapacity(this, WID_MTR_ORDERS, ScaleGUITrad(MOBILE_ORDER_ROW)));
		this->timetable_scroll->SetCapacity(GetRowCapacity(this, WID_MTR_TIMETABLE, ScaleGUITrad(MOBILE_TIMETABLE_ROW)));
		this->details_scroll->SetCapacityFromWidget(this, WID_MTR_DETAILS);
		this->overview_scroll->SetCapacityFromWidget(this, WID_MTR_OVERVIEW);
	}

	/** The card's summary buttons, in order. */
	enum CardButton : uint8_t { CARD_ORDERS, CARD_TIMETABLE, CARD_DETAILS, CARD_END };

	/**
	 * Where a summary button of the card is.
	 * @param r The card widget.
	 * @param button The button.
	 * @return Its rectangle.
	 */
	static Rect GetCardButton(const Rect &r, CardButton button)
	{
		Rect row = r.Shrink(ScaleGUITrad(4), ScaleGUITrad(4), ScaleGUITrad(4), 0).WithHeight(ScaleGUITrad(56));
		int gap = ScaleGUITrad(4);
		int w = (row.Width() - 2 * gap) / 3;
		int i = _current_text_dir == TD_RTL ? 2 - button : button;
		return row.WithX(row.left + i * (w + gap), row.left + i * (w + gap) + w - 1);
	}

	/**
	 * The timetable's state in a few words: not set, on time, or late / early.
	 * @param v The vehicle.
	 * @return The text.
	 */
	static std::string GetTimetableSummary(const Vehicle *v)
	{
		if (!v->vehicle_flags.Test(VehicleFlag::TimetableStarted)) return GetString(STR_MOBILE_CARD_TIMETABLE_NOT_SET);
		int days = v->lateness_counter / Ticks::DAY_TICKS;
		if (days > 0) return GetString(STR_MOBILE_CARD_TIMETABLE_LATE, days);
		if (days < 0) return GetString(STR_MOBILE_CARD_TIMETABLE_EARLY, -days);
		return GetString(STR_MOBILE_CARD_TIMETABLE_ON_TIME);
	}

	/**
	 * Draw the card: Orders "3 stops", Timetable "on time", Details "75 % · 0 yrs", then the grabber.
	 * @param r The card widget.
	 * @param v The vehicle.
	 */
	void DrawCard(const Rect &r, const Vehicle *v) const
	{
		int line = GetCharacterHeight(FontSize::Normal);
		for (int b = 0; b < CARD_END; b++) {
			Rect br = GetCardButton(r, static_cast<CardButton>(b));
			DrawFrameRect(br, Colours::Grey, {});
			StringID title;
			std::string value;
			switch (b) {
				case CARD_ORDERS: title = STR_MOBILE_TRAIN_TAB_ORDERS; value = GetString(STR_MOBILE_CARD_STOPS, v->GetNumManualOrders()); break;
				case CARD_TIMETABLE: title = STR_MOBILE_TRAIN_TAB_TIMETABLE; value = GetTimetableSummary(v); break;
				default: title = STR_MOBILE_CARD_DETAILS; value = GetString(STR_MOBILE_CARD_DETAILS_VALUE, ToPercent16(v->reliability), TimerGameCalendar::DateToYear(v->age)); break;
			}
			int y = CentreBounds(br.top, br.bottom, 2 * line);
			DrawString(br.left, br.right, y, title, TextColour::Black, AlignmentH::Centre);
			DrawString(br.left, br.right, y + line, value, ExtendedTextColour{TextColour::Grey, ExtendedTextColourFlag::NoShade}, AlignmentH::Centre);
		}
		/* The grabber: drag it up for the full page. */
		int gw = ScaleGUITrad(36);
		int gh = ScaleGUITrad(4);
		int gy = r.bottom - ScaleGUITrad(10);
		GfxFillRect(CentreBounds(r.left, r.right + 1, gw), gy, CentreBounds(r.left, r.right + 1, gw) + gw - 1, gy + gh - 1, GetColourGradient(Colours::Grey, Shade::Dark));
	}

	/**
	 * Leave the card for the full page, on a tab.
	 * @param button The summary button that was tapped; CARD_END for Overview.
	 */
	void OpenFullPage(CardButton button)
	{
		this->card = false;
		this->engine_details = false;
		this->details = button == CARD_DETAILS || button == CARD_END;
		this->timetable = button == CARD_TIMETABLE;
		SetMobileSheetFull(true);
		this->UpdateState();
		/* The card was resized as a short window: lay the page out again, then the sheet fits it to the full slot. */
		this->ReInit();
		RelocateMobileWindows();
	}

	/** @return Whether the main map follows this vehicle. */
	bool IsFollowed() const
	{
		const Window *main = GetMainWindow();
		return main != nullptr && main->viewport != nullptr && main->viewport->follow_vehicle == static_cast<VehicleID>(this->window_number);
	}

	/** The rows of Overview (round 8 design, 3.2). */
	enum OverviewRow : uint8_t { OV_VEHICLES, OV_CELLS, OV_SERVICE, OV_RELIABILITY, OV_AGE, OV_GROUP, OV_ENGINE };

	/**
	 * The rows of Overview with their heights, in order.
	 * @return The rows.
	 */
	std::vector<std::pair<OverviewRow, int>> GetOverviewRows() const
	{
		std::vector<std::pair<OverviewRow, int>> rows;
		rows.emplace_back(OV_VEHICLES, ScaleGUITrad(52));
		if (this->cells_open) rows.emplace_back(OV_CELLS, ScaleGUITrad(MOBILE_STRIP_HEIGHT + 8));
		rows.emplace_back(OV_SERVICE, ScaleGUITrad(52));
		rows.emplace_back(OV_RELIABILITY, ScaleGUITrad(48));
		rows.emplace_back(OV_AGE, ScaleGUITrad(48));
		rows.emplace_back(OV_GROUP, ScaleGUITrad(48));
		rows.emplace_back(OV_ENGINE, ScaleGUITrad(48));
		return rows;
	}

	/** @return Height of all of Overview's rows. */
	int GetOverviewHeight() const
	{
		int h = 0;
		for (const auto &[row, height] : this->GetOverviewRows()) h += height;
		return h;
	}

	/**
	 * The button at the end of an Overview row ([+ Add] of Vehicles).
	 * @param row The row.
	 * @return The button.
	 */
	static Rect GetOverviewButton(const Rect &row)
	{
		return row.WithWidth(ScaleGUITrad(76), _current_text_dir != TD_RTL).Shrink(0, ScaleGUITrad(8));
	}

	/**
	 * Draw an Overview row's two lines: what it is, then its detail.
	 * @param r The text area.
	 * @param title The first line.
	 * @param detail The second line.
	 */
	static void DrawOverviewText(const Rect &r, const std::string &title, const std::string &detail)
	{
		int line = GetCharacterHeight(FontSize::Normal);
		int y = CentreBounds(r.top, r.bottom, 2 * line);
		DrawString(r.left, r.right, y, title, TextColour::Black);
		DrawString(r.left, r.right, y + line, detail, ExtendedTextColour{TextColour::Grey, ExtendedTextColourFlag::NoShade});
	}

	/**
	 * Draw Overview: Vehicles, Service, Reliability, Age, Group, Engine details; one scroll area.
	 * @param r The widget.
	 * @param v The vehicle.
	 */
	void DrawOverview(const Rect &r, const Vehicle *v) const
	{
		bool rtl = _current_text_dir == TD_RTL;
		int line = GetCharacterHeight(FontSize::Normal);
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		int y = tr.top - this->overview_scroll->GetPosition();
		this->cells.clear();
		for (const auto &[row, height] : this->GetOverviewRows()) {
			Rect rr = tr.WithY(y, y + height - 1);
			y += height;
			if (rr.bottom < r.top || rr.top > r.bottom) continue;
			Rect text = rr;
			switch (row) {
				case OV_VEHICLES: {
					Rect add = GetOverviewButton(rr);
					bool can_add = v->type == VehicleType::Train && v->IsStoppedInDepot();
					DrawFrameRect(add, can_add ? Colours::Green : Colours::Grey, {});
					DrawString(add.left, add.right, CentreBounds(add.top, add.bottom, line), STR_MOBILE_OVERVIEW_ADD, can_add ? TextColour::White : TextColour::Grey, AlignmentH::Centre);
					text = rr.Indent(add.Width() + WidgetDimensions::scaled.hsep_wide, !rtl);
					DrawOverviewText(text, this->GetCompositionText(v), this->GetCapacityText(v));
					break;
				}
				case OV_CELLS:
					DrawVehicleStrip(v, rr.Shrink(0, ScaleGUITrad(4)), true, &this->cells);
					break;
				case OV_SERVICE: {
					Rect minus, plus;
					GetServiceButtons(rr, minus, plus);
					DrawFrameRect(minus, Colours::Grey, {});
					DrawFrameRect(plus, Colours::Grey, {});
					DrawString(minus.left, minus.right, CentreBounds(minus.top, minus.bottom, line), STR_MOBILE_MINUS, TextColour::Black, AlignmentH::Centre);
					DrawString(plus.left, plus.right, CentreBounds(plus.top, plus.bottom, line), STR_MOBILE_PLUS, TextColour::Black, AlignmentH::Centre);
					text = rr.Indent(2 * ScaleGUITrad(40) + ScaleGUITrad(8), !rtl);
					StringID str = v->ServiceIntervalIsPercent() ? STR_MOBILE_SERVICE_PERCENT : (TimerGameEconomy::UsingWallclockUnits() ? STR_MOBILE_SERVICE_MINUTES : STR_MOBILE_SERVICE_DAYS);
					int days = (TimerGameEconomy::date - v->date_of_last_service).base();
					DrawOverviewText(text, GetString(str, v->GetServiceInterval()), GetString(STR_MOBILE_OVERVIEW_LAST_SERVICE, std::max(0, days)));
					break;
				}
				case OV_RELIABILITY: {
					/* A bar in the go colour on the well colour. */
					Rect bar = rr.WithWidth(ScaleGUITrad(90), !rtl).WithY(CentreBounds(rr.top, rr.bottom, ScaleGUITrad(8)), CentreBounds(rr.top, rr.bottom, ScaleGUITrad(8)) + ScaleGUITrad(8) - 1);
					DrawFrameRect(bar, Colours::Grey, FrameFlag::Lowered);
					Rect fill = bar.Shrink(WidgetDimensions::scaled.bevel);
					int w = fill.Width() * ToPercent16(v->reliability) / 100;
					if (w > 0) GfxFillRect(fill.WithWidth(w, rtl), GetColourGradient(Colours::Green, Shade::Normal));
					text = rr.Indent(bar.Width() + WidgetDimensions::scaled.hsep_wide, !rtl);
					DrawOverviewText(text, GetString(STR_MOBILE_OVERVIEW_RELIABILITY, ToPercent16(v->reliability)), GetString(STR_MOBILE_OVERVIEW_BREAKDOWNS, v->breakdowns_since_last_service));
					break;
				}
				case OV_AGE:
					DrawOverviewText(text, GetString(STR_MOBILE_OVERVIEW_AGE, TimerGameCalendar::DateToYear(v->age), TimerGameCalendar::DateToYear(v->max_age)),
						GetString(STR_MOBILE_OVERVIEW_BUILT, v->build_year, v->value));
					break;
				case OV_GROUP:
				case OV_ENGINE: {
					Rect arrow = rr.WithWidth(ScaleGUITrad(24), !rtl);
					DrawString(arrow.left, arrow.right, CentreBounds(rr.top, rr.bottom, line), STR_JUST_RIGHT_ARROW, TextColour::Black, AlignmentH::Centre);
					text = rr.Indent(arrow.Width(), !rtl);
					if (row == OV_GROUP) {
						std::string group = v->group_id == DEFAULT_GROUP ? GetString(STR_GROUP_DEFAULT_TRAINS + to_underlying(v->type)) : GetString(STR_GROUP_NAME, v->group_id);
						DrawOverviewText(text, GetString(STR_MOBILE_OVERVIEW_GROUP), group);
					} else {
						DrawOverviewText(text, GetString(v->Next() != nullptr && v->type == VehicleType::Train ? STR_MOBILE_OVERVIEW_ENGINE_AND_WAGONS : STR_ENGINE_NAME, v->engine_type), this->GetEngineFiguresText(v));
					}
					break;
				}
			}
			if (row != OV_VEHICLES || !this->cells_open) DrawMobileRowLine(r.left, r.right, rr.bottom);
		}
	}

	/**
	 * "1 engine, 4 wagons" for a train; the model for other vehicles.
	 * @param v The vehicle.
	 * @return The text.
	 */
	std::string GetCompositionText(const Vehicle *v) const
	{
		if (v->type != VehicleType::Train) return GetString(STR_ENGINE_NAME, v->engine_type);
		uint engines = 0, wagons = 0;
		for (const Train *u = Train::From(v); u != nullptr; u = u->Next()) {
			if (u->IsArticulatedPart()) continue;
			if (u->IsEngine()) {
				engines++;
			} else {
				wagons++;
			}
		}
		return GetString(STR_MOBILE_OVERVIEW_COMPOSITION, engines, wagons);
	}

	/**
	 * What the vehicle carries: "80 tonnes of coal capacity · 0 tonnes loaded" for its main cargo.
	 * @param v The vehicle.
	 * @return The text.
	 */
	std::string GetCapacityText(const Vehicle *v) const
	{
		CargoArray capacity{}, loaded{};
		for (const Vehicle *u = v; u != nullptr; u = u->Next()) {
			if (!IsValidCargoType(u->cargo_type)) continue;
			capacity[u->cargo_type] += u->cargo_cap;
			loaded[u->cargo_type] += u->cargo.StoredCount();
		}
		CargoType main = INVALID_CARGO;
		for (CargoType c : EnumRange(NUM_CARGO)) {
			if (capacity[c] > 0 && (main == INVALID_CARGO || capacity[c] > capacity[main])) main = c;
		}
		if (main == INVALID_CARGO) return GetString(STR_MOBILE_OVERVIEW_NO_CARGO);
		return GetString(STR_MOBILE_OVERVIEW_CAPACITY, main, capacity[main], main, loaded[main]);
	}

	/**
	 * Max speed, power, weight and running cost of the vehicle (power and weight for trains).
	 * @param v The vehicle.
	 * @return The text.
	 */
	std::string GetEngineFiguresText(const Vehicle *v) const
	{
		if (v->type == VehicleType::Train) {
			const Train *t = Train::From(v);
			return GetString(STR_MOBILE_OVERVIEW_TRAIN_FIGURES, PackVelocity(t->GetDisplayMaxSpeed(), v->type), t->gcache.cached_power, t->gcache.cached_weight, v->GetDisplayRunningCost());
		}
		return GetString(STR_MOBILE_OVERVIEW_FIGURES, PackVelocity(v->GetDisplayMaxSpeed(), v->type), v->GetDisplayRunningCost());
	}

	/**
	 * A tap on Overview.
	 * @param pt Where, in window coordinates.
	 * @param v The vehicle.
	 */
	void OnOverviewClick(Point pt, const Vehicle *v)
	{
		const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MTR_OVERVIEW);
		Rect r = nwid->GetCurrentRect();
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		int y = tr.top - this->overview_scroll->GetPosition();
		for (const auto &[row, height] : this->GetOverviewRows()) {
			Rect rr = tr.WithY(y, y + height - 1);
			y += height;
			if (pt.y < rr.top || pt.y > rr.bottom) continue;
			switch (row) {
				case OV_VEHICLES:
					if (GetOverviewButton(rr).Contains(pt)) {
						if (v->type == VehicleType::Train && v->IsStoppedInDepot()) ShowMobileNewTrainWindow(v->tile, v->index);
						return;
					}
					/* A tap on the row shows or hides the vehicle cells (Sell, Refit, Details per vehicle). */
					this->cells_open = !this->cells_open;
					this->UpdateState();
					return;
				case OV_CELLS:
					this->cell_vehicle = FindVehicleCell(this->cells, pt);
					if (this->cell_vehicle != VehicleID::Invalid()) ShowVehicleCellMenu(this, WID_MTR_STRIP, this->cell_vehicle);
					return;
				case OV_SERVICE: {
					Rect minus, plus;
					GetServiceButtons(rr, minus, plus);
					int step = (!v->ServiceIntervalIsPercent() && TimerGameEconomy::UsingWallclockUnits()) ? 5 : 10;
					if (minus.Contains(pt)) {
						step = -step;
					} else if (!plus.Contains(pt)) {
						return;
					}
					uint16_t interval = GetServiceIntervalClamped(v->GetServiceInterval() + step, v->ServiceIntervalIsPercent());
					if (interval != v->GetServiceInterval()) Command<Commands::ChangeServiceInterval>::Post(STR_ERROR_CAN_T_CHANGE_SERVICING, v->index, interval, true, v->ServiceIntervalIsPercent());
					return;
				}
				case OV_GROUP:
					this->ShowGroupMenu();
					return;
				case OV_ENGINE:
					this->engine_details = true;
					this->UpdateState();
					return;
				default:
					return;
			}
		}
	}

	/** Open the group list: the groups to move the vehicle to, ✓ on its own, and New group. */
	void ShowGroupMenu()
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return;
		DropDownList list;
		list.push_back(MakeDropDownListStringItem(STR_GROUP_DEFAULT_TRAINS + to_underlying(v->type), DEFAULT_GROUP.base()));
		for (const Group *g : Group::Iterate()) {
			if (g->owner != _local_company || g->vehicle_type != v->type) continue;
			list.push_back(MakeDropDownListStringItem(GetString(STR_GROUP_NAME, g->index), g->index.base()));
		}
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_GROUP_NEW, NEW_GROUP.base()));
		ShowDropDownList(this, std::move(list), v->group_id.base(), WID_MTR_OVERVIEW);
	}

	/** Entries of the ⋯ menu (round 8 design, 3.2). */
	enum VehicleMenu : int { VM_SHOW_ON_MAP, VM_DEPOT, VM_SERVICE, VM_CLONE, VM_REFIT, VM_SELL, VM_CLEAR_TIMETABLE };

	/** Open the ⋯ menu: Show on map, Send to depot, Service at depot, Clone, Refit, Sell...; Clear timetable on that tab. */
	void ShowVehicleMenu()
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return;
		DropDownList list;
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_SHOW_ON_MAP, VM_SHOW_ON_MAP));
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_TRAIN_SEND_TO_DEPOT, VM_DEPOT, v->IsInDepot()));
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_VEHICLE_MENU_SERVICE, VM_SERVICE, v->IsInDepot()));
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_TRAIN_CLONE, VM_CLONE));
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_VEHICLE_MENU_REFIT, VM_REFIT));
		if (this->timetable) list.push_back(MakeDropDownListStringItem(STR_MOBILE_TIMETABLE_CLEAR, VM_CLEAR_TIMETABLE));
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_VEHICLE_MENU_SELL_VEHICLE, VM_SELL));
		ShowDropDownList(this, std::move(list), -1, WID_MTR_RENAME);
	}

	/**
	 * An entry of the ⋯ menu was chosen.
	 * @param index The entry.
	 */
	void OnVehicleMenu(int index)
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return;
		switch (index) {
			case VM_SHOW_ON_MAP: ScrollMainWindowTo(v->x_pos, v->y_pos, v->z_pos); break;
			case VM_DEPOT: Command<Commands::SendVehicleToDepot>::Post(GetCmdSendToDepotMsg(v), v->index, {}, {}); break;
			case VM_SERVICE: Command<Commands::SendVehicleToDepot>::Post(GetCmdSendToDepotMsg(v), v->index, DepotCommandFlag::Service, {}); break;
			case VM_CLONE:
				if (v->IsInDepot()) {
					Command<Commands::CloneVehicle>::Post(GetCmdBuildVehMsg(v), CcCloneVehicle, v->tile, v->index, false);
				} else {
					ShowErrorMessage(GetEncodedString(GetCmdBuildVehMsg(v)), GetEncodedString(STR_MOBILE_TRAIN_CLONE_IN_DEPOT), WarningLevel::Info);
				}
				break;
			case VM_REFIT: ShowVehicleRefitWindow(v, INVALID_VEH_ORDER_ID, this, false); break;
			case VM_CLEAR_TIMETABLE: this->OnClick({}, WID_MTR_CLEAR_TIMETABLE, 1); break;
			case VM_SELL:
				if (!v->IsStoppedInDepot()) {
					ShowErrorMessage(GetEncodedString(GetCmdSellVehMsg(v)), GetEncodedString(STR_MOBILE_VEHICLE_SELL_IN_DEPOT), WarningLevel::Info);
					break;
				}
				_mobile_train_sell = v->index;
				ShowQuery(GetEncodedString(STR_MOBILE_VEHICLE_SELL_TITLE), GetEncodedString(STR_MOBILE_VEHICLE_SELL_TEXT, v->index), this, [](Window *, bool confirmed) {
					if (!confirmed) return;
					if (const Vehicle *sold = Vehicle::GetIfValid(_mobile_train_sell); sold != nullptr) {
						Command<Commands::SellVehicle>::Post(GetCmdSellVehMsg(sold), sold->tile, sold->index, true, false, ClientID::Invalid);
					}
				}, false, STR_MOBILE_VEHICLE_SELL_VERB, true);
				break;
		}
	}

	/**
	 * The - and + buttons of the service interval row.
	 * @param r The row, inset.
	 * @param[out] minus The - button.
	 * @param[out] plus The + button.
	 */
	static void GetServiceButtons(const Rect &r, Rect &minus, Rect &plus)
	{
		bool rtl = _current_text_dir == TD_RTL;
		int bw = ScaleGUITrad(40);
		plus = r.WithWidth(bw, !rtl).Shrink(0, ScaleGUITrad(4));
		minus = r.Indent(bw + ScaleGUITrad(4), !rtl).WithWidth(bw, !rtl).Shrink(0, ScaleGUITrad(4));
	}

	/**
	 * The lines of the details: a block per vehicle (engines and wagons of a train, without articulated parts).
	 * @param[out] block_of Index of the first line of each vehicle's block.
	 * @return The lines.
	 */
	std::vector<std::string> GetDetailsLines(std::vector<std::pair<VehicleID, size_t>> *block_of = nullptr) const
	{
		std::vector<std::string> lines;
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return lines;
		lines.push_back(GetVehicleSummary(v));
		lines.push_back(GetString(STR_MOBILE_TRAIN_DETAILS_PROFIT, v->GetDisplayProfitThisYear(), v->GetDisplayProfitLastYear()));
		lines.push_back(GetString(STR_MOBILE_TRAIN_DETAILS_RUNNING_COST, v->GetDisplayRunningCost()));
		for (const Vehicle *u = v; u != nullptr; u = u->Next()) {
			if (u->IsArticulatedPart()) continue;
			if (block_of != nullptr) block_of->emplace_back(u->index, lines.size());
			lines.emplace_back();
			lines.push_back(GetString(STR_ENGINE_NAME, u->engine_type));
			CargoArray capacity{};
			for (const Vehicle *part = u; part != nullptr && (part == u || part->IsArticulatedPart()); part = part->Next()) {
				if (IsValidCargoType(part->cargo_type)) capacity[part->cargo_type] += part->cargo_cap;
			}
			for (CargoType c : EnumRange(NUM_CARGO)) {
				if (capacity[c] > 0) lines.push_back(GetString(STR_MOBILE_DETAILS_CAPACITY, c, capacity[c]));
			}
			if (u->GetEngine()->GetPower() > 0 || u == v) lines.push_back(GetString(STR_MOBILE_DETAILS_SPEED, PackVelocity(u->GetEngine()->GetDisplayMaxSpeed(), u->type)));
			lines.push_back(GetString(STR_MOBILE_DETAILS_RELIABILITY, ToPercent16(u->reliability), u->breakdowns_since_last_service));
			lines.push_back(GetString(STR_MOBILE_DETAILS_AGE, TimerGameCalendar::DateToYear(u->age), TimerGameCalendar::DateToYear(u->max_age), u->build_year));
		}
		return lines;
	}

	/** @return Height of all the details lines. */
	int GetDetailsHeight() const
	{
		return static_cast<int>(this->GetDetailsLines().size()) * GetCharacterHeight(FontSize::Normal);
	}

	/** Scroll the details to the block of #details_vehicle. */
	void ScrollToDetails()
	{
		std::vector<std::pair<VehicleID, size_t>> blocks;
		this->GetDetailsLines(&blocks);
		for (const auto &[id, line] : blocks) {
			if (id == this->details_vehicle) this->details_scroll->SetPosition(static_cast<int>(line) * GetCharacterHeight(FontSize::Normal));
		}
		this->SetWidgetDirty(WID_MTR_DETAILS);
	}


	/**
	 * Text of an order's flags line: non-stop and loading.
	 * @param o The order.
	 * @return The text.
	 */
	/**
	 * Where an order goes, as its row names it.
	 * @param o The order.
	 * @return The station, waypoint, "Depot", ...
	 */
	static std::string GetOrderName(const Order &o)
	{
		switch (o.GetType()) {
			case OT_GOTO_STATION: return GetString(STR_STATION_NAME, o.GetDestination());
			case OT_GOTO_WAYPOINT: return GetString(STR_WAYPOINT_NAME, o.GetDestination());
			case OT_GOTO_DEPOT: return GetString(STR_MOBILE_ORDERS_DEPOT);
			case OT_CONDITIONAL: return GetString(STR_MOBILE_ORDERS_CONDITIONAL);
			default: return GetString(STR_MOBILE_ORDERS_OTHER);
		}
	}

	std::string GetMobileDropDownTitleForLists(WidgetID widget) const
	{
		if (widget == WID_MTR_ORDERS) {
			const Vehicle *v = this->GetTrain();
			const Order *o = v == nullptr ? nullptr : v->GetOrder(this->menu_order);
			return o == nullptr ? std::string{} : GetOrderName(*o);
		}
		return GetVehicleCellMenuTitle(this->cell_vehicle);
	}

	static std::string GetOrderFlagsText(const Order &o)
	{
		std::string text = GetString(o.GetNonStopType().Test(OrderNonStopFlag::NonStop) ? STR_MOBILE_ORDERS_NON_STOP : STR_MOBILE_ORDERS_STOPS_EVERYWHERE);
		StringID load = STR_NULL;
		switch (o.GetLoadType()) {
			case OrderLoadType::FullLoad: load = STR_MOBILE_ORDERS_LOAD_FULL_ALL; break;
			case OrderLoadType::FullLoadAny: load = STR_MOBILE_ORDERS_LOAD_FULL_ANY; break;
			case OrderLoadType::NoLoad: load = STR_MOBILE_ORDERS_LOAD_NONE; break;
			default: load = STR_MOBILE_ORDERS_LOAD_NORMAL; break;
		}
		text += GetString(STR_MOBILE_ORDERS_SEPARATOR) + GetString(load);
		switch (o.GetUnloadType()) {
			case OrderUnloadType::Unload: text += GetString(STR_MOBILE_ORDERS_SEPARATOR) + GetString(STR_MOBILE_ORDERS_UNLOAD_ALL); break;
			case OrderUnloadType::Transfer: text += GetString(STR_MOBILE_ORDERS_SEPARATOR) + GetString(STR_MOBILE_ORDERS_TRANSFER); break;
			case OrderUnloadType::NoUnload: text += GetString(STR_MOBILE_ORDERS_SEPARATOR) + GetString(STR_MOBILE_ORDERS_NO_UNLOAD); break;
			default: break;
		}
		return text;
	}

	/**
	 * The ⋯ button of an order row.
	 * @param row The row.
	 * @return The button.
	 */
	static Rect GetOrderMenuButton(const Rect &row)
	{
		return row.WithWidth(ScaleGUITrad(40), _current_text_dir != TD_RTL);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return;
		bool rtl = _current_text_dir == TD_RTL;
		int line = GetCharacterHeight(FontSize::Normal);

		/* Suggested stations: full-width rows of 32, "+ <station>". */
		if (widget == WID_MTR_CHIP_FIRST) {
			Rect tr = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
			int row = ScaleGUITrad(32);
			for (StationID st : this->chips) {
				Rect rr = tr.WithHeight(row);
				DrawString(rr.left, rr.right, CentreBounds(rr.top, rr.bottom, line), GetString(STR_MOBILE_ORDERS_CHIP, st), TextColour::Black);
				DrawMobileRowLine(r.left, r.right, rr.bottom);
				tr.top += row;
			}
			return;
		}

		switch (widget) {
			case WID_MTR_TITLE: {
				/* The name with the rename icon: a tap renames (round 8 design, 3.2). */
				int size = GetCharacterHeight(FontSize::Normal);
				Rect icon = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0).WithWidth(size, !rtl);
				ExtendedTextColour tc = MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Grey);
				PixelColour colour = IsMobileSkinned() ? PixelColour{static_cast<uint8_t>(to_underlying(tc.colour))} : GetColourGradient(Colours::Grey, Shade::Darkest);
				if (!DrawMobileIcon("rename", icon.left, CentreBounds(r.top, r.bottom + 1, size), size, colour) && SpriteExists(SPR_RENAME)) {
					Dimension d = GetSpriteSize(SPR_RENAME);
					DrawSprite(SPR_RENAME, PAL_NONE, icon.left, CentreBounds(r.top, r.bottom, d.height));
				}
				DrawMobileTitle(r.Indent(size + ScaleGUITrad(MOBILE_TEXT_INSET), !rtl), GetString(STR_MOBILE_TRAIN_NAME, v->index));
				break;
			}

			case WID_MTR_OVERVIEW:
				this->DrawOverview(r, v);
				break;

			case WID_MTR_CARD:
				this->DrawCard(r, v);
				break;

			case WID_MTR_STATUS: {
				/* The summary block (round 8 design, 3.2): the vehicle's sprites, its state, then speed and profits. */
				Rect tr = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), ScaleGUITrad(4));
				int strip = ScaleGUITrad(26);
				DrawVehicleStrip(v, tr.WithHeight(strip), false, nullptr);
				int y = tr.top + strip + ScaleGUITrad(4);
				bool bad;
				MobileVehicleStatus status = GetMobileVehicleStatus(v);
				bad = status.bad;
				std::string state = status.text;
				if (v->vehstatus.Test(VehState::Stopped) && v->GetNumManualOrders() < 2) {
					uint orders = v->GetNumManualOrders();
					state = orders == 0 ? GetString(STR_MOBILE_TRAIN_ADD_TWO_STOPS) : GetString(STR_MOBILE_TRAIN_ADD_ONE_STOP);
				}
				DrawString(tr.left, tr.right, y, state, bad ? MobileSkinTextColour(MobileSkinText::Negative, TextColour::Red) : ExtendedTextColour{TextColour::Black});
				DrawString(tr.left, tr.right, y + line, GetString(STR_MOBILE_PAGE_FIGURES, PackVelocity(v->GetDisplaySpeed(), v->type), v->GetDisplayProfitThisYear(), v->GetDisplayProfitLastYear()), ExtendedTextColour{TextColour::Grey, ExtendedTextColourFlag::NoShade});
				break;
			}

			case WID_MTR_ORDERS:
				this->DrawOrders(r, v);
				break;

			case WID_MTR_STRIP:
				DrawVehicleStrip(v, r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0), true, &this->cells);
				break;

			case WID_MTR_DETAILS: {
				/* The summary, then a block per vehicle; scrolled by pixel. */
				Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
				int y = tr.top - this->details_scroll->GetPosition();
				std::vector<std::pair<VehicleID, size_t>> blocks;
				std::vector<std::string> lines = this->GetDetailsLines(&blocks);
				for (size_t i = 0; i < lines.size(); i++) {
					if (y >= r.top && y + line <= r.bottom) {
						bool heading = std::ranges::any_of(blocks, [i](const auto &b) { return b.second + 1 == i; });
						DrawString(tr.left, tr.right, y, lines[i], heading ? TextColour::DarkGreen : TextColour::Black);
					}
					y += line;
				}
				break;
			}

			case WID_MTR_SERVICE: {
				Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
				Rect minus, plus;
				GetServiceButtons(tr, minus, plus);
				DrawFrameRect(minus, Colours::Grey, {});
				DrawFrameRect(plus, Colours::Grey, {});
				DrawString(minus.left, minus.right, CentreBounds(minus.top, minus.bottom, line), STR_MOBILE_MINUS, TextColour::Black, AlignmentH::Centre);
				DrawString(plus.left, plus.right, CentreBounds(plus.top, plus.bottom, line), STR_MOBILE_PLUS, TextColour::Black, AlignmentH::Centre);
				StringID str = v->ServiceIntervalIsPercent() ? STR_MOBILE_SERVICE_PERCENT : (TimerGameEconomy::UsingWallclockUnits() ? STR_MOBILE_SERVICE_MINUTES : STR_MOBILE_SERVICE_DAYS);
				Rect text = tr.Indent(2 * ScaleGUITrad(40) + ScaleGUITrad(8), !rtl);
				DrawString(text.left, text.right, CentreBounds(r.top, r.bottom, line), GetString(str, v->GetServiceInterval()), TextColour::Black);
				break;
			}

			case WID_MTR_TIMETABLE: {
				Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
				if (v->GetNumOrders() == 0) {
					DrawString(tr, STR_MOBILE_ORDERS_EMPTY, TextColour::Black);
					break;
				}
				int row = ScaleGUITrad(MOBILE_TIMETABLE_ROW);
				int pos = this->timetable_scroll->GetPosition();
				int index = 0;
				for (const Order &o : v->Orders()) {
					if (index++ < pos) continue;
					if (tr.top + row - 1 > tr.bottom) break;
					/* The stop's name on top (h 24), then the travel and wait chips side by side (round 7 design, 1.2). */
					Rect rr = tr.WithHeight(row);
					Rect name = rr.WithHeight(ScaleGUITrad(24));
					DrawString(name.left, name.right, CentreBounds(name.top, name.bottom, line), GetOrderName(o), TextColour::Black);
					Rect chips = rr.Shrink(0, ScaleGUITrad(24), 0, 0).WithHeight(ScaleGUITrad(MOBILE_TIMETABLE_CHIP));
					if (o.IsType(OT_CONDITIONAL) || o.IsType(OT_IMPLICIT)) {
						DrawString(chips.left, chips.right, CentreBounds(chips.top, chips.bottom, line), STR_MOBILE_TIMETABLE_NONE, TextColour::Grey);
					} else {
						/* Travel in the left chip, wait in the right one: a tap on either sets that time. */
						auto [travel_str, travel] = GetTimetableParameters(o.GetTimetabledTravel());
						auto [wait_str, wait] = GetTimetableParameters(o.GetTimetabledWait());
						std::string travel_text = o.IsTravelTimetabled() ? GetString(STR_MOBILE_TIMETABLE_CHIP_TRAVEL, travel_str, travel) : GetString(STR_MOBILE_TIMETABLE_CHIP_TRAVEL_UNSET);
						std::string wait_text = o.IsWaitTimetabled() ? GetString(STR_MOBILE_TIMETABLE_CHIP_WAIT, wait_str, wait) : GetString(STR_MOBILE_TIMETABLE_CHIP_WAIT_UNSET);
						bool rtl = _current_text_dir == TD_RTL;
						int gap = ScaleGUITrad(8);
						int half_width = (chips.Width() - gap) / 2;
						DrawTimetableChip(chips.WithWidth(half_width, rtl), travel_text);
						DrawTimetableChip(chips.WithWidth(half_width, !rtl), wait_text);
					}
					DrawMobileRowLine(r.left, r.right, rr.bottom);
					tr.top += row;
				}
				break;
			}
		}
	}

	/**
	 * Draw a timetable chip: an inset with the time and a pencil at its end.
	 * @param r The chip.
	 * @param text The time, e.g. "Travel 12 days".
	 */
	static void DrawTimetableChip(const Rect &r, const std::string &text)
	{
		DrawFrameRect(r, Colours::Grey, FrameFlag::Lowered);
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		bool rtl = _current_text_dir == TD_RTL;
		/* The pencil says it can be changed; incomplete base sets lack the sprite, then the chip shows the time only. */
		if (SpriteExists(SPR_RENAME)) {
			Dimension d = GetSpriteSize(SPR_RENAME);
			Rect icon = tr.WithWidth(d.width, !rtl);
			DrawSprite(SPR_RENAME, PAL_NONE, icon.left, CentreBounds(tr.top, tr.bottom, d.height));
			tr = tr.Indent(d.width + ScaleGUITrad(4), !rtl);
		}
		DrawString(tr.left, tr.right, CentreBounds(tr.top, tr.bottom, GetCharacterHeight(FontSize::Normal)), text, TextColour::Black);
	}

	/**
	 * Open the ⋯ menu of an order: the touch dropdown with its options.
	 * @param index The order.
	 */
	void ShowOrderMenu(VehicleOrderID index)
	{
		const Vehicle *v = this->GetTrain();
		const Order *o = v == nullptr ? nullptr : v->GetOrder(index);
		if (o == nullptr) return;
		this->menu_order = index;
		DropDownList list;
		if (o->IsType(OT_GOTO_STATION)) {
			bool non_stop = o->GetNonStopType().Test(OrderNonStopFlag::NonStop);
			list.push_back(MakeDropDownListStringItem(non_stop ? STR_MOBILE_ORDERS_MENU_STOP_EVERYWHERE : STR_MOBILE_ORDERS_MENU_NON_STOP, 0));
			list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_LOAD_NORMAL, 1, o->GetLoadType() == OrderLoadType::LoadIfPossible));
			list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_LOAD_FULL_ANY, 2, o->GetLoadType() == OrderLoadType::FullLoadAny));
			list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_LOAD_FULL_ALL, 3, o->GetLoadType() == OrderLoadType::FullLoad));
			list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_LOAD_NONE, 4, o->GetLoadType() == OrderLoadType::NoLoad));
			list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_UNLOAD_NORMAL, 5, o->GetUnloadType() == OrderUnloadType::UnloadIfPossible));
			list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_UNLOAD_ALL, 6, o->GetUnloadType() == OrderUnloadType::Unload));
			list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_TRANSFER, 7, o->GetUnloadType() == OrderUnloadType::Transfer));
			list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_NO_UNLOAD, 8, o->GetUnloadType() == OrderUnloadType::NoUnload));
		}
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_SKIP, 9));
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_ORDERS_MENU_DELETE, 10));
		ShowDropDownList(this, std::move(list), -1, WID_MTR_ORDERS);
	}

	/**
	 * Draw one order row (round 8 design, 3.3): grip · number badge · name over its options · ⋯; the current order
	 * has a bar at its start and a NOW chip.
	 * @param rr The row.
	 * @param o The order.
	 * @param index Its position.
	 * @param current Whether the vehicle is on its way there.
	 */
	void DrawOrderRow(const Rect &rr, const Order &o, int index, bool current) const
	{
		bool rtl = _current_text_dir == TD_RTL;
		int line = GetCharacterHeight(FontSize::Normal);
		int small = GetCharacterHeight(FontSize::Small);
		PixelColour secondary = IsMobileSkinned() ? PixelColour{static_cast<uint8_t>(to_underlying(MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Grey).colour))} : GetColourGradient(Colours::Grey, Shade::Darkest);
		if (current) GfxFillRect(rr.WithWidth(ScaleGUITrad(4), rtl), MobileSkinSelectColour(GetColourGradient(Colours::Grey, Shade::Darkest)));

		/* Grip: drags the order at once. */
		Rect grip = rr.WithWidth(ScaleGUITrad(MOBILE_ORDER_GRIP), rtl);
		int gs = ScaleGUITrad(14);
		if (!DrawMobileIconCentred("grip", grip, gs, secondary)) {
			for (int k = -1; k <= 1; k++) GfxFillRect(grip.left + ScaleGUITrad(8), CentreBounds(rr.top, rr.bottom, 0) + k * ScaleGUITrad(4), grip.right - ScaleGUITrad(8), CentreBounds(rr.top, rr.bottom, 0) + k * ScaleGUITrad(4) + ScaleGUITrad(1), secondary);
		}

		/* Number badge: a round 18 with the order's number. */
		int bs = ScaleGUITrad(18);
		Rect badge = rr.Indent(grip.Width(), rtl).WithWidth(bs, rtl);
		badge = badge.WithY(CentreBounds(rr.top, rr.bottom, bs), CentreBounds(rr.top, rr.bottom, bs) + bs - 1);
		int radius = bs / 2;
		for (int y = 0; y < bs; y++) {
			double dy = radius - y - 0.5;
			int half = static_cast<int>(std::lround(std::sqrt(std::max(0.0, radius * radius - dy * dy))));
			GfxFillRect(badge.left + radius - half, badge.top + y, badge.left + radius + half - 1, badge.top + y, secondary);
		}
		DrawString(badge.left, badge.right, CentreBounds(badge.top, badge.bottom, small), GetString(STR_JUST_INT, index + 1), TextColour::White, AlignmentH::Centre, false, FontSize::Small);

		Rect menu = GetOrderMenuButton(rr);
		DrawString(menu.left, menu.right, CentreBounds(rr.top, rr.bottom, line), STR_MOBILE_ORDERS_MENU, TextColour::Black, AlignmentH::Centre);
		Rect text = rr.Indent(grip.Width() + bs + ScaleGUITrad(8), rtl).Indent(menu.Width(), !rtl);
		int y = CentreBounds(rr.top, rr.bottom, 2 * line);
		std::string name = GetOrderName(o);
		DrawString(text.left, text.right, y, name, TextColour::Black);
		if (current) {
			/* The NOW chip after the name. */
			int name_width = std::min(GetStringBoundingBox(name).width, static_cast<uint>(text.Width()));
			std::string now = GetString(STR_MOBILE_ORDERS_NOW);
			int cw = GetStringBoundingBox(now, FontSize::Small).width + ScaleGUITrad(8);
			int cx = rtl ? text.right - name_width - ScaleGUITrad(6) - cw : text.left + name_width + ScaleGUITrad(6);
			Rect chip{cx, y + (line - small) / 2 - ScaleGUITrad(1), cx + cw - 1, y + (line - small) / 2 + small};
			if (chip.right <= text.right && chip.left >= text.left) {
				GfxFillRect(chip, MobileSkinSelectColour(GetColourGradient(Colours::Grey, Shade::Darkest)));
				DrawString(chip.left, chip.right, chip.top + ScaleGUITrad(1), now, TextColour::White, AlignmentH::Centre, false, FontSize::Small);
			}
		}
		if (o.IsType(OT_GOTO_STATION)) DrawString(text.left, text.right, y + line, GetOrderFlagsText(o), ExtendedTextColour{TextColour::Grey, ExtendedTextColourFlag::NoShade});
	}

	/**
	 * Draw the order list. While an order is dragged, the others move aside around an empty slot where it would land,
	 * and the order follows the finger on top, with a shadow (round 8 design, 3.3).
	 * @param r The list widget.
	 * @param v The vehicle.
	 */
	void DrawOrders(const Rect &r, const Vehicle *v) const
	{
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect);
		if (v->GetNumOrders() == 0) {
			DrawString(tr.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0), STR_MOBILE_ORDERS_EMPTY, TextColour::Black);
			return;
		}
		int row = ScaleGUITrad(MOBILE_ORDER_ROW);
		int pos = this->vscroll->GetPosition();
		int count = v->GetNumOrders();
		bool dragging = this->drag_order >= 0 && this->drag_target >= 0;

		/* The order shown in each slot: without the dragged one, with a gap at the target. */
		std::vector<int> slots;
		for (int i = 0; i < count; i++) {
			if (dragging && i == this->drag_order) continue;
			slots.push_back(i);
		}
		if (dragging) slots.insert(slots.begin() + std::min<int>(this->drag_target, static_cast<int>(slots.size())), -1);

		std::vector<const Order *> orders;
		for (const Order &o : v->Orders()) orders.push_back(&o);

		for (int slot = pos; slot < static_cast<int>(slots.size()); slot++) {
			Rect rr = tr.WithHeight(row).Translate(0, (slot - pos) * row);
			if (rr.top > r.bottom) break;
			int index = slots[slot];
			if (index < 0) {
				/* Where the order will land: an empty slot with an inset outline. */
				DrawFrameRect(rr.Shrink(ScaleGUITrad(4)), Colours::Grey, {FrameFlag::Lowered, FrameFlag::BorderOnly});
				continue;
			}
			bool current = index == v->cur_implicit_order_index || index == v->cur_real_order_index;
			this->DrawOrderRow(rr, *orders[index], index, current);
			DrawMobileRowLine(r.left, r.right, rr.bottom);
		}

		if (dragging) {
			/* The lifted order under the finger, on top, with a darker 2 px edge for a shadow. */
			int top = Clamp(this->drag_y - this->drag_grab, r.top - row / 2, r.bottom - row / 2);
			Rect lifted{tr.left, top, tr.right, top + row - 1};
			int edge = ScaleGUITrad(2);
			GfxFillRect(lifted.Translate(edge, edge), GetColourGradient(Colours::Grey, Shade::Darkest));
			DrawFrameRect(lifted, Colours::Grey, {});
			bool current = this->drag_order == v->cur_implicit_order_index || this->drag_order == v->cur_real_order_index;
			this->DrawOrderRow(lifted, *orders[this->drag_order], this->drag_order, current);
		}
	}

	VehicleOrderID menu_order = 0; ///< Order whose ⋯ menu is open.
	int drag_order = -1; ///< Order being moved by a long-press drag; -1 for none.
	int drag_target = -1; ///< Where it would go.
	int drag_y = 0; ///< The finger's height in the window while dragging.
	int drag_grab = 0; ///< Where the finger held the row, from the row's top: the row stays under the finger there.
	std::chrono::steady_clock::time_point drag_scrolled{}; ///< Last auto-scroll step while dragging near an edge.

	/**
	 * The order row at a point of the window.
	 * @param y Window y.
	 * @return The order index, clamped to the list; -1 when there are no orders.
	 */
	int GetOrderRowAt(int y) const
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr || v->GetNumOrders() == 0) return -1;
		int row = (y - this->GetWidget<NWidgetBase>(WID_MTR_ORDERS)->pos_y - WidgetDimensions::scaled.framerect.top) / ScaleGUITrad(MOBILE_ORDER_ROW);
		return Clamp(this->vscroll->GetPosition() + row, 0, v->GetNumOrders() - 1);
	}

	/**
	 * Pick up an order to move it.
	 * @param pt Where the finger is, in the window.
	 * @return \c true when an order was picked up.
	 */
	bool PickUpOrder(Point pt)
	{
		if (this->details || this->timetable || this->engine_details) return false;
		this->drag_order = this->drag_target = this->GetOrderRowAt(pt.y);
		if (this->drag_order < 0) return false;
		const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MTR_ORDERS);
		int row_top = nwid->pos_y + WidgetDimensions::scaled.framerect.top + (this->drag_order - this->vscroll->GetPosition()) * ScaleGUITrad(MOBILE_ORDER_ROW);
		this->drag_grab = pt.y - row_top;
		this->drag_y = pt.y;
		this->SetWidgetDirty(WID_MTR_ORDERS);
		return true;
	}

	bool OnLongPress(Point pt, WidgetID widget) override
	{
		/* Long press an order anywhere on its row to pick it up (round 8 design, 3.3). */
		if (widget != WID_MTR_ORDERS) return false;
		return this->PickUpOrder(pt);
	}

	bool OnDragStart(Point pt, WidgetID widget) override
	{
		/* Dragging the card up opens the full page (round 8 design, 3.4). */
		if (widget == WID_MTR_CARD && this->card) {
			this->card_drag_y = pt.y;
			return true;
		}
		/* From the grip, a drag moves the order at once. */
		if (widget != WID_MTR_ORDERS) return false;
		const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MTR_ORDERS);
		bool rtl = _current_text_dir == TD_RTL;
		int grip = ScaleGUITrad(MOBILE_ORDER_GRIP) + WidgetDimensions::scaled.framerect.left;
		bool on_grip = rtl ? pt.x >= nwid->pos_x + static_cast<int>(nwid->current_x) - grip : pt.x < nwid->pos_x + grip;
		return on_grip && this->PickUpOrder(pt);
	}

	/** While an order is dragged within 32 of the list's top or bottom, scroll the list a row at a time. */
	void AutoScrollOrders()
	{
		if (this->drag_order < 0) return;
		auto now = std::chrono::steady_clock::now();
		if (now - this->drag_scrolled < std::chrono::milliseconds(180)) return;
		const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MTR_ORDERS);
		int edge = ScaleGUITrad(32);
		int step = 0;
		if (this->drag_y < nwid->pos_y + edge) step = -1;
		if (this->drag_y > nwid->pos_y + static_cast<int>(nwid->current_y) - edge) step = 1;
		if (step == 0 || !this->vscroll->UpdatePosition(step)) return;
		this->drag_scrolled = now;
		this->drag_target = this->GetOrderRowAt(this->drag_y);
		this->SetWidgetDirty(WID_MTR_ORDERS);
	}

	void OnLongPressMove(Point pt) override
	{
		if (this->card_drag_y >= 0) {
			if (this->card_drag_y - pt.y > ScaleGUITrad(24)) {
				this->card_drag_y = -1;
				this->OpenFullPage(CARD_END);
			}
			return;
		}
		this->drag_y = pt.y;
		int target = this->GetOrderRowAt(pt.y);
		if (target != this->drag_target) this->drag_target = target;
		this->AutoScrollOrders();
		this->SetWidgetDirty(WID_MTR_ORDERS);
	}

	void OnLongPressEnd(Point pt, bool cancelled) override
	{
		this->card_drag_y = -1;
		const Vehicle *v = this->GetTrain();
		/* Lifting outside the list cancels. */
		const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MTR_ORDERS);
		bool inside = nwid != nullptr && nwid->GetCurrentRect().Contains(pt);
		if (!cancelled && inside && v != nullptr && this->drag_order >= 0) {
			int target = this->GetOrderRowAt(pt.y);
			if (target >= 0 && target != this->drag_order) {
				Command<Commands::MoveOrder>::Post(STR_ERROR_CAN_T_MOVE_THIS_ORDER, v->tile, v->index, this->drag_order, target);
			}
		}
		this->drag_order = this->drag_target = -1;
		this->SetWidgetDirty(WID_MTR_ORDERS);
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		const Vehicle *v = this->GetTrain();
		if (widget == WID_MTR_AUTOFILL && v != nullptr) return GetString(STR_MOBILE_TIMETABLE_AUTOFILL, v->vehicle_flags.Test(VehicleFlag::AutofillTimetable) ? STR_CONFIG_SETTING_ON : STR_CONFIG_SETTING_OFF);
		if (widget == WID_MTR_BACK && v != nullptr) return GetString(STR_MOBILE_PAGE_BACK, STR_MOBILE_TAB_TRAINS + to_underlying(v->type));
		if (widget == WID_MTR_FOLLOW) return GetString(STR_MOBILE_PAGE_FOLLOW, this->IsFollowed() ? STR_CONFIG_SETTING_ON : STR_CONFIG_SETTING_OFF);
		if (widget == WID_MTR_START_DATE && v != nullptr) {
			if (!v->vehicle_flags.Test(VehicleFlag::TimetableStarted) && v->timetable_start == 0) return GetString(STR_MOBILE_TIMETABLE_START_UNSET);
			if (v->timetable_start == 0) return GetString(STR_MOBILE_TIMETABLE_STARTED);
			return GetString(STR_MOBILE_TIMETABLE_START_AT, GetDateFromStartTick(v->timetable_start));
		}
		return this->Window::GetWidgetString(widget, stringid);
	}

	static constexpr int TITLE_MENU_RENAME = 0x10000; ///< Title menu entry: Rename (above any GroupID).
	static constexpr int TITLE_MENU_GROUP_HEADER = 0x10001; ///< Title menu entry: the "Add to group" heading.

	/** Open the title row's menu: Rename, then the groups to move the vehicle to (one list, no nested dropdown). */
	void ShowTitleMenu()
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return;
		DropDownList list;
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_VEHICLE_RENAME, TITLE_MENU_RENAME));
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_VEHICLE_ADD_TO_GROUP, TITLE_MENU_GROUP_HEADER, true));
		list.push_back(MakeDropDownListStringItem(STR_GROUP_DEFAULT_TRAINS + to_underlying(v->type), DEFAULT_GROUP.base()));
		for (const Group *g : Group::Iterate()) {
			if (g->owner != _local_company || g->vehicle_type != v->type) continue;
			list.push_back(MakeDropDownListStringItem(GetString(STR_GROUP_NAME, g->index), g->index.base()));
		}
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_GROUP_NEW, NEW_GROUP.base()));
		ShowDropDownList(this, std::move(list), v->group_id.base(), WID_MTR_RENAME);
	}

	/**
	 * An entry of the title row's menu was chosen.
	 * @param index The entry.
	 */
	void OnTitleMenu(int index)
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr || index == TITLE_MENU_GROUP_HEADER) return;
		if (index == TITLE_MENU_RENAME) {
			this->querying_wait = false;
			ShowQueryString(GetString(STR_VEHICLE_NAME, v->index), STR_QUERY_RENAME_TRAIN_CAPTION + to_underlying(v->type), MAX_LENGTH_VEHICLE_NAME_CHARS, this, CS_ALPHANUMERAL, {QueryStringFlag::EnableDefault, QueryStringFlag::LengthIsInChars});
			return;
		}
		/* NEW_GROUP makes a new group and puts the vehicle in it. */
		if (GroupID(index) == v->group_id) return;
		Command<Commands::AddVehicleToGroup>::Post(STR_ERROR_GROUP_CAN_T_ADD_VEHICLE, GroupID(index), v->index, false, VehicleListIdentifier{});
	}

	std::string GetMobileDropDownTitle(WidgetID widget) const override
	{
		if (widget == WID_MTR_OVERVIEW) return GetString(STR_MOBILE_OVERVIEW_GROUP);
		if (widget == WID_MTR_SKIP) return GetString(STR_MOBILE_PAGE_SKIP_TITLE);
		if (widget == WID_MTR_RENAME) {
			const Vehicle *v = this->GetTrain();
			return v == nullptr ? std::string{} : GetString(STR_MOBILE_TRAIN_NAME, v->index);
		}
		return this->GetMobileDropDownTitleForLists(widget);
	}

	/**
	 * Set when the timetable starts, from the start date dropdown.
	 * @param entry The entry chosen.
	 */
	void OnStartDate(StartDateEntry entry)
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return;
		switch (entry) {
			case START_NOW:
				Command<Commands::SetTimetableStart>::Post(STR_ERROR_CAN_T_TIMETABLE_VEHICLE, v->index, false, TimerGameTick::counter);
				break;
			case START_NEXT_MONTH: {
				TimerGameEconomy::YearMonthDay ymd = TimerGameEconomy::ConvertDateToYMD(TimerGameEconomy::date);
				TimerGameEconomy::Year year = ymd.year;
				TimerGameEconomy::Month month = ymd.month + 1;
				if (month == 12) {
					month = 0;
					++year;
				}
				Command<Commands::SetTimetableStart>::Post(STR_ERROR_CAN_T_TIMETABLE_VEHICLE, v->index, false, GetStartTickFromDate(TimerGameEconomy::ConvertYMDToDate(year, month, 1)));
				break;
			}
			case START_CHOOSE:
				if (_settings_client.gui.timetable_mode == TimetableMode::Seconds) {
					/* Timetables in seconds start a number of seconds from now. */
					this->querying_start = true;
					ShowQueryString({}, STR_TIMETABLE_START_SECONDS_QUERY, 6, this, CS_NUMERAL, QueryStringFlag::AcceptUnchanged);
				} else {
					ShowSetDateWindow(this, v->index.base(), TimerGameEconomy::date, TimerGameEconomy::year, TimerGameEconomy::year + MAX_TIMETABLE_START_YEARS,
						[](const Window *w, TimerGameEconomy::Date date) {
							const Vehicle *veh = static_cast<const MobileTrainWindow *>(w)->GetTrain();
							if (veh != nullptr) Command<Commands::SetTimetableStart>::Post(STR_ERROR_CAN_T_TIMETABLE_VEHICLE, veh->index, false, GetStartTickFromDate(date));
						});
				}
				break;
		}
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget == WID_MTR_RENAME) {
			this->OnVehicleMenu(index);
			return;
		}
		if (widget == WID_MTR_OVERVIEW) {
			/* The group list of Overview's Group row. */
			this->OnTitleMenu(index);
			return;
		}
		if (widget == WID_MTR_SKIP) {
			const Vehicle *sv = this->GetTrain();
			if (sv != nullptr) Command<Commands::SkipToOrder>::Post(STR_ERROR_CAN_T_SKIP_TO_ORDER, sv->tile, sv->index, static_cast<VehicleOrderID>(index));
			return;
		}
		if (widget == WID_MTR_START_DATE) {
			this->OnStartDate(static_cast<StartDateEntry>(index));
			return;
		}
		if (widget == WID_MTR_STRIP) {
			const Vehicle *cv = Vehicle::GetIfValid(this->cell_vehicle);
			if (cv == nullptr) return;
			switch (index) {
				case VCM_SELL: SellTrainVehicle(this, cv->index); break;
				case VCM_REFIT: ShowVehicleRefitWindow(cv, INVALID_VEH_ORDER_ID, this, false); break;
				case VCM_DETAILS:
					/* Overview's Engine details, at this vehicle's block. */
					this->details = true;
					this->engine_details = true;
					this->timetable = false;
					this->details_vehicle = cv->index;
					this->UpdateState();
					this->ScrollToDetails();
					break;
			}
			return;
		}
		if (widget != WID_MTR_ORDERS) return;
		const Vehicle *v = this->GetTrain();
		const Order *o = v == nullptr ? nullptr : v->GetOrder(this->menu_order);
		if (o == nullptr) return;
		auto modify = [&](ModifyOrderFlags mof, uint16_t value) {
			Command<Commands::ModifyOrder>::Post(STR_ERROR_CAN_T_MODIFY_THIS_ORDER, v->tile, v->index, this->menu_order, mof, value);
		};
		switch (index) {
			case 0: {
				OrderNonStopFlags flags = o->GetNonStopType();
				flags.Flip(OrderNonStopFlag::NonStop);
				modify(MOF_NON_STOP, flags.base());
				break;
			}
			case 1: modify(MOF_LOAD, to_underlying(OrderLoadType::LoadIfPossible)); break;
			case 2: modify(MOF_LOAD, to_underlying(OrderLoadType::FullLoadAny)); break;
			case 3: modify(MOF_LOAD, to_underlying(OrderLoadType::FullLoad)); break;
			case 4: modify(MOF_LOAD, to_underlying(OrderLoadType::NoLoad)); break;
			case 5: modify(MOF_UNLOAD, to_underlying(OrderUnloadType::UnloadIfPossible)); break;
			case 6: modify(MOF_UNLOAD, to_underlying(OrderUnloadType::Unload)); break;
			case 7: modify(MOF_UNLOAD, to_underlying(OrderUnloadType::Transfer)); break;
			case 8: modify(MOF_UNLOAD, to_underlying(OrderUnloadType::NoUnload)); break;
			case 9: Command<Commands::SkipToOrder>::Post(STR_ERROR_CAN_T_SKIP_TO_ORDER, v->tile, v->index, this->menu_order); break;
			case 10: Command<Commands::DeleteOrder>::Post(STR_ERROR_CAN_T_DELETE_THIS_ORDER, v->tile, v->index, this->menu_order); break;
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		const Vehicle *v = this->GetTrain();
		if (v == nullptr) return;
		switch (widget) {
			case WID_MTR_CLOSE:
				/* ✕ closes the sheet; ‹ goes back to the list (round 8 design, 3.2). Outside the sheet (a landscape side panel, an
				 * info window) it closes the page. */
				if (IsMobileSheetOverlay(this)) {
					CloseMobileSheetFromPage();
				} else {
					this->Close();
				}
				return;
			case WID_MTR_BACK: {
				/* Back to the list it came from; from the map, the Vehicles hub's list of its type. */
				VehicleType type = v->type;
				this->Close();
				static const WindowClass list_classes[] = {WindowClass::TrainList, WindowClass::RoadVehicleList, WindowClass::ShipList, WindowClass::AircraftList};
				if (FindWindowByClass(list_classes[to_underlying(type)]) == nullptr) ShowVehicleListWindow(_local_company, type);
				return;
			}
			case WID_MTR_RENAME:
				this->ShowVehicleMenu();
				break;
			case WID_MTR_FOLLOW: {
				Window *main = GetMainWindow();
				if (main == nullptr || main->viewport == nullptr) break;
				if (this->IsFollowed()) {
					main->viewport->follow_vehicle = VehicleID::Invalid();
				} else {
					ScrollMainWindowTo(v->x_pos, v->y_pos, v->z_pos);
					main->viewport->follow_vehicle = v->index;
				}
				this->UpdateState();
				break;
			}
			case WID_MTR_SKIP: {
				DropDownList list;
				int i = 0;
				for (const Order &o : v->Orders()) {
					list.push_back(MakeDropDownListStringItem(GetString(STR_MOBILE_PAGE_SKIP_TO, i + 1, GetOrderName(o)), i, false));
					i++;
				}
				if (!list.empty()) ShowDropDownList(this, std::move(list), v->cur_real_order_index, widget);
				break;
			}
			case WID_MTR_OVERVIEW:
				this->OnOverviewClick(pt, v);
				break;
			case WID_MTR_CARD: {
				/* A summary button opens the full page on its tab. */
				Rect r = this->GetWidget<NWidgetBase>(WID_MTR_CARD)->GetCurrentRect();
				for (int b = 0; b < CARD_END; b++) {
					if (GetCardButton(r, static_cast<CardButton>(b)).Contains(pt)) this->OpenFullPage(static_cast<CardButton>(b));
				}
				break;
			}
			case WID_MTR_DETAILS_BACK:
				this->engine_details = false;
				this->UpdateState();
				break;
			case WID_MTR_TITLE:
				/* A tap on the name renames the train (a shortcut for ⋯ › Rename). */
				this->OnTitleMenu(TITLE_MENU_RENAME);
				break;
			case WID_MTR_START:
			case WID_MTR_STOP:
				StartStopVehicle(v, false);
				if (widget == WID_MTR_START) this->SetAdding(false);
				break;
			case WID_MTR_TAB_ORDERS:
			case WID_MTR_TAB_DETAILS:
			case WID_MTR_TAB_TIMETABLE:
				this->engine_details = false;
				this->details = widget == WID_MTR_TAB_DETAILS;
				this->timetable = widget == WID_MTR_TAB_TIMETABLE;
				if (this->details || this->timetable) this->SetAdding(false);
				this->UpdateState();
				break;
			case WID_MTR_AUTOFILL:
				Command<Commands::AutofillTimetable>::Post(STR_ERROR_CAN_T_TIMETABLE_VEHICLE, v->index, !v->vehicle_flags.Test(VehicleFlag::AutofillTimetable), false);
				break;
			case WID_MTR_MORE_TIMETABLE:
				ShowTimetableWindow(v);
				break;
			case WID_MTR_START_DATE: {
				DropDownList list;
				list.push_back(MakeDropDownListStringItem(STR_MOBILE_TIMETABLE_START_NOW, START_NOW));
				if (!TimerGameEconomy::UsingWallclockUnits()) list.push_back(MakeDropDownListStringItem(STR_MOBILE_TIMETABLE_START_NEXT_MONTH, START_NEXT_MONTH));
				list.push_back(MakeDropDownListStringItem(STR_MOBILE_TIMETABLE_START_CHOOSE, START_CHOOSE));
				ShowDropDownList(this, std::move(list), -1, widget);
				break;
			}
			case WID_MTR_CLEAR_TIMETABLE:
				ShowQuery(GetEncodedString(STR_MOBILE_TIMETABLE_CLEAR_TITLE), GetEncodedString(STR_MOBILE_TIMETABLE_CLEAR_TEXT), this, [](Window *w, bool confirmed) {
					if (!confirmed) return;
					const Vehicle *veh = static_cast<MobileTrainWindow *>(w)->GetTrain();
					if (veh == nullptr) return;
					Command<Commands::ChangeTimetableBulk>::Post(STR_ERROR_CAN_T_TIMETABLE_VEHICLE, veh->index, MTF_WAIT_TIME, 0);
					Command<Commands::ChangeTimetableBulk>::Post(STR_ERROR_CAN_T_TIMETABLE_VEHICLE, veh->index, MTF_TRAVEL_TIME, 0);
				}, false, STR_MOBILE_TIMETABLE_CLEAR_VERB, true);
				break;
			case WID_MTR_TIMETABLE: {
				/* A tap on an order's left half sets its travel time, on its right half its wait. */
				const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MTR_TIMETABLE);
				int row = (pt.y - nwid->pos_y - WidgetDimensions::scaled.framerect.top) / ScaleGUITrad(MOBILE_TIMETABLE_ROW);
				VehicleOrderID index = static_cast<VehicleOrderID>(this->timetable_scroll->GetPosition() + std::max(0, row));
				const Order *o = v->GetOrder(index);
				if (o == nullptr || o->IsType(OT_CONDITIONAL) || o->IsType(OT_IMPLICIT)) break;
				bool left = pt.x < nwid->pos_x + static_cast<int>(nwid->current_x) / 2;
				bool travel = left != (_current_text_dir == TD_RTL);
				this->timetable_order = index;
				this->timetable_mtf = travel ? MTF_TRAVEL_TIME : MTF_WAIT_TIME;
				this->querying_wait = true;
				uint units = (travel ? o->GetTimetabledTravel() : o->GetTimetabledWait()) / std::max<TimerGameTick::Ticks>(1, TicksPerTimetableUnit());
				ShowQueryString(GetString(STR_JUST_INT, units), STR_TIMETABLE_CHANGE_TIME_QUERY, 6, this, CS_NUMERAL, {});
				break;
			}
			case WID_MTR_SERVICE: {
				/* - and + at the end of the row. */
				const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MTR_SERVICE);
				Rect r = nwid->GetCurrentRect().Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
				Rect minus, plus;
				GetServiceButtons(r, minus, plus);
				int step = (!v->ServiceIntervalIsPercent() && TimerGameEconomy::UsingWallclockUnits()) ? 5 : 10;
				if (minus.Contains(pt)) step = -step;
				else if (!plus.Contains(pt)) break;
				uint16_t interval = GetServiceIntervalClamped(v->GetServiceInterval() + step, v->ServiceIntervalIsPercent());
				if (interval != v->GetServiceInterval()) Command<Commands::ChangeServiceInterval>::Post(STR_ERROR_CAN_T_CHANGE_SERVICING, v->index, interval, true, v->ServiceIntervalIsPercent());
				break;
			}
			case WID_MTR_ADD_STOPS:
				this->SetAdding(!this->adding);
				break;
			case WID_MTR_ADD_VEHICLES:
				ShowMobileNewTrainWindow(v->tile, v->index);
				break;
			case WID_MTR_SHOW_ON_MAP:
				ScrollMainWindowTo(v->x_pos, v->y_pos, v->z_pos);
				break;
			case WID_MTR_DEPOT:
				Command<Commands::SendVehicleToDepot>::Post(GetCmdSendToDepotMsg(v), v->index, {}, {});
				break;
			case WID_MTR_CLONE:
				if (v->IsInDepot()) {
					Command<Commands::CloneVehicle>::Post(GetCmdBuildVehMsg(v), CcCloneVehicle, v->tile, v->index, false);
				} else {
					ShowErrorMessage(GetEncodedString(GetCmdBuildVehMsg(v)), GetEncodedString(STR_MOBILE_TRAIN_CLONE_IN_DEPOT), WarningLevel::Info);
				}
				break;
			case WID_MTR_STRIP:
				this->cell_vehicle = FindVehicleCell(this->cells, pt);
				if (this->cell_vehicle != VehicleID::Invalid()) ShowVehicleCellMenu(this, widget, this->cell_vehicle);
				break;
			case WID_MTR_ORDERS: {
				int row = (pt.y - this->GetWidget<NWidgetBase>(WID_MTR_ORDERS)->pos_y - WidgetDimensions::scaled.framerect.top) / ScaleGUITrad(MOBILE_ORDER_ROW);
				VehicleOrderID index = static_cast<VehicleOrderID>(this->vscroll->GetPosition() + std::max(0, row));
				if (index < v->GetNumOrders()) this->ShowOrderMenu(index);
				break;
			}
			default:
				if (widget == WID_MTR_CHIP_FIRST) {
					size_t i = (pt.y - this->GetWidget<NWidgetBase>(WID_MTR_CHIP_FIRST)->pos_y) / ScaleGUITrad(32);
					if (i < this->chips.size()) this->AddStop(Station::GetIfValid(this->chips[i]));
				}
				break;
		}
	}

	void OnQueryTextFinished(std::optional<std::string> str) override
	{
		if (!str.has_value()) return;
		const Vehicle *v = this->GetTrain();
		if (v != nullptr && this->querying_wait) {
			this->querying_wait = false;
			uint64_t units = ParseInteger<uint64_t>(*str, 10, true).value_or(0);
			Command<Commands::ChangeTimetable>::Post(STR_ERROR_CAN_T_TIMETABLE_VEHICLE, v->index, this->timetable_order, this->timetable_mtf, ClampTo<uint16_t>(units * TicksPerTimetableUnit()));
			return;
		}
		if (v != nullptr && this->querying_start) {
			this->querying_start = false;
			uint64_t seconds = ParseInteger<uint64_t>(*str, 10, true).value_or(0);
			Command<Commands::SetTimetableStart>::Post(STR_ERROR_CAN_T_TIMETABLE_VEHICLE, v->index, false, TimerGameTick::counter + seconds * Ticks::TICKS_PER_SECOND);
			return;
		}
		Command<Commands::RenameVehicle>::Post(v != nullptr ? STR_ERROR_CAN_T_RENAME_TRAIN + to_underlying(v->type) : STR_ERROR_CAN_T_RENAME_TRAIN, static_cast<VehicleID>(this->window_number), *str);
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(250), [this](auto) {
		if (this->GetTrain() == nullptr) {
			this->Close();
			return;
		}
		this->UpdateState();
	}};

	/** Keep auto-scrolling while a dragged order is held still near the list's edge. */
	const IntervalTimer<TimerWindow> drag_scroll = {std::chrono::milliseconds(60), [this](auto) {
		this->AutoScrollOrders();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_train_widgets = {
	/* Round 8 design, 3.2: one header row, ‹ list · name · ⋯ · ✕. */
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTR_BACK), SetMinimalSize(75, 44), SetStringTip(STR_NULL, STR_MOBILE_PAGE_BACK_TOOLTIP),
		NWidget(WWT_PANEL, Colours::Grey, WID_MTR_TITLE), SetMinimalSize(0, 44), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_VEHICLE_RENAME), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTR_RENAME), SetMinimalSize(40, 44), SetStringTip(STR_MOBILE_ORDERS_MENU, STR_MOBILE_VEHICLE_MENU_TOOLTIP),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTR_CLOSE), SetMinimalSize(40, 44), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	/* The summary block, always visible: sprites, state, speed and profits; Start or Stop, and Follow. */
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MTR_STATUS), SetFill(1, 1), SetResize(1, 0),
			NWidget(NWID_VERTICAL), SetPIP(0, 4, 0),
				NWidget(NWID_SELECTION, Colours::Invalid, WID_MTR_SEL_START),
					NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MTR_START), SetMinimalSize(80, 40), SetStringTip(STR_MOBILE_TRAIN_START, STR_VEHICLE_VIEW_TRAIN_STATUS_START_STOP_TOOLTIP),
					NWidget(WWT_PUSHTXTBTN, Colours::Red, WID_MTR_STOP), SetMinimalSize(80, 40), SetStringTip(STR_MOBILE_TRAIN_STOP, STR_VEHICLE_VIEW_TRAIN_STATUS_START_STOP_TOOLTIP),
				EndContainer(),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MTR_FOLLOW), SetMinimalSize(80, 32), SetToolTip(STR_MOBILE_PAGE_FOLLOW_TOOLTIP),
			EndContainer(),
		EndContainer(),
	EndContainer(),
	/* Tabs: Overview · Orders · Timetable (hidden on the card). */
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MTR_SEL_TABS),
		NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
			NWidget(WWT_TEXTBTN, Colours::Grey, WID_MTR_TAB_DETAILS), SetMinimalSize(60, 44), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_PAGE_TAB_OVERVIEW),
			NWidget(WWT_TEXTBTN, Colours::Grey, WID_MTR_TAB_ORDERS), SetMinimalSize(60, 44), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_TRAIN_TAB_ORDERS),
			NWidget(WWT_TEXTBTN, Colours::Grey, WID_MTR_TAB_TIMETABLE), SetMinimalSize(60, 44), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_TRAIN_TAB_TIMETABLE),
		EndContainer(),
	EndContainer(),
	/* One scroll area per tab. */
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MTR_SEL_CONTENT),
		/* Orders. */
		NWidget(NWID_VERTICAL),
			NWidget(NWID_HORIZONTAL),
				NWidget(WWT_PANEL, Colours::Grey, WID_MTR_ORDERS), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MTR_ORDERS_SCROLL), EndContainer(),
				NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MTR_ORDERS_SCROLL),
			EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MTR_SEL_CHIPS),
				NWidget(WWT_PANEL, Colours::Grey, WID_MTR_CHIP_FIRST), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_ORDERS_CHIP_TOOLTIP), EndContainer(),
			EndContainer(),
		EndContainer(),
		/* Overview. */
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_PANEL, Colours::Grey, WID_MTR_OVERVIEW), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MTR_OVERVIEW_SCROLL), EndContainer(),
			NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MTR_OVERVIEW_SCROLL),
		EndContainer(),
		/* Timetable. */
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_PANEL, Colours::Grey, WID_MTR_TIMETABLE), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MTR_TIMETABLE_SCROLL), SetToolTip(STR_MOBILE_TIMETABLE_TOOLTIP), EndContainer(),
			NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MTR_TIMETABLE_SCROLL),
		EndContainer(),
		/* Overview's Engine details: the vehicle cells and a block per vehicle, ‹ back to Overview. */
		NWidget(NWID_VERTICAL),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTR_DETAILS_BACK), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_PAGE_DETAILS_BACK), SetAlignment({AlignmentH::Start, AlignmentV::Middle}),
			NWidget(WWT_PANEL, Colours::Grey),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MTR_STRIP), SetFill(1, 0), SetResize(1, 0),
			EndContainer(),
			NWidget(NWID_HORIZONTAL),
				NWidget(WWT_PANEL, Colours::Grey, WID_MTR_DETAILS), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MTR_DETAILS_SCROLL), EndContainer(),
				NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MTR_DETAILS_SCROLL),
			EndContainer(),
		EndContainer(),
		/* The card (portrait, from a map tap): summaries of Orders, Timetable and Details, and the grabber. */
		/* Resizable like the other planes: a selection's resize step is the one all its planes share (a 0 here made the
		 * page unable to grow when it left the card). The card's sheet is only as tall as its smallest size anyway. */
		NWidget(WWT_PANEL, Colours::Grey, WID_MTR_CARD), SetFill(1, 1), SetResize(1, 1), SetToolTip(STR_MOBILE_CARD_TOOLTIP), EndContainer(),
	EndContainer(),
	/* The footer of the tab, pinned above the dock: Orders [+ Add stops · Skip to...], Timetable [Autofill · Start · More]. */
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MTR_SEL_FOOTER),
		NWidget(WWT_PANEL, Colours::Grey),
			NWidget(NWID_HORIZONTAL), SetPadding(4), SetPIP(0, 4, 0),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MTR_ADD_STOPS), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_ORDERS_ADD_STOPS, STR_MOBILE_ORDERS_ADD_STOPS_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTR_SKIP), SetMinimalSize(110, 40), SetStringTip(STR_MOBILE_PAGE_SKIP, STR_MOBILE_PAGE_SKIP_TOOLTIP),
			EndContainer(),
		EndContainer(),
		NWidget(WWT_PANEL, Colours::Grey),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(4), SetPIP(0, 4, 0),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MTR_AUTOFILL), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_TIMETABLE_AUTOFILL, STR_TIMETABLE_AUTOFILL_TOOLTIP),
				NWidget(WWT_DROPDOWN, Colours::Grey, WID_MTR_START_DATE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_TIMETABLE_START_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTR_MORE_TIMETABLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_TIMETABLE_MORE_SHORT, STR_MOBILE_TIMETABLE_MORE),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_train_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::VehicleView, WindowClass::None,
	{},
	_nested_mobile_train_widgets
);

/**
 * A vehicle tapped on the map (round 8 design, 3.4): in portrait without a hub open, the short card, with the map
 * following the vehicle; otherwise the full page.
 * @param v The vehicle.
 */
/**
 * Is a window a vehicle's card (round 8 design, 3.4)? The sheet is then only as tall as the card.
 * @param w The window.
 * @return \c true for a card.
 */
bool IsMobileVehicleCard(const Window *w)
{
	const MobileTrainWindow *tw = dynamic_cast<const MobileTrainWindow *>(w);
	return tw != nullptr && tw->card;
}

void ShowMobileVehicleFromMap(const Vehicle *v)
{
	if (v == nullptr) return;
	v = v->First();
	if (IsMobileLandscapeLayout() || FindWindowById(WindowClass::MobileHubTabs, 0) != nullptr || FindWindowById(WindowClass::VehicleView, v->index) != nullptr) {
		ShowMobileTrainWindow(v);
		return;
	}
	MobileTrainWindow *w = new MobileTrainWindow(_mobile_train_desc, v);
	w->card = true;
	w->UpdateState();
	SetMobileSheetFull(false);
	MobileShowInfoWindow(w);
	/* Follow is on when the card opens from the map. */
	if (Window *main = GetMainWindow(); main != nullptr && main->viewport != nullptr) {
		ScrollMainWindowTo(v->x_pos, v->y_pos, v->z_pos);
		main->viewport->follow_vehicle = v->index;
	}
	w->UpdateState();
}

/**
 * Show a train's window in the sheet slot.
 * @param v The train.
 * @param add_stops Start adding stops right away (from "Next: orders").
 * @param show_details Show the Details tab.
 */
void ShowMobileTrainWindow(const Vehicle *v, bool add_stops, bool show_details)
{
	if (v == nullptr) return;
	v = v->First();
	/* Just bought in the buy view: start with adding stops. */
	if (_mobile_open_adding_stops && v->type != VehicleType::Train && v->IsStoppedInDepot()) add_stops = true;
	_mobile_open_adding_stops = false;
	Window *w = BringWindowToFrontById(WindowClass::VehicleView, v->index);
	if (w == nullptr) w = new MobileTrainWindow(_mobile_train_desc, v);
	MobileShowInfoWindow(w);
	if (add_stops) static_cast<MobileTrainWindow *>(w)->SetAdding(true);
	if (show_details) {
		MobileTrainWindow *tw = static_cast<MobileTrainWindow *>(w);
		tw->details = true;
		tw->timetable = false;
		tw->UpdateState();
	}
}

/** Stop adding stops (Done in the stops bar). */
void MobileStopAddingStops()
{
	if (Window *bar = FindWindowById(WindowClass::MobileStopsBar, 0); bar != nullptr) {
		VehicleID id = static_cast<MobileStopsBarWindow *>(bar)->vehicle;
		if (MobileTrainWindow *w = dynamic_cast<MobileTrainWindow *>(FindWindowById(WindowClass::VehicleView, id)); w != nullptr) {
			w->SetAdding(false);
			return;
		}
		bar->Close();
	}
}

/**
 * A tap on the main map while adding stops: a station sign adds that station (a station tile is handled by the
 * placement mode). Called before the placement mode gets the tap.
 * @param st The station whose sign was tapped, or \c nullptr.
 * @return \c true when the tap was used.
 */
bool MobileVehicleOnStationSignClick(const BaseStation *st)
{
	if (st == nullptr) return false;
	MobileTrainWindow *w = dynamic_cast<MobileTrainWindow *>(_thd.GetCallbackWnd());
	if (w == nullptr || !w->adding) return false;
	w->AddStop(st);
	return true;
}

/* --- Groups --- */

/** The company's groups of a vehicle type: rename and delete (round 5 design, batch 10). */
struct MobileGroupsWindow : Window {
	VehicleType type; ///< The vehicle type.
	std::vector<GroupID> groups; ///< The groups listed.
	GroupID renaming = GroupID::Invalid(); ///< The group being renamed.
	Scrollbar *vscroll = nullptr;

	MobileGroupsWindow(WindowDesc &desc, VehicleType type) : Window(desc), type(type)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MGR_SCROLL);
		this->FinishInitNested(to_underlying(type));
		this->BuildList();
	}

	void BuildList()
	{
		this->groups.clear();
		for (const Group *g : Group::Iterate()) {
			if (g->owner == _local_company && g->vehicle_type == this->type) this->groups.push_back(g->index);
		}
		this->vscroll->SetCount(this->groups.size());
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		if (widget == WID_MGR_TITLE) size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
		if (widget == WID_MGR_LIST) {
			fill.height = resize.height = 1;
			size.height = 3 * ScaleGUITrad(MOBILE_ROW);
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetRowCapacity(this, WID_MGR_LIST, ScaleGUITrad(MOBILE_ROW)));
	}

	/**
	 * The Rename and Delete buttons of a row.
	 * @param row The row.
	 * @param remove The Delete button, else Rename.
	 * @return The button.
	 */
	static Rect GetButton(const Rect &row, bool remove)
	{
		bool rtl = _current_text_dir == TD_RTL;
		Rect buttons = row.WithWidth(2 * ScaleGUITrad(72) + ScaleGUITrad(4), !rtl).Shrink(0, ScaleGUITrad(4));
		return buttons.WithWidth(ScaleGUITrad(72), remove != rtl);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		int line = GetCharacterHeight(FontSize::Normal);
		if (widget == WID_MGR_TITLE) {
			DrawMobileTitle(r, GetString(STR_MOBILE_GROUP_MANAGE_TITLE));
			return;
		}
		if (widget != WID_MGR_LIST) return;
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		if (this->groups.empty()) {
			DrawString(tr, STR_MOBILE_GROUP_NONE, TextColour::Black);
			return;
		}
		int row = ScaleGUITrad(MOBILE_ROW);
		auto [first, last] = this->vscroll->GetVisibleRangeIterators(this->groups);
		for (auto it = first; it != last; ++it) {
			const Group *g = Group::GetIfValid(*it);
			if (g == nullptr) continue;
			Rect rr = tr.WithHeight(row);
			for (bool remove : {false, true}) {
				Rect b = GetButton(rr, remove);
				DrawFrameRect(b, remove ? Colours::Red : Colours::Grey, {});
				DrawString(b.left, b.right, CentreBounds(b.top, b.bottom, line), remove ? STR_MOBILE_GROUP_DELETE : STR_MOBILE_VEHICLE_RENAME, remove ? TextColour::White : TextColour::Black, AlignmentH::Centre);
			}
			Rect text = rr.Indent(2 * ScaleGUITrad(72) + ScaleGUITrad(4) + WidgetDimensions::scaled.hsep_wide, _current_text_dir != TD_RTL);
			int y = CentreBounds(rr.top, rr.bottom, 2 * line);
			DrawString(text.left, text.right, y, GetString(STR_GROUP_NAME, g->index), TextColour::Black);
			DrawString(text.left, text.right, y + line, GetString(STR_MOBILE_GROUP_VEHICLES, g->statistics.num_vehicle), TextColour::Black);
			DrawMobileRowLine(r.left, r.right, rr.bottom);
			tr.top += row;
		}
	}

	void OnClick(Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MGR_CLOSE: this->Close(); break;
			case WID_MGR_LIST: {
				auto it = this->vscroll->GetScrolledItemFromWidget(this->groups, pt.y, this, WID_MGR_LIST, WidgetDimensions::scaled.framerect.top, ScaleGUITrad(MOBILE_ROW));
				if (it == this->groups.end()) break;
				Rect rr = this->GetWidget<NWidgetBase>(WID_MGR_LIST)->GetCurrentRect().Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
				GroupID g = *it;
				if (GetButton(rr, false).WithY(0, INT32_MAX / 2).Contains({pt.x, 1})) {
					this->renaming = g;
					ShowQueryString(GetString(STR_GROUP_NAME, g), STR_GROUP_RENAME_CAPTION, MAX_LENGTH_GROUP_NAME_CHARS, this, CS_ALPHANUMERAL, {QueryStringFlag::EnableDefault, QueryStringFlag::LengthIsInChars});
				} else if (GetButton(rr, true).WithY(0, INT32_MAX / 2).Contains({pt.x, 1})) {
					this->renaming = g;
					ShowQuery(GetEncodedString(STR_MOBILE_GROUP_DELETE_TITLE, g), GetEncodedString(STR_MOBILE_GROUP_DELETE_TEXT), this, [](Window *w, bool confirmed) {
						if (!confirmed) return;
						Command<Commands::DeleteGroup>::Post(STR_ERROR_GROUP_CAN_T_DELETE, static_cast<MobileGroupsWindow *>(w)->renaming);
					}, false, STR_MOBILE_GROUP_DELETE, true);
				}
				break;
			}
		}
	}

	void OnQueryTextFinished(std::optional<std::string> str) override
	{
		if (!str.has_value() || this->renaming == GroupID::Invalid()) return;
		Command<Commands::AlterGroup>::Post(STR_ERROR_GROUP_CAN_T_RENAME, AlterGroupMode::Rename, this->renaming, GroupID::Invalid(), *str);
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->BuildList();
		this->SetDirty();
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(1000), [this](auto) {
		this->BuildList();
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_groups_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MGR_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MGR_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MGR_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MGR_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MGR_SCROLL),
	EndContainer(),
};

static WindowDesc _mobile_groups_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::MobileGroups, WindowClass::None,
	{},
	_nested_mobile_groups_widgets
);

/**
 * Show the group manager over the vehicle list.
 * @param type The vehicle type.
 */
void ShowMobileGroups(VehicleType type)
{
	CloseWindowByClass(WindowClass::MobileGroups);
	MobileDockOverlayInSheet(new MobileGroupsWindow(_mobile_groups_desc, type));
}

/* --- Autoreplace --- */

/** What replaces the models a company uses, and renewing (round 5 design, batch 10). */
struct MobileAutoreplaceWindow : Window {
	VehicleType type; ///< The vehicle type.
	std::vector<EngineID> engines; ///< The models in use.
	EngineID menu_engine = EngineID::Invalid(); ///< Model whose replacement dropdown is open.
	GroupID group = ALL_GROUP; ///< Replacements of this group: ALL_GROUP for all vehicles, DEFAULT_GROUP for ungrouped ones.
	Scrollbar *vscroll = nullptr;

	MobileAutoreplaceWindow(WindowDesc &desc, VehicleType type, GroupID group) : Window(desc), type(type), group(group)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MAR_SCROLL);
		this->GetWidget<NWidgetStacked>(WID_MAR_SEL_KEEP_LENGTH)->SetDisplayedPlane(type == VehicleType::Train ? 0 : SZSP_HORIZONTAL);
		this->FinishInitNested(to_underlying(type));
		this->BuildList();
	}

	void BuildList()
	{
		this->engines.clear();
		for (const Engine *e : Engine::IterateType(this->type)) {
			if (GetGroupNumEngines(_local_company, this->group, e->index) > 0) this->engines.push_back(e->index);
		}
		this->vscroll->SetCount(this->engines.size());
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		if (widget == WID_MAR_TITLE) size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
		if (widget == WID_MAR_LIST) {
			fill.height = resize.height = 1;
			size.height = 3 * ScaleGUITrad(MOBILE_ROW);
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetRowCapacity(this, WID_MAR_LIST, ScaleGUITrad(MOBILE_ROW)));
	}

	void OnPaint() override
	{
		const Company *c = Company::GetIfValid(_local_company);
		if (c != nullptr) {
			this->SetWidgetLoweredState(WID_MAR_RENEW, c->settings.engine_renew);
			this->SetWidgetLoweredState(WID_MAR_KEEP_LENGTH, c->settings.renew_keep_length);
		}
		this->DrawWidgets();
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		int line = GetCharacterHeight(FontSize::Normal);
		if (widget == WID_MAR_TITLE) {
			DrawMobileTitle(r, GetString(STR_MOBILE_REPLACE_TITLE));
			return;
		}
		if (widget != WID_MAR_LIST) return;
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		if (this->engines.empty()) {
			DrawString(tr, STR_MOBILE_REPLACE_NONE, TextColour::Black);
			return;
		}
		const Company *c = Company::GetIfValid(_local_company);
		int row = ScaleGUITrad(MOBILE_ROW);
		auto [first, last] = this->vscroll->GetVisibleRangeIterators(this->engines);
		for (auto it = first; it != last; ++it) {
			Rect rr = tr.WithHeight(row);
			int y = CentreBounds(rr.top, rr.bottom, 2 * line);
			DrawString(rr.left, rr.right, y, GetString(STR_MOBILE_REPLACE_MODEL, *it, GetGroupNumEngines(_local_company, this->group, *it)), TextColour::Black);
			EngineID with = c == nullptr ? EngineID::Invalid() : EngineReplacementForCompany(c, *it, this->group);
			std::string text = with == EngineID::Invalid() ? GetString(STR_MOBILE_REPLACE_NOT_REPLACED) : GetString(STR_MOBILE_REPLACE_WITH, with);
			DrawString(rr.left, rr.right, y + line, text, with == EngineID::Invalid() ? TextColour::Black : TextColour::DarkGreen);
			DrawString(rr.left, rr.right, CentreBounds(rr.top, rr.bottom, line), STR_JUST_RIGHT_ARROW, TextColour::Black, AlignmentH::End);
			DrawMobileRowLine(r.left, r.right, rr.bottom);
			tr.top += row;
		}
	}

	/** The other buttons and the list: a click as OnClick() gets it. */
	void OnClickReplace(Point pt, WidgetID widget)
	{
		const Company *c = Company::GetIfValid(_local_company);
		if (c == nullptr) return;
		switch (widget) {
			case WID_MAR_CLOSE: this->Close(); break;
			case WID_MAR_RENEW:
				Command<Commands::ChangeCompanySetting>::Post("company.engine_renew", c->settings.engine_renew ? 0 : 1);
				break;
			case WID_MAR_KEEP_LENGTH:
				Command<Commands::ChangeCompanySetting>::Post("company.renew_keep_length", c->settings.renew_keep_length ? 0 : 1);
				break;
			case WID_MAR_LIST: {
				auto it = this->vscroll->GetScrolledItemFromWidget(this->engines, pt.y, this, WID_MAR_LIST, WidgetDimensions::scaled.framerect.top, ScaleGUITrad(MOBILE_ROW));
				if (it == this->engines.end()) break;
				/* The models that can replace it: same type, and for trains and road vehicles the same rail or road type. */
				this->menu_engine = *it;
				EngineID current = EngineReplacementForCompany(c, *it, this->group);
				DropDownList list;
				list.push_back(MakeDropDownListStringItem(STR_MOBILE_REPLACE_NOT_REPLACED, EngineID::Invalid().base()));
				for (const Engine *e : Engine::IterateType(this->type)) {
					if (e->index == *it || !IsEngineBuildable(e->index, this->type, _local_company)) continue;
					if (!CheckAutoreplaceValidity(*it, e->index, _local_company)) continue;
					list.push_back(MakeDropDownListStringItem(GetString(STR_ENGINE_NAME, e->index), e->index.base()));
				}
				/* Open it at the tapped row, not the whole list. */
				Rect row = this->GetWidget<NWidgetBase>(WID_MAR_LIST)->GetCurrentRect().Shrink(WidgetDimensions::scaled.framerect);
				row.top += static_cast<int>(std::distance(this->engines.begin(), it) - this->vscroll->GetPosition()) * ScaleGUITrad(MOBILE_ROW);
				ShowDropDownListAt(this, std::move(list), current.base(), WID_MAR_LIST, row.WithHeight(ScaleGUITrad(MOBILE_ROW)), Colours::Grey);
				break;
			}
		}
	}

	/** @return The name of the group whose replacements are shown. */
	std::string GetGroupName() const
	{
		if (this->group == ALL_GROUP) return GetString(STR_MOBILE_REPLACE_GROUP_ALL);
		if (this->group == DEFAULT_GROUP) return GetString(STR_GROUP_DEFAULT_TRAINS + to_underlying(this->type));
		return GetString(STR_GROUP_NAME, this->group);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget != WID_MAR_GROUP) {
			this->OnClickReplace(pt, widget);
			return;
		}
		/* Replacements apply to all vehicles, the ungrouped ones, or a group (round 7 design, 4.7). */
		this->menu_engine = EngineID::Invalid();
		DropDownList list;
		list.push_back(MakeDropDownListStringItem(STR_MOBILE_REPLACE_GROUP_ALL, ALL_GROUP.base()));
		list.push_back(MakeDropDownListStringItem(STR_GROUP_DEFAULT_TRAINS + to_underlying(this->type), DEFAULT_GROUP.base()));
		for (const Group *g : Group::Iterate()) {
			if (g->owner != _local_company || g->vehicle_type != this->type) continue;
			list.push_back(MakeDropDownListStringItem(GetString(STR_GROUP_NAME, g->index), g->index.base()));
		}
		ShowDropDownList(this, std::move(list), this->group.base(), widget);
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		if (widget == WID_MAR_GROUP) return GetString(STR_MOBILE_REPLACE_GROUP, this->GetGroupName());
		const Company *c = Company::GetIfValid(_local_company);
		if (c != nullptr && widget == WID_MAR_RENEW) return GetString(STR_MOBILE_REPLACE_RENEW, c->settings.engine_renew ? STR_CONFIG_SETTING_ON : STR_CONFIG_SETTING_OFF);
		if (c != nullptr && widget == WID_MAR_KEEP_LENGTH) return GetString(STR_MOBILE_REPLACE_KEEP_LENGTH, c->settings.renew_keep_length ? STR_CONFIG_SETTING_ON : STR_CONFIG_SETTING_OFF);
		return this->Window::GetWidgetString(widget, stringid);
	}

	std::string GetMobileDropDownTitle(WidgetID widget) const override
	{
		if (widget == WID_MAR_GROUP) return GetString(STR_MOBILE_REPLACE_GROUP_TITLE);
		return this->menu_engine == EngineID::Invalid() ? std::string{} : GetString(STR_ENGINE_NAME, this->menu_engine);
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget == WID_MAR_GROUP) {
			this->group = GroupID(index);
			this->BuildList();
			this->SetDirty();
			return;
		}
		if (widget != WID_MAR_LIST || this->menu_engine == EngineID::Invalid()) return;
		Command<Commands::SetAutoreplace>::Post(this->group, this->menu_engine, EngineID(index), false);
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->BuildList();
		this->SetDirty();
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(1000), [this](auto) {
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_autoreplace_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MAR_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MAR_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(WWT_DROPDOWN, Colours::Grey, WID_MAR_GROUP), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetPadding(4), SetToolTip(STR_MOBILE_REPLACE_GROUP_TOOLTIP),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MAR_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MAR_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MAR_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_VERTICAL), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_TEXTBTN, Colours::Grey, WID_MAR_RENEW), SetMinimalSize(0, 32), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_REPLACE_RENEW, STR_MOBILE_REPLACE_RENEW_TOOLTIP),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MAR_SEL_KEEP_LENGTH),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_MAR_KEEP_LENGTH), SetMinimalSize(0, 32), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_REPLACE_KEEP_LENGTH, STR_REPLACE_REMOVE_WAGON_TOOLTIP),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_autoreplace_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::ReplaceVehicle, WindowClass::None,
	{},
	_nested_mobile_autoreplace_widgets
);

/**
 * Show autoreplace for a vehicle type over the vehicle list.
 * @param type The vehicle type.
 * @param group The group to start with: the one the list shows, ALL_GROUP for all vehicles.
 */
void ShowMobileAutoreplace(VehicleType type, GroupID group)
{
	CloseWindowByClass(WindowClass::ReplaceVehicle);
	MobileDockOverlayInSheet(new MobileAutoreplaceWindow(_mobile_autoreplace_desc, type, group));
}

/* --- Train list --- */

/** The company's trains, or those calling at a station: name and state, profit, and a row opens the train. */
struct MobileTrainListWindow : Window {
	StationID station; ///< Only trains calling here, or invalid for all.
	VehicleType type; ///< The vehicles listed.
	std::vector<const Vehicle *> trains; ///< The vehicles listed.
	GroupID group = ALL_GROUP; ///< Only vehicles of this group, ALL_GROUP for all, DEFAULT_GROUP for ungrouped.
	int sort = 0; ///< Index into #sort_names.
	Scrollbar *vscroll = nullptr;

	static inline const StringID sort_names[] = {STR_SORT_BY_NAME, STR_SORT_BY_PROFIT_THIS_YEAR, STR_SORT_BY_PROFIT_LAST_YEAR, STR_SORT_BY_AGE, STR_SORT_BY_RELIABILITY};
	static constexpr int LIST_ROW = 56; ///< Height of a vehicle row (round 8 design, 3.1).
	std::vector<const Depot *> depots; ///< The company's depots of this type, for "+ New train".

	/** Find the company's depots of this type, and hide "+ New train" without any. */
	void BuildDepots()
	{
		this->depots.clear();
		for (const Depot *d : Depot::Iterate()) {
			if (GetDepotVehicleType(d->xy) == this->type && IsTileOwner(d->xy, _local_company)) this->depots.push_back(d);
		}
		NWidgetStacked *sel = this->GetWidget<NWidgetStacked>(WID_MTL_SEL_NEW);
		if (sel != nullptr && sel->SetDisplayedPlane(this->depots.empty() ? SZSP_HORIZONTAL : 0)) this->ReInit();
	}

	MobileTrainListWindow(WindowDesc &desc, WindowNumber number, StationID station, VehicleType type) : Window(desc), station(station), type(type)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MTL_SCROLL);
		/* In the Vehicles hub the hub's tabs are the title; filtered to a station it has its own. */
		this->GetWidget<NWidgetStacked>(WID_MTL_SEL_TITLE)->SetDisplayedPlane(station == StationID::Invalid() ? SZSP_HORIZONTAL : 0);
		ApplyMobileListSpacing(this, WID_MTL_GROUP, -1);
		/* The TrueType skins: the footer's buttons 12 from the sheet's sides (round 10 design, 3). */
		if (MobileSkinOneSurface()) this->GetWidget<NWidgetBase>(WID_MTL_MANAGE)->parent->SetPadding(8, 12, 8, 12);
		this->FinishInitNested(number);
		this->owner = _local_company;
		this->BuildList();
		this->BuildDepots();
	}

	/**
	 * Does a train call at the station?
	 * @param t The train.
	 * @return \c true when one of its orders goes there.
	 */
	bool CallsAtStation(const Vehicle *t) const
	{
		for (const Order &o : t->Orders()) {
			if ((o.IsType(OT_GOTO_STATION) || o.IsType(OT_IMPLICIT)) && o.GetDestination() == this->station) return true;
		}
		return false;
	}

	void BuildList()
	{
		this->trains.clear();
		for (const Vehicle *t : Vehicle::Iterate()) {
			if (t->type != this->type || !t->IsPrimaryVehicle() || t->owner != _local_company) continue;
			if (this->group != ALL_GROUP && t->group_id != this->group) continue;
			if (this->station != StationID::Invalid() && !this->CallsAtStation(t)) continue;
			this->trains.push_back(t);
		}
		switch (this->sort) {
			case 0: std::ranges::sort(this->trains, [](const Vehicle *a, const Vehicle *b) { return a->unitnumber < b->unitnumber; }); break;
			case 1: std::ranges::sort(this->trains, [](const Vehicle *a, const Vehicle *b) { return a->GetDisplayProfitThisYear() > b->GetDisplayProfitThisYear(); }); break;
			case 2: std::ranges::sort(this->trains, [](const Vehicle *a, const Vehicle *b) { return a->GetDisplayProfitLastYear() > b->GetDisplayProfitLastYear(); }); break;
			case 3: std::ranges::sort(this->trains, [](const Vehicle *a, const Vehicle *b) { return a->age > b->age; }); break;
			case 4: std::ranges::sort(this->trains, [](const Vehicle *a, const Vehicle *b) { return a->reliability > b->reliability; }); break;
		}
		/* Empty, the list keeps room for its message (round 11 design, 3.6): the sheet is as tall as its rows. */
		this->vscroll->SetCount(this->trains.empty() ? 2 : this->trains.size());
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		switch (widget) {
			case WID_MTL_LIST:
				fill.height = resize.height = 1;
				size.height = 2 * ScaleGUITrad(LIST_ROW);
				break;
			case WID_MTL_TITLE:
			case WID_MTL_TOTAL:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
				break;
		}
	}

	void OnResize() override
	{
		this->vscroll->SetCapacity(GetRowCapacity(this, WID_MTL_LIST, ScaleGUITrad(LIST_ROW)));
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		switch (widget) {
			case WID_MTL_NEW: return GetString(STR_MOBILE_LIST_NEW_TRAIN + to_underlying(this->type));
			case WID_MTL_SORT: return GetString(sort_names[this->sort]);
			case WID_MTL_GROUP:
				if (this->group == ALL_GROUP) return GetString(STR_MOBILE_GROUP_ALL);
				if (this->group == DEFAULT_GROUP) return GetString(STR_GROUP_DEFAULT_TRAINS + to_underlying(this->type));
				return GetString(STR_GROUP_NAME, this->group);
			case WID_MTL_TOTAL: {
				Money total = 0;
				for (const Vehicle *t : this->trains) total += t->GetDisplayProfitThisYear();
				return GetString(STR_MOBILE_TRAIN_LIST_TOTAL, total);
			}
			default: return this->Window::GetWidgetString(widget, stringid);
		}
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_MTL_TITLE) {
			DrawMobileTitle(r, GetString(STR_MOBILE_TRAIN_LIST_AT_STATION, this->station));
			return;
		}
		if (widget != WID_MTL_LIST) return;

		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect);
		if (this->trains.empty()) {
			/* Centred: the vehicle type's icon, "No trains yet" in bold, and what to do (round 11 design, 3.6). */
			static const std::string_view icons[] = {"train", "roadveh", "ship", "aircraft"};
			int type = static_cast<int>(to_underlying(this->type));
			FontSize bold = MobileBoldFont();
			int line = GetCharacterHeight(FontSize::Normal);
			int icon = ScaleGUITrad(48);
			bool show_icon = IsMobileSkinned() && r.Height() >= icon + ScaleGUITrad(8) + GetCharacterHeight(bold) + line + ScaleGUITrad(8);
			int height = (show_icon ? icon + ScaleGUITrad(8) : 0) + GetCharacterHeight(bold) + ScaleGUITrad(2) + line;
			int top = CentreBounds(r.top, r.bottom + 1, height);
			if (show_icon) {
				DrawMobileIconCentred(icons[type], {r.left, top, r.right, top + icon - 1}, icon, MobileSkinTextPixelColour(MobileSkinText::Secondary));
				top += icon + ScaleGUITrad(8);
			}
			Rect tr = r.Shrink(ScaleGUITrad(16), 0);
			DrawString(tr.left, tr.right, top, STR_MOBILE_LIST_EMPTY_TRAIN + type, TextColour::Black, AlignmentH::Centre, false, bold);
			top += GetCharacterHeight(bold) + ScaleGUITrad(2);
			DrawString(tr.left, tr.right, top, STR_MOBILE_LIST_EMPTY_HINT_TRAIN + type, MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Black), AlignmentH::Centre);
			return;
		}
		/* Round 8 design, 3.1: the vehicle's sprites, the name over its state; profit this year at the end. */
		bool rtl = _current_text_dir == TD_RTL;
		int row = ScaleGUITrad(LIST_ROW);
		int line = GetCharacterHeight(FontSize::Normal);
		int small = GetCharacterHeight(FontSize::Small);
		/* The TrueType skins: 16 from the sides, `row.line` only between rows (round 10 design, 3). */
		bool one_surface = MobileSkinOneSurface();
		if (one_surface) tr = r.Shrink(0, WidgetDimensions::scaled.framerect.top, 0, WidgetDimensions::scaled.framerect.bottom);
		auto [first, last] = this->vscroll->GetVisibleRangeIterators(this->trains);
		for (auto it = first; it != last; ++it) {
			const Vehicle *t = *it;
			Rect rr = tr.WithHeight(row);
			Rect content = rr.Shrink(ScaleGUITrad(one_surface ? MOBILE_LIST_INSET : MOBILE_TEXT_INSET), 0);

			Money profit = t->GetDisplayProfitThisYear();
			std::string money = GetString(STR_JUST_CURRENCY_SHORT, profit);
			std::string year = GetString(STR_MOBILE_LIST_THIS_YEAR);
			int value_width = std::max(GetStringBoundingBox(money).width, GetStringBoundingBox(year, FontSize::Small).width);
			int vy = CentreBounds(rr.top, rr.bottom, line + small);
			DrawString(content.left, content.right, vy, money, profit < 0 ? MobileSkinTextColour(MobileSkinText::Negative, TextColour::Red) : MobileSkinTextColour(MobileSkinText::Money, TextColour::Black), AlignmentH::End);
			DrawString(content.left, content.right, vy + line, year, TextColour::Grey, AlignmentH::End, false, FontSize::Small);
			content = content.Indent(value_width + WidgetDimensions::scaled.hsep_wide, !rtl);

			Rect strip = content.WithWidth(ScaleGUITrad(70), rtl);
			DrawVehicleStrip(t, strip.WithY(rr.top, rr.bottom), false, nullptr);
			Rect text = content.Indent(strip.Width() + WidgetDimensions::scaled.hsep_wide, rtl);
			int y = CentreBounds(rr.top, rr.bottom, 2 * line);
			DrawString(text.left, text.right, y, GetString(STR_MOBILE_TRAIN_NAME, t->index), TextColour::Black);
			bool bad;
			std::string state = GetMobileVehicleStatusLine(t, bad);
			DrawString(text.left, text.right, y + line, state, bad ? MobileSkinTextColour(MobileSkinText::Negative, TextColour::Red) : ExtendedTextColour{TextColour::Grey, ExtendedTextColourFlag::NoShade});
			if (!one_surface) {
				DrawMobileRowLine(r.left, r.right, rr.bottom);
			} else if (std::next(it) != last) {
				DrawMobileRowLine(rr.left + ScaleGUITrad(MOBILE_LIST_INSET), rr.right - ScaleGUITrad(MOBILE_LIST_INSET), rr.bottom);
			}
			tr.top += row;
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MTL_CLOSE: this->Close(); break;
			case WID_MTL_SORT: ShowDropDownMenu(this, sort_names, this->sort, WID_MTL_SORT, 0, 0); break;
			case WID_MTL_REPLACE: ShowMobileAutoreplace(this->type, this->group); break;
			case WID_MTL_GROUP: {
				/* All, Ungrouped, the groups; then managing them. */
				DropDownList list;
				list.push_back(MakeDropDownListStringItem(STR_MOBILE_GROUP_ALL, ALL_GROUP.base()));
				list.push_back(MakeDropDownListStringItem(STR_GROUP_DEFAULT_TRAINS + to_underlying(this->type), DEFAULT_GROUP.base()));
				for (const Group *g : Group::Iterate()) {
					if (g->owner != _local_company || g->vehicle_type != this->type) continue;
					list.push_back(MakeDropDownListStringItem(GetString(STR_GROUP_NAME, g->index), g->index.base()));
				}
				list.push_back(MakeDropDownListStringItem(STR_MOBILE_GROUP_NEW, NEW_GROUP.base()));
				list.push_back(MakeDropDownListStringItem(STR_MOBILE_GROUP_MANAGE, GroupID::Invalid().base()));
				ShowDropDownList(this, std::move(list), this->group.base(), widget);
				break;
			}
			case WID_MTL_LIST: {
				auto it = this->vscroll->GetScrolledItemFromWidget(this->trains, pt.y, this, WID_MTL_LIST, WidgetDimensions::scaled.framerect.top, ScaleGUITrad(MOBILE_ROW));
				if (it != this->trains.end()) ShowMobileTrainWindow(*it);
				break;
			}
			case WID_MTL_MANAGE: ShowMobileGroups(this->type); break;
			case WID_MTL_NEW: {
				/* "+ New train" opens one of the company's depots (round 8 design, 3.1). */
				this->BuildDepots();
				if (this->depots.empty()) break;
				if (this->depots.size() == 1) {
					ShowMobileDepotWindow(this->depots.front()->xy, this->type);
					break;
				}
				DropDownList list;
				for (const Depot *d : this->depots) list.push_back(MakeDropDownListStringItem(GetString(STR_DEPOT_NAME, this->type, d->index), d->index.base()));
				ShowDropDownList(this, std::move(list), -1, widget);
				break;
			}
		}
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget == WID_MTL_NEW) {
			if (const Depot *d = Depot::GetIfValid(DepotID(index)); d != nullptr) ShowMobileDepotWindow(d->xy, this->type);
			return;
		}
		if (widget == WID_MTL_GROUP) {
			GroupID chosen = GroupID(index);
			if (chosen == GroupID::Invalid()) {
				ShowMobileGroups(this->type);
				return;
			}
			if (chosen == NEW_GROUP) {
				Command<Commands::CreateGroup>::Post(STR_ERROR_GROUP_CAN_T_CREATE, this->type, GroupID::Invalid());
				return;
			}
			this->group = chosen;
			this->vscroll->SetPosition(0);
			this->BuildList();
			this->SetDirty();
			return;
		}
		if (widget != WID_MTL_SORT) return;
		this->sort = index;
		this->BuildList();
		this->SetDirty();
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::milliseconds(1000), [this](auto) {
		this->BuildList();
		this->BuildDepots();
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_train_list_widgets = {
	NWidget(NWID_SELECTION, Colours::Invalid, WID_MTL_SEL_TITLE),
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_PANEL, Colours::Grey, WID_MTL_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTL_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
		EndContainer(),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_DROPDOWN, Colours::Grey, WID_MTL_GROUP), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_GROUP_TOOLTIP),
			NWidget(WWT_DROPDOWN, Colours::Grey, WID_MTL_SORT), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_TOOLTIP_SORT_CRITERIA),
		EndContainer(),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MTL_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MTL_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MTL_SCROLL),
	EndContainer(),
	/* The footer (round 8 design, 3.1), 48 tall above the dock: Manage groups and + New train; Replace vehicles stays here too. */
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTL_MANAGE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_LIST_MANAGE_GROUPS, STR_MOBILE_GROUP_TOOLTIP),
			NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MTL_REPLACE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_LIST_REPLACE, STR_MOBILE_REPLACE_VEHICLES_TOOLTIP),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MTL_SEL_NEW),
				NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MTL_NEW), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_LIST_NEW_TOOLTIP),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_train_list_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::TrainList, WindowClass::None,
	{},
	_nested_mobile_train_list_widgets
);

static WindowDesc _mobile_road_vehicle_list_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::RoadVehicleList, WindowClass::None,
	{},
	_nested_mobile_train_list_widgets
);

static WindowDesc _mobile_ship_list_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::ShipList, WindowClass::None,
	{},
	_nested_mobile_train_list_widgets
);

static WindowDesc _mobile_aircraft_list_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::AircraftList, WindowClass::None,
	{},
	_nested_mobile_train_list_widgets
);

/**
 * Show the list of the company's trains (in the Vehicles hub), or of those calling at a station (in the sheet).
 * @param number Window number, as the desktop vehicle list uses it.
 * @param station Station to filter on, or \c StationID::Invalid().
 */
void ShowMobileTrainList(WindowNumber number, StationID station, VehicleType type)
{
	static WindowDesc *descs[] = {&_mobile_train_list_desc, &_mobile_road_vehicle_list_desc, &_mobile_ship_list_desc, &_mobile_aircraft_list_desc};
	WindowDesc &desc = *descs[to_underlying(type)];
	Window *w = BringWindowToFrontById(desc.cls, number);
	if (w == nullptr) w = new MobileTrainListWindow(desc, number, station, type);
	if (station != StationID::Invalid()) MobileShowInfoWindow(w);
}
