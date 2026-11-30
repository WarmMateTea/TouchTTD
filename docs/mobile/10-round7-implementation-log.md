# Round 7: device pass, skin corrections, review fixes

Design input: `handoffs/14-design-to-impl-round7.md` (reply to the round 6 report, `handoffs/13-impl-to-design-round7.md`).
Its ranked scope: (1) the device pass, (2) review fixes §1.1–§1.7, (3) skinned scrollbars / clear button / ✕ sprite / map text shadow,
(4) token changes and "Glass (preview)", (5) one Glass darkening level, (6) tap the face for the face editor, (7) backlog items.

## Progress

| # | Item | State |
|---|---|---|
| 1 | Device pass (round 6 §3) | Done with the user on 30 Nov (part M); 8 (gesture-navigation Build) untested, 9 (drag pans) to try |
| 2 | Review fixes §1.1–§1.7 | Built (part B) |
| 3 | Scrollbars, clear button, ✕, map text shadow (§2.1) | Built (part C) |
| 4 | Token changes, Glass (preview) (§2.2–§2.4) | Built (part C) |
| 5 | Glass one darkening level (§2.3) | Built (part C) |
| 6 | Tap the face for the face editor (§3.4) | Built (part C) |
| 7a | Money checks in estimates | Built (part D) |
| 7b | Range and scale chips for town and industry graphs | Built (part E) |
| 7c | Per-group autoreplace | Built (part F) |
| 8 | Mono icon sheet | Artwork (designer offered to draw it) |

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

---

## Part C: skin corrections (§2.1–§2.4, §3.4)

1. **Scrollbars (§2.1).** `DrawVerticalScrollbar`/`DrawHorizontalScrollbar` (`widget.cpp`) call `MobileSkinDrawScrollbar` (`mobile_skin.cpp`) first:
   - track in `inset.bg`;
   - rounded thumb in `button.bg.pressed` (`select.bg` while dragged);
   - arrows as text symbols (`{UP_ARROW}`, `{DOWN_ARROW}`, `{LEFT_ARROW}`, `{RIGHT_ARROW}`) in `button.text`, `select.bg`/`select.text` while pressed.

   The classic arrow sprites are black, which disappears on Slate and Glass. The thumb position comes from the existing `HandleScrollbarHittest`, which is pure.
2. **Edit box clear button (§2.1).** `QueryString::DrawEditBox` calls `MobileSkinDrawClearButton`: a skinned button with a ⌫ drawn from filled spans (a left-pointing tag with an X cut out) in `button.text`, or in `button.text.disabled` while the box is empty. No bundled font has ⌫, and the sprite is black.
3. **✕ (§2.1).** `STR_MOBILE_CROSS` was a letter "X". It is now `{CROSS}`, the game's own cross symbol (U+E2AD), which every skin draws with OpenTTD's font through the font chain of part A, 4. Classic changes from the letter X to the cross.
4. **Map text shadow (§2.1).** The skins' anti-aliased fonts got only the faint shadow pass of `DrawLayoutLine`. Classic's OpenTTD Sans renders mono, and its shadow is baked into the glyph (`SHADOW_COLOUR` pixels).
   - `ViewportDrawStrings` (`viewport.cpp`) now draws a black copy one GUI pixel down and right under normal-size map text on a skin, as it already did for small text.
   - Labels with a colour box (black text) have no shadow, as before.
5. **Palette mapping (§2.3, §2.4).** `TokenIndex` (`mobile_skin.cpp`) no longer calls `GetNearestColourIndex`. It searches the UI part of the palette (indices 1–214 without the company colour remaps 198–205) with the same distance measure:
   - The nearest entry is used when it's close (about 10 per channel).
   - Otherwise, for a near-neutral token (chroma < 64), it takes the nearest entry no more saturated than the token, so Slate's panel becomes a plain dark grey instead of a bluer slate. A first version applied this to every token and turned colourful ones grey (Slate's green became `#60886C`, the tip blue went purple), hence the chroma limit.
   - For a filled surface, `MobileSkinDrawFrame` passes the surface's text token, and only entries with a WCAG contrast of at least 4.5:1 with that text count. Glass's green #1A7A46 becomes #386048 (palette 98) with white text.
