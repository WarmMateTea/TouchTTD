/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_terraform.cpp Shaping the land in the mobile layout (round 11 design, 1): the heights view, and Shape,
 * which levels, raises or lowers an area with a preview and one Undo.
 *
 * Shape is built from the game's own one-corner terraform command, so multiplayer stays compatible. The plan is worked
 * out first in a model of the corner heights that repeats what that command does (#TerraformTileHeight(): a corner
 * moved more than one level from a neighbour drags the neighbour along), so the steps can be sent at once and the
 * preview and estimate need no command at all.
 */

#include "stdafx.h"
#include "mobile_terraform.h"
#include "mobile_build.h"
#include "mobile_gui.h"
#include "mobile_skin.h"
#include "mobile_toolbar.h"
#include "command_func.h"
#include "terraform_cmd.h"
#include "company_base.h"
#include "company_func.h"
#include "tile_cmd.h"
#include "tile_map.h"
#include "map_func.h"
#include "landscape.h"
#include "bridge_map.h"
#include "tunnel_map.h"
#include "texteff.hpp"
#include "economy_func.h"
#include "settings_type.h"
#include "strings_func.h"
#include "window_gui.h"
#include "window_func.h"
#include "viewport_func.h"
#include "tilehighlight_func.h"
#include "zoom_func.h"
#include "gfx_func.h"
#include "blitter/factory.hpp"
#include "openttd.h"
#include "core/backup_type.hpp"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "widgets/mobile_widget.h"
#include "landscape.h"
#include "console_func.h"

#include "table/strings.h"

#include <map>
#include <set>
#include <unordered_set>

#include "safeguards.h"

/**
 * The height Shape gives a tile: its lowest corner, as the heights view colours it.
 * @param tile The tile.
 * @return The height.
 */
uint GetMobileShapeHeight(TileIndex tile)
{
	return GetTileZ(tile);
}

/** Corner heights while a plan is worked out: the changed ones, over the map's. */
using ShapeHeights = std::unordered_map<TileIndex, int>;

static int GetShapeHeight(const ShapeHeights &heights, TileIndex corner)
{
	auto it = heights.find(corner);
	return it != heights.end() ? it->second : TileHeight(corner);
}

/**
 * Move one corner in the model, as #TerraformTileHeight() does on the map: neighbours more than one level away follow.
 * @param base The model so far.
 * @param frozen Corners that must not move (they belong to a tile that can't change).
 * @param[in,out] step The corners this step changes, with their new heights.
 * @param corner The corner.
 * @param height Its new height.
 * @param[out] error Why it can't move; INVALID_STRING_ID when a frozen corner is in the way.
 * @return Whether it can move.
 */
static bool MoveShapeCorner(const ShapeHeights &base, const std::unordered_set<TileIndex> &frozen, std::map<TileIndex, int> &step, TileIndex corner, int height, StringID &error)
{
	if (height < 0) {
		error = STR_ERROR_ALREADY_AT_SEA_LEVEL;
		return false;
	}
	if (height > _settings_game.construction.map_height_limit) {
		error = STR_ERROR_TOO_HIGH;
		return false;
	}
	uint x = TileX(corner);
	uint y = TileY(corner);
	if (!_settings_game.construction.freeform_edges && (x <= 1 || y <= 1 || x >= Map::MaxX() - 1 || y >= Map::MaxY() - 1)) {
		error = STR_ERROR_TOO_CLOSE_TO_EDGE_OF_MAP;
		return false;
	}
	if (frozen.contains(corner)) {
		error = INVALID_STRING_ID;
		return false;
	}
	step[corner] = height;
	for (DiagDirection dir : EnumRange(DiagDirection::End)) {
		TileIndex neighbour = AddTileIndexDiffCWrap(corner, TileIndexDiffCByDiagDir(dir));
		if (neighbour == INVALID_TILE) continue;
		auto it = step.find(neighbour);
		int r = it != step.end() ? it->second : GetShapeHeight(base, neighbour);
		int diff = height - r;
		if (std::abs(diff) > 1) {
			diff += diff < 0 ? 1 : -1;
			if (!MoveShapeCorner(base, frozen, step, neighbour, r + diff, error)) return false;
		}
	}
	return true;
}

/**
 * Can a tile take the heights the model gives its corners? The same checks as #CmdTerraformLand() makes of each tile,
 * tested once with the final heights.
 * @param tile The tile.
 * @param heights The model.
 * @return The cost of changing it (clearing trees, a foundation...), or why it can't.
 */
static CommandCost TestShapeTile(TileIndex tile, const ShapeHeights &heights)
{
	if (IsTileType(tile, TileType::Void)) return CommandCost();
	/* Water stays, and the land around it: a coast moved by Shape would flood or drain (round 11 design, 1.3). */
	if (IsTileType(tile, TileType::Water)) return CommandCost(STR_ERROR_CAN_T_BUILD_ON_WATER);

	int z_n = GetShapeHeight(heights, tile);
	int z_w = GetShapeHeight(heights, tile + TileDiffXY(1, 0));
	int z_s = GetShapeHeight(heights, tile + TileDiffXY(1, 1));
	int z_e = GetShapeHeight(heights, tile + TileDiffXY(0, 1));
	int z_min = std::min({z_n, z_w, z_s, z_e});
	int z_max = std::max({z_n, z_w, z_s, z_e});
	Slope tileh = z_max > z_min + 1 ? SLOPE_STEEP : SLOPE_FLAT;
	if (z_w > z_min) tileh |= SLOPE_W;
	if (z_s > z_min) tileh |= SLOPE_S;
	if (z_e > z_min) tileh |= SLOPE_E;
	if (z_n > z_min) tileh |= SLOPE_N;

	if (IsBridgeAbove(tile)) {
		int bridge_height = GetBridgeHeight(GetSouthernBridgeEnd(tile));
		if (bridge_height <= z_max) return CommandCost(STR_ERROR_MUST_DEMOLISH_BRIDGE_FIRST);
		if (bridge_height > z_min + _settings_game.construction.max_bridge_height) return CommandCost(STR_ERROR_BRIDGE_TOO_HIGH_AFTER_LOWER_LAND);
	}
	if (z_min < static_cast<int>(GetTileZ(tile)) && IsTunnelInWay(tile, z_min)) return CommandCost(STR_ERROR_EXCAVATION_WOULD_DAMAGE);

	Backup<CompanyID> cur_company(_current_company, _local_company);
	CommandCost cost = _tile_type_procs[GetTileType(tile)]->terraform_tile_proc(tile, {DoCommandFlag::Auto, DoCommandFlag::ForceClearTile, DoCommandFlag::NoModifyTownRating}, z_min, tileh);
	cur_company.Restore();
	return cost;
}

/**
 * What a tile that stays is, for "2 stay (house)".
 * @param tile The tile.
 * @return Its name.
 */
static StringID GetShapeStayName(TileIndex tile)
{
	switch (GetTileType(tile)) {
		case TileType::House: return STR_MOBILE_SHAPE_STAY_HOUSE;
		case TileType::Industry: return STR_MOBILE_SHAPE_STAY_INDUSTRY;
		case TileType::Station: return STR_MOBILE_SHAPE_STAY_STATION;
		case TileType::Water: return STR_MOBILE_SHAPE_STAY_WATER;
		case TileType::Railway: return STR_MOBILE_SHAPE_STAY_TRACK;
		case TileType::Road: return STR_MOBILE_SHAPE_STAY_ROAD;
		case TileType::TunnelBridge: return STR_MOBILE_SHAPE_STAY_BRIDGE;
		default: return STR_MOBILE_SHAPE_STAY_OTHER;
	}
}

/**
 * The four tiles around a corner: the tiles it is a corner of.
 * @param corner The corner.
 * @param[out] tiles The tiles, up to four.
 * @return How many there are.
 */
static uint GetTilesAroundCorner(TileIndex corner, std::array<TileIndex, 4> &tiles)
{
	uint x = TileX(corner);
	uint y = TileY(corner);
	uint n = 0;
	tiles[n++] = corner;
	if (x > 0) tiles[n++] = TileXY(x - 1, y);
	if (y > 0) tiles[n++] = TileXY(x, y - 1);
	if (x > 0 && y > 0) tiles[n++] = TileXY(x - 1, y - 1);
	return n;
}

/**
 * Work out a Shape: the heights it gives the area's corners, the terraform steps that get there (with the land around
 * the area sloping into it as the game requires), what can't change, and the estimate.
 * @param area_in The area.
 * @param shape What to do with it.
 * @param[out] plan The plan.
 */
