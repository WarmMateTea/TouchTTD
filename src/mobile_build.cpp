/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_build.cpp Review-before-building for construction tools in the mobile layout.
 *
 * On desktop, releasing the mouse after dragging a selection builds at once. In the mobile layout the
 * selection is frozen on the map instead ("pending"), with its cost or error in the toolbar's status line,
 * until the player taps Build or Cancel. Dragging one of its ends ("handles") adjusts it.
 *
 * Nothing here knows how to build: building replays the toolbar's own OnPlaceMouseUp() with the frozen
 * selection, exactly as the desktop does on release. The cost estimate runs that same replay with a
 * #CommandResultCapture in estimate mode, so the commands are only tested.
 */

#include "stdafx.h"
#include "mobile_build.h"
#include "company_base.h"
#include "mobile_gui.h"
#include "mobile_skin.h"
#include "textbuf_gui.h"
#include "terraform_cmd.h"
#include <map>
#include <queue>
#include <set>
#include "texteff.hpp"
#include "track_func.h"
#include "window_gui.h"
#include "window_func.h"
#include "viewport_func.h"
#include "tilehighlight_func.h"
#include "command_func.h"
#include "strings_func.h"
#include "string_func.h"
#include "gfx_func.h"
#include "zoom_func.h"
#include "landscape.h"
#include "tile_map.h"
#include "tunnelbridge.h"
#include "tunnelbridge_cmd.h"
#include "landscape_cmd.h"
#include "rail_gui.h"
#include "rail_cmd.h"
#include "settings_type.h"
#include "company_func.h"
#include "openttd.h"
#include "rail_map.h"
#include "misc_cmd.h"
#include "widgets/rail_widget.h"
#include "core/geometry_func.hpp"
#include "dropdown_common_type.h"
#include "engine_func.h"
#include "engine_base.h"
#include "bridge.h"
#include "water_map.h"
#include "road_gui.h"
#include "dock_gui.h"
#include "mobile_toolbar.h"
#include "road_map.h"
#include "road_cmd.h"
#include "station_cmd.h"
#include "station_map.h"
#include "station_gui.h"
#include "station_cmd.h"
#include "station_base.h"
#include "map_func.h"
#include "economy_func.h"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "dropdown_type.h"
#include "dropdown_func.h"
#include "network/network.h"
#include "network/network_func.h"

#include "table/strings.h"

#include "mobile_touch.h"
#include "mobile_terraform.h"
#include "terraform_gui.h"
#include "gui.h"
#ifdef __ANDROID__
#include "os/android/android_bridge.h"
#endif

#include "safeguards.h"

extern TileIndex _build_tunnel_endtile;

/** A selection as the toolbar saw it when the player lifted their finger. */
struct PendingSelection {
	WindowClass cls = WindowClass::Invalid; ///< Class of the toolbar.
	WindowNumber num{}; ///< Number of the toolbar.
	ViewportPlaceMethod method{}; ///< How tiles were selected.
	ViewportDragDropSelectionProcess proc{}; ///< What the toolbar does with the selection.
	Point selstart{}; ///< Start of the selection, as in #TileHighlightData.
	Point selend{}; ///< End of the selection, as in #TileHighlightData.
	HighLightStyle drawstyle{}; ///< Drawing style, which also holds the track direction.
	HighLightStyle place_mode{}; ///< Placement mode to return to when the selection is finished.
	bool remove = false; ///< The rail toolbar was in remove mode.
	bool tunnel = false; ///< A tunnel tap rather than a dragged selection.
	TileIndex tunnel_start = INVALID_TILE; ///< Entrance of the tunnel.
	TileIndex tunnel_end = INVALID_TILE; ///< Computed exit of the tunnel.
	bool station = false; ///< A rail station footprint, from a tap (the picker's size) or a dragged area.
	std::array<uint16_t, 3> picker{}; ///< A rail station: the picker's orientation, class and type when it was made.
	StationID join = StationID::Invalid(); ///< A queued station: the station it joins; invalid for the default.
	bool queued = false; ///< It waits in the queue: built later with its own picker choices and join.
	uint16_t signal_choice = 0; ///< Signals: the picker's type and variant when it was made.
	std::array<uint16_t, 3> airport{}; ///< An airport: the picker's class, airport and layout when it was made.
	bool depot = false; ///< A rail depot on a single tile.
	DiagDirection depot_dir = DiagDirection::NE; ///< Direction the depot's entrance faces.
	bool depot_faces_track = false; ///< The direction was found from track next to the depot.
	Point fract{}; ///< Where in its tile a single tile was tapped (#_tile_fract_coords): which track and side a signal goes on.
	uint8_t cycles = 1; ///< Turning a signal, or a one-way road: how many times to turn it (each tap on the pending selection adds one).
	std::vector<MobileLinePart> line_parts; ///< A track line with bridges in it: its parts; empty for a plain line.
	std::vector<MobileBridgeSpan> spans; ///< The stretches of a track line that a bridge can cross (round 9 design, 6).
	bool one_way = false; ///< The road toolbar's one-way tool: toggles the direction of existing road.
	std::vector<MobileCurvePart> curve; ///< The Curve tool: the parts of the path between the two ends.
	MobileShape shape; ///< Shape (round 11 design, 1.3): what to do with the area.

	void (*tap_post)(TileIndex tile) = nullptr; ///< A tapped thing (lock, buoy, dock, aqueduct, airport): posts it at #tap_tile.
	TileIndex tap_tile = INVALID_TILE; ///< Where the thing was tapped (for an airport: its north tile).
	StringID tap_label = STR_NULL; ///< Its status text, "Lock · {RAW_STRING}".
	int tap_catchment = -1; ///< A tapped station part (dock, airport): its catchment radius; -1 for anything else.

	/** @return Whether the selection belongs to the rail toolbar. */
	bool IsRail() const { return this->cls == WindowClass::BuildToolbar && this->num == TransportType::Rail; }

	/** @return Whether the selection belongs to the road (or tram) toolbar. */
	bool IsRoad() const { return this->cls == WindowClass::BuildToolbar && this->num == TransportType::Road; }

	/** @return Whether the selection belongs to the water toolbar. */
	bool IsWater() const { return this->cls == WindowClass::BuildToolbar && this->num == TransportType::Water; }

	/** @return Whether the selection places road stops (bus, lorry or tram stops). */
	bool IsRoadStop() const { return this->proc == DDSP_BUILD_BUSSTOP || this->proc == DDSP_BUILD_TRUCKSTOP; }

	/** @return Whether the selection places, turns, converts or removes signals. */
	bool IsSignals() const { return this->proc == DDSP_BUILD_SIGNALS; }

	/** @return Whether it is a single tile (a tap) rather than a dragged stretch. */
	bool IsSingleTile() const { return this->selstart.x == this->selend.x && this->selstart.y == this->selend.y; }

	TileIndex StartTile() const { return this->tunnel ? this->tunnel_start : TileVirtXY(this->selstart.x, this->selstart.y); }
	TileIndex EndTile() const { return this->tunnel ? this->tunnel_end : TileVirtXY(this->selend.x, this->selend.y); }

	/** @return The area between the two ends. */
	TileArea Area() const { return TileArea(this->StartTile(), this->EndTile()); }

	/** @return Whether the selection places a rail waypoint (the station tool's sibling, along a track). */
	bool IsWaypoint() const { return this->proc == DDSP_BUILD_STATION && !this->station && !this->depot && !this->remove; }

	/** @return Whether the selection is a thing on the map that can be moved by dragging inside it. */
	bool IsMovable() const { return this->station || this->depot; }

	/**
	 * Number of tiles in the selection.
	 * @return The count shown to the player.
	 */
	uint TileCount() const
	{
		uint dx = Delta(TileX(this->StartTile()), TileX(this->EndTile())) + 1;
		uint dy = Delta(TileY(this->StartTile()), TileY(this->EndTile())) + 1;
		/* A curve: its pieces, not its rectangle. */
		if (this->proc == DDSP_MOBILE_CURVE) return static_cast<uint>(std::ranges::count_if(this->curve, [](const MobileCurvePart &p) { return p.kind != MobileCurvePart::Level; }));
		switch (this->proc) {
			case DDSP_DEMOLISH_AREA:
			case DDSP_CONVERT_RAIL:
			case DDSP_CONVERT_ROAD:
			case DDSP_RAISE_AND_LEVEL_AREA:
			case DDSP_LOWER_AND_LEVEL_AREA:
			case DDSP_LEVEL_AREA:
			case DDSP_MOBILE_SHAPE:
			case DDSP_BUILD_OBJECT:
			case DDSP_PLANT_TREES:
			case DDSP_CREATE_WATER:
				return dx * dy;
			default: break;
		}
		if (this->station) return dx * dy;
		return std::max(dx, dy);
	}
};

/** Result of trying a construction, either as an estimate or for real. */
struct BuildResult {
	bool valid = false; ///< Whether there is a result at all.
	bool failed = false; ///< Whether it failed.
	Money cost = 0; ///< Its cost when it succeeded.
	std::string error; ///< Its error when it failed.
	bool paused = false; ///< It can't be built because the game is paused.
	bool queueable = false; ///< Paused, but it would build: it can wait in the queue (round 9 design, 7).
	bool level_offer = false; ///< A station that needs flat land: Build can level the ground first (the user's request, 12 Dec).
	Money level_cost = 0; ///< What levelling costs.
	int level_height = -1; ///< The height levelling gives the selection's tiles (round 11 design, 1.6).
};

/** Constructions confirmed while paused, built in order when the game runs again (round 9 design, 7). */
/** A construction waiting in the queue. */
struct QueuedConstruction {
	PendingSelection sel; ///< What to build.
	Money cost; ///< Its estimate when it was queued.
	std::string text; ///< What it is, as the status line said ("Track: 9 tiles · £810").
	int level_height = -1; ///< A station on uneven ground: level its tiles to this height first; -1 for none.
	int arrow = -1; ///< A station: its orientation drawn after \c text (0 along ↗, 1 along ↘); -1 for none.
	std::string after; ///< With an arrow: the text after it (" · £1,650").
};
static std::vector<QueuedConstruction> _mobile_build_queue;
static constexpr size_t MOBILE_BUILD_QUEUE_MAX = 20; ///< At most this many waiting constructions.
static Money _mobile_build_queue_cost = 0; ///< The estimates of the queued constructions, summed.

/** All state of the review flow. There is at most one construction in review at a time. */
static struct {
	MobileBuildState state = MobileBuildState::Idle;
	PendingSelection sel; ///< The selection being reviewed.
	BuildResult estimate; ///< Latest estimate of the selection.
	TileIndex estimated_end = INVALID_TILE; ///< End tile the estimate was made for while dragging.
	TileIndex estimated_start = INVALID_TILE; ///< Start tile the estimate was made for while dragging.
	bool adjusting = false; ///< The drag is an adjustment of a pending selection.
	StringID hint = STR_NULL; ///< Hint for the selected tool.
	StringID tool_name = STR_NULL; ///< Name of the selected tool, at the start of the status line (round 8 design, 1.2).
	std::string message; ///< Error from the last construction attempt, shown until the next action.
	std::string brush_status; ///< Brush (round 11 design, 1.4): its status while a stroke paints, or why it can't.
	bool brush_error = false; ///< The brush status is a warning.

	uint done_tiles = 0; ///< Tiles built by the last construction.
	Money done_cost = 0; ///< Cost of the last construction.
	PendingSelection undo; ///< What to remove to undo it.
	bool undo_available = false; ///< Whether undo is offered.
	bool undo_after_build = false; ///< Multiplayer: Undo is estimated once the server has built it.
	Money undo_cost = 0; ///< Estimated cost of undoing.
	bool undo_keep_rail = false; ///< Undoing a station keeps the track that was there before.
	std::vector<std::pair<PendingSelection, bool>> undo_more; ///< The queue's other constructions (with their keep_rail), undone with #undo (round 9 design, 7: one Undo for the queue).

	bool moving = false; ///< The drag moves the pending selection.
	PendingSelection move_from; ///< The pending selection before the move.
	TileIndex move_grab = INVALID_TILE; ///< Tile the finger grabbed the selection at.
	TileIndexDiff move_delta = 0; ///< How far the selection moved so far.

	TileIndex station_anchor = INVALID_TILE; ///< Tapped tile, or corner of the dragged area, the footprint is placed at.
	bool station_centred = false; ///< The footprint is centred on the anchor (a tap) rather than starting at it (a drag).
	std::vector<StationID> join_candidates; ///< Stations the pending footprint can join.
	StationID join_default = NEW_STATION; ///< What the desktop would join without a choice.
	StationID join_choice = StationID::Invalid(); ///< The player's choice; invalid for the desktop default.
} _mb;

/** Undo is offered for this long after a construction. */
static constexpr std::chrono::seconds UNDO_OFFER_TIME{8};

/**
 * One line in the log about what Undo and Shape do: Debug's misc output, and on Android the app's own log (tag
 * TouchTTD), where stdout doesn't reach. For problems seen only on the phone.
 * @param text The line.
 */
void MobileBuildTrace(const std::string &text)
{
	Debug(Facility::Misc, Severity::Debug1, "[mobile] {}", text);
#ifdef __ANDROID__
	AndroidLogInfo(text);
#endif
}

static void SetMobileBuildDirty()
{
	/* The toolbar updates its buttons on invalidation, not just on redraw (the landscape toolbar has its own class).
	 * Queued, not run now: this is also reached from the game loop (the yearly finances closing the toolbars), where
	 * _current_company is OWNER_NONE and the toolbar's checks of the company's rail types would fail an assertion. */
	InvalidateWindowClassesData(WindowClass::BuildToolbar, 0, false);
	InvalidateWindowClassesData(WindowClass::ScenarioGenerateLandscape, 0, false);
	UpdateMobileBridgeChips();
}

/**
 * Is the window a construction toolbar that uses the review flow?
 * @param w The window.
 * @return \c true for the rail toolbar in the mobile layout.
 */
static bool IsReviewToolbar(const Window *w)
{
	if (w == nullptr || !IsMobileLayout()) return false;
	if (w->window_class == WindowClass::BuildToolbar && (w->window_number == TransportType::Rail || w->window_number == TransportType::Road)) return true;
	/* The landscape, water and airport toolbars, and the tree picker (it places the trees itself). */
	return dynamic_cast<const MobileToolbarWindow *>(w) != nullptr || w->window_class == WindowClass::BuildTrees;
}

/**
 * Is a toolbar in remove mode?
 * @param road The road toolbar, else the rail toolbar.
 * @return \c true when building tools remove instead.
 */
static bool IsRemoveModeActive(bool road)
{
	return road ? IsRoadRemoveModeActive() : IsRailRemoveModeActive();
}

/**
 * Switch a toolbar's remove mode without touching its buttons.
 * @param road The road toolbar, else the rail toolbar.
 * @param remove Whether building tools remove instead.
 */
static void SetRemoveMode(bool road, bool remove)
{
	if (road) {
		SetRoadRemoveMode(remove);
	} else {
		SetRailRemoveMode(remove);
	}
}

static Window *GetSelectionToolbar(const PendingSelection &sel)
{
	return FindWindowById(sel.cls, sel.num);
}

/**
 * Copy a selection back into the tile highlight, so the toolbar's own placement code sees it.
 * @param sel The selection.
 */
static void RestoreSelection(const PendingSelection &sel)
{
	_thd.selstart = sel.selstart;
	_thd.selend = sel.selend;
	_thd.drawstyle = sel.drawstyle;
	_thd.select_method = sel.method;
	_thd.select_proc = sel.proc;
}

/**
 * Perform (or, under an estimating capture, test) the construction of a selection.
 * @param sel The selection.
 */
static bool PickOfferedBridge(uint length, RailType railtype, BridgeType &type);
static std::string CapitaliseError(std::string text);
static bool PlanAreaLevelling(const TileArea &ta, TileIndex &tile, TileIndex &start);

/** Pieces the Curve tool lays between two bends, for each gui.mobile_curve_style: tight, normal, gentle. */
static constexpr uint CURVE_MIN_RUN[] = {0, 1, 3};

/**
 * The Curve tool (the user's request, 12 Dec): the smoothest track from one tile to another. A cheapest-path search
 * over track pieces (tile and direction of travel):
 * - a straight piece costs 10, a diagonal half piece 7, each 45° bend 6 more; between two bends lie at least the
 *   pieces gui.mobile_curve_style asks for (none, 1 or 3), so a gentle curve is a wide one;
 * - 90° turns are never made;
 * - every piece is tested with the game's own command, so slopes, obstacles and ownership are as the build will find
 *   them;
 * - a straight run may bridge what's in the way (water, roads, track) or tunnel through a hill, at a higher cost.
 * An end on track (plain track, a station's or a waypoint's) continues one of its pieces, which isn't built again; a bare
 * end gets the piece the path needs. The search stays within the two ends' rectangle widened by 8 tiles.
 * @param from One end.
 * @param to The other end.
 * @param[out] parts The parts to build, in order; empty when nothing fits.
 */
