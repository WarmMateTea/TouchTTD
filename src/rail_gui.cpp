/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file rail_gui.cpp %File for dealing with rail construction user interface. */

#include "stdafx.h"
#include "gui.h"
#include "station_base.h"
#include "station_func.h"
#include "waypoint_base.h"
#include "window_gui.h"
#include "station_gui.h"
#include "terraform_gui.h"
#include "viewport_func.h"
#include "command_func.h"
#include "waypoint_func.h"
#include "newgrf_badge_gui.h"
#include "newgrf_station.h"
#include "company_base.h"
#include "strings_func.h"
#include "window_func.h"
#include "sound_func.h"
#include "company_func.h"
#include "dropdown_type.h"
#include "dropdown_func.h"
#include "tunnelbridge.h"
#include "tilehighlight_func.h"
#include "core/geometry_func.hpp"
#include "hotkeys.h"
#include "vehicle_func.h"
#include "zoom_func.h"
#include "rail_gui.h"
#include "toolbar_gui.h"
#include "station_cmd.h"
#include "tunnelbridge_cmd.h"
#include "landscape_cmd.h"
#include "waypoint_cmd.h"
#include "rail_cmd.h"
#include "tile_cmd.h"
#include "timer/timer.h"
#include "timer/timer_game_calendar.h"
#include "picker_gui.h"

#include "station_map.h"
#include "tunnelbridge_map.h"

#include "mobile_build.h"
#include "mobile_gui.h"
#include "mobile_skin.h"
#include "mobile_icons.h"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "mobile_toolbar.h"

#include "widgets/rail_widget.h"

#include "table/strings.h"

#include "safeguards.h"


static RailType _cur_railtype;               ///< Rail type of the current build-rail toolbar.
static bool _remove_button_clicked;          ///< Flag whether 'remove' toggle-button is currently enabled
static DiagDirection _build_depot_direction; ///< Currently selected depot direction
static bool _convert_signal_button;          ///< convert signal button in the signal GUI pressed
static SignalVariant _cur_signal_variant;    ///< set the signal variant (for signal GUI)
static SignalType _cur_signal_type;          ///< set the signal type (for signal GUI)

struct WaypointPickerSelection {
	StationClassID sel_class; ///< Selected station class.
	uint16_t sel_type; ///< Selected station type within the class.
};
static WaypointPickerSelection _waypoint_gui; ///< Settings of the waypoint picker.

struct StationPickerSelection {
	StationClassID sel_class; ///< Selected station class.
	uint16_t sel_type; ///< Selected station type within the class.
	Axis axis; ///< Selected orientation of the station.
};
static StationPickerSelection _station_gui; ///< Settings of the station picker.


static void HandleStationPlacement(TileIndex start, TileIndex end);
static void ShowBuildTrainDepotPicker(Window *parent);
static void ShowBuildWaypointPicker(Window *parent);
static Window *ShowStationBuilder(Window *parent);
static void ShowSignalBuilder(Window *parent);

/**
 * Are all signal types (block, entry, exit and combo too) shown in the signal toolbar, or only path signals?
 * @return \c true for all of them.
 */
static bool ShowAllSignalTypes()
{
	/* The mobile layout has its own setting, showing all types by default (user decision, 30 Nov). */
	if (IsMobileLayout()) return _settings_client.gui.mobile_all_signals;
	return _settings_client.gui.signal_gui_mode == SIGNAL_GUI_ALL;
}

/**
 * Check whether a station type can be build.
 * @param statspec The specification of the station, or \c nullptr.
 * @return true if building is allowed.
 */
static bool IsStationAvailable(const StationSpec *statspec)
{
	if (statspec == nullptr || !statspec->callback_mask.Test(StationCallbackMask::Avail)) return true;

	uint16_t cb_res = GetStationCallback(CBID_STATION_AVAILABILITY, 0, 0, statspec, nullptr, INVALID_TILE);
	if (cb_res == CALLBACK_FAILED) return true;

	return Convert8bitBooleanCallback(statspec->grf_prop.grffile, CBID_STATION_AVAILABILITY, cb_res);
}

void CcPlaySound_CONSTRUCTION_RAIL(Commands, const CommandCost &result, TileIndex tile)
{
	if (result.Succeeded() && _settings_client.sound.confirm) SndPlayTileFx(SND_20_CONSTRUCTION_RAIL, tile);
}

static void GenericPlaceRail(TileIndex tile, Track track)
{
	if (_remove_button_clicked) {
		Command<Commands::RemoveRail>::Post(STR_ERROR_CAN_T_REMOVE_RAILROAD_TRACK, CcPlaySound_CONSTRUCTION_RAIL,
				tile, track);
	} else {
		Command<Commands::BuildRail>::Post(STR_ERROR_CAN_T_BUILD_RAILROAD_TRACK, CcPlaySound_CONSTRUCTION_RAIL,
				tile, _cur_railtype, track, _settings_client.gui.auto_remove_signals);
	}
}

/**
 * Try to add an additional rail-track at the entrance of a depot
 * @param tile  Tile to use for adding the rail-track
 * @param dir   Direction to check for already present tracks
 * @param track Track to add
 * @see CcRailDepot()
 */
static void PlaceExtraDepotRail(TileIndex tile, DiagDirection dir, Track track)
{
	if (GetRailTileType(tile) == RailTileType::Depot) return;
	if (GetRailTileType(tile) == RailTileType::Signals && !_settings_client.gui.auto_remove_signals) return;
	if (!GetTrackBits(tile).Any(DiagdirReachesTracks(dir))) return;

	Command<Commands::BuildRail>::Post(tile, _cur_railtype, track, _settings_client.gui.auto_remove_signals);
}

/** Additional pieces of track to add at the entrance of a depot. */
static constexpr std::array<DiagDirectionIndexArray<Track>, 3> _place_depot_extra_track{{
	{Track::Left,  Track::Upper, Track::Upper, Track::Right}, // First additional track for directions 0..3
	{Track::X,     Track::Y,     Track::X,     Track::Y},     // Second additional track
	{Track::Lower, Track::Left,  Track::Right, Track::Lower}, // Third additional track
}};

/** Direction to check for existing track pieces. */
static constexpr std::array<DiagDirectionIndexArray<DiagDirection>, 3> _place_depot_extra_dir{{
	{DiagDirection::SE, DiagDirection::SW, DiagDirection::SE, DiagDirection::SW}, // First additional track for directions 0..3
	{DiagDirection::SW, DiagDirection::NW, DiagDirection::NE, DiagDirection::SE}, // Second additional track
	{DiagDirection::NW, DiagDirection::NE, DiagDirection::NW, DiagDirection::NE}, // Third additional track
}};

void CcRailDepot(Commands, const CommandCost &result, TileIndex tile, RailType, DiagDirection dir)
{
	if (result.Failed()) return;

	if (_settings_client.sound.confirm) SndPlayTileFx(SND_20_CONSTRUCTION_RAIL, tile);
	/* The mobile layout keeps the tool, for the next depot is one tap away. */
	if (!_settings_client.gui.persistent_buildingtools && !IsMobileLayout()) ResetObjectToPlace();

	tile += TileOffsByDiagDir(dir);

	if (IsTileType(tile, TileType::Railway)) {
		PlaceExtraDepotRail(tile, _place_depot_extra_dir[0][dir], _place_depot_extra_track[0][dir]);

		/* Don't place the rail straight out of the depot of there is another depot across from it. */
		Tile double_depot_tile = tile + TileOffsByDiagDir(dir);
		bool is_double_depot = IsValidTile(double_depot_tile) && IsRailDepotTile(double_depot_tile);
		if (!is_double_depot) PlaceExtraDepotRail(tile, _place_depot_extra_dir[1][dir], _place_depot_extra_track[1][dir]);

		PlaceExtraDepotRail(tile, _place_depot_extra_dir[2][dir], _place_depot_extra_track[2][dir]);
	}
}

/**
 * Place a rail waypoint.
 * @param tile Position to start dragging a waypoint.
 */
static void PlaceRail_Waypoint(TileIndex tile)
{
	if (_remove_button_clicked) {
		VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_REMOVE_STATION);
		return;
	}

	Axis axis = GetAxisForNewRailWaypoint(tile);
	if (IsValidAxis(axis)) {
		/* Valid tile for waypoints */
		VpStartPlaceSizing(tile, axis == Axis::X ? VPM_X_LIMITED : VPM_Y_LIMITED, DDSP_BUILD_STATION);
		VpSetPlaceSizingLimit(_settings_game.station.station_spread);
	} else {
		/* Tile where we can't build rail waypoints. This is always going to fail,
		 * but provides the user with a proper error message. */
		Command<Commands::BuildRailWaypoint>::Post(STR_ERROR_CAN_T_BUILD_RAIL_WAYPOINT , tile, Axis::X, 1, 1, STAT_CLASS_WAYP, 0, StationID::Invalid(), false);
	}
}

void CcStation(Commands, const CommandCost &result, TileIndex tile)
{
	if (result.Failed()) return;

	if (_settings_client.sound.confirm) SndPlayTileFx(SND_20_CONSTRUCTION_RAIL, tile);
	/* Only close the station builder window if the default station and non persistent building is chosen. */
	if (_station_gui.sel_class == STAT_CLASS_DFLT && _station_gui.sel_type == 0 && !_settings_client.gui.persistent_buildingtools && !IsMobileLayout()) ResetObjectToPlace();
}

/**
 * Place a rail station.
 * @param tile Position to place or start dragging a station.
 */
static void PlaceRail_Station(TileIndex tile)
{
	if (_remove_button_clicked) {
		VpStartPlaceSizing(tile, VPM_X_AND_Y_LIMITED, DDSP_REMOVE_STATION);
		VpSetPlaceSizingLimit(-1);
	} else if (_settings_client.gui.station_dragdrop || IsMobileLayout()) {
		/* The mobile layout reviews every station; a tap becomes a footprint of the picker's size there. */
		VpStartPlaceSizing(tile, VPM_X_AND_Y_LIMITED, DDSP_BUILD_STATION);
		VpSetPlaceSizingLimit(_settings_game.station.station_spread);
	} else {
		int w = _settings_client.gui.station_numtracks;
		int h = _settings_client.gui.station_platlength;
		if (_station_gui.axis == Axis::X) std::swap(w, h);

		StationPickerSelection params = _station_gui;
		RailType rt = _cur_railtype;
		uint8_t numtracks = _settings_client.gui.station_numtracks;
		uint8_t platlength = _settings_client.gui.station_platlength;
		bool adjacent = IsCtrlPressed();

		auto proc = [=](bool test, StationID to_join) -> bool {
			if (test) {
				return Command<Commands::BuildRailStation>::Do(CommandFlagsToDCFlags(GetCommandFlags<Commands::BuildRailStation>()), tile, rt, params.axis, numtracks, platlength, params.sel_class, params.sel_type, StationID::Invalid(), adjacent).Succeeded();
			} else {
				return Command<Commands::BuildRailStation>::Post(STR_ERROR_CAN_T_BUILD_RAILROAD_STATION, CcStation, tile, rt, params.axis, numtracks, platlength, params.sel_class, params.sel_type, to_join, adjacent);
			}
		};

		ShowSelectStationIfNeeded(TileArea(tile, w, h), proc);
	}
}

/**
 * Mobile layout: does the signal tool convert existing signals ("Change existing signals")?
 * @return \c true when the picker is open with Change on.
 */
bool IsMobileSignalConvertOn()
{
	return _convert_signal_button && FindWindowById(WindowClass::BuildSignal, 0) != nullptr;
}

/**
 * Build a new signal or edit/remove a present signal, use CmdBuildSingleSignal() or CmdRemoveSingleSignal() in rail_cmd.cpp
 *
 * @param tile The tile where the signal will build or edit
 */
static void GenericPlaceSignals(TileIndex tile)
{
	TrackBits trackbits = TrackdirBitsToTrackBits(GetTileTrackStatus(tile, TransportType::Rail, RoadTramType::Invalid).trackdirs);

	if (trackbits.Any(TRACK_BIT_VERT)) { // N-S direction
		trackbits = (_tile_fract_coords.x <= _tile_fract_coords.y) ? Track::Right : Track::Left;
	}

	if (trackbits.Any(TRACK_BIT_HORZ)) { // E-W direction
		trackbits = (_tile_fract_coords.x + _tile_fract_coords.y <= 15) ? Track::Upper : Track::Lower;
	}

	Track track = FindFirstTrack(trackbits);

	if (_remove_button_clicked) {
		Command<Commands::RemoveSignal>::Post(STR_ERROR_CAN_T_REMOVE_SIGNALS_FROM, CcPlaySound_CONSTRUCTION_RAIL, tile, track);
	} else {
		/* Which signals should we cycle through? */
		bool tile_has_signal = IsPlainRailTile(tile) && IsValidTrack(track) && HasSignalOnTrack(tile, track);
		SignalType cur_signal_on_tile = tile_has_signal ? GetSignalType(tile, track) : _cur_signal_type;
		SignalType cycle_start;
		SignalType cycle_end;

		/* Start with the least restrictive case: the player wants to cycle through all signals they can see. */
		if (_settings_client.gui.cycle_signal_types == SIGNAL_CYCLE_ALL) {
			cycle_start = ShowAllSignalTypes() ? SignalType::Block : SignalType::Path;
			cycle_end = SignalType::PathOneWay;
		} else {
			/* Only cycle through signals of the same group (block or path) as the current signal on the tile. */
			if (cur_signal_on_tile <= SignalType::Combo) {
				/* Block signals only. */
				cycle_start = SignalType::Block;
				cycle_end = SignalType::Combo;
			} else {
				/* Path signals only. */
				cycle_start = SignalType::Path;
				cycle_end = SignalType::PathOneWay;
			}
		}

		if (FindWindowById(WindowClass::BuildSignal, 0) != nullptr) {
			/* signal GUI is used */
			Command<Commands::BuildSignal>::Post(_convert_signal_button ? STR_ERROR_SIGNAL_CAN_T_CONVERT_SIGNALS_HERE : STR_ERROR_CAN_T_BUILD_SIGNALS_HERE, CcPlaySound_CONSTRUCTION_RAIL,
				tile, track, _cur_signal_type, _cur_signal_variant, _convert_signal_button, false, IsCtrlPressed(), cycle_start, cycle_end, 0, 0);
		} else {
			SignalVariant sigvar = TimerGameCalendar::year < _settings_client.gui.semaphore_build_before ? SignalVariant::Semaphore : SignalVariant::Electric;
			Command<Commands::BuildSignal>::Post(STR_ERROR_CAN_T_BUILD_SIGNALS_HERE, CcPlaySound_CONSTRUCTION_RAIL,
				tile, track, _settings_client.gui.default_signal_type, sigvar, false, false, IsCtrlPressed(), cycle_start, cycle_end, 0, 0);

		}
	}
}

/**
 * Start placing a rail bridge.
 * @param tile Position of the first tile of the bridge.
 * @param w    Rail toolbar window.
 */
static void PlaceRail_Bridge(TileIndex tile, Window *w)
{
	if (IsBridgeTile(tile)) {
		TileIndex other_tile = GetOtherTunnelBridgeEnd(tile);
		Point pt = {0, 0};
		w->OnPlaceMouseUp(VPM_X_OR_Y, DDSP_BUILD_BRIDGE, pt, other_tile, tile);
	} else {
		VpStartPlaceSizing(tile, VPM_X_OR_Y, DDSP_BUILD_BRIDGE);
	}
}

/**
 * Command callback for building a tunnel.
 * @param result The result of the command.
 * @param tile The tile where the command was executed on.
 */
void CcBuildRailTunnel(Commands, const CommandCost &result, TileIndex tile)
{
	if (result.Succeeded()) {
		if (_settings_client.sound.confirm) SndPlayTileFx(SND_20_CONSTRUCTION_RAIL, tile);
		if (!_settings_client.gui.persistent_buildingtools) ResetObjectToPlace();
	} else {
		SetRedErrorSquare(_build_tunnel_endtile);
	}
}

/**
 * Get the rail type of the rail toolbar.
 * @return The rail type being built.
 */
RailType GetCurrentRailType()
{
	return _cur_railtype;
}

/**
 * Is the rail toolbar in remove mode?
 * @return \c true when building tools remove instead.
 */
bool IsRailRemoveModeActive()
{
	return _remove_button_clicked;
}

/**
 * Switch the rail toolbar's remove mode without touching its buttons; used to replay a selection
 * in review in the mode it was made in.
 * @param remove Whether building tools remove instead.
 */
void SetRailRemoveMode(bool remove)
{
	_remove_button_clicked = remove;
}

/**
 * Size of the station footprint the picker describes, in map directions.
 * @param[out] x Tiles along the map's X axis.
 * @param[out] y Tiles along the map's Y axis.
 */
void GetRailStationFootprintSize(uint &x, uint &y)
{
	x = _settings_client.gui.station_numtracks;
	y = _settings_client.gui.station_platlength;
	if (_station_gui.axis == Axis::X) std::swap(x, y);
}

/**
 * Convert a station footprint to tracks and platform length, for the picker's orientation.
 * @param x Tiles along the map's X axis.
 * @param y Tiles along the map's Y axis.
 * @param[out] tracks Number of tracks.
 * @param[out] length Platform length.
 */
void GetRailStationTracksAndLength(uint x, uint y, uint &tracks, uint &length)
{
	tracks = x;
	length = y;
	if (_station_gui.axis == Axis::X) std::swap(tracks, length);
}

/**
 * Make the picker match a dragged station footprint, when the picker's buttons can show it.
 * @param x Tiles along the map's X axis.
 * @param y Tiles along the map's Y axis.
 */
void SetRailStationSizeFromFootprint(uint x, uint y)
{
	uint tracks, length;
	GetRailStationTracksAndLength(x, y, tracks, length);
	if (tracks <= 7 && length <= 7) {
		_settings_client.gui.station_numtracks = tracks;
		_settings_client.gui.station_platlength = length;
	}
	InvalidateWindowData(WindowClass::BuildStation, TransportType::Rail);
}

/** @return The direction new depots face. */
DiagDirection GetRailDepotDirection()
{
	return _build_depot_direction;
}

/**
 * Build a rail depot (or, under an estimating #CommandResultCapture, test it).
 * @param tile The tile.
 * @param dir The direction its entrance faces.
 */
void PostRailDepot(TileIndex tile, DiagDirection dir)
{
	_build_depot_direction = dir;
	Command<Commands::BuildRailDepot>::Post(STR_ERROR_CAN_T_BUILD_TRAIN_DEPOT, CcRailDepot, tile, _cur_railtype, dir);
}

/**
 * Build a rail tunnel from a tile, as the tunnel tool does.
 * @param tile The tunnel entrance.
 */
/** @return The rail type of the rail toolbar (for the bridges the mobile layout offers). */
uint8_t GetMobileRailToolbarType()
{
	return _cur_railtype;
}

/**
 * Lay a line of track in parts: plain track, and bridges where the mobile layout offered them (round 9 design, 6).
 * Removing takes the track up and clears the bridges.
 * @param parts The parts, in order along the line.
 * @param track The track of the plain parts.
 * @param remove Remove instead of build (Undo).
 */
void PostMobileRailLine(std::span<const MobileLinePart> parts, uint8_t track, bool remove)
{
	for (const MobileLinePart &part : parts) {
		if (part.bridge) {
			if (remove) {
				Command<Commands::LandscapeClear>::Post(STR_ERROR_CAN_T_CLEAR_THIS_AREA, part.from);
			} else {
				Command<Commands::BuildBridge>::Post(STR_ERROR_CAN_T_BUILD_BRIDGE_HERE, CcBuildBridge, part.to, part.from, TransportType::Rail, part.bridge_type, _cur_railtype, INVALID_ROADTYPE);
			}
		} else if (remove) {
			Command<Commands::RemoveRailLong>::Post(STR_ERROR_CAN_T_REMOVE_RAILROAD_TRACK, CcPlaySound_CONSTRUCTION_RAIL, part.to, part.from, static_cast<Track>(track));
		} else {
			Command<Commands::BuildRailLong>::Post(STR_ERROR_CAN_T_BUILD_RAILROAD_TRACK, CcPlaySound_CONSTRUCTION_RAIL, part.to, part.from, _cur_railtype, static_cast<Track>(track), _settings_client.gui.auto_remove_signals, false);
		}
	}
}

void PostRailTunnel(TileIndex tile)
{
	Command<Commands::BuildTunnel>::Post(STR_ERROR_CAN_T_BUILD_TUNNEL_HERE, CcBuildRailTunnel, tile, TransportType::Rail, _cur_railtype, INVALID_ROADTYPE);
}

/**
 * Toggles state of the Remove button of Build rail toolbar
 * @param w window the button belongs to
 */
static void ToggleRailButton_Remove(Window *w)
{
	CloseWindowById(WindowClass::JoinStation, 0);
	w->ToggleWidgetLoweredState(WID_RAT_REMOVE);
	w->SetWidgetDirty(WID_RAT_REMOVE);
	_remove_button_clicked = w->IsWidgetLowered(WID_RAT_REMOVE);
	SetSelectionRed(_remove_button_clicked);
}

/**
 * Updates the Remove button because of Ctrl state change
 * @param w window the button belongs to
 * @return true iff the remove button was changed
 */
static bool RailToolbar_CtrlChanged(Window *w)
{
	if (w->IsWidgetDisabled(WID_RAT_REMOVE)) return false;

	/* allow ctrl to switch remove mode only for these widgets */
	for (WidgetID i = WID_RAT_BUILD_NS; i <= WID_RAT_BUILD_STATION; i++) {
		if ((i <= WID_RAT_AUTORAIL || i >= WID_RAT_BUILD_WAYPOINT) && w->IsWidgetLowered(i)) {
			ToggleRailButton_Remove(w);
			return true;
		}
	}

	return false;
}


/**
 * The "remove"-button click proc of the build-rail toolbar.
 * @param w Build-rail toolbar window
 * @see BuildRailToolbarWindow::OnClick()
 */
static void BuildRailClick_Remove(Window *w)
{
	if (w->IsWidgetDisabled(WID_RAT_REMOVE)) return;
	ToggleRailButton_Remove(w);
	SndClickBeep();

	/* handle station builder */
	if (w->IsWidgetLowered(WID_RAT_BUILD_STATION)) {
		if (_remove_button_clicked) {
			/* starting drag & drop remove */
			if (!_settings_client.gui.station_dragdrop) {
				SetTileSelectSize(1, 1);
			} else {
				VpSetPlaceSizingLimit(-1);
			}
		} else {
			/* starting station build mode */
			if (!_settings_client.gui.station_dragdrop) {
				int x = _settings_client.gui.station_numtracks;
				int y = _settings_client.gui.station_platlength;
				if (_station_gui.axis == Axis::X) std::swap(x, y);
				SetTileSelectSize(x, y);
			} else {
				VpSetPlaceSizingLimit(_settings_game.station.station_spread);
			}
		}
	}
}

