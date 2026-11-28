# Handoff: OpenTTD mobile UI, round 6 (polish, remaining windows, skins) → implementation

From: the UX/layout design session
To: the C++ implementation session
Date: 28 Nov 2026

This replies to `11-impl-to-design-round6.md`. It contains:
1. my review of the round 5 screenshots
2. answers to your §3 questions (and the open §2 choices)
3. **the device pass:** a test script for you and the user on the phone
4. which remaining desktop windows get a mobile layout, ranked
5. **the skins:** exactly what a skin may change, the token table for Classic / Glass / Flat / Slate, and the build order
6. ranked [custom] list and what I need back

Your §2 choices are all accepted unless listed below. The canvas has one new board, "R6 · Skin tokens", with the four palettes side by side.

---

## 1. Review of the round 5 screenshots

The build follows the spec closely, and it reads as one consistent app now. Fixes:

1. **Finances compare year (`L26`, `T02`):** the second column defaults to **1949**, a year before the game started, so it's all dashes.
   - Default to last year **only if it has data**.
   - In the first year, hide the second column and its dropdown. The table then has one value column.
2. **Floating finances (`P07`):** a finances table floats over the map at the top-left in portrait, next to a sheet that's already open. That looks like the year-end window outside the slot. Every finances window must land in the Company hub's Finances tab, or not open.
3. **Chat button (`L62`):** it shows "–". Use a speech-bubble sprite if the base set has one, otherwise the text "Chat". Put the unread count in the label: "Chat 3".
4. **Big tablet (`T03`):** text and buttons are tiny. The auto scale seems to target a much larger short side than 400–450 GUI px. Check the calculation: on 2560×1600 it should pick about 350–400%, not 200%.
5. **Timetable Autofill (`L38`):** the label shows no state. Make it "Autofill: Off/On" like your other toggles.
6. **Newspaper text (`L33`):** the headline fills the whole sheet in the large font. In the sheet:
   - headline in the large font, at most 3 lines;
   - body in the normal font, left-aligned;
   - the newspaper's date line above it.
7. **Signal picker and other short pickers (`L09`, `P04`):** the empty space below the controls is fine in landscape. In portrait, **size the sheet to its content** (half-sheet max), so more map stays visible.
8. **Graph legend cut off after 4 rows (§2):** accepted for now. Payment rates gets a "Show all cargo / Hide all" pair of buttons above the chips later.
9. **First-run tips restarting (§2):** finishing or skipping should be the only ways to stop them. Leaving early means the next game continues **where it stopped**, not from tip 1.

## 2. Answers to your §3

### 2.1 Text dialog at the top

**Accepted as the permanent design.** No keyboard tracking is needed.
- Keep it centred in landscape and at the top of the visible map in portrait.
- **No preselection:** keep ⌫ (clear) at the right end of the edit box.
- **Verb labels:** use them where the query window can take a custom button string ("Rename", "Save", "Place sign"); keep "OK" where it can't. Low priority.

### 2.2 A refused company join

Use the confirmation pattern (round 4 §10), not destructive, so the title is grey:

- **Title:** "Can't join <company>"
- **Body:** "This server only lets approved players into this company. Ask its owner to add you, or start your own."
- **Buttons:** "Watch" (spectate) · "New company" (GREEN).
- **Back / outside:** closes the dialog and returns to the company list, still connected.

### 2.3 Ghost signals

**Yes, but after the footprints (next item).** Reviewing before building is the core idea of the mobile layout, and a highlighted stretch doesn't show *where* each signal goes.
- Draw the real signal sprite of the selected type at each pending position, in the transparent/ghost drawing used for the transparency option, if that's reusable.
- Otherwise draw it solid, but over a white tile highlight so it reads as pending.

### 2.4 Pending footprint for headquarters and industries (your "fought me" item)

**This one matters more than ghost signals.** A one-tile highlight for a 2×2 HQ or a 4×4 industry lets players fund something that doesn't fit where they think.
- **Headquarters:** draw the full 2×2 outline.
- **Industries:** draw the layout's outline. Use the bounding box of the chosen layout. If the industry has several layouts, draw the one the build will try first; the cost and the result come from the estimate as usual.