void PlanMobileShape(const TileArea &area_in, const MobileShape &shape, MobileShapePlan &plan)
{
	plan = {};
	/* The tiles of the area, within the map (its last row and column have no tiles of their own). */
	uint x0 = std::min<uint>(TileX(area_in.tile), Map::MaxX() - 1);
	uint y0 = std::min<uint>(TileY(area_in.tile), Map::MaxY() - 1);
	uint x1 = std::min<uint>(x0 + std::max<uint>(area_in.w, 1) - 1, Map::MaxX() - 1);
	uint y1 = std::min<uint>(y0 + std::max<uint>(area_in.h, 1) - 1, Map::MaxY() - 1);

	std::map<uint, uint> count;
	for (uint y = y0; y <= y1; y++) {
		for (uint x = x0; x <= x1; x++) count[GetMobileShapeHeight(TileXY(x, y))]++;
	}
	plan.lowest = count.begin()->first;
	plan.highest = count.rbegin()->first;
	plan.common = std::ranges::max_element(count, {}, [](const auto &p) { return p.second; })->first;

	/* The height each corner should get. */
	std::vector<std::pair<TileIndex, int>> targets;
	int limit = _settings_game.construction.map_height_limit;
	if (!shape.restore.empty()) {
		for (const MobileShapeCorner &c : shape.restore) targets.emplace_back(c.corner, c.height);
	} else {
		if (shape.action == MobileShapeAction::Level) {
			switch (shape.level) {
				case MobileShapeLevel::Lowest: plan.target = plan.lowest; break;
				case MobileShapeLevel::Highest: plan.target = plan.highest; break;
				case MobileShapeLevel::Pick: plan.target = shape.picked >= 0 ? shape.picked : plan.common; break;
				default: plan.target = plan.common; break;
			}
		}
		/* Smooth: passes over the area's corners, each moving a corner at most one step toward the average of its four
		 * neighbours (round 11 design, 1.3). The corners around the area are read, not moved. */
		ShapeHeights smooth;
		if (shape.action == MobileShapeAction::Smooth) {
			for (uint pass = 0; pass < std::max<uint>(shape.passes, 1); pass++) {
				ShapeHeights next = smooth;
				for (uint y = y0; y <= y1 + 1; y++) {
					for (uint x = x0; x <= x1 + 1; x++) {
						TileIndex corner = TileXY(x, y);
						int h = GetShapeHeight(smooth, corner);
						int sum = 0, n = 0;
						for (DiagDirection dir : EnumRange(DiagDirection::End)) {
							TileIndex neighbour = AddTileIndexDiffCWrap(corner, TileIndexDiffCByDiagDir(dir));
							if (neighbour == INVALID_TILE) continue;
							sum += GetShapeHeight(smooth, neighbour);
							n++;
						}
						if (n == 0) continue;
						/* Compare 2 * n * h with 2 * sum to stay in integers: more than half a level away moves a step. */
						if (2 * sum > 2 * n * h + n) next[corner] = h + 1;
						else if (2 * sum < 2 * n * h - n) next[corner] = h - 1;
					}
				}
				smooth = std::move(next);
			}
		}
		for (uint y = y0; y <= y1 + 1; y++) {
			for (uint x = x0; x <= x1 + 1; x++) {
				TileIndex corner = TileXY(x, y);
				int h = TileHeight(corner);
				int t = h;
				switch (shape.action) {
					case MobileShapeAction::Level: t = plan.target; break;
					case MobileShapeAction::Raise: t = std::min(h + 1, limit); break;
					case MobileShapeAction::Lower: t = std::max(h - 1, 0); break;
					case MobileShapeAction::Smooth: t = Clamp(GetShapeHeight(smooth, corner), 0, limit); break;
				}
				targets.emplace_back(corner, t);
			}
		}
	}

	/* Move the corners in the model; a tile that can't take its new heights stays, its corners frozen, and the model
	 * is worked out again without them. A few rounds settle it. */
	std::unordered_set<TileIndex> frozen;
	std::unordered_set<TileIndex> stay;
	ShapeHeights heights;
	std::vector<std::vector<TileIndex>> step_corners;
	std::unordered_map<TileIndex, Money> tile_cost;
	for (int round = 0; round < 8; round++) {
		heights.clear();
		plan.steps.clear();
		step_corners.clear();
		plan.error = INVALID_STRING_ID;
		std::unordered_set<TileIndex> blocked;
		bool progress = true;
		for (int pass = 0; progress && pass < 2 * (limit + 2); pass++) {
			progress = false;
			for (const auto &[corner, target] : targets) {
				if (blocked.contains(corner)) continue;
				int now = GetShapeHeight(heights, corner);
				if (now == target) continue;
				bool up = target > now;
				std::map<TileIndex, int> step;
				StringID error = INVALID_STRING_ID;
				if (!MoveShapeCorner(heights, frozen, step, corner, now + (up ? 1 : -1), error)) {
					blocked.insert(corner);
					if (error != INVALID_STRING_ID && plan.error == INVALID_STRING_ID) plan.error = error;
					continue;
				}
				std::vector<TileIndex> moved;
				for (const auto &[c, h] : step) {
					heights[c] = h;
					moved.push_back(c);
				}
				plan.steps.emplace_back(corner, up);
				step_corners.push_back(std::move(moved));
				progress = true;
			}
		}

		/* Test every tile with a changed corner. */
		std::set<TileIndex> touched;
		for (const auto &[corner, h] : heights) {
			if (h == static_cast<int>(TileHeight(corner))) continue;
			std::array<TileIndex, 4> around;
			uint n = GetTilesAroundCorner(corner, around);
			for (uint i = 0; i < n; i++) touched.insert(around[i]);
		}
		bool new_stay = false;
		tile_cost.clear();
		for (TileIndex t : touched) {
			if (stay.contains(t)) continue;
			CommandCost cost = TestShapeTile(t, heights);
			if (cost.Succeeded()) {
				tile_cost[t] = cost.GetCost();
				continue;
			}
			stay.insert(t);
			if (plan.stay_what == INVALID_STRING_ID) plan.stay_what = GetShapeStayName(t);
			for (TileIndex c : {t, t + TileDiffXY(1, 0), t + TileDiffXY(1, 1), t + TileDiffXY(0, 1)}) frozen.insert(c);
			new_stay = true;
		}
		if (!new_stay) break;
	}

	for (const auto &[corner, target] : targets) {
		if (GetShapeHeight(heights, corner) != target) plan.unreached++;
	}

	/* What each tile does. */
	for (const auto &[corner, h] : heights) {
		int change = h - static_cast<int>(TileHeight(corner));
		if (change == 0) continue;
		plan.original.push_back({corner, static_cast<uint8_t>(TileHeight(corner))});
		std::array<TileIndex, 4> around;
		uint n = GetTilesAroundCorner(corner, around);
		for (uint i = 0; i < n; i++) {
			if (IsTileType(around[i], TileType::Void)) continue;
			MobileShapeTile &st = plan.tiles[around[i]];
			st.net += change;
			if (std::abs(change) > std::abs(st.change)) st.change = change;
		}
	}
	for (TileIndex t : stay) plan.tiles[t].stay = true;
	for (const auto &[t, st] : plan.tiles) {
		if (st.stay) {
			plan.stay++;
		} else if (st.net > 0 || (st.net == 0 && st.change > 0)) {
			plan.up++;
		} else if (st.net < 0 || st.change < 0) {
			plan.down++;
		}
	}

	/* The estimate: each step costs its corners, and each tile it touches is cleared again (free on bare land). */
	std::unordered_set<TileIndex> charged;
	/* The worst case: every tile a lowering step touched turned to rocks (the game decides at random, as it builds),
	 * and each later step touching it pays to clear rocks. */
	std::unordered_set<TileIndex> maybe_rocks;
	Money extra_max = 0;
	for (size_t si = 0; si < step_corners.size(); si++) {
		const std::vector<TileIndex> &moved = step_corners[si];
		plan.corner_changes += static_cast<uint>(moved.size());
		plan.cost += _price[Price::Terraform] * static_cast<int64_t>(moved.size());
		std::set<TileIndex> dirty;
		for (TileIndex c : moved) {
			std::array<TileIndex, 4> around;
			uint n = GetTilesAroundCorner(c, around);
			for (uint i = 0; i < n; i++) dirty.insert(around[i]);
		}
		for (TileIndex t : dirty) {
			auto it = tile_cost.find(t);
			if (it == tile_cost.end()) continue;
			bool cleared_once = IsTileType(t, TileType::Clear) || IsTileType(t, TileType::Trees);
			bool charged_now = charged.insert(t).second || !cleared_once;
			if (charged_now) plan.cost += it->second;
			if (maybe_rocks.contains(t) && cleared_once) extra_max += _price[Price::ClearRocks] - (charged_now ? it->second : Money(0));
		}
		/* Lowering may leave rocks on the tiles it touched. */
		if (!plan.steps[si].second) {
			for (TileIndex t : dirty) {
				if (tile_cost.contains(t) && (IsTileType(t, TileType::Clear) || IsTileType(t, TileType::Trees))) maybe_rocks.insert(t);
			}
		}
	}
	plan.cost_max = plan.cost + std::max<Money>(extra_max, 0);

	if (const Company *c = Company::GetIfValid(_local_company); c != nullptr && GB(c->terraform_limit, 16, 16) < plan.corner_changes) {
		plan.error = STR_ERROR_TERRAFORM_LIMIT_REACHED;
	}
}

/**
 * Shape the land: work the plan out on the map as it is now and send its steps. Under a #CommandResultCapture this
 * builds (or is refused while paused) like any construction; one cost text shows for all of it.
 * @param area The area.
 * @param shape What to do.
 * @param cost_text Show the cost over the area (Brush shows one for its whole stroke instead).
 */
void PostMobileShape(const TileArea &area, const MobileShape &shape, bool cost_text)
{
	MobileShapePlan plan;
	PlanMobileShape(area, shape, plan);
	MobileBuildTrace(fmt::format("shape post: restore {} steps {} unreached {} error {}", shape.restore.size(), plan.steps.size(), plan.unreached, plan.error.base()));
	{
		AutoRestoreBackup quiet(_mobile_quiet_costs, true);
		for (const auto &[corner, up] : plan.steps) {
			Command<Commands::TerraformLand>::Post(up ? STR_ERROR_CAN_T_RAISE_LAND_HERE : STR_ERROR_CAN_T_LOWER_LAND_HERE, corner, SLOPE_N, up);
		}
	}
	if (const CommandResultCapture *c = CommandResultCapture::active; cost_text && c != nullptr && !c->estimate_only && c->cost != 0) {
		TileIndex centre = TileAddXY(area.tile, area.w / 2, area.h / 2);
		int x = TileX(centre) * TILE_SIZE + TILE_SIZE / 2;
		int y = TileY(centre) * TILE_SIZE + TILE_SIZE / 2;
		ShowCostOrIncomeAnimation(x, y, GetSlopePixelZ(x, y), c->cost);
	}
}

/**
 * Levelling for a construction that needs flat land (a station, an airport, headquarters, an industry): to the height
 * most of its corners have, the least earth to move (round 11 design, 1.6).
 * @param area The construction's tiles.
 * @return The offer.
 */
MobileLevelOffer PlanMobileLevelling(const TileArea &area)
{
	MobileLevelOffer offer;
	uint x0 = TileX(area.tile), y0 = TileY(area.tile);
	uint x1 = std::min<uint>(x0 + area.w, Map::MaxX()), y1 = std::min<uint>(y0 + area.h, Map::MaxY());
	std::map<uint, uint> count;
	for (uint y = y0; y <= y1; y++) {
		for (uint x = x0; x <= x1; x++) count[TileHeight(TileXY(x, y))]++;
	}
	if (count.size() <= 1) return offer;
	offer.needed = true;
	offer.height = std::ranges::max_element(count, {}, [](const auto &p) { return p.second; })->first;

	MobileShape shape;
	shape.action = MobileShapeAction::Level;
	shape.level = MobileShapeLevel::Pick;
	shape.picked = offer.height;
	MobileShapePlan plan;
	PlanMobileShape(area, shape, plan);
	offer.cost = plan.cost;
	if (plan.unreached > 0) {
		/* Never a bare "Flat land required": say what is in the way (round 11 design, 1.6). */
		if (plan.stay_what != INVALID_STRING_ID) {
			offer.why = GetString(STR_MOBILE_LEVEL_IN_THE_WAY, plan.stay_what);
		} else {
			offer.why = GetString(plan.error != INVALID_STRING_ID ? plan.error : STR_ERROR_FLAT_LAND_REQUIRED);
		}
		return offer;
	}
	if (plan.error == STR_ERROR_TERRAFORM_LIMIT_REACHED) {
		offer.why = GetString(plan.error);
		return offer;
	}
	offer.possible = true;
	return offer;
}