void PlanMobileCurve(TileIndex from, TileIndex to, std::vector<MobileCurvePart> &parts)
{
	parts.clear();
	if (from == to || !IsValidTile(from) || !IsValidTile(to) || !Company::IsValidID(_local_company)) return;
	Backup<CompanyID> cur_company(_current_company, _local_company);
	RailType railtype = static_cast<RailType>(GetMobileRailToolbarType());
	constexpr int MARGIN = 8;
	int x0 = std::max(0, std::min<int>(TileX(from), TileX(to)) - MARGIN);
	int y0 = std::max(0, std::min<int>(TileY(from), TileY(to)) - MARGIN);
	int x1 = std::min<int>(Map::MaxX(), std::max<int>(TileX(from), TileX(to)) + MARGIN);
	int y1 = std::min<int>(Map::MaxY(), std::max<int>(TileY(from), TileY(to)) + MARGIN);
	auto inside = [&](TileIndex t) { return IsValidTile(t) && static_cast<int>(TileX(t)) >= x0 && static_cast<int>(TileX(t)) <= x1 && static_cast<int>(TileY(t)) >= y0 && static_cast<int>(TileY(t)) <= y1; };
	/* Track already on a tile: plain track, or a station's or waypoint's. */
	auto existing = [](TileIndex t) {
		if (IsPlainRailTile(t)) return GetTrackBits(t);
		if (IsTileType(t, TileType::Station) && HasStationRail(t)) return TrackBits{GetRailStationTrack(t)};
		return TrackBits{};
	};
	/* Can this piece go here? Asked once per tile and track. A piece on a slope it can't sit on may go there once the
	 * tile is levelled: it is then remembered as needing that. */
	std::map<std::pair<uint32_t, uint8_t>, bool> fits_cache;
	std::set<uint32_t> needs_level;
	auto fits = [&](TileIndex t, Track track) {
		auto key = std::make_pair(t.base(), to_underlying(track));
		auto it = fits_cache.find(key);
		if (it != fits_cache.end()) return it->second;
		/* Only bare land, trees, plain track and roads (a level crossing). The command's "not on water" flag is
		 * checked when it is posted, not by Do(); and its test lets a track onto a station tile that building refuses. */
		TileType type = GetTileType(t);
		bool kind_ok = type == TileType::Clear || type == TileType::Trees || type == TileType::Road || (type == TileType::Railway && IsPlainRail(t));
		if (!kind_ok || HasTileWaterGround(t)) {
			fits_cache[key] = false;
			return false;
		}
		CommandCost res = Command<Commands::BuildRail>::Do(DoCommandFlags{}, t, railtype, track, false);
		bool ok = res.Succeeded();
		if (!ok && res.GetErrorMessage() == STR_ERROR_LAND_SLOPED_IN_WRONG_DIRECTION) {
			TileIndex a, b;
			if (PlanAreaLevelling(TileArea(t, 1, 1), a, b) && std::get<0>(Command<Commands::LevelLand>::Do(DoCommandFlags{}, a, b, false, LevelMode::Level)).Succeeded()) {
				ok = true;
				needs_level.insert(t.base());
			}
		}
		fits_cache[key] = ok;
		return ok;
	};
	auto piece_cost = [](Trackdir td) { return IsDiagonalTrackdir(td) ? 10 : 7; };
	uint min_run = CURVE_MIN_RUN[std::min<uint>(_settings_client.gui.mobile_curve_style, std::size(CURVE_MIN_RUN) - 1)];
	constexpr int BEND = 6;
	/* Where a train on a piece is heading, of 8 ways: a diagonal run alternates two half pieces going the same way, so a
	 * bend is a change of heading, not of trackdir. Indexed by trackdir; 6 and 7 are unused. */
	static constexpr Direction HEADING[] = {
		Direction::NE, Direction::SE, Direction::E, Direction::E, Direction::S, Direction::S, Direction::N, Direction::N,
		Direction::SW, Direction::NW, Direction::W, Direction::W, Direction::N, Direction::N,
	};
	auto heading = [](Trackdir td) { return HEADING[to_underlying(td)]; };

	/* A state: the tile, and the trackdir with the pieces laid since the last bend (up to 15) above it. */
	using State = std::pair<TileIndex, uint8_t>;
	auto td_of = [](const State &s) { return static_cast<Trackdir>(s.second & 0xF); };
	auto run_of = [](const State &s) { return static_cast<uint>(s.second >> 4); };
	auto make = [](TileIndex t, Trackdir td, uint run) { return State{t, static_cast<uint8_t>(to_underlying(td) | (std::min(run, 15u) << 4))}; };
	std::map<State, int> best;
	std::map<State, State> parent;
	std::map<State, MobileCurvePart> jump; ///< States reached by a bridge or tunnel: the part.
	using Item = std::tuple<int, uint32_t, uint8_t>; // cost, tile, trackdir
	std::priority_queue<Item, std::vector<Item>, std::greater<>> open;

	TrackBits from_bits = existing(from);
	for (Trackdir td : TRACKDIR_BIT_MASK) {
		if (from_bits.Any() && !from_bits.Test(TrackdirToTrack(td))) continue;
		if (from_bits.None() && !fits(from, TrackdirToTrack(td))) continue;
		int cost = from_bits.Any() ? 0 : piece_cost(td);
		State start = make(from, td, min_run); // An end may bend at once.
		best[start] = cost;
		open.push({cost, from.base(), start.second});
	}

	TrackBits to_bits = existing(to);
	std::optional<State> goal;
	auto relax = [&](const State &cur, const State &n, int cost) {
		auto it = best.find(n);
		if (it != best.end() && it->second <= cost) return false;
		best[n] = cost;
		parent[n] = cur;
		open.push({cost, n.first.base(), n.second});
		return true;
	};
	while (!open.empty()) {
		auto [cost, tile_base, td_raw] = open.top();
		open.pop();
		State cur{TileIndex{tile_base}, td_raw};
		if (best[cur] < cost) continue;
		if (cur.first == to) {
			goal = cur;
			break;
		}
		Trackdir cur_td = td_of(cur);
		DiagDirection exit = TrackdirToExitdir(cur_td);
		TileIndexDiff delta = TileOffsByDiagDir(exit);
		TileIndex next = cur.first + delta;
		if (!inside(next)) continue;
		bool at_end = next == to;
		/* Pieces the train can go on to, without a 90° turn. */
		TrackdirBits reach = DiagdirReachesTrackdirs(exit);
		reach.Reset(TrackdirCrossesTrackdirs(cur_td));
		bool straight_blocked = false;
		for (Trackdir td : reach) {
			Track track = TrackdirToTrack(td);
			bool there = existing(next).Test(track);
			if (at_end && to_bits.Any() && !there) continue;
			if (!at_end && there) continue; // Not through track that's already there: it may be someone's line.
			if (!there && !fits(next, track)) {
				if (td == cur_td && IsDiagonalTrackdir(td)) straight_blocked = true;
				continue;
			}
			int step = there ? 0 : piece_cost(td);
			if (!there && needs_level.contains(next.base())) step += 25; // Levelling first: dearer, avoided when it can be.
			/* Bends need the style's run of pieces between them (gui.mobile_curve_style): gentle curves for fast trains. */
			bool bends = heading(td) != heading(cur_td);
			if (bends && run_of(cur) < min_run) continue;
			if (bends) step += BEND;
			relax(cur, make(next, td, bends ? 0 : run_of(cur) + 1), cost + step);
		}

		/* Straight runs only: a bridge over what's in the way, or a tunnel through a hill. */
		if (!IsDiagonalTrackdir(cur_td)) continue;
		Track straight = TrackdirToTrack(cur_td);
		if (straight_blocked || (inside(next + delta) && !fits(next + delta, straight))) {
			/* A bridge from the next tile (its first head) over one or more tiles to a far head. */
			uint max_len = std::min<uint>(_settings_game.construction.max_bridge_length, 16);
			for (uint len = 1; len <= max_len; len++) {
				TileIndex far = next + delta * static_cast<int>(len + 1);
				if (!inside(far) || far == to) break;
				BridgeType type = 0;
				if (!PickOfferedBridge(len, railtype, type)) continue;
				if (Command<Commands::BuildBridge>::Do(DoCommandFlags{}, far, next, TransportType::Rail, type, railtype, INVALID_ROADTYPE).Failed()) continue;
				State n = make(far, cur_td, run_of(cur) + len + 2);
				if (relax(cur, n, cost + 14 * static_cast<int>(len + 2))) {
					MobileCurvePart part{MobileCurvePart::Bridge, next, straight};
					part.end = far;
					part.bridge_type = type;
					jump[n] = part;
				}
				break; // The shortest bridge that works.
			}
		}
		if (DiagDirection up = GetInclinedSlopeDirection(GetTileSlope(next)); up == exit && Command<Commands::BuildTunnel>::Do(DoCommandFlags{}, next, TransportType::Rail, railtype, INVALID_ROADTYPE).Succeeded()) {
			/* A tunnel: the game finds its far end where the ground is as high again. */
			int z = GetTileZ(next);
			TileIndex far = next;
			uint max_len = std::min<uint>(_settings_game.construction.max_tunnel_length, 32);
			for (uint len = 0; len <= max_len; len++) {
				far += delta;
				if (!IsValidTile(far)) break;
				if (GetTileZ(far) == z) break;
			}
			if (inside(far) && far != to && GetTileZ(far) == z) {
				State n = make(far, cur_td, run_of(cur) + DistanceManhattan(next, far) + 1);
				if (relax(cur, n, cost + 20 * static_cast<int>(DistanceManhattan(next, far) + 1))) {
					MobileCurvePart part{MobileCurvePart::Tunnel, next, straight};
					part.end = far;
					jump[n] = part;
				}
			}
		}
	}
	if (!goal.has_value()) return;

	/* Back from the goal: the pieces not already there, and the bridges and tunnels. */
	for (State s = *goal;; s = parent[s]) {
		if (auto it = jump.find(s); it != jump.end()) {
			parts.push_back(it->second);
		} else if (!existing(s.first).Test(TrackdirToTrack(td_of(s)))) {
			parts.push_back({MobileCurvePart::Piece, s.first, TrackdirToTrack(td_of(s))});
		}
		if (!parent.contains(s)) break;
	}
	std::ranges::reverse(parts);

	/* The tiles to level go first: levelling next to track already laid could fail. */
	std::vector<MobileCurvePart> levels;
	for (const MobileCurvePart &p : parts) {
		if (p.kind != MobileCurvePart::Piece || !needs_level.contains(p.tile.base())) continue;
		MobileCurvePart l{MobileCurvePart::Level, p.tile, p.track};
		if (PlanAreaLevelling(TileArea(p.tile, 1, 1), l.tile, l.end)) {
			l.levelled = p.tile;
			levels.push_back(l);
		}
	}
	parts.insert(parts.begin(), levels.begin(), levels.end());
}

/**
 * The pending curve's pieces on a tile, for the map.
 * @param tile The tile.
 * @return The tracks; none when the tile isn't on a pending curve.
 */
TrackBits GetMobileCurveTracks(TileIndex tile)
{
	if ((_mb.state != MobileBuildState::Pending && _mb.state != MobileBuildState::Dragging) || _mb.sel.proc != DDSP_MOBILE_CURVE) return {};
	TrackBits bits{};
	for (const MobileCurvePart &p : _mb.sel.curve) {
		if (p.kind == MobileCurvePart::Level) continue;
		if (p.kind == MobileCurvePart::Piece ? p.tile == tile : TileArea(p.tile, p.end).Contains(tile)) bits.Set(p.track);
	}
	return bits;
}

static bool IsAirportTap(const PendingSelection &sel);
static const PendingSelection *_mb_replaying = nullptr; ///< The selection being replayed, while it is.

/** @return Whether a curve is pending or being dragged: its rectangle isn't drawn, only its pieces. */
bool IsMobileCurveShown()
{
	return (_mb.state == MobileBuildState::Pending || _mb.state == MobileBuildState::Dragging) && _mb.sel.proc == DDSP_MOBILE_CURVE;
}

static void ReplaySelection(const PendingSelection &sel)
{
	/* These post their commands themselves; the toolbar may be closed by now (a queue runs later). */
	if (sel.tap_post != nullptr) {
		/* A queued airport: the airport and join chosen when it was made. */
		std::array<uint16_t, 3> airport = GetMobileAirportChoice();
		if (sel.queued && IsAirportTap(sel)) SetMobileAirportChoice(sel.airport);
		AutoRestoreBackup replaying(_mb_replaying, &sel);
		sel.tap_post(sel.tap_tile);
		if (sel.queued && IsAirportTap(sel)) SetMobileAirportChoice(airport);
		return;
	}
	if (sel.proc == DDSP_MOBILE_SHAPE) {
		PostMobileShape(sel.Area(), sel.shape);
		return;
	}

	Window *w = GetSelectionToolbar(sel);
	if (w == nullptr) return;

	bool road = sel.IsRoad();
	if (sel.proc == DDSP_MOBILE_CURVE) {
		/* The curve's parts one by one: each piece can have its own track. One cost text for all of it, at the end. */
		RailType railtype = static_cast<RailType>(GetMobileRailToolbarType());
		{
			AutoRestoreBackup quiet(_mobile_quiet_costs, true);
			bool estimating = CommandResultCapture::active != nullptr && CommandResultCapture::active->estimate_only;
			for (const MobileCurvePart &p : sel.curve) {
				if (p.kind == MobileCurvePart::Level) {
					/* Levelling stays: Undo removes the track, not the levelling. */
					/* Levelling one tile may already have flattened the next one: then there's nothing to do there. */
					if (!sel.remove && GetTileSlope(p.levelled) != SLOPE_FLAT) Command<Commands::LevelLand>::Post(STR_ERROR_CAN_T_LEVEL_LAND_HERE, p.tile, p.end, false, LevelMode::Level);
					continue;
				}
				/* Estimating: a piece on a tile still to be levelled can't be tested until it is. */
				if (estimating && p.kind == MobileCurvePart::Piece && std::ranges::any_of(sel.curve, [&p](const MobileCurvePart &l) { return l.kind == MobileCurvePart::Level && l.levelled == p.tile; })) continue;
				if (sel.remove) {
					if (p.kind == MobileCurvePart::Piece) {
						Command<Commands::RemoveRail>::Post(STR_ERROR_CAN_T_REMOVE_RAILROAD_TRACK, p.tile, p.track);
					} else {
						Command<Commands::LandscapeClear>::Post(STR_ERROR_CAN_T_CLEAR_THIS_AREA, p.tile);
					}
				} else if (p.kind == MobileCurvePart::Bridge) {
					Command<Commands::BuildBridge>::Post(STR_ERROR_CAN_T_BUILD_BRIDGE_HERE, p.end, p.tile, TransportType::Rail, p.bridge_type, railtype, INVALID_ROADTYPE);
				} else if (p.kind == MobileCurvePart::Tunnel) {
					Command<Commands::BuildTunnel>::Post(STR_ERROR_CAN_T_BUILD_TUNNEL_HERE, p.tile, TransportType::Rail, railtype, INVALID_ROADTYPE);
				} else {
					Command<Commands::BuildRail>::Post(STR_ERROR_CAN_T_BUILD_RAILROAD_TRACK, p.tile, railtype, p.track, _settings_client.gui.auto_remove_signals);
				}
			}
		}
		if (const CommandResultCapture *c = CommandResultCapture::active; c != nullptr && !c->estimate_only && !c->failed && !sel.curve.empty() && c->cost != 0) {
			TileIndex last = sel.curve.back().kind == MobileCurvePart::Piece ? sel.curve.back().tile : sel.curve.back().end;
			ShowCostOrIncomeAnimation(TileX(last) * TILE_SIZE + TILE_SIZE / 2, TileY(last) * TILE_SIZE + TILE_SIZE / 2, GetSlopePixelZ(TileX(last) * TILE_SIZE + TILE_SIZE / 2, TileY(last) * TILE_SIZE + TILE_SIZE / 2), c->cost);
		}
		return;
	}
	if (sel.depot) {
		if (sel.IsWater()) {
			PostShipDepot(sel.StartTile(), DiagDirToAxis(sel.depot_dir));
		} else if (road) {
			PostRoadDepot(sel.StartTile(), sel.depot_dir);
		} else {
			PostRailDepot(sel.StartTile(), sel.depot_dir);
		}
		return;
	}

	/* Only the rail and road toolbars have a remove mode. */
	bool has_remove = sel.IsRail() || road;
	bool old_remove = has_remove && IsRemoveModeActive(road);
	if (has_remove) SetRemoveMode(road, sel.remove);
	bool old_one_way = IsRoadOneWayModeActive();
	if (road) SetRoadOneWayMode(sel.one_way);
	if (sel.tunnel) {
		if (road) {
			PostRoadTunnel(sel.tunnel_start);
		} else {
			PostRailTunnel(sel.tunnel_start);
		}
	} else if (!sel.line_parts.empty()) {
		/* A track line with bridges offered over water (round 9 design, 6). */
		RestoreSelection(sel);
		if (road) {
			PostMobileRoadLine(sel.line_parts, sel.remove);
		} else {
			PostMobileRailLine(sel.line_parts, static_cast<uint8_t>(sel.drawstyle & HT_DIR_MASK), sel.remove);
		}
	} else {
		RestoreSelection(sel);
		/* A tapped signal goes on the track and side under the finger; turning repeats for each tap. */
		_tile_fract_coords = sel.fract;
		int times = (sel.IsSignals() && sel.IsSingleTile()) || sel.one_way ? sel.cycles : 1;
		/* The rail toolbar tells a station from a waypoint by its pressed button. A queued one runs later, when another
		 * tool (or none) may be pressed: press the one it was made with for the replay. */
		bool rail_station = sel.proc == DDSP_BUILD_STATION && sel.IsRail();
		bool was_station = rail_station && w->IsWidgetLowered(WID_RAT_BUILD_STATION);
		std::array<uint16_t, 3> picker{};
		if (rail_station) {
			w->SetWidgetLoweredState(WID_RAT_BUILD_STATION, sel.station);
			/* And the picker's choices, and the station to join, as they were when it was made. */
			picker = GetMobileStationPickerChoices();
			if (sel.station && sel.queued) SetMobileStationPickerChoices(sel.picker);
		}
		AutoRestoreBackup replaying(_mb_replaying, &sel);
		uint16_t signal_choice = GetMobileSignalChoice();
		if (sel.queued && sel.IsSignals()) SetMobileSignalChoice(sel.signal_choice);
		for (int i = 0; i < times; i++) w->OnPlaceMouseUp(sel.method, sel.proc, sel.selend, sel.StartTile(), sel.EndTile());
		if (sel.queued && sel.IsSignals()) SetMobileSignalChoice(signal_choice);
		if (rail_station) {
			w->SetWidgetLoweredState(WID_RAT_BUILD_STATION, was_station);
			SetMobileStationPickerChoices(picker);
		}
	}
	if (has_remove) SetRemoveMode(road, old_remove);
	SetRoadOneWayMode(old_one_way);
}

/**
 * Run a selection's construction under a capture.
 * @param sel The selection.
 * @param estimate_only Only test, don't build.
 * @return The result.
 */
std::vector<MobileGhostSignal> *_mobile_ghost_recorder = nullptr; ///< While estimating signals: where each new one goes.

/** Signals the pending selection would build, drawn as ghosts on the map (round 6 design, 2.3). */
static std::vector<MobileGhostSignal> _ghost_signals;

/** Repaint the tiles of the ghost signals (they appear or disappear). */
static void MarkGhostSignalsDirty()
{
	for (const MobileGhostSignal &g : _ghost_signals) MarkTileDirtyByTile(g.tile);
}

/** Forget the ghost signals, e.g. when the review ends. */
static void ClearGhostSignals()
{
	MarkGhostSignalsDirty();
	_ghost_signals.clear();
}

/**
 * The ghost signals on a tile: those a pending selection would build where there is no signal yet.
 * @param tile The tile.
 * @return The ghost, or \c nullptr.
 */
const MobileGhostSignal *GetMobileGhostSignal(TileIndex tile)
{
	if (_ghost_signals.empty() || _mb.state != MobileBuildState::Pending) return nullptr;
	for (const MobileGhostSignal &g : _ghost_signals) {
		if (g.tile == tile) return &g;
	}
	return nullptr;
}

/**
 * Can the company pay for a construction? Estimates run as queries, which never check money: without this, an
 * unaffordable build only failed at Build (round 7 design, 4.7).
 * @param cost The estimated cost.
 * @param[out] error The status line's error when it can't: "Not enough money · £x".
 * @return \c true when the company can't pay.
 */
bool MobileBuildUnaffordable(Money cost, std::string &error)
{
	if (cost <= 0 || !Company::IsValidID(_local_company)) return false;
	if (cost <= Company::Get(_local_company)->money) return false;
	error = GetString(STR_MOBILE_BUILD_NOT_ENOUGH_MONEY, cost);
	return true;
}

/**
 * How to level the ground under some tiles (a station, a curve's piece): the area of their corners, to the height most of those corners
 * already have (the least earth to move). The level command takes the height from one corner of the area, so the
 * area's corner nearest that height is used.
 * @param ta The tiles.
 * @param[out] tile One corner of the corner area.
 * @param[out] start The opposite corner, whose height the area gets.
 * @return \c false when the ground is level already.
 */
static bool PlanAreaLevelling(const TileArea &ta, TileIndex &tile, TileIndex &start)
{
	uint x0 = TileX(ta.tile), y0 = TileY(ta.tile);
	uint x1 = std::min<uint>(x0 + ta.w, Map::MaxX()), y1 = std::min<uint>(y0 + ta.h, Map::MaxY());
	std::map<uint, uint> count;
	for (uint y = y0; y <= y1; y++) {
		for (uint x = x0; x <= x1; x++) count[TileHeight(TileXY(x, y))]++;
	}
	if (count.size() <= 1) return false;
	uint target = std::ranges::max_element(count, {}, [](const auto &p) { return p.second; })->first;
	TileIndex corners[] = {TileXY(x0, y0), TileXY(x1, y0), TileXY(x0, y1), TileXY(x1, y1)};
	TileIndex opposite[] = {TileXY(x1, y1), TileXY(x0, y1), TileXY(x1, y0), TileXY(x0, y0)};
	int best = 0;
	for (int i = 1; i < 4; i++) {
		if (Delta(TileHeight(corners[i]), target) < Delta(TileHeight(corners[best]), target)) best = i;
	}
	start = corners[best];
	tile = opposite[best];
	return true;
}

/**
 * Level the ground under a construction (a station, an airport) with Shape's steps (round 11 design, 1.6).
 * @param area The construction's tiles.
 * @param height The height.
 * @param[out] cost What it cost.
 * @param[out] error Why it failed, if it did.
 * @return Whether it worked.
 */
static bool LevelConstructionGround(const TileArea &area, int height, Money &cost, std::string *error = nullptr)
{
	CommandResultCapture capture(false);
	PostMobileLevelling(area, height);
	cost = capture.cost;
	if (capture.failed && error != nullptr) *error = capture.error.empty() ? GetString(capture.error_summary) : capture.error.GetDecodedString();
	return !capture.failed;
}

/** @return Whether the selection places an airport. */
static bool IsAirportTap(const PendingSelection &sel)
{
	return sel.tap_post != nullptr && sel.tap_label == STR_MOBILE_BUILD_STATUS_AIRPORT;
}

/**
 * Build a selection, or estimate it, once: one command capture.
 * @param sel The selection.
 * @param estimate_only Only estimate.
 * @return The result.
 */
static BuildResult TrySelectionOnce(const PendingSelection &sel, bool estimate_only)
{
	CommandResultCapture capture(estimate_only);
	/* Building a depot (or a road stop) also lays track or road to connect it where it can; whether that works doesn't matter. */
	capture.first_only = sel.depot || sel.IsRoadStop();
	/* The estimate of new signals records where each would go, to draw them as ghosts. */
	bool record = estimate_only && sel.IsSignals() && !sel.remove;
	if (record) {
		ClearGhostSignals();
		_mobile_ghost_recorder = &_ghost_signals;
	}
	ReplaySelection(sel);
	if (record) {
		_mobile_ghost_recorder = nullptr;
		MarkGhostSignalsDirty();
	}

	BuildResult result;
	result.valid = capture.any;
	result.failed = capture.failed;
	result.cost = capture.cost;
	if (capture.failed) result.error = capture.error.empty() ? GetString(capture.error_summary) : capture.error.GetDecodedString();
	if (estimate_only && !result.failed && MobileBuildUnaffordable(result.cost, result.error)) result.failed = true;
	if (capture.blocked_by_pause) {
		/* Estimates work while paused, building doesn't. A construction that would build can wait in the queue
		 * (single player, round 9 design, 7); otherwise say so, and keep Build disabled until the game runs. */
		result.queueable = estimate_only && !result.failed && !_networking && _mobile_build_queue.size() < MOBILE_BUILD_QUEUE_MAX;
		if (!result.failed) {
			result.failed = true;
			result.error = GetString(result.queueable ? STR_MOBILE_BUILD_STATUS_PAUSED_QUEUE : STR_MOBILE_BUILD_STATUS_PAUSED);
		}
		result.paused = true;
	}
	return result;
}

/**
 * Build a selection, or estimate it. A station on uneven ground offers to level it first (gui.mobile_level_for_stations);
 * that estimate is its own capture, so it runs after the station's (captures don't nest).
 * @param sel The selection.
 * @param estimate_only Only estimate.
 * @return The result.
 */
static BuildResult EstimateShape(const PendingSelection &sel);