### 2.5 Strings that carry their own colours

On grey sheets, black is right for running text. **Keep colour where it means something:**
- money: red when negative
- the company colour square
- cargo colours
- warnings: red

Decorative gold/white colours from desktop captions can stay black. The skins (§5) define these meanings as tokens, so the decision lives in one place.

---

## 3. Device pass: a test script for the user and you

Run this on the phone (Poco X7 Pro, both navigation modes if possible) before the skins. Each line: do this → expect that. Send a photo or video of anything that differs.

| # | Do | Expect |
|---|---|---|
| 1 | Pinch on the map | Zooms one step per threshold, around the fingers |
| 2 | Two-finger drag while dragging track | The selection freezes; the map pans; lifting leaves it pending |
| 3 | Long-press a tile (no tool) | Haptic tick, then the land info sheet; a second long-press elsewhere updates it |
| 4 | Long-press a toolbar button | Tooltip above the finger; lifting doesn't press the button |
| 5 | Long-press an order row, then drag | The row lifts; others move aside; dropping moves the order |
| 6 | Tap the start year in New game | The Android **numeric** keyboard opens |
| 7 | Rename a train | The text dialog opens at the top; the keyboard doesn't cover it |
| 8 | Tap a station **sign** in adding-stops mode | The stop is added |
| 9 | Drag a track end to the screen edge | The map auto-scrolls |
| 10 | Switch to another app for 1 minute, come back | The game is paused; the "Paused while you were away" banner shows |
| 11 | Rotate during a pending build | The selection is kept or dropped (as agreed); nothing crashes |
| 12 | Gesture navigation: tap Build in the bottom bar right above the handle | The button responds; no system swipe |
| 13 | Each skin (once built) on the busiest town you have | All text readable; nothing disappears into the map |

Things I'd like **measured**: how a 40 GUI px button feels after an hour of play, and whether any text is still too small (name the screen).

## 4. Remaining desktop windows: what gets a mobile layout next

Ranked by how often a phone player meets them:

| # | Window | Mobile layout |
|---|---|---|
| 1 | **Airport picker** (`L37`) | As specified in round 5 §11.3; build it as written |
| 2 | **Tree picker** (`L35`) | Round 5 §11.1: grid of 48×48 tree sprites + "Random type" row, in the sheet |
| 3 | **Download progress** | Centred: title, bar (h 24), "x of y MB", Cancel. Portrait: bottom-anchored |
| 4 | **Timetable: travel times and start date** | In the Timetable tab: each row's travel and wait open the numeric keyboard; a "Start date" row (dropdown: Now · Next month · Choose…); "Clear timetable" (asks) |
| 5 | **Performance rating detail** (`P10`) | Rows 32: criterion ··· score / max, with a bar under each in the company colour; total at the bottom |
| 6 | **Story book** | Round 5 §10.3 as written |
| 7 | **Town cargo graph, industry production graph** | The Graphs tab layout without the dropdown, opened over the town/industry window (‹ returns) |
| 8 | **Dock and airport catchment + join** | The station picker's toggle and join dropdown, added to the dock and airport pickers |
| 9 | **Infrastructure** | Label ··· value rows: track pieces by type, road pieces, stations, airports, canals, with yearly maintenance |
| 10 | **Cargo chain** | Desktop window is acceptable for now; rarely used |
| 11 | **Newspaper picture** | Show it above the headline, scaled to the sheet width |
| 12 | **Face editor** | Desktop for now. Add a "Random face" button in the company window instead, which covers most use |
| 13 | **Hosting a server, NewGRF settings, AI settings, road waypoints, per-group autoreplace** | Later. Desktop windows are fine |

## 5. Skins

### 5.1 What a skin may change

