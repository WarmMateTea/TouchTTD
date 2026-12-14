# Round 10 implementation log

The design handoff is `handoffs/20-design-to-impl-round10.md`; its concept images are in `handoffs/round10-concepts/`. The icons (90, with the six new `piece_*`) replaced `media/mobile_icons/`, and the atlas was repacked (`tools/mobile/pack_icons.sh`).

## User decisions on the handoff

- **§8 (the Build button's default):** ignored, at the user's request (7 Dec). This is the round 1 rule the user asked to keep: Build reopens the last toolbar unless "Build button always opens the category picker" is on. **Tell the designer in the next handoff** that this was the user's decision, and that the setting stays as it is.
  - The second part of §8, dropping the "Mobile layout:" prefix from rows in Settings › Phone, is separate and can be done.

## Progress (the design's ranked list, §11)

| # | Item | State |
|---|---|---|
| 1 | One surface per window, footer strip in TrueType skins (§1) | Built (part A): one surface; controls keep shapes. Tab track, padding 12 not yet |
| 2 | The pill as one capsule, minimap and tree buttons, dock without border (§2) | Built (parts C, D): pill, queue chip, buttons 6 from the edge; dock check on the phone left |
| 3 | World and list sheets, Finances, Glass Build sheet rows (§3) | Built (parts E–J): segmented tabs, title row, all World/Vehicles lists, Finances, Glass Build rows. Tab scrolling in landscape in the backlog |
| 4 | Toolbar and More (§4) | Built (part L); padding 6 and Flat ghost tools left |
| 5 | Dropdowns anchored at their row (§6) | Built (part M); ▴ on the opener and short sheet titles left |
| 6 | The Build setting's default (§8) | **Not doing** (the user's decision); prefixes dropped (part N) |
| 7 | Station picker redesign (§5) | Parts O, P: orientation, steppers, catchment switch, hint, status, type chip; join colour left |
| 8 | Queue preview (§7) | Parts Q, R, X: changed tiles, pieces, badge, tap opens its row, long press removes, overlap warning; real sprites at 60 % left |
| 9 | Bold as a second weight; piece icons in the long-press menu (§9.2, §9.3) | Built (parts S, T) |
| 10 | Frosted ×8 while panning; drag/tap and tab rules (§9.1, §9.5, §9.6) | Built (part U); phone checks and the frame time left |
| 11 | Round 9 leftovers | Part V: valleys, red spans, span outlines, one Undo for the queue; road lines and Classic 2× left (asked) |

## Part A: one window, one surface (§1)

- `NWidgetBackground::Draw` sets `_mobile_skin_container` around `WWT_PANEL` and `WWT_INSET` frames.
- In the TrueType skins (FlatBorder, radius > 0), `MobileSkinDrawFrame`: the first container of a window's paint draws `DrawWindowSurface` over the **whole window** (`MobileSkinBeginWindowPaint(w)` records its size); all later plain containers (panel, title, inset) draw nothing. Controls (buttons, edit boxes, select/go) keep their shapes.
- `DrawWindowSurface`: radius 16, no border line, a 1 px white 14 % top highlight. Glass: one blur + tint. A window in the sheet slot rounds only the corners that are the slot's corners (`GetMobileSheetRect`), so tabs window + content read as one sheet.
- `FillRoundedRect` and `DrawFrostedPanel` take a corner mask.
- Also fixes the footer strip in the TrueType skins (no separate box any more).
- Finding: a window can be a stack of containers with none behind them all (town list: search row, list, footer), so the surface is drawn for the window rect, not the first container's rect.
- Screenshot: `screenshots/round10/P-one-surface-glass-night-flat.png`.

## Part B: release and phone (10 Dec)

- **Published** `android-33459` (`a55cb9d134`) as a GitHub pre-release: the first since round 4. New project rule (CLAUDE.md): publish an APK with every designer bundle and name it in the handoff.
- **Phone:** the same build installed; World in landscape checked in Night and Glass (one surface, the tabs, the search row). Screenshot: `screenshots/round10/PHONE-world-night-glass-landscape.png`. The user's skin (Classic) was restored through Settings, and the phone was left on its home screen, as it was found (the new rule: leave the phone as found).
- **Finding:** console commands typed with `adb input text` now fail on the phone: the soft keyboard capitalises the first letter ("Setting … not found"). Use the Settings screen instead, or type a lowercase command another way.
- **Finding:** in Glass, the World sheet on a dark map looks nearly the same as Night: the blur + 62 % tint hides most of the map. Left for the designer.

## Part C: the pill as one capsule (§2)

- Glass and Night: `MobileStatusWindow::OnPaint` draws one capsule over the window (`DrawMobileCapsuleSurface`: the window surface with radius = half the height, blurred in Glass), then a round soft circle behind pause (`DrawMobileSoftCircle`) while not paused, then the widgets with ghost frames: pause in select while paused (▶), fast-forward in select while on, the date and money plain.
- Layout: new empty widgets `WID_MS_PAD_LEFT/TOP/BOTTOM` (end of the enum) give the 4 px inner padding only in the floating skins; pause and fast-forward are 32×32 there and the capsule is 40 tall. Other skins are unchanged (pads 0).
- `MobileSkinBeginWindowPaint(nullptr)` marks the surface as drawn, so the first container doesn't add a second one.
- Screenshot: `screenshots/round10/P-pill-one-capsule-night.png` (normal, paused, fast-forward).

## Part D: the queue chip, the round map buttons (§2)

- Glass and Night: while constructions are queued, `MobileStatusWindow::DrawWidget(WID_MS_INFO)` draws a chip "N queued" right after the money (`DrawMobileQueueChip` in `mobile_skin.cpp`: select at 35 %, radius = half its 24 px height, white text) instead of "Paused · N queued". The other skins keep the text.
- `UpdateWidgetSize` adds the chip's width (sized for two digits, `GetParamMaxDigits(2)`) while the queue is non-empty; `refresh_interval` re-inits the pill and calls `RelocateMobileWindows` when the queue goes between empty and non-empty (`shown_queue`).
- A tap on the chip opens the queue sheet (`queue_chip` remembers where it was drawn, in window coordinates); a tap elsewhere on the info opens the Company hub, as without a queue.
- Minimap and tree buttons: 6 from the right edge in the floating skins (was the 8 px chrome margin, also the screen-corner clamp), the tree button 6 below the minimap. They are already 40 and round there (capsule).
- New string `STR_MOBILE_STATUS_QUEUED_CHIP`.
- Tested headless (Glass, portrait): pause, lay track, Queue → chip appears; tap it → queue sheet; remove the item → the pill shrinks back. Screenshot: `screenshots/round10/P-pill-queue-chip-glass.png`.
- **Tip:** `Rect` has no `IsEmpty()`; for "maybe a rectangle" use `std::optional<Rect>`. `DrawWidget` is `const`, so a rect remembered there for clicks must be `mutable`.
- Still open in §2: the dock check on the phone.

## Part E: World sheet, segmented tabs and the town list (§3, first pass)