static void DoRailroadTrack(Track track)
{
	if (_remove_button_clicked) {
		Command<Commands::RemoveRailLong>::Post(STR_ERROR_CAN_T_REMOVE_RAILROAD_TRACK, CcPlaySound_CONSTRUCTION_RAIL,
				TileVirtXY(_thd.selend.x, _thd.selend.y), TileVirtXY(_thd.selstart.x, _thd.selstart.y), track);
	} else {
		Command<Commands::BuildRailLong>::Post(STR_ERROR_CAN_T_BUILD_RAILROAD_TRACK, CcPlaySound_CONSTRUCTION_RAIL,
				TileVirtXY(_thd.selend.x, _thd.selend.y), TileVirtXY(_thd.selstart.x, _thd.selstart.y),  _cur_railtype, track, _settings_client.gui.auto_remove_signals, false);
	}
}

static void HandleAutodirPlacement()
{
	Track trackstat = static_cast<Track>( _thd.drawstyle & HT_DIR_MASK); // 0..5

	if (_thd.drawstyle & HT_RAIL) { // one tile case
		GenericPlaceRail(TileVirtXY(_thd.selend.x, _thd.selend.y), trackstat);
		return;
	}

	DoRailroadTrack(trackstat);
}

/**
 * Build new signals or remove signals or (if only one tile marked) edit a signal.
 *
 * If one tile marked abort and use GenericPlaceSignals()
 * else use CmdBuildSingleSignal() or CmdRemoveSingleSignal() in rail_cmd.cpp to build many signals
 */
static void HandleAutoSignalPlacement()
{
	Track track = static_cast<Track>(_thd.drawstyle & HT_DIR_MASK); // 0..5

	if ((_thd.drawstyle & HT_DRAG_MASK) == HT_RECT) { // one tile case
		GenericPlaceSignals(TileVirtXY(_thd.selend.x, _thd.selend.y));
		return;
	}

	/* _settings_client.gui.drag_signals_density is given as a parameter such that each user
	 * in a network game can specify their own signal density */
	if (_remove_button_clicked) {
		Command<Commands::RemoveSignalLong>::Post(STR_ERROR_CAN_T_REMOVE_SIGNALS_FROM, CcPlaySound_CONSTRUCTION_RAIL,
				TileVirtXY(_thd.selstart.x, _thd.selstart.y), TileVirtXY(_thd.selend.x, _thd.selend.y), track, IsCtrlPressed());
	} else {
		bool sig_gui = FindWindowById(WindowClass::BuildSignal, 0) != nullptr;
		SignalType sigtype = sig_gui ? _cur_signal_type : _settings_client.gui.default_signal_type;
		SignalVariant sigvar = sig_gui ? _cur_signal_variant : (TimerGameCalendar::year < _settings_client.gui.semaphore_build_before ? SignalVariant::Semaphore : SignalVariant::Electric);
		/* The mobile picker's "Change existing signals" converts every signal on the dragged stretch. */
		bool convert = IsMobileLayout() && sig_gui && _convert_signal_button;
		Command<Commands::BuildSignalLong>::Post(convert ? STR_ERROR_SIGNAL_CAN_T_CONVERT_SIGNALS_HERE : STR_ERROR_CAN_T_BUILD_SIGNALS_HERE, CcPlaySound_CONSTRUCTION_RAIL,
				TileVirtXY(_thd.selstart.x, _thd.selstart.y), TileVirtXY(_thd.selend.x, _thd.selend.y), track, sigtype, sigvar, convert, IsCtrlPressed(), !_settings_client.gui.drag_signals_fixed_distance, _settings_client.gui.drag_signals_density);
	}
}


/** Rail toolbar management class. */
static void ShowMobileRailMoreFlyout(struct BuildRailToolbarWindow *toolbar);

struct BuildRailToolbarWindow : Window {
	RailType railtype = INVALID_RAILTYPE; ///< Rail type to build.
	WidgetID last_user_action = INVALID_WIDGET; ///< Last started user action.
	const bool mobile; ///< Whether this is the mobile layout of the toolbar.
	const bool landscape; ///< For the mobile layout: whether this is the landscape (one row) layout.
	bool tools_hidden = false; ///< For the mobile layout: a sheet hides the tools and nothing is in progress.

	/** The tools that the mobile layout keeps in its More flyout, in that flyout's order. */
	/* No one-direction track tools: tapping a tile again changes the piece (round 10 design, 4). Their buttons stay,
	 * hidden, for the hotkeys. */
	static inline const WidgetID more_tools_landscape[] = {WID_RAT_CURVE, WID_RAT_BUILD_WAYPOINT, WID_RAT_REMOVE, WID_RAT_CONVERT_RAIL};
	static inline const WidgetID more_tools_portrait[] = {WID_RAT_CURVE, WID_RAT_BUILD_BRIDGE, WID_RAT_BUILD_TUNNEL, WID_RAT_BUILD_WAYPOINT, WID_RAT_DEMOLISH, WID_RAT_REMOVE, WID_RAT_CONVERT_RAIL};

	BuildRailToolbarWindow(WindowDesc &desc, RailType railtype, bool mobile = false, bool landscape = false) : Window(desc), railtype(railtype), mobile(mobile), landscape(landscape)
	{
		this->CreateNestedTree();
		if (mobile) this->GetWidget<NWidgetStacked>(WID_RAT_SEL_HIDDEN)->SetDisplayedPlane(SZSP_NONE);
		this->FinishInitNested(TransportType::Rail);
		this->DisableWidget(WID_RAT_REMOVE);
		this->OnInvalidateData();

		if (mobile) {
			this->UpdateMobileHint();
		} else if (_settings_client.gui.link_terraform_toolbar) {
			ShowTerraformToolbar(this);
		}
	}

	void Close([[maybe_unused]] int data = 0) override
	{
		if (this->IsWidgetLowered(WID_RAT_BUILD_STATION)) SetViewportCatchmentStation(nullptr, true);
		if (this->IsWidgetLowered(WID_RAT_BUILD_WAYPOINT)) SetViewportCatchmentWaypoint(nullptr, true);
		if (_settings_client.gui.link_terraform_toolbar) CloseWindowById(WindowClass::ScenarioGenerateLandscape, 0, false);
		CloseWindowById(WindowClass::JoinStation, 0);
		CloseWindowById(WindowClass::MobileRailMore, 0);
		this->Window::Close();
		/* Give the dock its place back. */
		if (this->mobile) RelocateMobileWindows();
	}

	/**
	 * The tools in the mobile layout's More flyout.
	 * @return The tools.
	 */
	std::span<const WidgetID> GetMoreTools() const
	{
		if (this->landscape) return this->more_landscape_now;
		return more_tools_portrait;
	}

	uint optional_hidden = 0; ///< Landscape: how many of Bridge, Tunnel, Demolish are in More (from the end).
	std::vector<WidgetID> more_landscape_now{std::begin(more_tools_landscape), std::end(more_tools_landscape)}; ///< Landscape: More's tools now.

	/**
	 * Landscape: move Demolish, Tunnel, then Bridge into More until the toolbar fits a width with the status line
	 * at least 140 wide (round 8 design, 1.2).
	 * @param width The width the toolbar gets.
	 */
	void FitMobileTools(int width)
	{
		if (!this->mobile || !this->landscape) return;
		static constexpr WidgetID selections[] = {WID_RAT_SEL_OPT_BRIDGE, WID_RAT_SEL_OPT_TUNNEL, WID_RAT_SEL_OPT_DEMOLISH};
		static constexpr WidgetID tools[] = {WID_RAT_BUILD_BRIDGE, WID_RAT_BUILD_TUNNEL, WID_RAT_DEMOLISH};
		uint hidden = 0;
		for (; hidden <= std::size(selections); hidden++) {
			for (uint i = 0; i < std::size(selections); i++) {
				this->GetWidget<NWidgetStacked>(selections[i])->SetDisplayedPlane(i + hidden >= std::size(selections) ? SZSP_NONE : 0);
			}
			this->nested_root->SetupSmallestSize(this);
			if (static_cast<int>(this->nested_root->smallest_x) <= width || hidden == std::size(selections)) break;
		}
		if (hidden == this->optional_hidden) return;
		this->optional_hidden = hidden;
		this->more_landscape_now.assign(std::end(tools) - hidden, std::end(tools));
		this->more_landscape_now.insert(this->more_landscape_now.end(), std::begin(more_tools_landscape), std::end(more_tools_landscape));
		CloseWindowById(WindowClass::MobileRailMore, 0);
		this->ReInit();
	}

	/**
	 * The icon of a tool, as its toolbar button shows it.
	 * @param tool The tool.
	 * @return Its sprite.
	 */
	SpriteID GetToolSprite(WidgetID tool) const
	{
		const RailTypeInfo *rti = GetRailTypeInfo(this->railtype);
		switch (tool) {
			case WID_RAT_BUILD_NS: return rti->gui_sprites.build_ns_rail;
			case WID_RAT_BUILD_X: return rti->gui_sprites.build_x_rail;
			case WID_RAT_BUILD_EW: return rti->gui_sprites.build_ew_rail;
			case WID_RAT_BUILD_Y: return rti->gui_sprites.build_y_rail;
			case WID_RAT_CONVERT_RAIL: return rti->gui_sprites.convert_rail;
			case WID_RAT_BUILD_TUNNEL: return rti->gui_sprites.build_tunnel;
			case WID_RAT_BUILD_WAYPOINT: return SPR_IMG_WAYPOINT;
			case WID_RAT_BUILD_BRIDGE: return SPR_IMG_BRIDGE;
			case WID_RAT_REMOVE: return SPR_IMG_REMOVE;
			case WID_RAT_DEMOLISH: return SPR_IMG_DYNAMITE;
			default: return SPR_IMG_AUTORAIL;
		}
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		/* The mobile toolbar reaches the bottom edge of the screen; this spacer fills the inset there. */
		if (widget == WID_RAT_GAP_BOTTOM) size = {0, static_cast<uint>(GetMobileEdgeGaps().bottom)};
		FitMobileToolLabel(this, widget, size);
	}

	/** Show the hint of the selected tool in the status line. */
	void UpdateMobileHint()
	{
		if (!this->mobile) return;
		StringID hint = STR_MOBILE_BUILD_HINT_PICK_TOOL;
		if (_thd.GetCallbackWnd() == this) {
			switch (this->last_user_action) {
				case WID_RAT_BUILD_NS:
				case WID_RAT_BUILD_X:
				case WID_RAT_BUILD_EW:
				case WID_RAT_BUILD_Y:
				case WID_RAT_AUTORAIL: hint = _remove_button_clicked ? STR_MOBILE_BUILD_HINT_REMOVE_TRACK : STR_MOBILE_BUILD_HINT_TRACK; break;
				case WID_RAT_DEMOLISH: hint = STR_MOBILE_BUILD_HINT_DEMOLISH; break;
				case WID_RAT_CURVE: hint = STR_MOBILE_BUILD_HINT_CURVE; break;
				case WID_RAT_BUILD_BRIDGE: hint = STR_MOBILE_BUILD_HINT_BRIDGE; break;
				case WID_RAT_BUILD_TUNNEL: hint = STR_MOBILE_BUILD_HINT_TUNNEL; break;
				case WID_RAT_CONVERT_RAIL: hint = STR_MOBILE_BUILD_HINT_CONVERT; break;
				case WID_RAT_BUILD_DEPOT: hint = STR_MOBILE_BUILD_HINT_DEPOT; break;
				case WID_RAT_BUILD_WAYPOINT: hint = STR_MOBILE_BUILD_HINT_WAYPOINT; break;
				case WID_RAT_BUILD_STATION: hint = STR_MOBILE_BUILD_HINT_STATION; break;
				case WID_RAT_BUILD_SIGNALS: hint = _remove_button_clicked ? STR_MOBILE_BUILD_HINT_REMOVE_SIGNALS : STR_MOBILE_BUILD_HINT_SIGNALS; break;
				default: break;
			}
		}
		if (hint != STR_MOBILE_BUILD_HINT_PICK_TOOL) NoteMobileRecentTool(this, this->last_user_action);
		MobileBuildSetToolHint(hint, GetMobileToolLabel(this, this->last_user_action));
	}

	/**
	 * What confirming does with the selected tool, for the confirm button while nothing is in review.
	 * @return The kind of construction.
	 */
	MobileBuildKind GetToolKind() const
	{
		if (GetMobileBuildState() == MobileBuildState::Pending) return GetMobileBuildKind();
		if (_thd.GetCallbackWnd() != this) return MobileBuildKind::Build;
		switch (this->last_user_action) {
			case WID_RAT_DEMOLISH: return MobileBuildKind::Demolish;
			case WID_RAT_CONVERT_RAIL: return MobileBuildKind::Convert;
			default: return _remove_button_clicked ? MobileBuildKind::Remove : MobileBuildKind::Build;
		}
	}

	/** Update the mobile layout's status line, Cancel, Build/Undo and More buttons to the state of the review. */
	void UpdateMobileWidgets()
	{
		MobileBuildState state = GetMobileBuildState();
		/* While a picker fills the sheet slot, the toolbar shows only its status line, Cancel and Build. */
		bool picker_open = FindWindowById(WindowClass::BuildStation, TransportType::Rail) != nullptr || FindWindowById(WindowClass::BuildSignal, TransportType::Rail) != nullptr;
		bool picking = state == MobileBuildState::BridgePicking || picker_open;
		/* In landscape the tools don't fit beside an open sheet either (an info window, say). */
		if (this->landscape && IsMobileSheetOpen()) picking = true;
		/* ...and with no tool or selection either, offer to bring the tools back rather than a dead Cancel and Build. */
		this->tools_hidden = picking && state == MobileBuildState::Idle && _thd.GetCallbackWnd() != this && !picker_open;
		DiagDirection depot_dir;
		bool depot_pending = state == MobileBuildState::Pending && GetMobileBuildDepotArrow(GetMobileBuildPendingTile(), depot_dir);

		bool reinit = false;
		auto set_plane = [&](WidgetID widget, int plane) {
			NWidgetStacked *sel = this->GetWidget<NWidgetStacked>(widget);
			if (sel->shown_plane == plane) return;
			sel->SetDisplayedPlane(plane);
			reinit = true;
		};
		/* Portrait stacks the tool row under row A: hidden, it must still resize horizontally (SZSP_HORIZONTAL). */
		set_plane(WID_RAT_SEL_TOOLS, picking ? (this->landscape ? SZSP_NONE : SZSP_HORIZONTAL) : 0);
		set_plane(WID_RAT_SEL_CONFIRM, this->tools_hidden ? 2 : (MobileBuildHasUndo() ? 1 : (state == MobileBuildState::BridgePicking ? SZSP_NONE : 0)));
		set_plane(WID_RAT_SEL_CANCEL, this->tools_hidden ? SZSP_NONE : 0);
		set_plane(WID_RAT_SEL_ROTATE, depot_pending ? 0 : SZSP_NONE);

		MobileBuildKind kind = this->GetToolKind();
		NWidgetCore *confirm = this->GetWidget<NWidgetCore>(WID_RAT_CONFIRM);
		StyleMobileBuildConfirm(confirm, kind);
		this->SetWidgetDisabledState(WID_RAT_CONFIRM, !MobileBuildCanConfirm());
		/* Cancel drops the selection in review, or else the selected tool. */
		this->SetWidgetDisabledState(WID_RAT_CANCEL, !MobileBuildCanCancel() && _thd.GetCallbackWnd() != this);

		auto more = this->GetMoreTools();
		this->SetWidgetLoweredState(WID_RAT_MORE, std::ranges::find(more, this->last_user_action) != more.end() && this->IsWidgetLowered(this->last_user_action));

		if (reinit) {
			this->ReInit();
			RelocateMobileWindows();
		}
		this->SetDirty();
	}

	/** List of widgets to be disabled if infrastructure limit prevents building. */
	static inline const std::initializer_list<WidgetID> can_build_widgets = {
		WID_RAT_BUILD_NS, WID_RAT_BUILD_X, WID_RAT_BUILD_EW, WID_RAT_BUILD_Y, WID_RAT_AUTORAIL,
		WID_RAT_BUILD_DEPOT, WID_RAT_BUILD_WAYPOINT, WID_RAT_BUILD_STATION, WID_RAT_BUILD_SIGNALS,
		WID_RAT_BUILD_BRIDGE, WID_RAT_BUILD_TUNNEL, WID_RAT_CONVERT_RAIL,
	};

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;

		if (this->mobile) this->UpdateMobileWidgets();

		if (_cur_railtype != this->railtype) {
			this->ModifyRailType(_cur_railtype);

			/* Update cursor and all sub windows. */
			if (_thd.GetCallbackWnd() == this) SetCursor(this->GetCursorForWidget(this->last_user_action), PAL_NONE);
			for (WindowClass cls : {WindowClass::BuildStation, WindowClass::BuildSignal, WindowClass::BuildWaypoint, WindowClass::BuildDepot}) {
				SetWindowDirty(cls, TransportType::Rail);
			}
		}

		if (!ValParamRailType(this->railtype)) {
			/* Close toolbar if rail type is not available. */
			this->Close();
			return;
		}