/**
 * Level a construction's ground, as #PlanMobileLevelling() planned it: Shape's steps, sent at once.
 * @param area The construction's tiles.
 * @param height The height.
 */
void PostMobileLevelling(const TileArea &area, int height)
{
	MobileShape shape;
	shape.action = MobileShapeAction::Level;
	shape.level = MobileShapeLevel::Pick;
	shape.picked = height;
	PostMobileShape(area, shape);
}

/**
 * A construction outside the review flow (headquarters, an industry) that failed for want of flat land: offer to level
 * it, or say what is in the way (round 11 design, 1.6). Follows Settings › Phone › "Offer to level the ground".
 * @param area The construction's tiles.
 * @param[in,out] error Its error; replaced by what is in the way when levelling can't help.
 * @param[out] offer The levelling.
 * @return Whether levelling is offered.
 */
bool MobileOfferLevelling(const TileArea &area, std::string &error, MobileLevelOffer &offer)
{
	offer = {};
	if (!_settings_client.gui.mobile_level_for_stations) return false;
	offer = PlanMobileLevelling(area);
	if (!offer.needed) return false;
	if (!offer.possible) {
		error = offer.why;
		return false;
	}
	if (MobileBuildUnaffordable(offer.cost, error)) return false;
	SetMobileLevelPreview(area, offer.height);
	return true;
}

/**
 * Level a construction's ground now (headquarters, an industry), before building it.
 * @param area The construction's tiles.
 * @param height The height.
 * @return Whether it worked (in multiplayer: whether it was sent).
 */
bool LevelMobileGround(const TileArea &area, int height)
{
	CommandResultCapture capture(false);
	PostMobileLevelling(area, height);
	return !capture.failed;
}

/* --- Preview --- */

/** The pending Shape's plan, kept while nothing about it changes. */
static struct {
	bool valid = false; ///< The plan is for the pending selection as it is.
	TileArea area; ///< The area it was worked out for.
	MobileShapeAction action{}; ///< The action.
	MobileShapeLevel level{}; ///< The level choice.
	int picked = -1; ///< The picked height.
	uint8_t passes = 1; ///< Smooth's passes.
	MobileShapePlan plan; ///< The plan.
} _shape_preview;

/** Work the preview out again at the next look (the pending Shape was estimated again: the land may have changed). */
static uint _preview_generation = 0; ///< Counts the invalidations: a cached plan made before one is worked out again.

void InvalidateMobileShapePreview()
{
	_shape_preview.valid = false;
	_preview_generation++;
}

/**
 * The plan of the Shape in review, for its preview.
 * @return The plan, or \c nullptr when no Shape is in review.
 */
const MobileShapePlan *GetMobileShapePreview()
{
	TileArea area;
	bool pending;
	const MobileShape *shape = GetMobileShapeSelection(area, pending);
	if (shape == nullptr || !pending) return nullptr;
	if (!_shape_preview.valid || _shape_preview.area.tile != area.tile || _shape_preview.area.w != area.w || _shape_preview.area.h != area.h ||
			_shape_preview.action != shape->action || _shape_preview.level != shape->level || _shape_preview.picked != shape->picked || _shape_preview.passes != shape->passes) {
		PlanMobileShape(area, *shape, _shape_preview.plan);
		_shape_preview.area = area;
		_shape_preview.action = shape->action;
		_shape_preview.level = shape->level;
		_shape_preview.picked = shape->picked;
		_shape_preview.passes = shape->passes;
		_shape_preview.valid = true;
	}
	return &_shape_preview.plan;
}

/** The levelling a construction in review offers, kept while it doesn't change (round 11 design, 1.6). */
static struct {
	TileArea area; ///< The construction's tiles.
	int height = -1; ///< The height.
	uint generation = 0; ///< #_preview_generation when it was worked out.
	MobileShapePlan plan; ///< The plan.
} _level_preview;

/**
 * The plan of the levelling a construction in review offers ("Level & build"), for its preview.
 * @param[out] area The construction's tiles.
 * @return The plan, or \c nullptr when no levelling is offered.
 */
static struct {
	bool on = false; ///< A construction outside the review flow offers levelling.
	TileArea area; ///< Its tiles.
	int height = 0; ///< The height.
} _level_preview_other;

/**
 * Show the levelling a construction outside the review flow offers (headquarters, an industry).
 * @param area Its tiles.
 * @param height The height.
 */
void SetMobileLevelPreview(const TileArea &area, int height)
{
	_level_preview_other = {true, area, height};
	InvalidateMobileShapePreview();
	MarkWholeScreenDirty();
}

/** Stop showing a levelling offer of a construction outside the review flow. */
void ClearMobileLevelPreview()
{
	if (!_level_preview_other.on) return;
	_level_preview_other.on = false;
	MarkWholeScreenDirty();
}

static const MobileShapePlan *GetMobileLevelPreviewPlan(TileArea &area)
{
	int height;
	if (!GetMobileLevelPreview(area, height)) {
		if (!_level_preview_other.on) return nullptr;
		area = _level_preview_other.area;
		height = _level_preview_other.height;
	}
	if (_level_preview.generation != _preview_generation || _level_preview.height != height || _level_preview.area.tile != area.tile || _level_preview.area.w != area.w || _level_preview.area.h != area.h) {
		MobileShape shape;
		shape.action = MobileShapeAction::Level;
		shape.level = MobileShapeLevel::Pick;
		shape.picked = height;
		PlanMobileShape(area, shape, _level_preview.plan);
		_level_preview.area = area;
		_level_preview.height = height;
		_level_preview.generation = _preview_generation;
	}
	return &_level_preview.plan;
}

/* --- Heights view --- */

/** The colour of each level (round 11 design, 1.2), from sea level up to 7. */
static constexpr uint32_t HEIGHT_COLOURS[] = {0x2C6F86, 0x2F8A6A, 0x5C9F45, 0x9CB342, 0xD0B44A, 0xD38C3F, 0xB9613A, 0x8F4635};

static bool _heights_on = false; ///< The heights view is on.
static uint _heights_low = 0; ///< The lowest height on screen.
static uint _heights_high = 0; ///< The highest height on screen.

/** @return Whether the heights view is on. */
bool IsMobileHeightsViewOn()
{
	return _heights_on && IsMobileLayout();
}

/**
 * Which of the eight colours a height gets: its own up to 7; on higher maps, the ramp stretched over the heights on
 * screen (round 11 design, 1.2).
 * @param height The height.
 * @return The colour's index.
 */
static uint GetHeightColourIndex(uint height)
{
	uint last = static_cast<uint>(std::size(HEIGHT_COLOURS)) - 1;
	if (_heights_high <= last) return std::min(height, last);
	if (_heights_high <= _heights_low) return 0;
	return (Clamp(height, _heights_low, _heights_high) - _heights_low) * last / (_heights_high - _heights_low);
}

/**
 * A colour from 0xRRGGBB and an alpha.
 * @param rgb The colour.
 * @param alpha Its alpha, 0-255.
 * @return The colour.
 */
static Colour RgbColour(uint32_t rgb, uint8_t alpha)
{
	return Colour(static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb), alpha);
}

static bool IsMobileBrushTrail(TileIndex tile);

/**
 * What the mobile layout draws over a tile: the heights view's colour, Shape's preview (amber up, blue down, with the
 * change), or the heights inside an area being chosen.
 * @param tile The tile.
 * @param[out] tint The colour over the ground; alpha 0 for none.
 * @param[out] label Text on the tile; empty for none.
 * @return Whether there is anything.
 */
bool GetMobileTileOverlay(TileIndex tile, Colour &tint, std::string &label)
{
	if (!IsMobileLayout() || IsTileType(tile, TileType::Void)) return false;
	tint = Colour(0, 0, 0, 0);
	label.clear();

	/* Brush: the stroke being painted, amber (round 11 design, 1.4). */
	if (IsMobileBrushTrail(tile)) {
		tint = RgbColour(0xFFB020, 140);
		return true;
	}

	TileArea area;
	bool pending;
	if (const MobileShapePlan *plan = GetMobileLevelPreviewPlan(area); plan != nullptr) {
		/* "Level & build": the construction's tiles show what levelling does, as Shape's preview (round 11 design, 1.6). */
		auto it = plan->tiles.find(tile);
		if (it != plan->tiles.end() && !it->second.stay) {
			bool up = it->second.net > 0 || (it->second.net == 0 && it->second.change > 0);
			tint = up ? RgbColour(0xFFB020, 140) : RgbColour(0x3D8BFF, 140);
			label = GetString(up ? STR_MOBILE_SHAPE_TILE_UP : STR_MOBILE_SHAPE_TILE_DOWN, std::abs(it->second.change));
			return true;
		}
	}
	if (const MobileShape *shape = GetMobileShapeSelection(area, pending); shape != nullptr) {
		if (!pending) {
			/* Choosing the area: each tile in it shows its height (round 11 design, 1.3). */
			if (area.Contains(tile)) label = GetString(STR_JUST_INT, GetMobileShapeHeight(tile));
		} else if (const MobileShapePlan *plan = GetMobileShapePreview(); plan != nullptr) {
			auto it = plan->tiles.find(tile);
			if (it != plan->tiles.end()) {
				if (it->second.stay) return false;
				bool up = it->second.net > 0 || (it->second.net == 0 && it->second.change > 0);
				tint = up ? RgbColour(0xFFB020, 140) : RgbColour(0x3D8BFF, 140); // 55 %.
				label = GetString(up ? STR_MOBILE_SHAPE_TILE_UP : STR_MOBILE_SHAPE_TILE_DOWN, std::abs(it->second.change));
				return true;
			}
			if (area.Contains(tile)) {
				label = GetString(STR_MOBILE_SHAPE_TILE_SAME);
				return true;
			}
			/* The preview alone: the heights view's colours would read as changes (amber is level 4's colour). */
			return false;
		}
	}
	if (IsMobileHeightsViewOn()) tint = RgbColour(HEIGHT_COLOURS[GetHeightColourIndex(GetMobileShapeHeight(tile))], 179); // 70 %.
	return tint.a != 0 || !label.empty();
}

/** The legend of the heights view: a glass chip under the pill with the levels on screen (round 11 design, 1.2). */
struct MobileHeightsLegendWindow : Window {
	std::vector<uint> levels; ///< The heights shown, one swatch each.

