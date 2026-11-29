# Round 7: device pass, skin corrections, review fixes

Design input: `handoffs/14-design-to-impl-round7.md` (reply to the round 6 report, `handoffs/13-impl-to-design-round7.md`).
Its ranked scope: (1) the device pass, (2) review fixes §1.1–§1.7, (3) skinned scrollbars / clear button / ✕ sprite / map text shadow,
(4) token changes and "Glass (preview)", (5) one Glass darkening level, (6) tap the face for the face editor, (7) backlog items.

## Progress

| # | Item | State |
|---|---|---|
| 1 | Device pass (round 6 §3) | In progress: 7 bugs found and fixed (part A); the finger checks wait for the user |
| 2 | Review fixes §1.1–§1.7 | Built (part B) |
| 3–8 | Design items | Not started |

---

## Part A: the device pass (29 Nov, on the phone)

Phone: Poco X7 Pro, adb over Tailscale (`<phone-tailscale-ip>:35063`). APKs built with `os/android/build.sh` and installed with push + `pm install -r`.

### Steps and findings

1. **Main menu, New game, first-run tip, finances (first year), company window, ⋯ menu:** as built.
2. **The startup warning covered the New game title row.** With an incomplete base set, the red "missing 143 sprites" banner sits at the top of the screen. A sheet opened from the menu (New game, Load, Settings) slides under it, so Back and Start game are hidden until the banner is dismissed.
   - Fix: `SelectGameWindow::OnClick` (`src/intro_gui.cpp`) closes the banner (`WindowClass::MobileError`) on any tap in the mobile menu. The warning has been seen by then, and it belongs to the menu screen.
   - The menu then moves up into the freed space at its next relocation.
3. **Typing in the rename dialog reached the hotkeys.** A tap on the dialog's title, followed by typing, renamed nothing. Instead the R key opened the rail toolbar.
   - Cause: the mobile query window's title is a `WWT_EMPTY` widget, not `WWT_CAPTION`. `DispatchLeftClickEvent` (`src/window.cpp`) moves the focus to any clicked widget that isn't a caption, so the edit box lost focus. The Android keyboard stayed open, and its keys went to the global hotkeys.
   - Fix: in the mobile layout, a tap on a non-interactive widget (`WWT_EMPTY`, `WWT_PANEL`, `WWT_TEXT`, `WWT_LABEL`, `WWT_FRAME`) leaves a focused edit box focused. Desktop is unchanged (`IsMobileLayout()`).
   - Verified on the phone: tap on the title, then type, and the text arrives.
4. **The row arrow drew as "!" in Flat.** The game's symbols (arrows, vehicle icons) are private-use characters, U+E200–U+E2FF (`SCC_SPRITE_START` is 0xE200, not 0xE000).
   - Inter defines its own glyphs across most of U+E000–U+E2DC, so FreeType found an Inter glyph and never fell back.
   - Fix, part 1: when a skin font is loaded, `FontCache::LoadFontCaches` (`src/fontcache.cpp`) first registers OpenTTD's own TrueType font (`GetDefaultTruetypeFontFile`), then the skin's font on top of it, with `symbols_from_parent` set.
   - Fix, part 2: `FreeTypeFontCache::MapCharToGlyph` sends symbol characters to the font below. Its glyph is tagged `PARENT_GLYPH` (1 << 29, like `SPRITE_GLYPH`), and `TrueTypeFontCache::GetGlyph`/`GetGlyphWidth` forward tagged glyphs to the parent.
   - Fix, part 3: both layouters (`gfx_layout_fallback.cpp`, `gfx_layout_icu.cpp`) place a parent glyph on the same baseline (`FontCache::GetParentGlyphOffset`).
   - **Why not the sprite font?** The first attempt sent the symbols to the sprite font. That lost the left arrow (Back buttons empty in Flat and Glass): the base set the APK ships is incomplete, and sprites 126–128 (the left arrow among them) are 2×2 placeholders.
   - Classic doesn't use the sprite font either. The mobile layout draws with OpenTTD's bundled TrueType font, which has the symbols at U+E2xx.
5. **Android's navigation buttons were white on Flat's white bar.** The game draws under the transparent navigation bar.
   - Fix: `applySystemBars(show, light)` in `OpenTTDActivity.java` sets `APPEARANCE_LIGHT_NAVIGATION_BARS` (`SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR` before API 30) for a light skin.
   - `IsMobileSkinLight()` (`mobile_skin.cpp`) decides it from the brightness of `panel_bg`. `ApplyMobileSkin` re-applies the bars, and the JNI bridge passes the flag (`AndroidApplySystemBars(bool, bool)`).
   - Verified on the phone: dark icons on Flat.
