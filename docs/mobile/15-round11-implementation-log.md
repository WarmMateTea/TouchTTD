# 15: Round 11 implementation log

Built from `handoffs/22-design-to-impl-round11.md` (boards in `handoffs/round11-concepts/`), in its ranked order (§4).

## Progress

| # | Item | State |
|---|---|---|
| 1 | Heights view + Shape (Level / Raise 1 / Lower 1, preview, one Undo) | Part A: built headless |
| 2 | Round 10 phone fixes (§3) | Part B: built headless (Glass) |
| 3 | Levelling preview for stations; airports, HQ, industries | Part C: built; stations tested headless |
| 4 | Brush | Part D: built; tested headless with the mouse |
| 5 | Smooth, Corner | Part E: built; tested headless |
| 6 | Join outline, Curve icon, station list cargo line | Part F: built; join and catchment tested headless |
| 7 | Frosted: shifted cache while panning | Part G: built; measured headless, phone figure to come |

## Part A: the heights view and Shape (14 Dec)

### Steps

1. **New module `src/mobile_terraform.cpp/.h`** (added to `src/CMakeLists.txt`):
   - `PlanMobileShape(area, shape, plan)` works a Shape out without any command:
     - the target height of each corner of the area;
     - the terraform steps that reach them, the corners around the area that have to follow, and the tiles that can't change ("stay");
     - the estimate.
   - `PostMobileShape(area, shape)` plans again on the map as it is now, then posts one `Command<Commands::TerraformLand>` per step (one corner, one level). It posts under `_mobile_quiet_costs` and shows one cost text at the end, as the Curve tool does.
   - The preview: `GetMobileShapePreview()` caches the pending Shape's plan; `GetMobileTileOverlay(tile, tint, label)` says what to draw over a tile.
   - The heights view:
     - its state;
     - the round map button `MobileHeightsButtonWindow` under the tree button, with the "Heights on" chip for 2 s the first time;
     - the legend `MobileHeightsLegendWindow` under the pill;
     - a 250 ms timer `UpdateMobileHeightsView()` that follows the construction toolbars.
   - The Shape picker `MobileShapePickerWindow` sits in the sheet slot as a picker, as tall as its content.
2. **`src/mobile_build.cpp`:**
   - `PendingSelection::shape` holds the action and its choices, or `restore` (exact corner heights, for Undo).
   - The new proc `DDSP_MOBILE_SHAPE` (`viewport_type.h`) is added to `TileCount`, `MobileBuildReviewWanted`, `WaitsForSecondTap` and the estimate-while-dragging list.
   - `ReplaySelection` hands Shape to `PostMobileShape`. `TrySelection` estimates it with `EstimateShape()` from the plan: no command, so the steps don't need testing one by one on land that hasn't changed yet. Paused, it's queueable like other construction.
   - Undo: `PlanUndo` records the corners the plan moves (`shape_restore`), and `MakeUndo` makes a Shape with `restore` set. Undo is a Shape too.
   - `SnapshotSelection` keeps the last choices (Level, to which height) when a new area is dragged or the area is resized.
   - Status line (two lines):
     - "Level to 3: 14 up, 9 down" / "Total £1,240 · drag a corner to resize";
     - while waiting for the second corner, "Height 3" / "Tap the opposite corner".
   - The tool's name isn't put in front of Shape's status.
   - `MobileBuildOnViewportClick` passes the tap to "Pick a tile" first.
   - `SetState` opens or closes the picker (`UpdateMobileShapePicker()`).
   - New accessors: `GetMobileShapeSelection()` and `GetMobileShapePending()`.
3. **`src/viewport.cpp`:**
   - `DrawTileSelection` asks `GetMobileTileOverlay()` for each tile and keeps the tile's projected corners with a tint (`_vd.tile_tints`) and/or a label (`_vd.tile_labels`).
   - `ViewportDrawMobileTileTints()` blends the tints after the ground sprites and before the outlines (the handle pass) and the buildings. On a tinted tile, the selection outline goes into the handle pass, so it stays on top of the tint.
   - The labels are drawn in the overlay pass, bold white with a 1 px dark outline, only on tiles at least 28 GUI px wide.