	MobileHeightsLegendWindow(WindowDesc &desc) : Window(desc)
	{
		this->levels = GetLevels();
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	/** @return The heights to show: each level on screen, or eight steps of the stretched ramp. */
	static std::vector<uint> GetLevels()
	{
		std::vector<uint> levels;
		uint last = static_cast<uint>(std::size(HEIGHT_COLOURS)) - 1;
		if (_heights_high <= last) {
			for (uint h = _heights_low; h <= _heights_high; h++) levels.push_back(h);
		} else {
			for (uint i = 0; i <= last; i++) levels.push_back(_heights_low + (_heights_high - _heights_low) * i / last);
		}
		return levels;
	}

	/** The heights on screen changed: show the new levels. */
	void Refresh()
	{
		std::vector<uint> levels = GetLevels();
		if (levels == this->levels) return;
		this->levels = std::move(levels);
		this->ReInit();
		RelocateMobileWindows();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget != WID_MHG_LEGEND) return;
		int swatch = ScaleGUITrad(12);
		int width = ScaleGUITrad(12);
		for (uint h : this->levels) width += swatch + ScaleGUITrad(4) + GetStringBoundingBox(GetString(STR_JUST_INT, h), FontSize::Small).width + ScaleGUITrad(8);
		size.width = std::max<uint>(size.width, width);
		size.height = std::max<uint>(size.height, ScaleGUITrad(28));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MHG_LEGEND) return;
		if (IsMobileSkinned()) {
			DrawMobileCapsuleSurface(r);
		} else {
			GfxFillRect(r, PC_BLACK);
		}
		int swatch = ScaleGUITrad(12);
		int x = r.left + ScaleGUITrad(10);
		int top = CentreBounds(r.top, r.bottom + 1, swatch);
		int text_top = CentreBounds(r.top, r.bottom + 1, GetCharacterHeight(FontSize::Small));
		for (uint h : this->levels) {
			Rect s{x, top, x + swatch - 1, top + swatch - 1};
			if (BlitterFactory::GetCurrentBlitter()->GetScreenDepth() == 32) {
				GfxFillRectRGBA(s, RgbColour(HEIGHT_COLOURS[GetHeightColourIndex(h)], 255));
			} else {
				GfxFillRect(s, PC_GREEN);
			}
			x += swatch + ScaleGUITrad(4);
			x = DrawString(x, r.right, text_top, GetString(STR_JUST_INT, h), TextColour::White, AlignmentH::Start, false, FontSize::Small) + ScaleGUITrad(8);
		}
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_heights_legend_widgets = {
	NWidget(WWT_EMPTY, Colours::Invalid, WID_MHG_LEGEND),
};

static WindowDesc _mobile_heights_legend_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileHeightsLegend, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_heights_legend_widgets
);

/** Find the lowest and highest heights on the main map's screen; the legend and the stretched ramp follow them. */
static void UpdateHeightsRange()
{
	const Window *main = GetMainWindow();
	if (main == nullptr || main->viewport == nullptr) return;
	const Viewport &vp = *main->viewport;
	/* The tiles under the screen's corners; tiles further down the screen can be seen when they are high. */
	int extra = _settings_game.construction.map_height_limit * TILE_HEIGHT;
	int xs[] = {vp.virtual_left, vp.virtual_left + vp.virtual_width};
	int ys[] = {vp.virtual_top, vp.virtual_top + vp.virtual_height + extra};
	int min_x = INT_MAX, min_y = INT_MAX, max_x = INT_MIN, max_y = INT_MIN;
	for (int sx : xs) {
		for (int sy : ys) {
			Point p = InverseRemapCoords(sx, sy);
			min_x = std::min(min_x, p.x / static_cast<int>(TILE_SIZE));
			max_x = std::max(max_x, p.x / static_cast<int>(TILE_SIZE));
			min_y = std::min(min_y, p.y / static_cast<int>(TILE_SIZE));
			max_y = std::max(max_y, p.y / static_cast<int>(TILE_SIZE));
		}
	}
	min_x = Clamp(min_x, 0, static_cast<int>(Map::MaxX()) - 1);
	max_x = Clamp(max_x, 0, static_cast<int>(Map::MaxX()) - 1);
	min_y = Clamp(min_y, 0, static_cast<int>(Map::MaxY()) - 1);
	max_y = Clamp(max_y, 0, static_cast<int>(Map::MaxY()) - 1);
	/* Zoomed far out, a sample is enough. */
	int area = (max_x - min_x + 1) * (max_y - min_y + 1);
	int stride = std::max(1, static_cast<int>(std::sqrt(area / 20000.0)) + 1);
	uint low = UINT_MAX, high = 0;
	for (int y = min_y; y <= max_y; y += stride) {
		for (int x = min_x; x <= max_x; x += stride) {
			uint h = GetMobileShapeHeight(TileXY(x, y));
			low = std::min(low, h);
			high = std::max(high, h);
		}
	}
	if (low == UINT_MAX) return;
	if (low == _heights_low && high == _heights_high) return;
	bool stretched = _heights_high >= std::size(HEIGHT_COLOURS) || high >= std::size(HEIGHT_COLOURS);
	_heights_low = low;
	_heights_high = high;
	/* The stretched ramp's colours move with the range. */
	if (stretched) MarkWholeScreenDirty();
	if (MobileHeightsLegendWindow *w = dynamic_cast<MobileHeightsLegendWindow *>(FindWindowById(WindowClass::MobileHeightsLegend, 0)); w != nullptr) w->Refresh();
}

static bool _heights_off_in_landscaping = false; ///< The player switched the heights view off while landscaping; it stays off there.
static bool _heights_chip_seen = false; ///< "Heights on" was shown once.
static std::chrono::steady_clock::time_point _heights_chip_until{}; ///< "Heights on" shows until then.

/**
 * Switch the heights view.
 * @param on Whether it's on.
 */
static void SetHeightsView(bool on)
{
	if (on == _heights_on) return;
	_heights_on = on;
	if (on) {
		UpdateHeightsRange();
		if (FindWindowById(WindowClass::MobileHeightsLegend, 0) == nullptr) new MobileHeightsLegendWindow(_mobile_heights_legend_desc);
		if (!_heights_chip_seen) {
			/* The first time: "Heights on" next to the button for 2 s (round 11 design, 1.2). */
			_heights_chip_seen = true;
			_heights_chip_until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
		}
	} else {
		CloseWindowById(WindowClass::MobileHeightsLegend, 0);
	}
	InvalidateWindowData(WindowClass::MobileHeightsButton, 0);
	RelocateMobileWindows();
	MarkWholeScreenDirty();
}

/** The round map button under the tree button that switches the heights view (round 11 design, 1.2). */
struct MobileHeightsButtonWindow : Window {
	bool chip = false; ///< "Heights on" shows.

	MobileHeightsButtonWindow(WindowDesc &desc) : Window(desc)
	{
		this->CreateNestedTree();
		this->chip = std::chrono::steady_clock::now() < _heights_chip_until;
		this->GetWidget<NWidgetStacked>(WID_MHT_SEL_CHIP)->SetDisplayedPlane(this->chip ? 0 : SZSP_NONE);
		this->FinishInitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget != WID_MHT_CHIP) return;
		Dimension d = GetStringBoundingBox(GetString(STR_MOBILE_HEIGHTS_ON));
		size.width = std::max<uint>(size.width, d.width + ScaleGUITrad(24));
		size.height = std::max<uint>(size.height, ScaleGUITrad(32));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_MHT_CHIP) return;
		Rect chip = r.WithHeight(ScaleGUITrad(32)).Translate(0, (r.Height() - ScaleGUITrad(32)) / 2);
		if (IsMobileSkinned()) {
			DrawMobileCapsuleSurface(chip);
		} else {
			GfxFillRect(chip, PC_BLACK);
		}
		DrawString(chip.left, chip.right, CentreBounds(chip.top, chip.bottom + 1, GetCharacterHeight(FontSize::Normal)), STR_MOBILE_HEIGHTS_ON, TextColour::White, AlignmentH::Centre);
	}

	void OnPaint() override
	{
		this->SetWidgetLoweredState(WID_MHT_BUTTON, IsMobileHeightsViewOn());
		AutoRestoreBackup capsule(_mobile_skin_capsule, MobileSkinFloatingShell());
		this->DrawWidgets();
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget != WID_MHT_BUTTON) return;
		bool on = !_heights_on;
		/* Switched off while landscaping, it stays off there (round 11 design, 1.2). */
		if (const Window *toolbar = GetMobileConstructionToolbar(); toolbar != nullptr && toolbar->window_class == WindowClass::ScenarioGenerateLandscape) _heights_off_in_landscaping = !on;
		SetHeightsView(on);
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		bool chip = std::chrono::steady_clock::now() < _heights_chip_until;
		if (chip != this->chip) {
			this->chip = chip;
			this->GetWidget<NWidgetStacked>(WID_MHT_SEL_CHIP)->SetDisplayedPlane(chip ? 0 : SZSP_NONE);
			this->ReInit();
			RelocateMobileWindows();
		}
		this->SetDirty();
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_heights_button_widgets = {
	NWidget(NWID_HORIZONTAL), SetPIP(0, 6, 0),
		NWidget(NWID_SELECTION, Colours::Invalid, WID_MHT_SEL_CHIP),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MHT_CHIP), SetFill(0, 1),
		EndContainer(),
		NWidget(WWT_IMGBTN, Colours::Grey, WID_MHT_BUTTON), SetMinimalSize(40, 40), SetSpriteTip(SPR_IMG_LEVEL_LAND, STR_MOBILE_HEIGHTS_TOOLTIP),
	EndContainer(),
};

static WindowDesc _mobile_heights_button_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileHeightsButton, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_heights_button_widgets
);

/**
 * Show or remove the heights button: it is there while a construction toolbar is open (round 11 design, 1.2).
 * @return The button, or \c nullptr.
 */
Window *UpdateMobileHeightsButton()
{
	bool show = IsMobileLayout() && _game_mode == GameMode::Normal && GetMobileConstructionToolbar() != nullptr;
	Window *w = FindWindowById(WindowClass::MobileHeightsButton, 0);
	if (show && w == nullptr) w = new MobileHeightsButtonWindow(_mobile_heights_button_desc);
	if (!show && w != nullptr) {
		w->Close();
		w = nullptr;
	}
	return w;
}

static WindowClass _heights_toolbar = WindowClass::Invalid; ///< The construction toolbar seen last.

/**
 * Follow the construction toolbars: the heights view is on while Landscaping is open (unless the player switched it
 * off there), off with the other toolbars and without one (round 11 design, 1.2).
 */