6. **A mouse pointer was drawn on the touch screen.** It appeared at (0,0) after launch, and at the tap point when the keyboard opened. `CreateMainSurface` set `_cursor.in_window` for full screen, and Android sends `SDL_EVENT_WINDOW_MOUSE_ENTER` on focus changes, even without a mouse.
   - Fix (`src/video/sdl3_v.cpp`, Android only): neither sets `in_window`. A real mouse's motion (`which != SDL_TOUCH_MOUSEID`) does.
7. **Skins switch live on the phone** (Settings › Phone › Interface style): Slate, Flat and Glass all redraw at once. Seen on the phone:
   - Glass: the status pill is wider (Manrope), so it reaches the camera cutout and drops below it, lower than the minimap button. This is the round 4 cutout rule, but it looks uneven.
   - Glass: stale pixels show through translucent panels after some redraws (a darker patch where the pill was, a faint menu version line under the navigation bar, ghost text in a list row headless). The darkening is drawn over whatever the screen held. Glass is reworked in round 7 §2.3 anyway; noted in `backlog.md`.

8. **Flat and Glass started in OpenTTD's pixel font when the game opened straight into play** (resuming `background.sav` on Android, or `-g`).
   - `openttd.cpp` loads the fonts after the *early* config load (`LoadFromConfig(true)`), which doesn't include `gui.mobile_layout` or `gui.mobile_skin`. The full config is read later, in `AfterNewGRFScan::OnNewGRFsScanned`.
   - Starting at the main menu reloaded the fonts by chance (`LoadIntroGame` → `CheckForMissingGlyphs`); a direct start never did.
   - Fix: right after the full config load, `ApplyMobileSkin()` runs when the skin brings a font.
   - Verified headless (`-g` with `mobile_skin = 2` in the config) and on the phone (resume into the game: Inter).
9. **The pointer at (0,0) after launch** also came from `openttd.cpp`, which sets `_cursor.in_window = true` before the video driver starts. That line is now skipped on Android too (see 6).
10. **Settings search:** works once the box is tapped. Observation, not fixed: after Escape unfocused the box, the Android keyboard stayed open and typed text went nowhere. This is the same family as 3: the soft keyboard and the game's focus can drift apart. Watch for it in the finger session.
11. **Check 6 (numeric keyboard) not run:** in a running game, the number settings are locked ("Can only be changed before the game starts"), and the save has no vehicle for a timetable. Run it in the finger session (timetable of a train).
12. **Phone checks done so far:** 7 (dialogs above the keyboard, typing); 13 in part (Slate, Flat and Glass switch live; Flat checked again after the fixes). Still to do, with the user's hands: 1–5 and 8–12 (pinch, long-press, order drag, two-finger drag, auto-scroll, rotation, gesture-navigation Build), plus photos of each skin in the 5 scenes and the "too small" list.

### Tips

- **The app runs immersive** (status bar hidden) once a game or menu is up, so the game draws from y = 0. Cropping 110 px from the top (for privacy) hid the status pill, and I first took it for a bug.
  - `scratchpad/phone/shot.sh` now takes `FULL=1` for an uncropped capture while the app is immersive.
  - When the keyboard is open, the status bar comes back; crop then.
- `dumpsys window windows` lists **other apps' task snapshots**. Don't run it unfiltered on the user's phone; grep for the package first (privacy rule).
- `dumpsys power | grep mWakefulness`: `Dozing` means the screen is off. Screenshots are then black, and the activity logs `onStop`.
- **Debug prints in a headless run are lost when the game is killed.** `stop_headless.sh` may end with `kill -9`, and the log stays empty. For prints, start the binary under `timeout N` so it exits cleanly. Use `Debug(Facility::Misc, Severity::Critical, ...)`: `fprintf` is blocked by `safeguards.h`.
- The symbol code points are U+E2xx: `{LEFT_ARROW}` is U+E29D (UTF-8 `ee 8a 9d`). Labels are wrapped in push/pop colour codes (U+E054/U+E055).
- Headless games started with plain `timeout N` sometimes ignore SIGTERM and hang. Use `timeout -k 3 N`.
- To test a skin from start-up, put it in the private config: `[gui]` `mobile_skin = 2`, plus `-g -G 12345` for a direct start.

---

## Part B: review fixes (§1.1–§1.7)

