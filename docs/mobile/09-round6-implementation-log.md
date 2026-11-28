# Round 6 implementation log

Design input: [`handoffs/12-design-to-impl-round6.md`](handoffs/12-design-to-impl-round6.md): polish, the remaining desktop windows, and the skins. Built in the order of its ranked list (§6); the device pass (§3) waits for the phone.

## Progress

| # | Item (handoff §6) | Status |
|---|---|---|
| 1 | Round 5 review fixes (§1) | done, headless |
| 2 | Footprints for pending HQ and industries (§2.4) | done, headless |
| 3 | Refused-join dialog (§2.2) | done, headless (two clients on a local server) |
| 4 | Airport and tree pickers, download progress (§4.1–4.3) | done, headless |
| 5 | Timetable editing, performance rating, story book, the two graphs, dock/airport join (§4.4–4.8) | done, headless (story pages and docks untested: no game script, no coast) |
| 6 | Skin hooks + Classic, pixel-identical (§5.3.1) | done, verified pixel-identical headless |
| 7 | Slate (§5.3.2) | done, headless; Classic re-verified pixel-identical |
| 8 | Flat, with radius and TTF (§5.3.3) | done, headless; Classic re-verified |
| 9 | Glass, with alpha and margin (§5.3.4) | done, headless; Classic re-verified |
| 10 | Ghost signals (§2.3) | done, headless |
| 11 | Infrastructure, newspaper picture, "Random face" (§4.9–4.12) | done, headless (newspaper picture untested: no company or vehicle news in the test games) |
| 12 | Mono icon sheet (§5.3.5) | artwork, not code: the hook (`MobileSkinIcon()`) is in place; Flat and Glass use classic sprites until the sheet exists |
| – | Device pass (§3) | waits for the phone (Tailscale down) |

## 1. Round 5 review fixes (§1)

### Steps
- **Finances compare year (§1.1)** (`MobileFinancesWindow`, `mobile_company_gui.cpp`): `GetPastYears()` counts the years the company has figures for (from `inaugurated_year`, at most the two the game keeps). In the first year the compare dropdown (now in `WID_MFIN_SEL_COMPARE`) and the second value column are gone; later the dropdown offers only years with figures, and `UpdateCompare()` keeps the choice valid when a new year starts (`OnInvalidateData()`). `L01`.
- **Floating finances (§1.2)**: `P07` of round 5 was taken before the fix in round 5 batch 10: every `ShowCompanyFinances()` for the local company now opens the Company hub's Finances tab (`MobileShowFinancesInHub()`), the year-end popup included (round 5 `L44`).
- **Chat button (§1.3)** (`MobileChatButtonWindow`, `mobile_network_gui.cpp`): a text button, "Chat" or "Chat 3" with unread lines, sized for "Chat 99" so it doesn't jump; the base set's `SPR_CHAT` drew as a dash. `L03`.
- **Big tablet (§1.4)**: no change needed. Round 5's `T03` was run with a fixed 200 % (`run_headless.sh 2560 1600 200`); the automatic scale (`-1`) picks 400 % on 2560×1600 (short side ÷ 400). `T01` shows it.
- **Autofill label (§1.5)**: already "Autofill: Off/On" since round 5 batch 10 (round 5 `P06`); `L38` was taken before.
- **Newspaper (§1.6)** (`MobileNewspaperWindow`, `news_gui.cpp`): on the white paper, the date line, the headline in the large font (at most 3 lines), then the body in the normal font, left-aligned. `SplitText()` splits the news text at its first line break (news texts start with a short line such as "Service subsidy offered:"); a one-line text that needs more than 3 large lines is all body. The title bar says "News". `L02`.
- **Pickers in portrait (§1.7)** (`GetSheetSlot()`, `mobile_gui.cpp`): construction pickers (`IsSheetPicker()`: signals, stations, road stops, depots, waypoints, trees) get a sheet as tall as their smallest layout, at most the half sheet, when no hub is open. `P01`.
- **First-run tips (§1.9)**: a new hidden setting `gui.mobile_tip_next` (on no settings page) keeps the tip reached; the next game continues there. Skip and Got it reset it, so turning tips back on starts from tip 1.