static BuildResult TrySelection(const PendingSelection &sel, bool estimate_only)
{
	if (sel.proc == DDSP_MOBILE_SHAPE && estimate_only) return EstimateShape(sel);
	if (sel.proc == DDSP_MOBILE_CURVE && sel.curve.empty()) {
		/* No path: say so rather than an empty estimate. */
		BuildResult none;
		none.valid = true;
		none.failed = true;
		none.error = GetString(STR_MOBILE_BUILD_CURVE_NONE);
		return none;
	}
	BuildResult result = TrySelectionOnce(sel, estimate_only);
	if (estimate_only && result.failed && !result.paused && ((sel.station && !sel.IsRoadStop()) || IsAirportTap(sel)) && _settings_client.gui.mobile_level_for_stations &&
			result.error.find(GetString(STR_ERROR_FLAT_LAND_REQUIRED)) != std::string::npos) {
		/* Stations and airports (round 11 design, 1.6): Shape's plan levels the tiles, and the preview shows it. */
		MobileLevelOffer offer = PlanMobileLevelling(sel.Area());
		InvalidateMobileShapePreview();
		if (offer.needed) {
			if (offer.possible && !MobileBuildUnaffordable(offer.cost, result.error)) {
				result.level_offer = true;
				result.level_cost = offer.cost;
				result.level_height = offer.height;
				/* Paused: it can wait in the queue, levelled first when the game runs (the user, 14 Dec). */
				if (_pause_mode.Any()) {
					result.paused = true;
					result.queueable = !_networking && _mobile_build_queue.size() < MOBILE_BUILD_QUEUE_MAX;
				}
			} else if (!offer.possible) {
				/* Never a bare "Flat land required": what is in the way, "Water in the way" (round 11 design, 1.6). */
				result.error = offer.why;
			}
		}
	}
	return result;
}

/**
 * Estimate a Shape from its plan, without commands: its steps can only be tested one after another on the changed
 * land (round 11 design, 1.3).
 * @param sel The selection.
 * @return The estimate.
 */
static BuildResult EstimateShape(const PendingSelection &sel)
{
	MobileShapePlan plan;
	PlanMobileShape(sel.Area(), sel.shape, plan);
	InvalidateMobileShapePreview();
	BuildResult result;
	result.valid = true;
	result.cost = plan.cost;
	if (plan.steps.empty()) {
		result.failed = true;
		StringID error = plan.error;
		if (error == INVALID_STRING_ID) error = plan.stay > 0 ? STR_MOBILE_SHAPE_NOTHING_CAN_CHANGE : STR_MOBILE_SHAPE_NOTHING_TO_CHANGE;
		result.error = GetString(error);
		return result;
	}
	if (plan.error == STR_ERROR_TERRAFORM_LIMIT_REACHED) {
		result.failed = true;
		result.error = GetString(plan.error);
		return result;
	}
	/* The money check takes the most it can cost (round 12 design, 2.1). */
	if (MobileBuildUnaffordable(plan.cost_max, result.error)) {
		result.failed = true;
		return result;
	}
	if (_pause_mode.Any() && !IsCommandAllowedWhilePaused(Commands::TerraformLand)) {
		/* Paused: it waits in the queue like other construction (round 11 design, 1.3). */
		result.queueable = !_networking && _mobile_build_queue.size() < MOBILE_BUILD_QUEUE_MAX;
		result.failed = true;
		result.paused = true;
		result.error = GetString(result.queueable ? STR_MOBILE_BUILD_STATUS_PAUSED_QUEUE : STR_MOBILE_BUILD_STATUS_PAUSED);
	}
	return result;
}

/** The bridge the player last picked from a chip, per rail type: the default next time (round 9 design, 6). */
static std::array<int, RAILTYPE_END> _last_bridge_pick = [] { std::array<int, RAILTYPE_END> a; a.fill(-1); return a; }();

/**
 * The bridge the mobile layout offers over a gap: the player's last pick for the rail type when it fits; else the
 * cheapest available one that isn't slower than the rail type (or, for a rail type without a limit, than its fastest
 * available engine); if none is that fast, the fastest (round 9 design, 6).
 * @param length The bridge's length, without its heads.
 * @param railtype The rail type.
 * @param[out] type The bridge.
 * @return \c false when no bridge is available for that length.
 */
/**
 * The longest bridge that can be built now, in tiles between its heads.
 * @return The length; 0 when no bridge is available.
 */
static uint GetLongestAvailableBridge()
{
	uint longest = 0;
	for (BridgeType bt = 0; bt < MAX_BRIDGES; bt++) {
		/* Available at length 1 at all; then as long as its spec and the game allow. */
		if (CheckBridgeAvailability(bt, 1).Failed()) continue;
		longest = std::max<uint>(longest, std::min<uint>(GetBridgeSpec(bt)->max_length, _settings_game.construction.max_bridge_length));
	}
	return longest;
}

/**
 * The bridge the mobile layout offers over water on a road line: the cheapest available one that isn't slower than the
 * road type; if none is that fast, the fastest.
 * @param length The bridge's length, without its heads.
 * @param[out] type The bridge.
 * @return \c false when no bridge is available for that length.
 */
static bool PickOfferedRoadBridge(uint length, BridgeType &type)
{
	/* Road speeds are in units of 0.5 km-ish/h, bridges' in km-ish/h; no limit is 0. */
	uint need = GetRoadTypeInfo(GetCurrentRoadType())->max_speed / 2;
	bool found = false;
	bool fast_enough = false;
	for (BridgeType bt = 0; bt < MAX_BRIDGES; bt++) {
		if (CheckBridgeAvailability(bt, length).Failed()) continue;
		const BridgeSpec *spec = GetBridgeSpec(bt);
		bool fast = need == 0 || spec->speed >= need;
		if (!found || (fast && !fast_enough) || (fast == fast_enough && (fast ? spec->price < GetBridgeSpec(type)->price : spec->speed > GetBridgeSpec(type)->speed))) {
			type = bt;
			found = true;
			fast_enough = fast;
		}
	}
	return found;
}

static bool PickOfferedBridge(uint length, RailType railtype, BridgeType &type)
{
	if (int last = _last_bridge_pick[railtype]; last >= 0 && CheckBridgeAvailability(last, length).Succeeded()) {
		type = last;
		return true;
	}
	uint need = GetRailTypeInfo(railtype)->max_speed;
	if (need == 0) {
		for (const Engine *e : Engine::IterateType(VehicleType::Train)) {
			if (!IsEngineBuildable(e->index, VehicleType::Train, _local_company) || !HasPowerOnRail(e->VehInfo<RailVehicleInfo>().railtypes, railtype)) continue;
			need = std::max(need, e->GetDisplayMaxSpeed());
		}
	}
	bool found = false;
	bool fast_enough = false;
	for (BridgeType bt = 0; bt < MAX_BRIDGES; bt++) {
		if (CheckBridgeAvailability(bt, length).Failed()) continue;
		const BridgeSpec *spec = GetBridgeSpec(bt);
		bool fast = spec->speed >= need;
		if (!found || (fast && !fast_enough) || (fast == fast_enough && (fast ? spec->price < GetBridgeSpec(type)->price : spec->speed > GetBridgeSpec(type)->speed))) {
			type = bt;
			found = true;
			fast_enough = fast;
		}
	}
	return found;
}

/**
 * Split a track line into plain parts and the bridges of its used spans.
 * @param sel The selection; its line parts are set, or cleared when no span is bridged.
 */
static void RebuildLineParts(PendingSelection &sel)
{
	sel.line_parts.clear();
	if (std::ranges::none_of(sel.spans, [](const MobileBridgeSpan &s) { return s.used; })) return;
	TileIndex start = sel.StartTile();
	TileIndex end = sel.EndTile();
	TileIndexDiff step = TileX(start) != TileX(end) ? TileDiffXY(TileX(end) > TileX(start) ? 1 : -1, 0) : TileDiffXY(0, TileY(end) > TileY(start) ? 1 : -1);
	TileIndex part_start = start;
	for (const MobileBridgeSpan &s : sel.spans) {
		if (!s.used) continue;
		if (s.from != part_start) sel.line_parts.push_back({part_start, s.from - step});
		sel.line_parts.push_back({s.from, s.to, true, s.bridge_type});
		part_start = s.to == end ? INVALID_TILE : s.to + step;
	}
	if (part_start != INVALID_TILE) sel.line_parts.push_back({part_start, end});
}

/**
 * Find what a straight track line crosses that a bridge could span (round 9 design, 6):
 * - water, bridged by default from the land tile before it to the first land tile after it;
 * - a road or a track across ours, offered ("tap to bridge instead") from the tile before to the tile after.
 * Choices made on the chips are kept for spans that are still there.
 * @param sel The selection; its spans and line parts are set.
 */
static void AddOfferedBridges(PendingSelection &sel)
{
	std::vector<MobileBridgeSpan> old = std::move(sel.spans);
	sel.spans.clear();
	sel.line_parts.clear();
	if (!_settings_client.gui.mobile_offer_bridges || sel.remove) return;
	/* Track lines, and road lines (water only: a road meets roads and track at junctions and level crossings). */
	bool road = sel.IsRoad() && !sel.one_way && (sel.proc == DDSP_PLACE_ROAD_X_DIR || sel.proc == DDSP_PLACE_ROAD_Y_DIR || sel.proc == DDSP_PLACE_AUTOROAD);
	if (!road && (!sel.IsRail() || sel.proc != DDSP_PLACE_RAIL)) return;
	TileIndex start = sel.StartTile();
	TileIndex end = sel.EndTile();
	if (start == end) return;
	if (TileX(start) != TileX(end) && TileY(start) != TileY(end)) return;
	HighLightStyle dir = TileY(start) == TileY(end) ? HT_DIR_X : HT_DIR_Y;
	if (!road) {
		if ((sel.drawstyle & HT_DRAG_MASK) != HT_LINE) return;
		dir = sel.drawstyle & HT_DIR_MASK;
		if (dir != HT_DIR_X && dir != HT_DIR_Y) return;
	}
	TileIndexDiff step = (dir == HT_DIR_X) ? TileDiffXY(TileX(end) > TileX(start) ? 1 : -1, 0) : TileDiffXY(0, TileY(end) > TileY(start) ? 1 : -1);
	Track ours = dir == HT_DIR_X ? Track::X : Track::Y;

	RailType railtype = static_cast<RailType>(GetMobileRailToolbarType());
	for (TileIndex t = start + step; t != end; t += step) {
		MobileBridgeSpan span{t - step, INVALID_TILE, MobileCrossing::Water};
		if (IsWaterTile(t)) {
			TileIndex head = t;
			while (head != end && IsWaterTile(head)) head += step;
			if (IsWaterTile(head)) break; // Water to the end: no land for the far head; the plain line shows the error.
			span.to = head;
			span.used = true;
		} else if (road) {
			continue;
		} else if (int z = GetTileMaxZ(t - step); GetTileMaxZ(t) < z) {
			/* A valley: lower ground until a tile as high as the one before it. The track follows the ground unless the
			 * player bridges it (round 9 design, 6). */
			TileIndex head = t;
			while (head != end && GetTileMaxZ(head) < z && !IsWaterTile(head)) head += step;
			if (GetTileMaxZ(head) != z || IsWaterTile(head)) continue;
			span.to = head;
			span.crossing = MobileCrossing::Valley;
		} else if (IsTileType(t, TileType::Road) && IsNormalRoad(t)) {
			span.to = t + step;
			span.crossing = MobileCrossing::Road;
		} else if (IsPlainRailTile(t) && !HasTrack(t, ours)) {
			span.to = t + step;
			span.crossing = MobileCrossing::Rail;
		} else {
			continue;
		}
		BridgeType type = 0;
		if (!(road ? PickOfferedRoadBridge(DistanceManhattan(span.from, span.to) - 1, type) : PickOfferedBridge(DistanceManhattan(span.from, span.to) - 1, railtype, type))) {
			/* Water no bridge can cross: a red span, and the line can't be built (round 9 design, 6). */
			if (span.crossing == MobileCrossing::Water) {
				span.used = false;
				span.blocked = true;
				span.longest = GetLongestAvailableBridge();
				sel.spans.push_back(span);
				if (span.to == end) break;
			}
			t = span.to - step;
			continue;
		}
		span.bridge_type = type;
		/* A choice made on the chip stays while the span is there. */
		for (const MobileBridgeSpan &o : old) {
			if (o.from == span.from && o.to == span.to) {
				span.used = o.used;
				span.bridge_type = o.bridge_type;
			}
		}
		sel.spans.push_back(span);
		if (span.to == end) break;
		t = span.to - step; // Go on from the far head: the loop steps onto it next.
	}
	RebuildLineParts(sel);
}

/**
 * Take a snapshot of the selection the tile highlight currently describes.
 * @param w The toolbar the selection belongs to.
 * @return The snapshot.
 */
static PendingSelection SnapshotSelection(const Window *w)
{
	PendingSelection sel;
	sel.cls = w->window_class;
	sel.num = w->window_number;
	sel.method = _thd.select_method;
	sel.proc = _thd.select_proc;
	sel.selstart = _thd.selstart;
	sel.selend = _thd.selend;
	sel.drawstyle = _thd.drawstyle;
	sel.remove = (sel.IsRail() || sel.IsRoad()) && IsRemoveModeActive(sel.IsRoad());
	sel.one_way = sel.IsRoad() && IsRoadOneWayModeActive();
	sel.fract = _tile_fract_coords;
	AddOfferedBridges(sel);
	if (sel.proc == DDSP_MOBILE_CURVE) PlanMobileCurve(sel.StartTile(), sel.EndTile(), sel.curve);
	if (sel.proc == DDSP_BUILD_STATION && sel.IsRail()) sel.picker = GetMobileStationPickerChoices();
	if (sel.proc == DDSP_MOBILE_SHAPE && _mb.sel.proc == DDSP_MOBILE_SHAPE) {
		/* A new or resized area keeps the choices made last (Level, to which height). */
		sel.shape = _mb.sel.shape;
		sel.shape.restore.clear();
	}
	return sel;
}

/** Stop showing the selection and return the tile highlight to following the cursor. */
static void ReleaseHighlight()
{
	if (!_thd.freeze) return;
	_thd.freeze = false;
	_thd.place_mode = _mb.sel.place_mode;
	SetTileSelectSize(1, 1);
	MarkWholeScreenDirty();
}

/**
 * Catchment radius of the station a footprint builds.
 * @param sel The selection.
 * @return The radius.
 */
static int GetStationCatchmentRadius(const PendingSelection &sel)
{
	if (sel.tap_catchment >= 0) return sel.tap_catchment;
	if (!_settings_game.station.modified_catchment) return CA_UNMODIFIED;
	if (sel.IsRoadStop()) return sel.proc == DDSP_BUILD_BUSSTOP ? CA_BUS : CA_TRUCK;
	return CA_TRAIN;
}

/**
 * Show a selection frozen on the map, with the catchment area of a station footprint when that is switched on.
 * @param sel The selection.
 */
static void ShowFrozen(const PendingSelection &sel)
{
	_thd.freeze = false;
	RestoreSelection(sel);
	_thd.place_mode = HT_SPECIAL | (sel.place_mode & ~(HT_DRAG_MASK | HT_DIR_MASK));
	_thd.next_drawstyle = sel.drawstyle;
	if (sel.tunnel) VpSetPresizeRange(sel.tunnel_start, sel.tunnel_end);
	if ((sel.station || sel.tap_catchment >= 0) && _settings_client.gui.station_show_coverage) {
		int rad = GetStationCatchmentRadius(sel);
		SetTileSelectBigSize(-rad, -rad, 2 * rad, 2 * rad);
	} else {
		SetTileSelectBigSize(0, 0, 0, 0);
	}
	UpdateTileSelection();
	_thd.freeze = true;
	MarkWholeScreenDirty();
}

/**
 * Set the area of a selection.
 * @param sel The selection.
 * @param start One corner.
 * @param end The opposite corner.
 */
static void SetSelectionArea(PendingSelection &sel, TileIndex start, TileIndex end)
{
	sel.selstart = {static_cast<int>(TileX(start) * TILE_SIZE), static_cast<int>(TileY(start) * TILE_SIZE)};
	sel.selend = {static_cast<int>(TileX(end) * TILE_SIZE), static_cast<int>(TileY(end) * TILE_SIZE)};
}

/**
 * Place the pending station footprint at its anchor: centred on a tapped tile, or starting at a dragged corner.
 * @param x Tiles along the map's X axis.
 * @param y Tiles along the map's Y axis.
 */
static void PlaceStationFootprint(uint x, uint y)
{
	int sx = TileX(_mb.station_anchor);
	int sy = TileY(_mb.station_anchor);
	if (_mb.station_centred) {
		sx -= (static_cast<int>(x) - 1) / 2;
		sy -= (static_cast<int>(y) - 1) / 2;
	}
	sx = Clamp(sx, 0, std::max<int>(0, Map::MaxX() - static_cast<int>(x) + 1));
	sy = Clamp(sy, 0, std::max<int>(0, Map::MaxY() - static_cast<int>(y) + 1));
	SetSelectionArea(_mb.sel, TileXY(sx, sy), TileXY(std::min<int>(sx + x - 1, Map::MaxX()), std::min<int>(sy + y - 1, Map::MaxY())));
}

/** Find the stations the pending footprint can join, and what joining does by default. */
static void UpdateJoinCandidates()
{
	_mb.join_candidates.clear();
	_mb.join_default = NEW_STATION;
	if (!_mb.sel.station && _mb.sel.tap_catchment < 0) return;

	TileArea ta = _mb.sel.Area();
	_mb.join_candidates = FindJoinableRailStations(ta, _settings_game.station.distant_join_stations);
	/* Without a choice, a station adjacent to exactly one other station joins it. */
	std::vector<StationID> adjacent = FindJoinableRailStations(ta, false);
	if (adjacent.size() == 1) _mb.join_default = adjacent[0];
	if (_mb.join_choice != NEW_STATION && std::ranges::find(_mb.join_candidates, _mb.join_choice) == _mb.join_candidates.end()) {
		_mb.join_choice = StationID::Invalid();
	}
}

static void CloseBuildLabel()
{
	CloseWindowById(WindowClass::MobileBuildLabel, 0);
}

static void ClearUndo()
{
	_mb.undo_available = false;
}

static void SetState(MobileBuildState state)
{
	if (state != MobileBuildState::Pending) ClearGhostSignals();
	_mb.state = state;
	if (state != MobileBuildState::Dragging) CloseBuildLabel();
	SetMobileBuildDirty();
	UpdateMobileShapePicker();
	RelocateMobileWindows();
}

/** Drop the pending selection, if any, and return to the selected tool. */
/** Let the open station or stop picker show the pending footprint. */
static void InvalidateStationPickers()
{
	InvalidateWindowData(WindowClass::BuildStation, TransportType::Rail);
	InvalidateWindowData(WindowClass::BuildBusStation, TransportType::Road);
	InvalidateWindowData(WindowClass::BuildTruckStation, TransportType::Road);
}

static void DropPending()
{
	if (_mb.state == MobileBuildState::BridgePicking) CloseWindowByClass(WindowClass::BuildBridge);
	ReleaseHighlight();
	_mb.estimate = {};
	_mb.adjusting = false;
	_mb.moving = false;
	_mb.sel.station = false;
	_mb.join_candidates.clear();
	SetState(MobileBuildState::Idle);
	InvalidateStationPickers();
}

/* --- The live label above the finger --- */

/** The label above the finger while dragging, with the length and cost or the error. */
struct MobileBuildLabelWindow : Window {
	std::string text; ///< Text shown.
	bool error = false; ///< Whether the text is an error.

	MobileBuildLabelWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void UpdateWidgetSize(WidgetID, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal) + WidgetDimensions::scaled.framerect.Vertical());
	}

	void DrawWidget(const Rect &r, WidgetID) const override
	{
		if (this->error) GfxFillRect(r.Shrink(WidgetDimensions::scaled.bevel), GetColourGradient(Colours::Red, Shade::Normal));
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect);
		DrawString(tr.left, tr.right, CentreBounds(r.top, r.bottom, GetCharacterHeight(FontSize::Normal)), this->text, this->error ? TextColour::White : TextColour::Black, AlignmentH::Centre);
	}

	/**
	 * Show new text, resizing to fit it, and move above the cursor.
	 * @param text The text.
	 * @param error Whether it is an error.
	 */
	void Update(const std::string &text, bool error)
	{
		if (text != this->text || error != this->error) {
			this->text = text;
			this->error = error;
			int width = GetStringBoundingBox(text).width + WidgetDimensions::scaled.framerect.Horizontal() + WidgetDimensions::scaled.bevel.Horizontal();
			this->SetDirty();
			ResizeWindow(this, std::max(width, ScaleGUITrad(40)) - this->width, 0, false);
		}

		/* Centred on the finger, its bottom 48 GUI pixels above it, kept inside the visible map. */
		Rect map = GetMobileVisibleMapRect();
		int x = Clamp(_cursor.pos.x - this->width / 2, map.left, std::max(map.left, map.right + 1 - this->width));
		int y = Clamp(_cursor.pos.y - ScaleGUITrad(48) - this->height, map.top, std::max(map.top, map.bottom + 1 - this->height));
		if (x != this->left || y != this->top) {
			this->SetDirty();
			this->left = x;
			this->top = y;
			this->SetDirty();
		}
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_build_label_widgets = {
	NWidget(WWT_PANEL, Colours::Yellow, 0), SetMinimalSize(40, 0), SetResize(1, 0), EndContainer(),
};

static WindowDesc _mobile_build_label_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileBuildLabel, WindowClass::None,
	{WindowDefaultFlag::NoFocus},
	_nested_mobile_build_label_widgets
);

/**
 * Text for a selection: "9 tiles · £1,395", or what removing, demolishing or converting it does.
 * @param sel The selection.
 * @param cost Its cost.
 * @return The text.
 */
/**
 * How many signals a dragged stretch builds, converts or removes. Each costs the same, so the cost tells;
 * without a cost, the count follows from the spacing.
 * @param sel The selection.
 * @param cost Its cost.
 * @param each The cost of one signal.
 * @return The number of signals.
 */
static uint GetSignalCount(const PendingSelection &sel, Money cost, Money each)
{
	if (cost > 0 && each > 0) return static_cast<uint>((cost + each / 2) / each);
	uint density = std::max<uint>(1, _settings_client.gui.drag_signals_density);
	return (sel.TileCount() - 1) / density + 1;
}

