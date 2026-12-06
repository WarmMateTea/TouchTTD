# Round 8: choosing what to build, the vehicle window, Glass and Night, icons

Design input: `handoffs/16-design-to-impl-round8.md` (reply to `handoffs/15-impl-to-design-round8.md`). Icons: `media/mobile_icons/` (84 icons from the design session: `svg/` sources, `png/18|36|72` white on transparent, `manifest.json`).

## User decisions on the handoff

- **"Build reopens the last toolbar" is NOT added.** The design asked for a new setting, off by default, which would reverse round 1's default. The user decided to leave the existing setting as it is: `gui.mobile_build_picker` ("Build button always opens the category picker"), off by default, so the Build button keeps reopening the last toolbar. The Build sheet (§1.1) replaces the old category flyout wherever that flyout opened: no last toolbar yet, the picker setting on, or "Something else…" in a type chip.

## Progress (the design's ranked list, §8)

| # | Item | State |
|---|---|---|
| 1 | Vehicle window: list, page, card, orders drag (§3) | Built (parts B–E), verified on the phone (part F) |
| 2 | Build sheet + labelled toolbar (§1.1, §1.2; no new setting, see above) | Built: 2a Build sheet (part G), 2b chip, labels, More grid, status line (part H) |
| 3 | Second-tap laying (§1.3) | Built (part J), haptic tick not yet (no haptics bridge) |
| 4 | "Tap the map to close panels" (§2) | Built (part K); chat keyboard rule not done |
| 5 | Tables and scrolling tokens + overlay scrollbar (§5) | Built (parts L, N): overlay thumb, row tokens, total rows; thumb fade and header rows not yet |
| 6 | Icon integration (§6) | Built (part O) for Flat and Glass: tools, dock, More, Build sheet, pill buttons; the type chip and rows still use sprites |
| 7 | Night skin + the pilot shell for Glass and Night (§4.1, §4.2) | Night skin (part P); floating shell, unfilled hub buttons, one-line pill (parts Q, R); capsule Build, round minimap, round handles, AA corners not yet |
| 8 | Glass: no map text under panels, tokens, shell (§4.3 c, §4.4) | Built (parts P–S): map text hidden under panels, tokens, floating shell; pixel-font symbols and weight 600 labels not yet |
| 9 | Smaller fixes (§7) | Resume banner and the menu exit pair built (part T); selected-tab tokens in Classic and Classic text.secondary not yet |
| 10 | Frosted estimate (§4.3), report only | Written: `handoffs/17-impl-to-design-round9.md` §3; the Android blitter to confirm on the phone |

---

## Part A: the mono icon sheet in the game (§6, first because items 1, 2, 7 and 9 need it)

The order is changed on purpose: the vehicle page (grip, rename), the labelled toolbars, Night and the ⚠ all draw these icons.

- **Packing** (`tools/mobile/pack_icons.sh`): the 72 px PNGs go into one atlas, `media/baseset/mobile_icons.png` (12 per row, 864×504), with the ids in `mobile_icons.txt` (the manifest's order). `media/baseset/CMakeLists.txt` copies both to `baseset/`, which `os/android/build.sh` copies into the APK's assets, like the fonts. Rerun the script when the designer redraws icons. The sources stay in `media/mobile_icons/` (svg, png at 18/36/72, manifest).
- **Loading and drawing** (`src/mobile_icons.cpp`):
  - The atlas is read with the game's file functions (`FioFOpenFile`, baseset directory) and decoded with libpng's simplified API (grey + alpha; only the alpha is used). libpng is in both builds (`WITH_PNG`).
  - An icon at a pixel size is scaled from 72 px by averaging a 4×4 grid of samples per pixel, then encoded like an anti-aliased font glyph: palette index 1 with the coverage as alpha (`SpriteType::Font`). Without alpha (8 bpp) a pixel counts only above 112 coverage, so strokes don't grow.
  - Sprites are cached per (icon, size) and dropped when the blitter changes.
  - `GfxBlitTintedSprite` (`gfx.cpp`) draws such a sprite with index 1 remapped to the tint, so one sprite serves every skin's colour.
- **API** (`mobile_icons.h`): `HasMobileIcon(id)`, `DrawMobileIcon(id, x, y, size, colour)`, `DrawMobileIconCentred(id, rect, size, colour)`. They return false when the icon is missing, so the caller draws its classic fallback.
- **First use, ⚠ (§7.1):** `DrawMobileStatusWarning` (`mobile_gui.cpp`) starts every error in a build status line (rail, road and the generic toolbars). It draws the `warning` icon at the text's height, in `text.warning` (Classic: red, `PC_RED`), in every skin, falling back to the old warning sprite.
- **Verified headless:** a paused game's build estimate ("Paused · tap ▶ to build") shows the red ⚠ in Classic and the orange one in Flat (`screenshots/round8/P-status-warning-classic-flat.png`).

### Tips

- A forward `struct Sprite;` is enough for `gfx_func.h` (it's included by the script API, which doesn't see `spritecache_type.h`).
- `Blitter::GetScreenDepth()` isn't const: keep a non-const `Blitter *`.
- To get a red status line headless without hunting for an unbuildable tile: pause, then tap with a tool.

---

## Part B: the vehicle list (§3.1, batch 1a)

- **Tabs** (`MobileHubTabsWindow::GetWidgetString`, `mobile_gui.cpp`): the Vehicles hub's tabs count the company's vehicles, "Trains 3" (`group_all[type].num_vehicle`, `STR_MOBILE_TAB_COUNT`). The tabs window already redraws every 250 ms.
- **Filters**: the group and sort dropdowns are 40 tall.
- **Rows** (`MobileTrainListWindow`, 56 tall, `LIST_ROW`):
  - the vehicle's sprites, then the name over a status line, profit this year (`text.money` / `text.negative`) over "this year" (small font) at the end;
  - a line between rows.
- **Status line**: `GetMobileVehicleStatus()` follows the desktop vehicle window's status bar (`VehicleViewWindow::GetVehicleStatusString`), without its hover cases, in the mobile layout's words: "Heading to X", "Loading at X", "Stopped in depot", "Broken down", "Waiting for free path", "Can't reach X", "No orders", …
  - `GetMobileVehicleStatusLine()` adds " · 58 km/h" while the vehicle moves.
  - Problems (stopped, broken down, lost, …) use `text.negative`, the rest the secondary colour.
  - The vehicle page (1b) uses the same function.
- **Footer** (48, pinned): Manage groups · Replace · **+ New train** (green).
  - "+ New train" lists the company's depots of the type (`GetDepotVehicleType`, `IsTileOwner`); one depot opens directly, several open a dropdown of their names; then the mobile depot window.
  - It's hidden without a depot (`WID_MTL_SEL_NEW`).
  - New widgets, appended: `WID_MTL_MANAGE`, `WID_MTL_SEL_NEW`, `WID_MTL_NEW`.
- **Deviation:** the design's footer has only Manage groups and + New train. "Replace vehicles" (autoreplace) had no other place, so it stays as the middle button. The profit total line is gone (the design doesn't show it).
- Screenshot: `screenshots/round8/P-vehicle-list.png` (`b11test.sav`).