### Findings
- **`UpdateTileSelection()` highlights nothing once a touch finger lifts** (`viewport.cpp`): pickers that place by a tap (headquarters, industries) show no footprint at all on the phone. Item 2 needs a frozen highlight of its own.
- A sheet's content keeps the size the layout pass gives it; for a picker the only useful height is `nested_root->smallest_y` (its widgets stretch to fill whatever it gets).
- `tools/mobile/local_server.sh` (round 5) never started: with `set -o pipefail`, `ps -C openttd` exits 1 when no game runs, and `[ -n "$P" ] && kill` fails under `set -e`. Both are guarded now.

### Not done
- Persistence of the tip reached is untested headless: `run_headless.sh` runs with `-x` (never saves the config).

## 2. Footprints for pending headquarters and industries (§2.4)

### Steps
- **A frozen rectangle highlight** (`SetFrozenTileHighlight()`, `ClearFrozenTileHighlight()`, `viewport.cpp`, declared in `viewport_func.h`): sets `_thd` to an `HT_RECT` at a tile and size and freezes it (`_thd.freeze`), so `UpdateTileSelection()` leaves it alone whatever the cursor or finger does.
- **Headquarters** (`MobileCompanyWindow`, `mobile_company_gui.cpp`): a tap shows the 2×2 outline at the pending tile; it clears on Cancel, after building, when placing is aborted and when the window closes. `L04`.
- **Industries** (`MobileBuildIndustryWindow::ShowFootprint()`, `mobile_industry_gui.cpp`): the bounding box of the layout chosen at the tap (the one the build uses, `this->layout`), from the layout's smallest x/y offset; cleared on the same exits. A failed Fund keeps it for another try. `L05` (a factory, 4×4).

### Findings
- Every exit from a pending placement must clear the frozen highlight: nothing else resets `_thd.freeze`, and a stuck one stops all tile highlighting.
- The industry estimate (`CommandResultCapture` in test mode) passes when the company can't afford it; only the real build says "not enough cash". The status line shows the cost, so the player sees why, but a check against the bank balance would warn earlier (backlog).

## 3. Refused-join dialog (§2.2)

### Steps
- **Predicting the refusal** (`CanJoinCompany()`, `mobile_network_gui.cpp`): the server refuses a move silently (`ReceiveClientMove()` only logs "Wrong public key") when the company keeps an allow list without our key. The allow list is part of the company, so the client checks it against its own key (`NetworkClientInfo::GetByClientID(_network_own_client_id)->public_key`) before asking. A server's own player is never refused.
- **The dialog** (`MobileJoinRefusedWindow`, widgets `WID_MJR_*`): the confirmation pattern, not destructive (grey title): "Can't join <company>", the explanation, **Watch** (spectate if in a company; closes the company list) and a green **New company**. It uses the confirmation's window class, so Back closes it and the company list stays open, still connected. `L06`.

### Tips
- Testing a refusal headless: start `tools/mobile/local_server.sh`, join with one headless client and start a company, stop it, then join with a second run (every `run_headless.sh` run writes a fresh config, hence a new player key) and tap that company.

## 4. Airport and tree pickers, download progress (§4.1–4.3)

### Steps
- **Airport picker** (`BuildAirportWindow`, `airport_gui.cpp`, `_nested_mobile_build_airport_widgets`, `mobile` flag): title and ✕; class dropdown (32); a list of 48-tall rows, the name over "4×3 tiles" (plus "· noise n" when station noise is on), the chosen one highlighted, unavailable ones grey; the layout row ‹ "Layout 1 of 2" › only for an airport with several layouts (`WID_AP_MOBILE_SEL_LAYOUT`); the NewGRF extra text; "Show catchment area: On/Off" (one toggle driving the desktop's two buttons); Accepts / Supplies. The preview sprite and the desktop's two coverage buttons sit in a hidden selection (`WID_AP_MOBILE_SEL_HIDDEN`). New widgets appended to `AirportPickerWidgets`. The list resizes with the sheet (`OnResize()` only in mobile: the desktop matrix has no resize step), and the acceptance text no longer grows the window in the sheet. `L08`.
- **Tree picker** (`BuildTreesWindow`, `tree_gui.cpp`, `_nested_mobile_build_trees_widgets`): title and ✕, the tree types as a grid of 5 columns (`MakeMobileTreeTypeButtons()`), each at least 48×48 and filling the sheet's width (spacers keep the last row's buttons the same width), and "Trees of random type". The title/close IDs are in `MobileTreeWidgets` from 1000, far above the type buttons (`WID_BT_TYPE_BUTTON_FIRST + type`). `L07`.
- **Download progress** (`BaseNetworkContentDownloadStatusWindow`, `network/network_content_gui.cpp`): a mobile desc (`WID_MNCD_TITLE` marks it, `IsMobileDownload()`): "Downloading", a 24-tall bar, "x of y", the file being downloaded or "Download complete", and Cancel (OK when done). Centred and at most 360 wide in landscape; along the bottom in portrait. The bootstrap download (first start without graphics) keeps its desktop window. `L09`, `L10`.

