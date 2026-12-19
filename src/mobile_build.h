/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file mobile_build.h Review-before-building for construction tools in the mobile layout. */

#ifndef MOBILE_BUILD_H
#define MOBILE_BUILD_H

#include "signal_type.h"
#include "window_type.h"
#include "tile_type.h"
#include "economy_type.h"
#include "gfx_type.h"
#include "strings_type.h"
#include "station_type.h"
#include "direction_type.h"
#include "tilehighlight_type.h"
#include "track_type.h"
#include "tilearea_type.h"

struct Viewport;

/** States of a construction in the mobile layout; see the round 2 design, section 5. */
enum class MobileBuildState : uint8_t {
	Idle, ///< A tool may be selected, nothing is pending.
	Dragging, ///< A selection is being dragged (or one end of a pending one adjusted).
	Pending, ///< The selection is frozen on the map, waiting for Build or Cancel.
	Done, ///< The construction succeeded; Undo is offered for a while.
	BridgePicking, ///< A bridge span is selected and the bridge list is open.
};

/** What confirming the pending selection does. */
enum class MobileBuildKind : uint8_t {
	Build, ///< Build something.
	Remove, ///< Remove track (or another piece of infrastructure).
	Demolish, ///< Clear an area.
	Convert, ///< Convert rail (or signals) to another type.
	Change, ///< Turn an existing signal.
};

/** What to do with a click on the main viewport. */
enum class MobileViewportClick : uint8_t {
	NotHandled, ///< Handle the click as usual.
	Consumed, ///< The click was used.
	Pan, ///< Don't place anything; let the click start panning the map.
};

bool MobileBuildReviewWanted(const Window *w);
bool MobileBuildUnaffordable(Money cost, std::string &error);
bool IsMobileSignalConvertOn();
bool MobileBuildCanRotate();
bool MobileBuildTapPending(Window *w, TileIndex tile, struct OrthogonalTileArea area, void (*post)(TileIndex tile), StringID label, int catchment = -1);
void MobileBuildOnRelease(Window *w);
void MobileBuildOnSizingUpdate(Window *w);
MobileViewportClick MobileBuildOnViewportClick(const Viewport &vp, int x, int y);
void MobileBuildOnPlacementReset();
bool MobileBuildTunnelTap(Window *w, TileIndex tile);
bool MobileBuildDepotTap(Window *w, TileIndex tile);
void MobileBuildRotateDepot();
TileIndex GetMobileBuildPendingTile();
bool GetMobileBuildDepotArrow(TileIndex tile, DiagDirection &dir);
bool GetMobilePendingStationSize(uint &x, uint &y);
bool GetMobilePendingStationSize();
void MobileBuildStationResize(uint x, uint y);
void MobileBuildStationResize();
const std::vector<StationID> &GetMobileStationJoinCandidates();
StationID GetMobileStationJoinShown();
void MobileBuildSetStationJoin(StationID station);
bool GetMobileStationJoin(StationID &join, bool &adjacent);
void ShowMobileJoinDropDown(Window *w, WidgetID widget);
void OnMobileJoinChosen(int index);
void MobileBuildBridgeResult(bool success, Money cost, TileIndex start, const std::string &error);
void MobileBuildBridgeListClosed();
bool MobileBuildMeasurementTooltipsAllowed();

void MobileBuildConfirm();
void MobileBuildCancel();
void MobileBuildUndo();
bool MobileBuildBack();
void MobileBuildSetToolHint(StringID hint, StringID tool_name = INVALID_STRING_ID);

/** A part of a track line laid by the mobile layout: plain track, or a bridge offered over water (round 9 design, 6). */
struct MobileLinePart {
	TileIndex from; ///< First tile.
	TileIndex to; ///< Last tile.
	bool bridge = false; ///< A bridge from \c from to \c to (its heads).
	uint bridge_type = 0; ///< The bridge's type.
};

/** What a span of a laid line crosses (round 9 design, 6). */
enum class MobileCrossing : uint8_t {
	Water, ///< Sea, river or canal: bridged by default.
	Road, ///< A road: a level crossing by default.
	Rail, ///< A track across ours: a flat crossing by default.
	Valley, ///< Lower ground between two tiles of the same height: the track follows the ground by default.
};

/** A stretch of a laid line that a bridge can cross: water, a road or a track (round 9 design, 6). */
struct MobileBridgeSpan {
	TileIndex from; ///< The bridge's first head.
	TileIndex to; ///< Its other head.
	MobileCrossing crossing; ///< What lies between.
	bool used = false; ///< A bridge is built here.
	uint bridge_type = 0; ///< Which.
	bool blocked = false; ///< Water no available bridge can cross: the line can't be built (round 9 design, 6).
	uint longest = 0; ///< For a blocked span: the longest available bridge, in tiles between its heads.
};