Applies to the TrueType skins (`MobileSkinOneSurface()`: Flat, Glass, Night); Classic and Classic dark are unchanged.

- **Segmented tabs:**
  - The hub tabs row is wrapped in a panel `WID_MHUB_TAB_TRACK` with an inner row `WID_MHUB_TAB_ROW`. Both are new IDs at the end of the `WID_MHUB_` enum.
  - `MobileHubTabsWindow::UpdateWidgetSize`: segments are 32 tall and of equal width when the widest fits that many times in the sheet. When they fit, the track gets 12 padding at the sides and the row 3. In the landscape slot they don't fit, so the tabs take the whole width, without a track; the scrolling strip is in the backlog.
  - `DrawMobileSegmentTrack` draws the track: white 6 %, radius 10. It uses `text.primary` at 6 % rather than white, so Flat (a light skin) shows it too.
  - Unselected segments are ghosts (`IsMobileSegmentWidget` → `IsMobileGhostWidget`). The selected one is select at radius 7, through a new `_mobile_skin_radius` override that `widget.cpp` sets around the frame of a text button.
- **Town list:**
  - Rows are 44 (`MOBILE_LIST_ROW`), text 16 from the sides (`MOBILE_LIST_INSET`), with `row.line` between rows. The selected row uses `DrawMobileRowHighlight`.
  - The search row is 10 below the tabs and 12 from the sides (`ApplyMobileListSpacing`, which pads the parent of the search field).
  - The footer is a 32 px text row (`MOBILE_LIST_FOOTER`) in `text.secondary`, with `row.line` above (`DrawMobileListFooterLine`).
  - The mobile footer is now a `WWT_EMPTY` that fills its panel and draws its text at its bottom (`DrawWidget`).
  - The mobile list's minimum is 3 rows (was 5), so it fits under the tabs of a half sheet.
- **The sheet ends at the footer:**
  - `GetSheetSlot` (TrueType skins) shortens the slot by what the content's row steps leave over, so there is no filler strip below the footer.
  - The sheet's bottom stays anchored, so the shortening moves its top down.
- **Findings:**
  - A `WWT_PANEL` with a child takes its resize step from the child. A vertical container takes the *smallest* non-zero step of its children. A 1 px-resizing spacer inside the footer panel therefore made the whole window's step 1, which collapsed every row onto one line (`step_height` is the row height). Don't put a resizing spacer inside a list window.
  - The strip below a list sheet's content is `MobileSheetFillerWindow`, not part of the list window: the content is sized in whole rows and the filler covers the rest of the slot.
  - A list whose minimum height is taller than the half sheet leaves its window hanging past the slot. `DrawWindowSurface` then rounds all four corners, because the window isn't inside the slot, and a seam shows under the tabs.
  - `Debug()` output doesn't reach `openttd.log` in the headless runs. To see a widget's rectangle, fill it with `PC_RED` temporarily.
- **Tip:** a container's padding can be set from the window's `UpdateWidgetSize` of its first child: containers read their children's padding only after the children are sized.
- Screenshots: `screenshots/round10/P-world-segmented-night-glass.png`, `P-world-segmented-flat.png`.
- **Still to do in §3:** industries, subsidies, story, goals and vehicle lists to the same spacing; the title row (36, a round 36 ✕ inside); Finances; Glass Build sheet rows.

## Part F: the sheet's title row (§3)

- `MobileHubTabsWindow::UpdateWidgetSize` (TrueType skins): the title row is 36 tall, plus the grabber strip in portrait. The ✕ is 36×36, padded 8 from the right, and in portrait 10 from the top, so it lines up with the title under the grabber.
- Glass and Night: the ✕ is round (`IsMobileCapsuleWidget` now also covers `WID_MHUB_CLOSE`). The capsule path in `widget.cpp` draws its ✓ only when the label isn't `STR_MOBILE_CROSS`.
- `DrawMobileTitle` (shared by every sheet title): 16 from the side in the TrueType skins.
- Screenshot: `screenshots/round10/P-sheet-title-row-night-flat-classic.png`.

## Part G: Industries, Subsidies and Goals to the list spacing (§3)

- New helper `GetMobileListTextRect(r)` (mobile_gui.cpp): a sheet list's text area. In the TrueType skins it is 16 from the sides; in the other skins it keeps the frame plus 8. Use it in both `DrawWidget` and `OnClick`, so taps keep matching what is drawn.
- **Industries** (`MobileIndustryDirectoryWindow`):
  - the filter row gets the search-row padding (`ApplyMobileListSpacing`);
  - text is 16 in, and the second line is in `text.secondary`;
  - `row.line` only between rows;
  - the Fund button is 12 from the sides and 8 above and below.
  - Its rows stay 48 (two lines).
- **Subsidies and Goals** (`MobileSubsidiesWindow`, `MobileGoalsWindow`):
  - section headers ("Offered", "Global goals") in `text.secondary`, still 32 tall;
  - "None" is a 44 row;
  - `row.line` only between items, never under a header;
  - the brown classic separators are drawn only outside the TrueType skins.
- Story is the game's own story book in the slot ("No story pages yet"), and it already reads right.
- Screenshot: `screenshots/round10/P-industries-subsidies-night.png`.

## Part H: the vehicle list (§3)

- `MobileTrainListWindow` (all four vehicle types):
  - the Group and Sort row gets the search-row padding;
  - the footer buttons (Manage groups, Replace, + New train) are 12 from the sides and 8 above and below;
  - rows are 16 in, with `row.line` only between rows;
  - the empty text uses `GetMobileListTextRect`.
- Rows stay 48, as they hold the vehicle strip and two lines.
- Tested with the `b11test.sav` headless save (one train): `START=menu tools/mobile/run_headless.sh 1222 2714 300 true -g /tmp/ttd-headless/save/b11test.sav`.
- Screenshot: `screenshots/round10/P-vehicle-list-night.png`.

## Part I: Finances (§3)

- `MobileFinancesWindow` (TrueType skins):
  - the year header is 16 from the sides (the padding is set on its row in the constructor);
  - the table and the loan lines use `GetMobileListTextRect` (16 in);
  - group lines and the Profit line run from the text's left to its right, not across the whole sheet;
  - Borrow and Repay are 12 from the sides and 8 above and below.
- Already right from round 8: the header in `text.secondary` with no band, Profit with a `row.total.line` above it, and the loan as plain text.
- Bold Profit waits for item 9 (bold as its own font size).
- Screenshot: `screenshots/round10/P-finances-night.png`.

## Part J: Glass Build sheet rows (§3)