4. **`src/gfx.cpp`:** `GfxFillPolygonRGBA(shape, colour)`, a polygon blended with alpha (`GfxFillPolygon` only has palette fills). It does nothing on 8 bpp blitters.
5. **`src/terraform_gui.cpp`:**
   - The mobile Landscaping toolbar is Shape · Buy land · Demolish · More.
   - More (`MobileTerraformMoreWindow`, the shared More sheet class) holds the one-corner Raise and Lower (until Corner, item 5), Plant trees and Sign. Those tools stay in the toolbar inside a hidden `NWID_SELECTION` (`WID_TT_SHOW_PLACE_OBJECT`): `HandlePlacePushButton()` lowers the tool's widget, so the widget has to exist.
   - Shape is selected when the toolbar opens (`ShowTerraformToolbar`).
   - New widgets: `WID_TT_MOBILE_SHAPE` and `WID_TT_MOBILE_MORE`, at the end of the enum.
6. **`src/mobile_gui.cpp`:**
   - The heights button and the legend are placed in `RelocateMobileWindows`.
   - The new classes are shell windows; the picker is a sheet picker (`IsSheetPicker`).
   - `SetMobileTreesHiddenForLandscaping()` hides the trees while Landscaping is open; the tree button shows it.
   - `MobileWidgetMonoIcon(w, widget)` gives a widget its own mono icon when its sprite is shared: Shape → `shape`, the heights button → `heights`, Curve → `curve`. `widget.cpp` uses it for image buttons and tool buttons.
7. **New window classes** at the end of `WindowClass`: `MobileShapePicker`, `MobileHeightsButton`, `MobileHeightsLegend`. **New widget prefixes:** `WID_MSHP_`, `WID_MHT_`, `WID_MHG_` (checked: no collisions).

8. **Console `mobile_shape_bench [size]`:** times `PlanMobileShape()` for Level, Raise 1 and Lower 1 on a square area at the centre of the view. This is for the designer's question about whether Shape needs a "Calculating…" state.

### Tested (headless, Night, 1222×2714)

- **Opening Landscaping:**
  - Shape is selected;
  - the trees fade;
  - the heights view is on, with the legend "1 2" under the pill and the "Heights on" chip beside the button for 2 s.
- **First tap:** one tile with its height, and the status "Height 1 / Tap the opposite corner".
- **Second tap:** a 2 × 8 area. The picker opens: "Shape the land / 2 × 8 tiles · height 1", Level selected, "Most common 1" selected, "↑ 0 up · ↓ 0 down". The status says "The land is already like that" in red, and Build is disabled.
- **Raise 1:**
  - The preview tints 40 tiles amber with "+1": the area and its sloping edge.
  - The status reads "Raise 1: 40 tiles up / Total £5,694 · drag a corner to resize".
  - The target row hides, and the sheet shrinks to fit.
- **Build:** 27 steps (one per corner of the 2 × 8 area), cost £5,694 (exactly the estimate), one cost text. DONE reads "Undo · £5,049".
- **Undo:** 27 steps back; the land is at level 1 again. It cost £5,499, not the estimated £5,049, because lowering land randomly leaves rocks (`DoCommandFlag::ClearToRocks`, decided only when the command executes), and the next step pays to clear them. The estimate can't know this in advance.
- **`mobile_shape_bench 10`** on the server (flat land at height 1):
  - Level: 0.08 ms (nothing to do);
  - Raise 1: 2.7 ms (121 steps);
  - Lower 1: 10.4 ms (121 steps; lowering tests more tiles).
  - The phone figure is still to be measured on hilly land.

### Findings

- **The terraform command is relative and recursive.** `CmdTerraformLand(tile, SLOPE_N, up)` moves one corner (the north corner of `tile`) one level. `TerraformTileHeight()` then drags each orthogonal neighbour in the corner grid to within one level, recursively.
- **Planning in a model gives exact steps.** Shape repeats that recursion in its own height map (`MoveShapeCorner()`). Each step is planned against the heights the earlier steps leave, so the steps can all be posted at once, also in multiplayer, where the server runs them later in the same order.
- **The steps never overshoot.** Corners move toward targets that differ by at most one between neighbours (Level: all equal; Raise or Lower: the old shape ±1; Undo: the old land). A corner dragged along by a neighbour never passes its own target.
- **The game's own estimate of an area is rough.** `CmdLevelLand` estimates by testing each step on the unchanged map; its source says so ("completely off due to it basically counting terraforming double"). Shape's estimate adds up its own steps:
  - corners moved × `Price::Terraform`;
  - each tile's own cost the first time a step touches it, from its `terraform_tile_proc` tested with the final slope;
  - nothing on later touches of bare land (`ClearTile_Clear` charges nothing for grass of density 0);
  - the foundation cost again on later touches of other tiles.