static std::string GetSelectionCostText(const PendingSelection &sel, Money cost)
{
	/* Removing track refunds part of its cost: show that as a gain, not as a negative cost. */
	std::string money = cost < 0 ? GetString(STR_MOBILE_BUILD_REFUND, -cost) : GetString(STR_JUST_CURRENCY_LONG, cost);
	if (sel.IsSignals()) {
		uint density = std::max<uint>(1, _settings_client.gui.drag_signals_density);
		switch (GetMobileBuildKind()) {
			case MobileBuildKind::Remove:
				if (sel.IsSingleTile()) return GetString(STR_MOBILE_BUILD_STATUS_SIGNAL_REMOVE_ONE, money);
				return GetString(STR_MOBILE_BUILD_STATUS_SIGNAL_REMOVE, GetSignalCount(sel, cost, _price[Price::ClearSignals]), money);
			case MobileBuildKind::Convert:
				if (sel.IsSingleTile()) return GetString(STR_MOBILE_BUILD_STATUS_SIGNAL_CONVERT_ONE, money);
				return GetString(STR_MOBILE_BUILD_STATUS_SIGNAL_CONVERT, GetSignalCount(sel, cost, _price[Price::BuildSignals] + _price[Price::ClearSignals]), money);
			case MobileBuildKind::Change:
				if (sel.cycles > 1) return GetString(STR_MOBILE_BUILD_STATUS_SIGNAL_TURN_TIMES, sel.cycles, money);
				return GetString(STR_MOBILE_BUILD_STATUS_SIGNAL_TURN, money);
			default:
				if (sel.IsSingleTile()) return GetString(STR_MOBILE_BUILD_STATUS_SIGNAL_ONE, money);
				return GetString(STR_MOBILE_BUILD_STATUS_SIGNALS, GetSignalCount(sel, cost, _price[Price::BuildSignals]), density, money);
		}
	}
	if (sel.tap_post != nullptr) return GetString(sel.tap_label, money);
	if (sel.depot && sel.IsWater()) return GetString(STR_MOBILE_BUILD_STATUS_SHIP_DEPOT, money);
	if (!sel.line_parts.empty()) {
		/* "21 tiles + 1 bridge (4 tiles) · £4,630", and that the bridges were picked (round 9 design, 6). */
		uint bridges = 0;
		uint bridge_tiles = 0;
		for (const MobileLinePart &part : sel.line_parts) {
			if (!part.bridge) continue;
			bridges++;
			bridge_tiles += DistanceManhattan(part.from, part.to) + 1;
		}
		return GetString(STR_MOBILE_BUILD_STATUS_TRACK_BRIDGES, sel.TileCount() - bridge_tiles, bridges, bridge_tiles, money);
	}
	if (sel.proc == DDSP_MOBILE_SHAPE) {
		/* "Level to 3: 14 up, 9 down" / "Total £1,240 · drag a corner to resize" (round 11 design, 1.3). */
		MobileShapePlan plan;
		const MobileShapePlan *preview = GetMobileShapePreview();
		if (preview == nullptr) {
			PlanMobileShape(sel.Area(), sel.shape, plan);
			preview = &plan;
		}
		/* Line 2: the total, or a range when lowering may leave rocks (round 12 design, 2.1). */
		std::string total = preview->cost_max > preview->cost ? GetString(STR_MOBILE_SHAPE_COST_RANGE, preview->cost, preview->cost_max) : GetString(STR_MOBILE_SHAPE_COST_TOTAL, money);
		switch (sel.shape.action) {
			case MobileShapeAction::Raise: return GetString(STR_MOBILE_SHAPE_STATUS_RAISE, preview->up, total);
			case MobileShapeAction::Lower: return GetString(STR_MOBILE_SHAPE_STATUS_LOWER, preview->down, total);
			case MobileShapeAction::Smooth: return GetString(STR_MOBILE_SHAPE_STATUS_SMOOTH, sel.shape.passes, preview->up, preview->down, total);
			default: return GetString(STR_MOBILE_SHAPE_STATUS_LEVEL, preview->target, preview->up, preview->down, total);
		}
	}
	switch (sel.proc) {
		case DDSP_RAISE_AND_LEVEL_AREA: return GetString(STR_MOBILE_BUILD_STATUS_RAISE, sel.TileCount(), money);
		case DDSP_LOWER_AND_LEVEL_AREA: return GetString(STR_MOBILE_BUILD_STATUS_LOWER, sel.TileCount(), money);
		case DDSP_LEVEL_AREA: return GetString(STR_MOBILE_BUILD_STATUS_LEVEL, sel.TileCount(), money);
		case DDSP_BUILD_OBJECT: return GetString(STR_MOBILE_BUILD_STATUS_BUY_LAND, sel.TileCount(), money);
		case DDSP_PLANT_TREES: return GetString(STR_MOBILE_BUILD_STATUS_TREES, sel.TileCount(), money);
		case DDSP_CREATE_WATER: return GetString(STR_MOBILE_BUILD_STATUS_CANAL, sel.TileCount(), money);
		default: break;
	}
	if (sel.station && sel.IsRoadStop()) {
		bool tram = RoadTypeIsTram(GetCurrentRoadType());
		StringID what = sel.proc == DDSP_BUILD_BUSSTOP ? (tram ? STR_MOBILE_BUILD_STOPS_TRAM_PASSENGER : STR_MOBILE_BUILD_STOPS_BUS) : (tram ? STR_MOBILE_BUILD_STOPS_TRAM_FREIGHT : STR_MOBILE_BUILD_STOPS_LORRY);
		std::string stops = GetString(what, sel.TileCount());
		StationID join = GetMobileStationJoinShown();
		if (join != NEW_STATION && Station::IsValidID(join)) return GetString(STR_MOBILE_BUILD_STATUS_STOP_JOIN, stops, join, money);
		return GetString(STR_MOBILE_BUILD_STATUS_STOP, stops, money);
	}
	if (sel.proc == DDSP_MOBILE_CURVE) {
		size_t pieces = std::ranges::count_if(sel.curve, [](const MobileCurvePart &p) { return p.kind == MobileCurvePart::Piece; });
		size_t levels = std::ranges::count_if(sel.curve, [](const MobileCurvePart &p) { return p.kind == MobileCurvePart::Level; });
		size_t crossings = sel.curve.size() - pieces - levels;
		std::string what = crossings > 0 ? GetString(STR_MOBILE_BUILD_CURVE_PIECES_CROSSINGS, pieces, crossings) : GetString(STR_MOBILE_BUILD_CURVE_PIECES, pieces);
		if (levels > 0) what = GetString(STR_MOBILE_BUILD_CURVE_LEVELS, what, levels);
		return GetString(STR_MOBILE_BUILD_STATUS_CURVE, what, money);
	}
	if (sel.one_way) {
		if (sel.cycles > 1) return GetString(STR_MOBILE_BUILD_STATUS_ONE_WAY_TIMES, sel.cycles, money);
		return GetString(STR_MOBILE_BUILD_STATUS_ONE_WAY, money);
	}
	if (sel.station) {
		TileArea ta = sel.Area();
		uint tracks, length;
		GetRailStationTracksAndLength(ta.w, ta.h, tracks, length);
		StationID join = GetMobileStationJoinShown();
		if (join != NEW_STATION && Station::IsValidID(join)) return GetString(STR_MOBILE_BUILD_STATUS_STATION_JOIN, tracks, length, money, join);
		return GetString(STR_MOBILE_BUILD_STATUS_STATION, tracks, length, money);
	}
	if (sel.depot) return GetString(sel.depot_faces_track ? (sel.IsRoad() ? STR_MOBILE_BUILD_STATUS_DEPOT_FACES_ROAD : STR_MOBILE_BUILD_STATUS_DEPOT_FACES_TRACK) : STR_MOBILE_BUILD_STATUS_DEPOT_CHECK, money);
	if (sel.IsWaypoint()) return GetString(STR_MOBILE_BUILD_STATUS_WAYPOINT, sel.TileCount(), money);
	switch (GetMobileBuildKind()) {
		case MobileBuildKind::Remove: return GetString(STR_MOBILE_BUILD_STATUS_REMOVE, sel.TileCount(), money);
		case MobileBuildKind::Demolish: return GetString(STR_MOBILE_BUILD_STATUS_DEMOLISH, sel.TileCount(), money);
		case MobileBuildKind::Convert: return GetString(STR_MOBILE_BUILD_STATUS_CONVERT, sel.TileCount(), money);
		default: return GetString(STR_MOBILE_BUILD_STATUS_COST, sel.TileCount(), money);
	}
}

/**
 * Start an error with a capital letter, as the status line shows it ("Site unsuitable...", not "site unsuitable...").
 * Formatting codes before the first letter are skipped.
 * @param text The error.
 * @return The error, capitalised.
 */
static std::string CapitaliseError(std::string text)
{
	for (size_t i = 0; i < text.size();) {
		unsigned char c = static_cast<unsigned char>(text[i]);
		if (c < 0x80) {
			if (c >= 'a' && c <= 'z') text[i] = static_cast<char>(c - 'a' + 'A');
			break;
		}
		/* Formatting codes are in the private use area, U+E000 and up: three bytes starting with 0xEE or 0xEF. */
		if (c != 0xEE && c != 0xEF) break;
		i += 3;
	}
	return text;
}

/* --- Edge scrolling --- */

/**
 * While dragging near the edge of the visible map, scroll the map towards that edge.
 * The speed ramps from nothing at the inner edge of a 32 GUI pixel band to half a screen per second at the edge.
 */
static void EdgeScroll()
{
	static auto last = std::chrono::steady_clock::now();
	auto now = std::chrono::steady_clock::now();
	float seconds = std::min(std::chrono::duration<float>(now - last).count(), 0.1f);
	last = now;

	Window *main = GetMainWindow();
	if (main == nullptr || main->viewport == nullptr) return;

	Rect map = GetMobileVisibleMapRect();
	int band = ScaleGUITrad(32);
	auto ramp = [band](int depth) -> float { return depth <= 0 ? 0.0f : std::min(1.0f, depth / (float)band); };

	float fx = ramp(map.left + band - _cursor.pos.x) * -1 + ramp(_cursor.pos.x - (map.right - band));
	float fy = ramp(map.top + band - _cursor.pos.y) * -1 + ramp(_cursor.pos.y - (map.bottom - band));
	if (fx == 0 && fy == 0) return;

	float speed = _screen.width / 2.0f * seconds; // Screen pixels to move this frame at full speed.
	int dx = ScaleByZoom((int)(fx * speed), main->viewport->zoom);
	int dy = ScaleByZoom((int)(fy * speed), main->viewport->zoom);
	main->viewport->scrollpos_x += dx;
	main->viewport->scrollpos_y += dy;
	main->viewport->dest_scrollpos_x = main->viewport->scrollpos_x;
	main->viewport->dest_scrollpos_y = main->viewport->scrollpos_y;
	main->SetDirty();
}

/* --- Hooks called by the viewport --- */

/**
 * Should releasing the current selection freeze it for review instead of building it?
 * @param w The window that started the selection.
 * @return \c true for the reviewed tools of the mobile rail toolbar.
 */
bool MobileBuildReviewWanted(const Window *w)
{
	if (!IsReviewToolbar(w)) return false;
	if (_mb.moving) return true;
	switch (_thd.select_proc) {
		case DDSP_BUILD_STATION: // Stations and waypoints.
			return !IsRailRemoveModeActive();

		case DDSP_PLACE_RAIL:
			/* Building track follows the "confirm before building" setting; removing always asks. */
			return _settings_client.gui.mobile_confirm_build || IsRailRemoveModeActive();
		case DDSP_DEMOLISH_AREA:
		case DDSP_CONVERT_RAIL:
		case DDSP_BUILD_BRIDGE:
		case DDSP_MOBILE_CURVE: // A curve is always reviewed: it is worked out for the player.
		case DDSP_BUILD_SIGNALS: // Signals are always reviewed (round 5 design, batch 3).
			return true;

		/* Road and tram, as rail (round 5 design, batch 4). */
		case DDSP_PLACE_ROAD_X_DIR:
		case DDSP_PLACE_ROAD_Y_DIR:
		case DDSP_PLACE_AUTOROAD:
			return _settings_client.gui.mobile_confirm_build || IsRoadRemoveModeActive() || IsRoadOneWayModeActive();
		case DDSP_BUILD_BUSSTOP:
		case DDSP_BUILD_TRUCKSTOP:
		case DDSP_REMOVE_BUSSTOP:
		case DDSP_REMOVE_TRUCKSTOP:
		case DDSP_CONVERT_ROAD:
			return true;

		/* Landscaping, trees, canals (round 5 design, batch 9). */
		case DDSP_RAISE_AND_LEVEL_AREA:
		case DDSP_LOWER_AND_LEVEL_AREA:
		case DDSP_LEVEL_AREA:
		case DDSP_MOBILE_SHAPE:
		case DDSP_BUILD_OBJECT:
		case DDSP_PLANT_TREES:
		case DDSP_CREATE_WATER:
			return true;
		default:
			return false;
	}
}

/**
 * The pending selection moved to where the finger is now, keeping it on the map.
 * @return The moved selection.
 */
static PendingSelection MovedSelection()
{
	PendingSelection sel = _mb.move_from;
	Point pt = GetTileBelowCursor();
	if (pt.x != -1) {
		TileArea ta = sel.Area();
		TileIndex grab_now = TileVirtXY(pt.x, pt.y);
		int dx = static_cast<int>(TileX(grab_now)) - static_cast<int>(TileX(_mb.move_grab));
		int dy = static_cast<int>(TileY(grab_now)) - static_cast<int>(TileY(_mb.move_grab));
		dx = Clamp(dx, -static_cast<int>(TileX(ta.tile)), static_cast<int>(Map::MaxX()) - static_cast<int>(TileX(ta.tile) + ta.w - 1));
		dy = Clamp(dy, -static_cast<int>(TileY(ta.tile)), static_cast<int>(Map::MaxY()) - static_cast<int>(TileY(ta.tile) + ta.h - 1));
		_mb.move_delta = TileDiffXY(dx, dy);
	}
	TileArea ta = sel.Area();
	SetSelectionArea(sel, ta.tile + _mb.move_delta, TileAddXY(ta.tile, ta.w - 1, ta.h - 1) + _mb.move_delta);
	if (sel.depot) sel.depot_faces_track = false;
	return sel;
}

/**
 * Is a selection a station footprint being placed (rather than a waypoint, or removal)?
 * @param sel The selection.
 * @return \c true for the station tool's area.
 */
static bool IsStationPlacement(const PendingSelection &sel)
{
	if (sel.IsRoadStop()) return !sel.remove;
	return sel.proc == DDSP_BUILD_STATION && sel.method == VPM_X_AND_Y_LIMITED && !sel.remove;
}

/**
 * The finger was lifted after dragging a reviewed selection.
 * @param w The toolbar that started the selection.
 */
void MobileBuildOnRelease(Window *w)
{
	_mb.message.clear();

	bool was_adjusting = _mb.adjusting;
	bool was_moving = _mb.moving;
	_mb.adjusting = false;
	_mb.moving = false;

	/* Lifting over a window cancels the drag; a moved selection goes back to where it was. */
	Window *under = FindWindowFromPt(_cursor.pos.x, _cursor.pos.y);
	if (under != nullptr && under->window_class != WindowClass::MainWindow && under->window_class != WindowClass::MobileBuildLabel) {
		RestorePlaceModeAfterSizing();
		if (was_moving) {
			_mb.sel = _mb.move_from;
			ShowFrozen(_mb.sel);
			_mb.estimate = TrySelection(_mb.sel, true);
			SetState(MobileBuildState::Pending);
			return;
		}
		SetState(MobileBuildState::Idle);
		return;
	}

	if (was_moving) {
		TileIndex old_start = _mb.move_from.Area().tile;
		_mb.sel = MovedSelection();
		_mb.sel.place_mode = GetPlaceModeAfterSizing();
		if (_mb.sel.station) {
			TileIndex new_start = _mb.sel.Area().tile;
			int dx = static_cast<int>(TileX(new_start)) - static_cast<int>(TileX(old_start));
			int dy = static_cast<int>(TileY(new_start)) - static_cast<int>(TileY(old_start));
			_mb.station_anchor = TileXY(TileX(_mb.station_anchor) + dx, TileY(_mb.station_anchor) + dy);
		}
	} else {
		_mb.sel = SnapshotSelection(w);
		_mb.sel.place_mode = GetPlaceModeAfterSizing();
		if (IsStationPlacement(_mb.sel)) {
			_mb.sel.station = true;
			if (!was_adjusting) _mb.join_choice = StationID::Invalid();
			if (!was_adjusting && _mb.sel.StartTile() == _mb.sel.EndTile()) {
				/* A tap: the picker's size, centred on the tapped tile so the finger isn't at a corner. */
				_mb.station_anchor = _mb.sel.StartTile();
				_mb.station_centred = true;
				uint x = 1, y = 1; // A road stop is one tile.
				if (!_mb.sel.IsRoadStop()) GetRailStationFootprintSize(x, y);
				PlaceStationFootprint(x, y);
			} else {
				/* A dragged area: its sides become tracks and length. */
				TileArea ta = _mb.sel.Area();
				_mb.station_anchor = ta.tile;
				_mb.station_centred = false;
				if (!_mb.sel.IsRoadStop()) SetRailStationSizeFromFootprint(ta.w, ta.h);
			}
		}
	}
	ClearUndo();
	if (_mb.sel.IsMovable()) {
		ShowFrozen(_mb.sel);
		UpdateJoinCandidates();
	} else {
		_thd.freeze = true;
	}

	if (_mb.sel.proc == DDSP_BUILD_BRIDGE && _mb.sel.StartTile() == _mb.sel.EndTile()) {
		/* One end so far (a tap, as when a drag moves the map): wait for the other end (round 9 design, 6.7). */
		_mb.estimate = {};
		SetState(MobileBuildState::Pending);
		return;
	}

	if (_mb.sel.proc == DDSP_BUILD_BRIDGE) {
		/* The bridge list is the confirmation: tapping a bridge builds it. */
		SetState(MobileBuildState::BridgePicking);
		w->OnPlaceMouseUp(_mb.sel.method, _mb.sel.proc, _mb.sel.selend, _mb.sel.StartTile(), _mb.sel.EndTile());
		if (FindWindowByClass(WindowClass::BuildBridge) == nullptr) {
			/* No bridge can be built here; the error is in the status line. */
			ReleaseHighlight();
			SetState(MobileBuildState::Idle);
		}
		return;
	}

	_mb.estimate = TrySelection(_mb.sel, true);
	SetState(MobileBuildState::Pending);
	InvalidateStationPickers();
}

/**
 * Called every frame while a selection is dragged: update the live estimate and label, and scroll at the edges.
 * @param w The toolbar that started the selection.
 */
void MobileBuildOnSizingUpdate(Window *w)
{
	if (!IsReviewToolbar(w) || _thd.select_proc == DDSP_MOBILE_BRUSH) return;

	if (_mb.state != MobileBuildState::Dragging) {
		_mb.message.clear();
		ClearUndo();
		_mb.estimated_end = INVALID_TILE;
		_mb.estimated_start = INVALID_TILE;
		SetState(MobileBuildState::Dragging);
	}

	EdgeScroll();

	PendingSelection sel;
	if (_mb.moving) {
		/* The whole selection follows the finger. */
		sel = MovedSelection();
		_thd.selstart = sel.selstart;
		_thd.selend = sel.selend;
	} else {
		sel = SnapshotSelection(w);
		sel.station = IsStationPlacement(sel);
		/* Until the finger moves, a station tap shows the picker's size when lifted; no label yet. */
		if (sel.station && !_mb.adjusting && sel.StartTile() == sel.EndTile()) return;
	}

	TileIndex end = sel.EndTile();
	bool estimate = sel.proc == DDSP_PLACE_RAIL || sel.proc == DDSP_MOBILE_CURVE || sel.proc == DDSP_MOBILE_SHAPE || sel.proc == DDSP_DEMOLISH_AREA || sel.proc == DDSP_CONVERT_RAIL || sel.proc == DDSP_BUILD_SIGNALS || sel.station || sel.depot;
	if (end != _mb.estimated_end || sel.StartTile() != _mb.estimated_start) {
		_mb.estimated_end = end;
		_mb.estimated_start = sel.StartTile();
		_mb.sel = sel;
		if (sel.station) UpdateJoinCandidates();
		_mb.estimate = estimate ? TrySelection(sel, true) : BuildResult{};
	}

	std::string text;
	bool error = false;
	if (!_mb.estimate.valid) {
		text = GetString(STR_MOBILE_BUILD_LABEL_TILES, sel.TileCount());
	} else if (_mb.estimate.failed) {
		text = _mb.estimate.error;
		error = true;
	} else {
		text = GetSelectionCostText(sel, _mb.estimate.cost);
	}

	MobileBuildLabelWindow *label = dynamic_cast<MobileBuildLabelWindow *>(FindWindowById(WindowClass::MobileBuildLabel, 0));
	if (label == nullptr) label = new MobileBuildLabelWindow(_mobile_build_label_desc);
	label->Update(text, error);
}

/**
 * Screen position of the centre of a tile.
 * @param vp The viewport.
 * @param tile The tile.
 * @return The position in screen pixels.
 */
static Point TileCentreOnScreen(const Viewport &vp, TileIndex tile)
{
	Point pt = RemapCoords(TileX(tile) * TILE_SIZE + TILE_SIZE / 2, TileY(tile) * TILE_SIZE + TILE_SIZE / 2, GetTilePixelZ(tile));
	return {vp.left + UnScaleByZoom(pt.x - vp.virtual_left, vp.zoom), vp.top + UnScaleByZoom(pt.y - vp.virtual_top, vp.zoom)};
}

