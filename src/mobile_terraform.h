/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file mobile_terraform.h Shaping the land in the mobile layout: the heights view and Shape (round 11 design, 1). */

#ifndef MOBILE_TERRAFORM_H
#define MOBILE_TERRAFORM_H

#include "tile_type.h"
#include "tilearea_type.h"
#include "economy_type.h"
#include "strings_type.h"
#include "gfx_type.h"
#include "window_type.h"
#include "zoom_type.h"
#include <unordered_map>

/** What Shape does to its area. */
enum class MobileShapeAction : uint8_t {
	Level, ///< Everything to one height.
	Raise, ///< Everything one level up, keeping its shape.
	Lower, ///< Everything one level down, keeping its shape.
	Smooth, ///< One-level bumps and pits evened out; each pass moves a corner at most one step.
};

/** Which height Level levels to. */
enum class MobileShapeLevel : uint8_t {
	Lowest, ///< The lowest tile's.
	Common, ///< The height most tiles have.
	Highest, ///< The highest tile's.
	Pick, ///< A tapped tile's.
};

/** A corner of the land and a height for it. */
struct MobileShapeCorner {
	TileIndex corner; ///< The corner: the north corner of this tile.
	uint8_t height; ///< Its height.
};

/** What a Shape selection does: the action and its choices, or exact heights to restore (Undo). */
struct MobileShape {
	MobileShapeAction action = MobileShapeAction::Level; ///< The action.
	MobileShapeLevel level = MobileShapeLevel::Common; ///< Level: to which height.
	int picked = -1; ///< Level, Pick a tile: the tapped tile's height; -1 until a tile is tapped.
	uint8_t passes = 1; ///< Smooth: how many passes (each tap on Smooth adds one).
	std::vector<MobileShapeCorner> restore; ///< Undo: put these corners back to these heights; the action is ignored.
};

/** How a tile changes in a Shape plan. */
struct MobileShapeTile {
	int8_t change = 0; ///< The biggest change of its corners, in levels (signed).
	int8_t net = 0; ///< Its corners' changes added up: up or down.
	bool stay = false; ///< It can't change (a house, an industry, water...).
};

/** A worked-out Shape: what changes, the terraform steps that do it, and their estimate. */
struct MobileShapePlan {
	std::vector<std::pair<TileIndex, bool>> steps; ///< The steps: one corner one level up (true) or down, each a terraform command.
	std::vector<MobileShapeCorner> original; ///< The corners that change, with their heights before (for Undo).
	std::unordered_map<TileIndex, MobileShapeTile> tiles; ///< The tiles that change or stay, in and around the area.
	uint lowest = 0; ///< The area's lowest tile height.
	uint highest = 0; ///< Its highest.
	uint common = 0; ///< The height most of its tiles have.
	int target = -1; ///< Level: the height levelled to.
	uint up = 0; ///< Tiles going up.
	uint down = 0; ///< Tiles going down.
	uint stay = 0; ///< Tiles that can't change.
	StringID stay_what = INVALID_STRING_ID; ///< What the first tile that stays is ("house").
	Money cost = 0; ///< The estimate.
	Money cost_max = 0; ///< The most it can cost: lowering land may leave rocks that later steps pay to clear (round 12 design, 2.1).
	StringID error = INVALID_STRING_ID; ///< Why a corner couldn't reach its height, if one couldn't.
	uint corner_changes = 0; ///< Corner heights changed in total: what counts against the terraform limit.
	uint unreached = 0; ///< Corners of the area that can't get their height (something in the way).
};

/** Levelling offered by a construction that needs flat land (round 11 design, 1.6). */
struct MobileLevelOffer {
	bool needed = false; ///< The ground isn't level.
	bool possible = false; ///< Levelling makes it level.
	int height = 0; ///< The height it levels to.
	Money cost = 0; ///< What levelling costs.
	std::string why; ///< Why it can't: "Water in the way".
};

void PlanMobileShape(const TileArea &area, const MobileShape &shape, MobileShapePlan &plan);
MobileLevelOffer PlanMobileLevelling(const TileArea &area);
void PostMobileLevelling(const TileArea &area, int height);
bool MobileOfferLevelling(const TileArea &area, std::string &error, MobileLevelOffer &offer);
void SetMobileLevelPreview(const TileArea &area, int height);
void ClearMobileLevelPreview();
bool LevelMobileGround(const TileArea &area, int height);

/** What Brush does to the tiles it passes over (round 11 design, 1.4). */
enum class MobileBrushMode : uint8_t {
	Raise, ///< One level up.
	Lower, ///< One level down.
	Flatten, ///< To the height of the first tile the stroke touched.
};

void MobileBrushBegin(Window *toolbar, TileIndex tile);
void MobileBrushPaint(TileIndex tile);
void MobileBrushEnd();
void UpdateMobileBrushPicker(bool selected);
bool IsMobileBrushPickerOpen();
void UpdateMobileBrushStatus();

void MobileCornerSelectTile(Window *toolbar, TileIndex tile);
void MobileCornerEnd();
void MobileCornerAfterUndo();
bool MobileCornerKnobClick(const struct Viewport &vp, int x, int y);
void DrawMobileCornerKnobs(ZoomLevel zoom);
bool IsMobileLandscapingOutline(TileIndex tile);
void PostMobileShape(const TileArea &area, const MobileShape &shape, bool cost_text = true);
uint GetMobileShapeHeight(TileIndex tile);

const MobileShapePlan *GetMobileShapePreview();
void InvalidateMobileShapePreview();
bool GetMobileTileOverlay(TileIndex tile, Colour &tint, std::string &label);

bool IsMobileHeightsViewOn();
void UpdateMobileHeightsView();
Window *UpdateMobileHeightsButton();
void UpdateMobileShapePicker();
bool IsMobileShapePickerOpen();
bool MobileShapePickTile(TileIndex tile);
bool IsMobileShapePicking();
void MobileShapeBenchmark(uint size);

#endif /* MOBILE_TERRAFORM_H */