- `MobileSkinDrawSoftRow(r)` (mobile_skin.cpp) draws a Glass row as a soft fill: white 10 %, radius 12. `MobileBuildSheetWindow::DrawEntry` uses it for every row except the highlighted (last used) one, which keeps its select frame. Night's cards are unchanged.
- Screenshot: `screenshots/round10/P-build-sheet-glass-soft-rows.png`. Its ✕ is still the square one: the Build sheet is its own window, not the hub tabs window (left for item 4 with the other ✕ buttons).
- **Tip:** a wait loop like `until ! pgrep -f "make -j8 openttd"; do sleep 10; done` never ends, because `pgrep -f` matches the loop's own shell, whose command line contains the same text. Run the build itself in the background and wait for its completion notice instead.
- **Tip:** a change to `mobile_skin.h` or a `widgets/*.h` header rebuilds most of the game (over 10 minutes here). Run such builds in the background, not under a 10-minute foreground timeout.

## Part K: phone check (11 Dec)

- Installed `e3787566ce` on the phone (push + `pm install -r`; adb port 39751). Symbols: `scratchpad/symbols/libmain-e3787566ce.so`.
- On the user's game, paused throughout, switched to Night through Settings › Phone › Interface style:
  - **Dock (§2): passes.** One surface, no border line, the hub buttons without fill, the active hub in select, Build in go.
  - **Pill:** one capsule, as headless.
  - **World sheet** (segmented tabs, 44 rows, footer): as headless.