/**
 * Find the handle under a point: the nearer end of the pending selection whose hit area contains it.
 * @param vp The viewport.
 * @param x Screen x.
 * @param y Screen y.
 * @return The tile of the handle, or \c INVALID_TILE.
 */
/**
 * The handles of the pending selection: its two ends, or the four corners of a station footprint.
 * @return The handle tiles.
 */
static std::vector<TileIndex> GetHandles()
{
	/* A depot or a tapped thing has a fixed size: no ends to drag. */
	if (_mb.sel.depot || _mb.sel.tap_post != nullptr) return {};
	if (!_mb.sel.station) return {_mb.sel.StartTile(), _mb.sel.EndTile()};
	TileArea ta = _mb.sel.Area();
	return {ta.tile, TileAddXY(ta.tile, ta.w - 1, 0), TileAddXY(ta.tile, 0, ta.h - 1), TileAddXY(ta.tile, ta.w - 1, ta.h - 1)};
}

/**
 * The handle opposite to a handle, which stays put while the handle is dragged.
 * @param handle A handle.
 * @return The opposite end or corner.
 */
static TileIndex GetOppositeHandle(TileIndex handle)
{
	if (!_mb.sel.station) return handle == _mb.sel.StartTile() ? _mb.sel.EndTile() : _mb.sel.StartTile();
	TileArea ta = _mb.sel.Area();
	uint x = TileX(handle) == TileX(ta.tile) ? TileX(ta.tile) + ta.w - 1 : TileX(ta.tile);
	uint y = TileY(handle) == TileY(ta.tile) ? TileY(ta.tile) + ta.h - 1 : TileY(ta.tile);
	return TileXY(x, y);
}

static TileIndex FindHandle(const Viewport &vp, int x, int y)
{
	int half = std::max(ScaleGUITrad(20), UnScaleByZoom(TILE_PIXELS * 2 * ZOOM_BASE, vp.zoom) / 2);
	TileIndex best = INVALID_TILE;
	int best_dist = INT_MAX;
	for (TileIndex tile : GetHandles()) {
		Point c = TileCentreOnScreen(vp, tile);
		int dx = abs(x - c.x);
		int dy = abs(y - c.y);
		if (dx > half || dy > half) continue;
		if (dx + dy < best_dist) {
			best_dist = dx + dy;
			best = tile;
		}
	}
	return best;
}

/**
 * Does a pending selection wait for its other end (round 8 design, 1.3)? That is a single tile from a tap with a tool
 * that lays a line or an area: track, road, tram, canal, demolish, convert, landscaping.
 * @param sel The selection.
 * @return \c true when a tap elsewhere on the map sets the other end.
 */
static bool WaitsForSecondTap(const PendingSelection &sel)
{
	if (sel.StartTile() != sel.EndTile() || sel.station || sel.depot || sel.tunnel || sel.one_way || sel.tap_post != nullptr) return false;
	switch (sel.proc) {
		case DDSP_PLACE_RAIL:
		case DDSP_PLACE_ROAD_X_DIR:
		case DDSP_PLACE_ROAD_Y_DIR:
		case DDSP_PLACE_AUTOROAD:
		case DDSP_DEMOLISH_AREA:
		case DDSP_CONVERT_RAIL:
		case DDSP_CONVERT_ROAD:
		case DDSP_RAISE_AND_LEVEL_AREA:
		case DDSP_LOWER_AND_LEVEL_AREA:
		case DDSP_LEVEL_AREA:
		case DDSP_MOBILE_SHAPE:
		case DDSP_PLANT_TREES:
		case DDSP_CREATE_WATER:
		case DDSP_BUILD_BRIDGE: // A bridge from one end to the other (round 9 design, 6.7).
		case DDSP_MOBILE_CURVE: // A curve from one end to the other.
			return true;
		default:
			return false;
	}
}

/** The order taps cycle the track pieces of one tile in (round 9 design, 5): X, Y, then the top, right, bottom and left corners. */
static constexpr HighLightStyle TRACK_PIECE_CYCLE[] = {HT_DIR_X, HT_DIR_Y, HT_DIR_HU, HT_DIR_VR, HT_DIR_HL, HT_DIR_VL};

/**
 * Is a selection one piece of track from a tap (the Track tool), whose piece another tap on its tile changes?
 * @param sel The selection.
 * @return \c true for a single piece.
 */
static bool IsSingleTrackPiece(const PendingSelection &sel)
{
	return sel.proc == DDSP_PLACE_RAIL && !sel.remove && (sel.method & VPM_RAILDIRS) != 0 && (sel.drawstyle & HT_DRAG_MASK) == HT_RAIL && sel.StartTile() == sel.EndTile();
}

/**
 * The position of a single piece in the cycle.
 * @param sel The selection.
 * @return 0-based index into #TRACK_PIECE_CYCLE.
 */
static uint GetTrackPieceIndex(const PendingSelection &sel)
{
	HighLightStyle dir = sel.drawstyle & HT_DIR_MASK;
	for (uint i = 0; i < std::size(TRACK_PIECE_CYCLE); i++) {
		if (TRACK_PIECE_CYCLE[i] == dir) return i;
	}
	return 0;
}

/**
 * Change a single piece of track to the next one in the cycle, skipping pieces already on the tile.
 * @param sel The selection.
 */
static void CycleTrackPiece(PendingSelection &sel)
{
	TileIndex tile = sel.StartTile();
	uint index = GetTrackPieceIndex(sel);
	for (uint step = 1; step <= std::size(TRACK_PIECE_CYCLE); step++) {
		HighLightStyle dir = TRACK_PIECE_CYCLE[(index + step) % std::size(TRACK_PIECE_CYCLE)];
		Track track = static_cast<Track>(dir);
		if (IsPlainRailTile(tile) && HasTrack(tile, track)) continue;
		sel.drawstyle = (sel.drawstyle & ~HT_DIR_MASK) | dir;
		return;
	}
}

/**
 * A long press on a single pending track piece: a menu of the six pieces, anchored to the toolbar's status line
 * (round 9 design, 5; "a later step").
 * @param tile The tile under the finger.
 * @return \c true when the menu opened.
 */
bool MobileBuildShowPieceMenu(TileIndex tile)
{
	if (_mb.state != MobileBuildState::Pending || !IsSingleTrackPiece(_mb.sel) || tile != _mb.sel.StartTile()) return false;
	Window *toolbar = GetSelectionToolbar(_mb.sel);
	if (toolbar == nullptr) return false;
	/* A 3×2 grid of the pieces' icons (round 10 design, 9.3); pieces already there can't be chosen. */
	std::array<bool, 6> there{};
	for (uint i = 0; i < std::size(TRACK_PIECE_CYCLE); i++) {
		Track track = static_cast<Track>(TRACK_PIECE_CYCLE[i]);
		there[i] = IsPlainRailTile(tile) && HasTrack(tile, track);
	}
	ShowMobilePieceMenu(toolbar, WID_RAT_STATUS, static_cast<int>(GetTrackPieceIndex(_mb.sel)), there);
	return true;
}

/**
 * The long-press menu for the single pending piece, wherever it is (the console's `mobile_piece_menu`, for testing
 * without touch).
 * @return \c true when the menu opened.
 */
bool MobileBuildShowPieceMenuForPending()
{
	return _mb.state == MobileBuildState::Pending && MobileBuildShowPieceMenu(_mb.sel.StartTile());
}

/**
 * The player picked a piece from the long-press menu.
 * @param index Its place in the cycle.
 */
void MobileBuildSetTrackPiece(int index)
{
	if (_mb.state != MobileBuildState::Pending || !IsSingleTrackPiece(_mb.sel) || index < 0 || index >= static_cast<int>(std::size(TRACK_PIECE_CYCLE))) return;
	_mb.sel.drawstyle = (_mb.sel.drawstyle & ~HT_DIR_MASK) | TRACK_PIECE_CYCLE[index];
	ShowFrozen(_mb.sel);
	_mb.estimate = TrySelection(_mb.sel, true);
	SetState(MobileBuildState::Pending);
}

/**
 * Can a selection run from one tile to another with its tool? Lines must be straight (rail: or diagonal); areas can
 * be any rectangle.
 * @param sel The selection, whose method tells the shape.
 * @param from The first end.
 * @param to The other end.
 * @return \c true when the two tiles make a valid selection.
 */
static bool IsValidSecondTap(const PendingSelection &sel, TileIndex from, TileIndex to)
{
	int dx = abs(static_cast<int>(TileX(to)) - static_cast<int>(TileX(from)));
	int dy = abs(static_cast<int>(TileY(to)) - static_cast<int>(TileY(from)));
	switch (sel.method & ~(VPM_RAILDIRS | VPM_SIGNALDIRS)) {
		case VPM_X_AND_Y:
		case VPM_X_AND_Y_LIMITED:
			return true;
		case VPM_FIX_X: return dx == 0;
		case VPM_FIX_Y: return dy == 0;
		default:
			if (dx == 0 || dy == 0) return true;
			/* Rail also runs diagonally: the same number of tiles across both axes. */
			return (sel.method & VPM_RAILDIRS) != 0 && dx == dy;
	}
}

/**
 * A click on the main viewport while a construction is in review.
 * @param vp The viewport.
 * @param x Screen x.
 * @param y Screen y.
 * @return What to do with the click.
 */
MobileViewportClick MobileBuildOnViewportClick(const Viewport &vp, int x, int y)
{
	if (!IsMobileLayout()) return MobileViewportClick::NotHandled;

	/* Corner: a knob chooses its corner; a tile elsewhere gets the knobs (round 11 design, 1.5). */
	if (IsMobileCornerSelected() && MobileCornerKnobClick(vp, x, y)) return MobileViewportClick::Consumed;

	/* Brush paints, Corner builds at each step; neither has a review. */
	if (_thd.select_proc == DDSP_MOBILE_BRUSH || IsMobileBrushSelected() || IsMobileCornerSelected()) {
		if (_mb.state == MobileBuildState::Done) {
			ClearUndo();
			SetState(MobileBuildState::Idle);
		}
		return MobileViewportClick::NotHandled;
	}

	/* Shape's "Pick a tile": the tap takes the tile's height, inside the area or not (round 11 design, 1.3). */
	if (IsMobileShapePicking()) {
		Point pt = TranslateXYToTileCoord(vp, x, y);
		if (pt.x != -1 && MobileShapePickTile(TileVirtXY(pt.x, pt.y))) return MobileViewportClick::Consumed;
	}

	switch (_mb.state) {
		case MobileBuildState::Done:
			/* The next touch on the map ends the undo offer and is handled as usual. */
			ClearUndo();
			SetState(MobileBuildState::Idle);
			return MobileViewportClick::NotHandled;

		case MobileBuildState::Pending: {
			if (_mb.sel.tunnel) return MobileViewportClick::Pan;
			if ((_mb.sel.IsSignals() || _mb.sel.one_way) && GetMobileBuildKind() == MobileBuildKind::Change) {
				Point pt = GetTileBelowCursor();
				if (pt.x != -1 && (_mb.sel.one_way ? _mb.sel.Area().Contains(TileVirtXY(pt.x, pt.y)) : TileVirtXY(pt.x, pt.y) == _mb.sel.StartTile())) {
					_mb.sel.cycles++;
					_mb.estimate = TrySelection(_mb.sel, true);
					SetState(MobileBuildState::Pending);
					return MobileViewportClick::Consumed;
				}
			}
			/* Track: a tap on the tile of a single piece changes the piece (round 9 design, 5). Before the handles: the
			 * piece's handle is on that tile, and a drag from it still stretches the piece. */
			if (IsSingleTrackPiece(_mb.sel) && IsTouchTapPress()) {
				Point pt = GetTileBelowCursor();
				if (pt.x != -1 && TileVirtXY(pt.x, pt.y) == _mb.sel.StartTile()) {
					CycleTrackPiece(_mb.sel);
					ShowFrozen(_mb.sel);
					_mb.estimate = TrySelection(_mb.sel, true);
					SetState(MobileBuildState::Pending);
					return MobileViewportClick::Consumed;
				}
			}

			TileIndex handle = FindHandle(vp, x, y);
			if (handle != INVALID_TILE) {
				/* Adjust: drag the touched end or corner, the opposite one stays where it is. */
				TileIndex fixed = GetOppositeHandle(handle);
				ReleaseHighlight();
				SetRailRemoveMode(_mb.sel.remove);
				VpStartPlaceSizing(fixed, _mb.sel.method, _mb.sel.proc);
				if (_mb.sel.station) VpSetPlaceSizingLimit(_settings_game.station.station_spread);
				_mb.adjusting = true;
				return MobileViewportClick::Consumed;
			}

			/* Second-tap laying (round 8 design, 1.3): after a first tap, a tap elsewhere is the other end when the two
			 * make a valid line or area; otherwise the first end moves there. Either is a sizing from a fixed tile that
			 * the lifted finger ends, like dragging a handle. */
			if (WaitsForSecondTap(_mb.sel)) {
				Point pt = GetTileBelowCursor();
				if (pt.x != -1) {
					TileIndex tapped = TileVirtXY(pt.x, pt.y);
					TileIndex first = _mb.sel.StartTile();
					bool valid = IsValidSecondTap(_mb.sel, first, tapped);
					TileIndex fixed = valid ? first : tapped;
					/* The first end moves: a tick, so it's noticed (round 8 design, 1.3). */
					if (!valid) MobileHapticTick();
					ReleaseHighlight();
					SetRailRemoveMode(_mb.sel.remove);
					VpStartPlaceSizing(fixed, _mb.sel.method, _mb.sel.proc);
					/* A tap may be lifted before a frame drags the end: put it at the tapped tile now. */
					VpSelectTilesWithMethod(pt.x, pt.y, _mb.sel.method);
					_mb.adjusting = true;
					return MobileViewportClick::Consumed;
				}
			}

			/* Move: a drag starting inside a station or depot moves it. */
			Point pt = GetTileBelowCursor();
			if (!_mb.sel.IsMovable() || pt.x == -1 || !_mb.sel.Area().Contains(TileVirtXY(pt.x, pt.y))) return MobileViewportClick::Pan;
			_mb.moving = true;
			_mb.move_from = _mb.sel;
			_mb.move_grab = TileVirtXY(pt.x, pt.y);
			_mb.move_delta = 0;
			ReleaseHighlight();
			VpStartPlaceSizing(_mb.sel.StartTile(), _mb.sel.method, _mb.sel.proc);
			return MobileViewportClick::Consumed;
		}

		case MobileBuildState::BridgePicking:
			return MobileViewportClick::Pan;

		default: {
			/* Without a tool, a tap on a queued construction opens the queue on its row (round 10 design, 7). With a
			 * tool, the tap is for building. */
			if ((_thd.place_mode & HT_DRAG_MASK) != HT_NONE || _mobile_build_queue.empty() || !IsTouchTapPress()) return MobileViewportClick::NotHandled;
			Point pt = GetTileBelowCursor();
			if (pt.x == -1) return MobileViewportClick::NotHandled;
			bool badge;
			HighLightStyle dir;
			uint side;
			int number = GetMobileQueueTile(TileVirtXY(pt.x, pt.y), badge, dir, side);
			if (number == 0) return MobileViewportClick::NotHandled;
			ShowMobileBuildQueue(static_cast<size_t>(number - 1));
			return MobileViewportClick::Consumed;
		}
	}
}

/** The placement tool was reset (another tool, closing the toolbar, ...): forget the pending selection. */
void MobileBuildOnPlacementReset()
{
	if (_mb.state == MobileBuildState::Idle && !_thd.freeze) return;
	_thd.freeze = false;
	_mb.estimate = {};
	_mb.adjusting = false;
	_mb.moving = false;
	/* Done keeps describing what was built ("Built station") while Undo is offered. */
	if (_mb.state != MobileBuildState::Done) _mb.sel.station = false;
	_mb.join_candidates.clear();
	CloseBuildLabel();
	if (_mb.state == MobileBuildState::BridgePicking) CloseWindowByClass(WindowClass::BuildBridge);
	if (_mb.state != MobileBuildState::Done) _mb.state = MobileBuildState::Idle;
	SetMobileBuildDirty();
}

/**
 * Should the measurement tooltip ("Length: 5") show? The mobile label replaces it for reviewed tools.
 * @return \c true when it should show.
 */
bool MobileBuildMeasurementTooltipsAllowed()
{
	return !IsReviewToolbar(_thd.GetCallbackWnd());
}

/**
 * A tap with the tunnel tool: show the tunnel and its cost for review instead of building it.
 * @param w The rail toolbar.
 * @param tile The tapped tile.
 * @return \c true when the tunnel is now in review; \c false to build it at once.
 */
bool MobileBuildTunnelTap(Window *w, TileIndex tile)
{
	if (!IsReviewToolbar(w) || !_settings_client.gui.mobile_confirm_build) return false;

	_mb.message.clear();
	ClearUndo();
	/* Find the other end, as the desktop does while hovering. */
	if (w->window_number == TransportType::Road) {
		Command<Commands::BuildTunnel>::Do(DoCommandFlag::Auto, tile, TransportType::Road, INVALID_RAILTYPE, GetCurrentRoadType());
	} else {
		Command<Commands::BuildTunnel>::Do(DoCommandFlag::Auto, tile, TransportType::Rail, GetCurrentRailType(), INVALID_ROADTYPE);
	}
	VpSetPresizeRange(tile, _build_tunnel_endtile == INVALID_TILE ? tile : _build_tunnel_endtile);
	UpdateTileSelection();

	PendingSelection sel = SnapshotSelection(w);
	sel.tunnel = true;
	sel.tunnel_start = tile;
	sel.tunnel_end = _build_tunnel_endtile == INVALID_TILE ? tile : _build_tunnel_endtile;
	sel.place_mode = _thd.place_mode;
	_mb.sel = sel;
	_thd.freeze = true;

	_mb.estimate = TrySelection(_mb.sel, true);
	SetState(MobileBuildState::Pending);
	return true;
}

/**
 * Which way a new depot faces: towards the one neighbouring track that ends at it, or else the way the last depot faced.
 * @param tile The depot tile.
 * @param[out] faces_track Whether a track was found.
 * @return The direction of the entrance.
 */
static DiagDirection GetAutoDepotDirection(TileIndex tile, bool &faces_track, bool road)
{
	DiagDirection found = DiagDirection::Invalid;
	int count = 0;
	if (road) {
		/* Road (or tram track) of the kind being built, in the neighbour, that ends at the depot. */
		RoadTramType rtt = GetRoadTramType(GetCurrentRoadType());
		/* Road that ends at the depot; failing that, the one road that runs past it (building the depot connects it). */
		for (bool ends_here : {true, false}) {
			for (DiagDirection dir : EnumRange(DiagDirection::End)) {
				TileIndex neighbour = TileAddByDiagDir(tile, dir);
				if (!IsValidTile(neighbour) || !IsNormalRoadTile(neighbour) || !HasTileRoadType(neighbour, rtt)) continue;
				if (ends_here && !GetRoadBits(neighbour, rtt).Any(DiagDirToRoadBits(ReverseDiagDir(dir)))) continue;
				found = dir;
				count++;
			}
			if (count > 0) break;
		}
		faces_track = count == 1;
		return faces_track ? found : GetRoadDepotDirection();
	}
	for (DiagDirection dir : EnumRange(DiagDirection::End)) {
		TileIndex neighbour = TileAddByDiagDir(tile, dir);
		if (!IsValidTile(neighbour) || !IsPlainRailTile(neighbour) || !IsTileOwner(neighbour, _local_company)) continue;
		/* Track in the neighbour that a train leaving the depot this way would run onto. */
		if (GetTrackBits(neighbour).Any(DiagdirReachesTracks(dir))) {
			found = dir;
			count++;
		}
	}
	faces_track = count == 1;
	return faces_track ? found : GetRailDepotDirection();
}

/**
 * A tap with the depot tool: show the depot and its cost for review instead of building it.
 * @param w The rail toolbar.
 * @param tile The tapped tile.
 * @return \c true when the depot is now in review; \c false to build it at once.
 */
/**
 * A ship depot covers two tiles along its axis.
 * @param sel The depot in review.
 */
static void SetShipDepotArea(PendingSelection &sel)
{
	TileIndex tile = sel.StartTile();
	TileIndex other = TileAddByDiagDir(tile, AxisToDiagDir(DiagDirToAxis(sel.depot_dir)));
	SetSelectionArea(sel, tile, IsValidTile(other) ? other : tile);
}

bool MobileBuildDepotTap(Window *w, TileIndex tile)
{
	if (!IsReviewToolbar(w)) return false;

	_mb.message.clear();
	ClearUndo();
	PendingSelection sel;
	sel.cls = w->window_class;
	sel.num = w->window_number;
	sel.method = VPM_X_AND_Y;
	sel.proc = DDSP_BUILD_STATION;
	sel.drawstyle = HT_RECT;
	sel.place_mode = _thd.place_mode;
	SetSelectionArea(sel, tile, tile);
	sel.depot = true;
	if (sel.IsWater()) {
		sel.depot_dir = AxisToDiagDir(GetShipDepotAxis());
		SetShipDepotArea(sel);
	} else {
		sel.depot_dir = GetAutoDepotDirection(tile, sel.depot_faces_track, sel.IsRoad());
	}
	_mb.sel = sel;
	ShowFrozen(sel);

	_mb.estimate = TrySelection(_mb.sel, true);
	SetState(MobileBuildState::Pending);
	return true;
}

/** @return The tile the pending selection starts at. */
TileIndex GetMobileBuildPendingTile()
{
	return _mb.sel.StartTile();
}