- **What can't change is found by asking the tile.** Each touched tile is tested with `_tile_type_procs[type]->terraform_tile_proc(tile, {Auto, ForceClearTile, NoModifyTownRating}, z_min, slope)`, plus the bridge and tunnel checks `CmdTerraformLand` makes.
  - A tile that fails stays, and its four corners are frozen.
  - The plan is then worked out again, up to 8 rounds.
  - Water always stays (round 11 design, 1.3).
- **The terraform limit counts corners, not commands.** Each command uses up as many as it moves (`terraform_limit -= tile_to_new_height.size() << 16`). The plan counts the same (`corner_changes`) and refuses when it's over.
- **Which glyphs Manrope has:**
  - it has `·`, `−` (U+2212), `×`, `–`, `…` and the arrows `← ↑ → ↓`;
  - it does not have `▲ ▼` or `↗ ↘`, so the summary uses ↑ ↓ instead of the design's ▲ ▼, and "Along ↗ / ↘" (item 2) needs another way.
  - Check before using a symbol: `fc-query --format '%{charset}\n' media/baseset/Manrope-Variable.ttf`.

### Tips

- **The headless layout isn't always the same.** Two runs of `run_headless.sh` gave different sheet heights. Take a screenshot before every tap instead of replaying fixed coordinates.
- **`Debug(Facility::Misc, Severity::Info, …)` needs `-d misc=4`.** `Severity` counts up from Critical (0) to Trace3, so a temporary trace line is easiest with `Severity::Error` and `-d misc=1`.
- **A crash in `NWidgetLeaf::NWidgetLeaf` means a widget part is wrong:** `WWT_EMPTY`, `WWT_TEXT` and `WWT_LABEL` must have `Colours::Invalid`, or the constructor throws. The crash log in `/tmp/ttd-headless/crash*.json.log` has the stack.
- `MobileBuildOnViewportClick(vp, x, y)` gets screen coordinates: `TranslateXYToTileCoord(vp, x, y)` finds the tile.
- `RemapCoords()` gives viewport coordinates at `ZoomLevel::Min`. Divide with `UnScaleByZoom(v, vp.zoom)` for screen pixels, as the overlay pass does.
- **Widget comments must be ASCII.** The script API generator copies each widget's `///<` comment into `build/generated/script/api/script_window.hpp`. A `▲` or `·` breaks the line, and the build then fails with hundreds of "conflicts with a previous declaration" errors in that header. Find such characters with `grep -nP "[^\x00-\x7F]" src/widgets/*.h`.
- **In `english.txt`, write plurals as `{P "" s}`.** Watch out when generating lines from Python: `"tile{P "" s}"` in source code is two adjacent string literals, and the `""` disappears. strgen then fails with "Invalid number of plural forms".

## Part B: round 10 phone fixes (§3) and Back (14–15 Dec)

### Steps

1. **"Paused while you were away"** (`mobile_gui.cpp`):
   - In the TrueType skins, `ShowMobileResumeBanner()` sets `_mobile_paused_away` instead of opening the yellow banner.
   - The pill's label reads "Paused while you were away" (`STR_MOBILE_STATUS_PAUSED_AWAY`) and widens for it.
   - The pill's 30 ms timer clears the flag once the game runs, and lays the pill out again when it changes (`shown_away`).
   - Classic and Classic dark keep the banner.
2. **Opaque Glass popups and pages** (`mobile_skin.cpp`):
   - `_paint_opaque` is set in `MobileSkinBeginWindowPaint` for:
     - the popups (dropdowns, menus, the piece menu, confirmations, tooltips);
     - `MobileSettings`, `GameOptions`, `SaveLoad`, `GenerateLandscape` and `Help`.
   - In Glass, `DrawWindowSurface` paints these windows' panel surface in Night's #141A21 at 96 % and skips the frosted blur.
3. **On/off settings as switches** (`mobile_settings_gui.cpp`): in the TrueType skins, a boolean row draws `DrawMobileSwitch()` (48 × 28, at the end of the control, `GetSwitch()`), and a tap anywhere on the control flips it. Classic keeps its Off/On pair.
4. **Queue sheet** (`MobileBuildQueueWindow`):
   - The list's smallest height is one row, not three, so the sheet is as tall as its rows. The scrollbar count is set in the constructor, so the first layout already knows the rows.
   - The badge is `DrawMobileQueueBadge()`, the map's round one.
   - The note uses the normal font, secondary colour.
5. **Station picker:** "Along" followed by a diagonal arrow drawn with `GfxDrawLine` (X: ↗, Y: ↘). Manrope has no ↗/↘ glyphs (part A, findings). The strings `STR_MOBILE_STATION_ALONG_X/Y` were removed.
6. **Empty vehicle list** (`MobileTrainListWindow`):
   - Centred: the type's mono icon at 48, "No trains yet" (per type) in bold, and "Build a depot, then buy a train there" in secondary.
   - The scrollbar count is 2 while the list is empty, so the sheet keeps room for the message. The tap handler indexes the real list, so the extra rows can't be tapped.