		bool can_build = CanBuildVehicleInfrastructure(VehicleType::Train);
		for (const WidgetID widget : can_build_widgets) this->SetWidgetDisabledState(widget, !can_build);
		if (!can_build) {
			CloseWindowById(WindowClass::BuildSignal, TransportType::Rail);
			CloseWindowById(WindowClass::BuildStation, TransportType::Rail);
			CloseWindowById(WindowClass::BuildDepot, TransportType::Rail);
			CloseWindowById(WindowClass::BuildWaypoint, TransportType::Rail);
			CloseWindowById(WindowClass::JoinStation, 0);
		}
	}

	bool OnTooltip([[maybe_unused]] Point pt, WidgetID widget, TooltipCloseCondition close_cond) override
	{
		bool can_build = CanBuildVehicleInfrastructure(VehicleType::Train);
		if (can_build) return false;

		if (std::ranges::find(can_build_widgets, widget) == std::end(can_build_widgets)) return false;

		GuiShowTooltips(this, GetEncodedString(STR_TOOLBAR_DISABLED_NO_VEHICLE_AVAILABLE), close_cond);
		return true;
	}

	void OnInit() override
	{
		/* Configure the rail toolbar for the railtype. */
		const RailTypeInfo *rti = GetRailTypeInfo(this->railtype);
		this->GetWidget<NWidgetCore>(WID_RAT_BUILD_NS)->SetSprite(rti->gui_sprites.build_ns_rail);
		this->GetWidget<NWidgetCore>(WID_RAT_BUILD_X)->SetSprite(rti->gui_sprites.build_x_rail);
		this->GetWidget<NWidgetCore>(WID_RAT_BUILD_EW)->SetSprite(rti->gui_sprites.build_ew_rail);
		this->GetWidget<NWidgetCore>(WID_RAT_BUILD_Y)->SetSprite(rti->gui_sprites.build_y_rail);
		this->GetWidget<NWidgetCore>(WID_RAT_AUTORAIL)->SetSprite(rti->gui_sprites.auto_rail);
		this->GetWidget<NWidgetCore>(WID_RAT_BUILD_DEPOT)->SetSprite(rti->gui_sprites.build_depot);
		this->GetWidget<NWidgetCore>(WID_RAT_CONVERT_RAIL)->SetSprite(rti->gui_sprites.convert_rail);
		this->GetWidget<NWidgetCore>(WID_RAT_BUILD_TUNNEL)->SetSprite(rti->gui_sprites.build_tunnel);
	}


	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget == WID_RAT_CATEGORY) OnMobileTypeChipSelect(index, false);
		if (widget == WID_RAT_STATUS) MobileBuildSetTrackPiece(index); // The long-press piece menu.
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		switch (widget) {
			case WID_RAT_CATEGORY: {
				const RailTypeInfo *rti = GetRailTypeInfo(this->railtype);
				DrawMobileTypeChip(r, STR_MOBILE_CHIP_RAIL_TYPE, rti->gui_sprites.build_x_rail, GetString(rti->strings.name));
				break;
			}
			case WID_RAT_STATUS: {
				DrawMobileToolbarStatus(r, this->tools_hidden);
				break;
			}

			case WID_RAT_MORE: {
				/* The tool chosen from the flyout with its name, or "..." and "More" while none is. */
				if (this->IsWidgetLowered(widget)) {
					DrawMobileIconButton(r, this->GetToolSprite(this->last_user_action), GetMobileToolLabel(this, this->last_user_action), true, false, FontSize::Normal, this->last_user_action == WID_RAT_CURVE ? "curve" : "");
				} else {
					DrawMobileMoreButton(r);
				}
				break;
			}
		}
	}

	/**
	 * Switch to another rail type.
	 * @param railtype New rail type.
	 */
	void ModifyRailType(RailType railtype)
	{
		this->railtype = railtype;
		this->ReInit();
		MobileBuildReestimate();
	}

	void UpdateRemoveWidgetStatus(WidgetID clicked_widget)
	{
		switch (clicked_widget) {
			case WID_RAT_REMOVE:
				/* If it is the removal button that has been clicked, do nothing,
				 * as it is up to the other buttons to drive removal status */
				return;

			case WID_RAT_BUILD_NS:
			case WID_RAT_BUILD_X:
			case WID_RAT_BUILD_EW:
			case WID_RAT_BUILD_Y:
			case WID_RAT_AUTORAIL:
			case WID_RAT_BUILD_WAYPOINT:
			case WID_RAT_BUILD_STATION:
			case WID_RAT_BUILD_SIGNALS:
				/* Removal button is enabled only if the rail/signal/waypoint/station
				 * button is still lowered.  Once raised, it has to be disabled */
				this->SetWidgetDisabledState(WID_RAT_REMOVE, !this->IsWidgetLowered(clicked_widget));
				break;

			default:
				/* When any other buttons than rail/signal/waypoint/station, raise and
				 * disable the removal button */
				this->DisableWidget(WID_RAT_REMOVE);
				this->RaiseWidget(WID_RAT_REMOVE);
				break;
		}
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		if (widget == WID_RAT_UNDO) {
			/* Removing track refunds part of its cost; show that as a gain rather than a negative cost. */
			Money cost = GetMobileBuildUndoCost();
			return GetMobileUndoLabel(cost);
		}
		if (widget == WID_RAT_CAPTION) {
			const RailTypeInfo *rti = GetRailTypeInfo(this->railtype);
			if (rti->max_speed > 0) {
				return GetString(STR_TOOLBAR_RAILTYPE_VELOCITY, rti->strings.toolbar_caption, PackVelocity(rti->max_speed, VehicleType::Train));
			}
			return GetString(rti->strings.toolbar_caption);
		}

		return this->Window::GetWidgetString(widget, stringid);
	}

	/**
	 * Returns corresponding cursor for provided button.
	 * @param widget Widget ID of the button.
	 * @return Corresponding cursor ID.
	 */
	CursorID GetCursorForWidget(WidgetID widget)
	{
		switch (widget) {
			case WID_RAT_BUILD_NS: return GetRailTypeInfo(_cur_railtype)->cursor.rail_ns;
			case WID_RAT_BUILD_X: return GetRailTypeInfo(_cur_railtype)->cursor.rail_swne;
			case WID_RAT_BUILD_EW: return GetRailTypeInfo(_cur_railtype)->cursor.rail_ew;
			case WID_RAT_BUILD_Y: return GetRailTypeInfo(_cur_railtype)->cursor.rail_nwse;
			case WID_RAT_AUTORAIL: return GetRailTypeInfo(_cur_railtype)->cursor.autorail;
			case WID_RAT_CURVE: return GetRailTypeInfo(_cur_railtype)->cursor.autorail;
			case WID_RAT_DEMOLISH: return ANIMCURSOR_DEMOLISH;
			case WID_RAT_BUILD_DEPOT: return GetRailTypeInfo(_cur_railtype)->cursor.depot;
			case WID_RAT_BUILD_WAYPOINT: return SPR_CURSOR_WAYPOINT;
			case WID_RAT_BUILD_STATION: return SPR_CURSOR_RAIL_STATION;
			case WID_RAT_BUILD_SIGNALS: return ANIMCURSOR_BUILDSIGNALS;
			case WID_RAT_BUILD_BRIDGE: return SPR_CURSOR_BRIDGE;
			case WID_RAT_BUILD_TUNNEL: return GetRailTypeInfo(_cur_railtype)->cursor.tunnel;
			case WID_RAT_CONVERT_RAIL: return GetRailTypeInfo(_cur_railtype)->cursor.convert;
			default: NOT_REACHED();
		}
	}

	/**
	 * Returns corresponding high light style for provided button.
	 * @param widget Widget ID of the button.
	 * @return Corresponding high light style.
	 */
	HighLightStyle GetHighLightStyleForWidget(WidgetID widget)
	{
		switch (widget) {
			case WID_RAT_BUILD_NS: return HT_LINE | HT_DIR_VL;
			case WID_RAT_BUILD_X: return HT_LINE | HT_DIR_X;
			case WID_RAT_BUILD_EW: return HT_LINE | HT_DIR_HL;
			case WID_RAT_BUILD_Y: return HT_LINE | HT_DIR_Y;
			case WID_RAT_AUTORAIL: return HT_RAIL;
			case WID_RAT_CURVE: return HT_RECT;
			case WID_RAT_DEMOLISH: return HT_RECT | HT_DIAGONAL;
			case WID_RAT_BUILD_DEPOT: return HT_RECT;
			case WID_RAT_BUILD_WAYPOINT: return HT_RECT;
			case WID_RAT_BUILD_STATION: return HT_RECT;
			case WID_RAT_BUILD_SIGNALS: return HT_RECT;
			case WID_RAT_BUILD_BRIDGE: return HT_RECT;
			case WID_RAT_BUILD_TUNNEL: return HT_SPECIAL;
			case WID_RAT_CONVERT_RAIL: return HT_RECT | HT_DIAGONAL;
			default: NOT_REACHED();
		}
	}


	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget < WID_RAT_BUILD_NS) return;

		switch (widget) {
			case WID_RAT_CATEGORY: ShowMobileTypeChipDropdown(this, widget, false, RoadTramType::Road); return;
			case WID_RAT_MORE: ShowMobileRailMoreFlyout(this); return;
			case WID_RAT_CANCEL:
				if (MobileBuildCanCancel()) {
					MobileBuildCancel();
				} else if (_thd.GetCallbackWnd() == this) {
					ResetObjectToPlace();
				}
				return;
			case WID_RAT_CONFIRM: MobileBuildConfirm(); return;
			case WID_RAT_UNDO: MobileBuildUndo(); return;
			case WID_RAT_ROTATE: MobileBuildRotateDepot(); return;
			case WID_RAT_SHOW_TOOLS: CloseMobileSheetPublic(); return;
			case WID_RAT_EXIT: this->Close(); return;
			case WID_RAT_STATUS: MobileBuildStatusClicked(); return;
			default: break;
		}

		_remove_button_clicked = false;

		if (widget == WID_RAT_REMOVE) {
			BuildRailClick_Remove(this);
			if (IsCtrlPressed()) RailToolbar_CtrlChanged(this);
			MobileBuildReestimate();
			this->UpdateMobileHint();
			return;
		}

		this->last_user_action = widget;
		bool started = HandlePlacePushButton(this, widget, this->GetCursorForWidget(widget), this->GetHighLightStyleForWidget(widget));

		switch (widget) {
			case WID_RAT_BUILD_DEPOT:
				/* The mobile layout has no depot picker: the depot faces the track, and Turn rotates it. */
				if (started && !this->mobile) {
					ShowBuildTrainDepotPicker(this);
				}
				break;

			case WID_RAT_BUILD_WAYPOINT:
				if (started) {
					ShowBuildWaypointPicker(this);
				}
				break;

			case WID_RAT_BUILD_STATION:
				if (started) {
					ShowStationBuilder(this);
				}
				break;

			case WID_RAT_BUILD_SIGNALS: {
				if (started != IsCtrlPressed()) {
					ShowSignalBuilder(this);
				}
				break;
			}
		}

		this->UpdateRemoveWidgetStatus(widget);
		if (IsCtrlPressed()) RailToolbar_CtrlChanged(this);
		this->UpdateMobileHint();
		if (this->mobile) this->UpdateMobileWidgets();
	}

	EventState OnHotkey(int hotkey) override
	{
		if (IsSpecialHotkey(hotkey)) return this->ChangeRailTypeOnHotkey(hotkey);
		MarkTileDirtyByTile(TileVirtXY(_thd.pos.x, _thd.pos.y)); // redraw tile selection
		return Window::OnHotkey(hotkey);
	}

	void OnPlaceObject([[maybe_unused]] Point pt, TileIndex tile) override
	{
		switch (this->last_user_action) {
			case WID_RAT_BUILD_NS:
				VpStartPlaceSizing(tile, VPM_FIX_VERTICAL | VPM_RAILDIRS, DDSP_PLACE_RAIL);
				break;

			case WID_RAT_BUILD_X:
				VpStartPlaceSizing(tile, VPM_FIX_Y | VPM_RAILDIRS, DDSP_PLACE_RAIL);
				break;

			case WID_RAT_BUILD_EW:
				VpStartPlaceSizing(tile, VPM_FIX_HORIZONTAL | VPM_RAILDIRS, DDSP_PLACE_RAIL);
				break;

			case WID_RAT_BUILD_Y:
				VpStartPlaceSizing(tile, VPM_FIX_X | VPM_RAILDIRS, DDSP_PLACE_RAIL);
				break;

			case WID_RAT_AUTORAIL:
				VpStartPlaceSizing(tile, VPM_RAILDIRS, DDSP_PLACE_RAIL);
				break;

			case WID_RAT_CURVE:
				/* Any two tiles: the mobile review lays the smoothest track between them. */
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_MOBILE_CURVE);
				break;

			case WID_RAT_DEMOLISH:
				PlaceProc_DemolishArea(tile);
				break;

			case WID_RAT_BUILD_DEPOT:
				if (MobileBuildDepotTap(this, tile)) break;
				Command<Commands::BuildRailDepot>::Post(STR_ERROR_CAN_T_BUILD_TRAIN_DEPOT, CcRailDepot, tile, _cur_railtype, _build_depot_direction);
				break;

			case WID_RAT_BUILD_WAYPOINT:
				PlaceRail_Waypoint(tile);
				break;

			case WID_RAT_BUILD_STATION:
				PlaceRail_Station(tile);
				break;

			case WID_RAT_BUILD_SIGNALS:
				VpStartPlaceSizing(tile, VPM_SIGNALDIRS, DDSP_BUILD_SIGNALS);
				break;

			case WID_RAT_BUILD_BRIDGE:
				PlaceRail_Bridge(tile, this);
				break;

			case WID_RAT_BUILD_TUNNEL:
				if (MobileBuildTunnelTap(this, tile)) break;
				PostRailTunnel(tile);
				break;

			case WID_RAT_CONVERT_RAIL:
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_CONVERT_RAIL);
				break;

			default: NOT_REACHED();
		}
	}

	void OnPlaceDrag(ViewportPlaceMethod select_method, [[maybe_unused]] ViewportDragDropSelectionProcess select_proc, [[maybe_unused]] Point pt) override
	{
		/* no dragging if you have pressed the convert button (the mobile layout converts the dragged stretch) */
		if (!this->mobile && FindWindowById(WindowClass::BuildSignal, 0) != nullptr && _convert_signal_button && this->IsWidgetLowered(WID_RAT_BUILD_SIGNALS)) return;

		VpSelectTilesWithMethod(pt.x, pt.y, select_method);
	}

	Point OnInitialPosition(int16_t sm_width, [[maybe_unused]] int16_t sm_height, [[maybe_unused]] int window_number) override
	{
		/* The mobile layout pass docks the mobile toolbar. */
		if (this->mobile) return {0, _screen.height - sm_height};
		return AlignInitialConstructionToolbar(sm_width);
	}

	void OnPlaceMouseUp([[maybe_unused]] ViewportPlaceMethod select_method, ViewportDragDropSelectionProcess select_proc, [[maybe_unused]] Point pt, TileIndex start_tile, TileIndex end_tile) override
	{
		if (pt.x != -1) {
			switch (select_proc) {
				default: NOT_REACHED();
				case DDSP_BUILD_BRIDGE:
					/* The mobile layout keeps the tool, and the span highlighted, while the bridge list is open. */
					if (!_settings_client.gui.persistent_buildingtools && !this->mobile) ResetObjectToPlace();
					ShowBuildBridgeWindow(start_tile, end_tile, TransportType::Rail, _cur_railtype, INVALID_ROADTYPE);
					break;

				case DDSP_PLACE_RAIL:
					HandleAutodirPlacement();
					break;

				case DDSP_BUILD_SIGNALS:
					HandleAutoSignalPlacement();
					break;

				case DDSP_DEMOLISH_AREA:
					GUIPlaceProcDragXY(select_proc, start_tile, end_tile);
					break;

				case DDSP_CONVERT_RAIL:
					Command<Commands::ConvertRail>::Post(STR_ERROR_CAN_T_CONVERT_RAIL, CcPlaySound_CONSTRUCTION_RAIL, end_tile, start_tile, _cur_railtype, IsCtrlPressed());
					break;

				case DDSP_REMOVE_STATION:
				case DDSP_BUILD_STATION:
					if (this->IsWidgetLowered(WID_RAT_BUILD_STATION)) {
						/* Station */
						if (_remove_button_clicked) {
							bool keep_rail = !IsCtrlPressed();
							Command<Commands::RemoveFromRailStation>::Post(STR_ERROR_CAN_T_REMOVE_PART_OF_STATION, CcPlaySound_CONSTRUCTION_RAIL, end_tile, start_tile, keep_rail);
						} else {
							HandleStationPlacement(start_tile, end_tile);
						}
					} else {
						/* Waypoint */
						if (_remove_button_clicked) {
							bool keep_rail = !IsCtrlPressed();
							Command<Commands::RemoveFromRailWaypoint>::Post(STR_ERROR_CAN_T_REMOVE_RAIL_WAYPOINT , CcPlaySound_CONSTRUCTION_RAIL, end_tile, start_tile, keep_rail);
						} else {
							TileArea ta(start_tile, end_tile);
							Axis axis = select_method == VPM_X_LIMITED ? Axis::X : Axis::Y;
							bool adjacent = IsCtrlPressed();

							auto proc = [=](bool test, StationID to_join) -> bool {
								if (test) {
									return Command<Commands::BuildRailWaypoint>::Do(CommandFlagsToDCFlags(GetCommandFlags<Commands::BuildRailWaypoint>()), ta.tile, axis, ta.w, ta.h, _waypoint_gui.sel_class, _waypoint_gui.sel_type, StationID::Invalid(), adjacent).Succeeded();
								} else {
									return Command<Commands::BuildRailWaypoint>::Post(STR_ERROR_CAN_T_BUILD_RAIL_WAYPOINT , CcPlaySound_CONSTRUCTION_RAIL, ta.tile, axis, ta.w, ta.h, _waypoint_gui.sel_class, _waypoint_gui.sel_type, to_join, adjacent);
								}
							};

							ShowSelectRailWaypointIfNeeded(ta, proc);
						}
					}
					break;
			}
		}
	}

	void OnPlaceObjectAbort() override
	{
		if (this->IsWidgetLowered(WID_RAT_BUILD_STATION)) SetViewportCatchmentStation(nullptr, true);
		if (this->IsWidgetLowered(WID_RAT_BUILD_WAYPOINT)) SetViewportCatchmentWaypoint(nullptr, true);

		this->RaiseButtons();
		this->DisableWidget(WID_RAT_REMOVE);
		this->SetWidgetDirty(WID_RAT_REMOVE);

		CloseWindowById(WindowClass::BuildSignal, TransportType::Rail);
		CloseWindowById(WindowClass::BuildStation, TransportType::Rail);
		CloseWindowById(WindowClass::BuildDepot, TransportType::Rail);
		CloseWindowById(WindowClass::BuildWaypoint, TransportType::Rail);
		CloseWindowById(WindowClass::JoinStation, 0);
		CloseWindowByClass(WindowClass::BuildBridge);
		this->UpdateMobileHint();
	}

	void OnPlacePresize([[maybe_unused]] Point pt, TileIndex tile) override
	{
		Command<Commands::BuildTunnel>::Do(DoCommandFlag::Auto, tile, TransportType::Rail, _cur_railtype, INVALID_ROADTYPE);
		VpSetPresizeRange(tile, _build_tunnel_endtile == INVALID_TILE ? tile : _build_tunnel_endtile);
	}

	EventState OnCTRLStateChange() override
	{
		/* do not toggle Remove button by Ctrl when placing station */
		if (!this->IsWidgetLowered(WID_RAT_BUILD_STATION) && !this->IsWidgetLowered(WID_RAT_BUILD_WAYPOINT) && RailToolbar_CtrlChanged(this)) return EventState::Handled;
		return EventState::NotHandled;
	}

	void OnRealtimeTick([[maybe_unused]] uint delta_ms) override
	{
		if (this->IsWidgetLowered(WID_RAT_BUILD_WAYPOINT)) CheckRedrawRailWaypointCoverage(this);
	}

	/**
	 * Selects new RailType based on SpecialHotkeys and order defined in _sorted_railtypes.
	 * @param hotkey Defines what action to perform.
	 * @return EventState::Handled if hotkey was accepted.
	 */
	EventState ChangeRailTypeOnHotkey(int hotkey)
	{
		auto [index, step] = GetListIndexStep(SpecialListHotkeys(hotkey), _sorted_railtypes, this->railtype);

		while (!HasRailTypeAvail(_local_company, _sorted_railtypes[index])) {
			index = (index + step) % _sorted_railtypes.size();
		}

		_last_built_railtype = _cur_railtype = _sorted_railtypes[index];
		this->ModifyRailType(_last_built_railtype);

		/* Update cursor and all sub windows. */
		if (_thd.GetCallbackWnd() == this) SetCursor(this->GetCursorForWidget(this->last_user_action), PAL_NONE);
		for (WindowClass cls : {WindowClass::BuildStation, WindowClass::BuildSignal, WindowClass::BuildWaypoint, WindowClass::BuildDepot}) {
			SetWindowDirty(cls, TransportType::Rail);
		}

		return EventState::Handled;
	}

	/**
	 * Handler for global hotkeys of the BuildRailToolbarWindow.
	 * @param hotkey Hotkey
	 * @return EventState::Handled if hotkey was accepted.
	 */
	static EventState RailToolbarGlobalHotkeys(int hotkey)
	{
		if (_game_mode != GameMode::Normal) return EventState::NotHandled;
		Window *w = ShowBuildRailToolbar(_last_built_railtype);
		if (w == nullptr) return EventState::NotHandled;
		return w->OnHotkey(hotkey);
	}

	static inline HotkeyList hotkeys{"railtoolbar", {
		Hotkey('1', "build_ns", WID_RAT_BUILD_NS),
		Hotkey('2', "build_x", WID_RAT_BUILD_X),
		Hotkey('3', "build_ew", WID_RAT_BUILD_EW),
		Hotkey('4', "build_y", WID_RAT_BUILD_Y),
		Hotkey({'5', 'A' | WKC_GLOBAL_HOTKEY}, "autorail", WID_RAT_AUTORAIL),
		Hotkey('6', "demolish", WID_RAT_DEMOLISH),
		Hotkey('7', "depot", WID_RAT_BUILD_DEPOT),
		Hotkey('8', "waypoint", WID_RAT_BUILD_WAYPOINT),
		Hotkey('9', "station", WID_RAT_BUILD_STATION),
		Hotkey('S', "signal", WID_RAT_BUILD_SIGNALS),
		Hotkey('B', "bridge", WID_RAT_BUILD_BRIDGE),
		Hotkey('T', "tunnel", WID_RAT_BUILD_TUNNEL),
		Hotkey('R', "remove", WID_RAT_REMOVE),
		Hotkey('C', "convert", WID_RAT_CONVERT_RAIL),
		Hotkey(WKC_L_BRACKET, "prev_railtype", to_underlying(SpecialListHotkeys::PreviousItem)),
		Hotkey(WKC_R_BRACKET, "next_railtype", to_underlying(SpecialListHotkeys::NextItem)),
		Hotkey(WKC_L_BRACKET | WKC_CTRL, "first_railtype", to_underlying(SpecialListHotkeys::FirstItem)),
		Hotkey(WKC_R_BRACKET | WKC_CTRL, "last_railtype", to_underlying(SpecialListHotkeys::LastItem)),
	}, RailToolbarGlobalHotkeys};
};

static constexpr std::initializer_list<NWidgetPart> _nested_build_rail_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::DarkGreen),
		NWidget(WWT_CAPTION, Colours::DarkGreen, WID_RAT_CAPTION), SetTextStyle(TextColour::White),
		NWidget(WWT_STICKYBOX, Colours::DarkGreen),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_NS),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_RAIL_NS, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TRACK),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_X),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_RAIL_NE, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TRACK),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_EW),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_RAIL_EW, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TRACK),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_Y),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_RAIL_NW, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TRACK),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_AUTORAIL),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_AUTORAIL, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_AUTORAIL),

		NWidget(WWT_PANEL, Colours::DarkGreen), SetToolbarSpacerMinimalSize(), EndContainer(),

		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_DEMOLISH),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_DYNAMITE, STR_TOOLTIP_DEMOLISH_BUILDINGS_ETC),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_DEPOT),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_DEPOT_RAIL, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_TRAIN_DEPOT_FOR_BUILDING),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_WAYPOINT),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_WAYPOINT, STR_RAIL_TOOLBAR_TOOLTIP_CONVERT_RAIL_TO_WAYPOINT),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_STATION),
						SetFill(0, 1), SetToolbarMinimalSize(2), SetSpriteTip(SPR_IMG_RAIL_STATION, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_STATION),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_SIGNALS),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_RAIL_SIGNALS, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_SIGNALS),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_BRIDGE),
						SetFill(0, 1), SetToolbarMinimalSize(2), SetSpriteTip(SPR_IMG_BRIDGE, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_BRIDGE),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_BUILD_TUNNEL),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_TUNNEL_RAIL, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TUNNEL),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_REMOVE),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_REMOVE, STR_RAIL_TOOLBAR_TOOLTIP_TOGGLE_BUILD_REMOVE_FOR),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_RAT_CONVERT_RAIL),
						SetFill(0, 1), SetToolbarMinimalSize(1), SetSpriteTip(SPR_IMG_CONVERT_RAIL, STR_RAIL_TOOLBAR_TOOLTIP_CONVERT_RAIL),
	EndContainer(),
};

/** Window definition for the rail toolbar. */
static WindowDesc _build_rail_desc(
	WindowPosition::Manual, "toolbar_rail", 0, 0,
	WindowClass::BuildToolbar, WindowClass::None,
	WindowDefaultFlag::Construction,
	_nested_build_rail_widgets,
	&BuildRailToolbarWindow::hotkeys
);


/** One tool button of the mobile rail toolbar. */
#define MOBILE_RAIL_TOOL(widget, sprite, tip) NWidget(WWT_IMGBTN, Colours::Grey, widget), SetMinimalSize(52, 56), SetSpriteTip(sprite, tip)

/** The tools of the rail toolbar that the mobile layout keeps in its More flyout; never shown in the toolbar itself. */
#define MOBILE_RAIL_HIDDEN_TOOLS \
	MOBILE_RAIL_TOOL(WID_RAT_BUILD_NS, SPR_IMG_RAIL_NS, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TRACK), \
	MOBILE_RAIL_TOOL(WID_RAT_BUILD_X, SPR_IMG_RAIL_NE, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TRACK), \
	MOBILE_RAIL_TOOL(WID_RAT_BUILD_EW, SPR_IMG_RAIL_EW, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TRACK), \
	MOBILE_RAIL_TOOL(WID_RAT_BUILD_Y, SPR_IMG_RAIL_NW, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TRACK), \
	MOBILE_RAIL_TOOL(WID_RAT_BUILD_WAYPOINT, SPR_IMG_WAYPOINT, STR_RAIL_TOOLBAR_TOOLTIP_CONVERT_RAIL_TO_WAYPOINT), \
	MOBILE_RAIL_TOOL(WID_RAT_CONVERT_RAIL, SPR_IMG_CONVERT_RAIL, STR_RAIL_TOOLBAR_TOOLTIP_CONVERT_RAIL), \
	MOBILE_RAIL_TOOL(WID_RAT_REMOVE, SPR_IMG_REMOVE, STR_RAIL_TOOLBAR_TOOLTIP_TOGGLE_BUILD_REMOVE_FOR), \
	MOBILE_RAIL_TOOL(WID_RAT_CURVE, SPR_IMG_AUTORAIL, STR_MOBILE_TOOL_CURVE_TOOLTIP)