/** Turn the entrance of the depot in review clockwise. */
void MobileBuildRotateDepot()
{
	if (_mb.state != MobileBuildState::Pending || !_mb.sel.depot) return;
	_mb.sel.depot_dir = ChangeDiagDir(_mb.sel.depot_dir, DiagDirDiff::Right90);
	_mb.sel.depot_faces_track = false;
	if (_mb.sel.IsWater()) {
		SetShipDepotArea(_mb.sel);
		ShowFrozen(_mb.sel);
	}
	_mb.estimate = TrySelection(_mb.sel, true);
	MarkTileDirtyByTile(_mb.sel.StartTile());
	SetMobileBuildDirty();
}

/**
 * Is a depot in review on this tile, and which way does it face?
 * @param tile The tile.
 * @param[out] dir The direction of its entrance.
 * @return \c true for the tile of a depot in review.
 */
bool GetMobileBuildDepotArrow(TileIndex tile, DiagDirection &dir)
{
	/* A ship depot has no entrance arrow: its footprint shows the way. */
	if (_mb.state != MobileBuildState::Pending || !_mb.sel.depot || _mb.sel.IsWater() || tile != _mb.sel.StartTile()) return false;
	dir = _mb.sel.depot_dir;
	return true;
}

/** @return Whether the selection in review can be turned (a depot). */
bool MobileBuildCanRotate()
{
	return _mb.state == MobileBuildState::Pending && _mb.sel.depot;
}

/**
 * A tap that puts a thing of a fixed size in review (a lock, a buoy, a dock, an aqueduct, an airport).
 * @param w The toolbar.
 * @param tile Where it is built (passed to \p post).
 * @param area The tiles it covers, shown while it is in review.
 * @param post Posts it at \p tile (or, under an estimating capture, tests it).
 * @param label Its status text, with "{RAW_STRING}" for the cost.
 * @return \c true when it is now in review; \c false to build it at once.
 */
bool MobileBuildTapPending(Window *w, TileIndex tile, TileArea area, void (*post)(TileIndex tile), StringID label, int catchment)
{
	if (!IsReviewToolbar(w)) return false;

	_mb.message.clear();
	ClearUndo();
	PendingSelection sel;
	sel.cls = w->window_class;
	sel.num = w->window_number;
	sel.method = VPM_X_AND_Y;
	sel.proc = DDSP_DEMOLISH_AREA; // Not a station or waypoint; the tap_post is what builds it.
	sel.drawstyle = HT_RECT;
	sel.place_mode = _thd.place_mode;
	SetSelectionArea(sel, area.tile, TileAddXY(area.tile, std::max<int>(area.w, 1) - 1, std::max<int>(area.h, 1) - 1));
	sel.tap_post = post;
	sel.tap_tile = tile;
	sel.tap_label = label;
	sel.tap_catchment = catchment;
	_mb.sel = sel;
	_mb.join_choice = StationID::Invalid();
	ShowFrozen(sel);
	/* A dock or an airport can join a station near it, like a rail station (round 6 design, 4.8). */
	UpdateJoinCandidates();

	_mb.estimate = TrySelection(_mb.sel, true);
	SetState(MobileBuildState::Pending);
	return true;
}

/* --- The station picker --- */

/**
 * The size of the station footprint in review.
 * @param[out] x Tiles along the map's X axis.
 * @param[out] y Tiles along the map's Y axis.
 * @return \c true when a station is in review.
 */
bool GetMobilePendingStationSize(uint &x, uint &y)
{
	if (_mb.state != MobileBuildState::Pending || !_mb.sel.station) return false;
	TileArea ta = _mb.sel.Area();
	x = ta.w;
	y = ta.h;
	return true;
}

/** @return Whether a station is in review. */
bool GetMobilePendingStationSize()
{
	uint x, y;
	return GetMobilePendingStationSize(x, y);
}

/**
 * The picker changed: resize the station footprint in review, where it was placed.
 * @param x Tiles along the map's X axis.
 * @param y Tiles along the map's Y axis.
 */
void MobileBuildStationResize(uint x, uint y)
{
	if (!GetMobilePendingStationSize()) return;
	PlaceStationFootprint(x, y);
	MobileBuildStationResize();
}

/** @return Whether a station part is in review: a rail station or road stop footprint, a dock or an airport. */
static bool IsStationPending()
{
	return _mb.state == MobileBuildState::Pending && (_mb.sel.station || _mb.sel.tap_catchment >= 0);
}

/** Show the station footprint in review again, e.g. after the catchment area was switched on or off. */
void MobileBuildStationResize()
{
	if (!IsStationPending()) return;
	ShowFrozen(_mb.sel);
	UpdateJoinCandidates();
	_mb.estimate = TrySelection(_mb.sel, true);
	SetMobileBuildDirty();
	InvalidateWindowData(WindowClass::BuildStation, TransportType::Rail);
}

/** @return The stations the footprint in review can join; empty when there is no choice to make. */
const std::vector<StationID> &GetMobileStationJoinCandidates()
{
	static const std::vector<StationID> none;
	return IsStationPending() ? _mb.join_candidates : none;
}

/**
 * Open the join dropdown of a picker: the stations the part in review can join, then "New station".
 * @param w The picker.
 * @param widget Its join dropdown.
 */
void ShowMobileJoinDropDown(Window *w, WidgetID widget)
{
	DropDownList list;
	const std::vector<StationID> &candidates = GetMobileStationJoinCandidates();
	for (size_t i = 0; i < candidates.size(); i++) {
		list.push_back(MakeDropDownListStringItem(GetString(STR_MOBILE_STATION_JOIN, candidates[i]), static_cast<int>(i)));
	}
	list.push_back(MakeDropDownListStringItem(STR_MOBILE_STATION_NEW, -1));
	StationID shown = GetMobileStationJoinShown();
	auto it = std::ranges::find(candidates, shown);
	ShowDropDownList(w, std::move(list), it == candidates.end() ? -1 : static_cast<int>(it - candidates.begin()), widget);
}

/**
 * An entry of a join dropdown (ShowMobileJoinDropDown()) was chosen.
 * @param index The entry: a candidate, or -1 for a new station.
 */
void OnMobileJoinChosen(int index)
{
	const std::vector<StationID> &candidates = GetMobileStationJoinCandidates();
	MobileBuildSetStationJoin(index >= 0 && static_cast<size_t>(index) < candidates.size() ? candidates[index] : NEW_STATION);
}

/** @return The station the footprint in review joins, or \c NEW_STATION. */
StationID GetMobileStationJoinShown()
{
	return _mb.join_choice != StationID::Invalid() ? _mb.join_choice : _mb.join_default;
}

/**
 * The player chose which station the footprint in review joins.
 * @param station The station, or \c NEW_STATION.
 */
void MobileBuildSetStationJoin(StationID station)
{
	if (!IsStationPending()) return;
	_mb.join_choice = station;
	_mb.estimate = TrySelection(_mb.sel, true);
	SetMobileBuildDirty();
}

/**
 * The join choice for building the station in review, replacing the desktop's join window.
 * @param[out] join The station to join, or \c NEW_STATION.
 * @param[out] adjacent Whether building next to another station is allowed.
 * @return \c false when the player made no choice, so the desktop's default applies.
 */
bool GetMobileStationJoin(StationID &join, bool &adjacent)
{
	/* A queued station being built: its own choice, not the one in review now. */
	if (_mb_replaying != nullptr && _mb_replaying->queued) {
		if (_mb_replaying->join == StationID::Invalid()) return false;
		join = _mb_replaying->join;
		adjacent = true;
		return true;
	}
	if ((!_mb.sel.station && _mb.sel.tap_catchment < 0) || _mb.join_choice == StationID::Invalid()) return false;
	join = _mb.join_choice;
	adjacent = true;
	return true;
}

/**
 * The player tapped a bridge in the bridge list.
 * @param success Whether it was built.
 * @param cost Its cost.
 * @param start A head of the bridge, which demolishes the whole bridge.
 * @param error The error when it failed.
 */
void MobileBuildBridgeResult(bool success, Money cost, TileIndex start, const std::string &error)
{
	if (_mb.state != MobileBuildState::BridgePicking) return;

	PendingSelection built = _mb.sel;
	ReleaseHighlight();
	if (!success) {
		_mb.message = error;
		SetState(MobileBuildState::Idle);
		return;
	}

	_mb.done_tiles = built.TileCount();
	_mb.done_cost = cost;
	_mb.undo = {};
	_mb.undo_more.clear();
	_mb.undo.cls = built.cls;
	_mb.undo.num = built.num;
	_mb.undo.tunnel = true; // Undo by demolishing one head; see MobileBuildUndo().
	_mb.undo.tunnel_start = start;
	{
		CommandResultCapture capture(true);
		Command<Commands::LandscapeClear>::Post(STR_ERROR_CAN_T_CLEAR_THIS_AREA, start);
		_mb.undo_available = !capture.failed;
		_mb.undo_cost = capture.cost;
	}
	SetState(MobileBuildState::Done);
}

/** The bridge list closed; when no bridge was built, the span is cancelled. */
void MobileBuildBridgeListClosed()
{
	if (_mb.state != MobileBuildState::BridgePicking) return;
	ReleaseHighlight();
	SetState(MobileBuildState::Idle);
}

/* --- Toolbar actions --- */

/**
 * Do any of the tiles of a selection already have track? Undoing a construction removes the whole
 * selection, which would then also remove track the player had before.
 * @param sel The selection.
 * @return \c true when a tile in the selection's rectangle has track.
 */
static bool SelectionHasTrack(const PendingSelection &sel)
{
	/* Removing what was built would remove what was there before too. */
	for (TileIndex tile : TileArea(sel.StartTile(), sel.EndTile())) {
		if (IsTileType(tile, sel.IsRoad() ? TileType::Road : TileType::Railway)) return true;
	}
	return false;
}

/**
 * Remove (or, under an estimating capture, test removing) the station part of the last construction.
 * @param undo What was built.
 */
static void PostStationUndo(const PendingSelection &undo)
{
	if (undo.IsRoadStop()) {
		TileArea ta = undo.Area();
		/* Drive-through stops keep the road they were built on. */
		Command<Commands::RemoveRoadStop>::Post(STR_ERROR_CAN_T_REMOVE_PART_OF_STATION, ta.tile, ta.w, ta.h, undo.proc == DDSP_BUILD_BUSSTOP ? RoadStopType::Bus : RoadStopType::Truck, false);
		return;
	}
	Command<Commands::RemoveFromRailStation>::Post(STR_ERROR_CAN_T_REMOVE_PART_OF_STATION, undo.EndTile(), undo.StartTile(), _mb.undo_keep_rail);
}

/**
 * Does a station footprint cover tiles of an existing station? Undoing would then remove part of that station too.
 * @param sel The selection.
 * @return \c true when a tile in the footprint is a station tile.
 */
static bool SelectionHasStation(const PendingSelection &sel)
{
	for (TileIndex tile : sel.Area()) {
		if (IsTileType(tile, TileType::Station)) return true;
	}
	return false;
}

static MobileBuildKind GetSelectionKind(const PendingSelection &sel);

/** What Undo needs to know about a construction, found before it is built. */
struct UndoPlan {
	bool offer; ///< A plain construction Undo can remove (track, road, a waypoint) on tiles that had none.
	bool station; ///< A station not over an existing one.
	bool keep_rail; ///< The tiles had track: undoing a station keeps it.
	std::vector<MobileShapeCorner> shape_restore; ///< Shape: the heights its corners had (round 11 design, 1.3: one Undo).
};

/**
 * Before building a selection: can Undo remove it later, and how.
 * @param sel The selection.
 * @return The plan.
 */
static UndoPlan PlanUndo(const PendingSelection &sel)
{
	UndoPlan plan;
	plan.offer = GetSelectionKind(sel) == MobileBuildKind::Build && !sel.tunnel && !sel.depot && !sel.station && (sel.IsWaypoint() || !SelectionHasTrack(sel));
	/* A station over existing track is undone keeping the track; over an existing station, not at all. */
	plan.station = sel.station && !SelectionHasStation(sel);
	/* One-way changes and conversions have no undo of their own; landscaping, trees and canals neither. */
	if (sel.one_way || (!sel.IsRail() && !sel.IsRoad())) plan.offer = false;
	plan.keep_rail = SelectionHasTrack(sel);
	if (sel.proc == DDSP_MOBILE_SHAPE) {
		MobileShapePlan shape;
		PlanMobileShape(sel.Area(), sel.shape, shape);
		plan.shape_restore = std::move(shape.original);
	}
	return plan;
}

/**
 * After building a selection: what Undo removes.
 * @param sel What was built.
 * @param result Its result.
 * @param plan Its plan, made before building.
 * @param[out] undo What to remove.
 * @param[out] keep_rail Undoing a station keeps the track that was there.
 * @return Whether Undo is offered.
 */
static bool MakeUndo(const PendingSelection &sel, const BuildResult &result, const UndoPlan &plan, PendingSelection &undo, bool &keep_rail)
{
	keep_rail = false;
	if (sel.proc == DDSP_MOBILE_SHAPE) {
		/* Undo puts every corner the Shape moved back where it was. */
		if (plan.shape_restore.empty() || !result.valid) return false;
		undo = sel;
		undo.shape.restore = plan.shape_restore;
		return true;
	}
	if ((sel.tunnel || sel.depot || sel.tap_post != nullptr) && result.valid) {
		/* Undo a tunnel by demolishing its entrance, which removes the whole tunnel; a depot by demolishing it. */
		undo = sel;
		if (sel.depot || sel.tap_post != nullptr) {
			/* Clearing one of its tiles removes the whole thing (a lock, a dock, an airport). */
			undo.tunnel = true;
			undo.tunnel_start = sel.tap_post != nullptr ? sel.tap_tile : sel.StartTile();
		}
		return true;
	}
	if (plan.station && result.valid) {
		undo = sel;
		keep_rail = plan.keep_rail;
		return true;
	}
	if (plan.offer) {
		undo = sel;
		undo.remove = true;
		return true;
	}
	return false;
}

/**
 * Remove a construction, or estimate removing it.
 * @param undo What to remove.
 * @param keep_rail For a station: keep the track that was there.
 * @param estimate Only estimate.
 * @return The result.
 */
static BuildResult PerformUndo(const PendingSelection &undo, bool keep_rail, bool estimate)
{
	BuildResult result;
	if (undo.tunnel) {
		CommandResultCapture capture(estimate);
		Command<Commands::LandscapeClear>::Post(STR_ERROR_CAN_T_CLEAR_THIS_AREA, undo.tunnel_start);
		result.failed = capture.failed;
		result.cost = capture.cost;
		if (capture.failed && !estimate) result.error = capture.error.GetDecodedString();
	} else if (undo.station) {
		AutoRestoreBackup keep(_mb.undo_keep_rail, keep_rail);
		CommandResultCapture capture(estimate);
		PostStationUndo(undo);
		result.failed = capture.failed;
		result.cost = capture.cost;
		if (capture.failed && !estimate) result.error = capture.error.GetDecodedString();
	} else if (estimate) {
		result = TrySelection(undo, true);
	} else {
		HighLightStyle place_mode = _thd.place_mode;
		result = TrySelection(undo, false);
		_thd.place_mode = place_mode;
		SetTileSelectSize(1, 1);
	}
	return result;
}

/**
 * Name the choices a queued construction was made with in its row: the station's orientation (drawn as an arrow),
 * the signal type, the airport, the bridges (round 12 design, 2.3).
 * @param item The queued construction; its text is changed.
 */
static void DescribeQueuedChoices(QueuedConstruction &item)
{
	const PendingSelection &sel = item.sel;
	std::string money = GetString(STR_JUST_CURRENCY_LONG, item.cost);
	if (sel.station && sel.IsRail()) {
		TileArea ta = sel.Area();
		uint tracks = ta.w, length = ta.h;
		if (sel.picker[0] == to_underlying(Axis::X)) std::swap(tracks, length);
		item.text = GetString(STR_MOBILE_QUEUE_STATION, tracks, length);
		item.arrow = sel.picker[0] == to_underlying(Axis::X) ? 0 : 1;
		item.after = GetString(STR_MOBILE_QUEUE_AFTER_ARROW, money);
		return;
	}
	if (sel.IsSignals() && !sel.remove) {
		item.text = GetString(STR_MOBILE_QUEUE_CHOICE, GetMobileSignalChoiceName(sel.signal_choice), item.text);
		return;
	}
	if (IsAirportTap(sel)) {
		if (std::string name = GetMobileAirportChoiceName(sel.airport); !name.empty()) item.text = GetString(STR_MOBILE_QUEUE_AIRPORT, name, money);
		return;
	}
	for (const MobileLinePart &p : sel.line_parts) {
		if (!p.bridge) continue;
		const BridgeSpec *spec = GetBridgeSpec(static_cast<BridgeType>(p.bridge_type));
		if (spec != nullptr) item.text = GetString(STR_MOBILE_QUEUE_WITH_BRIDGE, item.text, spec->material);
		break;
	}
}

/** Build the pending selection. */
static void EstimateUndo();

void MobileBuildConfirm()
{
	if (!MobileBuildCanConfirm()) return;

	if (MobileBuildCanQueue()) {
		/* Paused: the construction waits; nothing is spent yet (round 9 design, 7). */
		std::string text = GetSelectionCostText(_mb.sel, _mb.estimate.cost);
		/* "Station: 1 × 5 · £1,665" already names it: no "Station: Station: ...". */
		if (_mb.tool_name != STR_NULL && !text.starts_with(GetString(_mb.tool_name))) text = GetString(STR_MOBILE_BUILD_STATUS_TOOL, _mb.tool_name, text);
		QueuedConstruction item{_mb.sel, _mb.estimate.cost, std::move(text), -1, -1, {}};
		/* It is built later: keep the station it joins and the picker's choices as they are now. */
		item.sel.queued = true;
		item.sel.join = _mb.join_choice;
		if (item.sel.station && item.sel.IsRail()) item.sel.picker = GetMobileStationPickerChoices();
		if (item.sel.IsSignals()) item.sel.signal_choice = GetMobileSignalChoice();
		if (IsAirportTap(item.sel)) item.sel.airport = GetMobileAirportChoice();
		DescribeQueuedChoices(item);
		if (_mb.estimate.level_offer) {
			/* Levelled first when the queue runs; the status said so. */
			item.level_height = _mb.estimate.level_height;
			item.cost = _mb.estimate.level_cost;
			item.text = GetString(STR_MOBILE_QUEUE_LEVEL_AND_BUILD, item.text);
		}
		_mobile_build_queue_cost += item.cost;
		_mobile_build_queue.push_back(std::move(item));
		SetWindowDirty(WindowClass::MobileBuildQueue, 0);
		ReleaseHighlight();
		_mb.estimate = {};
		SetState(MobileBuildState::Idle);
		_mb.message.clear();
		SetWindowDirty(WindowClass::MobileStatus, 0);
		return;
	}

	PendingSelection sel = _mb.sel;
	Money level_spent = 0; ///< What levelling first cost; DONE shows it with the construction's.

	/* Level the ground first, then estimate the station again: in multiplayer the levelling is only sent, so the
	 * station waits for a second tap on Build once the server has levelled it. */
	if (_mb.estimate.level_offer) {
		Money cost;
		bool levelled = LevelConstructionGround(sel.Area(), _mb.estimate.level_height, cost);
		level_spent = cost;
		if (!levelled) {
			_mb.estimate = TrySelection(sel, true);
			_mb.estimate.level_offer = false;
			SetState(MobileBuildState::Pending);
			return;
		}
		_mb.estimate = TrySelection(sel, true);
		if (_mb.estimate.failed || IsMobileBuildWaiting()) {
			SetState(MobileBuildState::Pending);
			return;
		}
	}
	UndoPlan plan = PlanUndo(sel);

	ReleaseHighlight();
	BuildResult result = TrySelection(sel, false);
	if (result.failed) {
		/* Back to review, with the real error. */
		ShowFrozen(sel);
		_mb.estimate = result;
		SetState(MobileBuildState::Pending);
		return;
	}

	_mb.done_tiles = sel.TileCount();
	/* Multiplayer: the command was only sent, so its result has no cost yet; the review's estimate does. */
	/* The money actually spent (round 12 design, 1.4), levelling included. */
	_mb.done_cost = ((IsMobileBuildWaiting() && result.cost == 0) ? _mb.estimate.cost : result.cost) + level_spent;
	_mb.undo_available = false;
	_mb.undo_keep_rail = false;
	_mb.undo_more.clear();
	bool offer_undo = MakeUndo(sel, result, plan, _mb.undo, _mb.undo_keep_rail);
	_mb.undo_after_build = false;
	if (offer_undo && IsMobileBuildWaiting()) {
		/* Multiplayer: the server builds it a moment later; Undo can only be estimated then. */
		_mb.undo_after_build = true;
	} else if (offer_undo) {
		EstimateUndo();
	}
	SetState(MobileBuildState::Done);
}

/**
 * Are our commands still on their way to the server (multiplayer)? The status line says "Building..." meanwhile.
 * @return \c true while waiting.
 */
bool IsMobileBuildWaiting()
{
	return _networking && NetworkOwnCommandsPending() > 0;
}

/** Work out whether Undo can remove what was just built, and its cost. */
static void EstimateUndo()
{
	/* The last construction and (a queue's) the others: Undo is offered when all of them can be removed. */
	BuildResult undo_estimate = PerformUndo(_mb.undo, _mb.undo_keep_rail, true);
	bool ok = !undo_estimate.failed;
	Money cost = undo_estimate.cost;
	for (const auto &[undo, keep_rail] : _mb.undo_more) {
		BuildResult more = PerformUndo(undo, keep_rail, true);
		ok = ok && !more.failed;
		cost += more.cost;
	}
	_mb.undo_available = ok;
	_mb.undo_cost = cost;
}