7. **Back never exits** (`MobileHandleBack`): with nothing to close outside a game (the main menu), Back is consumed instead of falling through. With the menu open, Back already closed it (`IsMobileFlyoutOpen`).
8. **Queued item text:** "Station: Station: 1 × 5" lost its doubled prefix. The tool's name is added only when the text doesn't already start with it, as the status line does.

### Tested (headless, Glass)

- The menu is opaque. Settings is opaque, with the map only faintly through it.
- Phone settings show a switch in every on/off row; a tap flips it. The "Interface style" dropdown over the page is opaque.
- The station picker reads "Along ↗" / "Along ↘", with the arrows drawn.
- Paused, a queued station: the queue sheet is one row tall, with a round badge "1" and the note in the normal font.
- Vehicles with no trains: the train icon, "No trains yet", "Build a depot, then buy a train there", centred.
- `mobile_resume_banner` while paused: no banner. The pill reads "Paused while you were away", next to "1 queued".

## Part C: levelling offered by construction (§1.6)

### Steps

1. **Station levelling runs on Shape's planner** (`mobile_build.cpp`), not on `CmdLevelLand`:
   - `PlanMobileLevelling(area)` (`mobile_terraform.cpp`) picks the height most of the corners already have and plans a Shape Level to it. It returns a `MobileLevelOffer`: needed, possible, height, cost, and why not.
   - `TrySelection` offers it for rail stations and now airports (`IsAirportTap`).
   - `BuildResult` and `QueuedConstruction` keep `level_height` instead of the old corner pair.
   - `LevelConstructionGround()` posts the steps under a capture: on Build, and in `RunMobileBuildQueue`.
   - The curve tool keeps `PlanAreaLevelling` and `CmdLevelLand` for its pieces.
2. **Never a bare "Flat land required":** when levelling can't make the ground level (a corner of the area can't reach the height, `MobileShapePlan::unreached`), the status says what is in the way: "Water in the way", "House in the way" (`STR_MOBILE_LEVEL_IN_THE_WAY` with the stay name).
3. **The preview:**
   - `GetMobileTileOverlay()` draws the levelling plan on the construction's tiles (amber/blue with +1/−1, as Shape's preview) whenever a construction offers levelling.
   - The review flow's offer comes from `GetMobileLevelPreview()` (`mobile_build.cpp`). The other flows set theirs with `SetMobileLevelPreview()` / `ClearMobileLevelPreview()`.
   - The plan is cached and worked out again after each estimate (`_preview_generation`).
4. **Headquarters** (`mobile_company_gui.cpp`):
   - `Estimate()` turns "Flat land required" on the 2 × 2 footprint into an offer (`MobileOfferLevelling()`), with the status "Ground isn't level / Build levels it first (£X), then builds the headquarters".
   - `BuildPending()` levels the ground, estimates again, then builds. In multiplayer the levelling is only sent, so Build waits for a second tap, as stations do.
5. **Funded industries** (`mobile_industry_gui.cpp`): the same on the layout's bounding box (`GetFootprint()`). The game refuses slopes for industries as "Site unsuitable", the same error as for other reasons (water, too close to a town), so an industry can't be tested on land not yet levelled. The status says so: "Fund levels it first (£X), then funds the Coal Mine if the site suits it".
6. `ClearReviewHighlight()` in both windows clears the footprint and the levelling preview together.

### Findings

- **Industries and HQ use different errors for slopes.** `CmdBuildObject` (HQ) refuses a slope with `STR_ERROR_FLAT_LAND_REQUIRED`. `CheckIfIndustryTilesAreFree` uses `STR_ERROR_SITE_UNSUITABLE` for slopes and for most other reasons too.
- **Undo after "Level & build" removes the station but keeps the levelling,** as before.
7. The HQ and industry windows' errors are capitalised like the status line ("Can't build on water", was "can't build on water"), through `MobileCapitaliseError()`.

### Tested (headless, Night, hilly map)

- **A rail station on a slope:** the outline's tiles and the edge show amber "+1"; the status is "Station: Ground isn't level / Build levels it first: £1,295…"; the button is "Level & build".
  - Build levelled for exactly £1,295, then built the station for £1,560: money went from £100,000 to £97,145.