---

## Part C: the vehicle page (§3.2, batch 1b)

`MobileTrainWindow` (`mobile_vehicle_gui.cpp`) keeps its working parts: the order and timetable lists, adding stops, the vehicle cells, the per-vehicle detail blocks, and the service interval. Its frame is rebuilt (`_nested_mobile_train_widgets`):

- **Header (44), one row:** ‹ Trains (`WID_MTR_BACK`, 75) · the name with the `rename` icon (a tap renames) · ⋯ (40) · ✕ (40).
  - ‹ closes the page. When no list of that type is open (the page came from the map), it opens the Vehicles hub's list.
  - ✕ closes the whole sheet when the page is the sheet's overlay (`IsMobileSheetOverlay`, `CloseMobileSheetFromPage`); elsewhere it closes the page.
- **The hub's title and type tabs are hidden on the page:** in `RelocateMobileWindows` the page is placed at the slot's top, and the tabs window moves off screen while a `VehicleView` is the sheet's overlay.
- **Summary block (always visible):**
  - the sprite strip, the state (`GetMobileVehicleStatus`, part B; "Add two stops" while it can't start), and "58 km/h · this year £x · last year £y";
  - on the right, Start/Stop (80×40) and **Follow** (80×32, `WID_MTR_FOLLOW`), which sets the main viewport's `follow_vehicle` (and scrolls there) or clears it.
- **Tabs (44):** Overview · Orders · Timetable. Overview is the round 5 Details tab rebuilt, and the page opens on it (`details = true` by default). Adding stops still switches to Orders.
- **Overview** (`WID_MTR_OVERVIEW`): one scroll area, pixel-scrolled (`overview_scroll`). Rows (`GetOverviewRows`):
  - **Vehicles** (52): "1 engine, 4 wagons" over the main cargo's capacity and load, and **[+ Add]** (green, enabled only when a train is stopped in a depot). A tap on the row shows or hides the vehicle cells below it (Sell / Refit / Details per vehicle, the round 5 cells).
  - **Service** (52): the interval over "Last service n days ago", with − and +.
  - **Reliability** (48): with a bar in the go colour on a well.
  - **Age** (48): "Age n of m years" over "Built y · value £".
  - **Group** (48): the touch list of groups (✓ on the current one, New group).
  - **Engine details** (48): "<engine> and wagons" over "speed · power · weight · £/year". It opens a fourth plane: ‹ Overview, the cells, and the per-vehicle blocks (`WID_MTR_DETAILS_BACK`). A cell's Details opens it too.
- **Footers per tab** (`WID_MTR_SEL_FOOTER`):
  - Orders: [+ Add stops] · [Skip to…] (a list of the orders: `SkipToOrder`);
  - Timetable: [Autofill] · [Start ▾] · [More ›];
  - Overview: none.
- **⋯ menu** (`ShowVehicleMenu`, titled with the name): Show on map · Send to depot · Service at depot (`DepotCommandFlag::Service`) · Clone · Refit… · Sell… (red). Sell asks first, and says "Stop it in a depot first" when it can't. On the Timetable tab the menu also has "Clear timetable", which had no other place in the design's footer. Rename and grouping are gone from the menu.
- **Removed from the window:** the bottom row (Show on map, Depot, Clone), the Details tab's Add vehicles button and service row, and the Clear timetable button. Their enum values stay (script API); their click code is still reached from the ⋯ menu.
- New widgets, appended: `WID_MTR_BACK`, `WID_MTR_FOLLOW`, `WID_MTR_OVERVIEW`, `WID_MTR_OVERVIEW_SCROLL`, `WID_MTR_SEL_FOOTER`, `WID_MTR_SKIP`, `WID_MTR_DETAILS_BACK`.
- Screenshots: `screenshots/round8/P-vehicle-page-overview.png`, `-orders.png`, `-menu.png`.
- **Not yet:**
  - the selected tab's `select` colours (§3.2, Classic #3A3A3A with white text) come with the smaller fixes (§7);
  - the order rows and dragging (1c);
  - the card (1d).

---

## Part D: order rows and dragging (§3.3, batch 1c)

- **Rows** (52, `MOBILE_ORDER_ROW`; `MobileTrainWindow::DrawOrderRow`):
  - grip (28, the `grip` icon in the secondary colour; three bars without the icon sheet);
  - a round number badge (18, the number in the small font);
  - the name over its options (secondary);
  - ⋯ (the order's own menu, as before; a tap on the row still opens it).
- **The current order:** a 4 px bar at the row's start in `select` (`MobileSkinSelectColour`; Classic: the darkest grey) and a **NOW** chip after the name. The ▸ is gone.
- **Dragging** (`DrawOrders`, `PickUpOrder`):
  - **From the grip**, a drag starts at once. A new hook, `Window::OnDragStart` (`window_gui.h`), lets a window take a one-finger drag as it starts. The touch layer (`StartDrag`, `mobile_touch.cpp`) asks it before list scrolling, then treats the gesture as a long-press item drag (`OnLongPressMove` / `OnLongPressEnd`).
  - **Anywhere else on the row**, a drag starts after a long press, as before.
  - **The lifted row** is drawn last, under the finger at the height it was grabbed (`drag_grab`), with a 2 px darker edge as a shadow.
  - **The other rows move aside** around an empty slot with an inset outline where the order will land.
  - **Auto-scroll:** within 32 of the list's top or bottom, a row every 180 ms. It continues while the finger is held still (a 60 ms timer).
  - **Lifting outside the list cancels.** Lifting on the list moves the order (`MoveOrder`).
- No buttons for moving orders, as designed.
- Screenshot (rows): `screenshots/round8/P-order-rows.png`. The drag is touch-only: to verify on the phone.

---

## Part E: the card (§3.4, batch 1d)

- **A map tap** on a vehicle (`HandleViewportClicked`, `viewport.cpp`) calls `ShowMobileVehicleFromMap()` in the mobile layout.
  - In portrait without a hub open, it opens the vehicle window as a **card** (`MobileTrainWindow::card`): header and summary block as on the page, then three summary buttons (`WID_MTR_CARD`): Orders "3 stops", Timetable "not set / on time / n days late / early" (`lateness_counter`), Details "90% · 0 yrs". Below them, a grabber.
  - The tabs are hidden (`WID_MTR_SEL_TABS`), there is no footer, and the sheet is only as tall as the card (`GetSheetSlot`: `IsMobileVehicleCard`).
  - **Follow is on** when the card opens (the viewport's `follow_vehicle`).
  - In landscape, with a hub open, or when the vehicle's window is already open, it shows the full page as before.
- **Opening the full page:** a summary button opens the page on that tab (Details → Overview), full height (`SetMobileSheetFull(true)`). Dragging the card up 24 px does the same (Overview): a one-finger drag on the card is taken with `OnDragStart`.
- **Opened from the list**, a vehicle goes straight to the page (unchanged).
- **Bugs found and fixed while testing:**
  - **Crash** when Follow was turned off on the mobile page: `ViewportData::CancelFollow` raised the desktop vehicle window's `WID_VV_LOCATION`, which the mobile window doesn't have (`GetWidget` assert). In the mobile layout it now just redraws the window.
  - **The page stayed card-sized** after leaving the card. A selection's resize step is the one all its planes share, and the card panel had resize 0, so the window's `resize.step_height` was 0 and `FitWindowTo` couldn't grow it. The card panel is now resizable like the other planes; the card's sheet height still comes from its smallest size.
- **Test aid:** the console command `mobile_vehicle_card <id>` opens a primary vehicle as a map tap does (`console_cmds.cpp`). Hitting a moving vehicle with a scripted tap was unreliable headless. In `b11test.sav` the train is one of ids 0–5; trying them all opens it.
- Screenshot: `screenshots/round8/P-vehicle-card-then-page.png` (card, then Orders after tapping its summary).

### Tips

- `run_headless.sh` loses stderr (its log stays empty, even for Critical debug lines). For a quick value, append to a file in the scratchpad from the code under test (`fopen` needs `#undef fopen` after `safeguards.h`), and remove it before committing.

---

## Part F: on the phone (3 Dec)

Build `bab2c2406e`, the user's own game (Classic), driven over adb (port 33385; wireless debugging had moved again):
- **Vehicle list:** "Trains 2", the rows with sprites, status ("Heading to Lufield Valley · 58 km/h") and profit, and the footer (`phone-vehicle-list.png`).
- **Vehicle page:** header, summary with Stop and Follow, Overview rows. A tap on the Vehicles row opens the cells (`phone-vehicle-page-overview.png`).
- **Orders:** grips, badges, NOW and the current-order bar (`phone-vehicle-orders.png`).
- **Grip drag, one finger** (`adb shell input swipe` is a real single touch): the order lifts at once under the finger with its shadow, the other row moves up and the empty slot shows. Lifting moved the order. It was moved back afterwards, so the user's orders are unchanged (`phone-order-drag-mid-and-after.png`).
- **Card:** opened with `mobile_vehicle_card` (the train sprite is too small to hit reliably with a scripted tap at that zoom). It shows the three summaries, Follow on, and the map centred on the train (`phone-vehicle-card.png`). **Swiping up** from the grabber opens the full page on Overview.
- **Device pass item 9, "Dragging in build mode moves the map":** with the track tool selected, a one-finger drag pans and lays nothing; the hint reads "Tap to start · drag the end to stretch" (`phone-build-drag-pans.png`).
- Not yet with the user's own finger: the long-press drag of an order row (adb can't hold still then move in one gesture).
- Seen: during a drag the mouse pointer is drawn at the finger (the touch layer moves the cursor into the window). Small; left as is.

---

## Part G: the Build sheet (§1.1, batch 2a)

- **New window** `MobileBuildSheetWindow` (`mobile_gui.cpp`):
  - class `WindowClass::MobileBuildSheet`, appended at the end of the enum;
  - widgets `WID_MBS_TITLE/CLOSE/LIST/SCROLL` (a new prefix, no collision).
- **Placement:** in the sheet slot (`MobileShowInSheet`), full height in portrait (`_sheet.full`), the side panel in landscape.
- **Title:** "What do you want to build?" with ✕.
- **Sections and tiles:**
  - **Rail:** one tile per rail type the desktop's dropdown lists (`GetRailTypes(true)` without hidden types), named with the type's name and its toolbar icon (NewGRF types too); types the company can't build yet are greyed and can't be tapped.
  - **Road and tram:** the road types, then the tram types (only listed when they exist).
  - **Water:** Canals, Locks, Docks.
  - **Air:** Airports.
  - **Land:** Landscaping, Trees, Signs.
- **Tiles:** 4 per row in portrait, 3 in landscape, 56 tall (the width follows from the columns), icon then name (up to 2 lines). The last tile used is drawn lowered (`_last_build_sheet_tile`). The sheet refreshes every 2 s, so new types appear as years pass.
- **A tap** sets the type (`_last_built_railtype` / `roadtype` / `tramtype`), opens that category's toolbar (`OpenBuildCategory`, which closes the sheet), and selects the tile's tool when it has one (`toolbar->OnClick(tool)`: canal, lock, dock, trees, sign).
- **When it opens:** Build opens the sheet when there's no last toolbar yet, the last one can't be built, or "Build button always opens the category picker" is on. Otherwise Build reopens the last toolbar, as the user decided (top of this log). A second tap on Build closes the sheet. The dock's Build button is lowered while it shows.
- The old category flyout (`MobileBuildMenuWindow`) is still opened by the toolbars' category button. 2b replaces that with the type chip and "Something else…".
- Screenshots: `screenshots/round8/P-build-sheet.png`, `P-build-sheet-canal-tool.png` (water toolbar opened with the canal tool selected).

## Part H: the labelled toolbar (§1.2, batch 2b)

### Steps

1. **The type chip** (2b-i). `WID_RAT_CATEGORY` / `WID_ROT_CATEGORY` became a `WWT_PANEL` in Brown:
   - Size: 100×56 in landscape, 92×56 in portrait.
   - Drawing: `DrawMobileTypeChip(r, heading, sprite, name)` (`mobile_gui.cpp`) draws a small heading ("RAIL TYPE", "ROAD TYPE", "TRAM TYPE"), the type's icon and name, and ▾.
   - A tap opens `ShowMobileTypeChipDropdown(toolbar, widget, road, rtt)`. Each row is "Name · what runs on it", and the last row is "Something else…" (`MOBILE_TYPE_CHIP_ELSE`), which opens the Build sheet. `OnMobileTypeChipSelect` applies the choice.
   - The generic toolbars' category button (`WID_MTB_CATEGORY`) opens the Build sheet too.
2. **Labels under the icons** (2b-ii). `GetMobileToolLabel(w, widget)` (`mobile_gui.cpp`) gives a tool's short name:
   - Keyed on the toolbar: `WindowClass::BuildToolbar` with window number Rail / Road / Water / Air, and `ScenarioGenerateLandscape`.
   - Road and tram names differ ("Road" / "Tram track", "Bus stop" / "Tram stop"). `IsMobileTramToolbar()` (`road_gui.cpp`) reads the static `_cur_roadtype`.
   - `NWidgetLeaf::Draw` (`widget.cpp`, the `WWT_IMGBTN` case) draws the icon and the label below it when the mobile layout is on, the tool has a label, and the button is at least 44 tall. Desktop and every other image button are unchanged.
3. **Cells 46×56.** `MOBILE_RAIL_TOOL`, `MOBILE_ROAD_TOOL` and `MOBILE_TOOLBAR_TOOL` all use 46×56.
4. **The design's order:**
   - Rail, landscape: Track · Station · Signals · Depot · Bridge · Tunnel · Demolish · More.
   - Rail, portrait: Track · Station · Signals · Depot · More.
   - Road: Road · Bus stop · Lorry stop · Depot (+ Bridge · Tunnel · Demolish in landscape) · More.
   - Remove moved into More. Its widget sits in the hidden tools macros (`MOBILE_RAIL_HIDDEN_TOOLS` / `MOBILE_ROAD_HIDDEN_TOOLS`) so the toolbar code still finds it. In portrait, Demolish is hidden too.
   - The More lists (`more_tools_*`, `more_road_*`, `more_tram_*`) follow the design.
5. **The More grid.** One shared layout, `MOBILE_MORE_GRID_WIDGETS` (`mobile_toolbar.h`):
   - 4 columns of 68×68 cells, up to 12 (`WID_RMORE_LAST` = FIRST+11).
   - Rows 2 and 3 sit in `WID_RMORE_SEL_ROW2` / `WID_RMORE_SEL_EXTRA` and are shown only when there are more than 4 or 8 tools.
   - The cells are `WWT_EMPTY`. The window draws a frame only for cells that hold a tool, so the unused cells of the last row show nothing.
6. **The More button** shows "…" with "More" under it (`DrawMobileMoreButton`). While a More tool is active, it shows that tool's icon and name.
7. **The status line names the tool** (2b-iii):
   - `MobileBuildSetToolHint(hint, tool_name)` remembers the name, and `GetMobileBuildStatus` prefixes it: `STR_MOBILE_BUILD_STATUS_TOOL` "{STRING}: {RAW_STRING}", e.g. "Track: Tap to start · drag the end to stretch".
   - Errors (red) and "Pick a tool" get no prefix.

### Findings

- An `NWidgetLeaf` knows its window (`Draw(const Window *w)`). That made it possible to label the tools from one place in `widget.cpp`, without touching every toolbar's `DrawWidget`.
- `_cur_roadtype` is file-static in `road_gui.cpp`. Code elsewhere needs an accessor.
- A `WindowNumber` can't be switched on directly (its conversion operator is a template). Use `static_cast<TransportType>(w->window_number)`.
- `rail_widget.h` must be included after `window_gui.h`: its enums use types declared there.

### Tips

- The More grid macro lives in `mobile_toolbar.h`. `rail_gui.cpp` and `road_gui.cpp` include that header for it.
- Headless, keep the pointer off the toolbar before a screenshot: xdotool leaves it where it clicked, and the tooltip covers the cells.
- Screenshots: `screenshots/round8/L-toolbar-labelled-track.png` (status "Track: …"), `L-more-grid.png`, `L-more-tool-active.png` (More shows "Track NW-SE"), `P-toolbar-labelled.png`, `P-more-grid.png` (10 tools, 3 rows), `P-type-chip-dropdown.png`.

### Open points

- Remove (now in More) is greyed until a track, signal or stop tool is picked, as on desktop. The design doesn't say whether it should switch on a tool by itself.
- Road and tram were checked only by building; they use the same code as rail.

## Part I: the track-laying crash (open)

- **Report:** the user says the app "crashes frequently while I place track", probably during a drag or a second tap. It happens on the build with the Build sheet.
- **Step:** `OpenTTDActivity.exportCrashLogs()` runs at start-up and copies every file named `crash*` from the app's files dir to `getExternalFilesDir("crash")` (`/sdcard/Android/data/<package>/files/crash`). The release APK isn't debuggable, so `run-as` can't read the files dir; the external dir is readable over adb.
- **Finding:** after a reported crash the export found no `crash*` file. The game's own crash handler therefore didn't run. The likely causes are a Java-side exception or a signal the handler doesn't catch.
- **Finding:** a pid-filtered logcat capture (`logcat --pid=<pid>`) ran for one session, but the phone dropped off Tailscale before a crash happened.
- **Next:** see backlog, "Track-laying crash on the phone".

## Part J: second-tap laying (§1.3, the user's rule)

### Steps

1. **`WaitsForSecondTap(sel)`** (`mobile_build.cpp`): a pending selection waits for its other end when both of these hold:
   - Its two ends are on one tile, i.e. it came from a tap. Compare `StartTile()` with `EndTile()`, not `IsSingleTile()`: autorail keeps half-tile offsets.
   - Its tool lays a line or an area: track, road and tram (`DDSP_PLACE_RAIL`, `DDSP_PLACE_ROAD_*`, `DDSP_PLACE_AUTOROAD`), demolish, convert, raise, lower and level, trees, or canal.
   
   Stations, depots, tunnels, one-way and tapped things are excluded.
2. **`IsValidSecondTap(sel, from, to)`**: can the two tiles make a selection with the tool?
   - Area methods (`VPM_X_AND_Y*`): any rectangle.
   - `VPM_FIX_X` / `VPM_FIX_Y`: the matching axis only.
   - Lines: straight; rail (`VPM_RAILDIRS`) may also be diagonal (dx == dy).
3. **In `MobileBuildOnViewportClick`**, Pending state: a tap on a handle still grabs it. Otherwise, while the selection waits, the tap starts a sizing like a handle drag:
   - from the first end when the line is valid (the tap becomes the other end);
   - from the tapped tile when it isn't (the first end moves).
   
   `VpSelectTilesWithMethod` puts the end under the tap at once, because a tap is often lifted before a frame has dragged the end there. The release then runs the usual `MobileBuildOnRelease`, which leaves the selection pending.
4. **Once the selection is longer than one tile**, a tap elsewhere pans or does nothing, as before. It never starts a new selection.
5. **Status:**
   - While the selection waits: "Track: 1 tile · £90. Tap the other end" (`STR_MOBILE_BUILD_STATUS_TAP_OTHER_END`).
   - Hint with "drag moves the map" on: "Tap to start, then tap the other end".
   - The tool-name prefix is skipped when the text already starts with it ("Demolish 16 tiles").
6. **Dragging** is unchanged. With the pan setting off, a drag still lays; a drag from a handle still stretches.

### Findings

- The press of a tap reaches `HandleViewportClicked`; the release ends the sizing in `VpHandlePlaceSizingDrag`. Nothing in between moves `_thd.selend` unless a frame runs with the button down.
- There is no haptics bridge in the code. The long-press "vibration" from device check 3 was never wired up, so the design's tick when the first end moves waits for one (backlog).

### Tips

- Headless test: Track, then tap (1900,500), tap (2412,756) (a straight line, 9 tiles), then ✕, tap (1900,500), tap (2100,300) (off-axis: the end moves).
- Screenshots: `screenshots/round8/L-second-tap-track.png`, `L-second-tap-moved.png`, `L-second-tap-demolish-area.png`.

## Part K: "Tap the map to close panels" (§2)

### Steps

1. **New setting** `gui.mobile_tap_closes_panels` (`settings_type.h`, `table/settings/gui_settings.ini`), on by default, not saved in games, not synced over the network. It is listed in Settings › Phone (`mobile_settings_gui.cpp`) and in the desktop settings tree next to "dragging in build mode moves the map" (`settingentry_gui.cpp`).
2. **`MobileCloseOnMapTap()`** (`mobile_gui.cpp`) closes one level per tap:
   - first the sheet's overlay (a town, station, industry or vehicle window opened over a list);
   - then the sheet (hub tabs and content, the Build sheet, an info window in the slot);
   - then the newspaper (`WindowClass::News`) or the message history.
3. **It never closes anything:**
   - while a construction tool is active (`_thd.place_mode` drag bits), a selection is pending, or bridges are being picked;
   - while a dialog waits for an answer: a confirmation, text input, an error message, the relay or survey question.
   
   "Adding stops" in the vehicle window is a place mode too, so it is covered.
4. **Hook in `HandleViewportClicked`** (`viewport.cpp`), after the sign and landscape checks: when no vehicle was hit and `CheckClickOnLandscape` did nothing (`ClickTile` returned false), the tap goes to `MobileCloseOnMapTap`. A tap that opens a station, industry, town (sign) or vehicle still opens it. Pans and pinches never reach this function.
5. The "drag moves the map" help text now mentions the second tap.

### Findings

- `ClickTile` returns false on plain land, houses and trees, which is exactly "a tap that would do nothing else". It returns true for stations, industries, depots, objects and the like.

### Not done

- Chat: "if the keyboard is up, the first tap only hides it". The chat sheet isn't closed by a map tap yet.

### Tips

- Headless: World (71,830) → "i" on the first town (2603,420) → tap (900,900) twice. Screenshot: `screenshots/round8/L-tap-map-closes-one-level.png`.

## Part L: the overlay scrollbar (§5, first part)

### Steps

1. **`MobileSkinDrawScrollbar`** (`mobile_skin.cpp`), vertical scrollbars in the Slate, Flat, Glass and Night skins:
   - The track is filled with the list well's `inset.bg`, so it reads as part of the well.
   - The thumb is drawn at the right edge: 4 wide (6 while dragged), radius 2, in `text.secondary` at 60 % (alpha 153 through `ResolveToken`).
   - There are no arrows.
2. **Thumb range.** `HandleScrollbarHittest` gives the thumb between the arrows. The hook maps it to the whole height, so the thumb reaches the top and bottom of the well.
3. **Unchanged:**
   - Classic keeps its scrollbar.
   - Horizontal scrollbars keep the round 7 look.
   - The widget keeps its width, which is the touch area: dragging the thumb still scrolls, and a tap at the very ends still steps one row.

### Not done yet (§5)

- **Fade:** the thumb is always shown. The design hides it 1 s after scrolling, which needs a per-scrollbar timestamp.
- **Row tokens:** `row.line`, `row.highlight` and `row.total.line`.
- **Rows:** header rows 28 tall without a band; total rows without a band in the skins.
- **Columns:** units in the headers instead of on every row.

### Tips

- Switch the skin headless from the console: `setting mobile_skin 1` (0 Classic, 1 Slate, 2 Flat, 3 Glass).
- Screenshot: `screenshots/round8/L-slate-overlay-scrollbar.png` (the town list before and after scrolling).

## Part M: on the phone (6 Dec)

- **Install:** `7cb17ba3bc` (items 1–4 and the overlay scrollbar), installed over the relay (port 37843). Checked on the phone:
  - A map tap closes the Company sheet.
  - Build opens the Build sheet; Railway opens the labelled toolbar.
  - The second tap stretches the track.
  - Three rounds of taps, handle drags and pans caused no crash. `adb input` is single-finger only.
- **Bug (user's screenshot):** after the Build sheet, the station picker filled the whole screen, so nothing could be placed.
  - Cause: `ShowMobileBuildSheet` sets `_sheet.full = true` and nothing cleared it, so the next window in the slot opened full height too.
  - Fix: `MobileBuildSheetWindow::Close` clears `_sheet.full`. Screenshot: `screenshots/round8/P-station-picker-half-after-build-sheet.png`.
- **Seen:** the "Paused while you were away" banner covers the Build sheet's title bar and its ✕. To fix with item 9 (the pause banner).
- **Crash watch:** the app's logcat (`--pid`) ran for the whole session, 1366 lines, with no fatal signal or exception. The phone then went offline. The crash is still not reproduced.
- **The crash, caught in time but not explained (6 Dec, 02:17):**
  - The user reproduced it while laying track on `781e841a6b`.
  - The game's own log (`logcat -d --pid=<old pid>`) simply stops: no fatal signal, abort, Java exception or backtrace. The last lines are ordinary flings and a few `BLASTBufferQueue: Failed to acquire a buffer`.
  - On the next start, `exportCrashLogs` found no `crash*` file, so OpenTTD's crash handler never ran.
  - Likely causes: a kill from outside (SIGKILL after an ANR, or the low-memory killer), or a native crash that only the system's crash dump records.
  - Reading the device's crash buffer is outside what this project may read (only the app's own logs). It needs the user's go-ahead, or the user can look themselves.
- **Tip:** the background reattach loop (`scratchpad/phone/watch.sh`) didn't survive an adb server that hangs on a dead link: it logged 4 lines. What worked was `logcat -d --pid=<old pid>` after reconnecting. The buffer keeps the dead process's lines for a while.
- **The cause, found with the user's go-ahead (6 Dec):**
  - The crash buffer (`logcat -b crash`, read only for TouchTTD lines) has nothing for the game, so this was not a native crash.
  - New: `OpenTTDActivity.exportExitReasons()` writes Android's record of the game's last exits (`getHistoricalProcessExitReasons`, API 30+) to the log and to `crash/exit-reasons.txt`, and copies ANR traces next to it.
  - The 02:17:44 death is **reason 1 (EXIT_SELF), status 1**: the game called `exit(1)` itself, in the foreground. So did two deaths on 5 Dec (21:28, 21:31).
  - In OpenTTD that is `UserErrorI` → `std::_Exit(1)`. Its message only went to stderr, which Android drops. (`FatalError` and asserts `abort()`, which would show as a native crash.)
- **Fix (`f8031ca858`):**
  - `ShowOSErrorBox` (`os/unix/unix.cpp`) also writes the error to the Android log (tag TouchTTD).
  - The most likely `UserError` is `SDL3: Couldn't get window surface` (`sdl3_default_v.cpp`, `AllocateBackingStore`): Android recreates the surface on its own thread, and the log had `BLASTBufferQueue: Failed to acquire a buffer` just before the death. On Android it now retries for up to 2 s before giving up.
  - Installed on the phone. If the game still vanishes, the next run's log says which error ended it.
- **Tip:** after a "vanished" game, read `/sdcard/Android/data/io.github.warmmatetea.touchttd/files/crash/exit-reasons.txt`. Reasons: 1 exit self (status = exit code), 2 signaled, 3 low memory, 4 crash (Java), 5 native crash, 6 ANR, 13 other (MIUI's swipe-up), 16 package updated.
- **It died again (6 Dec, 02:36), and this time it named itself.** The new error logging gave `E/TouchTTD: Error: Assertion failed at line 174 of src/core/pool_type.hpp: index < this->first_unused`.
  - Something called `Pool::Get` with an invalid id. The window surface theory was wrong.
  - It fired 15 s after the last touch, so a timer or the game loop triggered it, not a tap.
  - There was no backtrace, and OpenTTD's crash handler writes no crash file on Android.
- **Step:** `AndroidLogBacktrace()` (`os/android/android_bridge.cpp`, `_Unwind_Backtrace` + `dladdr`), called from `FatalErrorI` (`openttd.cpp`). It logs the stack as `libmain.so+0xOFFSET` lines under the tag TouchTTD.
- **Tip:** to decode the lines, use `llvm-addr2line -f -C -e libmain.so 0xOFFSET...` from the NDK (`/opt/android-sdk/ndk/<ver>/toolchains/llvm/prebuilt/linux-x86_64/bin/`). The `libmain.so` must come from the same build: `build-android/arm64-v8a/libmain.so` is unstripped with debug info, so copy it aside before the next build.
- **Found and fixed (6 Dec, 03:07 crash, backtrace decoded with `llvm-addr2line`):**
  - **The chain:** the economy year-end timer (`company_cmd.cpp:851`) calls `ShowCompanyFinances` (setting `gui.show_finances`). The rest runs inside the game loop:
    1. `MobileShowFinancesInHub` → `ToggleMobileHub` → `CloseConstructionToolbars` → `SetObjectToPlace` → `MobileBuildOnPlacementReset`.
    2. `SetMobileBuildDirty` → `InvalidateWindowClassesData(BuildToolbar, 0, true)` → `BuildRailToolbarWindow::OnInvalidateData` → `ValParamRailType` → `HasRailTypeAvail(_current_company)`.
    3. During the game loop `_current_company` is `OWNER_NONE`, so `Company::Get` fails the pool assertion.
  - **Why it looked random:** it needs a selection pending or frozen when the year turns. With nothing pending, `MobileBuildOnPlacementReset` returns early.
  - **Fix:** `SetMobileBuildDirty` queues the invalidation (`gui_scope = false`). The toolbar then updates in GUI scope on the next frame.
  - **Repro headless:** Build → Railway → Track → tap a tile → fast-forward about 75 s. Before the fix: `Assertion index < first_unused` in `Pool<Company>`. After: two year ends pass with no assertion.
- **Finding:** never call `InvalidateWindowData(..., true)` from code that game logic can reach (timers, commands, news). Window code assumes `_current_company` is the local company. Upstream's game-side calls pass `gui_scope = false` for that reason.

## Part N: row tokens and total rows (§5, second part)

### Steps

1. **New tokens** in `MobileSkinTokens` (`mobile_skin.h`): `row_line`, `row_highlight`, `row_total_line`, with the design's values for Slate, Flat and Glass. Night will get its values with the skin itself (item 7).
2. **Helpers** in `mobile_skin.cpp`:
   - `DrawMobileRowLine(left, right, y)`: draws `row.line`.
   - `DrawMobileTotalRow(r)`: in the skins, no band, only a 1 px `row.total.line` on top.
   - `DrawMobileRowHighlight(r)`: draws `row.highlight`.
   
   When not skinned, each draws exactly what Classic drew before (`Grey Dark` line, `Grey Lighter` band).
3. **Callers.** Every 1 px row separator in the mobile lists was a `GfxFillRect(…, y, …, y, GetColourGradient(Grey, Dark))`. A regex swapped all 18 for `DrawMobileRowLine`:
   - finances, companies, league, the vehicle lists and pages, settings, server list, save/load;
   - the mobile paths in `misc_gui`, `company_gui`, `airport_gui`, `highscore_gui` and `news_gui`.
   
   The finances' Profit band became `DrawMobileTotalRow`.

### Not yet

- Header rows ("1950 so far") still have their band.
- Total text isn't bold in the TTF skins.
- The thumb doesn't fade.
- `DrawMobileRowHighlight` has no caller yet: the selected rows still use each window's own fill.

### Tips

- Screenshot: `screenshots/round8/L-finances-rows-classic-slate-flat.png`.

## Part O: the mono icons in the skins (§6)

### Steps

1. **`MobileMonoIcon(sprite)`** (`mobile_skin.cpp`) maps a classic sprite to its mono icon id, only in skins with `mono_icons` (Flat, Glass; Night will set it too). The mapped sprites:
   - every construction tool, including the electrified, monorail and maglev versions of autorail, depot, tunnel and convert;
   - pause, play, fast-forward, the minimap;
   - the vehicle lists, town, industry, graphs, league, story, goal.
   
   NewGRF types draw other sprites, which aren't in the table, so they keep them.
2. **`MobileSkinDrawMonoIcon(id, rect, size, selected, disabled)`** draws the icon centred and tinted with the surface's text token: `button.text`, `select.text` when selected, `button.text.disabled` when disabled.
3. **Where:**
   - **`DrawImageButtons`** (`widget.cpp`): any image button, such as the status pill's pause and fast-forward, and the minimap button.
   - **The labelled tool cells** (`NWidgetLeaf::Draw`): icon 18.
   - **`DrawMobileIconButton`**: More grid, category flyout, dock. It takes an optional explicit id, which the dock uses for menu, company, world, vehicles and build.
   - **`DrawMobileMoreButton`**: the "more" icon.
   - **The Build sheet tiles**: icon 24. The base rail types are matched by label (railway, electrified, monorail, maglev); `ROADTYPE_ROAD` / `ROADTYPE_TRAM` get road / tram; Landscaping gets level.
4. **Classic and Slate** are unchanged: `MobileMonoIcon` returns nothing for them.

### Not yet

- The type chip's icon (14).
- Icons inside list rows.
- The Night skin: item 7.

### Tips

- Screenshots: `screenshots/round8/L-flat-mono-build-sheet.png`, `L-flat-mono-toolbar.png`.

## Part P: the Night skin (§4.2) and Glass's new tokens

### Steps

1. **New skin:** `MobileSkinId::Night` with the design's token table, radius 12/7, chrome margin 6, Manrope, mono icons and borderless buttons, the same shapes as Glass.
   - It is setting value **4**, after Glass, because `gui.mobile_skin` stores the number and the dropdown's labels are consecutive strings (`strval`). So the dropdown reads "Classic · Slate · Flat · Glass (preview) · Night", not the design's order. Changing the values would turn existing Glass configs into Night.
2. **Glass** gets the Frosted target's tokens from the same table, through the palette rules:
   - panel #121820 at 62 %, edge white 18 %;
   - select #2F6FE0 (4.7:1 with white);
   - go #2FB36B with dark text #06210F (7:1), stop #C93C3C;
   - radius 12 instead of 8.
3. **Row tokens** for Night: #222A35 / #1C2A40 / #3A4658.

### Not yet

- The §4.1 floating shell.
- The pixel-font ▸ ▾ arrows in Manrope skins (§4.4).
- The Night palette table for the designer: they asked for it again (nearest palette entry per token).

### Tips

- Headless: `setting mobile_skin 4`. Screenshots: `screenshots/round8/L-night-toolbar.png`, `L-night-finances.png`.

## Part Q: the floating shell's placement (§4.1, first part)

### Steps

1. **`MobileSkinFloatingShell()`** (`mobile_skin.cpp`) is true for Glass and Night. **`MobileSkinShellGap()`** is 6 GUI px for them and 0 for the others.
2. **`GetMobileEdgeGaps()`** returns no gaps for a floating shell. The bars' edge spacers (which fill the system insets in the docked skins) shrink to nothing, and the bars stay inside the safe area.
3. **`RelocateMobileWindows()`:**
   - Landscape: the hub rail sits 6 from the left, top and bottom of the safe area. The construction toolbar sits 6 above the bottom and 6 from the rail and the sheet.
   - Portrait: the dock and the toolbar sit 6 from the sides and 6 above the bottom.
4. **`GetSheetSlot()`:** the landscape side panel and the portrait sheet are inset by 6 on every side.
5. **Classic, Slate and Flat** are unchanged: a gap of 0 gives the old arithmetic.

### Not yet

- The window corners are square. The rounded panel is drawn inside a rectangular window, and anti-aliased corners are piece (b) of the Frosted estimate.
- Hub buttons have no fill except the active one.
- The pill on one line, the round 36 minimap button, the capsule Build with ✓, round map handles.

### Tips

- Screenshots: `screenshots/round8/L-night-floating-shell.png`, `P-night-floating-dock-toolbar.png`.

## Part R: the hub rail's buttons and the one-line pill (§4.1, second part)

### Steps

1. **`_mobile_skin_ghost_buttons`** (`mobile_skin.cpp`/`.h`) is set by `MobileDockWindow::OnPaint` (an `AutoRestoreBackup`) in floating skins. While it is set, `MobileSkinDrawFrame` leaves the dock's own background alone (the frame at the window origin, `left == 0 && top == 0`). For the frames inside it:
   - a plain panel or button draws nothing;
   - a lowered panel (the active hub, normally an Inset well) is drawn as **Select** (blue);
   - Build stays **Go** (it is `Colours::Green`).
2. **The pill** (`MobileStatusWindow`) in floating skins: the date in `text.secondary` and the money (`GetMoneyText`) side by side on one line, gap 7, padding 7/11. `UpdateWidgetSize` sizes the info widget for both. The docked skins keep two lines.

### Findings

- The dock's hub buttons are `WWT_PANEL`s, so `GetFrameSurface` sees them as Panel, or Inset when lowered, never as Button. That's why the first try (skipping Button frames) changed nothing.

### Tips

- Screenshots: `screenshots/round8/L-night-hub-rail.png`, `L-night-pill-one-line.png`.

## Part S: Glass: no map text under panels (§4.3 c)

### Steps

1. **`DrawOverlappedWindow`** (`window.cpp`) used to skip the window-overlap split entirely for the main window in a see-through skin and draw the map under everything in one piece. Now it splits the dirty rectangle by the windows above, as the opaque path does. A piece that lies under a window is drawn with `under_window` set, instead of being skipped.
2. **`_viewport_hide_strings`** (`viewport.cpp`, declared in `viewport_func.h`) is set for that paint (`AutoRestoreBackup`). `ViewportDoDraw` then skips `ViewportDrawStrings`: town names, station signs and signs. Handles and ghost signals are drawn before the strings, so they stay.
3. **Elsewhere:** the map outside panels keeps its text. A name that crosses a panel's edge is cut at the edge.

### Tips

- Screenshot: `screenshots/round8/P-glass-no-map-text-under-sheet.png`. A town lies under the list, and its name doesn't show through.

## Part T: smaller fixes (§7)

### Steps

1. **"Paused while you were away"** (`MobileErrorWindow` with `resume`):
   - One line, 32 tall, the text vertically centred. Errors may still take two lines.
   - In portrait the banners stack **below the pill** (`RelocateMobileWindows`); before, they covered it.
   - **A full-height sheet stops below any banner** (`GetSheetSlot`): the user's phone showed the Build sheet's title and ✕ under the banner.
   - `MobileErrorWindow::Close` re-lays the windows in a game, so the sheet grows back.
2. **The menu's exit pair** (`MOBILE_MENU_EXIT_PAIR`):
   - A `row.line` separator (`WID_MM_SEPARATOR`, new at the end of the `WID_MM_` enum, no collision) with 12 below it.
   - "Exit to main menu" is a normal grey button with red text (`STR_MOBILE_MENU_QUIT_STOP`, `{RED}`, which the skins remap to their red).
   - "Quit game" stays red. There is 8 between the two.
3. **Console command** `mobile_resume_banner` (after `pause`) shows the banner, for testing. The banner normally appears only when coming back to the app.

### Not yet

- Selected tabs with `select` tokens in Classic.
- Classic `text.secondary` #3A3A3A.
- The inline ▶ icon in TTF skins.

### Tips

- Screenshots: `screenshots/round8/P-resume-banner-below-pill.png` (pill, banner and the Build sheet's title all visible), `P-menu-exit-pair-classic-night.png`.

## Part U: the report to design (item 10) and the blitter

- **Phone (6 Dec):** `433eed681e-dirty` (= `27e12ca538`) installed. The new start-up line reads `Blitter: 32bpp-anim, video driver: sdl`. The screen is already 32 bpp, so the Frosted estimate needs no blitter switch (`handoffs/17-impl-to-design-round9.md` §3).
- **Report:** `handoffs/17-impl-to-design-round9.md`. At the user's request it asks the designer to be as critical of Slate, Flat, Night and Classic as they were of Glass (§4), with a "what is wrong" board per skin.
- **Zips** for the designer (scratchpad), in two parts because the upload limit is 30 MiB: `touchttd-round8-1-handoff-and-skins.zip` (the handoff and `skins/`) and `touchttd-round8-2-features.zip` (`features/`). JPEG made them larger, not smaller: the map texture compresses badly. `skins/` has 40 headless shots: 5 skins × 4 screens × 2 orientations. The screens are the World list, Finances, the Build sheet, and the rail toolbar with a selection.
- **Tip:** for comparable skin shots, restart the game for each skin. Once a category has been used, Build reopens its toolbar instead of the Build sheet. Park the pointer over empty map before each screenshot, or a tooltip shows up.