/** Multiplayer: once the server has built it, offer Undo. */
static const IntervalTimer<TimerWindow> _mobile_build_wait = {std::chrono::milliseconds(100), [](auto) {
	if (_mb.state != MobileBuildState::Done || !_mb.undo_after_build || IsMobileBuildWaiting()) return;
	_mb.undo_after_build = false;
	EstimateUndo();
	SetMobileBuildDirty();
}};

/** Cancel the pending selection, keeping the tool. */
void MobileBuildCancel()
{
	_mb.message.clear();
	if (_mb.state == MobileBuildState::Pending || _mb.state == MobileBuildState::BridgePicking) DropPending();
}

/** Remove what the last construction built. */
void MobileBuildUndo()
{
	if (!MobileBuildHasUndo()) return;
	_mb.undo_available = false;

	/* The last construction, then (a queue's) the others, latest first. */
	MobileBuildTrace(fmt::format("undo: proc {} restore {} toolbar {} state {}", to_underlying(_mb.undo.proc), _mb.undo.shape.restore.size(), GetSelectionToolbar(_mb.undo) != nullptr, to_underlying(_mb.state)));
	BuildResult result = PerformUndo(_mb.undo, _mb.undo_keep_rail, false);
	MobileBuildTrace(fmt::format("undo done: valid {} failed {} cost {} error '{}'", result.valid, result.failed, result.cost.base(), result.error));
	std::string error = result.failed ? result.error : std::string{};
	for (auto it = _mb.undo_more.rbegin(); it != _mb.undo_more.rend(); ++it) {
		BuildResult more = PerformUndo(it->first, it->second, false);
		if (more.failed && error.empty()) error = more.error;
	}
	_mb.undo_more.clear();
	_mb.message = error;
	SetState(MobileBuildState::Idle);
	if (IsMobileCornerSelected()) MobileCornerAfterUndo();
}

/**
 * The back button: cancel the drag, then the pending selection, then drop the tool.
 * @return \c true when something was cancelled.
 */
bool MobileBuildBack()
{
	if (!IsMobileLayout()) return false;
	switch (_mb.state) {
		case MobileBuildState::Dragging:
			_special_mouse_mode = SpecialMouseMode::None;
			RestorePlaceModeAfterSizing();
			_mb.adjusting = false;
			SetState(MobileBuildState::Idle);
			MarkWholeScreenDirty();
			return true;

		case MobileBuildState::Pending:
		case MobileBuildState::BridgePicking:
			DropPending();
			return true;

		default:
			if (IsReviewToolbar(_thd.GetCallbackWnd())) {
				ResetObjectToPlace();
				return true;
			}
			return false;
	}
}

/**
 * Set the hint shown while the tool waits for the first touch.
 * @param hint The hint, or \c STR_NULL for none.
 * @param tool_name The name of the selected tool, or \c STR_NULL or \c INVALID_STRING_ID for none.
 */
void MobileBuildSetToolHint(StringID hint, StringID tool_name)
{
	_mb.hint = hint;
	_mb.tool_name = hint == STR_MOBILE_BUILD_HINT_PICK_TOOL || tool_name == INVALID_STRING_ID ? STR_NULL : tool_name;
	_mb.message.clear();
	SetMobileBuildDirty();
}

/** Estimate the pending selection again, e.g. after the rail type or the remove mode changed. */
void MobileBuildReestimate()
{
	if (_mb.state != MobileBuildState::Pending) return;
	_mb.sel.remove = (_mb.sel.IsRail() || _mb.sel.IsRoad()) && IsRemoveModeActive(_mb.sel.IsRoad());
	_mb.estimate = TrySelection(_mb.sel, true);
	SetMobileBuildDirty();
}

/* --- State for the toolbar --- */

MobileBuildState GetMobileBuildState()
{
	return _mb.state;
}

static MobileBuildKind GetSelectionKind(const PendingSelection &sel)
{
	switch (sel.proc) {
		case DDSP_DEMOLISH_AREA: return sel.tap_post != nullptr ? MobileBuildKind::Build : MobileBuildKind::Demolish;
		case DDSP_CONVERT_RAIL:
		case DDSP_CONVERT_ROAD: return MobileBuildKind::Convert;
		case DDSP_PLACE_ROAD_X_DIR:
		case DDSP_PLACE_ROAD_Y_DIR:
		case DDSP_PLACE_AUTOROAD:
			if (sel.one_way) return MobileBuildKind::Change;
			return sel.remove ? MobileBuildKind::Remove : MobileBuildKind::Build;
		case DDSP_BUILD_SIGNALS:
			if (sel.remove) return MobileBuildKind::Remove;
			if (IsMobileSignalConvertOn()) return MobileBuildKind::Convert;
			/* A tap on a signal that's there turns it. */
			if (sel.IsSingleTile() && IsPlainRailTile(sel.StartTile()) && HasSignals(sel.StartTile())) return MobileBuildKind::Change;
			return MobileBuildKind::Build;
		default: return sel.remove ? MobileBuildKind::Remove : MobileBuildKind::Build;
	}
}

/** @return What confirming the pending selection does. */
MobileBuildKind GetMobileBuildKind()
{
	return GetSelectionKind(_mb.sel);
}

static std::string GetMobileBuildStatusText(TextColour &colour);

/**
 * The text of the toolbar's status line for the current state.
 * @param[out] colour Colour to draw it in.
 * @return The text.
 */
std::string GetMobileBuildStatus(TextColour &colour)
{
	std::string status = GetMobileBuildStatusText(colour);
	/* The status names the tool it's about ("Track: Tap the other end"), but not errors. */
	if (_mb.tool_name == STR_NULL || status.empty() || colour == TextColour::Red) return status;
	/* "Demolish 16 tiles" already says what it is about; so does Shape's "Level to 3: ..." (round 11 design, 1.3). */
	if (_mb.sel.proc == DDSP_MOBILE_SHAPE && _mb.state == MobileBuildState::Pending) return status;
	std::string name = GetString(_mb.tool_name);
	if (status.starts_with(name)) return status;
	return GetString(STR_MOBILE_BUILD_STATUS_TOOL, _mb.tool_name, status);
}

/**
 * The text of the toolbar's status line for the current state, without the tool's name.
 * @param[out] colour Colour to draw it in.
 * @return The text.
 */
static std::string GetMobileBuildStatusText(TextColour &colour)
{
	colour = TextColour::Black;
	switch (_mb.state) {
		case MobileBuildState::Dragging:
			return GetString(STR_MOBILE_BUILD_STATUS_LIFT);

		case MobileBuildState::Pending:
			/* Paused, a single piece still says which one it is; Queue adds it (round 9 design, 5 and 7). */
			if (_mb.estimate.queueable && IsSingleTrackPiece(_mb.sel)) {
				return GetString(STR_MOBILE_BUILD_STATUS_TRACK_PIECE_QUEUE, GetTrackPieceIndex(_mb.sel) + 1, std::size(TRACK_PIECE_CYCLE));
			}
			if (_mb.estimate.level_offer) return GetString(STR_MOBILE_BUILD_STATUS_LEVEL_OFFER, _mb.estimate.level_cost);
			/* Shape's first corner: its height, not the estimate of one tile (round 11 design, 1.3). */
			if (_mb.sel.proc == DDSP_MOBILE_SHAPE && WaitsForSecondTap(_mb.sel)) return GetString(STR_MOBILE_SHAPE_STATUS_FIRST, GetMobileShapeHeight(_mb.sel.StartTile()));
			if (_mb.estimate.failed) {
				colour = TextColour::Red;
				return GetString(STR_MOBILE_BUILD_STATUS_ERROR, CapitaliseError(_mb.estimate.error));
			}
			if (_mb.sel.proc == DDSP_BUILD_BRIDGE && WaitsForSecondTap(_mb.sel)) return GetString(STR_MOBILE_BUILD_STATUS_BRIDGE_OTHER_END);
			if (IsSingleTrackPiece(_mb.sel)) return GetString(STR_MOBILE_BUILD_STATUS_TRACK_PIECE, _mb.estimate.cost, GetTrackPieceIndex(_mb.sel) + 1, std::size(TRACK_PIECE_CYCLE));
			if (WaitsForSecondTap(_mb.sel)) return GetString(STR_MOBILE_BUILD_STATUS_TAP_OTHER_END, GetSelectionCostText(_mb.sel, _mb.estimate.cost));
			return GetSelectionCostText(_mb.sel, _mb.estimate.cost);

		case MobileBuildState::Done: {
			if (IsMobileBuildWaiting()) return GetString(STR_MOBILE_BUILD_STATUS_BUILDING);
			/* Corner keeps saying what to do next while its Undo is offered. */
			if (!_mb.brush_status.empty()) {
				if (_mb.brush_error) colour = TextColour::Red;
				return _mb.brush_status;
			}
			std::string money = _mb.done_cost < 0 ? GetString(STR_MOBILE_BUILD_REFUND, -_mb.done_cost) : GetString(STR_JUST_CURRENCY_LONG, _mb.done_cost);
			if (_mb.sel.station && _mb.sel.IsRoadStop()) return GetString(STR_MOBILE_BUILD_STATUS_DONE, money);
			if (_mb.sel.station) return GetString(STR_MOBILE_BUILD_STATUS_BUILT_STATION, money);
			if (_mb.sel.depot) return GetString(STR_MOBILE_BUILD_STATUS_BUILT_DEPOT, money);
			if (_mb.sel.IsWaypoint()) return GetString(STR_MOBILE_BUILD_STATUS_BUILT_WAYPOINT, money);
			if (_mb.sel.IsSignals() || _mb.sel.one_way || _mb.sel.tap_post != nullptr || (!_mb.sel.IsRail() && !_mb.sel.IsRoad())) return GetString(STR_MOBILE_BUILD_STATUS_DONE, money);
			return GetString(STR_MOBILE_BUILD_STATUS_BUILT, _mb.done_tiles, money);
		}

		case MobileBuildState::BridgePicking:
			return GetString(STR_MOBILE_BUILD_STATUS_PICK_BRIDGE, _mb.sel.TileCount());

		default:
			if (!_mb.brush_status.empty()) {
				if (_mb.brush_error) colour = TextColour::Red;
				return _mb.brush_status;
			}
			if (!_mb.message.empty()) {
				colour = TextColour::Red;
				return GetString(STR_MOBILE_BUILD_STATUS_ERROR, CapitaliseError(_mb.message));
			}
			if (_mb.hint == STR_NULL) return {};
			/* When a drag pans the map (gui.mobile_build_drag_pans), the tools that are only dragged start with a tap. */
			if (_settings_client.gui.mobile_build_drag_pans) {
				static const StringID drag_only[] = {
					STR_MOBILE_BUILD_HINT_TRACK, STR_MOBILE_BUILD_HINT_REMOVE_TRACK, STR_MOBILE_BUILD_HINT_DEMOLISH,
					STR_MOBILE_BUILD_HINT_CONVERT, STR_MOBILE_BUILD_HINT_LEVEL, STR_MOBILE_BUILD_HINT_CANAL,
					STR_MOBILE_BUILD_HINT_ROAD, STR_MOBILE_BUILD_HINT_REMOVE_ROAD, STR_MOBILE_BUILD_HINT_CONVERT_ROAD,
					STR_MOBILE_BUILD_HINT_CONVERT_TRAM,
				};
				if (std::ranges::find(drag_only, _mb.hint) != std::end(drag_only)) return GetString(STR_MOBILE_BUILD_HINT_TAP_STRETCH);
			}
			return GetString(_mb.hint);
	}
}

/** @return Whether the selection in review can wait in the queue: paused, and it would build (round 9 design, 7). */
bool MobileBuildCanQueue()
{
	return _mb.state == MobileBuildState::Pending && _mb.estimate.valid && _mb.estimate.queueable && _pause_mode.Any();
}

bool MobileBuildCanConfirm()
{
	/* Water no bridge can cross: the line can't be built (round 9 design, 6). */
	if (_mb.state == MobileBuildState::Pending && std::ranges::any_of(_mb.sel.spans, [](const MobileBridgeSpan &s) { return s.blocked; })) return false;
	if (MobileBuildCanQueue()) return true;
	if (_mb.state == MobileBuildState::Pending && _mb.estimate.level_offer && !IsMobileBuildWaiting()) return true;
	return _mb.state == MobileBuildState::Pending && _mb.estimate.valid && !_mb.estimate.failed && !IsMobileBuildWaiting();
}

/**
 * Style a toolbar's Build button for what confirming does: the kind's word and colour, or Queue (select colour,
 * nothing is spent yet) while paused (round 9 design, 7). Disabled, it's grey like the disabled Cancel.
 * @param confirm The button.
 * @param kind What it does.
 */
void StyleMobileBuildConfirm(NWidgetCore *confirm, MobileBuildKind kind)
{
	if (MobileBuildCanQueue()) {
		confirm->colour = Colours::LightBlue;
		confirm->SetString(STR_MOBILE_BUILD_CONFIRM_QUEUE);
		return;
	}
	if (_mb.state == MobileBuildState::Pending && _mb.estimate.level_offer) {
		/* The station needs flat land: Build levels it first; the status line says what it costs. */
		confirm->colour = Colours::Green;
		confirm->SetString(STR_MOBILE_BUILD_CONFIRM_LEVEL);
		return;
	}
	confirm->colour = !MobileBuildCanConfirm() ? Colours::Grey : ((kind == MobileBuildKind::Build || kind == MobileBuildKind::Change) ? Colours::Green : Colours::Red);
	static const StringID labels[] = {STR_MOBILE_BUILD_CONFIRM_BUILD, STR_MOBILE_BUILD_CONFIRM_REMOVE, STR_MOBILE_BUILD_CONFIRM_DEMOLISH, STR_MOBILE_BUILD_CONFIRM_CONVERT, STR_MOBILE_BUILD_CONFIRM_CHANGE};
	confirm->SetString(labels[to_underlying(kind)]);
}

/** @return How many spans of the pending track line a bridge can cross (each has a chip on the map). */
size_t GetMobileBridgeSpanCount()
{
	return _mb.state == MobileBuildState::Pending ? _mb.sel.spans.size() : 0;
}

/**
 * A span of the pending track line.
 * @param index Which.
 * @return The span, or \c nullptr.
 */
const MobileBridgeSpan *GetMobileBridgeSpan(size_t index)
{
	return index < GetMobileBridgeSpanCount() ? &_mb.sel.spans[index] : nullptr;
}

/**
 * Where a span's chip goes: the screen point above the middle of the span.
 * @param index The span.
 * @param[out] pt The point.
 * @return \c false when the span or the main viewport isn't there.
 */
bool GetMobileBridgeSpanScreenPoint(size_t index, Point &pt)
{
	const MobileBridgeSpan *span = GetMobileBridgeSpan(index);
	const Window *main = GetMainWindow();
	if (span == nullptr || main == nullptr || main->viewport == nullptr) return false;
	TileIndex middle = TileXY((TileX(span->from) + TileX(span->to)) / 2, (TileY(span->from) + TileY(span->to)) / 2);
	pt = TileCentreOnScreen(*main->viewport, middle);
	return true;
}

/** @return Where the handles of the selection in review are on the screen (chips keep clear of them). */
std::vector<Point> GetMobileHandleScreenPoints()
{
	std::vector<Point> points;
	const Window *main = GetMainWindow();
	if (_mb.state != MobileBuildState::Pending || main == nullptr || main->viewport == nullptr) return points;
	for (TileIndex tile : GetHandles()) points.push_back(TileCentreOnScreen(*main->viewport, tile));
	return points;
}

/**
 * A bridge's cost over a span, as the build would charge it (an estimate of the command).
 * @param span The span.
 * @param type The bridge.
 * @return The cost, or -1 when it can't be built.
 */
static Money EstimateSpanBridge(const MobileBridgeSpan &span, BridgeType type)
{
	CommandResultCapture capture(true);
	MobileLinePart part{span.from, span.to, true, type};
	if (_mb.sel.IsRoad()) {
		PostMobileRoadLine({&part, 1}, false);
	} else {
		PostMobileRailLine({&part, 1}, 0, false);
	}
	return capture.failed ? Money(-1) : capture.cost;
}

/**
 * The second line of a span's chip: the bridge's length, speed and cost, or the offer.
 * @param index The span.
 * @return The text.
 */
std::string GetMobileBridgeSpanDetail(size_t index)
{
	const MobileBridgeSpan *span = GetMobileBridgeSpan(index);
	if (span == nullptr) return {};
	if (span->blocked) return GetString(STR_MOBILE_BRIDGE_CHIP_LONGEST, span->longest);
	if (!span->used) return GetString(STR_MOBILE_BRIDGE_CHIP_OFFER_DETAIL);
	const BridgeSpec *spec = GetBridgeSpec(span->bridge_type);
	return GetString(STR_MOBILE_BRIDGE_CHIP_DETAIL, DistanceManhattan(span->from, span->to) + 1, PackVelocity(spec->speed, VehicleType::Train), std::max<Money>(0, EstimateSpanBridge(*span, span->bridge_type)));
}

/**
 * Open a chip's list: the bridges that fit the span, with their speed and cost, then "No bridge here"
 * (round 9 design, 6).
 * @param chip The chip's window.
 * @param widget The chip.
 * @param index The span.
 */
void ShowMobileBridgeSpanList(Window *chip, int widget, size_t index)
{
	const MobileBridgeSpan *span = GetMobileBridgeSpan(index);
	if (span == nullptr || span->blocked) return; // No bridge fits: nothing to choose.
	uint length = DistanceManhattan(span->from, span->to) - 1;
	DropDownList list;
	Dimension icon{};
	for (BridgeType bt = 0; bt < MAX_BRIDGES; bt++) {
		if (CheckBridgeAvailability(bt, length).Succeeded()) icon = maxdim(icon, GetSpriteSize(GetBridgeSpec(bt)->sprite));
	}
	for (BridgeType bt = 0; bt < MAX_BRIDGES; bt++) {
		if (CheckBridgeAvailability(bt, length).Failed()) continue;
		const BridgeSpec *spec = GetBridgeSpec(bt);
		Money cost = EstimateSpanBridge(*span, bt);
		if (cost < 0) continue;
		list.push_back(std::make_unique<DropDownListIconItem>(icon, spec->sprite, spec->pal, GetString(STR_MOBILE_BRIDGE_CHIP_ITEM, spec->material, PackVelocity(spec->speed, VehicleType::Train), cost), bt, false));
	}
	StringID none;
	switch (span->crossing) {
		case MobileCrossing::Water: none = STR_MOBILE_BRIDGE_CHIP_NONE; break;
		case MobileCrossing::Road: none = STR_MOBILE_BRIDGE_CHIP_LEVEL_CROSSING; break;
		case MobileCrossing::Rail: none = STR_MOBILE_BRIDGE_CHIP_FLAT_CROSSING; break;
		default: none = STR_MOBILE_BRIDGE_CHIP_FOLLOW_GROUND; break;
	}
	list.push_back(MakeDropDownListStringItem(none, -1));
	ShowDropDownList(chip, std::move(list), span->used ? static_cast<int>(span->bridge_type) : -1, widget);
}

/**
 * The player picked a bridge for a span, or none: build the line again with it, and remember the pick for the rail
 * type (round 9 design, 6).
 * @param index The span.
 * @param bridge_type The bridge, or -1 for none.
 */
void MobileBuildSetSpanBridge(size_t index, int bridge_type)
{
	if (index >= GetMobileBridgeSpanCount()) return;
	MobileBridgeSpan &span = _mb.sel.spans[index];
	span.used = bridge_type >= 0;
	if (span.used) {
		span.bridge_type = bridge_type;
		if (_mb.sel.IsRail()) _last_bridge_pick[GetMobileRailToolbarType()] = bridge_type;
	}
	RebuildLineParts(_mb.sel);
	_mb.estimate = TrySelection(_mb.sel, true);
	SetState(MobileBuildState::Pending);
}

/** The toolbar's status line was tapped: while paused, that resumes the game (round 9 design, 7; the user's request). */
void MobileBuildStatusClicked()
{
	if (!_pause_mode.Test(PauseMode::Normal) || (_networking && !_network_server)) return;
	Command<Commands::Pause>::Post(PauseMode::Normal, false);
}

/** @return How many constructions wait in the queue. */
size_t GetMobileBuildQueueSize()
{
	return _mobile_build_queue.size();
}

/** @return The summed estimates of the queued constructions. */
Money GetMobileBuildQueueCost()
{
	return _mobile_build_queue_cost;
}

/** Forget the queue (the game ended, or the player cleared it). */
void ClearMobileBuildQueue()
{
	_mobile_build_queue.clear();
	_mobile_build_queue_cost = 0;
	SetWindowDirty(WindowClass::MobileStatus, 0);
	CloseWindowById(WindowClass::MobileBuildQueue, 0);
}

/**
 * Is a tile part of a queued construction (its outline and badge on the map, round 9 design, 7)?
 * @param tile The tile.
 * @param[out] badge Whether the item's number badge goes on this tile (the middle of its area).
 * @return The item's number, 1-based, or 0 when the tile isn't queued.
 */
/**
 * Whether a tile is on a selection's track line, and which piece of it goes there: the test the autorail highlight
 * makes for the selection being dragged (viewport.cpp, IsPartOfAutoLine()), for any selection.
 * @param sel The selection.
 * @param tile The tile.
 * @param[out] dir The line's direction (#HT_DIR_X ... #HT_DIR_VR).
 * @param[out] side For a diagonal line: which of its two pieces (0 or 1).
 * @return \c false when the selection isn't a track line, or the tile isn't on it.
 */