- **A station over the river:** "Can't build on water", the game's own error, not "Flat land required".
- **HQ:** "Build headquarters · £868" on flat land, and "Can't build on water" on the coast. A slope wasn't found in that view: **HQ and industries on a slope are still to test** (phone test list).

## Part D: Brush (§1.4)

### Steps

1. **Toolbar** (`terraform_gui.cpp`):
   - The main row is Shape · Brush · Buy land · Demolish · More (`WID_TT_MOBILE_BRUSH`, mono icon `brush` through `MobileWidgetMonoIcon`).
   - Selecting Brush opens its picker (`UpdateMobileBrushPicker`). `OnPlaceObject` starts a stroke (`MobileBrushBegin`) and starts sizing with the new proc `DDSP_MOBILE_BRUSH`. `OnPlaceDrag` paints the tile under the finger instead of stretching a rectangle, and `OnPlaceMouseUp` ends the stroke.
   - A 250 ms timer disables the button while paused and keeps the paused status up to date.
   - `IsMobileBrushSelected()` is defined at the end of the file.
2. **Touch** (`mobile_touch.cpp`): "Dragging in build mode moves the map" doesn't apply while Brush is selected. One finger paints; two fingers still pan and pinch.
3. **Painting** (`mobile_terraform.cpp`, the Brush section):
   - Each tile the finger enters moves the corners of the brush's tiles (1, 2 × 2 or 3 × 3, centred) that this stroke hasn't moved yet: up one, down one, or to the first tile's height (Flatten). A corner moves once per stroke, so going back over a tile does nothing until the finger lifts.
   - The moves are a Shape with `restore` targets, posted at once (direct manipulation, no review). The trail of the stroke is tinted amber.
   - Status during a stroke: "Brush · Raise: 7 tiles · £3,809 / Lift to finish this stroke" (`SetMobileBrushStatus`, shown by the review flow's status line while nothing is in review).
   - Out of money, the stroke stops with "Not enough money".
   - Paused: "Paused / Tap here to resume: Brush builds at once". The status tap already resumes the game.
   - In multiplayer a tile is skipped while the last steps are still on their way, so each plan sees the land its steps will meet.
4. **Undo** (`MobileBuildBrushDone`, `mobile_build.cpp`): the stroke's corners and their heights before it become a Shape `restore` selection. The Done state offers "Undo · £X", and Undo puts the stroke's land back.
5. **One cost text per stroke:** `PostMobileShape(…, cost_text = false)` while painting, then one text at the tile painted last.
6. The "Review before building" help text says that Brush always paints at once.

### Tested (headless, Night, mouse drag)

- The Brush picker shows Raise · Lower · Flatten, 1 tile · 2 × 2 · 3 × 3, and the hint.
- A 12-step stroke: 7 tiles raised with an amber trail. The status read "Brush · Raise: 7 tiles · £3,809", exactly what was spent.
- Lift: "Done · £3,809", "Undo · £3,179". Undo: 17 corners back, the land at level 1 again.
- **Not yet tested:** the finger (touch layer), two-finger pan during Brush, and the out-of-money stop (phone test list).

### Tips

- When a test step seems to do nothing, add a temporary `Debug(Facility::Misc, Severity::Error, ...)` trace, run with `-d misc=1`, and grep `/tmp/ttd-headless/openttd.log`. Brush's Undo "failed" twice in screenshots; the trace showed it worked, and the tap had simply come too early. Wait about 12 s after starting the headless game before the first console command.

## Part E: Smooth and Corner (§1.3, §1.5)

### Steps

1. **Smooth**, Shape's fourth action (`MobileShapeAction::Smooth`, `MobileShape::passes`, `WID_MSHP_SMOOTH`, mono icon `smooth`):
   - Each pass moves each corner of the area at most one step toward the average of its four neighbours, when the average is more than half a level away. This is done in integers: `2·sum` against `2·n·h ± n`.
   - The corners around the area are read, not moved.
   - Tapping Smooth again adds a pass (up to 5); the segment reads "Smooth ×2". The status reads "Smooth, 2 passes: 2 up, 4 down / Total £464 · tap Smooth for one more pass".
   - The preview cache also keys on `passes`.
2. **Corner** (More's first cell; `WID_TT_MOBILE_CORNER` in the hidden tool row, mono icon `corner` through `DrawMobileMoreCell(…, mono)`). The desktop's one-corner Raise/Lower left More.
   - **Knobs:** a tap on a tile puts knobs on its four corners. Each knob is round 30 with a white border (`DrawMobileCornerKnob` in `mobile_skin.cpp`), 34 GUI out from the tile along the line from its centre through the corner (`GetCornerKnob`), and shows the corner's height. The top one starts chosen, in select.
   - The knobs are drawn in the viewport's overlay pass (`DrawMobileCornerKnobs`). A tap within 23 GUI of a knob chooses it (`MobileCornerKnobClick`, checked first in `MobileBuildOnViewportClick`); a tap anywhere else picks a new tile.
   - **↑ / ↓:** a floating pair of round 44 buttons (`MobileCornerButtonsWindow`, new class `MobileCornerButtons`, widgets `WID_MCN_`) right of the knobs. It follows the tile every 50 ms when the map moves.
   - **Each tap is one step**, built at once: a Shape `restore` of that corner ±1, so neighbours follow as the game requires.
   - **Undo** (through `MobileBuildBrushDone`) takes back every step made on this tile. Afterwards `MobileCornerAfterUndo()` refreshes the status.
   - **Status:** "Corner: height 3 · tap ↑ or ↓ / £247 a step · tap another corner or tile". It stays shown in the Done state (the brush status takes priority there).

### Tested (headless, Night)

- More shows Corner, Trees and Sign.
- Corner on a level-1 tile: four knobs reading 1, the top one blue, with ↑/↓ to the right.
- ↑ twice: the corner reads 3, its neighbours 2; £1,332 was spent; "Undo · £1,122". Undo put all four corners back to 1.
- Smooth on a hilly 3 × 8 area: the first pass previewed changes at the slope's edge; tapped again, "Smooth ×2" previewed 2 up and 4 down.

### Findings

- `MoveWindowTo()` in `mobile_gui.cpp` is file-local. Windows outside that file move themselves (`SetDirty`, set `left`/`top`, `SetDirty`).

## Part F: join outline, Curve icon, station list cargo line (§2)

### Steps

1. **Join outline** (`viewport.cpp`, `IsMobileJoinedStationTile()` in `mobile_build.cpp`): while a station footprint is in review and joins a station, that station's tiles get the white outline the new tiles have. It is drawn into the handle pass, so tints don't cover it.
2. **Catchment** (TrueType skins):
   - the footprint's catchment (`_thd.outersize`) is a #9CC4FF fill at 16 % with a dashed light-blue border (`_vd.catchment_edges`, drawn with `GfxDrawLine`'s dash in the overlay pass);
   - a station's own coverage (`TileHighlightType::Blue`, the joined station's catchment) gets the same fill instead of the purple tile outlines.
   - Classic keeps the outlines.