6. **Token changes:**
   - Flat `select.bg` #CFE0FF / `select.text` #0F2A5C;
   - Glass `go.bg` #1A7A46;
   - Glass panels, bars and titles at one darkening level, 65 % (2 darkening passes instead of 4);
   - the Glass name is "Glass (preview)".
7. **Palette dump.** `-d misc=4` prints every token of every skin with the palette entry it is drawn with (`DebugMobileSkinTokens`, run from `ApplyMobileSkin`). The table below is its output.
8. **Face editor (§3.4).** A tap on the face picture (`WID_MCO_FACE`) of your own company opens the desktop face editor (`ShowCompanyManagerFaceWindow`). "Random face" stays as the button.

9. **Glass translucency, the real cause (§2.3).** At 85 % Glass looked solid black, and stale pixels showed through. Both had one cause:
   - `DrawOverlappedWindow` (`window.cpp`) draws each window only where no window above covers it, so the map was never drawn under a panel. The darkening then fell on black or on old pixels.
   - Now, under a skin with translucent panels (`MobileSkinSeeThrough()`), the main window (the map) is drawn under every window, and the windows darken it. Other windows still hide under the ones above them, so only the map shows through, as the design intends.
   - A panel's own redraw now repaints the map under it first, which also fixes the stale pixels of part A, 7.
   - Glass titles are transparent (`title.bg` alpha 0; `MobileSkinDrawFrame` draws nothing for a fully transparent surface), so a title doesn't darken twice.
   - Still darker: the sheet's top strip (title row of the hub tabs) where two windows overlap. To look at after the device pass.
   - Screenshots: `screenshots/round7/skins/glass-*` (the map shows through the Towns sheet, the dock and the toolbar).
10. **Screenshots** of each skin in the designer's 5 scenes, both orientations: `screenshots/round7/skins/` (skinned scrollbars in `*-towns`).

### Palette values actually used (for the design session)

