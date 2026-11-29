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
- **Per-group autoreplace and group extras** (round 5 §12): the mobile Replace vehicles sheet sets replacements for `ALL_GROUP` only; `Commands::SetAutoreplace` takes a group, so a group picker at the top of the sheet would do it. The group manager lacks colours, sub-groups and "add shared vehicles" (`Commands::SetGroupLivery`, `AlterGroupMode::SetParent`, `Commands::AddSharedVehiclesToGroup`).
- **Timetable: travel times and start date** (round 5 §12): the mobile Timetable tab sets wait times only; travel times (`MTF_TRAVEL_TIME`), clearing, and the start date are in the desktop timetable window behind "More timetable options ›".
- **Company window leftovers** (round 5 §13.1): the face is drawn at desktop size (no 64-tall row); the face editor and infrastructure are desktop windows; while placing the headquarters the highlight follows the pointer rather than staying on the pending 2×2 (keep `_thd` on the pending tile, as the review flow's `ShowFrozen()` does).
- **Range chips for the town and industry graphs** (round 6 §4.7): the mobile layout draws all ranges (produced, transported, delivered, waiting); a second row of chips toggling `excluded_range` would let players hide some, and the scale (months/quarters/years) has no control either.
- **Online content leftovers** (round 5 §14.1): the download progress window is the desktop one (restyle: bar, "x of y MB", Cancel 40 tall); details are a panel under the list, not an inline expansion; the state icons are the small desktop sprites.
- **Text input leftovers** (round 5 §14.3): preselect the text so typing replaces it (needs a selection in `Textbuf`); a verb per query ("Rename", "Save") instead of OK; move the box above the keyboard instead of to the top (needs the keyboard height from SDL: `SDL_GetTextInputArea`/screen keyboard events).
- **Multiplayer leftovers** (round 5 §15.3): a ping per server (needs the coordinator's data), team and private chat, the start-server window in a mobile layout, and for company owners, adding a player to the allow list from the mobile layout (the desktop client list has it).
- **First-run tips resume** (round 5 §15.2): remember the tip reached, so leaving mid-way doesn't restart them.
- **Estimates don't check money**: an industry (and probably any) estimate in test mode succeeds when the company can't afford it; only the real build fails with "not enough cash". Compare the estimate's cost with `Company::money` (plus the loan headroom) before offering Fund/Build.
- **Skins: scrollbars and edit box clear button** (round 6, item 8): they keep the classic colours (`DrawVerticalScrollbar()`, `DrawHorizontalScrollbar()` and `QueryString::DrawEditBox()` fill with the widget colour's gradient directly). Give them a hook like `MobileSkinDrawFrame()`.
- **Skins and map labels** (round 6, item 8): the skin's TrueType font also draws town and station names on the map (they use the normal font). Viewport signs would need their own font size to keep the sprite font.
- **Skins: exact colours and bar transparency** (round 6, items 7-9): skin colours are the nearest palette colours (Slate's panels, Glass's green differ from the tokens); a 32 bpp fill path for skin frames would give the exact RGB and real alpha. Glass button-only bars should be 72 % (the frame hook needs to know the window: e.g. a flag set by the dock and toolbars while they draw).
- **Depot entrance arrow** is the white one-way road arrow; `PALETTE_TO_YELLOW` doesn't recolour it. A real yellow arrow needs a sprite.

## Glass: stale pixels under translucent panels (found in the round 7 device pass) — FIXED in round 7 part C (the map is drawn under translucent windows)

Glass darkens whatever the screen buffer holds under a panel (`MobileSkinDrawFrame`, repeated `PALETTE_TO_TRANSPARENT` passes). Where the map doesn't redraw first, old pixels show through. Seen on the phone: a darker rectangle where the status pill was before a sheet covered it, and the main menu's version line under the navigation bar after Continue (gone at the next full redraw). Headless: ghost text of another row in the Online content list. A fix probably needs the area under a translucent frame redrawn (the viewport, or a solid fill under the window's own bounds) before the darkening. Look at it together with round 7 §2.3 (single 65 % level).