### Findings
- The catchment toggle works in the picker, but the **pending airport** doesn't show its catchment: the review flow's frozen highlight adds the catchment only for stations (`ShowFrozen()`, `sel.station`). That's item 5 (dock/airport catchment and join).

## 5. Remaining windows (§4.4–4.8)

### 5a. Timetable editing (§4.4)
- **Travel and wait** (`MobileTrainWindow`, Timetable tab, `mobile_vehicle_gui.cpp`): each row shows "Travel …" in its left half and "Wait …" in its right half; a tap on a half asks for that time (number keyboard) and posts `ChangeTimetable` with `MTF_TRAVEL_TIME` or `MTF_WAIT_TIME` (`timetable_mtf`).
- **Start date** (`WID_MTR_START_DATE`, dropdown): "Start: not set" / "Start: running" / "Start: 9th Mar 1950"; entries Now (`TimerGameTick::counter`), Next month (the 1st, economy calendar; not offered in wallclock mode) and Choose… (the desktop date picker, `ShowSetDateWindow()`; in seconds mode a number of seconds from now, as the desktop asks), all through `SetTimetableStart`.
- **Clear** (`WID_MTR_CLEAR_TIMETABLE`): asks (destructive), then `ChangeTimetableBulk` with 0 for wait and for travel times.
- Bottom rows: the start date dropdown; Autofill: On/Off · Clear · More ›. `L11`.

### 5b. Performance rating (§4.5)
- **`MobilePerformanceWindow`** (`mobile_company_gui.cpp`, widgets `WID_MPR_*`, class `PerformanceDetail`): a row of 32 per criterion: its name and the amount against what is needed ("Loan: £100,000 of £250,000"), the points ("30 / 50") at the end, and a bar under it filled in the **company colour**; the total in a row of its own at the bottom; a company dropdown when there are several companies. Opened by the League's "Performance rating ›" over the list and by `ShowPerformanceRatingDetail()` in the mobile layout. The scores are recalculated on opening and every 2 s (`_score_part` isn't saved). `L12`.
- The list scrolls by whole rows but resizes by the pixel (capacity = height ÷ row): under the hub's tabs in landscape only 7 of the 9 rows fit, and with a row-sized resize step the window stopped short of the sheet's bottom and the League's own button showed through.

### 5c. Story book (§4.6, round 5 §10.3)
- **`StoryBookWindow`** (`story_gui.cpp`) gets a mobile desc in the World hub's Story tab: ‹ · the page dropdown · › on top (40 tall), the page filling the sheet with its scrollbar. The window knows its layout by the missing caption (`mobile`). Story buttons are at least 40 tall (`GetPageElementHeight()`), their text centred. An empty book says "No story yet. A game script can write one". A game script's centred book (`ShowStoryBook(..., centered)`) keeps the desktop window. `L14`.
- Untested with pages: the base game writes none; a game script is needed.

### 5d. Town cargo and industry production graphs (§4.7)
- A second mobile graph desc (`_nested_mobile_child_graph_widgets`, `graph_gui.cpp`): ‹ and the title (`WID_GRAPH_CAPTION` drawn as a mobile title), the graph, and the cargo chips; no graph dropdown. `ShowTownCargoGraph()` and `ShowIndustryProductionGraph()` put it in the sheet in place of the town or industry window (`MobileShowInfoWindow()`); ‹ (`WID_MGRAPH_BACK`) closes it and reopens that window. All ranges (produced, transported, delivered, waiting) are drawn; toggling them would need a second row of chips (backlog). `L13`.