void PostMobileRailLine(std::span<const MobileLinePart> parts, uint8_t track, bool remove);
void PostMobileRoadLine(std::span<const MobileLinePart> parts, bool remove);
size_t GetMobileBridgeSpanCount();
int GetMobileBridgeSpanTile(TileIndex tile);
const MobileBridgeSpan *GetMobileBridgeSpan(size_t index);
void ShowMobileBridgeSpanList(class Window *chip, int widget, size_t index);
void MobileBuildSetSpanBridge(size_t index, int bridge_type);
bool GetMobileBridgeSpanScreenPoint(size_t index, Point &pt);
std::vector<Point> GetMobileHandleScreenPoints();
std::string GetMobileBridgeSpanDetail(size_t index);
bool MobileBuildCanQueue();
void MobileBuildStatusClicked();
bool MobileBuildShowPieceMenu(TileIndex tile);
bool MobileBuildShowPieceMenuForPending();
bool MobileBuildAskRemoveQueued(TileIndex tile);
/** A part of a curve laid by the Curve tool: a track piece, or a bridge or tunnel on a straight run. */
struct MobileCurvePart {
	enum Kind : uint8_t { Piece, Bridge, Tunnel, Level };
	Kind kind = Piece; ///< What it is.
	TileIndex tile; ///< The piece's tile; a bridge's or tunnel's first head; for levelling, one corner of the area.
	Track track; ///< The piece's track; for a bridge or tunnel, the straight track it carries.
	TileIndex end = INVALID_TILE; ///< A bridge's or tunnel's other head; for levelling, the corner whose height the area gets.
	TileIndex levelled = INVALID_TILE; ///< For levelling: the tile it flattens for a piece.
	uint bridge_type = 0; ///< A bridge's type.
};

void PlanMobileCurve(TileIndex from, TileIndex to, std::vector<MobileCurvePart> &parts);
TrackBits GetMobileCurveTracks(TileIndex tile);
bool IsMobileCurveShown();
int GetMobileQueueOverlap(size_t index);
void MobileBuildSetTrackPiece(int index);
void StyleMobileBuildConfirm(class NWidgetCore *confirm, MobileBuildKind kind);
size_t GetMobileBuildQueueSize();
Money GetMobileBuildQueueCost();
void ClearMobileBuildQueue();
bool GetMobileBuildQueueItem(size_t index, std::string &text, Money &cost);
int GetMobileQueueTile(TileIndex tile, bool &badge, HighLightStyle &dir, uint &side);
void RemoveMobileBuildQueueItem(size_t index);
void ShowMobileQueueResult(const std::string &text, bool failed);
uint8_t GetMobileRailToolbarType();
void MobileBuildReestimate();

struct MobileShape;
const MobileShape *GetMobileShapeSelection(TileArea &area, bool &pending);
MobileShape *GetMobileShapePending();
bool GetMobileLevelPreview(TileArea &area, int &height);
std::string MobileCapitaliseError(std::string text);
std::string GetMobileUndoLabel(Money cost);
void GetMobileBuildQueueArrow(size_t index, int &arrow, std::string &after);
void SetMobileBrushStatus(std::string status, bool error = false);
void MobileBuildBrushDone(const Window *toolbar, const TileArea &area, std::vector<struct MobileShapeCorner> &&restore, Money cost, uint tiles);
bool IsMobileBrushSelected();
bool IsMobileCornerSelected();
bool IsMobileJoinedStationTile(TileIndex tile);
void MobileBuildTrace(const std::string &text);

MobileBuildState GetMobileBuildState();
MobileBuildKind GetMobileBuildKind();
std::string GetMobileBuildStatus(TextColour &colour);
void DrawMobileToolbarStatus(const Rect &r, bool tools_hidden);
bool MobileBuildCanConfirm();
bool IsMobileBuildWaiting();

/** A signal a pending selection would build: drawn as a ghost on the map. */
struct MobileGhostSignal {
	TileIndex tile; ///< Its tile.
	uint8_t bits; ///< The signal positions on the tile (as the tile's present-signal bits).
	SignalType type; ///< Its type.
	SignalVariant variant; ///< Electric or semaphore.
};

extern std::vector<MobileGhostSignal> *_mobile_ghost_recorder;
const MobileGhostSignal *GetMobileGhostSignal(TileIndex tile);
bool MobileBuildCanCancel();
bool MobileBuildHasUndo();
Money GetMobileBuildUndoCost();
bool IsMobileBuildHandleTile(TileIndex tile);
bool MobileBuildHandleError(const std::string &message);
void MobileBuildRevealPending();

#endif /* MOBILE_BUILD_H */