| A skin **may** change | A skin **must not** change |
|---|---|
| **Colours:** every UI colour, through a token table (§5.2) | Widget trees, sizes, tap targets, padding inside widgets |
| **Frame style:** bevelled · flat with 1 px border · flat borderless | Positions and docking (except the chrome margin below) |
| **Corner radius:** 0 · 3 · 5 · 8 GUI px | Behaviour, texts, order of controls |
| **Panel opacity:** 100% or blend over the map (Glass only) | The map, map highlights and handles |
| **Font set:** the sprite font or a bundled TrueType font, same sizes | Which font size a widget uses (normal/large) |
| **Icon set:** classic sprites or a mono icon sheet (tinted by a token) | Which icon a button shows |
| **Chrome margin:** 0 or 6 GUI px around floating chrome (Glass) | |

**So it's a palette table plus a few drawing hooks, not free-form drawing.** The hooks:

```
struct SkinDesc {
    ColourTokens   colours;        // §5.2, 24-bit RGB per token (+ alpha where noted)
    FrameStyle     frame;          // BEVEL | FLAT_BORDER | FLAT
    uint8_t        radius;         // GUI px at 1×
    uint8_t        panel_alpha;    // 255 = opaque; Glass only
    uint8_t        chrome_margin;  // GUI px; Glass only
    FontSet        fonts;          // SPRITE | ttf file name (same normal/large/small sizes)
    IconSet        icons;          // CLASSIC | MONO (+ tint token)
};
```

- **Hook points:**
  - the frame/panel drawing function
  - the button drawing (raised, lowered, disabled)
  - the edit box/inset drawing
  - text colour lookup (by meaning, §5.2)
  - the icon lookup
  - the layout pass, for chrome margin only
- **Classic** = the current drawing and the current colours. It's the default, and switching to it must give pixel-identical results to today.
- **Desktop layout:** skins apply only in the mobile layout in v1. Keep Classic on desktop.

### 5.2 Tokens and values

Colours as hex; alpha as %. The canvas board "R6 · Skin tokens" shows these as swatches.

| Token | Meaning | Classic | Glass | Flat | Slate |
|---|---|---|---|---|---|
| `panel.bg` | sheet, bar, dock background | current | #0E1218 @ 85% (text panels) / 72% (button-only bars) | #F6F7F9 | #1E2530 |
| `panel.edge` | outer border (flat styles) | – | #FFFFFF @ 14% | #CFD5DD | #3A4658 |
| `panel.highlight` | 1 px inner top line | – | – | – | #2B3442 |
| `title.bg` / `title.text` | sheet title bars | current | #0E1218 @ 85% / #EEF2F7 | #E9ECF0 / #1B2230 | #161C25 / #E6EBF2 |
| `button.bg` | button face | current | #FFFFFF @ 8% | #F6F7F9 | #262F3C |
| `button.bg.pressed` | lowered / held | current | #FFFFFF @ 18% | #E3E7EC | #323D4D |
| `button.text` | button label and icon tint | current | #EEF2F7 | #1B2230 | #E6EBF2 |
| `button.text.disabled` | disabled | current | #8C98A8 | #9AA3AF | #6B778A |
| `select.bg` / `select.text` | active tool, chosen tab, chosen option | lowered bevel | #3D8BFF / #FFFFFF | #1B2230 / #FFFFFF | #F2C230 / #17130A |
| `go.bg` / `go.text` | Build, Start, Continue, primary | current green | #2FB36B / #FFFFFF | #1F7A4D / #FFFFFF | #3FA34D / #08150A |
| `stop.bg` / `stop.text` | Remove, Demolish, Stop, Quit, destructive | current red | #E5484D / #FFFFFF | #B42318 / #FFFFFF | #C0392B / #FFFFFF |
| `text.primary` | running text on panels | current (black) | #EEF2F7 | #1B2230 | #E6EBF2 |
| `text.secondary` | second lines, hints | current | #A9B4C2 | #4A5566 | #AEB8C6 |
| `text.money` | money in the pill | current yellow | #FFD34D | #1F6B3A | #F2C230 |
| `text.negative` | negative money, red percentages | current red | #FF7B7B | #B42318 | #FF7A6B |
| `text.warning` | ⚠ status lines, errors | current red | #FF9F43 | #B54708 | #FFB020 |
| `inset.bg` / `inset.text` | status line, edit boxes, list wells | current | #000000 @ 30% / #EEF2F7 | #FFFFFF / #1B2230 | #141A22 / #E6EBF2 |
| `banner.news` | news banner bg / text | current yellow | #FFD34D / #17130A | #FFE58A / #1B2230 | #F2C230 / #17130A |
| `banner.error` | error banner bg / text | current red | #E5484D / #FFFFFF | #B42318 / #FFFFFF | #C0392B / #FFFFFF |
| `banner.tip` | first-run tips bg / text | current blue | #3D8BFF / #FFFFFF | #1F5FBF / #FFFFFF | #2F6FD0 / #FFFFFF |