1. **One Cancel in the review pattern (§1.1).** `WantToolCancel` (`mobile_gui.cpp`) decides when the floating red "✕ Cancel" shows.
   - It is now off while any construction toolbar is open: rail, road, and the generic toolbars for landscape, water and air. Their bar's ✕ is the only Cancel, and that also covers the station, dock and airport pickers placing for them.
   - It is also off for the company window (the headquarters review has its own bar).
   - It still shows for tools started outside a toolbar that has no bar of its own, such as "Go to" in orders.
2. **Timetable chips (§1.2).** `MobileTrainWindow` (`mobile_vehicle_gui.cpp`):
   - Rows are `MOBILE_TIMETABLE_ROW` (72) tall: the stop's name (h 24), then two inset chips (h 40, `MOBILE_TIMETABLE_CHIP`) side by side, 8 apart.
   - Chip text: "Travel 12 days" / "Wait –" ("–" is not set), with the pencil sprite `SPR_RENAME` at the end. None of the bundled fonts has ✎ (U+270E). The pencil is an OpenTTD extra sprite, so it's left out when `SpriteExists` says the base set lacks it.
   - A tap on the left or right half still picks travel or wait (`OnClick`, `WID_MTR_TIMETABLE`).
   - Screenshot: `screenshots/round7/L11-timetable-chips.png`.
3. **Empty story book (§1.3).** `story_gui.cpp`:
   - The mobile layout wraps the ‹ ▾ › row in a new selection, `WID_SB_MOBILE_NAV_SEL`, hidden (`SZSP_HORIZONTAL`) while there are no pages. It is set in the constructor and in `OnInvalidateData`.
   - The page panel shows "No story pages yet. Game scripts add pages here." centred, in the secondary colour.
   - Screenshot: `L14-story-empty.png`.
   - **Gotcha:** widget enum comments are parsed by the script API generator. My first comment (with "‹ page ›" and a comma) broke `script_window.hpp`. Keep widget comments plain ASCII, without commas.
4. **Headings (§1.4).** Headings are now in the secondary text colour (`TextColour::Grey`, which the skins map to `text.secondary`), values in the primary colour, and "Nothing" in the secondary colour:
   - Company window: "Vehicles" and the new `STR_MOBILE_COMPANY_VEHICLES_NONE`.
   - Infrastructure: section headers (forced Grey, overriding the strings' own `{GOLD}`).
   - The Accepts/Supplies lines of every mobile station picker (`DrawStationCoverageAreaText`, `station_gui.cpp`, guarded by `IsMobileLayout()`): new strings `STR_MOBILE_STATION_ACCEPTS`/`_SUPPLIES` and their `_NOTHING` forms.
   - **Gotcha:** the string colour code is `{GRAY}`, not `{GREY}` (strgen fails on every language file).
5. **Infrastructure costs (§1.5).** The mobile list already shows "count · £x/year" per row and a "Total maintenance" row, but only when the game's *infrastructure maintenance* setting is on. It is off by default, and the designer's screenshot was such a game.
   - With it off, the list now ends with "No maintenance costs in this game" (a new `Note` row type), so the missing costs are explained.
6. **Newspaper body (§1.6).** News strings carry their own font-size codes (`{BIG_FONT}`, `{TINY_FONT}`), which survive `GetDecodedString`.
   - `MobileNewspaperWindow::SplitText` now drops `SCC_FIRST_FONT`…`SCC_LAST_FONT`, so the headline is large and the body is the normal font.
   - In Classic the normal font is OpenTTD Sans Bold. A regular weight exists only in the skins' fonts (Inter, Manrope).
7. **Exit is not a primary action (§1.7).** Exit in the rail, road and generic toolbars is now grey (`Colours::Grey`, black text). Skins draw it with `button.bg`.

### Verified (headless)

- §1.1: headquarters review in portrait shows only the bar's ✕ (`screenshots/round7/P04-hq-single-cancel.png`).
- §1.2: timetable chips (`L11-timetable-chips.png`, the `b11test.sav` save with a train).
- §1.3: empty story book (`L14-story-empty.png`).
- §1.5: infrastructure without maintenance shows the note (`P18-infrastructure-no-maintenance.png`).
- §1.7: Exit grey in the portrait rail toolbar.
- The secondary-colour headings are drawn without the drop shadow (`ExtendedTextColourFlag::NoShade`). In Classic the grey shadow made them muddy.
- **For the designer:** Classic's `TextColour::Grey` is low-contrast on the grey panels. Classic has no `text.secondary` token, so this is the classic disabled grey.