- Then back to Classic, and the phone was left on its home screen, as found.
- **Finding:** the minimap button sits at the very top, beside the camera cutout (round 4's "against the cutout" placement: the cutout is in the middle, so the right edge is free up to the top). The usual portrait screenshot crops 110 px off the top and hides it. In game the status bar is hidden, so an uncropped shot (`FULL=1`) shows no notifications.
- **Found, for later:**
  - In Night, Settings' sub-pages show no ← back button next to "Settings" (the space is empty); the top level shows it.
  - In Night, one tap on the Interface style dropdown both opened it and picked the first entry (Classic). The list probably opened under the finger and took the release as a choice. Look at it with item 5 (dropdowns at their row).

## Part L: construction toolbars and More (§4)

Rail, road and the shared `MobileToolbarWindow` (water, air, landscape) all get these changes. Most hook into `widget.cpp` and the skin, so the three toolbar families need no per-window code.

**Row 1:**
- **Exit:** in skins with mono icons, `widget.cpp` draws the ‹ icon before its label (the ✓-before-Build code now takes a leading icon). `FitMobileToolLabel` widens Exit for the icon.
- **Glass buttons are soft chips:** a translucent button inside a window already darkened drew nothing, so Exit and ✕ were bare text in Glass. `MobileSkinDrawFrame` now fills a `Button` surface in that case (borderless skins), so the button shows as its token, white 10 %.
- **✕ and Build, one pair:**
  - `IsMobileCapsuleWidget` covers the toolbar ✕ (`WID_RAT_CANCEL`, `WID_ROT_CANCEL`, `WID_MTB_CANCEL`) and the More sheet's ✕ in Glass and Night.
  - `FitMobileToolLabel` sizes Build 88×40 and ✕ 40×40.
  - `widget.cpp` draws a capsule 40 tall, centred in a taller cell (the landscape row is 56).
- **Disabled Build:**
  - `DrawMobileDisabledGo` draws the go colour at 30 % as a capsule, with the ✓ and label in `button.text.disabled`.
  - The generic disabled overlay (a checker fill over the whole rectangle, which the skins turned into a square plate) is skipped for capsules in the skins.
- **Status:** `DrawMobileToolbarStatus` (mobile_build.cpp) replaces three copies of the same code. In the TrueType skins, "Track: 3 tiles · £450" becomes two lines, each cut with "…": the tool, then the rest in `text.secondary`. Errors and statuses without ": " still wrap.

**Row 2:**
- **Type chip:** `DrawMobileTypeChip` draws a soft fill (`DrawMobileSoftFill`: the skin's button colour, radius 12) with the caption, icon, name and ▾ inside, in the TrueType skins.
- **Selected tool:** radius 12 (`_mobile_skin_radius` around the labelled tool's frame).

**More:**
- `MOBILE_MORE_GRID_WIDGETS` (mobile_toolbar.h) is now a sheet:
  - a title row (`WID_RMORE_TITLE`: "More rail tools", "More road tools", "More tram tools") with ✕ (`WID_RMORE_CLOSE`), both new IDs at the end of the enum;
  - 3 equal columns of 68-tall cells, with rows 2 and 3 shown when needed (`WID_RMORE_LAST` is now `FIRST + 8`).
- `PlaceMobileMoreSheet` makes it as wide as the toolbar and puts it 6 above it.
- `DrawMobileMoreCell`: no fill on any cell; the tool in use is in select at radius 12. Classic keeps a frame on every cell.
- **Rail's More** is Bridge · Tunnel · Waypoint · Demolish · Remove · Convert. The four one-direction track tools are gone from More; their buttons stay hidden in the toolbar, so the hotkeys still work.
- **Road** keeps its one-direction road tools: second-tap piece cycling exists only for track.

**Not done:**
- The toolbar's padding and gap stay 4 (the design says 6).
- In Flat, the tools keep their soft fills: only Glass and Night have ghost tools.

**Testing:** headless in Glass, Night, Flat and Classic, portrait and landscape. A cell tap picks its tool (Bridge).

**Screenshots:** `screenshots/round10/P-toolbar-glass-flat.png`, `P-more-sheet-night-classic.png`, `L-more-sheet-glass.png`.

- **Tip:** `Window::GetWidget<T>` asserts when the widget isn't a `T`. Code that runs for every widget ID, such as `UpdateWidgetSize` hooks (selections pass through them too), should look the widget up as `NWidgetBase` and `dynamic_cast` it.
- **Tip:** `pkill -f "make -j8 openttd"` in a command that then runs `make -j8 openttd` kills its own shell (the pattern matches the command line). Use `pgrep -x make` / `pkill -x make`.

## Part M: touch dropdowns open at their row (§6)

All of this is in `src/dropdown.cpp` unless noted, and applies in every skin when `IsMobileMenus()` is on.

- **The one-tap bug from the phone (part K):**
  - Cause: the list starts in desktop "drag mode", where releasing the button over a row picks it. A tap opens the list when the finger lifts, so on the next mouse loop the button already counts as released. If the list covered the finger (the old full-width bottom sheet did, over Settings' last row), that row was chosen.
  - Fix: the mobile layout starts with `drag_mode = false`, so only a tap on a row picks it.
- **Short lists** (6 items or fewer, and rows no taller than half the screen):
  - The list opens 4 below its control, or 4 above when it doesn't fit below; its right edge is on the control's right edge.
  - Width: max(control, longest item + 56), at most the parent window's width less 20. No title.
  - Limits are the screen's edge insets (`GetMobileEdgeGaps`), not the visible map, because the control is often in a sheet.
- **Long lists:** the existing sheet along the bottom of the visible map, with a title, now in both orientations and scrolled to the chosen item (`IsMobileLongList`).
- **Rows** are 44 (`MOBILE_DROPDOWN_ROW_HEIGHT`). The chosen row is in select with its ✓ in the skins (`_mobile_skin_lowered_select`), and lowered in Classic.
- **Scrim:**
  - Black 35 % over every other window while a list is open. `DrawOverlappedWindow` (window.cpp) calls `DrawMobileDropdownScrim(w)` after each window's paint.
  - The parent window is darkened around the control, so the control stays above the scrim.
  - The list marks the whole screen dirty when it opens and closes. `DrawMobileScrim` (mobile_skin.cpp) uses RGBA on 32 bpp and the transparency recolour on a palette blitter.
- **Rounded lists over a window:** `DrawOverlappedWindow` now draws the window under a dropdown list too, not only the map, so the list's rounded corners show that window.
- **Settings' ‹ back button was invisible in Night** (backlog item from part K):
  - The first container of a window paint drew the window surface over the button, which comes before it in the layout.
  - Now the first frame of any kind draws the surface (unless the frame is the whole window, like the minimap button), in the window paint's clip (`_paint_dpi`), not in a widget's own clip.

**Findings:**
- A scrim as a separate full-screen window didn't work: whole regions of the window under it lost their background. That turned out to be the clip bug above, not the scrim. Darkening each window at the end of its own paint is simpler anyway: no window class, no z-order questions.
- Widgets can draw inside a clip of their own (`_cur_dpi` is a sub-rectangle: Settings' ‹ draws in a 120×120 clip). Anything that paints the whole window from inside a widget's frame call must switch to the window paint's clip. This took a paint log to find: logging each `DrawOverlappedWindow` call and each `DrawWindowSurface` with `_cur_dpi` showed the surface drawn into a 120×120 clip.

**Not done:**
- The opener shows ▴ while open.
- Short titles for long lists: the title is the control's tooltip, so "Show only industries that produce (or accept) a cargo" rather than "Produces".

**Testing:** headless in Night, Glass and Classic.
- Town sort: opens at the button; a pick sorts.
- Settings › Interface style: opens at its row; the tap doesn't pick; a tap outside closes it.
- Industries' Produces: a long list, so a sheet.

**Screenshots:** `screenshots/round10/P-dropdown-at-row-night.png`, `P-dropdown-long-sheet-glass.png`, `P-dropdown-at-row-classic.png`.

- **Tip:** for paint bugs, a temporary file log written with `FileHandle::Open(std::string{...}, "a")` beats `Debug()` and `IConsolePrint` here: `Debug()` output doesn't reach the headless log, and the console's `script` file is flushed only when `script` is stopped (and the console can't open while an edit box has focus).

## Part N: Settings › Phone without the prefixes (§8, the allowed part)

- `english.txt`: the setting names lose "Mobile layout:" (and the odd "Mobile layout Build button…"), and "Phones:" too. "Android:" stays, because it says where the setting applies.
- **The Build default is not changed** (§8's main point): the user's decision. The next handoff says so (`handoffs/21-impl-to-design-round11.md`, started as a draft).
- **Glass controls in Settings:**
  - Sunken controls (the chosen Off, edit boxes) inside a translucent window now get their fill too: `MobileSkinDrawFrame`'s "inside" branch covers non-container `Inset` surfaces as well as buttons.
  - The value buttons ("In build mode", "Invisible", the style) drew no fill in Glass. `DrawDropdownControl` now draws a soft fill (`DrawMobileSoftFill`, radius 10) in the TrueType skins.
  - The halves of an Off/On pair that aren't chosen stay plain, like a segmented control.
- Screenshot: `screenshots/round10/P-settings-phone-glass.png`.

## Part O: station picker, first part (§5)

The mobile layout of `BuildRailStationWindow` (rail_gui.cpp, `_nested_mobile_station_builder_widgets`) is rebuilt to the concept.
- **Orientation:**
  - two buttons 75 tall, side by side and equal (`DrawMobileOrientation`): the station tile in the upper part, its label below;
  - the chosen one in select, the other a soft fill (`DrawMobileSoftFill`), or a raised frame in Classic.
- **Size:**
  - two stepper rows, "Tracks − n +" and "Length − n +" (new IDs `WID_BRAS_TRACKS_MINUS/VALUE/PLUS`, `WID_BRAS_LENGTH_MINUS/VALUE/PLUS`). The buttons are 36×36 soft; − and + are drawn as bars, so they look the same in every font.
  - Limits: 1 up to the station spread while a footprint is pending, and up to 7 for the picker's own size, as on the desktop (`GetMobileMaxSize`). The buttons are disabled at the limits.
  - The old 1–7 buttons still exist, never shown (`WID_BRAS_SEL_MOBILE_HIDDEN`), because the picker's shared paint code enables and disables them.
- **Catchment:**
  - A plain row with a switch (`DrawMobileSwitch` in mobile_skin.cpp: select while on, soft while off, white knob). Classic keeps On / Off.
  - The switch turns on when a footprint becomes pending and goes back off when it ends, if it was off before (`pending_check`, every 100 ms). A tap on it while pending keeps the player's choice.
- **Hint:** before placing, the concept's line in `text.secondary` (it was black, unreadable on Night). Accepts and Supplies for the pending footprint were already live.
- **✕:** round in Glass and Night: `IsMobileCapsuleWidget` covers a ✕ in any station picker, matched by its label.
- "Platform length" is now "Length".

**Not done yet:**
- The station type chip in the header. It's hidden anyway when there's only the default station; NewGRF stations need the touch list of classes and types.
- The pending outline in the joined station's colour.
- "Along ↗ / ↘" labels: the labels stay "NE-SW / NW-SE", because the arrows aren't in every font.
- The toolbar status "Station: 2 × 5 · £3,800" with "Drag a corner to resize".
- The disabled − and + still show the generic disabled plate.

**Testing:** headless in Night. Open the picker, drag a footprint (3 × 2, the catchment on), Length + (3 × 3), cancel (catchment off, hint back).

**Screenshot:** `screenshots/round10/P-station-picker-night.png`.

- **Incident and tip:** a Python one-liner ending in `open(p,'w').write(open(p).read())` emptied `src/rail_gui.cpp`, because `open(p,'w')` truncates the file before the read runs. The file was restored from git and the edits reapplied from script files. Write edit scripts to files, and never open the same path for writing and reading in one expression.

## Part P: station picker, second part (§5)

- **Toolbar status:**
  - Now "Station: 3 × 2 · £1,770" over "Drag a corner to resize". When the footprint joins a station, the second line is "Joins X · drag a corner to resize".
  - The strings carry a line break (`{}`). `DrawMobileToolbarStatus` cuts at a line break when there is one, else after the tool's name. In Classic the break wraps as before.
  - The join string's parameters moved (money before the station); its one caller in mobile_build.cpp was updated.
- **Station type chip:**
  - A soft chip in the header, between the title and ✕ (`WID_BRAS_TYPE_CHIP` in `WID_BRAS_SEL_TYPE_CHIP`, new IDs at the end of the enum).
  - It shows the selected type and ▾, and is shown only when there is more than one available type (`GetMobileStationTypes`: every class but waypoint classes, available types only).
  - A tap opens the touch list "Class › Type" (`STR_MOBILE_STATION_TYPE_ITEM`). A pick sets the class and type through `StationPickerCallbacks`, checks the size (`CheckSelectedSize`) and resizes a pending footprint.
  - Tested with the chip forced on (only the default station exists headless): the list opens at the chip, and picking works. Screenshot: `screenshots/round10/P-station-type-chip-forced.png`.
- The catchment row's label lines up with Tracks and Length; it had the list inset on top of the picker's padding.
- **Still not done:** the pending outline in the joined station's colour; "Along ↗ / ↘"; the disabled stepper plate.
- Screenshot: `screenshots/round10/P-station-pending-glass.png`.

## Part Q: queued items show what will be built (§7, first part)

- `GetMobileQueueTile` (mobile_build.cpp) counts only the tiles that change.
  - A queued **track line** counts the tiles on its line and says which piece goes on each: `GetSelectionLinePiece`, the autorail highlight's own test (viewport.cpp, `IsPartOfAutoLine()` and the piece side), applied to any selection rather than the one being dragged.
  - Anything else (stations, depots, signals, tunnels, roads) keeps its whole area, since all of it changes.
- `DrawTileSelection` (viewport.cpp) draws, on a queued line's tiles, the same autorail pieces the pending selection shows, inside the tile outline.
- The number badge is on the item's first tile (where the drag began), not in the middle of its rectangle.
- A diagonal line used to outline its whole bounding rectangle (a 3×3 grid for three tiles); now only the three tiles.
- `mobile_build.h` now includes `tilehighlight_type.h` (`HighLightStyle` in the new signature).
- Screenshot: `screenshots/round10/P-queue-ghost-pieces.png` (item 1 diagonal, item 2 straight).

**Not done yet in §7:**
- Real sprites at 60 %: the ghost is the autorail highlight. Drawing track that isn't built would need the rail drawing code to take a fake tile.
- The dashed select outline with an 18 % fill.
- Tapping a ghost to open the queue sheet on its row; a long press to ask "Remove from queue?".
- The "may fail: overlaps item 1" warning.

## Part R: tap a queued ghost (§7)

- With no construction tool active, a tap on a queued item's tile opens the queue sheet scrolled to that item, with its row highlighted (`MobileBuildOnViewportClick`'s default branch). With a tool active, the tap is for building, as before.
- `ShowMobileBuildQueue(size_t focus = SIZE_MAX)` is now declared in `mobile_gui.h`; `MobileBuildQueueWindow::Focus` scrolls to the row and highlights it.
- Screenshot: `screenshots/round10/P-queue-tap-opens-row.png` (item 2 tapped).
- **Not done:** the long press asking "Remove from queue?", and the overlap warning.

## Part S: bold as its own font size (§9.2)

- **The font:** the TrueType skins load their large font size as the bold.
  - Weight: `GetMobileSkinFontWeight(fs)` gives 700 for `FontSize::Large` and 500 for the others. FreeType's variable-font weight (`SetVariableWeight`) was already there.
  - Size: `GetFontCacheFontSize` gives the skin's large size the normal size.
  - No static bold font file is needed (Manrope is variable).
- **Bold text:** `MobileBoldFont()` returns `FontSize::Large` in those skins and `FontSize::Normal` otherwise, because Classic's large font is a big serif. It's used for:
  - window titles (`DrawMobileTitle`, about 40 sheets);
  - the toolbar status line's first line;
  - money in the pill (and its width);
  - Profit and its values in Finances;
  - labels on filled capsules (Build);
  - the selected tool's label and the selected segment (tab).
- Classic and Classic dark are unchanged (checked).
- **Side effect:** other uses of the large font in those skins (big headlines) are now bold at the normal size. None stood out headless; check the news banner and the high scores on the phone.
- Screenshot: `screenshots/round10/P-bold-title-tab-night.png`.

## Part T: the piece menu as a 3×2 grid of icons (§9.3)

- A long press on a single pending track piece opens `MobilePieceMenuWindow` (mobile_gui.cpp) instead of a text dropdown.
  - It has a new window class at the end of the enum, `WindowClass::MobilePieceMenu`, and widgets `WID_MPM_FIRST`… `WID_MPM_LAST` (a new prefix, checked for collisions).
  - It sits above the toolbar's status line (`ShowMobilePieceMenu`).
- The cells are 68 tall, one style for all, each with its icon (`piece_x/y/n/e/s/w`, 28) and its name in the small font. The piece in review is in select at radius 12; pieces already on the tile are disabled. A tap picks (`MobileBuildSetTrackPiece`), and a tap elsewhere closes the menu (`OnFocusLost`).
- **Test console command** `mobile_piece_menu`: opens the menu for the single pending piece, as a long press does. xdotool can't make a long press, so headless needs this. `MobileBuildShowPieceMenuForPending` in mobile_build.cpp.
- **Fix to part S:** a label next to an icon was measured in the regular font and drawn in bold, which cut "Build" and "Exit" ("Bu…", "E…"). It's now measured in the font it's drawn in, and only filled capsules (Build) are bold; Exit, a soft chip, is regular.
- Tested headless (Night): one track piece; `mobile_piece_menu`; "Top corner" picked (status "3 of 6").
- Screenshot: `screenshots/round10/P-piece-menu-night.png`.

## Part U: Frosted while panning, drag/tap and tab rules, the sheet's grab area (§9.1, §9.5, §9.6)

**Frosted while the map moves (§9.1):**
- `BlurRect` takes a `fast` flag (all three blitter declarations): 8× downsampling, one box pass, and every second pixel of each block sampled.
- `DrawFrostedPanel` uses it while the map moves, without caching and without the output copy. The full blur comes back 150 ms after the map stops (`FROSTED_SETTLE`, was 200).
- **Finding:** the fast blur is only about 10 % cheaper headless (3.3–4.0 ms against 4.5 ms per panel). The downsample's reads shrink, but the write-back still blends every pixel with the tint, and that dominates. The plain tint has to write every pixel too. So the designer's estimate of a quarter of the cost doesn't hold.
- **The design's rule, built in:** the first ten fast blurs are timed. Above 0.75 ms per panel on average (about 1.5 ms a frame with two panels), the panels show the plain tint while the map moves, for the rest of the session. `mobile_frosted_stats` says which one is in use and the trial's average.
- Headless chose the plain tint. Round 9 measured the phone at 0.24 ms per full blur, so the phone should keep the fast blur. **Measure on the phone and report the frame time** (the design asked for it).

**Drag never taps (§9.5):**
- `StartDrag` (mobile_touch.cpp): a drag that starts on a window, and isn't a list scroll or an item pick-up, no longer presses the left button at its start, which used to act as a click (a drag from the pill opened Company). It's ignored until the finger lifts.
- Scrollbars, viewport widgets and the game options and music windows (sliders) still take the press and follow the finger.

**Tabs (§9.6):** a drag starting on the hub's tabs (or their track) moves the sheet like the grabber (`MobileHubTabsWindow::OnDragStart`). A swipe never switches tabs, because a tab acts only on a tap.

**The full-height sheet (§9.5):**
- Its top sits 12 below the pill (`GetSheetSlot`, when the pill exists).
- A drag starting in the 12 px band above a hub sheet's top edge grabs the sheet (`StartDrag`).

**Not testable headless** (xdotool sends mouse events, not touches): the drag/tap rules, the tab drag and the grab band. Check them on the phone.

## Part V: round 9 leftovers (item 11)

**Bridges while laying track** (`AddOfferedBridges`, mobile_build.cpp):
- **Valleys:** lower ground between two tiles of the same height becomes a `MobileCrossing::Valley` span. The track follows the ground by default; the chip says "Follows the ground" / "Tap to bridge instead", and the list's last row is "Follow the ground, no bridge".
- **Red spans:**
  - Water that no available bridge can cross is a blocked span (`blocked`, `longest` from `GetLongestAvailableBridge`).
  - Its chip has a red border and says "Too long for any bridge" / "Longest: n tiles"; its list doesn't open.
  - `MobileBuildCanConfirm` refuses the line, so Build is disabled.
- **Span outlines:**
  - Every span is outlined on the map, its whole stretch from head to head: a bridge in light blue, an offered crossing dashed in orange, a blocked span in red.
  - `GetMobileBridgeSpanTile` and the viewport's `span_outlines` pass draw each tile's edges with `GfxDrawLine`, after the tiles, like the handle knobs.
  - The palette colours stand in for select, amber and stop.
- **Not done:** road lines (spans for the road toolbar); a "blocked" for "something in the way" (only too-long water is detected).

**One Undo for the whole queue (round 9 design, 7):**
- `RunMobileBuildQueue` now records what Undo would remove for every queued construction that was built.
- When all of them can be undone and the player isn't reviewing something else, the toolbar shows Undo for all of it, with the summed refund.
- `MobileBuildUndo` removes the last one, then the others, latest first.
- **Refactor:**
  - `PlanUndo` / `MakeUndo` / `PerformUndo` replace the inline code in `MobileBuildConfirm`, `MobileBuildUndo` and `EstimateUndo`.
  - `GetSelectionKind(sel)` takes any selection, not only the pending one; `GetMobileBuildKind()` wraps it.
- Tested: two queued lines, resumed: "2 built · £945", Undo +£530.

**Classic hub sprites at 2×:** not done. At 300 % the sprites are already at their most detailed zoom and 2× doesn't fit the 24 box. Asked the designer (handoff draft, question 2).

**Findings:**
- **Missing glyphs swap the skin's font.** "⚠" in a new string made the game's missing-glyph check pick a fallback font for the normal size (FreeSans, height 25 against Manrope's 41 for the large size). From then on the bold first status line overlapped the second, since the two sizes no longer had the same height. The string now has no "⚠". **Tip:** a new string in a TrueType skin must only use glyphs Manrope has; check with a font-height print, as in this part.
- With "Build button always opens the category picker" off, Build reopens the last toolbar. To get to another one, use the type chip's "Something else…" or the category button.
- `setting max_bridge_length` is `construction.max_bridge_length` in the console.

**Screenshots:** `screenshots/round10/P-bridge-span-outline.png`, `P-bridge-span-blocked.png`, `P-queue-one-undo.png`.

## Part W: the water toolbar fits a phone held upright

- Seen while testing part V: in portrait, the Water toolbar was wider than the screen, so Build and Demolish were cut off at the right. Its seven tools plus the category button sat in an `EqualSize` row, which made every cell as wide as the widest label ("Aqueduct").
- `MOBILE_TOOLBAR_PORTRAIT_BEGIN` (mobile_toolbar.h): the tool row no longer has equal sizes. Each tool is as wide as its label, and the spare width is shared out (the tools fill).
- The category button, an icon only, has a 40-wide minimum (tools stay 52).
- Fits in Night, Flat and Classic (`screenshots/round10/P-water-toolbar-fits.png`). Airports and Landscaping use the same macro with fewer tools.

## Part X: the rest of §7 — remove by long press, overlap warning

- **Long press** on a queued construction with no tool active asks "Queued item n · Remove from the queue? <what it is>" (Remove / Cancel), via `MobileBuildAskRemoveQueued`, called from `ShowLongPress` (mobile_touch.cpp) after the piece menu. It needs a real touch, so **check it on the phone**.
- **Overlaps:** a queued item whose area overlaps an earlier one gets a second line in the queue sheet, "May fail: overlaps item n", in `text.warning` (`GetMobileQueueOverlap`, `TileArea::Intersects`). Both items still draw on the map.
- Tested headless: two overlapping lines queued; the sheet shows the warning on item 2 (`screenshots/round10/P-queue-overlap.png`).
- Item 8 (§7) is now done, except the real sprites at 60 %.

## Part Y: the user's requests of 12 Dec — level the ground for stations; a terraforming request

**Stations on uneven ground:**
- New setting **"Offer to level the ground for stations"** (`gui.mobile_level_for_stations`, on by default; Settings › Phone and the desktop's interface list).
- When a rail station's estimate fails with `STR_ERROR_FLAT_LAND_REQUIRED`, `TrySelection` works out a levelling:
  - `PlanStationLevelling`: the area of the footprint's tile corners, levelled to the height most of those corners already have (least earth to move). `LevelLand` takes the height from one corner of its area, so the area's corner nearest that height is used.
  - `LevelStationGround`: the `Commands::LevelLand` estimate of it.
- **The choice:** the status line says "Station: Ground isn't level" / "Build levels it first: £187, then builds the station", and Build reads "Level & build". Cancel or ✕ declines. Tapping it levels the ground, estimates the station again, and builds it.
- Multiplayer: the levelling is only sent, so the station waits for a second tap on Build once the server has levelled.
- Undo removes the station, not the levelling.
- The Build capsule is now sized for its longest possible label ("Level & build", "Demolish", …), since its label changes after layout.

**Finding:** `CommandResultCapture` can't nest (it asserts). The levelling estimate is its own capture, so `TrySelection` is now a wrapper around `TrySelectionOnce` that adds the offer after the station's capture has closed. The first version crashed the game here.

**Testing:** headless (Night): two raised tiles, a 4 × 2 station dragged over them; the offer showed; Level & build levelled it and built the station.

**Screenshot:** `screenshots/round10/P-station-level-and-build.png`.

**Terraforming:** the user finds terraforming on a phone very awkward. The request to design a touch-first way to shape the land is in `handoffs/21-impl-to-design-round11.md`, with ideas: area tools with "Level to…", a brush, height feedback, review and Undo.

## Part Z: the Curve tool (the user's request, 12 Dec)

"You point out 2 points, say I want a curve here, and it lays down the best curve."

- **The tool:** "Curve", first in the rail More sheet.
  - `WID_RAT_CURVE` at the end of the rail toolbar's widget enum; a hidden button in the mobile layouts only; the autorail cursor; `HT_RECT`.
  - Its placement is `VPM_X_AND_Y` with a new `DDSP_MOBILE_CURVE` at the end of the plain DDSP enum (not saved).
  - Tap one end, then the other (second-tap). It's always reviewed: the pieces show on the map with the autorail highlight, the rectangle isn't drawn, and the status reads "Curve: 13 pieces · £1,305". Build, Cancel and Undo work as for track.
- **The path** (`PlanMobileCurve`, mobile_build.cpp): a cheapest-path search over track pieces (tile and direction of travel).
  - Costs: a straight piece 10, a diagonal half piece 7, each 45° bend 6 more. 90° turns are never made (`TrackdirCrossesTrackdirs`).
  - An end on existing track continues one of its pieces, and that piece isn't built again. A bare end gets whatever piece the path needs.
  - The path may use bare land, trees and the company's plain track, not water, buildings, stations or steep slopes (`IsCurvePassable`). The search stays in the two ends' rectangle widened by 8 tiles.
  - When nothing fits: "No smooth track fits between these tiles", and Build is off.
- **Building:** one `Commands::BuildRail` per piece, each with its own track (`RemoveRail` for Undo). `PendingSelection::curve` holds the pieces; `TileCount()` counts them.
- **Tested headless (Night):**
  - two free tiles: an L of 13 pieces, built, Undo offered;
  - from the end of a 4-tile line to a tile behind it: the curve continues the line, then bends through two 45° turns.
- **Screenshots:** `screenshots/round10/P-curve-pending.png`, `P-curve-from-track-end.png`.
- **Not done:**
  - Bridges, tunnels and levelling on a curve's way.
  - Slopes aren't considered beyond "not steep": the estimate reports a piece that can't go on its slope.
  - Each piece floats its own "Cost:" text when built (one command per piece).
  - A design for the tool's icon and its place in the More sheet (asked in the handoff).

## Part AA: the Curve tool, finished (the user's request, 12 Dec)

What part Z left out, and the two improvements offered:

**Per-piece checks:**
- `PlanMobileCurve` asks the game itself whether each piece can go on its tile: `Command<Commands::BuildRail>::Do` in test mode, as the local company, cached per tile and track. Slopes, obstacles and ownership are judged as the build will judge them.
- Two things `Do()` doesn't catch are checked first:
  - water: the command's `NoWater` flag is only checked when a command is posted;
  - station tiles: the test passes, but the build fails.
  Pieces go only on bare land, trees, plain track and roads (a level crossing).

**Bridges and tunnels:**
- A straight run may bridge what's in the way: water, roads, track. The shortest bridge that the game accepts (`BuildBridge::Do`), of the type `PickOfferedBridge` chooses (the player's last pick, else the cheapest one fast enough).
- A straight run may also tunnel into a slope that rises ahead of it, with the far end where the ground is as high again, as the game finds it.
- Both cost more than track, so they're used only when they help.
- Status: "Curve: 2 pieces + 1 bridge or tunnel · £1,014". Tested: a curve over a canal built its bridge.

**Levelling on the way:**
- A piece that fails with "Land sloped in wrong direction" can still be used if its tile can be levelled (to the height most of its corners have, `PlanAreaLevelling`, shared with the stations of part Y), at a penalty of 25.
- All the levelling is done first, then the track. A tile that an earlier levelling already flattened is skipped (it failed as "Already flat" before this fix).
- Estimating can't test a piece on ground still to be levelled, so those pieces are left out of the estimate.
- Status: "Curve: 5 pieces, levels 5 tiles · £1,900". Tested over three raised tiles: levelled and built.
- Undo removes the track, not the levelling.

**Ends on a station:**
- A curve may start or end on a station's or waypoint's track (`HasStationRail`, after checking the tile is a station: it asserts otherwise, and the first version crashed). The station's track is continued, never built on.
- Tested from a platform's end: 9 pieces, built.

**How gently it curves:** new setting "Curves the Curve tool lays" (`gui.mobile_curve_style`): Tight, Normal (default), Gentle, in Settings › Phone.
- It sets the least number of pieces between two bends: 0, 1 or 3. A bigger bend penalty alone only lowers the number of bends and doesn't widen them.
- A bend is a change of heading (8 ways), not of trackdir: a diagonal run alternates two half pieces going the same way. Counting trackdir changes made every diagonal step a bend, so Gentle found no path at all.

**One cost text:** a curve's commands run with `_mobile_quiet_costs` set (checked in `CommandHelperBase::InternalPostResult`, mobile only), and one "Cost: £…" for the total floats at the curve's end.

**Screenshots:** `screenshots/round10/P-curve-bridge.png`, `P-curve-levelled.png`, `P-curve-from-station.png`.

**Still not done:**
- Curves through someone else's track (refused on purpose).
- Tunnels are found but not seen in a test: the headless map has no hill in reach.

## Part AB: the pending leftovers (13 Dec)

Everything in the backlog that doesn't wait on the phone or the designer:

- **Toolbar padding and gaps 6** (§4): rail, road and `mobile_toolbar.h` (landscape and portrait). With part W's label-wide tools, the portrait Water toolbar still fits in Flat, Night and Classic.
- **Flat's tools without fill:** `IsMobileGhostWidget` now covers the labelled tools in every TrueType skin (Flat too), not only Glass and Night. The hub tabs' ghosting stays Glass and Night.
- **Finances' Borrow ▾ / Repay ▾:** in skins with mono icons the label is plain ("Borrow") and `DrawWidget` adds the mono ▾ after it.
- **Blocked bridge chip:** a warning icon instead of ▾ (its list doesn't open).
- **Station steppers:** `MobileWidgetDrawsOwnDisabled` (capsules and the four steppers) skips the generic disabled plate, so a disabled − is just dimmed.
- **▴ on an open dropdown** (§6): `DrawButtonDropdown` draws `SPR_ARROW_UP` while its list is open in the mobile layout; the mono icon set maps it to `expand`. The type chips draw their own ▾ and aren't covered.
- **Short titles for long lists:** `MobileIndustryDirectoryWindow::GetMobileDropDownTitle` gives "Produces" and "Accepts" instead of the tooltip sentence.
- **Tabs in landscape:**
  - When equal widths don't fit, each tab is as wide as its label and stays in the segmented track.
  - Only when even that doesn't fit do they take the whole width without a track.
  - The five World tabs now fit the landscape slot in the track. A scrolling strip isn't needed for any hub today, so it stays in the backlog for when one would overflow.
- **Bridges on road lines:**
  - `AddOfferedBridges` takes road lines too (x, y and auto road, not one-way), for water only: a road meets roads and track at junctions and level crossings.
  - `PickOfferedRoadBridge` picks the cheapest bridge not slower than the road type, else the fastest.
  - `PostMobileRoadLine` (road_gui.cpp) builds the bridges first, then the road parts.
  - The estimate of a span and the line's replay pick the road or rail version. The last pick per rail type is kept for rail only.
- **Tested headless:**
  - toolbars in Flat, Night and Classic;
  - Finances;
  - the station steppers;
  - landscape World tabs;
  - Produces opening with ▴ and the title "Produces";
  - a road over a canal: "Road: 2 tiles + 1 bridge (3 tiles) · £963", built, Undo offered.
- **Screenshots:** `screenshots/round10/P-road-bridge.png`, `L-dropdown-short-title.png`, `P-toolbars-6px-flat-night.png`.

**Still waiting:**
- on the designer: the joined-station outline colour, Classic's 2× hub sprites, and the queued ghosts as real sprites at 60 % (asked together with the outline question);
- on the phone: the touch checks, Frosted's frame time, the screenshots, and the release.

## Part AC: phone tests (13 Dec)

- The phone needed pairing again: its wireless-debugging port answered with the TLS request (`STLS`) and refused this computer's key. The user sent a pairing port and code (`adb pair`); connected on 44225. Installed `31f5fb486b`; symbols kept as `scratchpad/symbols/libmain-31f5fb486b.so`.
- On the user's game, paused throughout, nothing built (one track piece was reviewed and cancelled):
  - **Drag from the pill:** opens nothing. **Pass.**
  - **Horizontal swipe on the tabs:** switches nothing. **Pass.**
  - **Vertical drag up on the tabs:** expands the sheet. **Pass.**
  - **Drag down from the 12 px band above the sheet:** collapses it; the banner under the band isn't triggered. **Pass.**
  - **Long press on a single pending piece:** opens the 3×2 piece grid. **Pass.**
  - **Interface style dropdown:** opens at its row with the scrim; one tap doesn't pick. **Pass** (the phone bug of part K is gone).
  - **Settings › Phone:** prefixes gone, the new settings (levelling, curve style) listed; the ‹ back button shows in Glass and Night.
  - **Long press on a queued item:** not tested. Queueing a construction in the user's game was refused by the session's safety check, which is right. Test it in a test game.
- **Frosted while panning (Glass, World sheet open, 8 swipes):**
  - Full blur 1.52 ms per panel on average (6.8 ms worst, 121 kpixels); from the cache 0.13 ms.
  - Fast blur: the first ten averaged 1.45 ms per panel, above the 0.75 ms limit, so the game chose the plain tint while panning, as the design's rule says (4147 panels drawn with the tint).
  - Round 9 measured 0.24 ms per full blur. The difference is worth a look: bigger panels now (one surface per window), and the phone may have been warm.
- **Console on the phone:** `input text` kept the lowercase this time; the console works for commands now.
- **Designer screenshots** (`screenshots/round10/phone/`): Glass World, rail toolbar, More, station picker, settings dropdown; Night World and settings dropdown.
- **Interrupted:** while taking Night's rail toolbar, the phone switched to the user's Claude app. The two screenshots taken then showed the user's own app and were deleted unseen beyond the first. I stopped there. **The game is left in Night**; it was Classic. Restore Classic, or ask the user, next time.

## Part AD: the user's list of 14 Dec

Looked at on the phone first (test game, Night), then fixed:

- **Dropdown controls** (Vehicles' All and Name, World's filters, the map's Contours, every `WWT_DROPDOWN` / `NWID_BUTTON_DROPDOWN`): in the TrueType skins `DrawButtonDropdown` draws one soft control (radius 10), not two square boxes, with the text and a mono ▾ (▴ while open) inside. When open it's in select.
- **Dropdown lists:**
  - **Rounded:** `DrawWindowSurface` treated any window lying inside the sheet slot as part of the sheet and squared its corners, which squared the Borrow and Repay lists. Popups (lists, menus, the piece menu, queries, tooltips) are excluded (`_paint_popup`).
  - **Rows:** inset at both ends, so the ✓ of the chosen row is off the border (the rail type list).
  - **Position:** a list keeps 8 from the screen edges.
- **Scrim:** black 55 % (was 35 %).
- **Menu:** its rows are ghosts on the one surface, a list rather than stacked boxes whose corners overlapped; Quit keeps its red. "Map tools" has a mono ▸.
- **Back with nothing open** opens the menu (`MobileHandleBack`).
- **Stations tab:** a new `MobileStationListWindow` (station_gui.cpp; widgets `WID_MSTL_*`), replacing the desktop window squeezed into the sheet:
  - a search field and a sort button (Name, Total waiting, Highest rating);
  - 52 px rows: the name over the cargo waiting most, the best rating at the end;
  - a footer count;
  - a tap opens the station, a long press shows it on the map.
- **Drawer drag:** the hub sheet follows the finger while its grabber, title or tabs are dragged (`OnLongPressMove`, `SheetState::drag` applied in `GetSheetSlot`), then settles full, half or closed on lift; a short drag springs back.
- **Smooth scrolling:** lists scrolled by finger move by pixels, not whole rows.
  - While scrolling, the list is drawn shifted up by the part-row distance, clipped to the list, with one extra row (`DrawMobileWidgetScrolled`, called from `widget.cpp` for every widget; it only acts on the list being scrolled).
  - On lift, a fling glides on and settles on a whole row (`_list_fling`, 16 ms).
  - Works for every list, since it hooks the shared drawing.
- **Level & build while paused:** a station on uneven ground can be queued (Queue); when the game resumes it's levelled, then built (`QueuedConstruction::level_tile`). Its row reads "Level & build · Station: …".
- **Levelling refused:** when the station's corners can't be levelled (a neighbouring tile can't move), the status says "Ground isn't level, and can't be levelled here: <reason>". This is what the phone showed on 13 Dec, without the reason.
- **Screenshots:** `screenshots/round10/P-dropdowns-menu-night.png`, `P-station-list-night.png`, `P-rail-type-list-inset.png`, `P-borrow-list-rounded.png`.
- **Touch only, checked on the phone:** drawer drag, smooth scrolling, Back.

## Part AE: phone check of part AD (14 Dec)

Build `2b5eb10100`, on a test game (the user's game was saved first as "my game before tests", without touching their other saves):
- **Back with nothing open:** opens the menu, now a clean list. **Pass.**
- **Drawer drag:** mid-drag the sheet is part-way up under the finger, and it settles full on lift. **Pass.**
- **Smooth scrolling:** mid-scroll the top row is cut part-way (the list moves by pixels), then it settles on a row. **Pass.**
- **Long press on a queued item:** "Queued item 1 · Remove from the queue? Track: 1 tile · £90". **Pass.** Removed with the row's ✕.
- **Found:** after a long press, the next tap on the queue sheet showed the mouse pointer and did nothing (it landed on "Resume and build", but nothing resumed). The pointer (cursor arrow) stays visible after a long press. **To fix:** the long press leaves the right button state or the cursor sprite behind.
- **Designer screenshots** added (`screenshots/round10/phone/`): Night rail toolbar, More, station picker (before and after placing, the latter showing the levelling refusal of 13 Dec), queue sheet.
- **Left as found:** the user's game loaded again (Continue points to it), Classic restored, the phone back in the Claude app.
- **Tip:** an app restart (Android killing it) makes "Continue" the last game played. After testing in a test game, load the user's game again so Continue is theirs.