3. **Curve icon:** `curve` in the rail toolbar's More cell, and in the More button once Curve was chosen from it (`DrawMobileMoreCell(…, mono)`, `DrawMobileIconButton(…, mono)`); the tool button already had it (part A).
4. **Station list cargo line** (`MobileStationListWindow`): every cargo waiting, most first, "Coal 120 tonnes · Passengers 40". Passengers and mail are a count (`{CARGO_TINY}`), freight comes with its unit (`{CARGO_SHORT}`). It reads "Nothing waiting" when nothing is. The parts are joined with `STR_MOBILE_STATIONS_CARGO_JOIN` ("{RAW_STRING} · {RAW_STRING}"), because a string starting with a space risks being trimmed.

### Tested (headless, Night)

- A second footprint next to Bondinghead South: "Join Bondinghead South"; the old station and the new tiles are outlined white; the catchment is a light blue fill with a dashed edge, with no purple grid.
- **Still to see on the phone:** the cargo line (needs cargo waiting).

### Note for the designer

- The design said "Coal 120 t". The game's short cargo text gives "120 tonnes" (`STR_TONS`), so the line reads "Coal 120 tonnes".

## Part G: Frosted, the shifted cache while panning (§2)

### Steps

1. In `DrawFrostedPanel()` (`mobile_skin.cpp`), while the map moves (less than `FROSTED_SETTLE` since the last move):
   - If the panel has a cached blur at the same zoom, it's drawn from that blur, shifted by the pan (`UnScaleByZoom(vp_left − cached vp_left)`, the same for top). The columns the shifted cache covers are row copies (`std::copy_n`); the strip it uncovers gets the plain tint (`blend`, one blend per pixel).
   - The cache isn't replaced while moving: once the map has been still for 150 ms, the full blur runs and is cached again, as before.
   - A pan bigger than the panel, a zoom, or no cache falls back to the old rule: the fast blur, or the plain tint when the fast blur was measured too slow.
2. `mobile_frosted_stats` prints "N panels shifted with the map while it moved, X ms average".

### Measured (headless, server, Glass, console `scrollto` one tile at a time from a settled view)

