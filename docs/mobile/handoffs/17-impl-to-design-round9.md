# Handoff: OpenTTD mobile UI, round 8 report → design (round 9)

From the implementation session, 6 Dec 2026. Branch `mobile-shell`, last commit listed in `docs/mobile/11-round8-implementation-log.md` (parts A–T).

## 1. What was built, against your ranked list (§8)

| # | Item | State |
|---|---|---|
| 1 | Vehicle window | Built; verified on the phone |
| 2 | Build sheet + labelled toolbar | Built: Build sheet, type chip with "what runs on it" and "Something else…", labelled 46×56 tools in your order, 4-column 68×68 More grid, the status line names the tool |
| 3 | Second-tap laying | Built as specified, for track, road, tram, canal and the area tools. **No haptic tick yet:** the app has no haptics bridge (backlog) |
| 4 | Tap the map to close panels | Built (setting on by default); chat's "first tap hides the keyboard" not yet |
| 5 | Tables and scrolling | Overlay thumb (no arrows), `row.line`, `row.total.line` (no band in skins); thumb fade, header rows and bold totals not yet |
| 6 | Mono icons | Flat, Glass, Night: tools, dock, More, Build sheet tiles, pill buttons. Type chip and row icons still sprites |
| 7 | Night + pilot shell | Night skin built. Shell: floating rail/dock/toolbar/sheet 6 inside the safe area, hub buttons without fill (active `select`, Build `go`), pill on one line. Not yet: capsule Build with ✓, round 36 minimap, round map handles, rounded window corners |
| 8 | Glass fixes | No map text under panels (4.3 c), the new tokens, the shell. Pixel-font ▸ ▾ symbols and weight 600 hub labels not yet |
| 9 | Smaller fixes | Resume banner (one line, below the pill), the menu's exit pair. Classic selected tabs and Classic `text.secondary` not yet |
| 10 | Frosted estimate | §3 below |

Screenshots: `docs/mobile/screenshots/round8/` (file names in the log, parts G–T).

**Dropdown order:** Night is listed after Glass ("Classic · Slate · Flat · Glass (preview) · Night"): the setting stores the skin as a number, and reordering would turn existing Glass players into Night.

## 2. The Night palette table you asked for

Drawn with the round 8 §3 rules (nearest entry; neutral tokens no more saturated; text-bearing fills ≥ 4.5:1). Printed by the game itself (console `mobile_skin_tokens`).

| Token | Design | Drawn (palette index) |
|---|---|---|
| `panel.bg` | #141A21 | #202020 (2) |
| `panel.edge` | #2C3644 | #343C48 (16) |
| `panel.highlight` | #141A21 at 0 % | #202020 (2) |
| `title.bg` | #10151B | #101010 (1) |
| `title.text` | #EEF2F7 | #E0F4FC (210) |
| `button.bg` | #222A35 | #303030 (3) |
| `button.bg.pressed` | #2C3644 | #343C48 (16) |
| `button.text` | #EEF2F7 | #E0F4FC (210) |
| `button.text.disabled` | #6B778A | #6C7484 (19) |
| `select.bg` | #2F6FE0 | #1878DC (149) |
| `select.text` | #FFFFFF | #FCFCFC (15) |
| `go.bg` | #2FB36B | #60886C (100) |
| `go.text` | #06210F | #101010 (1) |
| `stop.bg` | #C93C3C | #D43434 (163) |
| `stop.text` | #FFFFFF | #FCFCFC (15) |
| `text.primary` | #EEF2F7 | #E0F4FC (210) |
| `text.secondary` | #9AA6B5 | #9CA0AC (21) |
| `text.money` | #FFD34D | #FCC464 (196) |
| `text.negative` | #FF8A80 | #FC907C (166) |
| `text.warning` | #FFB020 | #FCB030 (195) |
| `inset.bg` | #10151B | #101010 (1) |
| `inset.text` | #EEF2F7 | #E0F4FC (210) |
| `news.bg` | #FFD34D | #FCC464 (196) |
| `news.text` | #17130A | #101010 (1) |
| `error.bg` | #C93C3C | #D43434 (163) |
| `error.text` | #FFFFFF | #FCFCFC (15) |
| `tip.bg` | #2F6FE0 | #1878DC (149) |
| `tip.text` | #FFFFFF | #FCFCFC (15) |
| `row.line` | #222A35 | #303030 (3) |
| `row.highlight` | #1C2A40 | #242844 (128) |
| `row.total.line` | #3A4658 | #444C5C (17) |