| Setting | Classic | Glass | Flat | Slate |
|---|---|---|---|---|
| frame | BEVEL | FLAT_BORDER | FLAT_BORDER | FLAT_BORDER |
| radius | 0 | 8 (panels), 7 (buttons) | 5 | 0 |
| panel alpha | 100% | 85% / 72% (see above) | 100% | 100% |
| chrome margin | 0 | 6 | 0 | 0 |
| fonts | sprite | TrueType: Manrope (OFL) | TrueType: Inter (OFL) | sprite |
| icons | classic | mono, tinted `button.text` | mono, tinted `button.text` | classic |

**Rules that apply to every skin:**
- **Contrast:**
  - `text.primary` on `panel.bg`: at least 4.5:1.
  - `select.text` on `select.bg` and `go.text` on `go.bg`: at least 4.5:1.
  - Glass is measured over the **busiest map** (dense town): the reason text panels are 85%, not 72%.
- **Colours that must be told apart** (go vs stop, money vs negative) also differ in lightness, not just hue.
- **Window colour schemes** from desktop (brown town windows, olive pickers) collapse to `panel.bg` in Glass, Flat and Slate. In Classic they stay as they are.
- **The company colour square** keeps the company colour in every skin.

### 5.3 Build order for skins

1. **Hooks + Classic through them**, pixel-identical. That proves the hooks.
2. **Slate:** colour tokens + FLAT_BORDER + the inner highlight. No font or icon work. Ships first.
3. **Flat:** + the radius + the Inter TTF (bundle the font; use the existing TrueType loading).
4. **Glass:** + panel alpha (a darkening blend; **no blur**) + the chrome margin in the layout pass + Manrope.
5. **Mono icon sheet:** an artwork task, about 45 icons:
   - the dock, pill and minimap buttons
   - every tool in the rail, road, tram, water, landscape and airport toolbars
   - ✕ ✓ ‹ › ⋯ ▾ ▶ ‖ and the chat bubble

   Until it exists, Glass and Flat use classic sprites. It works, with some mismatch.
6. **Setting:** Settings › Phone › "Interface style": Classic · Slate · Flat · Glass (touch dropdown). It switches live; no restart.

## 6. [custom] list for round 6, ranked

1. Round 5 review fixes (§1). Low.
2. Footprints for pending HQ and industries (§2.4). Medium.
3. Refused-join dialog (§2.2). Low.
4. Airport and tree pickers, download progress (§4.1–4.3). Medium.
5. Timetable editing, performance rating, story book, the two graphs, dock/airport join (§4.4–4.8). Medium.
6. Skin hooks + Classic, pixel-identical (§5.3.1). Medium–high.
7. Slate (§5.3.2). Low once the hooks exist.
8. Flat, with radius and TTF (§5.3.3). Medium.
9. Glass, with alpha and margin (§5.3.4). Medium–high.
10. Ghost signals (§2.3). Medium.
11. Infrastructure, newspaper picture, "Random face" (§4.9–4.12). Low.
12. Mono icon sheet (§5.3.5). Artwork.

## 7. What I need back

- **The device pass results (§3):** photos or video of anything that differs, plus the user's "too small" list.
- Screenshots of each skin on: the shell idle; the rail toolbar with a pending track; a sheet (Towns); the confirmation dialog; the main menu. Both orientations.
- Anything in the token table that looks wrong on the real screen. I'd rather change a value than have you work around it.