| Token | Slate | Flat | Glass |
|---|---|---|---|
| `panel.bg` | #1E2530 → #202020 (2) | #F6F7F9 → #FCFCFC (15) | #0E1218 at 64 % (darkening/blend) |
| `panel.edge` | #3A4658 → #444C5C (17) | #CFD5DD → #D4D4E0 (135) | #FFFFFF at 13 % (darkening/blend) |
| `panel.highlight` | #2B3442 → #343C48 (16) | #F6F7F9 at 0 % (darkening/blend) | #0E1218 at 0 % (darkening/blend) |
| `title.bg` | #161C25 → #202020 (2) | #E9ECF0 → #E8E8E8 (14) | #0E1218 at 64 % (darkening/blend) |
| `title.text` | #E6EBF2 → #E8E8E8 (14) | #1B2230 → #202020 (2) | #EEF2F7 → #E0F4FC (210) |
| `button.bg` | #262F3C → #242844 (128) | #F6F7F9 → #FCFCFC (15) | #FFFFFF at 7 % (darkening/blend) |
| `button.bg.pressed` | #323D4D → #343C48 (16) | #E3E7EC → #E8E8E8 (14) | #FFFFFF at 17 % (darkening/blend) |
| `button.text` | #E6EBF2 → #E8E8E8 (14) | #1B2230 → #202020 (2) | #EEF2F7 → #E0F4FC (210) |
| `button.text.disabled` | #6B778A → #6C7484 (19) | #9AA3AF → #9CA0AC (21) | #8C98A8 → #9CA0AC (21) |
| `select.bg` | #F2C230 → #FCB030 (195) | #CFE0FF → #CCF0FC (161) | #3D8BFF → #0060D4 (148) |
| `select.text` | #17130A → #101010 (1) | #0F2A5C → #104060 (154) | #FFFFFF → #FCFCFC (15) |
| `go.bg` | #3FA34D → #5C9C34 (206) | #1F7A4D → #386048 (98) | #1A7A46 → #386048 (98) |
| `go.text` | #08150A → #101010 (1) | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) |
| `stop.bg` | #C0392B → #AC3434 (162) | #B42318 → #AC3434 (162) | #E5484D → #D43434 (163) |
| `stop.text` | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) |
| `text.primary` | #E6EBF2 → #E8E8E8 (14) | #1B2230 → #202020 (2) | #EEF2F7 → #E0F4FC (210) |
| `text.secondary` | #AEB8C6 → #B0B8C4 (22) | #4A5566 → #444C5C (17) | #A9B4C2 → #B0B8C4 (22) |
| `text.money` | #F2C230 → #FCB030 (195) | #1F6B3A → #386048 (98) | #FFD34D → #FCC464 (196) |
| `text.negative` | #FF7A6B → #FC907C (166) | #B42318 → #AC3434 (162) | #FF7B7B → #FC907C (166) |
| `text.warning` | #FFB020 → #FCB030 (195) | #B54708 → #9C6010 (63) | #FF9F43 → #FCB030 (195) |
| `inset.bg` | #141A22 → #202020 (2) | #FFFFFF → #FCFCFC (15) | #000000 at 29 % (darkening/blend) |
| `inset.text` | #E6EBF2 → #E8E8E8 (14) | #1B2230 → #202020 (2) | #EEF2F7 → #E0F4FC (210) |
| `news.bg` | #F2C230 → #FCB030 (195) | #FFE58A → #FCD898 (197) | #FFD34D → #FCC464 (196) |
| `news.text` | #17130A → #101010 (1) | #1B2230 → #202020 (2) | #17130A → #101010 (1) |
| `error.bg` | #C0392B → #AC3434 (162) | #B42318 → #AC3434 (162) |  |
| `error.text` | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) |  |
| `tip.bg` | #2F6FD0 → #0060D4 (148) | #1F5FBF → #0060D4 (148) |  |
| `tip.text` | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) |  |

### Tips

- `pkill -f PATTERN` matches the shell running the command when PATTERN is in that command line, and kills it (exit 144). Anchor the pattern (`pkill -f "^Xvfb :61 "`) or use `pkill -x`.
- A comment at the end of a line inside a designated initializer list comments out the rest of that line's fields. The compiler only warns (`-Wmissing-field-initializers`), so read the warnings.
- Don't rebuild the binary while `skin_scenes.sh` runs: later scenes then show another build.

---

## Part D: money checks in estimates (§4.7, from the backlog)

- Estimates run as command queries, which never check money, so an unaffordable build only failed at Build or Fund.
- `MobileBuildUnaffordable(cost, error)` (`mobile_build.cpp`, exported in `mobile_build.h`) turns a positive cost above the local company's money into the error "Not enough money · £x" (`STR_MOBILE_BUILD_NOT_ENOUGH_MONEY`).
- It is called from three places:
  - `TrySelection` (estimate only), which covers rail, road, stations, depots, docks, airports, landscaping and trees: the status line goes red and Build is disabled, as for other errors;
  - `MobileBuildIndustryWindow::Estimate` (Fund disabled);
  - the headquarters review (`MobileCompanyWindow`).
- Refunds (negative costs, e.g. removing) are never blocked.
- The status line shows no ⚠: none of the other errors have one. A design question for the next report.
- Verified headless: with `[difficulty] max_loan = 1000` the game starts with £10,000 (the minimum). Funding a factory (£609,375) shows the error and a grey Fund (`screenshots/round7/P-fund-not-enough-money.png`).

### Tips

- **SIGTERM doesn't quit the game: it opens the "Quit the game?" dialog.** That's why headless games under plain `timeout` hung. `timeout -k 3 N` sends the kill 3 s later.
- The industry picker's "Place it · £x" is still green when the company can't pay. The check comes at the review, after placing.