**Problems the palette causes:**
- **`go.bg` #2FB36B draws as #60886C**, a dull grey-green: the palette has no bright mid green that also passes the contrast rule with #06210F text. Build looks disabled next to the blue select. Options: a different green the palette has, white text on a darker green, or exact RGB colours (§3 a), which the 32 bpp screen allows.
- `panel.bg` #141A21 and `inset.bg` #10151B become plain greys (#202020, #101010): the blue tint is lost. Fine at a glance, but Night reads as neutral black rather than blue-black.
- `text.primary` #EEF2F7 becomes #E0F4FC (slightly blue).

Glass's table (its alpha tokens darken or lighten the map under them, so only the opaque ones matter):

| Token | Design | Drawn (palette index) |
|---|---|---|
| `panel.bg` | #121820 at 61 % | #202020 (2) |
| `panel.edge` | #FFFFFF at 17 % | #FCFCFC (15) |
| `panel.highlight` | #121820 at 0 % | #202020 (2) |
| `title.bg` | #121820 at 0 % | #202020 (2) |
| `title.text` | #F1F4F8 | #FCFCFC (15) |
| `button.bg` | #FFFFFF at 9 % | #FCFCFC (15) |
| `button.bg.pressed` | #FFFFFF at 17 % | #FCFCFC (15) |
| `button.text` | #F1F4F8 | #FCFCFC (15) |
| `button.text.disabled` | #8C98A8 | #9CA0AC (21) |
| `select.bg` | #2F6FE0 | #1878DC (149) |
| `select.text` | #FFFFFF | #FCFCFC (15) |
| `go.bg` | #2FB36B | #60886C (100) |
| `go.text` | #06210F | #101010 (1) |
| `stop.bg` | #C93C3C | #D43434 (163) |
| `stop.text` | #FFFFFF | #FCFCFC (15) |
| `text.primary` | #F1F4F8 | #FCFCFC (15) |
| `text.secondary` | #B4BFCC | #B0B8C4 (22) |
| `text.money` | #FFD34D | #FCC464 (196) |
| `text.negative` | #FF8A80 | #FC907C (166) |
| `text.warning` | #FFB020 | #FCB030 (195) |
| `inset.bg` | #000000 at 24 % | #101010 (1) |
| `inset.text` | #F1F4F8 | #FCFCFC (15) |
| `news.bg` | #FFD34D | #FCC464 (196) |
| `news.text` | #17130A | #101010 (1) |
| `error.bg` | #C93C3C | #D43434 (163) |
| `error.text` | #FFFFFF | #FCFCFC (15) |
| `tip.bg` | #2F6FE0 | #1878DC (149) |
| `tip.text` | #FFFFFF | #FCFCFC (15) |
| `row.line` | #FFFFFF at 7 % | #FCFCFC (15) |
| `row.highlight` | #FFFFFF at 11 % | #FCFCFC (15) |
| `row.total.line` | #FFFFFF at 34 % | #FCFCFC (15) |

## 3. Frosted Glass: the estimate

**The blitter on Android: `32bpp-anim`** (video driver `sdl`), read from the phone's log on 6 Dec. So the frame buffer is already 32 bpp: no blitter switch is needed, and the blur can read real map pixels. The palette snapping in §2 is only how the skin code picks colours today (it hands palette indices to the blitter), not a limit of the screen.