void UpdateMobileHeightsView()
{
	const Window *toolbar = IsMobileLayout() ? GetMobileConstructionToolbar() : nullptr;
	WindowClass cls = toolbar != nullptr ? toolbar->window_class : WindowClass::Invalid;
	if (cls != _heights_toolbar) {
		_heights_toolbar = cls;
		SetMobileTreesHiddenForLandscaping(cls == WindowClass::ScenarioGenerateLandscape);
		SetHeightsView(cls == WindowClass::ScenarioGenerateLandscape && !_heights_off_in_landscaping);
		RelocateMobileWindows();
	}
	if (_heights_on) UpdateHeightsRange();
	/* "Heights on" goes after its 2 s. */
	if (_heights_chip_until != std::chrono::steady_clock::time_point{} && std::chrono::steady_clock::now() >= _heights_chip_until) {
		_heights_chip_until = {};
		InvalidateWindowData(WindowClass::MobileHeightsButton, 0);
	}
}

static const IntervalTimer<TimerWindow> _mobile_heights_watch = {std::chrono::milliseconds(250), [](auto) {
	UpdateMobileHeightsView();
}};

/* --- Shape picker --- */

static bool _shape_picking = false; ///< "Pick a tile": the next tap on the map takes that tile's height.

/** @return Whether the next tap on the map picks the height Level levels to. */
bool IsMobileShapePicking()
{
	return _shape_picking && IsMobileShapePickerOpen();
}

/**
 * Draw a choice of the Shape picker: in select when chosen, soft otherwise.
 * @param r The choice.
 * @param selected Whether it is chosen.
 */
static void DrawShapeChoiceFrame(const Rect &r, bool selected)
{
	if (selected) {
		AutoRestoreBackup select(_mobile_skin_lowered_select, true);
		AutoRestoreBackup radius(_mobile_skin_radius, MobileSkinOneSurface() ? 12 : _mobile_skin_radius);
		DrawFrameRect(r, Colours::Grey, FrameFlag::Lowered);
	} else if (MobileSkinOneSurface()) {
		DrawMobileSoftFill(r, 12);
	} else {
		DrawFrameRect(r, Colours::Grey, {});
	}
}

/** The Shape picker: what to do with the area, in a sheet as tall as its content (round 11 design, 1.3). */
struct MobileShapePickerWindow : Window {
	MobileShapePickerWindow(WindowDesc &desc) : Window(desc)
	{
		this->CreateNestedTree();
		this->UpdateTargetRow();
		this->FinishInitNested(0);
	}

	void Close(int data = 0) override
	{
		_shape_picking = false;
		this->Window::Close(data);
	}

	/** Show the target height's row for Level only. */
	void UpdateTargetRow()
	{
		TileArea area;
		bool pending;
		const MobileShape *shape = GetMobileShapeSelection(area, pending);
		bool level = shape != nullptr && shape->action == MobileShapeAction::Level;
		this->GetWidget<NWidgetStacked>(WID_MSHP_SEL_TARGET)->SetDisplayedPlane(level ? 0 : SZSP_HORIZONTAL);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		switch (widget) {
			case WID_MSHP_TITLE:
				size.height = std::max<uint>(size.height, GetCharacterHeight(MobileBoldFont()) + GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(8));
				break;
			case WID_MSHP_TARGET_LABEL:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Small) + ScaleGUITrad(6));
				break;
			case WID_MSHP_SUMMARY:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(8));
				break;
			default: break;
		}
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		TileArea area;
		bool pending;
		const MobileShape *shape = GetMobileShapeSelection(area, pending);
		const MobileShapePlan *plan = GetMobileShapePreview();
		if (shape == nullptr) return;
		int inset = ScaleGUITrad(MobileSkinOneSurface() ? 16 : 6);
		ExtendedTextColour secondary = MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Black);
		switch (widget) {
			case WID_MSHP_TITLE: {
				Rect tr = r.Shrink(inset, 0);
				int top = CentreBounds(r.top, r.bottom + 1, GetCharacterHeight(MobileBoldFont()) + GetCharacterHeight(FontSize::Normal));
				DrawString(tr.left, tr.right, top, STR_MOBILE_SHAPE_TITLE, TextColour::White, AlignmentH::Start, false, MobileBoldFont());
				if (plan != nullptr) {
					std::string heights = plan->lowest == plan->highest ? GetString(STR_MOBILE_SHAPE_HEIGHT_ONE, plan->lowest) : GetString(STR_MOBILE_SHAPE_HEIGHTS, plan->lowest, plan->highest);
					DrawString(tr.left, tr.right, top + GetCharacterHeight(MobileBoldFont()), GetString(STR_MOBILE_SHAPE_AREA, area.w, area.h, heights), secondary);
				}
				break;
			}

			case WID_MSHP_LEVEL:
			case WID_MSHP_RAISE:
			case WID_MSHP_LOWER:
			case WID_MSHP_SMOOTH: {
				static const MobileShapeAction actions[] = {MobileShapeAction::Level, MobileShapeAction::Raise, MobileShapeAction::Lower, MobileShapeAction::Smooth};
				static const SpriteID sprites[] = {SPR_IMG_LEVEL_LAND, SPR_IMG_TERRAFORM_UP, SPR_IMG_TERRAFORM_DOWN, SPR_IMG_LEVEL_LAND};
				static const StringID labels[] = {STR_MOBILE_SHAPE_LEVEL, STR_MOBILE_SHAPE_RAISE, STR_MOBILE_SHAPE_LOWER, STR_MOBILE_SHAPE_SMOOTH};
				static const std::string_view icons[] = {"", "", "", "smooth"};
				int i = widget - WID_MSHP_LEVEL;
				bool selected = shape->action == actions[i];
				DrawShapeChoiceFrame(r, selected);
				/* Smooth tapped again adds a pass: "Smooth ×2". */
				StringID label = labels[i];
				if (actions[i] == MobileShapeAction::Smooth && selected && shape->passes > 1) label = STR_MOBILE_SHAPE_SMOOTH_PASSES;
				if (label == STR_MOBILE_SHAPE_SMOOTH_PASSES) {
					/* DrawMobileIconButton takes a plain StringID: draw the icon with an empty label, then the text. */
					DrawMobileIconButton(r, sprites[i], STR_EMPTY, selected, false, MobileBoldFont(), icons[i]);
					int line = GetCharacterHeight(MobileBoldFont());
					int icon = ScaleGUITrad(18);
					int gap = ScaleGUITrad(2);
					int top = CentreBounds(r.top, r.bottom, icon + gap + line) + icon + gap + ScaleGUITrad(1);
					DrawString(r.left, r.right, top, GetString(STR_MOBILE_SHAPE_SMOOTH_PASSES, shape->passes), TextColour::White, AlignmentH::Centre, false, MobileBoldFont());
				} else {
					DrawMobileIconButton(r, sprites[i], label, selected, false, selected ? MobileBoldFont() : FontSize::Normal, icons[i]);
				}
				break;
			}

			case WID_MSHP_TARGET_LABEL:
				DrawString(r.Shrink(inset, 0), STR_MOBILE_SHAPE_LEVEL_TO, secondary, AlignmentH::Start, false, FontSize::Small);
				break;

			case WID_MSHP_LOWEST:
			case WID_MSHP_COMMON:
			case WID_MSHP_HIGHEST:
			case WID_MSHP_PICK: {
				static const MobileShapeLevel levels[] = {MobileShapeLevel::Lowest, MobileShapeLevel::Common, MobileShapeLevel::Highest, MobileShapeLevel::Pick};
				int i = widget - WID_MSHP_LOWEST;
				bool selected = shape->level == levels[i];
				DrawShapeChoiceFrame(r, selected);
				std::string text;
				if (plan != nullptr) {
					switch (levels[i]) {
						case MobileShapeLevel::Lowest: text = GetString(STR_MOBILE_SHAPE_LOWEST, plan->lowest); break;
						case MobileShapeLevel::Common: text = GetString(STR_MOBILE_SHAPE_COMMON, plan->common); break;
						case MobileShapeLevel::Highest: text = GetString(STR_MOBILE_SHAPE_HIGHEST, plan->highest); break;
						case MobileShapeLevel::Pick: text = shape->picked >= 0 ? GetString(STR_MOBILE_SHAPE_PICKED, shape->picked) : GetString(IsMobileShapePicking() ? STR_MOBILE_SHAPE_PICK_NOW : STR_MOBILE_SHAPE_PICK); break;
					}
				}
				int offset = selected ? ScaleGUITrad(1) : 0;
				DrawString(r.left + offset, r.right + offset, CentreBounds(r.top, r.bottom + 1, GetCharacterHeight(FontSize::Normal)) + offset, text, TextColour::White, AlignmentH::Centre, false, selected ? MobileBoldFont() : FontSize::Normal);
				break;
			}

			case WID_MSHP_SUMMARY: {
				if (plan == nullptr) break;
				std::string text = GetString(STR_MOBILE_SHAPE_SUMMARY, plan->up, plan->down);
				if (plan->stay > 0) text = GetString(STR_MOBILE_SHAPE_SUMMARY_STAY, text, plan->stay, plan->stay_what);
				DrawString(r.Shrink(inset, 0).left, r.Shrink(inset, 0).right, CentreBounds(r.top, r.bottom + 1, GetCharacterHeight(FontSize::Normal)), text, secondary, AlignmentH::Start);
				break;
			}

			default: break;
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		MobileShape *shape = GetMobileShapePending();
		if (shape == nullptr) return;
		switch (widget) {
			case WID_MSHP_CLOSE:
				MobileBuildCancel();
				return;
			case WID_MSHP_LEVEL: shape->action = MobileShapeAction::Level; break;
			case WID_MSHP_RAISE: shape->action = MobileShapeAction::Raise; break;
			case WID_MSHP_LOWER: shape->action = MobileShapeAction::Lower; break;
			case WID_MSHP_SMOOTH:
				/* Tapping Smooth again previews a second pass on top of the first (round 11 design, 1.3). */
				if (shape->action == MobileShapeAction::Smooth) {
					shape->passes = std::min<uint8_t>(shape->passes + 1, 5);
				} else {
					shape->action = MobileShapeAction::Smooth;
					shape->passes = 1;
				}
				break;
			case WID_MSHP_LOWEST: shape->level = MobileShapeLevel::Lowest; break;
			case WID_MSHP_COMMON: shape->level = MobileShapeLevel::Common; break;
			case WID_MSHP_HIGHEST: shape->level = MobileShapeLevel::Highest; break;
			case WID_MSHP_PICK:
				/* The next tap on a tile, inside the area or not, takes its height (round 11 design, 1.3). */
				shape->level = MobileShapeLevel::Pick;
				_shape_picking = true;
				break;
			default: return;
		}
		if (widget != WID_MSHP_PICK) _shape_picking = false;
		this->UpdateTargetRow();
		this->ReInit();
		InvalidateMobileShapePreview();
		MobileBuildReestimate();
		MarkWholeScreenDirty();
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->SetDirty();
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_shape_picker_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_VERTICAL), SetPadding(6), SetPIP(0, 6, 0),
			NWidget(NWID_HORIZONTAL),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_TITLE), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MSHP_CLOSE), SetMinimalSize(36, 36), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
			EndContainer(),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_LEVEL), SetMinimalSize(64, 52), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_RAISE), SetMinimalSize(64, 52), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_LOWER), SetMinimalSize(64, 52), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_SMOOTH), SetMinimalSize(64, 52), SetFill(1, 0), SetResize(1, 0),
			EndContainer(),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_MSHP_SEL_TARGET),
				NWidget(NWID_VERTICAL), SetPIP(0, 4, 0),
					NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_TARGET_LABEL), SetFill(1, 0), SetResize(1, 0),
					NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0),
						NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_LOWEST), SetMinimalSize(48, 40), SetFill(1, 0), SetResize(1, 0),
						NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_COMMON), SetMinimalSize(48, 40), SetFill(1, 0), SetResize(1, 0),
						NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_HIGHEST), SetMinimalSize(48, 40), SetFill(1, 0), SetResize(1, 0),
						NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_PICK), SetMinimalSize(48, 40), SetFill(1, 0), SetResize(1, 0),
					EndContainer(),
				EndContainer(),
			EndContainer(),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MSHP_SUMMARY), SetFill(1, 0), SetResize(1, 0),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_shape_picker_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileShapePicker, WindowClass::None,
	{},
	_nested_mobile_shape_picker_widgets
);