### 5e. Dock and airport catchment and join (§4.8)
- **Review flow** (`mobile_build.cpp`): `MobileBuildTapPending()` takes an optional catchment radius; a tapped station part (dock, airport) is a station for the review: its catchment is drawn around the pending footprint when "Show catchment area" is on (`ShowFrozen()`, `GetStationCatchmentRadius()`), and the stations it can join are found as for a rail station (`UpdateJoinCandidates()`; the gate is now `IsStationPending()`). Shared helpers for a picker's join dropdown: `ShowMobileJoinDropDown()`, `OnMobileJoinChosen()`.
- **Airport**: the radius from the airport spec (or `CA_UNMODIFIED`); `PostMobileAirport()` builds with the join choice (`GetMobileStationJoin()`); the picker has a join row (`WID_AP_MOBILE_SEL_JOIN`, shown while there is a choice, checked every tick) and its catchment toggle refreshes the pending footprint. `L15`.
- **Dock**: a picker in the sheet now opens with the dock tool (`BuildDocksStationWindow` with a mobile desc: title and ✕, "Show catchment area: On/Off", the join row, Accepts / Supplies; `ShowMobileDockStationPicker()`), closed when another tool is chosen or the tool is dropped; the dock builds with the join choice, `CA_DOCK` catchment.

### Not done (item 5)
- Range chips for the town and industry graphs.
- Docks untested headless (the test map has no coast).

## 6. Skin hooks, Classic pixel-identical (§5.3.1)

### Steps
- **`src/mobile_skin.cpp`, `mobile_skin.h`** (new): `MobileSkinDesc` (§5.1): the colour tokens of §5.2 (`MobileSkinTokens`, 24-bit RGB plus alpha), frame style (Bevel / FlatBorder / Flat), corner radius (panels and buttons), chrome margin, a TrueType font file, mono icons. The table holds Classic, Slate, Flat and Glass with the designer's values; Classic's tokens are unused (it draws as today). `GetMobileSkin()` returns Classic until the setting exists (item 7).
- **Hooks**, each returning the classic result for Classic and for the desktop layout (`IsMobileSkinned()` is false there):
  - `MobileSkinDrawFrame()` at the top of `DrawFrameRect()` (`widget.cpp`): panels, buttons (raised, lowered, disabled) and insets/edit boxes all go through that one function, told apart by `FrameFlags`;
  - `MobileSkinTextColour(meaning, classic)`: text colours by meaning (`MobileSkinText`); first used for the money in the status pill;
  - `MobileSkinIcon(classic)`: the icon lookup;
  - `MobileSkinChromeMargin()`: added to the margin of the layout pass (`RelocateMobileWindows()`).