/** Rail toolbar of the mobile layout in landscape: one bar along the bottom of the map. */
static constexpr std::initializer_list<NWidgetPart> _nested_mobile_rail_landscape_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL), SetPadding(6), SetPIP(0, 6, 0),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_TOOLS),
				NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0),
					/* Round 8 design, 1.2: the rail type chip, then Track · Station · Signals · Depot · Bridge · Tunnel · Demolish · More. */
					NWidget(WWT_PANEL, Colours::Brown, WID_RAT_CATEGORY), SetMinimalSize(100, 56), SetFill(0, 1), SetToolTip(STR_MOBILE_RAIL_CATEGORY_TOOLTIP), EndContainer(),
					NWidget(NWID_SPACER), SetMinimalSize(0, 0),
					MOBILE_RAIL_TOOL(WID_RAT_AUTORAIL, SPR_IMG_AUTORAIL, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_AUTORAIL),
					MOBILE_RAIL_TOOL(WID_RAT_BUILD_STATION, SPR_IMG_RAIL_STATION, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_STATION),
					MOBILE_RAIL_TOOL(WID_RAT_BUILD_SIGNALS, SPR_IMG_RAIL_SIGNALS, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_SIGNALS),
					MOBILE_RAIL_TOOL(WID_RAT_BUILD_DEPOT, SPR_IMG_DEPOT_RAIL, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_TRAIN_DEPOT_FOR_BUILDING),
					/* These move into More, from the end, when the status line would be narrower than 140 (round 8 design, 1.2). */
					NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_OPT_BRIDGE),
						MOBILE_RAIL_TOOL(WID_RAT_BUILD_BRIDGE, SPR_IMG_BRIDGE, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_BRIDGE),
					EndContainer(),
					NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_OPT_TUNNEL),
						MOBILE_RAIL_TOOL(WID_RAT_BUILD_TUNNEL, SPR_IMG_TUNNEL_RAIL, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TUNNEL),
					EndContainer(),
					NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_OPT_DEMOLISH),
						MOBILE_RAIL_TOOL(WID_RAT_DEMOLISH, SPR_IMG_DYNAMITE, STR_TOOLTIP_DEMOLISH_BUILDINGS_ETC),
					EndContainer(),
					NWidget(WWT_PANEL, Colours::Grey, WID_RAT_MORE), SetMinimalSize(46, 56), SetToolTip(STR_MOBILE_RAIL_MORE_TOOLTIP), EndContainer(),
				EndContainer(),
			EndContainer(),
			NWidget(WWT_INSET, Colours::Grey, WID_RAT_STATUS), SetMinimalSize(140, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_ROTATE),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_ROTATE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_BUILD_ROTATE, STR_MOBILE_BUILD_ROTATE_TOOLTIP),
			EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_CANCEL),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_CANCEL), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_MOBILE_BUILD_CANCEL_TOOLTIP),
			EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_CONFIRM),
				NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_RAT_CONFIRM), SetMinimalSize(56, 40), SetStringTip(STR_MOBILE_BUILD_CONFIRM_BUILD, STR_MOBILE_BUILD_CONFIRM_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_UNDO), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_BUILD_UNDO, STR_MOBILE_BUILD_UNDO_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_SHOW_TOOLS), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_BUILD_SHOW_TOOLS, STR_MOBILE_BUILD_SHOW_TOOLS_TOOLTIP),
			EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_HIDDEN),
				NWidget(NWID_HORIZONTAL),
					MOBILE_RAIL_HIDDEN_TOOLS,
					NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_EXIT), SetMinimalSize(56, 40), SetStringTip(STR_MOBILE_BUILD_EXIT, STR_MOBILE_BUILD_EXIT_TOOLTIP),
				EndContainer(),
			EndContainer(),
		EndContainer(),
		/* The toolbar reaches the screen edge; its buttons stay inside the safe area. */
		NWidget(WWT_EMPTY, Colours::Invalid, WID_RAT_GAP_BOTTOM), SetFill(1, 0), SetResize(1, 0),
	EndContainer(),
};

/** Rail toolbar of the mobile layout in portrait: two rows replacing the dock. */
static constexpr std::initializer_list<NWidgetPart> _nested_mobile_rail_portrait_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_VERTICAL), SetPadding(6), SetPIP(0, 6, 0),
			NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_EXIT), SetMinimalSize(56, 40), SetStringTip(STR_MOBILE_BUILD_EXIT, STR_MOBILE_BUILD_EXIT_TOOLTIP),
				NWidget(WWT_INSET, Colours::Grey, WID_RAT_STATUS), SetMinimalSize(120, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
				NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_ROTATE),
					NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_ROTATE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_BUILD_ROTATE, STR_MOBILE_BUILD_ROTATE_TOOLTIP),
				EndContainer(),
				NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_CANCEL),
					NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_CANCEL), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_MOBILE_BUILD_CANCEL_TOOLTIP),
				EndContainer(),
				NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_CONFIRM),
					NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_RAT_CONFIRM), SetMinimalSize(56, 40), SetStringTip(STR_MOBILE_BUILD_CONFIRM_BUILD, STR_MOBILE_BUILD_CONFIRM_TOOLTIP),
					NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_UNDO), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_BUILD_UNDO, STR_MOBILE_BUILD_UNDO_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_RAT_SHOW_TOOLS), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_BUILD_SHOW_TOOLS, STR_MOBILE_BUILD_SHOW_TOOLS_TOOLTIP),
				EndContainer(),
				/* Inside this row rather than below it: in a vertical container, a child that can't resize
				 * (like this always hidden selection) stops the whole container from resizing horizontally. */
				NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_HIDDEN),
					NWidget(NWID_HORIZONTAL),
						MOBILE_RAIL_HIDDEN_TOOLS,
						MOBILE_RAIL_TOOL(WID_RAT_BUILD_BRIDGE, SPR_IMG_BRIDGE, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_BRIDGE),
						MOBILE_RAIL_TOOL(WID_RAT_BUILD_TUNNEL, SPR_IMG_TUNNEL_RAIL, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_TUNNEL),
						MOBILE_RAIL_TOOL(WID_RAT_DEMOLISH, SPR_IMG_DYNAMITE, STR_TOOLTIP_DEMOLISH_BUILDINGS_ETC),
					EndContainer(),
				EndContainer(),
			EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_RAT_SEL_TOOLS),
				NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0),
				/* The rail type chip, then the tools in equal widths (round 8 design, 1.2). */
				NWidget(WWT_PANEL, Colours::Brown, WID_RAT_CATEGORY), SetMinimalSize(92, 56), SetFill(0, 1), SetToolTip(STR_MOBILE_RAIL_CATEGORY_TOOLTIP), EndContainer(),
				NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
					/* Round 8 design, 1.2: Track · Station · Signals · Depot, the rest behind More. */
					MOBILE_RAIL_TOOL(WID_RAT_AUTORAIL, SPR_IMG_AUTORAIL, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_AUTORAIL), SetFill(1, 0), SetResize(1, 0),
					MOBILE_RAIL_TOOL(WID_RAT_BUILD_STATION, SPR_IMG_RAIL_STATION, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_STATION), SetFill(1, 0), SetResize(1, 0),
					MOBILE_RAIL_TOOL(WID_RAT_BUILD_SIGNALS, SPR_IMG_RAIL_SIGNALS, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_RAILROAD_SIGNALS), SetFill(1, 0), SetResize(1, 0),
					MOBILE_RAIL_TOOL(WID_RAT_BUILD_DEPOT, SPR_IMG_DEPOT_RAIL, STR_RAIL_TOOLBAR_TOOLTIP_BUILD_TRAIN_DEPOT_FOR_BUILDING), SetFill(1, 0), SetResize(1, 0),
					NWidget(WWT_PANEL, Colours::Grey, WID_RAT_MORE), SetMinimalSize(46, 56), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_RAIL_MORE_TOOLTIP), EndContainer(),
				EndContainer(),
				EndContainer(),
			EndContainer(),
		EndContainer(),
		/* The toolbar reaches the screen edge; its buttons stay inside the safe area. */
		NWidget(WWT_EMPTY, Colours::Invalid, WID_RAT_GAP_BOTTOM), SetFill(1, 0), SetResize(1, 0),
	EndContainer(),
};

#undef MOBILE_RAIL_HIDDEN_TOOLS
#undef MOBILE_RAIL_TOOL

static WindowDesc _mobile_rail_landscape_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::BuildToolbar, WindowClass::None,
	WindowDefaultFlag::Construction,
	_nested_mobile_rail_landscape_widgets,
	&BuildRailToolbarWindow::hotkeys
);

static WindowDesc _mobile_rail_portrait_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::BuildToolbar, WindowClass::None,
	WindowDefaultFlag::Construction,
	_nested_mobile_rail_portrait_widgets,
	&BuildRailToolbarWindow::hotkeys
);

/** Flyout of the mobile rail toolbar with the tools that don't fit in the toolbar. */
struct MobileRailMoreWindow : Window {
	BuildRailToolbarWindow *toolbar; ///< The toolbar the tools belong to.

	MobileRailMoreWindow(WindowDesc &desc, BuildRailToolbarWindow *toolbar) : Window(desc), toolbar(toolbar)
	{
		this->CreateNestedTree();
		size_t tools = toolbar->GetMoreTools().size();
		this->GetWidget<NWidgetStacked>(WID_RMORE_SEL_ROW2)->SetDisplayedPlane(tools > 3 ? 0 : SZSP_HORIZONTAL);
		this->GetWidget<NWidgetStacked>(WID_RMORE_SEL_EXTRA)->SetDisplayedPlane(tools > 6 ? 0 : SZSP_HORIZONTAL);
		this->FinishInitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
		PlaceMobileMoreSheet(this, toolbar);
	}

	Point OnInitialPosition(int16_t sm_width, int16_t sm_height, [[maybe_unused]] int window_number) override
	{
		/* Above the whole toolbar (so the status line, Cancel and Build stay visible), right edge aligned with More. */
		const NWidgetBase *more = this->toolbar->GetWidget<NWidgetBase>(WID_RAT_MORE);
		int right = this->toolbar->left + more->pos_x + more->current_x;
		return {Clamp(right - sm_width, 0, std::max(0, _screen.width - sm_width)), std::max(0, this->toolbar->top - sm_height)};
	}

	/**
	 * The toolbar tool behind a button.
	 * @param widget The button.
	 * @return The tool, or \c INVALID_WIDGET.
	 */
	WidgetID GetTool(WidgetID widget) const
	{
		auto tools = this->toolbar->GetMoreTools();
		size_t index = widget - WID_RMORE_FIRST;
		return index < tools.size() ? tools[index] : INVALID_WIDGET;
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_RMORE_TITLE) {
			DrawMobileTitle(r, GetString(STR_MOBILE_MORE_RAIL_TOOLS));
			return;
		}
		WidgetID tool = this->GetTool(widget);
		if (tool == INVALID_WIDGET) return;

		StringID label = GetMobileToolLabel(this->toolbar, tool);
		bool active = this->toolbar->last_user_action == tool && this->toolbar->IsWidgetLowered(tool);
		/* Curve has its own icon (round 11 design, 2.3); its sprite is the autorail's. */
		DrawMobileMoreCell(r, this->toolbar->GetToolSprite(tool), label, active, this->toolbar->IsWidgetDisabled(tool), tool == WID_RAT_CURVE ? "curve" : "");
	}

	void OnPaint() override
	{
		for (WidgetID widget = WID_RMORE_FIRST; widget <= WID_RMORE_LAST; ++widget) {
			WidgetID tool = this->GetTool(widget);
			this->SetWidgetLoweredState(widget, tool != INVALID_WIDGET && this->toolbar->last_user_action == tool && this->toolbar->IsWidgetLowered(tool));
		}
		this->DrawWidgets();
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_RMORE_CLOSE) {
			this->Close();
			return;
		}
		WidgetID tool = this->GetTool(widget);
		if (tool == INVALID_WIDGET || this->toolbar->IsWidgetDisabled(tool)) return;
		BuildRailToolbarWindow *toolbar = this->toolbar;
		this->Close();
		toolbar->OnClick({0, 0}, tool, 1);
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_rail_more_widgets = { MOBILE_MORE_GRID_WIDGETS };

static WindowDesc _mobile_rail_more_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileRailMore, WindowClass::None,
	{},
	_nested_mobile_rail_more_widgets
);

/**
 * Let the mobile rail toolbar re-plan which of its parts show, e.g. after a sheet opened beside it.
 * Unlike invalidating the window, this doesn't touch company state, so the layout pass may call it at any time.
 * @param w The mobile rail toolbar.
 */
/**
 * Landscape: fit the mobile rail toolbar's tools to a width, moving the last ones into More.
 * @param w The toolbar.
 * @param width The width it gets.
 */
void FitMobileRailToolbarTools(Window *w, int width)
{
	if (BuildRailToolbarWindow *toolbar = dynamic_cast<BuildRailToolbarWindow *>(w); toolbar != nullptr) toolbar->FitMobileTools(width);
}

void UpdateMobileRailToolbarPlanes(Window *w)
{
	if (BuildRailToolbarWindow *toolbar = dynamic_cast<BuildRailToolbarWindow *>(w); toolbar != nullptr && toolbar->mobile) toolbar->UpdateMobileWidgets();
}

/**
 * Open the More flyout of the mobile rail toolbar, or close it when it is open.
 * @param toolbar The toolbar.
 */
static void ShowMobileRailMoreFlyout(BuildRailToolbarWindow *toolbar)
{
	if (FindWindowById(WindowClass::MobileRailMore, 0) != nullptr) {
		CloseWindowById(WindowClass::MobileRailMore, 0);
		return;
	}
	new MobileRailMoreWindow(_mobile_rail_more_desc, toolbar);
}

/**
 * Get the rail toolbar of the mobile layout.
 * @return The toolbar, or \c nullptr when it is not open.
 */
Window *GetMobileRailToolbar()
{
	BuildRailToolbarWindow *w = dynamic_cast<BuildRailToolbarWindow *>(FindWindowById(WindowClass::BuildToolbar, TransportType::Rail));
	return (w != nullptr && w->mobile) ? w : nullptr;
}

/**
 * Is a mobile rail toolbar the landscape layout?
 * @param w The toolbar.
 * @return \c true for the landscape layout.
 */
bool IsMobileRailToolbarLandscape(const Window *w)
{
	const BuildRailToolbarWindow *t = dynamic_cast<const BuildRailToolbarWindow *>(w);
	return t != nullptr && t->landscape;
}

/** After a rotation: open the mobile rail toolbar in the other layout, with the same tool. */
void RecreateMobileRailToolbar()
{
	BuildRailToolbarWindow *w = dynamic_cast<BuildRailToolbarWindow *>(GetMobileRailToolbar());
	if (w == nullptr) return;
	WidgetID tool = (_thd.GetCallbackWnd() == w && w->last_user_action != INVALID_WIDGET && w->IsWidgetLowered(w->last_user_action)) ? w->last_user_action : INVALID_WIDGET;
	w->Close();
	Window *nw = ShowBuildRailToolbar(_cur_railtype);
	if (nw != nullptr && tool != INVALID_WIDGET) nw->OnClick({0, 0}, tool, 1);
}

/**
 * Open the build rail toolbar window for a specific rail type.
 *
 * If the terraform toolbar is linked to the toolbar, that window is also opened.
 *
 * @param railtype Rail type to open the window for
 * @return newly opened rail toolbar, or nullptr if the toolbar could not be opened.
 */
Window *ShowBuildRailToolbar(RailType railtype)
{
	if (!Company::IsValidID(_local_company)) return nullptr;
	if (!ValParamRailType(railtype)) return nullptr;

	_cur_railtype = railtype;
	Window *w = BringWindowToFrontById(WindowClass::BuildToolbar, TransportType::Rail);
	if (w != nullptr) {
		w->OnInvalidateData();
		return w;
	}

	CloseWindowByClass(WindowClass::BuildToolbar);
	_remove_button_clicked = false;
	if (IsMobileLayout()) {
		bool landscape = IsMobileLandscapeLayout();
		return new BuildRailToolbarWindow(landscape ? _mobile_rail_landscape_desc : _mobile_rail_portrait_desc, railtype, true, landscape);
	}
	return new BuildRailToolbarWindow(_build_rail_desc, railtype);
}

/* TODO: For custom stations, respect their allowed platforms/lengths bitmasks!
 * --pasky */

static void HandleStationPlacement(TileIndex start, TileIndex end)
{
	TileArea ta(start, end);
	uint numtracks = ta.w;
	uint platlength = ta.h;

	if (_station_gui.axis == Axis::X) std::swap(numtracks, platlength);

	StationPickerSelection params = _station_gui;
	RailType rt = _cur_railtype;
	bool adjacent = IsCtrlPressed();

	/* The mobile picker chooses the station to join before Build; the desktop's join window never shows. */
	StationID mobile_join = StationID::Invalid();
	if (IsMobileLayout() && GetMobileStationJoin(mobile_join, adjacent)) {
		Command<Commands::BuildRailStation>::Post(STR_ERROR_CAN_T_BUILD_RAILROAD_STATION, CcStation, ta.tile, rt, params.axis, numtracks, platlength, params.sel_class, params.sel_type, mobile_join, adjacent);
		return;
	}

	auto proc = [=](bool test, StationID to_join) -> bool {
		if (test) {
			return Command<Commands::BuildRailStation>::Do(CommandFlagsToDCFlags(GetCommandFlags<Commands::BuildRailStation>()), ta.tile, rt, params.axis, numtracks, platlength, params.sel_class, params.sel_type, StationID::Invalid(), adjacent).Succeeded();
		} else {
			return Command<Commands::BuildRailStation>::Post(STR_ERROR_CAN_T_BUILD_RAILROAD_STATION, CcStation, ta.tile, rt, params.axis, numtracks, platlength, params.sel_class, params.sel_type, to_join, adjacent);
		}
	};

	ShowSelectStationIfNeeded(ta, proc);
}

/**
 * Test if a station/waypoint uses the default graphics.
 * @param bst Station to test.
 * @return true if at least one of its rail station tiles uses the default graphics.
 */
static bool StationUsesDefaultType(const BaseStation *bst)
{
	for (TileIndex t : bst->train_station) {
		if (bst->TileBelongsToRailStation(t) && HasStationRail(t) && GetCustomStationSpecIndex(t) == 0) return true;
	}
	return false;
}

class StationPickerCallbacks : public PickerCallbacksNewGRFClass<StationClass> {
public:
	StationPickerCallbacks() : PickerCallbacksNewGRFClass<StationClass>("fav_stations") {}

	GrfSpecFeature GetFeature() const override { return GrfSpecFeature::Stations; }

	StringID GetClassTooltip() const override { return STR_PICKER_STATION_CLASS_TOOLTIP; }
	StringID GetTypeTooltip() const override { return STR_PICKER_STATION_TYPE_TOOLTIP; }
	StringID GetCollectionTooltip() const override { return STR_PICKER_STATION_COLLECTION_TOOLTIP; }

	bool IsActive() const override
	{
		for (const auto &cls : StationClass::Classes()) {
			if (IsWaypointClass(cls)) continue;
			for (const auto *spec : cls.Specs()) {
				if (spec != nullptr) return true;
			}
		}
		return false;
	}

	bool HasClassChoice() const override
	{
		return std::ranges::count_if(StationClass::Classes(), [](const auto &cls) { return !IsWaypointClass(cls); }) > 1;
	}

	int GetSelectedClass() const override { return _station_gui.sel_class.base(); }
	void SetSelectedClass(int id) const override { _station_gui.sel_class = this->GetClassIndex(id); }

	StringID GetClassName(int id) const override
	{
		const auto *sc = GetClass(id);
		if (IsWaypointClass(*sc)) return INVALID_STRING_ID;
		return sc->name;
	}

	int GetSelectedType() const override { return _station_gui.sel_type; }
	void SetSelectedType(int id) const override { _station_gui.sel_type = id; }

	StringID GetTypeName(int cls_id, int id) const override
	{
		const auto *spec = this->GetSpec(cls_id, id);
		return (spec == nullptr) ? STR_STATION_CLASS_DFLT_STATION : spec->name;
	}

	std::span<const BadgeID> GetTypeBadges(int cls_id, int id) const override
	{
		const auto *spec = this->GetSpec(cls_id, id);
		if (spec == nullptr) return {};
		return spec->badges;
	}

	bool IsTypeAvailable(int cls_id, int id) const override
	{
		return IsStationAvailable(this->GetSpec(cls_id, id));
	}

	void DrawType(int x, int y, int cls_id, int id) const override
	{
		if (!DrawStationTile(x, y, _cur_railtype, _station_gui.axis, this->GetClassIndex(cls_id), id)) {
			StationPickerDrawSprite(x, y, StationType::Rail, _cur_railtype, INVALID_ROADTYPE, 2 + to_underlying(_station_gui.axis));
		}
	}

	void FillUsedItems(std::set<PickerItem> &items) override
	{
		bool default_added = false;
		for (const Station *st : Station::Iterate()) {
			if (st->owner != _local_company) continue;
			if (!default_added && StationUsesDefaultType(st)) {
				items.insert({GrfID{}, 0, STAT_CLASS_DFLT.base(), 0});
				default_added = true;
			}
			for (const auto &sm : st->speclist) {
				if (sm.spec == nullptr) continue;
				items.insert({sm.grfid, sm.localidx, sm.spec->class_index.base(), sm.spec->index});
			}
		}
	}

	static StationPickerCallbacks instance;
};
/* static */ StationPickerCallbacks StationPickerCallbacks::instance;

/**
 * Mobile layout: the station types the type chip offers, as (class, type) pairs: the available types of every class
 * but the waypoint classes.
 * @return The types.
 */
static std::vector<std::pair<int, int>> GetMobileStationTypes()
{
	const StationPickerCallbacks &cb = StationPickerCallbacks::instance;
	std::vector<std::pair<int, int>> types;
	for (int cls = 0; cls < cb.GetClassCount(); cls++) {
		if (cb.GetClassName(cls) == INVALID_STRING_ID) continue;
		for (int type = 0; type < cb.GetTypeCount(cls); type++) {
			if (cb.IsTypeAvailable(cls, type)) types.emplace_back(cls, type);
		}
	}
	return types;
}