/** @return Whether the Shape picker is open. */
bool IsMobileShapePickerOpen()
{
	return FindWindowById(WindowClass::MobileShapePicker, 0) != nullptr;
}

/** Open the Shape picker while a Shape area is in review, close it otherwise. */
void UpdateMobileShapePicker()
{
	TileArea area;
	bool pending = false;
	bool want = IsMobileLayout() && GetMobileShapeSelection(area, pending) != nullptr && pending && GetMobileBuildState() == MobileBuildState::Pending;
	Window *w = FindWindowById(WindowClass::MobileShapePicker, 0);
	if (want && w == nullptr) {
		MobileShowInSheet(new MobileShapePickerWindow(_mobile_shape_picker_desc));
	} else if (!want && w != nullptr) {
		w->Close();
		RelocateMobileWindows();
	} else if (w != nullptr) {
		w->SetDirty();
	}
}

/**
 * A tap on the map while "Pick a tile" waits: take the tile's height.
 * @param tile The tapped tile.
 * @return Whether the tap was used.
 */
bool MobileShapePickTile(TileIndex tile)
{
	if (!IsMobileShapePicking()) return false;
	MobileShape *shape = GetMobileShapePending();
	if (shape == nullptr) return false;
	_shape_picking = false;
	shape->level = MobileShapeLevel::Pick;
	shape->picked = GetMobileShapeHeight(tile);
	InvalidateMobileShapePreview();
	MobileBuildReestimate();
	SetWindowDirty(WindowClass::MobileShapePicker, 0);
	MarkWholeScreenDirty();
	return true;
}

/**
 * Time Shape's plan, for the design session's question (round 11 design, 4: over ~100 ms needs a "Calculating..." state).
 * Plans Level, Raise 1 and Lower 1 on a square area at the centre of the main view; console `mobile_shape_bench`.
 * @param size The area's side in tiles.
 */
void MobileShapeBenchmark(uint size)
{
	const Window *main = GetMainWindow();
	if (main == nullptr || main->viewport == nullptr) return;
	Point centre = GetTileBelowCursor();
	const Viewport &vp = *main->viewport;
	Point pt = TranslateXYToTileCoord(vp, vp.left + vp.width / 2, vp.top + vp.height / 2);
	if (pt.x == -1) pt = centre;
	uint x = Clamp<uint>(pt.x / TILE_SIZE, 2, Map::MaxX() - size - 2);
	uint y = Clamp<uint>(pt.y / TILE_SIZE, 2, Map::MaxY() - size - 2);
	TileArea area(TileXY(x, y), size, size);
	for (MobileShapeAction action : {MobileShapeAction::Level, MobileShapeAction::Raise, MobileShapeAction::Lower}) {
		MobileShape shape;
		shape.action = action;
		MobileShapePlan plan;
		constexpr int RUNS = 20;
		auto start = std::chrono::steady_clock::now();
		for (int i = 0; i < RUNS; i++) PlanMobileShape(area, shape, plan);
		auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count() / RUNS;
		IConsolePrint(CC_INFO, "Shape {}x{} at {},{} ({}): heights {}-{}, {} steps, {} up, {} down, {} stay, cost {}: {}.{:03} ms per plan",
			size, size, x, y, action == MobileShapeAction::Level ? "level" : (action == MobileShapeAction::Raise ? "raise 1" : "lower 1"),
			plan.lowest, plan.highest, plan.steps.size(), plan.up, plan.down, plan.stay, plan.cost.base(), us / 1000, us % 1000);
	}
}

/* --- Brush --- */

/** Brush: its choices, and the stroke being painted (round 11 design, 1.4). */
static struct {
	MobileBrushMode mode = MobileBrushMode::Raise; ///< What it does.
	uint size = 1; ///< Its side in tiles: 1, 2 or 3.
	bool active = false; ///< A stroke is being painted.
	Window *toolbar = nullptr; ///< The toolbar the stroke belongs to.
	std::map<TileIndex, uint8_t> original; ///< Corners the stroke moved, with their heights before it.
	std::unordered_set<TileIndex> moved; ///< Corners the stroke already moved: a tile entered again doesn't move them again.
	std::unordered_set<TileIndex> trail; ///< Tiles the stroke painted, shown amber.
	int flatten = -1; ///< Flatten: the first tile's height.
	Money cost = 0; ///< What the stroke cost so far.
	bool stopped = false; ///< The stroke stopped (no money); painting waits for the next stroke.
	TileIndex first = INVALID_TILE; ///< Bounds of the painted tiles: one corner...
	TileIndex last = INVALID_TILE; ///< ...and the other.
	TileIndex painted = INVALID_TILE; ///< The tile painted last.
} _brush;

/** @return The name of the brush's mode. */
static StringID GetBrushModeName()
{
	switch (_brush.mode) {
		case MobileBrushMode::Lower: return STR_MOBILE_TOOL_LOWER;
		case MobileBrushMode::Flatten: return STR_MOBILE_BRUSH_FLATTEN;
		default: return STR_MOBILE_TOOL_RAISE;
	}
}

/** Show the brush's status: the stroke as it goes, or that the game is paused. */
void UpdateMobileBrushStatus()
{
	if (_pause_mode.Any() && !_brush.active) {
		/* Paused: Brush builds at once, so it can't paint; it doesn't queue (round 11 design, 1.4). */
		SetMobileBrushStatus(GetString(STR_MOBILE_BRUSH_PAUSED), true);
		return;
	}
	if (!_brush.active) {
		SetMobileBrushStatus({});
		return;
	}
	if (_brush.stopped) {
		SetMobileBrushStatus(GetString(STR_MOBILE_BRUSH_NO_MONEY), true);
		return;
	}
	SetMobileBrushStatus(GetString(STR_MOBILE_BRUSH_STATUS, GetBrushModeName(), static_cast<uint>(_brush.trail.size()), _brush.cost));
}

/**
 * Start a stroke: a finger touched the map with Brush (a tap paints one step).
 * @param toolbar The Landscaping toolbar.
 * @param tile The tile under the finger.
 */
void MobileBrushBegin(Window *toolbar, TileIndex tile)
{
	if (_pause_mode.Any()) {
		UpdateMobileBrushStatus();
		return;
	}
	_brush.active = true;
	_brush.toolbar = toolbar;
	_brush.original.clear();
	_brush.moved.clear();
	_brush.trail.clear();
	_brush.cost = 0;
	_brush.stopped = false;
	_brush.first = _brush.last = INVALID_TILE;
	_brush.flatten = GetMobileShapeHeight(tile);
	MobileBrushPaint(tile);
}

/**
 * The finger is over a tile: paint it, if the stroke hasn't yet.
 * @param tile The tile.
 */
void MobileBrushPaint(TileIndex tile)
{
	if (!_brush.active || _brush.stopped || !IsValidTile(tile)) return;
	_brush.painted = tile;
	/* Multiplayer: the last steps are still on their way; the plan needs the land as they leave it. */
	if (IsMobileBuildWaiting()) return;

	/* The brush's tiles, centred under the finger. */
	int half = (static_cast<int>(_brush.size) - 1) / 2;
	int x0 = Clamp<int>(static_cast<int>(TileX(tile)) - half, 0, static_cast<int>(Map::MaxX()) - 1);
	int y0 = Clamp<int>(static_cast<int>(TileY(tile)) - half, 0, static_cast<int>(Map::MaxY()) - 1);
	int x1 = std::min<int>(x0 + _brush.size - 1, Map::MaxX() - 1);
	int y1 = std::min<int>(y0 + _brush.size - 1, Map::MaxY() - 1);

	/* Each corner moves once a stroke: a tile entered again does nothing until the finger lifts. */
	MobileShape shape;
	for (int y = y0; y <= y1 + 1; y++) {
		for (int x = x0; x <= x1 + 1; x++) {
			TileIndex corner = TileXY(x, y);
			if (_brush.moved.contains(corner)) continue;
			int h = TileHeight(corner);
			int target = h;
			switch (_brush.mode) {
				case MobileBrushMode::Raise: target = std::min<int>(h + 1, _settings_game.construction.map_height_limit); break;
				case MobileBrushMode::Lower: target = std::max(h - 1, 0); break;
				case MobileBrushMode::Flatten: target = _brush.flatten; break;
			}
			_brush.moved.insert(corner);
			if (target != h) shape.restore.push_back({corner, static_cast<uint8_t>(target)});
		}
	}
	for (int y = y0; y <= y1; y++) {
		for (int x = x0; x <= x1; x++) {
			TileIndex t = TileXY(x, y);
			if (_brush.trail.insert(t).second) MarkTileDirtyByTile(t);
		}
	}
	TileIndex a = TileXY(x0, y0), b = TileXY(x1, y1);
	if (_brush.first == INVALID_TILE) {
		_brush.first = a;
		_brush.last = b;
	} else {
		_brush.first = TileXY(std::min(TileX(_brush.first), TileX(a)), std::min(TileY(_brush.first), TileY(a)));
		_brush.last = TileXY(std::max(TileX(_brush.last), TileX(b)), std::max(TileY(_brush.last), TileY(b)));
	}
	if (shape.restore.empty()) {
		UpdateMobileBrushStatus();
		return;
	}

	TileArea area(a, b);
	MobileShapePlan plan;
	PlanMobileShape(area, shape, plan);
	if (plan.steps.empty()) {
		UpdateMobileBrushStatus();
		return;
	}
	/* Out of money: the stroke stops (round 11 design, 1.4). */
	std::string error;
	if (MobileBuildUnaffordable(plan.cost, error)) {
		_brush.stopped = true;
		UpdateMobileBrushStatus();
		return;
	}
	for (const MobileShapeCorner &c : plan.original) _brush.original.emplace(c.corner, c.height); // The first height seen stays.
	{
		CommandResultCapture capture(false);
		PostMobileShape(area, shape, false);
		_brush.cost += capture.cost;
		/* A step refused for want of money stops the stroke; one refused for something in the way doesn't. */
		if (const Company *c = Company::GetIfValid(_local_company); capture.failed && c != nullptr && c->money < _price[Price::Terraform]) _brush.stopped = true;
	}
	UpdateMobileBrushStatus();
}

