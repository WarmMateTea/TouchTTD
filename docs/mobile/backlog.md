# Backlog

Things to do in a later step, with enough context to start without re-researching. Newest first within each section. Move an item into a round's log when work on it starts.

## Android

### Keep a running game alive in the background: done (26 Nov), see `06-round3-implementation-log.md` part A

Left over: a "Continue" entry on the main menu (the menus are in design round 4); keeping single-player time running in the background would need `SDL_HINT_ANDROID_BLOCK_ON_PAUSE=0` and is not wanted for now.

### Other Android items
- **Minimap: zoom in further** (user, 27 Nov: "it could zoom in a bit more"). The smallmap's most detailed zoom is 1 tile per 4×2 screen pixels (`SetZoomLevel()`, `zoomlevels[]`); more needs `DrawSmallMapColumn()` to write 2×2 pixel blocks (or drawing into a buffer and scaling it up).
- **Top edge follows the safe area too** (user, 26 Nov; first part done in round 4: the chrome sits against the cutout's rectangles): the status pill, the minimap button and the banners sit some distance below the real top (camera cutout inset, maybe the rounded corners). They should slide with the safe area like the bottom dock does, and an option to sit closer to the edge would be nice. Start: `RelocateMobileWindows()` places them at `safe.top + margin`; check what `OpenTTDSurface` reports at the top (cutout vs status bar) on the Poco.
- **Pinch on the minimap** is untested on the device (adb can't do two fingers): ask the user.
- **Hover tooltips after taps:** Android leaves the emulated mouse pointer where the finger lifted, so OpenTTD treats it as a hover. Belongs to the gesture layer.
- **Sound:** the message "Only a fallback sound set was found" appears on start. Bundle OpenSFX (and maybe OpenMSX) in the APK.
- **Release signing:** builds are signed with the debug key. Create a release key before sharing builds beyond the user's phone. An update signed with a different key can't install over the old one, so do it early.
- **GitHub Actions build:** option B in `02-android-build-plan.md`, for builds that don't depend on this server.
- **Rotation:** test a live rotation on the device (the layout pass handles it, but it has only been tested from a fresh start).

## Mobile UI
- **Corner handles of a station footprint** don't show inside the white rectangle (neighbouring outlines cover them). Needs a marker sprite; asked the designer (handoff 07).
- **Fund new industry: footprint highlight** (round 5 §9.3): the pending industry shows only the tapped tile. `IndustrySpec::layouts[layout]` gives the tiles; highlight their bounding box with `SetTileSelectSize()` after the tap.
- **Rail and road toolbars on MobileToolbarWindow**: they predate the base class and keep their own copies of the status, Cancel and Build logic.
- **Steppers: hold to repeat** (round 5 design §4): Settings' − value + steps once per tap. A held finger is a long press today (tooltip); repeating needs the gesture layer to send repeated clicks while a stepper button is held.
- **Station picker Type row** for NewGRF station classes/types (design round 3 §3.2) isn't built; base game unaffected.
- **Group extras** (round 5 §12; per-group autoreplace done in round 7): the group manager lacks colours, sub-groups and "add shared vehicles" (`Commands::SetGroupLivery`, `AlterGroupMode::SetParent`, `Commands::AddSharedVehiclesToGroup`).
- **Timetable: travel times and start date** (round 5 §12): the mobile Timetable tab sets wait times only; travel times (`MTF_TRAVEL_TIME`), clearing, and the start date are in the desktop timetable window behind "More timetable options ›".
- **Company window leftovers** (round 5 §13.1): the face is drawn at desktop size (no 64-tall row); the face editor and infrastructure are desktop windows; while placing the headquarters the highlight follows the pointer rather than staying on the pending 2×2 (keep `_thd` on the pending tile, as the review flow's `ShowFrozen()` does).
- **Online content leftovers** (round 5 §14.1): the download progress window is the desktop one (restyle: bar, "x of y MB", Cancel 40 tall); details are a panel under the list, not an inline expansion; the state icons are the small desktop sprites.
- **Text input** (round 5 §14.3): all built in round 7 (parts H–J). On the phone, verify the selection with the soft keyboard and the placement above it.
- **Multiplayer leftovers** (round 5 §15.3): a ping per server (needs the coordinator's data), team and private chat, the start-server window in a mobile layout, and for company owners, adding a player to the allow list from the mobile layout (the desktop client list has it).
- **First-run tips resume** (round 5 §15.2): remember the tip reached, so leaving mid-way doesn't restart them.
- **Skins: exact colours** (round 6, items 7-9; round 7 design §3.2: palette is fine for v1): a 32 bpp fill path for skin frames would give the exact RGB and real alpha. Only if Glass still disappoints on the phone after round 7.
- **Depot entrance arrow** is the white one-way road arrow; `PALETTE_TO_YELLOW` doesn't recolour it. A real yellow arrow needs a sprite.

## Glass: stale pixels under translucent panels (found in the round 7 device pass) — FIXED in round 7 part C (the map is drawn under translucent windows)

Glass darkens whatever the screen buffer holds under a panel (`MobileSkinDrawFrame`, repeated `PALETTE_TO_TRANSPARENT` passes). Where the map doesn't redraw first, old pixels show through. Seen on the phone: a darker rectangle where the status pill was before a sheet covered it, and the main menu's version line under the navigation bar after Continue (gone at the next full redraw). Headless: ghost text of another row in the Online content list. A fix probably needs the area under a translucent frame redrawn (the viewport, or a solid fill under the window's own bounds) before the darkening. Look at it together with round 7 §2.3 (single 65 % level).

## Industry picker: "Place it" when the company can't pay (round 7, part D)

The money check comes at the review after placing; the picker's "Place it · £x" button is still green when the price is above the company's money. Could grey it, or say "(not enough money)".

## Design needed: tables and scrolling in the skins (user, 29 Nov)

The user, using Flat/Slate/Glass on the phone: tables and scrolling "don't look right currently" and need a design of their own. That means the list wells, row separators, column alignment (finances, infrastructure, league, station lists) and the skinned scrollbar (part C of the round 7 log: inset track, rounded thumb, symbol arrows). Ask the design session for: row and header styles per skin, separators, zebra or not, and how scrolling shows on touch (thin overlay thumb vs the classic bar with arrows). Pass this with the round 8 request. Concrete case: the Finances "Profit" row is highlighted with a light classic grey band in Glass, red figures on it unreadable (`screenshots/round7/phone-glass-company-finances.png`).

## Menu: the red buttons touch (user, 30 Nov)

In the Menu hub's list, "Exit to main menu" and "Quit game" (both red, `stop` surface) sit directly against each other with no gap. In the rounded skins (Flat, Glass) they read as one red block. Give the destructive pair a gap (and maybe a separator above them) in `mobile_gui.cpp` (the menu list's `NWID_VERTICAL` with the 40-tall `WWT_PUSHTXTBTN` rows).

## Glass: a design pass of its own (user, 30 Nov)

Glass isn't up to spec yet, especially colours and icons. The user wants a separate design pass for it rather than more patching. Inputs for that pass:
- colours are nearest palette entries (round 7 log, palette table); exact colours need a 32 bpp fill path for skin frames (`MobileSkinDrawFrame`, `FillToken`);
- translucency is darkening passes (now 2, about 64 %), drawn over the live map since round 7 part C;
- icons are the classic sprites until the mono icon sheet exists (the designer offered to draw it as SVG; `MobileSkinIcon` is the hook);
- phone screenshots: `screenshots/round7/phone-glass-*`.

## Design needed: the rail toolbar's tools are hard to read (user, 30 Nov)

From playing on the phone:
- The rail toolbar doesn't make clear that its **first icon picks the track type** and the **second lays track**. They read as two tools of the same kind.
- The tool icons are **small on the phone**, so it's hard to tell what you're about to lay down.

For the design session: a clearer track-type control (a labelled chip or dropdown, "Rail ▾", apart from the tools?), larger icons or labels in the tool row, and how this fits the mono icon sheet. Screens: the portrait and landscape rail toolbars (`screenshots/round7/skins/*-rail`).

## Order drag: pick-up and ghost row (user, device pass 30 Nov)

Dragging an order works, but the user wants it to feel like a phone list: the row lifted **under the finger**, a **ghost row** where it will land with the other rows moving aside as a live preview, and a **drag handle** icon on each row (≡ at the row's end). The current code: `MobileTrainWindow::OnLongPress*` in `mobile_vehicle_gui.cpp` (round 5 batch 10). Design detail first (handle position, ghost style per skin).

## Two-finger drag before any track is laid out (user, device pass 30 Nov)

Item 2 of the device pass "works a little weirdly when no track has been pre-laid out". Ask the user what they see; with `gui.mobile_build_drag_pans` on, one finger now pans in that state anyway.

## "Not exactly mobile friendly" (user, 30 Nov)

The user will send screenshots of screens that still feel desktop-like. File them here and pass them to the design session.

## Track laying with a second tap: DONE (round 8, 11-round8 log part J)

The user's rule, to build after the design handoff arrives:
- **First tap**: places the first indicator (a one-tile pending selection with its handle, as now).
- **Second tap**: if the first and second tiles make a valid selection for the tool (track: straight or diagonal, as autorail draws; road: straight; area tools: any rectangle), place the second indicator there (the selection now runs between them). If not, **move the first indicator** to the tapped tile.
- **Dragging** works as it does now (a handle stretches; with `gui.mobile_build_drag_pans` a drag elsewhere pans).

Where: `MobileBuildOnViewportClick` (`mobile_build.cpp`) decides presses on the map while a selection is pending. A tap there currently pans (nothing happens). The touch layer (`mobile_touch.cpp`) clicks on lift, so the build code would get the second tap as a press and release without movement. `SetSelectionArea(sel, start, end)` and `TrySelection(sel, true)` rebuild the selection and its estimate.

## Track-laying crash on the phone: FIXED (year-end finances with a pending selection; 11-round8 log part M)

The user reports frequent crashes while laying track (a drag or a second tap), on the build with the Build sheet. No `crash*` file is written (see 11-round8 log, part I), so the game's crash handler isn't reached.

To start:
1. Connect adb.
2. Start the app and run `adb logcat --pid=$(adb shell pidof io.github.warmmatetea.touchttd) -v time > crash.log` in the background.
3. Ask the user to reproduce the crash, then read the last lines of `crash.log`: look for a Java `FATAL EXCEPTION`, or a `DEBUG` tombstone if the crash was native.
4. If logcat shows nothing, add a Java `Thread.setDefaultUncaughtExceptionHandler` that writes to the external crash dir.

## Haptic tick (round 8 §1.3, device check 3)

The design wants a light haptic tick for a long-press and for a second tap that moves the first end. Nothing calls haptics today.

To start:
1. Add a JNI call from C++ to a static Java method in `OpenTTDActivity`, which calls `View.performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK)` on the SDL surface.
2. Call it from `mobile_touch.cpp` when the long-press fires, and from `MobileBuildOnViewportClick` when `IsValidSecondTap` is false.
3. Desktop builds: a no-op.

## From the user's phone session (6 Dec, round 8)

1. **Bridges can't be built.** The user reports the Bridge tool doesn't build. To check: rail Bridge (landscape toolbar, or More in portrait): drag or second-tap across a valley or water, then the bridge list (`MobileBuildState::BridgePicking`, `MobileBuildOnRelease` → `OnPlaceMouseUp`). Possibly second-tap: `WaitsForSecondTap` excludes `DDSP_BUILD_BRIDGE`, so a bridge still needs a drag, and with "drag moves the map" on a drag pans. A bridge may therefore be impossible to start with the pan setting on. Add `DDSP_BUILD_BRIDGE` to the second-tap tools (valid when straight) and test.
2. **Tap a single tile with a track tool to cycle the track piece.** Repeated taps on the same tile while one tile is pending cycle through the pieces possible there (X, Y, the four corners); later, holding the tap opens a pop-up menu of the pieces. Today a tap on the pending tile grabs its handle. Where: `MobileBuildOnViewportClick` (Pending, `WaitsForSecondTap`, tap on the same tile), with the piece in `_thd.drawstyle` / the selection's `selend` offset.
3. **The "pick a build tool" panel needs a review.** The Build sheet (round 8 part G): the user finds it needs a design review. Send screenshots (`P-build-sheet.png`, landscape) to the designer: tiny icons on big tiles, greyed future types, empty space in portrait, the pause banner covering its title.
4. **Autobridge when laying track:** when a dragged or second-tapped track line crosses water, a valley or a road or rail, offer a bridge for that stretch automatically (OpenTTD has no such feature: the estimate would split the line into track + bridge, choose the cheapest or fastest available bridge, and show it in the review).
5. **The cursor shows** on the phone (the mouse pointer sprite is drawn at the last touch). Hide the game's cursor in the mobile layout on touch devices (`_cursor.visible`, or skip `DrawMouseCursor` when the last input was touch).
6. **Queue building while paused:** with the game paused, Build in review says "Paused · tap ▸ to build". Instead, let the player confirm and queue the construction, run it on unpause (a queue of `PendingSelection`s posted in order; show them as ghosts), with a way to cancel queued items.
7. **Tapping the red "can't … while paused" status line unpauses** the game (`WID_RAT_STATUS` / `WID_ROT_STATUS` / the generic toolbar's status: when the message is the paused one, a tap posts `Commands::Pause` off, as the ▸ in the status pill does).

## Moved into round 9 (6 Dec)

The design answered the 6 Dec items in `handoffs/18-design-to-impl-round9.md`. Each is now planned in `12-round9-implementation-log.md`:
- cycling the track piece (§5);
- autobridge (§6);
- the queue while paused (§7);
- the paused status line that resumes (§7);
- the Build sheet review (§4, v2);
- the pointer shown (§3.8);
- the bridge tool with second-tap (§6).

The user also added a tree visibility toggle button to the plan.

## Paused track piece status (round 9, small): DONE: "Piece 2/6" and "Paused · Queue adds it"

While paused, a pending single track piece shows "Paused · Queue adds it" instead of "n of 6 · tap again for the next" (`GetMobileBuildStatusText`, `mobile_build.cpp`: the failed or paused branch runs first). Show both lines: the piece line, then the queue hint.

## Landscape status line too narrow (round 9): DONE (round 9 log, part U)

With the labelled cells widened to fit their labels (round 9 part E), the landscape rail toolbar leaves the status line only about 80 GUI px. The round 8 design (§1.2) wants at least 140, with tools moving behind More when they don't fit, so long statuses wrap and their second line is cut off.

To start: in the rail and road toolbars' landscape layouts, put Bridge, Tunnel and Demolish in selections that the toolbar hides, adding them to More's list, when `WID_RAT_STATUS` would be under 140 at the current width (`OnResize`, or the relayout in `RelocateMobileWindows`). `GetMoreTools()` must then follow what is hidden.

## Hub tabs that don't fit: a scrolling strip (round 10 design, 3)

When the segments don't fit at equal widths (the landscape side panel, the five World tabs), the design wants the strip to scroll horizontally, with a 16 px fade at the cut edge. Round 10 part E falls back to full-width tabs with no track (`MobileHubTabsWindow::UpdateWidgetSize`). A scrolling strip needs the tabs drawn by the window itself (one `WWT_EMPTY` for the strip, a horizontal offset, drag to scroll; a tap picks a tab). See `docs/mobile/13-round10-implementation-log.md` part E.


## Dropdowns: ▴ on the opener, short titles for long lists (round 10 design, 6)

Round 10 part M built the placement, the scrim and the rows. Two details are left:
- **▴ on the opener:** the control that opened a list should show ▴ in its pressed state while the list is open. The control already stays above the scrim (`DrawMobileDropdownScrim` leaves it out); the ▴ needs the dropdown arrow drawing (`NWidgetLeaf::Draw`, `WWT_DROPDOWN`) to know its list is open (`NWidgetDisplayFlag::DropdownActive` may already say so).
- **Short titles:** a long list's sheet takes its title from the control's tooltip (`DropdownWindow::GetButtonTitle`), which can be a sentence. Windows can give a short name with `Window::GetMobileDropDownTitle()`; add them for the industry filters and the other long lists.

## Station picker: the pending outline in the joined station's colour (round 10 design, 5)

**Settled (round 11 design, 2.1):** one white outline on the new and the joined tiles. Built in round 11 part F; the options below are no longer needed.

The design wants the pending station's outline drawn in the colour of the station it joins. The outline is the game's tile selection (`DrawTileSelectionArea` in viewport.cpp, `HT_RECT`: `DrawTileSelectionRect(ti, PAL_NONE)`).
- **Why it isn't done:** the selection sprite is white, and a company recolour (`GetColourPalette`) only remaps the company-colour palette range, so it leaves white unchanged. The other ready palette, `PALETTE_SEL_TILE_BLUE`, is already the catchment ring's colour.
- **Options:**
  - (a) a recolour sprite per company colour that maps the selection's white to that colour;
  - (b) draw the outline as lines in screen space (as the handles are) in the joined station's company colour;
  - (c) ask the designer for one "joins" colour.
- Asked in `handoffs/21-impl-to-design-round11.md`.

## Small round 10 leftovers

Done 13 Dec (round 10 log, part AB): toolbar padding 6, Flat's ghost tools, the Finances ▾, the blocked chip's ▾, road bridges, ▴ on open dropdowns, short list titles, landscape tabs in the track. Left:
- **Queued ghosts as real sprites at 60 %** (round 10 design, 7): today the autorail highlight shows the pieces. Drawing track that isn't built needs the rail drawing code to take a fake tile.
- **A scrolling tab strip** for a hub whose tabs don't fit even at their labels' widths (none today).

## Round 11 leftovers (15 Dec)

- **The cursor after a long press:** after a long press, the cursor arrow stays on screen and the next tap may not register (seen on the phone, 14 Dec). `mobile_touch.cpp`'s `TouchUp` resets the right button and calls `LeaveWindow()` for every long-press path, so the cause wasn't found by reading. Reproduce on the phone (long press on a map tile for land info, and on a pending piece for the piece menu), then compare `_cursor.in_window` and `_input_pressed` before and after.
- **Brush's trail outline:** the design wants the stroke amber *with a white outline*. Part D tints it amber only. The outline would go through the handle pass, as the queue's outlines do (`DrawTileSelectionRect` with `_vd.adding_handles`).
- **Corner's tile outline:** the tile whose corners have knobs isn't outlined. A white outline, as above, would show which tile the knobs belong to at a glance.
- **Industries on slopes:** levelling is offered on "Site unsuitable" (round 11 part C), but whether the levelled site suits the industry can't be known before. If players find it wastes money, test the industry's other checks first (`CheckIfIndustryIsAllowed`, distance to other industries) by calling them directly.
- **Heights view tint during Shape's preview:** the heights colours are hidden while a Shape preview shows, because amber is also level 4's colour (part A). Asked in the round 12 report.

## Phone checks still to do (round 11, open since 17 Dec)

The phone link dropped every one or two minutes on 17 Dec. These need the phone; the headless game can't show them. Use a separate game (Sandbox, Mountains), keep the user's save untouched, and use screenshots only if no other app's window is visible.

- [x] **The 40bpp-anim fix** (legend clean on the phone, 18 Dec; Glass over animated water not yet looked at): the heights legend stays clean while the levels on screen change, and Glass panels over animated water show no old pixels (round 11 part I).
- [ ] **Glass and Night screenshots** of the round 11 list (handoff 22 §4) from the phone. The headless set went to the designer instead.
- [x] **`mobile_shape_bench 10`** (0.2–0.27 ms, 18 Dec) and **`mobile_frosted_stats`** (round 11 part J). Was: on hilly land, and **`mobile_frosted_stats`** while panning in Glass. The console didn't open over adb with `input keyevent 68` (the grave key): try the Menu's console entry, or `input text "\`"`.
- [ ] **HQ and a funded industry on a slope:** the levelling offer, preview and build.
- [ ] **The station list's cargo line** with cargo waiting.
- [ ] **Two-finger pan during Brush.**
- [ ] **The long-press cursor bug** (above, "Round 11 leftovers").
- [ ] **"Along ↘"** draws as an arrow, not a tick (fixed headless, part I).