- 14 panels shifted, **0.79 ms** average per panel. The fast blur measured 1.6 ms there, over the 0.75 ms limit, so the server falls back to the tint.
- The first version, branching per pixel, took 1.1 ms; row copies brought it to 0.79 ms.

### Findings

- `std::memcpy` is banned by `safeguards.h` ("SAFEGUARD_DO_NOT_USE_THIS_METHOD"). Use `std::copy_n`.
- A shift can only reuse the cache from where the map last settled. A pan that starts with one big jump (as `scrollto` far away does) falls back for the rest of that move. A finger pan starts from rest, so it gets the shift.

## Part H: first phone test (17 Dec)

The phone link dropped several times (Tailscale went offline every few minutes, relay "sao"); the test was done in short bursts. Tests ran in a separate Sandbox game on mountains; the user's own game was left paused and untouched.

### Steps

1. Installed `TouchTTD-cf75e196ad`, then a build with traces (`MobileBuildTrace()` in `mobile_build.cpp`: one line per toolbar Build/Undo/✕ tap, per Undo and per Shape post, to Debug misc level 5 and on Android to the app's own log, tag `TouchTTD`). Read with `adb logcat -d -s TouchTTD:*`.
2. New retrying helpers in the scratchpad: `pa.sh` (adb with reconnects) and `ps.sh` (screenshots with retries).

### Seen on the phone (Night)

- **Heights view:** on when Landscaping opens; legend, "Heights on" chip, trees hidden. Off again with Railway, trees back.
- **Shape:** a 2 × 9 area over heights 2–4: "Level to 3: 14 up, 13 down / Total £2,911", the amber/blue preview with +1/−1. Built: £3,211 (the estimate was £300 short; see findings).
- **Undo works.** It looked like it didn't the first time because Undo is fast, and the screenshot after it showed land that changed little. The traces prove it: "undo: proc 29 restore 16 … undo done: failed false cost 3142", and the money dropped by that amount.
- **Brush with a finger:** a stroke painted 6 tiles with the amber trail; the status read "Brush · Raise: 6 tiles · £3,457 / Lift to finish this stroke". After lifting: "Done", "Undo". Undo restored 29 corners.
- **Corner:** knobs read 2, 2, 2, 1; choosing the low one and ↑ raised it to 2; "Undo · £187".
- **The Build sheet** has a "Recent" row (Landscaping · Shape, Landscaping · Corner).
- **Catchment:** the light fill with the dashed edge, on the phone too.

### Bugs found

- **"Along ↘" draws as a small tick** in the station picker on the phone (the ↗ one is fine). Probably the arrow's head and shaft drawn with `GfxDrawLine` at the phone's scale: to check in `DrawMobileOrientation` (`rail_gui.cpp`) with the phone's interface scale headless.
- **The heights legend garbles a swatch now and then** (a "2" over its neighbour) after the map changes. `MobileHeightsLegendWindow::Refresh()` re-lays it out; the old area may not be redrawn.
- **The estimate is lower than the cost on steep land** (£2,911 estimated, £3,211 charged; the Undo estimate £3,031, charged £3,142). Lowering land leaves rocks at random (`DoCommandFlag::ClearToRocks`, only when executing), and on mountains that happens more often (`RandomRange(height limit) <= z`). A later step of the same Shape then pays to clear them. Shown as a fixed estimate today; the design may want "about £X".
- The Brush picker covers the tool row: More can't be reached until the picker is closed with ✕ (the station picker does the same).

### Not done on the phone yet

- Glass screenshots; Settings switches; the queue sheet; the empty vehicle list; the pill "Paused while you were away" was seen (Night, the user's game, before the test).
- `mobile_shape_bench` and `mobile_frosted_stats`: the console didn't open from adb (`input keyevent 68`), and the link dropped.
- HQ and an industry on a slope; the station cargo line; the long-press cursor bug.

## Part I: fixes after the phone test, the round 12 report (17 Dec)

### Steps

1. **40bpp-anim blitter** (`src/blitter/40bpp_anim.cpp`): `DrawRectRGBA`, `WriteRGBA` and `BlurRect` clear the pixels' palette indices (`ClearAnimation`).
   - `DrawRectRGBA` blends over the colour a palette pixel shows (`AdjustBrightness(LookupColourInPalette(index), brightness)`).
   - The phone's OpenGL driver uses this blitter. Without the fix, an exact-colour fill kept the old palette index, and the GPU painted the old pixel. That's the garbled heights legend seen on the phone, and likely Glass panels over animated water. `32bpp-anim` had this fix since round 8.
2. **Frosted's shifted cache** now writes through `WriteRGBA` and `DrawRectRGBA`, so both animated blitters forget the old indices (part G wrote the screen buffer directly).
3. **"Along" arrow:** the arrow is placed from the measured text width, not from `DrawString`'s return value. When a partial redraw clipped the text away, that value was the button's left edge, and a stray arrow appeared there. Seen headless as an extra "↗" at the left of the selected button; the phone's "tick" was probably the same.
4. **Brush keeps the tool row:** `MobileToolbarWindow::PickerKeepsTools()` (new, `mobile_toolbar.h`), true for Brush's picker. More then replaces the Brush picker (`MobileTerraformMoreWindow` closes it, and reopens it on close while Brush is still selected).
5. **White outlines** for the Brush trail and Corner's tile (`IsMobileLandscapingOutline()`, drawn in the handle pass like the joined station).
6. **Queued constructions run as they were made:**
   - `ReplaySelection` runs `tap_post` and Shape before looking for the toolbar (they don't need one).
   - `RunMobileBuildQueue` reopens a closed toolbar for the replay (`OpenToolbarForReplay`) and closes it after.
   - A replay that sent nothing at all is a failure ("Nothing was built"), not "1 built · £0".
   - A queued rail station keeps the picker's orientation, class and type (`PendingSelection::picker`, `Get/SetMobileStationPickerChoices()` in `rail_gui.cpp`) and its join (`PendingSelection::join`, read by `GetMobileStationJoin()` through `_mb_replaying`). The replay presses the Station tool for it, so it isn't built as a waypoint.
7. **Strings:** "Level & build" status shortened to "Ground isn't level / Levelling first: £X" (also HQ and industries); the setting is now "Offer to level the ground", with help text covering airports, HQ and industries.
8. **Report:** `handoffs/23-impl-to-design-round12.md`. Screenshots (headless, 1222 × 2714): `screenshots/round11/`, full size in the release zip. The phone screenshots were deleted: every one showed another app's floating window at the right edge.

### Tested (headless)

- Queue a station (Along ↗), switch the picker to Along ↘, close the toolbar, resume: "1 built · £1,665", built along ↗. Before: "0 of 1 built · 1 failed: no suitable railway track" (replayed as a waypoint), then "1 built · £0" with nothing built.
- The legend through six views of a mountain map: clean (headless uses 32bpp-anim; **the 40bpp fix needs the phone**).
- No stray arrow in the station picker; Brush shows the tool row; More from Brush; Corner's tile outline; the Brush trail outline.

### Findings

- **The rail toolbar decides station or waypoint from its pressed button** (`WID_RAT_BUILD_STATION` lowered), and `HandleStationPlacement` reads the picker's globals (`_station_gui`). Anything that replays a station later must set both.
- **The phone uses `40bpp-anim`,** the server's headless game `32bpp-anim`. A drawing bug in only one of them never shows headless. When the phone shows garbage that the server doesn't, look at the blitter first.

### Tips

- **Don't reuse screenshot names between the phone and the headless game** (`q1.png` was both): an old file is read as a new one. Phone shots now get their own prefix.

## Part J: second phone check (18 Dec)

The link held for a few minutes (Tailscale direct; adb on a new port, 44631). Release `android-33512` installed. The tests ran in the test game; the phone went back to the app that was open (Claude).

### Measured on the phone

- **Heights legend after moving the map:** clean (levels 1–8). The 40bpp-anim fix (part I) works on the phone.
- **`mobile_shape_bench 10`** on hilly land (heights 2–4): Level 0.20 ms, Raise 1 0.26 ms, Lower 1 0.27 ms per plan. **No "Calculating…" state is needed.**
- **`mobile_frosted_stats` panning in Glass:**
  - fast blur: 0.20 ms a panel (the limit is 0.75), so the phone uses the fast blur;
  - shifted cache: **0.87 ms** a panel, slower than the fast blur here;
  - full blur: 1.6 ms average.

### Change

- **The shifted cache is used only where the fast blur is too slow** (`_frosted_fast_too_slow`; the server's headless game measures 1.6 ms there). On the phone, `40bpp-anim` also clears a palette byte for every pixel written, which makes the shift more expensive than the fast blur. The phone gets the fast blur while panning, so it keeps a blur and runs at 0.2 ms.

### Tips

- **The console opens over adb:** `input keyevent 68` (grave), then `input text "cmd%sarg"` (`%s` is a space) and `input keyevent 66`. `input keyevent 4` (Back) closes the keyboard. It failed on 17 Dec only because the link had dropped.