struct BuildRailStationWindow : public PickerWindow {
private:
	uint coverage_height = 0; ///< Height of the coverage texts.
	bool mobile = false; ///< Uses the mobile layout, in the sheet slot.
	bool was_pending = false; ///< Mobile layout: a station was pending at the last check.
	bool coverage_for_pending = false; ///< Mobile layout: the catchment was turned on for the pending station, and goes off with it.

	/**
	 * Mobile layout: the catchment shows while a station is pending (round 10 design, 5), so the coverage is visible
	 * during review; it goes back off afterwards when it was off before.
	 */
	const IntervalTimer<TimerWindow> pending_check = {std::chrono::milliseconds(100), [this](auto) {
		if (!this->mobile) return;
		bool pending = GetMobilePendingStationSize();
		if (pending == this->was_pending) return;
		this->was_pending = pending;
		bool want = pending ? true : !this->coverage_for_pending && _settings_client.gui.station_show_coverage;
		if (pending) this->coverage_for_pending = !_settings_client.gui.station_show_coverage;
		if (!pending) this->coverage_for_pending = false;
		if (want == _settings_client.gui.station_show_coverage) return;
		_settings_client.gui.station_show_coverage = want;
		SetViewportCatchmentStation(nullptr, true);
		MobileBuildStationResize();
		this->SetDirty();
	}};

	/**
	 * The size the mobile picker shows: the pending footprint's, or the picker's own.
	 * @param[out] tracks Number of tracks.
	 * @param[out] length Platform length.
	 */
	void GetShownSize(uint &tracks, uint &length) const
	{
		uint x, y;
		if (GetMobilePendingStationSize(x, y)) {
			GetRailStationTracksAndLength(x, y, tracks, length);
		} else {
			tracks = _settings_client.gui.station_numtracks;
			length = _settings_client.gui.station_platlength;
		}
	}

	/**
	 * Mobile layout: the largest number of tracks or tiles the steppers go to. A pending footprint can be as large as
	 * the station spread; the picker's own size, like the desktop's buttons, goes up to 7.
	 * @return The limit.
	 */
	uint GetMobileMaxSize() const
	{
		uint spread = _settings_game.station.station_spread;
		return GetMobilePendingStationSize() ? spread : std::min<uint>(spread, 7);
	}

	/**
	 * Mobile layout: a click on the picker. Changes resize a pending footprint in place.
	 * @param widget The widget.
	 * @return \c true when handled.
	 */
	bool OnMobileClick(WidgetID widget)
	{
		uint tracks, length;
		this->GetShownSize(tracks, length);

		switch (widget) {
			case WID_BRAS_CLOSE:
				/* Drops the station tool, which closes this picker. */
				ResetObjectToPlace();
				return true;

			case WID_BRAS_PLATFORM_DIR_X:
			case WID_BRAS_PLATFORM_DIR_Y:
				_station_gui.axis = static_cast<Axis>(widget - WID_BRAS_PLATFORM_DIR_X);
				break;

			case WID_BRAS_PLATFORM_NUM_1: case WID_BRAS_PLATFORM_NUM_2: case WID_BRAS_PLATFORM_NUM_3: case WID_BRAS_PLATFORM_NUM_4:
			case WID_BRAS_PLATFORM_NUM_5: case WID_BRAS_PLATFORM_NUM_6: case WID_BRAS_PLATFORM_NUM_7:
				tracks = widget - WID_BRAS_PLATFORM_NUM_BEGIN;
				break;

			case WID_BRAS_PLATFORM_LEN_1: case WID_BRAS_PLATFORM_LEN_2: case WID_BRAS_PLATFORM_LEN_3: case WID_BRAS_PLATFORM_LEN_4:
			case WID_BRAS_PLATFORM_LEN_5: case WID_BRAS_PLATFORM_LEN_6: case WID_BRAS_PLATFORM_LEN_7:
				length = widget - WID_BRAS_PLATFORM_LEN_BEGIN;
				break;

			/* The steppers (round 10 design, 5): within the limits of the game settings. */
			case WID_BRAS_TRACKS_MINUS: if (tracks <= 1) return true; tracks--; break;
			case WID_BRAS_TRACKS_PLUS: if (tracks >= this->GetMobileMaxSize()) return true; tracks++; break;
			case WID_BRAS_LENGTH_MINUS: if (length <= 1) return true; length--; break;
			case WID_BRAS_LENGTH_PLUS: if (length >= this->GetMobileMaxSize()) return true; length++; break;

			case WID_BRAS_COVERAGE_TOGGLE:
				_settings_client.gui.station_show_coverage = !_settings_client.gui.station_show_coverage;
				this->coverage_for_pending = false; // The player's choice stays.
				SndClickBeep();
				SetViewportCatchmentStation(nullptr, true);
				MobileBuildStationResize(); // Shows or hides the catchment of a pending footprint.
				this->SetDirty();
				return true;

			case WID_BRAS_TYPE_CHIP: {
				/* The station types as a touch list: "Class › Type", the chosen one ticked. */
				const StationPickerCallbacks &cb = StationPickerCallbacks::instance;
				auto types = GetMobileStationTypes();
				DropDownList list;
				int selected = -1;
				for (size_t i = 0; i < types.size(); i++) {
					auto [cls, type] = types[i];
					list.push_back(MakeDropDownListStringItem(GetString(STR_MOBILE_STATION_TYPE_ITEM, cb.GetClassName(cls), cb.GetTypeName(cls, type)), static_cast<int>(i)));
					if (cls == cb.GetSelectedClass() && type == cb.GetSelectedType()) selected = static_cast<int>(i);
				}
				ShowDropDownList(this, std::move(list), selected, widget);
				return true;
			}

			case WID_BRAS_JOIN: {
				DropDownList list;
				const std::vector<StationID> &candidates = GetMobileStationJoinCandidates();
				for (size_t i = 0; i < candidates.size(); i++) {
					list.push_back(MakeDropDownListStringItem(GetString(STR_MOBILE_STATION_JOIN, candidates[i]), static_cast<int>(i)));
				}
				list.push_back(MakeDropDownListStringItem(STR_MOBILE_STATION_NEW, -1));
				StationID shown = GetMobileStationJoinShown();
				auto it = std::ranges::find(candidates, shown);
				ShowDropDownList(this, std::move(list), it == candidates.end() ? -1 : static_cast<int>(it - candidates.begin()), widget);
				return true;
			}

			default:
				return false;
		}

		/* Orientation, tracks or length changed. Sizes the buttons can't show stay with the footprint only. */
		if (tracks <= 7 && length <= 7) {
			_settings_client.gui.station_numtracks = tracks;
			_settings_client.gui.station_platlength = length;
		}
		_settings_client.gui.station_dragdrop = false;
		uint x, y;
		GetRailStationTracksAndLength(tracks, length, x, y); // The conversion is its own inverse.
		MobileBuildStationResize(x, y);
		SndClickBeep();
		this->SetDirty();
		return true;
	}

	/**
	 * Verify whether the currently selected station size is allowed after selecting a new station class/type.
	 * If not, change the station size variables ( _settings_client.gui.station_numtracks and _settings_client.gui.station_platlength ).
	 * @param statspec Specification of the new station class/type
	 */
	void CheckSelectedSize(const StationSpec *statspec)
	{
		if (statspec == nullptr || _settings_client.gui.station_dragdrop) return;

		/* If current number of tracks is not allowed, make it as big as possible */
		if (HasBit(statspec->disallowed_platforms, _settings_client.gui.station_numtracks - 1)) {
			this->RaiseWidget(_settings_client.gui.station_numtracks + WID_BRAS_PLATFORM_NUM_BEGIN);
			_settings_client.gui.station_numtracks = 1;
			if (statspec->disallowed_platforms != UINT8_MAX) {
				while (HasBit(statspec->disallowed_platforms, _settings_client.gui.station_numtracks - 1)) {
					_settings_client.gui.station_numtracks++;
				}
				this->LowerWidget(_settings_client.gui.station_numtracks + WID_BRAS_PLATFORM_NUM_BEGIN);
			}
		}

		if (HasBit(statspec->disallowed_lengths, _settings_client.gui.station_platlength - 1)) {
			this->RaiseWidget(_settings_client.gui.station_platlength + WID_BRAS_PLATFORM_LEN_BEGIN);
			_settings_client.gui.station_platlength = 1;
			if (statspec->disallowed_lengths != UINT8_MAX) {
				while (HasBit(statspec->disallowed_lengths, _settings_client.gui.station_platlength - 1)) {
					_settings_client.gui.station_platlength++;
				}
				this->LowerWidget(_settings_client.gui.station_platlength + WID_BRAS_PLATFORM_LEN_BEGIN);
			}
		}
	}

public:
	BuildRailStationWindow(WindowDesc &desc, Window *parent, bool mobile = false) : PickerWindow(desc, parent, TransportType::Rail, StationPickerCallbacks::instance), mobile(mobile)
	{
		this->coverage_height = 2 * GetCharacterHeight(FontSize::Normal) + WidgetDimensions::scaled.vsep_normal;
		this->ConstructWindow();
	}

	void OnInit() override
	{
		if (this->mobile) {
			/* The mobile layout sets its buttons' state when drawing, and has no class or type lists, so no badge
			 * filters either (PickerWindow::OnInit() would add them to a container this layout doesn't have). */
			this->GetWidget<NWidgetStacked>(WID_BRAS_SEL_JOIN)->SetDisplayedPlane(GetMobileStationJoinCandidates().empty() ? SZSP_HORIZONTAL : 0);
			this->GetWidget<NWidgetStacked>(WID_BRAS_SEL_MOBILE_HIDDEN)->SetDisplayedPlane(SZSP_NONE);
			this->GetWidget<NWidgetStacked>(WID_BRAS_SEL_TYPE_CHIP)->SetDisplayedPlane(GetMobileStationTypes().size() > 1 ? 0 : SZSP_NONE);
			return;
		}
		this->LowerWidget(WID_BRAS_PLATFORM_DIR_X + to_underlying(_station_gui.axis));
		if (_settings_client.gui.station_dragdrop) {
			this->LowerWidget(WID_BRAS_PLATFORM_DRAG_N_DROP);
		} else {
			this->LowerWidget(WID_BRAS_PLATFORM_NUM_BEGIN + _settings_client.gui.station_numtracks);
			this->LowerWidget(WID_BRAS_PLATFORM_LEN_BEGIN + _settings_client.gui.station_platlength);
		}
		this->SetWidgetLoweredState(WID_BRAS_HIGHLIGHT_OFF, !_settings_client.gui.station_show_coverage);
		this->SetWidgetLoweredState(WID_BRAS_HIGHLIGHT_ON, _settings_client.gui.station_show_coverage);

		this->PickerWindow::OnInit();
	}

	void Close([[maybe_unused]] int data = 0) override
	{
		CloseWindowById(WindowClass::JoinStation, 0);
		this->PickerWindow::Close();
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (gui_scope) {
			const StationSpec *statspec = StationClass::Get(_station_gui.sel_class)->GetSpec(_station_gui.sel_type);
			this->CheckSelectedSize(statspec);
		}

		this->PickerWindow::OnInvalidateData(data, gui_scope);
	}