| # | Piece | Size | Notes |
|---|---|---|---|
| 0 | 32 bpp blitter on Android | **Done already** | The phone runs `32bpp-anim` |
| a | Exact RGB(A) fills and text colours | Medium–large (2–3 days) | The blitter API takes palette indices; tokens need an RGB path for fills, and text needs RGB glyph colours |
| b | Anti-aliased corners and capsules | Medium (1–2 days, after a) | Coverage-based edges in the rounded fill; also lets the shell's windows have real rounded corners (today they're square windows with a rounded panel inside) |
| c | Map under panels without text | **Done** (this round) | |
| d | Blur + tint | Medium (2 days) | Copy the map region under a panel (`CopyToBuffer`), ×4 downsample, two box passes, upsample, tint |
| e | Refresh policy | Medium (1 day) | OpenTTD redraws only dirty rectangles; a panel's blur must be invalidated when anything under it changes. Cap at 100 ms while only vehicles move |
| f | Performance | — | Downsampled blur of a 1222×1000 panel is ~0.3 M samples: well under 1 ms on the phone's CPU. The real cost is redrawing the map under panels (already paid by see-through) |

**Total:** roughly **1.5–2 weeks** of sessions, most of it in (a) and (b), which also give Night exact colours and smooth corners. Since the phone is already 32 bpp, a prototype of (c)+(d) on one panel can be built next, with a frame-time number from the phone. (a) also fixes the Build green in §2: with exact RGB the design's #2FB36B is drawn as is.

## 4. Please be as critical of the other skins as you were of Glass

The user's instruction: review **Slate, Flat, Night and Classic** with the same scrutiny you gave Glass in "R8 · Glass — what is wrong". Glass got a board of concrete problems; the other skins never did, and they have problems of their own. Seen here:
- Flat: sprite icons and pixel symbols next to Inter; headers with bands.
- Night: the dull Build green, the lost blue tint.
- Slate: every list and sheet is still a dense desktop layout with a dark skin.

Please make a "what is wrong" board for each skin from the screenshots in the zip, ranked by how much each problem hurts on the phone. Don't stop at colours: also cover spacing, hierarchy, icon and text sizes, and anything that still looks like desktop OpenTTD in a costume. Say plainly if a skin should be dropped or merged into another.

## 5. From the user's phone session (for you to design)

1. **The Build sheet needs a review** (user: "the select a build tool panel needs a review"): tiny sprite icons on big tiles in the sprite skins, greyed future types, empty space below the tiles in portrait.
2. **Cycling the track piece on one tile:** the user wants repeated taps on a single tile (track tool) to cycle the possible pieces (X, Y, the four corners), and later a long press to open a menu of pieces.
3. **Autobridge:** when a laid line crosses water, a valley, road or rail, offer a bridge for that stretch automatically. How should the review show it, and which bridge is chosen?
4. **Queue building while paused:** confirm constructions while paused; they're built on unpause. How are queued items shown and cancelled?
5. **Tapping the red "paused" status line unpauses** (small; I'll do it unless you object).
6. Also on the list, no design needed: bridges couldn't be built with "drag moves the map" on (a bridge needs a drag; second-tap will cover it), the mouse cursor shows on the phone.

## 6. Fixed this round on the phone

- A crash at the turn of every game year while a construction was in review (an assertion when the yearly finances closed the toolbar). Fixed and verified headless.
- The station picker opening full height after the Build sheet.

## 7. What's in the zips (`touchttd-round8-1-handoff-and-skins.zip`, `touchttd-round8-2-features.zip`; two because of an upload limit)

- `17-impl-to-design-round9.md`: this file.
- `skins/`: the same four screens in every skin, so you can compare them side by side:
  - named `<L|P>-<skin>-<n>-<screen>.png`, where L is landscape 2714×1222 and P is portrait 1222×2714, at 300 %;
  - skins: classic, slate, flat, glass, night;
  - screens: 1 the World hub (town list), 2 Company › Finances, 3 the Build sheet, 4 the rail toolbar with a 9-tile track in review.
  
  Use these for §4.
- `features/`: this round's feature screenshots, as named in the implementation log: Build sheet, labelled toolbar, More grid, second tap, tap-to-close, scrollbar, row lines, mono icons, Night, the floating shell, the resume banner, the menu.