/** The finger lifted: the stroke is done, and Undo is offered for it. */
void MobileBrushEnd()
{
	if (!_brush.active) return;
	_brush.active = false;
	for (TileIndex t : _brush.trail) MarkTileDirtyByTile(t);
	std::vector<MobileShapeCorner> restore;
	for (const auto &[corner, height] : _brush.original) {
		if (TileHeight(corner) != height || IsMobileBuildWaiting()) restore.push_back({corner, height});
	}
	uint tiles = static_cast<uint>(_brush.trail.size());
	_brush.trail.clear();
	if (_brush.cost != 0 && _brush.first != INVALID_TILE) {
		/* One cost text for the stroke, where it ended. */
		int x = TileX(_brush.painted) * TILE_SIZE + TILE_SIZE / 2;
		int y = TileY(_brush.painted) * TILE_SIZE + TILE_SIZE / 2;
		ShowCostOrIncomeAnimation(x, y, GetSlopePixelZ(x, y), _brush.cost);
	}
	TileArea area = _brush.first != INVALID_TILE ? TileArea(_brush.first, _brush.last) : TileArea();
	MobileBuildBrushDone(_brush.toolbar, area, std::move(restore), _brush.cost, tiles);
	UpdateMobileBrushStatus();
}

/**
 * Is a tile in the stroke being painted?
 * @param tile The tile.
 * @return Whether to show it amber.
 */
static bool IsMobileBrushTrail(TileIndex tile)
{
	return _brush.active && _brush.trail.contains(tile);
}

/** The Brush picker: mode and size, in a sheet as tall as its content (round 11 design, 1.4). */
struct MobileBrushPickerWindow : Window {
	MobileBrushPickerWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		switch (widget) {
			case WID_MBR_TITLE:
				size.height = std::max<uint>(size.height, GetCharacterHeight(MobileBoldFont()) + GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(8));
				break;
			case WID_MBR_SIZE_LABEL:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Small) + ScaleGUITrad(6));
				break;
			case WID_MBR_HINT:
				size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(8));
				break;
			default: break;
		}
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		int inset = ScaleGUITrad(MobileSkinOneSurface() ? 16 : 6);
		ExtendedTextColour secondary = MobileSkinTextColour(MobileSkinText::Secondary, TextColour::Black);
		switch (widget) {
			case WID_MBR_TITLE: {
				Rect tr = r.Shrink(inset, 0);
				int top = CentreBounds(r.top, r.bottom + 1, GetCharacterHeight(MobileBoldFont()) + GetCharacterHeight(FontSize::Normal));
				DrawString(tr.left, tr.right, top, STR_MOBILE_BRUSH_TITLE, TextColour::White, AlignmentH::Start, false, MobileBoldFont());
				DrawString(tr.left, tr.right, top + GetCharacterHeight(MobileBoldFont()), STR_MOBILE_BRUSH_SUBTITLE, secondary);
				break;
			}
			case WID_MBR_RAISE:
			case WID_MBR_LOWER:
			case WID_MBR_FLATTEN: {
				static const MobileBrushMode modes[] = {MobileBrushMode::Raise, MobileBrushMode::Lower, MobileBrushMode::Flatten};
				static const SpriteID sprites[] = {SPR_IMG_TERRAFORM_UP, SPR_IMG_TERRAFORM_DOWN, SPR_IMG_LEVEL_LAND};
				static const StringID labels[] = {STR_MOBILE_TOOL_RAISE, STR_MOBILE_TOOL_LOWER, STR_MOBILE_BRUSH_FLATTEN};
				int i = widget - WID_MBR_RAISE;
				bool selected = _brush.mode == modes[i];
				DrawShapeChoiceFrame(r, selected);
				DrawMobileIconButton(r, sprites[i], labels[i], selected, false, selected ? MobileBoldFont() : FontSize::Normal);
				break;
			}
			case WID_MBR_SIZE_LABEL:
				DrawString(r.Shrink(inset, 0), STR_MOBILE_BRUSH_SIZE, secondary, AlignmentH::Start, false, FontSize::Small);
				break;
			case WID_MBR_SIZE1:
			case WID_MBR_SIZE2:
			case WID_MBR_SIZE3: {
				uint size = widget - WID_MBR_SIZE1 + 1;
				bool selected = _brush.size == size;
				DrawShapeChoiceFrame(r, selected);
				int offset = selected ? ScaleGUITrad(1) : 0;
				std::string text = size == 1 ? GetString(STR_MOBILE_BRUSH_SIZE_ONE) : GetString(STR_MOBILE_BRUSH_SIZE_N, size, size);
				DrawString(r.left + offset, r.right + offset, CentreBounds(r.top, r.bottom + 1, GetCharacterHeight(FontSize::Normal)) + offset, text, TextColour::White, AlignmentH::Centre, false, selected ? MobileBoldFont() : FontSize::Normal);
				break;
			}
			case WID_MBR_HINT:
				DrawString(r.Shrink(inset, 0).left, r.Shrink(inset, 0).right, CentreBounds(r.top, r.bottom + 1, GetCharacterHeight(FontSize::Normal)), STR_MOBILE_BRUSH_HINT, secondary);
				break;
			default: break;
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MBR_CLOSE:
				/* Closing the picker drops the tool, as the station picker's ✕ does. */
				ResetObjectToPlace();
				return;
			case WID_MBR_RAISE: _brush.mode = MobileBrushMode::Raise; break;
			case WID_MBR_LOWER: _brush.mode = MobileBrushMode::Lower; break;
			case WID_MBR_FLATTEN: _brush.mode = MobileBrushMode::Flatten; break;
			case WID_MBR_SIZE1: _brush.size = 1; break;
			case WID_MBR_SIZE2: _brush.size = 2; break;
			case WID_MBR_SIZE3: _brush.size = 3; break;
			default: return;
		}
		this->SetDirty();
		SetTileSelectSize(_brush.size, _brush.size);
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_brush_picker_widgets = {
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_VERTICAL), SetPadding(6), SetPIP(0, 6, 0),
			NWidget(NWID_HORIZONTAL),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MBR_TITLE), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MBR_CLOSE), SetMinimalSize(36, 36), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
			EndContainer(),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MBR_RAISE), SetMinimalSize(64, 52), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MBR_LOWER), SetMinimalSize(64, 52), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MBR_FLATTEN), SetMinimalSize(64, 52), SetFill(1, 0), SetResize(1, 0),
			EndContainer(),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MBR_SIZE_LABEL), SetFill(1, 0), SetResize(1, 0),
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, 6, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MBR_SIZE1), SetMinimalSize(48, 40), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MBR_SIZE2), SetMinimalSize(48, 40), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_EMPTY, Colours::Invalid, WID_MBR_SIZE3), SetMinimalSize(48, 40), SetFill(1, 0), SetResize(1, 0),
			EndContainer(),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MBR_HINT), SetFill(1, 0), SetResize(1, 0),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_brush_picker_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileBrushPicker, WindowClass::None,
	{},
	_nested_mobile_brush_picker_widgets
);

/** @return Whether the Brush picker is open. */
bool IsMobileBrushPickerOpen()
{
	return FindWindowById(WindowClass::MobileBrushPicker, 0) != nullptr;
}

/**
 * Open the Brush picker while Brush is the selected tool, close it otherwise.
 * @param selected Whether Brush is selected.
 */
void UpdateMobileBrushPicker(bool selected)
{
	Window *w = FindWindowById(WindowClass::MobileBrushPicker, 0);
	if (selected && w == nullptr && IsMobileLayout()) {
		MobileShowInSheet(new MobileBrushPickerWindow(_mobile_brush_picker_desc));
		SetTileSelectSize(_brush.size, _brush.size);
	} else if (!selected && w != nullptr) {
		w->Close();
		RelocateMobileWindows();
	}
	if (!selected) {
		MobileBrushEnd();
		SetMobileBrushStatus({});
	} else {
		UpdateMobileBrushStatus();
	}
}

/* --- Corner --- */

/** Corner: the tile whose corners have knobs, and the steps made on it (round 11 design, 1.5). */
static struct {
	TileIndex tile = INVALID_TILE; ///< The tile, or INVALID_TILE.
	int chosen = 0; ///< The chosen corner: 0 north (x, y), 1 (x + 1, y), 2 (x + 1, y + 1), 3 (x, y + 1).
	Window *toolbar = nullptr; ///< The Landscaping toolbar.
	std::map<TileIndex, uint8_t> original; ///< Corners the steps moved, with their heights before.
	Money cost = 0; ///< What the steps cost.
} _corner;

static constexpr int CORNER_DX[] = {0, 1, 1, 0}; ///< X offset of each corner from the tile.
static constexpr int CORNER_DY[] = {0, 0, 1, 1}; ///< Y offset of each corner from the tile.

/**
 * A corner of the Corner tool's tile.
 * @param i The corner, 0-3.
 * @return The corner's tile index (the tile it is the north corner of).
 */
static TileIndex GetCornerPoint(int i)
{
	return TileXY(std::min<uint>(TileX(_corner.tile) + CORNER_DX[i], Map::MaxX()), std::min<uint>(TileY(_corner.tile) + CORNER_DY[i], Map::MaxY()));
}

/**
 * Where a knob sits, in viewport coordinates at ZoomLevel::Min: 34 GUI out from the tile, along the line from its
 * centre through the corner, so it can be hit at any zoom (round 11 design, 1.5).
 * @param i The corner.
 * @param zoom The viewport's zoom.
 * @return The knob's centre, in unscaled viewport coordinates.
 */