	void OnPaint() override
	{
		const StationSpec *statspec = StationClass::Get(_station_gui.sel_class)->GetSpec(_station_gui.sel_type);

		if (this->mobile) {
			/* A touch doesn't hover; the highlight starts with the tap. Lowered buttons follow the pending footprint. */
			SetTileSelectSize(1, 1);
			uint tracks, length;
			this->GetShownSize(tracks, length);
			for (uint i = 1; i <= 7; i++) {
				this->SetWidgetLoweredState(WID_BRAS_PLATFORM_NUM_BEGIN + i, i == tracks);
				this->SetWidgetLoweredState(WID_BRAS_PLATFORM_LEN_BEGIN + i, i == length);
			}
			this->SetWidgetLoweredState(WID_BRAS_PLATFORM_DIR_X, _station_gui.axis == Axis::X);
			this->SetWidgetLoweredState(WID_BRAS_PLATFORM_DIR_Y, _station_gui.axis == Axis::Y);
			this->SetWidgetLoweredState(WID_BRAS_COVERAGE_TOGGLE, _settings_client.gui.station_show_coverage);
			NWidgetStacked *join = this->GetWidget<NWidgetStacked>(WID_BRAS_SEL_JOIN);
			/* Hidden as SZSP_HORIZONTAL, not SZSP_NONE: a child of a vertical container that can't resize horizontally
			 * stops the whole picker from resizing to the sheet's width. */
			int join_plane = GetMobileStationJoinCandidates().empty() ? SZSP_HORIZONTAL : 0;
			if (join->shown_plane != join_plane) {
				join->SetDisplayedPlane(join_plane);
				this->ReInit();
				return;
			}
		} else if (_settings_client.gui.station_dragdrop) {
			SetTileSelectSize(1, 1);
		} else {
			int x = _settings_client.gui.station_numtracks;
			int y = _settings_client.gui.station_platlength;
			if (_station_gui.axis == Axis::X) std::swap(x, y);
			if (!_remove_button_clicked) {
				SetTileSelectSize(x, y);
			}
		}

		int rad = (_settings_game.station.modified_catchment) ? CA_TRAIN : CA_UNMODIFIED;

		if (_settings_client.gui.station_show_coverage) SetTileSelectBigSize(-rad, -rad, 2 * rad, 2 * rad);

		for (uint bits = 0; bits < 7; bits++) {
			bool disable = bits >= _settings_game.station.station_spread;
			if (statspec == nullptr) {
				this->SetWidgetDisabledState(bits + WID_BRAS_PLATFORM_NUM_1, disable);
				this->SetWidgetDisabledState(bits + WID_BRAS_PLATFORM_LEN_1, disable);
			} else {
				this->SetWidgetDisabledState(bits + WID_BRAS_PLATFORM_NUM_1, HasBit(statspec->disallowed_platforms, bits) || disable);
				this->SetWidgetDisabledState(bits + WID_BRAS_PLATFORM_LEN_1, HasBit(statspec->disallowed_lengths,   bits) || disable);
			}
		}
		if (this->mobile) {
			uint tracks, length;
			this->GetShownSize(tracks, length);
			this->SetWidgetDisabledState(WID_BRAS_TRACKS_MINUS, tracks <= 1);
			this->SetWidgetDisabledState(WID_BRAS_TRACKS_PLUS, tracks >= this->GetMobileMaxSize());
			this->SetWidgetDisabledState(WID_BRAS_LENGTH_MINUS, length <= 1);
			this->SetWidgetDisabledState(WID_BRAS_LENGTH_PLUS, length >= this->GetMobileMaxSize());
		}

		this->DrawWidgets();

		if (this->IsShaded()) return;
		/* 'Accepts' and 'Supplies' texts. */
		Rect r = this->GetWidget<NWidgetBase>(WID_BRAS_COVERAGE_TEXTS)->GetCurrentRect();
		const int bottom = r.bottom;
		r.bottom = INT_MAX; // Allow overflow as we want to know the required height.
		if (this->mobile) r = r.Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		if (statspec != nullptr) r.top = DrawBadgeNameList(r, statspec->badges, GrfSpecFeature::Stations);
		if (this->mobile && !GetMobilePendingStationSize()) {
			/* Without hovering there is nothing to describe until the station is placed. */
			r.top = DrawStringMultiLine(r, STR_MOBILE_STATION_COVERAGE_LATER, MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Black));
		} else {
			r.top = DrawStationCoverageAreaText(r, SCT_ALL, rad, false) + WidgetDimensions::scaled.vsep_normal;
			r.top = DrawStationCoverageAreaText(r, SCT_ALL, rad, true);
		}
		/* Resize background if the window is too small.
		 * Never make the window smaller to avoid oscillating if the size change affects the acceptance.
		 * (This is the case, if making the window bigger moves the mouse into the window.) */
		if (r.top > bottom) {
			this->coverage_height += r.top - bottom;
			this->ReInit();
		}
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		switch (widget) {
			case WID_BRAS_PLATFORM_DIR_X:
			case WID_BRAS_PLATFORM_DIR_Y:
				if (this->mobile) break; // Sprite and label side by side, as wide as the layout makes them.
				size.width  = ScaleGUITrad(PREVIEW_WIDTH) + WidgetDimensions::scaled.fullbevel.Horizontal();
				size.height = ScaleGUITrad(PREVIEW_HEIGHT) + WidgetDimensions::scaled.fullbevel.Vertical();
				break;

			case WID_BRAS_COVERAGE_TEXTS:
				size.height = this->coverage_height;
				break;

			case WID_BRAS_TITLE:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
				break;

			case WID_BRAS_TYPE_CHIP: {
				/* As wide as the longest type name, its ▾ and the insets. */
				const StationPickerCallbacks &cb = StationPickerCallbacks::instance;
				uint widest = 0;
				for (auto [cls, type] : GetMobileStationTypes()) widest = std::max(widest, GetStringBoundingBox(cb.GetTypeName(cls, type)).width);
				size.width = std::max<uint>(size.width, widest + ScaleGUITrad(2 * 10 + 14 + 4));
				break;
			}

			default:
				this->PickerWindow::UpdateWidgetSize(widget, size, padding, fill, resize);
				break;
		}
	}

	/**
	 * Mobile layout: an orientation button, 75 tall (round 10 design, 5): the station tile showing the direction, its
	 * label below; the chosen one in select, the other soft.
	 * @param r The button.
	 * @param axis The orientation it selects.
	 */
	void DrawMobileOrientation(const Rect &r, Axis axis) const
	{
		bool chosen = _station_gui.axis == axis;
		if (chosen) {
			AutoRestoreBackup select(_mobile_skin_lowered_select, true);
			DrawFrameRect(r, Colours::Grey, FrameFlag::Lowered);
		} else if (MobileSkinOneSurface()) {
			DrawMobileSoftFill(r, 12);
		} else {
			DrawFrameRect(r, Colours::Grey, {});
		}
		Rect ir = r.Shrink(WidgetDimensions::scaled.bevel);
		int line = GetCharacterHeight(FontSize::Normal);
		Rect sr = ir.WithHeight(ir.Height() - line - ScaleGUITrad(8));
		DrawPixelInfo tmp_dpi;
		if (FillDrawPixelInfo(&tmp_dpi, sr)) {
			AutoRestoreBackup dpi_backup(_cur_dpi, &tmp_dpi);
			int x = (sr.Width() - ScaleSpriteTrad(PREVIEW_WIDTH)) / 2 + ScaleSpriteTrad(PREVIEW_LEFT);
			int y = (sr.Height() + ScaleSpriteTrad(PREVIEW_HEIGHT)) / 2 - ScaleSpriteTrad(PREVIEW_BOTTOM) + ScaleSpriteTrad(6);
			if (!DrawStationTile(x, y, _cur_railtype, axis, _station_gui.sel_class, _station_gui.sel_type)) {
				StationPickerDrawSprite(x, y, StationType::Rail, _cur_railtype, INVALID_ROADTYPE, axis == Axis::X ? 2 : 3);
			}
		}
		int ty = ir.bottom - ScaleGUITrad(6) - line + 1;
		/* "Along ↗" / "Along ↘" (round 11 design, 3.5). The fonts have no diagonal arrows, so the arrow is drawn. */
		std::string label = GetString(STR_MOBILE_STATION_ALONG);
		int arrow = line * 3 / 4;
		int gap = ScaleGUITrad(4);
		int text_width = GetStringBoundingBox(label).width;
		int width = text_width + gap + arrow;
		int left = CentreBounds(ir.left, ir.right + 1, width);
		bool rtl = _current_text_dir == TD_RTL;
		DrawString(rtl ? left + arrow + gap : left, rtl ? ir.right : left + text_width - 1, ty, label, TextColour::Black);
		/* Placed from the measured width: DrawString's return value isn't the text's end when a partial redraw
		 * clips the text away, and the arrow then landed at the button's left edge. */
		int ax = rtl ? left : left + text_width + gap;
		DrawMobileAlongArrow(ax, ty + (line - arrow) / 2, arrow, axis == Axis::Y);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		DrawPixelInfo tmp_dpi;

		if (this->mobile) {
			switch (widget) {
				case WID_BRAS_PLATFORM_DIR_X: this->DrawMobileOrientation(r, Axis::X); return;
				case WID_BRAS_PLATFORM_DIR_Y: this->DrawMobileOrientation(r, Axis::Y); return;
				case WID_BRAS_TITLE: DrawMobileTitle(r, GetString(STR_MOBILE_STATION_TITLE)); return;
				case WID_BRAS_TYPE_CHIP: {
					/* A soft chip: the type's name and ▾ (round 10 design, 5). */
					if (MobileSkinOneSurface()) {
						DrawMobileSoftFill(r, 10);
					} else {
						DrawFrameRect(r, Colours::Grey, {});
					}
					const StationPickerCallbacks &cb = StationPickerCallbacks::instance;
					Rect tr = r.Shrink(ScaleGUITrad(10), 0);
					int icon = ScaleGUITrad(14);
					bool rtl = _current_text_dir == TD_RTL;
					DrawMobileIconCentred("dropdown", tr.WithWidth(icon, !rtl), icon, MobileSkinTextPixelColour(MobileSkinText::Button));
					tr = tr.Indent(icon + ScaleGUITrad(4), !rtl);
					DrawString(tr.left, tr.right, CentreBounds(r.top, r.bottom + 1, GetCharacterHeight(FontSize::Normal)), cb.GetTypeName(cb.GetSelectedClass(), cb.GetSelectedType()), MobileSkinTextColour(MobileSkinText::Button, TextColour::Black));
					return;
				}
				case WID_BRAS_TRACKS_VALUE:
				case WID_BRAS_LENGTH_VALUE: {
					uint tracks, length;
					this->GetShownSize(tracks, length);
					DrawString(r.left, r.right, CentreBounds(r.top, r.bottom + 1, GetCharacterHeight(FontSize::Normal)), GetString(STR_JUST_INT, widget == WID_BRAS_TRACKS_VALUE ? tracks : length), TextColour::Black, AlignmentH::Centre);
					return;
				}
				case WID_BRAS_TRACKS_MINUS:
				case WID_BRAS_TRACKS_PLUS:
				case WID_BRAS_LENGTH_MINUS:
				case WID_BRAS_LENGTH_PLUS: {
					/* − and + as bars, so they look the same in every font. */
					int len = ScaleGUITrad(12);
					int thick = std::max(1, ScaleGUITrad(2));
					int cx = CentreBounds(r.left, r.right + 1, len);
					int cy = CentreBounds(r.top, r.bottom + 1, thick);
					PixelColour colour = MobileSkinTextPixelColour(this->IsWidgetDisabled(widget) ? MobileSkinText::ButtonDisabled : MobileSkinText::Button);
					if (!IsMobileSkinned()) colour = this->IsWidgetDisabled(widget) ? PC_GREY : PC_BLACK;
					GfxFillRect(cx, cy, cx + len - 1, cy + thick - 1, colour);
					if (widget == WID_BRAS_TRACKS_PLUS || widget == WID_BRAS_LENGTH_PLUS) {
						int vx = CentreBounds(r.left, r.right + 1, thick);
						int vy = CentreBounds(r.top, r.bottom + 1, len);
						GfxFillRect(vx, vy, vx + thick - 1, vy + len - 1, colour);
					}
					return;
				}
				case WID_BRAS_COVERAGE_TOGGLE: {
					/* Lined up with the stepper rows: the picker's padding is the inset. */
					Rect tr = IsMobileSkinned() ? r : GetMobileListTextRect(r);
					int y = CentreBounds(r.top, r.bottom, GetCharacterHeight(FontSize::Normal));
					bool on = _settings_client.gui.station_show_coverage;
					DrawString(tr.left, tr.right, y, STR_MOBILE_STATION_SHOW_CATCHMENT, TextColour::Black);
					/* The skins: a switch (round 10 design, 5); Classic keeps On / Off. */
					if (IsMobileSkinned()) {
						int w = ScaleGUITrad(44);
						int h = ScaleGUITrad(26);
						int top = CentreBounds(r.top, r.bottom + 1, h);
						Rect sw = tr.WithWidth(w, _current_text_dir != TD_RTL).WithY(top, top + h - 1);
						DrawMobileSwitch(sw, on);
					} else {
						DrawString(tr.left, tr.right, y, on ? STR_MOBILE_ON : STR_MOBILE_OFF, TextColour::Black, AlignmentH::End);
					}
					return;
				}
				default: break;
			}
		}

		switch (widget) {
			case WID_BRAS_PLATFORM_DIR_X: {
				/* Set up a clipping area for the '/' station preview */
				Rect ir = r.Shrink(WidgetDimensions::scaled.bevel);
				if (FillDrawPixelInfo(&tmp_dpi, ir)) {
					AutoRestoreBackup dpi_backup(_cur_dpi, &tmp_dpi);
					int x = (ir.Width()  - ScaleSpriteTrad(PREVIEW_WIDTH)) / 2 + ScaleSpriteTrad(PREVIEW_LEFT);
					int y = (ir.Height() + ScaleSpriteTrad(PREVIEW_HEIGHT)) / 2 - ScaleSpriteTrad(PREVIEW_BOTTOM);
					if (!DrawStationTile(x, y, _cur_railtype, Axis::X, _station_gui.sel_class, _station_gui.sel_type)) {
						StationPickerDrawSprite(x, y, StationType::Rail, _cur_railtype, INVALID_ROADTYPE, 2);
					}
				}
				break;
			}

			case WID_BRAS_PLATFORM_DIR_Y: {
				/* Set up a clipping area for the '\' station preview */
				Rect ir = r.Shrink(WidgetDimensions::scaled.bevel);
				if (FillDrawPixelInfo(&tmp_dpi, ir)) {
					AutoRestoreBackup dpi_backup(_cur_dpi, &tmp_dpi);
					int x = (ir.Width()  - ScaleSpriteTrad(PREVIEW_WIDTH)) / 2 + ScaleSpriteTrad(PREVIEW_LEFT);
					int y = (ir.Height() + ScaleSpriteTrad(PREVIEW_HEIGHT)) / 2 - ScaleSpriteTrad(PREVIEW_BOTTOM);
					if (!DrawStationTile(x, y, _cur_railtype, Axis::Y, _station_gui.sel_class, _station_gui.sel_type)) {
						StationPickerDrawSprite(x, y, StationType::Rail, _cur_railtype, INVALID_ROADTYPE, 3);
					}
				}
				break;
			}

			default:
				this->PickerWindow::DrawWidget(r, widget);
				break;
		}
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		if (this->mobile) {
			uint tracks, length;
			this->GetShownSize(tracks, length);
			switch (widget) {
				case WID_BRAS_TRACKS_LABEL: return GetString(STR_MOBILE_STATION_TRACKS);
				case WID_BRAS_LENGTH_LABEL: return GetString(STR_MOBILE_STATION_LENGTH);
				case WID_BRAS_JOIN: {
					StationID shown = GetMobileStationJoinShown();
					return shown == NEW_STATION ? GetString(STR_MOBILE_STATION_NEW) : GetString(STR_MOBILE_STATION_JOIN, shown);
				}
				default: break;
			}
		}
		return this->PickerWindow::GetWidgetString(widget, stringid);
	}

	void OnDropdownSelect(WidgetID widget, int index, int click_result) override
	{
		if (this->mobile && widget == WID_BRAS_TYPE_CHIP) {
			auto types = GetMobileStationTypes();
			if (index < 0 || static_cast<size_t>(index) >= types.size()) return;
			const StationPickerCallbacks &cb = StationPickerCallbacks::instance;
			cb.SetSelectedClass(types[index].first);
			cb.SetSelectedType(types[index].second);
			this->CheckSelectedSize(StationClass::Get(_station_gui.sel_class)->GetSpec(_station_gui.sel_type));
			MobileBuildStationResize();
			this->SetDirty();
			return;
		}
		if (this->mobile && widget == WID_BRAS_JOIN) {
			const std::vector<StationID> &candidates = GetMobileStationJoinCandidates();
			MobileBuildSetStationJoin(index >= 0 && static_cast<size_t>(index) < candidates.size() ? candidates[index] : NEW_STATION);
			this->SetDirty();
			return;
		}
		this->PickerWindow::OnDropdownSelect(widget, index, click_result);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (this->mobile && this->OnMobileClick(widget)) return;

		switch (widget) {
			case WID_BRAS_PLATFORM_DIR_X:
			case WID_BRAS_PLATFORM_DIR_Y:
				this->RaiseWidget(WID_BRAS_PLATFORM_DIR_X + to_underlying(_station_gui.axis));
				_station_gui.axis = static_cast<Axis>(widget - WID_BRAS_PLATFORM_DIR_X);
				this->LowerWidget(WID_BRAS_PLATFORM_DIR_X + to_underlying(_station_gui.axis));
				SndClickBeep();
				this->SetDirty();
				CloseWindowById(WindowClass::JoinStation, 0);
				break;

			case WID_BRAS_PLATFORM_NUM_1:
			case WID_BRAS_PLATFORM_NUM_2:
			case WID_BRAS_PLATFORM_NUM_3:
			case WID_BRAS_PLATFORM_NUM_4:
			case WID_BRAS_PLATFORM_NUM_5:
			case WID_BRAS_PLATFORM_NUM_6:
			case WID_BRAS_PLATFORM_NUM_7: {
				this->RaiseWidget(WID_BRAS_PLATFORM_NUM_BEGIN + _settings_client.gui.station_numtracks);
				this->RaiseWidget(WID_BRAS_PLATFORM_DRAG_N_DROP);

				_settings_client.gui.station_numtracks = widget - WID_BRAS_PLATFORM_NUM_BEGIN;
				_settings_client.gui.station_dragdrop = false;

				const StationSpec *statspec = StationClass::Get(_station_gui.sel_class)->GetSpec(_station_gui.sel_type);
				if (statspec != nullptr && HasBit(statspec->disallowed_lengths, _settings_client.gui.station_platlength - 1)) {
					/* The previously selected number of platforms in invalid */
					for (uint i = 0; i < 7; i++) {
						if (!HasBit(statspec->disallowed_lengths, i)) {
							this->RaiseWidget(_settings_client.gui.station_platlength + WID_BRAS_PLATFORM_LEN_BEGIN);
							_settings_client.gui.station_platlength = i + 1;
							break;
						}
					}
				}

				this->LowerWidget(_settings_client.gui.station_numtracks + WID_BRAS_PLATFORM_NUM_BEGIN);
				this->LowerWidget(_settings_client.gui.station_platlength + WID_BRAS_PLATFORM_LEN_BEGIN);
				SndClickBeep();
				this->SetDirty();
				CloseWindowById(WindowClass::JoinStation, 0);
				break;
			}

			case WID_BRAS_PLATFORM_LEN_1:
			case WID_BRAS_PLATFORM_LEN_2:
			case WID_BRAS_PLATFORM_LEN_3:
			case WID_BRAS_PLATFORM_LEN_4:
			case WID_BRAS_PLATFORM_LEN_5:
			case WID_BRAS_PLATFORM_LEN_6:
			case WID_BRAS_PLATFORM_LEN_7: {
				this->RaiseWidget(_settings_client.gui.station_platlength + WID_BRAS_PLATFORM_LEN_BEGIN);
				this->RaiseWidget(WID_BRAS_PLATFORM_DRAG_N_DROP);

				_settings_client.gui.station_platlength = widget - WID_BRAS_PLATFORM_LEN_BEGIN;
				_settings_client.gui.station_dragdrop = false;

				const StationSpec *statspec = StationClass::Get(_station_gui.sel_class)->GetSpec(_station_gui.sel_type);
				if (statspec != nullptr && HasBit(statspec->disallowed_platforms, _settings_client.gui.station_numtracks - 1)) {
					/* The previously selected number of tracks in invalid */
					for (uint i = 0; i < 7; i++) {
						if (!HasBit(statspec->disallowed_platforms, i)) {
							this->RaiseWidget(_settings_client.gui.station_numtracks + WID_BRAS_PLATFORM_NUM_BEGIN);
							_settings_client.gui.station_numtracks = i + 1;
							break;
						}
					}
				}

				this->LowerWidget(_settings_client.gui.station_numtracks + WID_BRAS_PLATFORM_NUM_BEGIN);
				this->LowerWidget(_settings_client.gui.station_platlength + WID_BRAS_PLATFORM_LEN_BEGIN);
				SndClickBeep();
				this->SetDirty();
				CloseWindowById(WindowClass::JoinStation, 0);
				break;
			}

			case WID_BRAS_PLATFORM_DRAG_N_DROP: {
				_settings_client.gui.station_dragdrop ^= true;

				this->ToggleWidgetLoweredState(WID_BRAS_PLATFORM_DRAG_N_DROP);

				/* get the first allowed length/number of platforms */
				const StationSpec *statspec = StationClass::Get(_station_gui.sel_class)->GetSpec(_station_gui.sel_type);
				if (statspec != nullptr && HasBit(statspec->disallowed_lengths, _settings_client.gui.station_platlength - 1)) {
					for (uint i = 0; i < 7; i++) {
						if (!HasBit(statspec->disallowed_lengths, i)) {
							this->RaiseWidget(_settings_client.gui.station_platlength + WID_BRAS_PLATFORM_LEN_BEGIN);
							_settings_client.gui.station_platlength = i + 1;
							break;
						}
					}
				}
				if (statspec != nullptr && HasBit(statspec->disallowed_platforms, _settings_client.gui.station_numtracks - 1)) {
					for (uint i = 0; i < 7; i++) {
						if (!HasBit(statspec->disallowed_platforms, i)) {
							this->RaiseWidget(_settings_client.gui.station_numtracks + WID_BRAS_PLATFORM_NUM_BEGIN);
							_settings_client.gui.station_numtracks = i + 1;
							break;
						}
					}
				}

				this->SetWidgetLoweredState(_settings_client.gui.station_numtracks + WID_BRAS_PLATFORM_NUM_BEGIN, !_settings_client.gui.station_dragdrop);
				this->SetWidgetLoweredState(_settings_client.gui.station_platlength + WID_BRAS_PLATFORM_LEN_BEGIN, !_settings_client.gui.station_dragdrop);
				SndClickBeep();
				this->SetDirty();
				CloseWindowById(WindowClass::JoinStation, 0);
				break;
			}

			case WID_BRAS_HIGHLIGHT_OFF:
			case WID_BRAS_HIGHLIGHT_ON:
				_settings_client.gui.station_show_coverage = (widget != WID_BRAS_HIGHLIGHT_OFF);

				this->SetWidgetLoweredState(WID_BRAS_HIGHLIGHT_OFF, !_settings_client.gui.station_show_coverage);
				this->SetWidgetLoweredState(WID_BRAS_HIGHLIGHT_ON, _settings_client.gui.station_show_coverage);
				SndClickBeep();
				this->SetDirty();
				SetViewportCatchmentStation(nullptr, true);
				break;

			default:
				this->PickerWindow::OnClick(pt, widget, click_count);
				break;
		}
	}

	void OnRealtimeTick([[maybe_unused]] uint delta_ms) override
	{
		CheckRedrawStationCoverage(this);
	}

	/**
	 * Handler for global hotkeys of the BuildRailStationWindow.
	 * @param hotkey Hotkey
	 * @return EventState::Handled if hotkey was accepted.
	 */
	static EventState BuildRailStationGlobalHotkeys(int hotkey)
	{
		if (_game_mode == GameMode::Menu) return EventState::NotHandled;
		Window *w = ShowStationBuilder(FindWindowById(WindowClass::BuildToolbar, TransportType::Rail));
		if (w == nullptr) return EventState::NotHandled;
		return w->OnHotkey(hotkey);
	}

	static inline HotkeyList hotkeys{"buildrailstation", {
		Hotkey('F', "focus_filter_box", PCWHK_FOCUS_FILTER_BOX),
	}, BuildRailStationGlobalHotkeys};
};

static constexpr std::initializer_list<NWidgetPart> _nested_station_builder_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::DarkGreen),
		NWidget(WWT_CAPTION, Colours::DarkGreen), SetStringTip(STR_STATION_BUILD_RAIL_CAPTION, STR_TOOLTIP_WINDOW_TITLE_DRAG_THIS),
		NWidget(WWT_SHADEBOX, Colours::DarkGreen),
		NWidget(WWT_DEFSIZEBOX, Colours::DarkGreen),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(NWID_VERTICAL),
			NWidgetFunction(MakePickerClassWidgets),
			NWidget(WWT_PANEL, Colours::DarkGreen),
				NWidget(NWID_VERTICAL), SetPIP(0, WidgetDimensions::unscaled.vsep_picker, 0), SetPadding(WidgetDimensions::unscaled.picker),
					NWidget(WWT_LABEL, Colours::Invalid), SetMinimalSize(144, 11), SetFill(1, 0), SetStringTip(STR_STATION_BUILD_ORIENTATION),
					NWidget(NWID_HORIZONTAL), SetPIP(0, WidgetDimensions::unscaled.hsep_normal, 0), SetPIPRatio(1, 0, 1),
						NWidget(WWT_PANEL, Colours::Grey, WID_BRAS_PLATFORM_DIR_X), SetFill(0, 0), SetToolTip(STR_STATION_BUILD_RAILROAD_ORIENTATION_TOOLTIP), EndContainer(),
						NWidget(WWT_PANEL, Colours::Grey, WID_BRAS_PLATFORM_DIR_Y), SetFill(0, 0), SetToolTip(STR_STATION_BUILD_RAILROAD_ORIENTATION_TOOLTIP), EndContainer(),
					EndContainer(),
					NWidget(WWT_LABEL, Colours::Invalid), SetMinimalSize(144, 11), SetFill(1, 0), SetStringTip(STR_STATION_BUILD_NUMBER_OF_TRACKS),
					NWidget(NWID_HORIZONTAL), SetPIPRatio(1, 0, 1),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_1), SetAspect(1.25f), SetStringTip(STR_BLACK_1, STR_STATION_BUILD_NUMBER_OF_TRACKS_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_2), SetAspect(1.25f), SetStringTip(STR_BLACK_2, STR_STATION_BUILD_NUMBER_OF_TRACKS_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_3), SetAspect(1.25f), SetStringTip(STR_BLACK_3, STR_STATION_BUILD_NUMBER_OF_TRACKS_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_4), SetAspect(1.25f), SetStringTip(STR_BLACK_4, STR_STATION_BUILD_NUMBER_OF_TRACKS_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_5), SetAspect(1.25f), SetStringTip(STR_BLACK_5, STR_STATION_BUILD_NUMBER_OF_TRACKS_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_6), SetAspect(1.25f), SetStringTip(STR_BLACK_6, STR_STATION_BUILD_NUMBER_OF_TRACKS_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_7), SetAspect(1.25f), SetStringTip(STR_BLACK_7, STR_STATION_BUILD_NUMBER_OF_TRACKS_TOOLTIP),
					EndContainer(),
					NWidget(WWT_LABEL, Colours::Invalid), SetMinimalSize(144, 11), SetFill(1, 0), SetStringTip(STR_STATION_BUILD_PLATFORM_LENGTH),
					NWidget(NWID_HORIZONTAL), SetPIPRatio(1, 0, 1),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_1), SetAspect(1.25f), SetStringTip(STR_BLACK_1, STR_STATION_BUILD_PLATFORM_LENGTH_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_2), SetAspect(1.25f), SetStringTip(STR_BLACK_2, STR_STATION_BUILD_PLATFORM_LENGTH_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_3), SetAspect(1.25f), SetStringTip(STR_BLACK_3, STR_STATION_BUILD_PLATFORM_LENGTH_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_4), SetAspect(1.25f), SetStringTip(STR_BLACK_4, STR_STATION_BUILD_PLATFORM_LENGTH_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_5), SetAspect(1.25f), SetStringTip(STR_BLACK_5, STR_STATION_BUILD_PLATFORM_LENGTH_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_6), SetAspect(1.25f), SetStringTip(STR_BLACK_6, STR_STATION_BUILD_PLATFORM_LENGTH_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_7), SetAspect(1.25f), SetStringTip(STR_BLACK_7, STR_STATION_BUILD_PLATFORM_LENGTH_TOOLTIP),
					EndContainer(),
					NWidget(NWID_HORIZONTAL), SetPIPRatio(1, 0, 1),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_DRAG_N_DROP), SetMinimalSize(75, 12), SetStringTip(STR_STATION_BUILD_DRAG_DROP, STR_STATION_BUILD_DRAG_DROP_TOOLTIP),
					EndContainer(),
					NWidget(WWT_LABEL, Colours::Invalid), SetStringTip(STR_STATION_BUILD_COVERAGE_AREA_TITLE), SetFill(1, 0),
					NWidget(NWID_HORIZONTAL), SetPIPRatio(1, 0, 1),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_HIGHLIGHT_OFF), SetMinimalSize(60, 12), SetStringTip(STR_STATION_BUILD_COVERAGE_OFF, STR_STATION_BUILD_COVERAGE_AREA_OFF_TOOLTIP),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_HIGHLIGHT_ON), SetMinimalSize(60, 12), SetStringTip(STR_STATION_BUILD_COVERAGE_ON, STR_STATION_BUILD_COVERAGE_AREA_ON_TOOLTIP),
					EndContainer(),
					NWidget(WWT_EMPTY, Colours::Invalid, WID_BRAS_COVERAGE_TEXTS), SetFill(1, 1), SetResize(1, 0), SetMinimalTextLines(2, 0),
				EndContainer(),
			EndContainer(),
		EndContainer(),
		NWidgetFunction(MakePickerTypeWidgets),
	EndContainer(),
};

/** A stepper button of the mobile station picker: 36×36, soft (round 10 design, 5). */
#define MOBILE_STATION_STEP(widget, tip) NWidget(WWT_PUSHTXTBTN, Colours::Grey, widget), SetMinimalSize(36, 36), SetStringTip(STR_EMPTY, tip)

/**
 * The station picker in the mobile layout's sheet slot (round 10 design, 5): orientation as two big buttons, size as
 * two steppers, the catchment switch, the join row, then accepts and supplies.
 */
static constexpr std::initializer_list<NWidgetPart> _nested_mobile_station_builder_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::DarkGreen, WID_BRAS_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(NWID_SELECTION, Colours::Invalid, WID_BRAS_SEL_TYPE_CHIP),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_BRAS_TYPE_CHIP), SetMinimalSize(80, 36), SetPadding(2, 6, 2, 0), SetToolTip(STR_PICKER_STATION_TYPE_TOOLTIP),
		EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::DarkGreen, WID_BRAS_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_MOBILE_STATION_CLOSE_TOOLTIP),
	EndContainer(),
	/* Every row resizes horizontally, so the picker fills a wide portrait sheet. */
	NWidget(WWT_PANEL, Colours::DarkGreen), SetResize(1, 1),
		NWidget(NWID_VERTICAL), SetPIP(0, 6, 0), SetPadding(0, 12, 12, 12),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0),
				NWidget(WWT_PANEL, Colours::Grey, WID_BRAS_PLATFORM_DIR_X), SetMinimalSize(120, 75), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_STATION_BUILD_RAILROAD_ORIENTATION_TOOLTIP), EndContainer(),
				NWidget(WWT_PANEL, Colours::Grey, WID_BRAS_PLATFORM_DIR_Y), SetMinimalSize(120, 75), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_STATION_BUILD_RAILROAD_ORIENTATION_TOOLTIP), EndContainer(),
			EndContainer(),
			NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0),
				NWidget(WWT_TEXT, Colours::Invalid, WID_BRAS_TRACKS_LABEL), SetMinimalSize(0, 36), SetFill(1, 0), SetResize(1, 0), SetTextStyle(TextColour::Black, FontSize::Normal), SetAlignment({AlignmentH::Start, AlignmentV::Middle}),
				MOBILE_STATION_STEP(WID_BRAS_TRACKS_MINUS, STR_MOBILE_STATION_FEWER_TRACKS_TOOLTIP),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_BRAS_TRACKS_VALUE), SetMinimalSize(36, 36),
				MOBILE_STATION_STEP(WID_BRAS_TRACKS_PLUS, STR_MOBILE_STATION_MORE_TRACKS_TOOLTIP),
				/* Never shown: the 1-7 buttons, which the picker's shared code still enables and disables. Inside a row,
				 * as a hidden selection in a vertical container would stop it resizing horizontally. */
				NWidget(NWID_SELECTION, Colours::Invalid, WID_BRAS_SEL_MOBILE_HIDDEN),
					NWidget(NWID_HORIZONTAL),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_1), NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_2),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_3), NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_4),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_5), NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_6),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_NUM_7),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_1), NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_2),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_3), NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_4),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_5), NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_6),
						NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAS_PLATFORM_LEN_7),
					EndContainer(),
				EndContainer(),
			EndContainer(),
			NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0),
				NWidget(WWT_TEXT, Colours::Invalid, WID_BRAS_LENGTH_LABEL), SetMinimalSize(0, 36), SetFill(1, 0), SetResize(1, 0), SetTextStyle(TextColour::Black, FontSize::Normal), SetAlignment({AlignmentH::Start, AlignmentV::Middle}),
				MOBILE_STATION_STEP(WID_BRAS_LENGTH_MINUS, STR_MOBILE_STATION_SHORTER_TOOLTIP),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_BRAS_LENGTH_VALUE), SetMinimalSize(36, 36),
				MOBILE_STATION_STEP(WID_BRAS_LENGTH_PLUS, STR_MOBILE_STATION_LONGER_TOOLTIP),
			EndContainer(),
			/* A plain row with a switch: a panel, which draws nothing on the one surface. */
			NWidget(WWT_PANEL, Colours::Grey, WID_BRAS_COVERAGE_TOGGLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_STATION_BUILD_COVERAGE_AREA_ON_TOOLTIP), EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_BRAS_SEL_JOIN),
				NWidget(WWT_DROPDOWN, Colours::Grey, WID_BRAS_JOIN), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_STATION_JOIN_TOOLTIP),
			EndContainer(),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_BRAS_COVERAGE_TEXTS), SetFill(1, 1), SetResize(1, 1), SetMinimalTextLines(2, 0),
		EndContainer(),
	EndContainer(),
};