- **Verified pixel-identical**: `tools/mobile/skin_screenshots.sh` takes the same three scenes (paused game with the World hub's Towns tab; the rail toolbar with a pending track; portrait with the Company hub) with a given binary. The binary from before the hooks and the new one differ only on the map (animated smoke and water, also between two runs of the same binary), at the cursor, and in the "World population" figure (the game ran a few ticks longer before the pause); every frame, button, inset and text of the interface is identical.

### Tips
- Running an **older binary** for a comparison: it needs the language file it was built with (a changed `english.txt` gives "No available language packs"). Make a directory with links to the build's `ai`, `baseset`, `game`, `media`, `bin`, copy the old binary in as `openttd`, and generate its `lang/english.lng` from the old `english.txt` with `build/src/strgen/strgen -s <dir with english.txt> -d <dir>/lang <english.txt>`. A binary copied anywhere without its data starts to a black screen.
- Headless screenshots of a paused game are deterministic in the interface but not on the map (animations run while paused); compare UI regions with `compare -metric AE` on crops.

## 7. Slate (§5.3.2) and the Interface style setting

### Steps
- **Setting** `gui.mobile_skin` (Settings › Phone › "Interface style", a dropdown; `MarkWholeScreenDirty()` on change, so it switches live). Only Classic and Slate are offered until Flat and Glass are built (`max = 1`).
- **Frames** (`MobileSkinDrawFrame()`): the background token of what the frame is, then for FlatBorder a 1 GUI px border in `panel.edge`, and Slate's `panel.highlight` line along the top inside of panels. What a frame is comes from:
  - its colour where the colour means something: green → `go`, red → `stop`, yellow → `banner.news`, (light) blue → `banner.tip`;
  - otherwise the widget being drawn, set by the widget code (`MobileSkinSurfaceScope`): `NWidgetBackground::Draw()` sets Panel (Inset for `WWT_INSET`), `NWidgetLeaf::Draw()` sets Button for buttons and dropdowns, Inset for matrices and edit boxes, Title for captions; empty widgets, labels and text keep their container's;
  - a lowered button is `select`; a lowered frame drawn by a window's own code (a list well, a chosen row) is `inset`.
- **Text** (`MobileSkinRemapText()`, called from `SetColourRemap()` in `gfx.cpp`): black, white and grey text takes the text token of the surface it is on; colours that carry meaning (red, yellow, orange, cream, the company colours) stay. `DrawLayoutLine()` tells the skin where the text is (`MobileSkinTextAt()`): text inside the last frame drawn is on that frame (a label on a button), otherwise on the widget itself. Without the position, text drawn after a green "On" took the dark `go.text` for the rest of the panel.
- **Tokens to palette**: UI drawing is palette based, so every token becomes its nearest palette colour (`GetNearestColourIndex()`, cached).
- **The map is never skinned**: `ViewportDoDraw()` sets `_mobile_skin_viewport` for its duration.
- Screenshots (both orientations, the designer's scenes): `screenshots/round6/skins/slate-{L,P}-{shell,towns,rail,menu}.png`, `slate-L-confirm.png`, `slate-L-settings.png`. `tools/mobile/skin_scenes.sh SKIN OUTPREFIX` takes them for any skin.

### Findings
- **Nearest palette colours aren't the token values**: Slate's `#1E2530` panel comes out a dark blue-grey of the DOS palette (`L-shell`). Exact RGB needs either a 32 bpp fill path for the skin or palette entries of its own; for the designer to judge on the phone.
- The main menu's Continue kept its cream second line on the green `go` background (cream isn't a token). Fixed in item 8: all decorative colours follow the surface's text token.
- Classic re-verified after the text hook: the interface regions are pixel-identical to the binary from before the skins.

## 8. Flat (§5.3.3)

### Steps
- **Rounded corners** (`FillRoundedRect()`, `mobile_skin.cpp`): each of the first and last `radius` rows is inset by the circle; panels and titles take the skin's panel radius, buttons and wells its button radius (Flat 5/5, Glass 8/7). With a border the frame is the edge colour rounded, then the background rounded 1 px inside.
- **The font**: `media/baseset/Inter-Medium.ttf` (and `Inter-LICENSE.txt`, SIL OFL 1.1), listed in `media/baseset/CMakeLists.txt` with OpenTTD's own TrueType fonts, so it reaches `build/baseset` and the Android assets the same way. `GetFontCacheFontName()` (`fontcache.cpp`) asks `GetMobileSkinFont()` first (unless the player configured a font): the skin's file from the base set directory, for the normal, small and large sizes; monospace keeps its font. Inter **Medium** rather than Regular: it is closest to the weight of the sprite font at phone sizes.
- **Live switching**: the setting's callback `ApplyMobileSkin()` reloads the fonts and lays everything out again, as the desktop's "use sprite font" toggle does.
- **Text policy** (§2.5), now in `MobileSkinRemapText()`: red stays meaningful (the skin's `text.negative`, or the surface's text on red and selected surfaces); grey is `text.secondary` (or `button.text.disabled` on buttons); every other colour (black, white, gold, orange, yellow, cream...) is the surface's text token. Money in the status pill comes as a raw palette colour from its token (`MobileSkinTextColour()` returns an `ExtendedTextColour` with `IsPaletteColour`), which the hook leaves alone.
- **No drop shadows** on skins (`MobileSkinNoTextShadow()`, used by `SetColourRemap()` and `DrawLayoutLine()`): dark text with the desktop's black shadow smudged on Flat's light panels. The map keeps its shadows.
- **Edit boxes**: `QueryString::DrawEditBox()` no longer fills the well black under a skin; the frame hook has drawn it in `inset.bg`.
- The setting now offers Classic, Slate and Flat.
- Screenshots: `screenshots/round6/skins/flat-{L,P}-{shell,towns,rail,menu}.png`, `flat-L-confirm.png` (and Slate retaken with the text policy).

### Findings
- **The map's labels change font too**: town and station names use the normal font, so with Flat they are in Inter. The design says a skin must not change the map; separate fonts for viewport signs would need a font size of their own. Kept for now; a question for the designer.
- Scrollbars and the edit box's clear button keep their classic look (they fill with the widget colour's gradient directly, not through `DrawFrameRect()`). Backlog.

## 9. Glass (§5.3.4)