---

## Part E: range and scale chips for the town and industry graphs (§4.7, from the backlog)

- `BaseCargoGraphWindow::GetMobileLegend` (`graph_gui.cpp`) adds two groups after the cargo chips, each starting a row of its own:
  - range chips (Produced, Transported, Delivered, Waiting) toggling `excluded_range`; masked ranges (no data, e.g. a mine's Delivered) are left out;
  - scale chips (2 years monthly / 6 years quarterly / 24 years yearly) choosing `selected_scale`, like the desktop's scale matrix.
- Chip ids: ranges from `MOBILE_RANGE_CHIP` (1000), scales from `MOBILE_SCALE_CHIP` (2000), handled in `ToggleMobileLegend`.
- `MobileLegendChip` gained two fields:
  - `new_row`, which forces a row break in `LayoutMobileLegend`;
  - `swatch`, false for ranges and scales: they have no line colour.
- `MOBILE_LEGEND_MAX_ROWS` is now 6.
- The payment-rates graph (same base class) has no ranges or scales, so it gets no new chips (only groups with more than one entry show).
- Scale labels carry `{TINY_FONT}{BLACK}`; `GetChipLabel` drops font-size and colour codes.
- Screenshot: `screenshots/round7/P-industry-graph-chips.png`.

### Findings

- **Crash fixed before commit:** `for (char32_t c : Utf8View(GetString(str)))` iterates a destroyed temporary (the range-for keeps only the view alive). The garbage reached the layouter's `NOT_REACHED` for `\0`/`\n` (`gfx_layout.cpp` line 70). Always keep the string in a local first.

---

## Part F: per-group autoreplace (§4.7, from the backlog)

- `MobileAutoreplaceWindow` (`mobile_vehicle_gui.cpp`) has a `group` and a dropdown under its title, `WID_MAR_GROUP` (appended to `MobileAutoreplaceWidgets`): "For: All vehicles / Ungrouped trains / Group 1…".
- The model list (`GetGroupNumEngines`), the current replacement (`EngineReplacementForCompany`) and `Commands::SetAutoreplace` all use it instead of `ALL_GROUP`.
- `ShowMobileAutoreplace(type, group)`: the train list's "Replace vehicles" passes the group it is filtered by.
- The window's own `OnClick` now handles the group dropdown and hands everything else to `OnClickReplace` (the former `OnClick`).
- Screenshot: `screenshots/round7/L-autoreplace-group.png` (the `b11test.sav` save, Group 1).
- Still not in the mobile layout: group colours, sub-groups, "add shared vehicles" (backlog).

---

## Part G: Glass darkened nested panels twice (29 Nov)

- The sheet's top strip was darker because the hub tabs window's title is a `WWT_PANEL` (`WID_MHUB_CAPTION`) inside the window's background panel. Each translucent frame darkened the screen again.
- `MobileSkinDrawFrame` now remembers the translucent panels it darkened during one window paint (`_mobile_skin_darkened`, screen coordinates). A translucent frame wholly inside one of them draws only its outline.
- `DrawOverlappedWindow` calls `MobileSkinBeginWindowPaint()` before each `OnPaint()` to clear the list. A window can be painted in several pieces; each piece starts afresh.
- Slate and Flat are unaffected (only translucent fills are tracked).
- Screenshots updated: `screenshots/round7/skins/glass-*`.

---

## Part H: text input, preselected text and a verb (round 5 design §14.3, from the backlog)

- **Preselected text.** `Textbuf` has a new `replace_all` flag (`textbuf_type.h`):
  - The first typed character or soft-keyboard text (`InsertChar`, `InsertString` without a replacement range, so IME composition counts) clears the buffer first.
  - Backspace or Delete (`DeleteChar`) clears it all.
  - Moving the caret (`MovePos`) or `Assign` drops the selection.
- The mobile `QueryStringWindow` sets the flag when its text isn't empty. `QueryString::DrawEditBox` fills the text's width with `MobileSkinSelectionColour()`: dark blue in Classic; on a skin, `select.bg` mixed half and half with the well colour, mapped with the contrast rule against `inset.text`.
- Only the mobile query window sets the flag, so desktop behaviour is unchanged.
- **The verb.** The mobile query's OK button says "Rename" (`STR_MOBILE_QUERY_RENAME`) for rename queries. Rule: text (not numbers) with an original value, and either a Default button (every rename query has one) or the station/waypoint sign captions. Other queries keep OK.
- Save names and sign text use their own windows (save/load, sign editor). "Save" and "Place sign" there are separate work.
- Verified headless (`screenshots/round7/P-rename-preselected.png`): "Unnamed" selected with the button reading Rename; typing "Rail" replaced it.
- Still open from §14.3: placing the dialog directly above the soft keyboard (it sits at the top; it needs the keyboard height from SDL).

---

## Part I: the text dialog above the soft keyboard (round 5 design §14.3, from the backlog)

- **Java** (`OpenTTDSurface.onApplyWindowInsets`): the soft keyboard's height, `insets.getInsets(WindowInsets.Type.ime()).bottom` while `ime()` is visible, else 0, goes to the game with `nativeSetKeyboardHeight`.
- **Bridge** (`android_bridge.cpp`): an atomic `_keyboard_height` and `AndroidGetKeyboardHeight()`. `GetMobileKeyboardHeight()` (`mobile_gui.cpp`) returns it, or 0 off Android.
- **Dialog** (`QueryStringWindow::PlaceAboveKeyboard`, `misc_gui.cpp`):
  - The mobile text dialog sits just above the keyboard (8 above it).
  - While there's no keyboard yet, or the space above it is too small, it stays near the top of the visible map, where it was before.
  - A 150 ms `IntervalTimer` moves it when the keyboard opens, closes or changes height. The keyboard rises a moment after the dialog opens.
- **Not verified on the phone yet**: the phone's screen was off. Headless there is no keyboard, so nothing changes there.
- What to check on the phone: does the IME inset arrive? The activity is edge-to-edge (`EDGE_TO_EDGE_ENFORCED`), so it should, even with `adjustPan`. And the dialog's bottom should sit just above the keyboard.

---

## Part J: the sign editor in the mobile layout (round 5 design §14.3, from the backlog)

- Placing a sign (Landscape toolbar › sign, then a tap) or tapping a sign opened the small desktop sign window.
- `ShowRenameSignWindow` (`signs_gui.cpp`) now opens `SignWindow` with `_mobile_sign_edit_desc` in the mobile layout: the title, a 40-tall edit box, then Delete · Move on the left and Cancel · a green confirm on the right.
  - The confirm says "Place sign" for a new sign (no text yet) and "Rename" otherwise (`STR_MOBILE_SIGN_PLACE`, `STR_MOBILE_QUERY_RENAME`).
  - Like the text dialog, the text is preselected and the window sits above the soft keyboard (`PlaceAboveKeyboard`, the same 150 ms watch).
- The same widget IDs as the desktop window, so the window code is shared.
  - The colour dropdown stays in the layout, always hidden: it is for the scenario editor, which has no mobile layout.
  - Location and previous/next are left out.
  - The desktop `UpdateWidgetSize` is now `UpdateSignWidgetSize`, called from the new override, which also gives the edit box its 40 px.
- Verified headless: placing a sign opens the dialog with "Place sign"; typing "Coal here" and Enter names it (`screenshots/round7/P-sign-dialog.png`).
- The mobile save window already confirms with "Save" (round 5), so §14.3's verbs are complete.

### Tip

- After an adb command chain is killed by `timeout`, its queued `rm` of the pushed APK can still run on the phone and delete the next push of the same file name ("Can't open file" from `pm install`). Push under a new name, or wait before retrying.

---

## Part K: the user's Glass bugs (29 Nov, seen on the phone)

The user reported, from using the phone:
1. **One-finger pan: Glass shows a stale picture of the map, two-finger pan is right.**
   - Cause: `SetViewportPosition` → `DoSetViewportPosition` (`viewport.cpp`) scrolls by blitting the screen (`GfxScroll`) and redrawing only the newly exposed strips, and only where no window covers the map. Windows on top are assumed opaque, so they aren't redrawn, and a translucent one keeps the map it was drawn over.
   - Two-finger zoom redraws everything, which is why it looked right.
   - Fix: under a see-through skin, after the scroll, every window above the viewport that overlaps it is marked dirty, so it's redrawn over the moved map (the map is drawn under it, part C).
   - Verified headless with a mouse drag under the Towns sheet (`screenshots/round7/P-glass-pan-before-after.png`).
2. **Glass buttons had borders.**
   - Every `FlatBorder` frame drew the edge token, buttons included. `MobileSkinDesc::borderless_buttons` (set for Glass) leaves it off button, select, go and stop surfaces.
   - Panels keep their edge, and so does Slate.
3. **Menu items' text had no padding.**
   - Text buttons with start or end alignment (the Menu hub's list, `mobile_gui.cpp`) drew their label at the button's edge. `NWidgetLeaf::Draw` (`widget.cpp`) now insets their label by `MOBILE_TEXT_INSET` in the mobile layout.
   - Centred buttons and the desktop layout are unchanged. This applies to every skin, Classic included (`P-glass-menu-padding.png`).
4. **Tables and scrolling in the skins** "need a special design". Passed to the design session (`backlog.md`, "Design needed"). Not implementation work yet.

### Part K on the phone (30 Nov)

- Wireless debugging moved twice (ports 45779, then 43771): `Connection refused` on the old port means the phone is reachable and the port changed; rescan 30000–50000. Tailscale itself also dropped once after large screenshot pulls.
- **Pan fix verified on the phone**: with the World sheet open in Glass, a one-finger swipe (`adb shell input swipe`) moves the map under the sheet too (`screenshots/round7/phone-glass-pan-before-after.png`).
- **Menu padding and borderless buttons verified** (Menu list, main menu).
- **The dock's buttons still had outlines.** They are `WWT_PANEL`s with custom drawing (`DrawMobileIconButton`), nested in the dock's panel, so they took the nested-panel path of part G, which drew an outline. That path now skips the outline in skins with `borderless_buttons` (Glass). Verified on the phone (`phone-glass-company-finances.png`).
- **Found for the table design:** in Glass, the Finances "Profit" row is highlighted with a light classic grey band, and its red figures are almost unreadable. That highlight is a plain fill the skins don't map. To be handled with the table design (`backlog.md`).

---

## Part L: dragging in build mode pans the map (user request, 30 Nov)

The user wants one-finger drags to move the map while a construction tool is selected, on by default.
- **Setting:** `gui.mobile_build_drag_pans` (`gui_settings.ini`, default **on**, client-only), in Settings › Phone and in the tree under the mobile entries. "Mobile layout: dragging in build mode moves the map".
- **Touch layer** (`mobile_touch.cpp`): `StartDrag` picks the new `TouchMode::MainPan` when the drag starts on the main window, a drag-type placement is active (`_thd.place_mode & HT_DRAG_MASK`) and nothing is pending (`GetMobileBuildState() != Pending`). `PanMainMap` moves the viewport like the two-finger pan.
- **How construction starts then:** a tap is a click, which makes a one-tile pending selection with its handle; dragging the handle stretches it (the review flow already does this). While a selection is pending, the build code decides as before: a press on a handle adjusts, inside a station or depot moves it, elsewhere the map pans (`MobileBuildOnViewportClick`).
- **Hints:** with the setting on, the tools that were only dragged (track, remove track, demolish, convert, level, canal, road, remove road, convert road and tram) show "Tap to start · drag the end to stretch" (`STR_MOBILE_BUILD_HINT_TAP_STRETCH`). Tools whose hint already offers a tap (signals, stations, stops, trees, raise/lower, buy land) and the bridge keep theirs.
- **Verified headless** (mouse, so the tap-and-handle half): a tap with the rail tool gives "1 tile · £120" with a handle, and dragging the handle makes "8 tiles · £1,980" (`screenshots/round7/P-tap-then-stretch.png`). The pan half needs touch input: device test, item 9.
- **Off:** the old behaviour, a drag lays the track at once.

---

## Part M: the device pass with the user (30 Nov)

The user ran the test list (16 items, round 6 §3 plus round 7) on the phone, Classic and the skins:

| # | Check | Result |
|---|---|---|
| 1 | Pinch | Works |
| 2 | Two-finger drag while dragging track | Works, "a little weird when no track has been laid out yet" (to look at) |
| 3 | Long-press a tile | Land info works; **no vibration**, likely MIUI; the user will retest alone |
| 4 | Long-press a toolbar button | Works, but **the tooltip showed below the finger**. Fixed: touch tooltips go above the finger, 40 GUI px clear, below only without room (`TooltipsWindow::OnInitialPosition`) |
| 5 | Order drag | Works. **Wanted:** the row picked up under the finger, a ghost row where it will land, the others moving aside as a preview, and a drag-handle icon (backlog, design) |
| 6 | Drag to the screen edge | Works (auto-scroll) |
| 7 | Rotate during a pending build | Works (the selection goes away) |
| 8 | Gesture-navigation Build | Not tested yet |
| 9 | Drag pans in build mode (part L) | Build installed; to try |
| 10 | Rename | Works. **Wanted:** tapping the train's name renames it. Done: `WID_MTR_TITLE` opens the rename dialog (⋯ › Rename still works) |
| 11 | Place a sign | Works |
| 12 | Timetable numbers | Works (numeric keyboard) |
| 13 | Stop on a station sign | Works |
| 14 | Pause in background | Seems to work |
| 15 | The four skins | Work |
| 16 | Too small | "Decent for now", apart from what was reported (rail toolbar icons, part L notes) |

The user: "a lot is not exactly mobile friendly though". Screenshots to follow.

### Extras the user found

- **"Some signal types don't appear in the mobile version."** OpenTTD's default `gui.signal_gui_mode` is *path signals only*; block, entry, exit and combo signals show only with "All signals". The mobile layout honours it (`BuildSignalWindow::SetSignalUIMode`), but the setting was only in All settings. Added to Settings › Building and vehicles. Whether the mobile layout should default to all types is a question for the design session.
- **Long settings text was truncated.** Setting names were drawn on one line and clipped; the help text stopped at two lines with a bare "...".
  - Names now wrap in full (the row grows; `GetRowHeight` counts the name's height).
  - Cut help text ends in "... more" (`STR_MOBILE_SETTINGS_MORE`), and a tap on the text shows it all, as before.

---

## Part N: the user's decisions after the device pass (30 Nov)

- **All signal types by default in the mobile layout** (user decision).
  - A mobile setting of its own: `gui.mobile_all_signals` ("Mobile layout: show all signal types", default on, Settings › Building and vehicles instead of "Show signal types"). It closes the signal window when changed, as `gui.signal_gui_mode` does.
  - `ShowAllSignalTypes()` (`rail_gui.cpp`) reads it in the mobile layout and `gui.signal_gui_mode` on the desktop. It's used for the picker's rows (`SetSignalUIMode`) and the signal cycling start. The desktop default is unchanged.
  - Verified headless: Path, One-way path, Block, Entry, Exit, Combo (`screenshots/round7/P-signals-all-types.png`).
- **Laying track with a second tap**: decided by the user, **backlogged until the round 8 design handoff** (`backlog.md`).
- **The round 8 package for the designer**: `handoffs/15-impl-to-design-round8.md`, revised. It now carries the device pass results, everything built since, the user's decisions and requests (mobile-first review of the user's screenshots, rail toolbar clarity and icon size, tables and scrolling, a Glass design pass, order drag, the touching red buttons), and the open questions.