#undef MOBILE_STATION_STEP

static WindowDesc _mobile_station_builder_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::BuildStation, WindowClass::BuildToolbar,
	WindowDefaultFlag::Construction,
	_nested_mobile_station_builder_widgets,
	&BuildRailStationWindow::hotkeys
);

/** High level window description of the station-build window (default & newGRF) */
static WindowDesc _station_builder_desc(
	WindowPosition::Automatic, "build_station_rail", 0, 0,
	WindowClass::BuildStation, WindowClass::BuildToolbar,
	WindowDefaultFlag::Construction,
	_nested_station_builder_widgets,
	&BuildRailStationWindow::hotkeys
);

/**
 * Open station build window.
 * @param parent The parent window.
 * @return The created window.
 */
static Window *ShowStationBuilder(Window *parent)
{
	if (IsMobileLayout()) {
		Window *w = new BuildRailStationWindow(_mobile_station_builder_desc, parent, true);
		MobileShowInSheet(w);
		return w;
	}
	return new BuildRailStationWindow(_station_builder_desc, parent);
}

struct BuildSignalWindow : public PickerWindowBase {
private:
	Dimension sig_sprite_size{}; ///< Maximum size of signal GUI sprites.
	int sig_sprite_bottom_offset = 0; ///< Maximum extent of signal GUI sprite from reference point towards bottom.

	/**
	 * Draw dynamic a signal-sprite in a button in the signal GUI
	 * @param r The rectangle to draw the sprite in.
	 * @param image        the sprite to draw
	 */
	void DrawSignalSprite(const Rect &r, SpriteID image) const
	{
		Point offset;
		Dimension sprite_size = GetSpriteSize(image, &offset);
		Rect ir = r.Shrink(WidgetDimensions::scaled.imgbtn);
		int x = CentreBounds(ir.left, ir.right, sprite_size.width - offset.x) - offset.x; // centered
		int y = ir.top - sig_sprite_bottom_offset +
				(ir.Height() + sig_sprite_size.height) / 2; // aligned to bottom

		DrawSprite(image, PAL_NONE, x, y);
	}

	/** Show or hide buttons for non-path signals in the signal GUI */
	void SetSignalUIMode()
	{
		bool show_non_path_signals = ShowAllSignalTypes();

		this->GetWidget<NWidgetStacked>(WID_BS_BLOCK_SEL)->SetDisplayedPlane(show_non_path_signals ? 0 : SZSP_NONE);
		/* In the mobile layout this is the row of entry, exit and combo signals, in a vertical container. */
		this->GetWidget<NWidgetStacked>(WID_BS_BLOCK_SPACER_SEL)->SetDisplayedPlane(show_non_path_signals ? 0 : (this->mobile ? SZSP_HORIZONTAL : SZSP_NONE));
	}

	/**
	 * Mobile layout: the short name of a signal type, as on its button.
	 * @param type The type.
	 * @return The name.
	 */
	static StringID GetMobileSignalName(SignalType type)
	{
		switch (type) {
			case SignalType::Block: return STR_MOBILE_SIGNAL_BLOCK;
			case SignalType::Entry: return STR_MOBILE_SIGNAL_ENTRY;
			case SignalType::Exit: return STR_MOBILE_SIGNAL_EXIT;
			case SignalType::Combo: return STR_MOBILE_SIGNAL_COMBO;
			case SignalType::Path: return STR_MOBILE_SIGNAL_PATH;
			default: return STR_MOBILE_SIGNAL_PATH_ONEWAY;
		}
	}

	/** Mobile layout: toggle the rail toolbar's remove mode; a pending selection of the other mode is dropped. */
	void ToggleRemove()
	{
		BuildRailToolbarWindow *toolbar = dynamic_cast<BuildRailToolbarWindow *>(FindWindowById(WindowClass::BuildToolbar, TransportType::Rail));
		if (toolbar == nullptr) return;
		MobileBuildCancel();
		ToggleRailButton_Remove(toolbar);
		toolbar->UpdateMobileHint();
		toolbar->InvalidateData();
	}

	/**
	 * Mobile layout: a click on the picker.
	 * @param widget The widget.
	 */
	void OnMobileClick(WidgetID widget)
	{
		switch (widget) {
			case WID_BS_CLOSE:
				/* Drops the signal tool, which closes this picker. */
				ResetObjectToPlace();
				return;

			case WID_BS_MOBILE_ELECTRIC:
			case WID_BS_MOBILE_SEMAPHORE:
				_cur_signal_variant = widget == WID_BS_MOBILE_ELECTRIC ? SignalVariant::Electric : SignalVariant::Semaphore;
				break;

			case WID_BS_ELECTRIC_NORM:
			case WID_BS_ELECTRIC_ENTRY:
			case WID_BS_ELECTRIC_EXIT:
			case WID_BS_ELECTRIC_COMBO:
			case WID_BS_ELECTRIC_PBS:
			case WID_BS_ELECTRIC_PBS_OWAY:
				/* The type buttons; the variant is chosen apart. */
				_cur_signal_type = static_cast<SignalType>(widget - WID_BS_ELECTRIC_NORM);
				_settings_client.gui.default_signal_type = _cur_signal_type;
				if (_remove_button_clicked) this->ToggleRemove();
				break;

			case WID_BS_CONVERT:
				_convert_signal_button = !_convert_signal_button;
				if (_convert_signal_button && _remove_button_clicked) this->ToggleRemove();
				break;

			case WID_BS_REMOVE:
				/* The toolbar's Remove, which is hidden while the picker fills the sheet. */
				this->ToggleRemove();
				if (_remove_button_clicked) _convert_signal_button = false;
				break;

			case WID_BS_DRAG_SIGNALS_DENSITY_DECREASE:
				if (_settings_client.gui.drag_signals_density > 1) _settings_client.gui.drag_signals_density--;
				break;

			case WID_BS_DRAG_SIGNALS_DENSITY_INCREASE:
				if (_settings_client.gui.drag_signals_density < 20) _settings_client.gui.drag_signals_density++;
				break;

			default: return;
		}
		SndClickBeep();
		this->InvalidateData();
		/* The pending signals follow the picker: type, spacing, Change. */
		MobileBuildReestimate();
	}

public:
	const bool mobile; ///< Uses the mobile layout, in the sheet slot.

	BuildSignalWindow(WindowDesc &desc, Window *parent, bool mobile = false) : PickerWindowBase(desc, parent), mobile(mobile)
	{
		this->CreateNestedTree();
		this->SetSignalUIMode();
		this->FinishInitNested(TransportType::Rail);
		this->OnInvalidateData();
	}

	void Close([[maybe_unused]] int data = 0) override
	{
		_convert_signal_button = false;
		this->PickerWindowBase::Close();
	}

	void OnInit() override
	{
		/* Calculate maximum signal sprite size. */
		this->sig_sprite_size.width = 0;
		this->sig_sprite_size.height = 0;
		this->sig_sprite_bottom_offset = 0;
		const RailTypeInfo *rti = GetRailTypeInfo(_cur_railtype);
		for (SignalType type : EnumRange(SignalType::End)) {
			for (SignalVariant variant : {SignalVariant::Electric, SignalVariant::Semaphore}) {
				for (SignalState state : {SignalState::Red, SignalState::Green}) {
					Point offset;
					Dimension sprite_size = GetSpriteSize(rti->gui_sprites.signals[type][variant][state], &offset);
					this->sig_sprite_bottom_offset = std::max<int>(this->sig_sprite_bottom_offset, sprite_size.height);
					this->sig_sprite_size.width = std::max<int>(this->sig_sprite_size.width, sprite_size.width - offset.x);
					this->sig_sprite_size.height = std::max<int>(this->sig_sprite_size.height, sprite_size.height - offset.y);
				}
			}
		}
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (this->mobile) {
			if (widget == WID_BS_TITLE) size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
			return;
		}
		if (widget == WID_BS_DRAG_SIGNALS_DENSITY_LABEL) {
			/* Two digits for signals density. */
			size.width = std::max(size.width, 2 * GetDigitWidth() + padding.width + WidgetDimensions::scaled.framerect.Horizontal());
		} else if (IsInsideMM(widget, WID_BS_SEMAPHORE_NORM, WID_BS_ELECTRIC_PBS_OWAY + 1)) {
			size.width = std::max(size.width, this->sig_sprite_size.width + padding.width);
			size.height = std::max(size.height, this->sig_sprite_size.height + padding.height);
		}
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		switch (widget) {
			case WID_BS_DRAG_SIGNALS_DENSITY_LABEL:
				if (this->mobile) return GetString(STR_MOBILE_SIGNAL_EVERY, _settings_client.gui.drag_signals_density);
				return GetString(STR_JUST_INT, _settings_client.gui.drag_signals_density);

			default:
				return this->Window::GetWidgetString(widget, stringid);
		}
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (this->mobile) {
			int line = GetCharacterHeight(FontSize::Normal);
			Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
			if (widget == WID_BS_TITLE) {
				DrawMobileTitle(r, GetString(STR_MOBILE_SIGNAL_TITLE));
			} else if (widget == WID_BS_CONVERT || widget == WID_BS_REMOVE) {
				bool on = widget == WID_BS_CONVERT ? _convert_signal_button : _remove_button_clicked;
				DrawString(tr.left, tr.right, CentreBounds(r.top, r.bottom, line), widget == WID_BS_CONVERT ? STR_MOBILE_SIGNAL_CHANGE : STR_MOBILE_SIGNAL_REMOVE, TextColour::Black);
				DrawString(tr.left, tr.right, CentreBounds(r.top, r.bottom, line), on ? STR_MOBILE_ON : STR_MOBILE_OFF, on ? (widget == WID_BS_REMOVE ? TextColour::Red : TextColour::DarkGreen) : TextColour::Black, AlignmentH::End);
			} else if (IsInsideMM(widget, WID_BS_ELECTRIC_NORM, WID_BS_ELECTRIC_PBS_OWAY + 1)) {
				/* The signal in the chosen variant, and its short name beside it. */
				SignalType type = static_cast<SignalType>(widget - WID_BS_ELECTRIC_NORM);
				bool lowered = this->IsWidgetLowered(widget);
				SpriteID sprite = GetRailTypeInfo(_cur_railtype)->gui_sprites.signals[type][_cur_signal_variant][lowered ? SignalState::Green : SignalState::Red];
				bool rtl = _current_text_dir == TD_RTL;
				Rect icon = tr.WithWidth(this->sig_sprite_size.width + WidgetDimensions::scaled.imgbtn.Horizontal(), rtl);
				this->DrawSignalSprite(icon.WithY(r.top, r.bottom), sprite);
				Rect text = tr.Indent(icon.Width() + WidgetDimensions::scaled.hsep_normal, rtl);
				DrawString(text.left, text.right, CentreBounds(r.top, r.bottom, line), GetMobileSignalName(type), TextColour::Black);
			}
			return;
		}
		if (IsInsideMM(widget, WID_BS_SEMAPHORE_NORM, WID_BS_ELECTRIC_PBS_OWAY + 1)) {
			/* Extract signal from widget number. */
			SignalType type = static_cast<SignalType>((widget - WID_BS_SEMAPHORE_NORM) % to_underlying(SignalType::End));
			SignalVariant var = static_cast<SignalVariant>(to_underlying(SignalVariant::Semaphore) - (widget - WID_BS_SEMAPHORE_NORM) / to_underlying(SignalType::End)); // SignalVariant order is reversed compared to the widgets.
			SpriteID sprite = GetRailTypeInfo(_cur_railtype)->gui_sprites.signals[type][var][static_cast<SignalState>(this->IsWidgetLowered(widget))];

			this->DrawSignalSprite(r, sprite);
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (this->mobile) {
			this->OnMobileClick(widget);
			return;
		}
		switch (widget) {
			case WID_BS_SEMAPHORE_NORM:
			case WID_BS_SEMAPHORE_ENTRY:
			case WID_BS_SEMAPHORE_EXIT:
			case WID_BS_SEMAPHORE_COMBO:
			case WID_BS_SEMAPHORE_PBS:
			case WID_BS_SEMAPHORE_PBS_OWAY:
			case WID_BS_ELECTRIC_NORM:
			case WID_BS_ELECTRIC_ENTRY:
			case WID_BS_ELECTRIC_EXIT:
			case WID_BS_ELECTRIC_COMBO:
			case WID_BS_ELECTRIC_PBS:
			case WID_BS_ELECTRIC_PBS_OWAY:
				this->RaiseWidget((_cur_signal_variant == SignalVariant::Electric ? WID_BS_ELECTRIC_NORM : WID_BS_SEMAPHORE_NORM) + to_underlying(_cur_signal_type));

				_cur_signal_type = static_cast<SignalType>((uint)((widget - WID_BS_SEMAPHORE_NORM) % to_underlying(SignalType::End)));
				_cur_signal_variant = widget >= WID_BS_ELECTRIC_NORM ? SignalVariant::Electric : SignalVariant::Semaphore;

				/* Update default (last-used) signal type in config file. */
				_settings_client.gui.default_signal_type = _cur_signal_type;

				/* If 'remove' button of rail build toolbar is active, disable it. */
				if (_remove_button_clicked) {
					Window *w = FindWindowById(WindowClass::BuildToolbar, TransportType::Rail);
					if (w != nullptr) ToggleRailButton_Remove(w);
				}

				SndClickBeep();
				break;

			case WID_BS_CONVERT:
				_convert_signal_button = !_convert_signal_button;
				SndClickBeep();
				break;

			case WID_BS_DRAG_SIGNALS_DENSITY_DECREASE:
				if (_settings_client.gui.drag_signals_density > 1) {
					_settings_client.gui.drag_signals_density--;
				}
				break;

			case WID_BS_DRAG_SIGNALS_DENSITY_INCREASE:
				if (_settings_client.gui.drag_signals_density < 20) {
					_settings_client.gui.drag_signals_density++;
				}
				break;

			default: break;
		}

		this->InvalidateData();
	}

	/**
	 * Some data on this window has become invalid.
	 * @param data Information about the changed data.
	 * @param gui_scope Whether the call is done from GUI scope. You may not do everything when not in GUI scope. See #InvalidateWindowData() for details.
	 */
	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		if (this->mobile) {
			for (SignalType type : EnumRange(SignalType::End)) this->SetWidgetLoweredState(WID_BS_ELECTRIC_NORM + to_underlying(type), type == _cur_signal_type);
			this->SetWidgetLoweredState(WID_BS_MOBILE_ELECTRIC, _cur_signal_variant == SignalVariant::Electric);
			this->SetWidgetLoweredState(WID_BS_MOBILE_SEMAPHORE, _cur_signal_variant == SignalVariant::Semaphore);
			this->SetWidgetLoweredState(WID_BS_CONVERT, _convert_signal_button);
			this->SetWidgetLoweredState(WID_BS_REMOVE, _remove_button_clicked);
		} else {
			this->LowerWidget((_cur_signal_variant == SignalVariant::Electric ? WID_BS_ELECTRIC_NORM : WID_BS_SEMAPHORE_NORM) + to_underlying(_cur_signal_type));
		}

		this->SetWidgetLoweredState(WID_BS_CONVERT, _convert_signal_button);

		this->SetWidgetDisabledState(WID_BS_DRAG_SIGNALS_DENSITY_DECREASE, _settings_client.gui.drag_signals_density == 1);
		this->SetWidgetDisabledState(WID_BS_DRAG_SIGNALS_DENSITY_INCREASE, _settings_client.gui.drag_signals_density == 20);
	}
};

/** Nested widget definition of the build signal window */
static constexpr std::initializer_list<NWidgetPart> _nested_signal_builder_widgets = {
	/* Title bar and buttons. */
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::DarkGreen),
		NWidget(WWT_CAPTION, Colours::DarkGreen, WID_BS_CAPTION), SetStringTip(STR_BUILD_SIGNAL_CAPTION, STR_TOOLTIP_WINDOW_TITLE_DRAG_THIS),
	EndContainer(),

	/* Container for both signal groups, spacers, and convert/autofill buttons. */
	NWidget(NWID_HORIZONTAL),
		/* Block signals (can be hidden). */
		NWidget(NWID_SELECTION, Colours::Invalid, WID_BS_BLOCK_SEL),
			NWidget(NWID_VERTICAL, NWidContainerFlag::EqualSize),
				/* Semaphore block signals. */
				NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
					NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_SEMAPHORE_NORM), SetToolTip(STR_BUILD_SIGNAL_SEMAPHORE_NORM_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
					NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_SEMAPHORE_ENTRY), SetToolTip(STR_BUILD_SIGNAL_SEMAPHORE_ENTRY_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
					NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_SEMAPHORE_EXIT), SetToolTip(STR_BUILD_SIGNAL_SEMAPHORE_EXIT_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
					NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_SEMAPHORE_COMBO), SetToolTip(STR_BUILD_SIGNAL_SEMAPHORE_COMBO_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
				EndContainer(),
				/* Electric block signals. */
				NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
					NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_ELECTRIC_NORM), SetToolTip(STR_BUILD_SIGNAL_ELECTRIC_NORM_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
					NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_ELECTRIC_ENTRY), SetToolTip(STR_BUILD_SIGNAL_ELECTRIC_ENTRY_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
					NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_ELECTRIC_EXIT), SetToolTip(STR_BUILD_SIGNAL_ELECTRIC_EXIT_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
					NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_ELECTRIC_COMBO), SetToolTip(STR_BUILD_SIGNAL_ELECTRIC_COMBO_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
				EndContainer(),
			EndContainer(),
		EndContainer(),

		/* Divider (only shown if block signals visible). */
		NWidget(NWID_SELECTION, Colours::Invalid, WID_BS_BLOCK_SPACER_SEL),
			NWidget(WWT_PANEL, Colours::DarkGreen), SetFill(0, 0), SetToolbarSpacerMinimalSize(), EndContainer(),
		EndContainer(),

		/* Path signals. */
		NWidget(NWID_VERTICAL, NWidContainerFlag::EqualSize),
			/* Semaphore path signals. */
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
				NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_SEMAPHORE_PBS), SetToolTip(STR_BUILD_SIGNAL_SEMAPHORE_PBS_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
				NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_SEMAPHORE_PBS_OWAY), SetToolTip(STR_BUILD_SIGNAL_SEMAPHORE_PBS_OWAY_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
			EndContainer(),
			/* Electric path signals. */
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
				NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_ELECTRIC_PBS), SetToolTip(STR_BUILD_SIGNAL_ELECTRIC_PBS_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
				NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_ELECTRIC_PBS_OWAY), SetToolTip(STR_BUILD_SIGNAL_ELECTRIC_PBS_OWAY_TOOLTIP), SetToolbarMinimalSize(1), EndContainer(),
			EndContainer(),
		EndContainer(),

		/* Convert/autofill buttons. */
		NWidget(NWID_VERTICAL, NWidContainerFlag::EqualSize),
			NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_BS_CONVERT), SetSpriteTip(SPR_IMG_SIGNAL_CONVERT, STR_BUILD_SIGNAL_CONVERT_TOOLTIP), SetFill(0, 1),
			NWidget(WWT_PANEL, Colours::DarkGreen), SetToolTip(STR_BUILD_SIGNAL_DRAG_SIGNALS_DENSITY_TOOLTIP), SetFill(0, 1),
				NWidget(NWID_VERTICAL), SetPadding(2), SetPIPRatio(1, 0, 1),
					NWidget(WWT_LABEL, Colours::Invalid, WID_BS_DRAG_SIGNALS_DENSITY_LABEL), SetToolTip(STR_BUILD_SIGNAL_DRAG_SIGNALS_DENSITY_TOOLTIP), SetTextStyle(TextColour::Orange), SetFill(1, 1),
					NWidget(NWID_HORIZONTAL), SetPIPRatio(1, 0, 1),
						NWidget(WWT_PUSHARROWBTN, Colours::Grey, WID_BS_DRAG_SIGNALS_DENSITY_DECREASE), SetMinimalSize(9, 12), SetArrowWidgetTypeTip(ArrowWidgetType::Decrease, STR_BUILD_SIGNAL_DRAG_SIGNALS_DENSITY_DECREASE_TOOLTIP),
						NWidget(WWT_PUSHARROWBTN, Colours::Grey, WID_BS_DRAG_SIGNALS_DENSITY_INCREASE), SetMinimalSize(9, 12), SetArrowWidgetTypeTip(ArrowWidgetType::Increase, STR_BUILD_SIGNAL_DRAG_SIGNALS_DENSITY_INCREASE_TOOLTIP),
					EndContainer(),
				EndContainer(),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

/** Signal selection window description */
static WindowDesc _signal_builder_desc(
	WindowPosition::Automatic, {}, 0, 0,
	WindowClass::BuildSignal, WindowClass::BuildToolbar,
	WindowDefaultFlag::Construction,
	_nested_signal_builder_widgets
);

/** A signal type button of the mobile picker: the signal sprite and its short name. */
#define MOBILE_SIGNAL_BUTTON(widget, tooltip) \
	NWidget(WWT_PANEL, Colours::Grey, widget), SetMinimalSize(80, 40), SetFill(1, 0), SetResize(1, 0), SetToolTip(tooltip), EndContainer()