static Point GetCornerKnob(int i, ZoomLevel zoom)
{
	uint x = TileX(_corner.tile), y = TileY(_corner.tile);
	int centre_z = 0;
	for (int c = 0; c < 4; c++) centre_z += TileHeight(GetCornerPoint(c));
	Point centre = RemapCoords(x * TILE_SIZE + TILE_SIZE / 2, y * TILE_SIZE + TILE_SIZE / 2, centre_z * TILE_HEIGHT / 4);
	Point corner = RemapCoords((x + CORNER_DX[i]) * TILE_SIZE, (y + CORNER_DY[i]) * TILE_SIZE, TileHeight(GetCornerPoint(i)) * TILE_HEIGHT);
	int cx = UnScaleByZoom(centre.x, zoom), cy = UnScaleByZoom(centre.y, zoom);
	int px = UnScaleByZoom(corner.x, zoom), py = UnScaleByZoom(corner.y, zoom);
	double dx = px - cx, dy = py - cy;
	double len = std::max(1.0, std::sqrt(dx * dx + dy * dy));
	int out = ScaleGUITrad(34);
	return {px + static_cast<int>(dx / len * out), py + static_cast<int>(dy / len * out)};
}

/** @return The status line of the Corner tool. */
static std::string GetCornerStatus()
{
	if (_pause_mode.Any()) return GetString(STR_MOBILE_BRUSH_PAUSED);
	TileIndex corner = GetCornerPoint(_corner.chosen);
	MobileShape shape;
	shape.restore.push_back({corner, static_cast<uint8_t>(std::min<int>(TileHeight(corner) + 1, _settings_game.construction.map_height_limit))});
	MobileShapePlan plan;
	PlanMobileShape(TileArea(_corner.tile, 1, 1), shape, plan);
	return GetString(STR_MOBILE_CORNER_STATUS, TileHeight(corner), plan.cost);
}

/** The floating pair of round buttons next to the Corner tool's tile: one step up, one step down. */
struct MobileCornerButtonsWindow : Window {
	MobileCornerButtonsWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
		this->Place();
	}

	/** Put the buttons right of the tile's knobs, inside the screen. */
	void Place()
	{
		const Window *main = GetMainWindow();
		if (main == nullptr || main->viewport == nullptr || _corner.tile == INVALID_TILE) return;
		const Viewport &vp = *main->viewport;
		int right = INT_MIN, top = INT_MAX, bottom = INT_MIN;
		for (int i = 0; i < 4; i++) {
			Point k = GetCornerKnob(i, vp.zoom);
			int sx = vp.left + k.x - UnScaleByZoom(vp.virtual_left, vp.zoom);
			int sy = vp.top + k.y - UnScaleByZoom(vp.virtual_top, vp.zoom);
			right = std::max(right, sx);
			top = std::min(top, sy);
			bottom = std::max(bottom, sy);
		}
		int x = right + ScaleGUITrad(15 + 12);
		int y = (top + bottom) / 2 - this->height / 2;
		x = Clamp(x, 0, std::max(0, _screen.width - this->width));
		y = Clamp(y, 0, std::max(0, _screen.height - this->height));
		if (x == this->left && y == this->top) return;
		this->SetDirty();
		this->left = x;
		this->top = y;
		this->SetDirty();
	}

	void OnPaint() override
	{
		AutoRestoreBackup capsule(_mobile_skin_capsule, MobileSkinFloatingShell());
		this->DrawWidgets();
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		/* The raise / lower icons at 24, as on the other buttons (round 12 design, 1.5). */
		if (widget != WID_MCN_UP && widget != WID_MCN_DOWN) return;
		bool up = widget == WID_MCN_UP;
		bool pressed = this->IsWidgetLowered(widget);
		if (IsMobileSkinned() && MobileSkinDrawMonoIcon(up ? "raise" : "lower", r, 24, pressed, false)) return;
		DrawSpriteIgnorePadding(up ? SPR_IMG_TERRAFORM_UP : SPR_IMG_TERRAFORM_DOWN, PAL_NONE, r, {AlignmentH::Centre, AlignmentV::Middle});
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override;

	/** Follow the tile when the map moves. */
	const IntervalTimer<TimerWindow> follow = {std::chrono::milliseconds(50), [this](auto) {
		this->Place();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_corner_buttons_widgets = {
	NWidget(NWID_VERTICAL), SetPIP(0, 8, 0),
		NWidget(WWT_PUSHBTN, Colours::Grey, WID_MCN_UP), SetMinimalSize(44, 44), SetToolTip(STR_MOBILE_CORNER_UP_TOOLTIP),
		NWidget(WWT_PUSHBTN, Colours::Grey, WID_MCN_DOWN), SetMinimalSize(44, 44), SetToolTip(STR_MOBILE_CORNER_DOWN_TOOLTIP),
	EndContainer(),
};

static WindowDesc _mobile_corner_buttons_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileCornerButtons, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_corner_buttons_widgets
);

/**
 * Move the chosen corner one step, built at once; Undo takes back every step on this tile (round 11 design, 1.5).
 * @param up Raise, else lower.
 */
static void MobileCornerStep(bool up)
{
	if (_corner.tile == INVALID_TILE) return;
	if (_pause_mode.Any()) {
		SetMobileBrushStatus(GetCornerStatus(), true);
		return;
	}
	if (IsMobileBuildWaiting()) return;
	TileIndex corner = GetCornerPoint(_corner.chosen);
	int h = TileHeight(corner);
	int target = up ? h + 1 : h - 1;
	if (target < 0 || target > _settings_game.construction.map_height_limit) return;
	MobileShape shape;
	shape.restore.push_back({corner, static_cast<uint8_t>(target)});
	TileArea area(_corner.tile, 1, 1);
	MobileShapePlan plan;
	PlanMobileShape(area, shape, plan);
	if (plan.steps.empty()) {
		SetMobileBrushStatus(GetString(STR_MOBILE_LEVEL_IN_THE_WAY, plan.stay_what != INVALID_STRING_ID ? plan.stay_what : STR_MOBILE_SHAPE_STAY_OTHER), true);
		return;
	}
	for (const MobileShapeCorner &c : plan.original) _corner.original.emplace(c.corner, c.height);
	{
		CommandResultCapture capture(false);
		PostMobileShape(area, shape);
		_corner.cost += capture.cost;
	}
	std::vector<MobileShapeCorner> restore;
	for (const auto &[c, height] : _corner.original) {
		if (TileHeight(c) != height || IsMobileBuildWaiting()) restore.push_back({c, height});
	}
	MobileBuildBrushDone(_corner.toolbar, area, std::move(restore), _corner.cost, 1);
	SetMobileBrushStatus(GetCornerStatus());
	MarkWholeScreenDirty();
}

void MobileCornerButtonsWindow::OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count)
{
	if (widget == WID_MCN_UP) MobileCornerStep(true);
	if (widget == WID_MCN_DOWN) MobileCornerStep(false);
}

/**
 * Corner: a tap on a tile puts knobs on its corners, the top one chosen.
 * @param toolbar The Landscaping toolbar.
 * @param tile The tile.
 */
void MobileCornerSelectTile(Window *toolbar, TileIndex tile)
{
	if (!IsValidTile(tile)) return;
	_corner.toolbar = toolbar;
	if (tile != _corner.tile) {
		_corner.tile = tile;
		_corner.original.clear();
		_corner.cost = 0;
		/* The top corner on the screen starts chosen. */
		_corner.chosen = 0;
		int best = INT_MAX;
		for (int i = 0; i < 4; i++) {
			int y = GetCornerKnob(i, ZoomLevel::Min).y;
			if (y < best) {
				best = y;
				_corner.chosen = i;
			}
		}
	}
	if (MobileCornerButtonsWindow *w = dynamic_cast<MobileCornerButtonsWindow *>(FindWindowById(WindowClass::MobileCornerButtons, 0)); w != nullptr) {
		w->Place();
	} else {
		new MobileCornerButtonsWindow(_mobile_corner_buttons_desc);
	}
	SetMobileBrushStatus(GetCornerStatus());
	MarkWholeScreenDirty();
}

/** Undo took the steps back: start counting again, and say the corner's height as it is now. */
void MobileCornerAfterUndo()
{
	if (_corner.tile == INVALID_TILE) return;
	_corner.original.clear();
	_corner.cost = 0;
	SetMobileBrushStatus(GetCornerStatus());
	MarkWholeScreenDirty();
}

/** Corner was put away: no knobs, no buttons. */
void MobileCornerEnd()
{
	CloseWindowById(WindowClass::MobileCornerButtons, 0);
	if (_corner.tile == INVALID_TILE) return;
	_corner.tile = INVALID_TILE;
	_corner.original.clear();
	SetMobileBrushStatus({});
	MarkWholeScreenDirty();
}

/**
 * A tap on the map with Corner: on a knob, that corner is chosen.
 * @param vp The viewport.
 * @param x Screen x.
 * @param y Screen y.
 * @return Whether a knob was hit.
 */
bool MobileCornerKnobClick(const Viewport &vp, int x, int y)
{
	if (_corner.tile == INVALID_TILE) return false;
	int reach = ScaleGUITrad(15 + 8);
	for (int i = 0; i < 4; i++) {
		Point k = GetCornerKnob(i, vp.zoom);
		int sx = vp.left + k.x - UnScaleByZoom(vp.virtual_left, vp.zoom);
		int sy = vp.top + k.y - UnScaleByZoom(vp.virtual_top, vp.zoom);
		if ((x - sx) * (x - sx) + (y - sy) * (y - sy) > reach * reach) continue;
		_corner.chosen = i;
		SetMobileBrushStatus(GetCornerStatus());
		MarkWholeScreenDirty();
		return true;
	}
	return false;
}

/**
 * Draw the Corner tool's knobs: round 30, each with its corner's height, the chosen one in select. Called from the
 * viewport's overlay pass, whose coordinates are unscaled viewport coordinates.
 * @param zoom The viewport's zoom.
 */
void DrawMobileCornerKnobs(ZoomLevel zoom)
{
	if (_corner.tile == INVALID_TILE || !IsMobileCornerSelected()) return;
	for (int i = 0; i < 4; i++) {
		Point k = GetCornerKnob(i, zoom);
		DrawMobileCornerKnob(k.x, k.y, TileHeight(GetCornerPoint(i)), i == _corner.chosen);
	}
}

/**
 * Is a tile outlined white by a landscaping tool: the stroke Brush is painting, or the tile Corner's knobs belong to
 * (round 11 design, 1.4 and 1.5)?
 * @param tile The tile.
 * @return Whether to outline it.
 */
bool IsMobileLandscapingOutline(TileIndex tile)
{
	if (IsMobileBrushTrail(tile)) return true;
	return _corner.tile == tile && IsMobileCornerSelected();
}