### Steps
- **Translucent panels without a real blend** (`ResolveToken()`, `FillToken()`, `mobile_skin.cpp`): UI drawing is palette based (8 bpp and 32 bpp alike), so a token with an alpha is drawn one of two ways:
  - a **dark** token (Glass `panel.bg` #0E1218 at 85 %, title bars, `inset.bg` black at 30 %) darkens what is below by repeating the game's own transparency darkening (`PALETTE_TO_TRANSPARENT`, 60 % brightness per pass): the number of passes is chosen so the brightness left is about 1 − alpha (85 % → 4 passes, 30 % → 1). That is the "darkening blend, no blur" of the design;
  - a **light** token (Glass `button.bg` white at 8 %, pressed 18 %, `panel.edge` 14 %) is mixed into the panel colour and drawn solid.
  Translucent rounded panels draw the darkened inside and then the edge as an outline (`DrawRoundedOutline()`), because filling the edge colour first would cover the map.
- **Chrome margin**: Glass's 6 GUI px are added to the layout pass's margin (`MobileSkinChromeMargin()`, item 6): the pill, minimap button, dock and sheet float away from the edges.
- **Manrope**: Google Fonts only ships it as a variable font (`Manrope[wght].ttf`, SIL OFL 1.1), bundled as `media/baseset/Manrope-Variable.ttf` with `Manrope-LICENSE.txt`. Its default weight is 200 (ExtraLight), so the FreeType loader (`freetypefontcache.cpp`) sets the weight of any variable font to what the skin asks for (`GetMobileSkinFontWeight()`: 500 on a skin, untouched otherwise) with `FT_Get_MM_Var()` / `FT_Set_Var_Design_Coordinates()` (`SetVariableWeight()`).
- The setting now offers all four: Classic, Slate, Flat, Glass.
- Screenshots: `screenshots/round6/skins/glass-{L,P}-{shell,towns,rail,menu}.png`, `glass-L-confirm.png`.

### Findings
- At the design's 85 % the panels are nearly black over the map; the map shows through only at the edges and in bars. That's the value the design chose for readability over a busy town (§5.2); 72 % for button-only bars isn't separate yet (the frame hook doesn't know which window it draws; all panels use 85 %).
- Palette mapping again: Glass's green `#2FB36B` becomes a pale grey-green. A 32 bpp fill path for skin colours would give exact values (backlog, with Slate's finding).
- A static Manrope Medium would have needed a font tool (fontTools) that isn't installed here; setting the weight at load works for any variable font and keeps the official file.

## 10. Ghost signals (§2.3)

### Steps
- **Where they go comes from the estimate**, not from a second copy of the placement rules: while `TrySelection()` estimates a signal selection (not a removal), `_mobile_ghost_recorder` points at the list of ghosts (`mobile_build.cpp`). `rail_cmd.cpp` records into it:
  - `CmdSignalTrackHelper()` (dragging a row): only the signals it really places; its test placements (looking for spots to minimise gaps) aren't recorded (`_signal_track_helper_active`);
  - `CmdBuildSingleSignal()` called directly (a tap);
  - `RecordGhostSignal()` skips conversions and tracks that already have a signal, and works out the signal positions as the command would (the copied positions of the row, or the default: both sides, one for path signals).
- **Drawing** (`DrawSignals()`, `DrawSingleSignal()`, `rail_cmd.cpp`): a tile with a ghost is drawn through the signal code even without signals of its own; the ghost uses the pending type and variant. The ghosts last while the review is pending (`SetState()` clears them) and their tiles are repainted when they change.
- **Solid, not see-through**: the game's transparency drawing only darkens a sprite, which can't be seen on grass. The design's fallback applies: the real sprite, solid, over the pending stretch's white highlight. `L16` (ghosts, then the same three signals built).

## 11. Infrastructure, newspaper picture, Random face (§4.9–4.12)

### Steps
- **Infrastructure** (`CompanyInfrastructureWindow`, `company_gui.cpp`): a mobile desc (title, ✕ `WID_CI_MOBILE_CLOSE`, the list with rows of 32); the same item list as the desktop, drawn as label ··· "count · £x a year" (just the count when maintenance is off), section headers in dark green, and "Total maintenance" at the bottom. Opened from the company window's "Infrastructure ›" over it in the sheet. `L18`.
- **Random face** (§4.12): the company window's Face button became "Random face": `RandomiseCompanyManagerFace()` on a copy of the current face (same style), then `Commands::SetCompanyManagerFace`. The desktop face editor is no longer reachable from the mobile layout. `L17`.
- **Newspaper picture** (§4.11, `MobileNewspaperWindow::DrawPicture()`, `news_gui.cpp`): between the date and the headline, centred: the president's face for company news (`NewsStyle::Company`), the vehicle for a new vehicle (`NewsStyle::Vehicle`), in newspaper grey unless the paper is in colour. Drawn at its natural size, not scaled to the sheet width (sprites don't scale here).

### Not done
- The newspaper picture is untested: neither test game produced company or new-vehicle news in the time tried.