static bool GetSelectionLinePiece(const PendingSelection &sel, TileIndex tile, HighLightStyle &dir, uint &side)
{
	HighLightStyle drag = sel.drawstyle & HT_DRAG_MASK;
	dir = sel.drawstyle & HT_DIR_MASK;
	side = 0;
	TileIndex start = TileVirtXY(sel.selstart.x, sel.selstart.y);
	if (drag == HT_RAIL) return tile == start; // One piece, on its tile.
	if (drag != HT_LINE || !sel.Area().Contains(tile)) return false;
	int px = static_cast<int>(TileX(tile) * TILE_SIZE) - (sel.selstart.x & ~static_cast<int>(TILE_UNIT_MASK));
	int py = static_cast<int>(TileY(tile) * TILE_SIZE) - (sel.selstart.y & ~static_cast<int>(TILE_UNIT_MASK));
	bool on;
	switch (dir) {
		case HT_DIR_X: on = py == 0; break;
		case HT_DIR_Y: on = px == 0; break;
		case HT_DIR_HU: on = px == -py || px == -py - 16; break;
		case HT_DIR_HL: on = px == -py || px == -py + 16; break;
		case HT_DIR_VL: on = px == py || px == py + 16; break;
		case HT_DIR_VR: on = px == py || px == py - 16; break;
		default: return false;
	}
	if (!on) return false;
	if (dir != HT_DIR_X && dir != HT_DIR_Y) side = Delta(Delta(TileX(start), TileX(tile)), Delta(TileY(start), TileY(tile)));
	return side <= 1;
}

/**
 * A tile of a construction queued while paused (round 10 design, 7): only the tiles that change. A track line counts
 * the tiles on the line and says which piece goes there; anything else counts its whole area.
 * @param tile The tile.
 * @param[out] badge Whether the item's number goes on this tile: its first tile.
 * @param[out] dir For a track line: its direction, else #HT_DIR_END.
 * @param[out] side For a diagonal line: which of its two pieces.
 * @return The item's number (1 for the first), or 0 when no queued item covers the tile.
 */
int GetMobileQueueTile(TileIndex tile, bool &badge, HighLightStyle &dir, uint &side)
{
	badge = false;
	dir = HT_DIR_END;
	side = 0;
	for (size_t i = 0; i < _mobile_build_queue.size(); i++) {
		const PendingSelection &sel = _mobile_build_queue[i].sel;
		HighLightStyle drag = sel.drawstyle & HT_DRAG_MASK;
		bool line = (drag == HT_LINE || drag == HT_RAIL) && sel.IsRail() && !sel.station && !sel.depot && !sel.IsSignals() && !sel.tunnel;
		if (line) {
			if (!GetSelectionLinePiece(sel, tile, dir, side)) {
				dir = HT_DIR_END;
				continue;
			}
		} else if (!sel.Area().Contains(tile)) {
			continue;
		}
		badge = tile == TileVirtXY(sel.selstart.x, sel.selstart.y) || (!line && tile == sel.Area().tile && !sel.Area().Contains(TileVirtXY(sel.selstart.x, sel.selstart.y)));
		return static_cast<int>(i + 1);
	}
	return 0;
}

/**
 * A queued construction, for the queue sheet.
 * @param index Which.
 * @param[out] text What it is.
 * @param[out] cost Its estimate.
 * @return \c false when there is no such item.
 */
bool GetMobileBuildQueueItem(size_t index, std::string &text, Money &cost)
{
	if (index >= _mobile_build_queue.size()) return false;
	text = _mobile_build_queue[index].text;
	cost = _mobile_build_queue[index].cost;
	return true;
}

/**
 * Take a construction out of the queue.
 * @param index Which.
 */
void RemoveMobileBuildQueueItem(size_t index)
{
	if (index >= _mobile_build_queue.size()) return;
	_mobile_build_queue_cost -= _mobile_build_queue[index].cost;
	_mobile_build_queue.erase(_mobile_build_queue.begin() + index);
	SetWindowDirty(WindowClass::MobileStatus, 0);
	if (_mobile_build_queue.empty()) {
		CloseWindowById(WindowClass::MobileBuildQueue, 0);
	} else {
		SetWindowDirty(WindowClass::MobileBuildQueue, 0);
	}
}

/**
 * A queued construction runs when the game resumes, and its toolbar may be closed by then: the rail, road and water
 * toolbars place it with their own code, so open the toolbar for it.
 * @param sel The construction.
 * @return The toolbar opened for it, to close again afterwards; \c nullptr when it was open or isn't needed.
 */
static Window *OpenToolbarForReplay(const PendingSelection &sel)
{
	if (sel.tap_post != nullptr || sel.proc == DDSP_MOBILE_SHAPE || GetSelectionToolbar(sel) != nullptr) return nullptr;
	Window *w = nullptr;
	if (sel.IsRail()) {
		w = ShowBuildRailToolbar(static_cast<RailType>(GetMobileRailToolbarType()));
	} else if (sel.IsRoad()) {
		w = ShowBuildRoadToolbar(GetMobileRoadToolbarRoadType());
	} else if (sel.IsWater()) {
		w = ShowBuildDocksToolbar();
	} else if (sel.cls == WindowClass::ScenarioGenerateLandscape) {
		w = ShowTerraformToolbar(nullptr);
	}
	return GetSelectionToolbar(sel) != nullptr ? w : nullptr;
}

/** The game runs again: build the queued constructions in order, and say how it went (round 9 design, 7). */
static void RunMobileBuildQueue()
{
	std::vector<QueuedConstruction> queue = std::move(_mobile_build_queue);
	ClearMobileBuildQueue();
	uint built = 0;
	uint tiles = 0;
	Money cost = 0;
	std::string first_error;
	/* One Undo for the whole queue (round 9 design, 7): offered when every construction that was built can be removed. */
	std::vector<std::pair<PendingSelection, bool>> undos;
	bool undoable = true;
	for (const QueuedConstruction &item : queue) {
		if (item.level_height >= 0) {
			/* A station on uneven ground: level it first. */
			Money level_cost;
			std::string why;
			if (!LevelConstructionGround(item.sel.Area(), item.level_height, level_cost, &why)) {
				if (first_error.empty()) first_error = why;
				continue;
			}
			cost += level_cost;
		}
		UndoPlan plan = PlanUndo(item.sel);
		Window *opened = OpenToolbarForReplay(item.sel);
		BuildResult result = TrySelection(item.sel, false);
		if (opened != nullptr) opened->Close();
		/* Nothing sent at all (its toolbar couldn't be found): not built, whatever else it says. */
		if (!result.failed && !result.valid && !_networking) {
			result.failed = true;
			result.error = GetString(STR_MOBILE_QUEUE_NOT_BUILT);
		}
		if (result.failed) {
			if (first_error.empty()) first_error = result.error;
			continue;
		}
		built++;
		tiles += item.sel.TileCount();
		cost += result.cost;
		PendingSelection undo;
		bool keep_rail;
		if (MakeUndo(item.sel, result, plan, undo, keep_rail)) {
			undos.emplace_back(undo, keep_rail);
		} else {
			undoable = false;
		}
	}
	/* Not while the player is drawing another construction: that keeps its review. */
	if (undoable && !undos.empty() && (_mb.state == MobileBuildState::Idle || _mb.state == MobileBuildState::Done)) {
		_mb.undo = undos.back().first;
		_mb.undo_keep_rail = undos.back().second;
		undos.pop_back();
		_mb.undo_more = std::move(undos);
		_mb.done_tiles = tiles;
		_mb.done_cost = cost;
		_mb.undo_available = false;
		_mb.undo_after_build = IsMobileBuildWaiting();
		if (!_mb.undo_after_build) EstimateUndo();
		SetState(MobileBuildState::Done);
	}
	if (built == queue.size()) {
		ShowMobileQueueResult(GetString(STR_MOBILE_BUILD_QUEUE_DONE, built, cost), false);
	} else {
		ShowMobileQueueResult(GetString(STR_MOBILE_BUILD_QUEUE_PARTLY, built, queue.size(), queue.size() - built, first_error), true);
	}
}

/** Run the queue when the game is unpaused. */
static const IntervalTimer<TimerWindow> _mobile_build_queue_watch = {std::chrono::milliseconds(100), [](auto) {
	if (_mobile_build_queue.empty() || _pause_mode.Any()) return;
	if (_game_mode != GameMode::Normal) {
		ClearMobileBuildQueue();
		return;
	}
	RunMobileBuildQueue();
}};

bool MobileBuildCanCancel()
{
	return _mb.state == MobileBuildState::Pending || _mb.state == MobileBuildState::BridgePicking;
}

bool MobileBuildHasUndo()
{
	return _mb.state == MobileBuildState::Done && _mb.undo_available;
}

Money GetMobileBuildUndoCost()
{
	return _mb.undo_cost;
}

/**
 * Is the tile one of the handles of the pending selection?
 * @param tile The tile.
 * @return \c true for the two ends of a pending selection.
 */
bool IsMobileBuildHandleTile(TileIndex tile)
{
	if (_mb.state != MobileBuildState::Pending && _mb.state != MobileBuildState::BridgePicking) return false;
	if (_mb.sel.station) {
		TileArea ta = _mb.sel.Area();
		uint x = TileX(tile);
		uint y = TileY(tile);
		return (x == TileX(ta.tile) || x == TileX(ta.tile) + ta.w - 1) && (y == TileY(ta.tile) || y == TileY(ta.tile) + ta.h - 1) && ta.Contains(tile);
	}
	if (_mb.sel.depot) return false;
	return tile == _mb.sel.StartTile() || tile == _mb.sel.EndTile();
}

/**
 * Show an error in the toolbar's status line when a reviewed toolbar is open.
 * @param message The error.
 * @return \c true when the error was taken.
 */
bool MobileBuildHandleError(const std::string &message)
{
	if (!IsMobileLayout() || (!IsReviewToolbar(FindWindowByClass(WindowClass::BuildToolbar)) && GetMobileToolbar() == nullptr)) return false;
	_mb.message = message;
	SetMobileBuildDirty();
	return true;
}

/**
 * Reveal the pending selection: when the visible part of the map changed (a sheet opened, the layout changed) and the
 * selection isn't fully inside it any more, scroll so the selection's centre is in the middle of the visible map.
 * Called by the mobile layout pass.
 */
void MobileBuildRevealPending()
{
	static Rect last_map{};
	Rect map = GetMobileVisibleMapRect();
	bool changed = map.left != last_map.left || map.top != last_map.top || map.right != last_map.right || map.bottom != last_map.bottom;
	last_map = map;
	if (!changed || (_mb.state != MobileBuildState::Pending && _mb.state != MobileBuildState::BridgePicking)) return;

	const Window *main = GetMainWindow();
	if (main == nullptr || main->viewport == nullptr) return;
	TileArea ta = _mb.sel.tunnel ? TileArea(_mb.sel.tunnel_start, _mb.sel.tunnel_end) : _mb.sel.Area();
	bool inside = true;
	for (TileIndex corner : {ta.tile, TileAddXY(ta.tile, ta.w - 1, 0), TileAddXY(ta.tile, 0, ta.h - 1), TileAddXY(ta.tile, ta.w - 1, ta.h - 1)}) {
		Point pt = TileCentreOnScreen(*main->viewport, corner);
		if (!map.Contains(pt)) inside = false;
	}
	if (!inside) ScrollMainWindowToTile(TileAddXY(ta.tile, ta.w / 2, ta.h / 2));
}

/** Ends the undo offer after a while. */
static const IntervalTimer<TimerWindow> _undo_timeout = {std::chrono::milliseconds(500), [](auto) {
	static auto done_since = std::chrono::steady_clock::now();
	static MobileBuildState last_state = MobileBuildState::Idle;
	/* Pausing or unpausing changes what can be built ("Not allowed while paused"): estimate again. */
	static bool last_paused = false;
	if (_pause_mode.Any() != last_paused) {
		last_paused = _pause_mode.Any();
		MobileBuildReestimate();
	}
	if (_mb.state != last_state) {
		last_state = _mb.state;
		done_since = std::chrono::steady_clock::now();
	}
	if (_mb.state == MobileBuildState::Done && std::chrono::steady_clock::now() - done_since > UNDO_OFFER_TIME) {
		ClearUndo();
		SetState(MobileBuildState::Idle);
	}
}};

/**
 * Draw the status line of a construction toolbar. Errors start with a warning sign. In the TrueType skins a status
 * of the form "Track: 3 tiles · £450" is two lines, each cut with "…": the tool, then the rest in text.secondary
 * (round 10 design, 4). Otherwise the text wraps onto at most two lines.
 * @param r The status widget.
 * @param tools_hidden A sheet hides the tools: say so instead.
 */
void DrawMobileToolbarStatus(const Rect &r, bool tools_hidden)
{
	TextColour colour;
	std::string status = GetMobileBuildStatus(colour);
	if (tools_hidden) {
		colour = TextColour::Black;
		status = GetString(STR_MOBILE_BUILD_TOOLS_HIDDEN);
	}
	Rect tr = r.Shrink(WidgetDimensions::scaled.framerect);
	if (colour == TextColour::Red) tr = DrawMobileStatusWarning(tr, r);
	int line = GetCharacterHeight(FontSize::Normal);
	/* The second line starts at a line break if there is one ("Station: 2 × 5 · £3,800" / "Drag a corner to resize"),
	 * else after the tool's name. */
	size_t cut = status.find('\n');
	size_t skip = 1;
	if (cut == std::string::npos) {
		cut = status.find(": ");
		skip = 2;
	}
	if (cut != std::string::npos && colour != TextColour::Red && MobileSkinOneSurface()) {
		int top = CentreBounds(r.top, r.bottom + 1, 2 * line);
		DrawString(tr.left, tr.right, top, status.substr(0, cut), colour, AlignmentH::Start, false, MobileBoldFont()); // Bold (round 10 design, 9.2).
		DrawString(tr.left, tr.right, top + line, status.substr(cut + skip), MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Black));
		return;
	}
	int lines_height = std::min<int>(tr.Height(), line * 2);
	tr.top = CentreBounds(r.top, r.bottom, std::min(lines_height, GetStringHeight(status, tr.Width())));
	DrawStringMultiLineWithClipping(tr.WithHeight(lines_height), status, colour);
}

/**
 * How a tile of the pending line's bridge spans is outlined (round 9 design, 6): a bridge in select, an offered
 * crossing dashed in amber, a span no bridge can cross in red.
 * @param tile The tile.
 * @return 1 for a bridge, 2 for an offer, 3 for a blocked span; 0 when the tile is in no span.
 */
int GetMobileBridgeSpanTile(TileIndex tile)
{
	if (_mb.state != MobileBuildState::Pending && _mb.state != MobileBuildState::BridgePicking) return 0;
	for (const MobileBridgeSpan &s : _mb.sel.spans) {
		if (!TileArea(s.from, s.to).Contains(tile)) continue;
		return s.blocked ? 3 : (s.used ? 1 : 2);
	}
	return 0;
}

/**
 * A long press on a queued construction, with no tool active: ask "Remove from queue?" (round 10 design, 7).
 * @param tile The tile under the finger.
 * @return \c true when the question was asked.
 */
bool MobileBuildAskRemoveQueued(TileIndex tile)
{
	if ((_thd.place_mode & HT_DRAG_MASK) != HT_NONE || _mobile_build_queue.empty()) return false;
	bool badge;
	HighLightStyle dir;
	uint side;
	int number = GetMobileQueueTile(tile, badge, dir, side);
	if (number == 0) return false;
	static size_t asked;
	asked = static_cast<size_t>(number - 1);
	ShowQuery(GetEncodedString(STR_MOBILE_QUEUE_REMOVE_CAPTION, number), GetEncodedString(STR_MOBILE_QUEUE_REMOVE_QUERY, _mobile_build_queue[asked].text), nullptr, [](Window *, bool yes) {
		if (yes) RemoveMobileBuildQueueItem(asked);
	}, false, STR_MOBILE_QUEUE_REMOVE);
	return true;
}

/**
 * Does a queued construction overlap an earlier one? It may then fail when the queue runs (round 10 design, 7).
 * @param index The construction.
 * @return The earlier one's number (1 for the first), or 0 for none.
 */
int GetMobileQueueOverlap(size_t index)
{
	if (index >= _mobile_build_queue.size()) return 0;
	TileArea a = _mobile_build_queue[index].sel.Area();
	for (size_t i = 0; i < index; i++) {
		if (a.Intersects(_mobile_build_queue[i].sel.Area())) return static_cast<int>(i + 1);
	}
	return 0;
}

/**
 * The Shape in review or being chosen (round 11 design, 1.3).
 * @param[out] area Its area.
 * @param[out] pending Whether the area is chosen (it waits for Build); \c false while it is dragged or waits for its second corner.
 * @return The Shape, or \c nullptr when there is none.
 */
const MobileShape *GetMobileShapeSelection(TileArea &area, bool &pending)
{
	if (_mb.sel.proc != DDSP_MOBILE_SHAPE) return nullptr;
	if (_mb.state != MobileBuildState::Pending && _mb.state != MobileBuildState::Dragging) return nullptr;
	area = _mb.sel.Area();
	pending = _mb.state == MobileBuildState::Pending && !WaitsForSecondTap(_mb.sel);
	return &_mb.sel.shape;
}

/**
 * The Shape in review, to change its choices (the picker).
 * @return The Shape, or \c nullptr when none waits for Build.
 */
MobileShape *GetMobileShapePending()
{
	if (_mb.sel.proc != DDSP_MOBILE_SHAPE || _mb.state != MobileBuildState::Pending) return nullptr;
	return &_mb.sel.shape;
}

/**
 * The levelling a construction in review offers, for its preview on the map (round 11 design, 1.6).
 * @param[out] area The construction's tiles.
 * @param[out] height The height levelling gives them.
 * @return Whether levelling is offered.
 */
bool GetMobileLevelPreview(TileArea &area, int &height)
{
	if (_mb.state != MobileBuildState::Pending || !_mb.estimate.level_offer || _mb.estimate.level_height < 0) return false;
	area = _mb.sel.Area();
	height = _mb.estimate.level_height;
	return true;
}

/**
 * Start an error with a capital letter, as the status line shows it, for windows outside the review flow.
 * @param text The error.
 * @return The error, capitalised.
 */
std::string MobileCapitaliseError(std::string text)
{
	return CapitaliseError(std::move(text));
}

/**
 * Brush's status line, shown while no construction is in review (round 11 design, 1.4).
 * @param status The text, two lines; empty for the tool's hint.
 * @param error Whether it is a warning.
 */
void SetMobileBrushStatus(std::string status, bool error)
{
	if (status == _mb.brush_status && error == _mb.brush_error) return;
	_mb.brush_status = std::move(status);
	_mb.brush_error = error;
	SetMobileBuildDirty();
}

/**
 * A Brush stroke ended: offer Undo for it, as for a construction (round 11 design, 1.4: "Undo · £540").
 * @param toolbar The Landscaping toolbar.
 * @param area The tiles the stroke covered.
 * @param restore The heights its corners had before.
 * @param cost What it cost.
 * @param tiles How many tiles it painted.
 */
void MobileBuildBrushDone(const Window *toolbar, const TileArea &area, std::vector<MobileShapeCorner> &&restore, Money cost, uint tiles)
{
	_mb.brush_status.clear();
	_mb.brush_error = false;
	if (toolbar == nullptr || restore.empty()) {
		SetMobileBuildDirty();
		return;
	}
	PendingSelection sel;
	sel.cls = toolbar->window_class;
	sel.num = toolbar->window_number;
	sel.proc = DDSP_MOBILE_SHAPE;
	SetSelectionArea(sel, area.tile, TileAddXY(area.tile, area.w - 1, area.h - 1));
	_mb.sel = sel;
	_mb.done_tiles = tiles;
	_mb.done_cost = cost;
	_mb.undo = sel;
	_mb.undo.shape.restore = std::move(restore);
	_mb.undo_keep_rail = false;
	_mb.undo_more.clear();
	_mb.undo_available = false;
	_mb.undo_after_build = IsMobileBuildWaiting();
	if (!_mb.undo_after_build) EstimateUndo();
	SetState(MobileBuildState::Done);
}

/**
 * Is a tile part of the station the footprint in review joins? It is outlined white with the new tiles, so they read
 * as one station (round 11 design, 2.1).
 * @param tile The tile.
 * @return Whether to outline it.
 */
bool IsMobileJoinedStationTile(TileIndex tile)
{
	if (_mb.state != MobileBuildState::Pending || !IsStationPending() || !IsTileType(tile, TileType::Station)) return false;
	StationID join = GetMobileStationJoinShown();
	return join != NEW_STATION && join != StationID::Invalid() && GetStationIndex(tile) == join;
}

/**
 * The Undo button's label: which way the money goes, since undoing terraforming costs money too (round 12 design, 1.2).
 * @param cost What undoing costs; negative for money back.
 * @return "Undo · costs £2,992", "Undo · +£40", or "Undo" when it's less than £1 either way.
 */
std::string GetMobileUndoLabel(Money cost)
{
	if (cost >= 1) return GetString(STR_MOBILE_BUILD_UNDO, cost);
	if (cost <= -1) return GetString(STR_MOBILE_BUILD_UNDO_REFUND, -cost);
	return GetString(STR_MOBILE_BUILD_UNDO_FREE);
}

/**
 * A queued construction's orientation arrow, drawn after its text.
 * @param index Which.
 * @param[out] arrow 0 along ↗, 1 along ↘, -1 none.
 * @param[out] after The text after the arrow.
 */
void GetMobileBuildQueueArrow(size_t index, int &arrow, std::string &after)
{
	arrow = -1;
	after.clear();
	if (index >= _mobile_build_queue.size()) return;
	arrow = _mobile_build_queue[index].arrow;
	after = _mobile_build_queue[index].after;
}