/** The signal picker of the mobile layout, in the sheet slot (round 5 design, batch 3). */
static constexpr std::initializer_list<NWidgetPart> _nested_mobile_signal_builder_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::DarkGreen, WID_BS_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::DarkGreen, WID_BS_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_MOBILE_SIGNAL_CLOSE_TOOLTIP),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::DarkGreen), SetResize(1, 1),
		NWidget(NWID_VERTICAL), SetPIP(0, 4, 0), SetPadding(0, 4, 4, 4),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 4, 0),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_BS_MOBILE_ELECTRIC), SetMinimalSize(80, 32), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_SIGNAL_ELECTRIC, STR_MOBILE_SIGNAL_ELECTRIC),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_BS_MOBILE_SEMAPHORE), SetMinimalSize(80, 32), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_SIGNAL_SEMAPHORE, STR_MOBILE_SIGNAL_SEMAPHORE),
			EndContainer(),
			NWidget(WWT_TEXT, Colours::Invalid), SetFill(1, 0), SetResize(1, 0), SetPadding(0, MOBILE_TEXT_INSET, 0, MOBILE_TEXT_INSET), SetStringTip(STR_MOBILE_SIGNAL_TYPE), SetTextStyle(TextColour::Black, FontSize::Normal),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 4, 0),
				MOBILE_SIGNAL_BUTTON(WID_BS_ELECTRIC_PBS, STR_BUILD_SIGNAL_ELECTRIC_PBS_TOOLTIP),
				MOBILE_SIGNAL_BUTTON(WID_BS_ELECTRIC_PBS_OWAY, STR_BUILD_SIGNAL_ELECTRIC_PBS_OWAY_TOOLTIP),
				NWidget(NWID_SELECTION, Colours::Invalid, WID_BS_BLOCK_SEL),
					MOBILE_SIGNAL_BUTTON(WID_BS_ELECTRIC_NORM, STR_BUILD_SIGNAL_ELECTRIC_NORM_TOOLTIP),
				EndContainer(),
			EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_BS_BLOCK_SPACER_SEL),
				NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 4, 0),
					MOBILE_SIGNAL_BUTTON(WID_BS_ELECTRIC_ENTRY, STR_BUILD_SIGNAL_ELECTRIC_ENTRY_TOOLTIP),
					MOBILE_SIGNAL_BUTTON(WID_BS_ELECTRIC_EXIT, STR_BUILD_SIGNAL_ELECTRIC_EXIT_TOOLTIP),
					MOBILE_SIGNAL_BUTTON(WID_BS_ELECTRIC_COMBO, STR_BUILD_SIGNAL_ELECTRIC_COMBO_TOOLTIP),
				EndContainer(),
			EndContainer(),
			NWidget(WWT_TEXT, Colours::Invalid), SetFill(1, 0), SetResize(1, 0), SetPadding(0, MOBILE_TEXT_INSET, 0, MOBILE_TEXT_INSET), SetStringTip(STR_MOBILE_SIGNAL_SPACING), SetTextStyle(TextColour::Black, FontSize::Normal),
			NWidget(NWID_HORIZONTAL), SetPIP(0, 4, 0),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_BS_DRAG_SIGNALS_DENSITY_DECREASE), SetMinimalSize(48, 36), SetStringTip(STR_MOBILE_MINUS, STR_BUILD_SIGNAL_DRAG_SIGNALS_DENSITY_DECREASE_TOOLTIP),
				NWidget(WWT_TEXT, Colours::Invalid, WID_BS_DRAG_SIGNALS_DENSITY_LABEL), SetMinimalSize(0, 36), SetFill(1, 0), SetResize(1, 0), SetAlignment({AlignmentH::Centre, AlignmentV::Middle}), SetTextStyle(TextColour::Black, FontSize::Normal), SetToolTip(STR_BUILD_SIGNAL_DRAG_SIGNALS_DENSITY_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_BS_DRAG_SIGNALS_DENSITY_INCREASE), SetMinimalSize(48, 36), SetStringTip(STR_MOBILE_PLUS, STR_BUILD_SIGNAL_DRAG_SIGNALS_DENSITY_INCREASE_TOOLTIP),
			EndContainer(),
			NWidget(WWT_PANEL, Colours::Grey, WID_BS_CONVERT), SetMinimalSize(0, 32), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_SIGNAL_CHANGE_TOOLTIP), EndContainer(),
			NWidget(WWT_PANEL, Colours::Grey, WID_BS_REMOVE), SetMinimalSize(0, 32), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_SIGNAL_REMOVE_TOOLTIP), EndContainer(),
			NWidget(NWID_SPACER), SetFill(1, 1), SetResize(1, 1),
		EndContainer(),
	EndContainer(),
};

#undef MOBILE_SIGNAL_BUTTON

static WindowDesc _mobile_signal_builder_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::BuildSignal, WindowClass::BuildToolbar,
	WindowDefaultFlag::Construction,
	_nested_mobile_signal_builder_widgets
);

/**
 * Open the signal selection window
 * @param parent The parent window.
 */
static void ShowSignalBuilder(Window *parent)
{
	if (IsMobileLayout()) {
		MobileShowInSheet(new BuildSignalWindow(_mobile_signal_builder_desc, parent, true));
		return;
	}
	new BuildSignalWindow(_signal_builder_desc, parent);
}

struct BuildRailDepotWindow : public PickerWindowBase {
	BuildRailDepotWindow(WindowDesc &desc, Window *parent) : PickerWindowBase(desc, parent)
	{
		this->InitNested(TransportType::Rail);
		this->LowerWidget(WID_BRAD_DEPOT_NE + _build_depot_direction);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (!IsInsideMM(widget, WID_BRAD_DEPOT_NE, WID_BRAD_DEPOT_NW + 1)) return;

		size.width  = ScaleGUITrad(64) + WidgetDimensions::scaled.fullbevel.Horizontal();
		size.height = ScaleGUITrad(48) + WidgetDimensions::scaled.fullbevel.Vertical();
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (!IsInsideMM(widget, WID_BRAD_DEPOT_NE, WID_BRAD_DEPOT_NW + 1)) return;

		DrawPixelInfo tmp_dpi;
		Rect ir = r.Shrink(WidgetDimensions::scaled.bevel);
		if (FillDrawPixelInfo(&tmp_dpi, ir)) {
			AutoRestoreBackup dpi_backup(_cur_dpi, &tmp_dpi);
			int x = (ir.Width()  - ScaleSpriteTrad(64)) / 2 + ScaleSpriteTrad(31);
			int y = (ir.Height() + ScaleSpriteTrad(48)) / 2 - ScaleSpriteTrad(31);
			DrawTrainDepotSprite(x, y, static_cast<DiagDirection>(widget - WID_BRAD_DEPOT_NE + to_underlying(DiagDirection::NE)), _cur_railtype);
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_BRAD_DEPOT_NE:
			case WID_BRAD_DEPOT_SE:
			case WID_BRAD_DEPOT_SW:
			case WID_BRAD_DEPOT_NW:
				this->RaiseWidget(WID_BRAD_DEPOT_NE + _build_depot_direction);
				_build_depot_direction = (DiagDirection)(widget - WID_BRAD_DEPOT_NE);
				this->LowerWidget(WID_BRAD_DEPOT_NE + _build_depot_direction);
				SndClickBeep();
				this->SetDirty();
				break;
		}
	}
};

/** Nested widget definition of the build rail depot window */
static constexpr std::initializer_list<NWidgetPart> _nested_build_depot_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::DarkGreen),
		NWidget(WWT_CAPTION, Colours::DarkGreen), SetStringTip(STR_BUILD_DEPOT_TRAIN_ORIENTATION_CAPTION, STR_TOOLTIP_WINDOW_TITLE_DRAG_THIS),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::DarkGreen),
		NWidget(NWID_HORIZONTAL_LTR), SetPIP(0, WidgetDimensions::unscaled.hsep_normal, 0), SetPIPRatio(1, 0, 1), SetPadding(WidgetDimensions::unscaled.picker),
			NWidget(NWID_VERTICAL), SetPIP(0, WidgetDimensions::unscaled.vsep_normal, 0),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAD_DEPOT_NW), SetToolTip(STR_BUILD_DEPOT_TRAIN_ORIENTATION_TOOLTIP),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAD_DEPOT_SW), SetToolTip(STR_BUILD_DEPOT_TRAIN_ORIENTATION_TOOLTIP),
			EndContainer(),
			NWidget(NWID_VERTICAL), SetPIP(0, WidgetDimensions::unscaled.vsep_normal, 0),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAD_DEPOT_NE), SetToolTip(STR_BUILD_DEPOT_TRAIN_ORIENTATION_TOOLTIP),
				NWidget(WWT_TEXTBTN, Colours::Grey, WID_BRAD_DEPOT_SE), SetToolTip(STR_BUILD_DEPOT_TRAIN_ORIENTATION_TOOLTIP),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

/** Window definition for the build rail depot window. */
static WindowDesc _build_depot_desc(
	WindowPosition::Automatic, {}, 0, 0,
	WindowClass::BuildDepot, WindowClass::BuildToolbar,
	WindowDefaultFlag::Construction,
	_nested_build_depot_widgets
);

static void ShowBuildTrainDepotPicker(Window *parent)
{
	new BuildRailDepotWindow(_build_depot_desc, parent);
}

class WaypointPickerCallbacks : public PickerCallbacksNewGRFClass<StationClass> {
public:
	WaypointPickerCallbacks() : PickerCallbacksNewGRFClass<StationClass>("fav_waypoints") {}

	GrfSpecFeature GetFeature() const override { return GrfSpecFeature::Stations; }

	StringID GetClassTooltip() const override { return STR_PICKER_WAYPOINT_CLASS_TOOLTIP; }
	StringID GetTypeTooltip() const override { return STR_PICKER_WAYPOINT_TYPE_TOOLTIP; }
	StringID GetCollectionTooltip() const override { return STR_PICKER_WAYPOINT_COLLECTION_TOOLTIP; }

	bool IsActive() const override
	{
		for (const auto &cls : StationClass::Classes()) {
			if (!IsWaypointClass(cls)) continue;
			for (const auto *spec : cls.Specs()) {
				if (spec != nullptr) return true;
			}
		}
		return false;
	}

	bool HasClassChoice() const override
	{
		return std::ranges::count_if(StationClass::Classes(), [](const auto &cls) { return IsWaypointClass(cls); }) > 1;
	}

	void Close(int) override { ResetObjectToPlace(); }
	int GetSelectedClass() const override { return _waypoint_gui.sel_class.base(); }
	void SetSelectedClass(int id) const override { _waypoint_gui.sel_class = this->GetClassIndex(id); }

	StringID GetClassName(int id) const override
	{
		const auto *sc = GetClass(id);
		if (!IsWaypointClass(*sc)) return INVALID_STRING_ID;
		return sc->name;
	}

	int GetSelectedType() const override { return _waypoint_gui.sel_type; }
	void SetSelectedType(int id) const override { _waypoint_gui.sel_type = id; }

	StringID GetTypeName(int cls_id, int id) const override
	{
		const auto *spec = this->GetSpec(cls_id, id);
		return (spec == nullptr) ? STR_STATION_CLASS_WAYP_WAYPOINT : spec->name;
	}

	std::span<const BadgeID> GetTypeBadges(int cls_id, int id) const override
	{
		const auto *spec = this->GetSpec(cls_id, id);
		if (spec == nullptr) return {};
		return spec->badges;
	}

	bool IsTypeAvailable(int cls_id, int id) const override
	{
		return IsStationAvailable(this->GetSpec(cls_id, id));
	}

	void DrawType(int x, int y, int cls_id, int id) const override
	{
		DrawWaypointSprite(x, y, this->GetClassIndex(cls_id), id, _cur_railtype);
	}

	void FillUsedItems(std::set<PickerItem> &items) override
	{
		bool default_added = false;
		for (const Waypoint *wp : Waypoint::Iterate()) {
			if (wp->owner != _local_company || HasBit(wp->waypoint_flags, WPF_ROAD)) continue;
			if (!default_added && StationUsesDefaultType(wp)) {
				items.insert({GrfID{}, 0, STAT_CLASS_WAYP.base(), 0});
				default_added = true;
			}
			for (const auto &sm : wp->speclist) {
				if (sm.spec == nullptr) continue;
				items.insert({sm.grfid, sm.localidx, sm.spec->class_index.base(), sm.spec->index});
			}
		}
	}

	static WaypointPickerCallbacks instance;
};
/* static */ WaypointPickerCallbacks WaypointPickerCallbacks::instance;

struct BuildRailWaypointWindow : public PickerWindow {
	BuildRailWaypointWindow(WindowDesc &desc, Window *parent) : PickerWindow(desc, parent, TransportType::Rail, WaypointPickerCallbacks::instance)
	{
		this->ConstructWindow();
	}

	static inline HotkeyList hotkeys{"buildrailwaypoint", {
		Hotkey('F', "focus_filter_box", PCWHK_FOCUS_FILTER_BOX),
	}};
};

/** Nested widget definition for the build NewGRF rail waypoint window */
static constexpr std::initializer_list<NWidgetPart> _nested_build_waypoint_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::DarkGreen),
		NWidget(WWT_CAPTION, Colours::DarkGreen), SetStringTip(STR_WAYPOINT_CAPTION, STR_TOOLTIP_WINDOW_TITLE_DRAG_THIS),
		NWidget(WWT_SHADEBOX, Colours::DarkGreen),
		NWidget(WWT_DEFSIZEBOX, Colours::DarkGreen),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidgetFunction(MakePickerClassWidgets),
		NWidgetFunction(MakePickerTypeWidgets),
	EndContainer(),
};

/** Window definition for the build rail waypoint window. */
static WindowDesc _build_waypoint_desc(
	WindowPosition::Automatic, "build_waypoint", 0, 0,
	WindowClass::BuildWaypoint, WindowClass::BuildToolbar,
	WindowDefaultFlag::Construction,
	_nested_build_waypoint_widgets,
	&BuildRailWaypointWindow::hotkeys
);

static void ShowBuildWaypointPicker(Window *parent)
{
	if (!WaypointPickerCallbacks::instance.IsActive()) return;
	new BuildRailWaypointWindow(_build_waypoint_desc, parent);
}

/**
 * Initialize rail building GUI settings
 */
void InitializeRailGui()
{
	_build_depot_direction = DiagDirection::NW;
	_station_gui.sel_class = STAT_CLASS_DFLT;
	_station_gui.sel_type = 0;
	_waypoint_gui.sel_class = STAT_CLASS_WAYP;
	_waypoint_gui.sel_type = 0;
}

/**
 * Re-initialize rail-build toolbar after toggling support for electric trains
 * @param disable Boolean whether electric trains are disabled (removed from the game)
 */
void ReinitGuiAfterToggleElrail(bool disable)
{
	if (disable && _last_built_railtype == RAILTYPE_ELECTRIC) {
		_last_built_railtype = _cur_railtype = RAILTYPE_RAIL;
		BuildRailToolbarWindow *w = dynamic_cast<BuildRailToolbarWindow *>(FindWindowById(WindowClass::BuildToolbar, TransportType::Rail));
		if (w != nullptr) w->ModifyRailType(_cur_railtype);
	}
	MarkWholeScreenDirty();
}

/** Set the initial (default) railtype to use */
void SetDefaultRailGui()
{
	if (_local_company == COMPANY_SPECTATOR || !Company::IsValidID(_local_company)) return;

	RailType rt;
	switch (_settings_client.gui.default_rail_road_type) {
		case DefaultRailRoadType::MostUsed: {
			/* Find the most used rail type */
			const Company *c = Company::Get(_local_company);

			rt = static_cast<RailType>(std::distance(std::begin(c->infrastructure.rail), std::ranges::max_element(c->infrastructure.rail)));
			if (c->infrastructure.rail[rt] > 0) break;

			/* No rail, just get the first available one */
			[[fallthrough]];
		}
		case DefaultRailRoadType::FirstAvailable: {
			/* Use first available type */
			std::vector<RailType>::const_iterator it = std::find_if(_sorted_railtypes.begin(), _sorted_railtypes.end(),
					[](RailType r) { return HasRailTypeAvail(_local_company, r); });
			rt = it != _sorted_railtypes.end() ? *it : RAILTYPE_BEGIN;
			break;
		}
		case DefaultRailRoadType::LastAvailable: {
			/* Use last available type */
			std::vector<RailType>::const_reverse_iterator it = std::find_if(_sorted_railtypes.rbegin(), _sorted_railtypes.rend(),
					[](RailType r){ return HasRailTypeAvail(_local_company, r); });
			rt = it != _sorted_railtypes.rend() ? *it : RAILTYPE_BEGIN;
			break;
		}
		default:
			NOT_REACHED();
	}

	_last_built_railtype = _cur_railtype = rt;
}

/**
 * Updates the current signal variant used in the signal GUI
 * to the one adequate to current year.
 */
void ResetSignalVariant(int32_t)
{
	SignalVariant new_variant = (TimerGameCalendar::year < _settings_client.gui.semaphore_build_before ? SignalVariant::Semaphore : SignalVariant::Electric);

	if (new_variant != _cur_signal_variant) {
		Window *w = FindWindowById(WindowClass::BuildSignal, 0);
		if (w != nullptr) {
			w->SetDirty();
			w->RaiseWidget((_cur_signal_variant == SignalVariant::Electric ? WID_BS_ELECTRIC_NORM : WID_BS_SEMAPHORE_NORM) + to_underlying(_cur_signal_type));
		}
		_cur_signal_variant = new_variant;
	}
}

/** Yearly time to check whether to set the signal variant to electric signals. */
static const IntervalTimer<TimerGameCalendar> _check_reset_signal{{TimerGameCalendar::Trigger::Year, TimerGameCalendar::Priority::None}, [](auto)
{
	if (TimerGameCalendar::year != _settings_client.gui.semaphore_build_before) return;

	ResetSignalVariant();
}};

/**
 * Resets the signal GUI.
 */
void InitializeSignalGui()
{
	_convert_signal_button = false;
	_cur_signal_type = _settings_client.gui.default_signal_type;
	ResetSignalVariant();
}

/**
 * Create a drop down list for all the rail types of the local company.
 * @param for_replacement Whether this list is for the replacement window.
 * @param all_option Whether to add an 'all types' item.
 * @return The populated and sorted #DropDownList.
 */
DropDownList GetRailTypeDropDownList(bool for_replacement, bool all_option)
{
	RailTypes used_railtypes;
	RailTypes avail_railtypes;

	const Company *c = Company::Get(_local_company);

	/* Find the used railtypes. */
	if (for_replacement) {
		avail_railtypes = GetCompanyRailTypes(c->index, false);
		used_railtypes  = GetRailTypes(false);
	} else {
		avail_railtypes = c->avail_railtypes;
		used_railtypes  = GetRailTypes(true);
	}

	DropDownList list;

	if (all_option) {
		list.push_back(MakeDropDownListStringItem(STR_REPLACE_ALL_RAILTYPE, INVALID_RAILTYPE));
	}

	Dimension d = { 0, 0 };
	/* Get largest icon size, to ensure text is aligned on each menu item. */
	if (!for_replacement) {
		used_railtypes.Reset(_railtypes_hidden_mask);
		for (const auto &rt : _sorted_railtypes) {
			if (!used_railtypes.Test(rt)) continue;
			const RailTypeInfo *rti = GetRailTypeInfo(rt);
			d = maxdim(d, GetSpriteSize(rti->gui_sprites.build_x_rail));
		}
	}

	/* Shared list so that each item can take ownership. */
	auto badge_class_list = std::make_shared<GUIBadgeClasses>(GrfSpecFeature::RailTypes);

	for (const auto &rt : _sorted_railtypes) {
		/* If it's not used ever, don't show it to the user. */
		if (!used_railtypes.Test(rt)) continue;

		const RailTypeInfo *rti = GetRailTypeInfo(rt);

		if (for_replacement) {
			list.push_back(MakeDropDownListBadgeItem(badge_class_list, rti->badges, GrfSpecFeature::RailTypes, rti->introduction_date, GetString(rti->strings.replace_text), rt, !avail_railtypes.Test(rt)));
		} else {
			std::string str = rti->max_speed > 0
				? GetString(STR_TOOLBAR_RAILTYPE_VELOCITY, rti->strings.menu_text, rti->max_speed)
				: GetString(rti->strings.menu_text);
			list.push_back(MakeDropDownListBadgeIconItem(badge_class_list, rti->badges, GrfSpecFeature::RailTypes, rti->introduction_date, RailBuildCost(rt), d, rti->gui_sprites.build_x_rail, PAL_NONE, std::move(str), rt, !avail_railtypes.Test(rt)));
		}
	}

	if (list.empty()) {
		/* Empty dropdowns are not allowed */
		list.push_back(MakeDropDownListStringItem(STR_NONE, INVALID_RAILTYPE, true));
	}

	return list;
}

/**
 * The station picker's choices (orientation, class, type), for a construction that is built later: a queued one keeps
 * the choices it was made with.
 * @return The choices, packed.
 */
std::array<uint16_t, 3> GetMobileStationPickerChoices()
{
	return {to_underlying(_station_gui.axis), _station_gui.sel_class.base(), _station_gui.sel_type};
}

/**
 * Put back station picker choices saved with #GetMobileStationPickerChoices().
 * @param choices The choices.
 */
void SetMobileStationPickerChoices(const std::array<uint16_t, 3> &choices)
{
	_station_gui.axis = static_cast<Axis>(choices[0]);
	_station_gui.sel_class = static_cast<StationClassID>(choices[1]);
	_station_gui.sel_type = choices[2];
}

/**
 * The signal picker's choice (type and variant), for signals queued while paused.
 * @return The type in the low byte, the variant in the next.
 */
uint16_t GetMobileSignalChoice()
{
	return to_underlying(_cur_signal_type) | (to_underlying(_cur_signal_variant) << 8);
}

/**
 * Put back a signal choice saved with #GetMobileSignalChoice().
 * @param choice The choice.
 */
void SetMobileSignalChoice(uint16_t choice)
{
	_cur_signal_type = static_cast<SignalType>(GB(choice, 0, 8));
	_cur_signal_variant = static_cast<SignalVariant>(GB(choice, 8, 8));
}

/**
 * The name of a signal choice, for a queued row: "Path", "Block"...
 * @param choice The choice.
 * @return Its name.
 */
StringID GetMobileSignalChoiceName(uint16_t choice)
{
	switch (static_cast<SignalType>(GB(choice, 0, 8))) {
		case SignalType::Block: return STR_MOBILE_SIGNAL_BLOCK;
		case SignalType::Entry: return STR_MOBILE_SIGNAL_ENTRY;
		case SignalType::Exit: return STR_MOBILE_SIGNAL_EXIT;
		case SignalType::Combo: return STR_MOBILE_SIGNAL_COMBO;
		case SignalType::PathOneWay: return STR_MOBILE_SIGNAL_PATH_ONEWAY;
		default: return STR_MOBILE_SIGNAL_PATH;
	}
}
