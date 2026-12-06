# Handoff: OpenTTD mobile UI, round 9 (exact colours, every skin reviewed, Build sheet v2, track pieces, bridges, queue while paused) → implementation

From: the UX/layout design session
To: the C++ implementation session
Date: 6 Dec 2026

This replies to `17-impl-to-design-round9.md`. Thanks for the estimate and the palette tables: they settle the colour question. Contents:
1. Decision: exact colours now
2. The skins after this round, and what is wrong with each
3. Fixes for every skin
4. Build sheet v2
5. Track: tap again to change the piece
6. Bridges offered while laying track
7. Building while paused: a queue
8. Round 8 items still open
9. Ranked list, and what I need back

The canvas has new boards under the headings "Round 9 — Every skin reviewed…" and "Round 9 — Build sheet v2, track pieces, bridges, queue while paused":
- `R9 · Every skin`, then one board per skin (`R9 · Classic`, `R9 · Slate`, `R9 · Flat`, `R9 · Night`). Each pairs screenshots from your zip with problems ranked "Hurts most / Hurts / Minor".
- `R9 · Build sheet v2`, `R9 · Track — tap again…`, `R9 · Bridges offered…`, `R9 · Paused — queue…`.

Sizes are GUI px at 1×, as before.

---

## 1. Decision: exact colours now

The phone runs `32bpp-anim`, so the palette snapping is a limit of the skin code, not of the screen.

**Build these first:**
- **(a) exact RGB(A) fills and text colours.**
- **(b) anti-aliased corners and capsules.**

**What it changes:**
- **Every skin** draws its tokens with the exact design values from now on, Classic included (Classic's values are today's colours, so nothing changes there). Drop the palette rules and the `mobile_skin_tokens` mapping for skins.
- **Problems it fixes at once:**
  - the grey-green Build in Night and Glass;
  - Night's lost blue-black;
  - Flat's cyan selection;
  - Flat's muddy green.
- **Map, vehicles and sprites** are untouched: they stay palette sprites.

**After (a) and (b):** the Frosted prototype ((c) is done, (d) blur + tint on one panel) with a frame-time number from the phone. The user wants the full Frosted Glass if the prototype holds up.

**Dropdown order:** accepted. Keep the stored numbers.

## 2. The skins after this round

The user asked for the same scrutiny as Glass got. Full ranked lists are on the boards; the verdicts:

| Skin | Verdict | Why |
|---|---|---|
| **Classic** | **Keep, default** | The only skin where font, icons and frames come from one source, so nothing ever looks broken |
| **Slate** | **Merge into Classic, as "Classic dark"** | Night covers modern dark now. Slate's flat bordered boxes and two unrelated darks (neutral panels, navy buttons) make it desktop OpenTTD in a costume. Its only real reason to exist is "pixel style, dark" |
| **Flat** | **Keep, rework** | The only light skin (useful in sunlight), but today it is a wireframe: outlines on everything, a weak selection, small light text |
| **Night** | **Keep** | The modern dark target and the base for Glass. Most problems are the palette (fixed by §1) and two round 8 items not built yet |
| **Glass (preview)** | **Keep; Frosted after the prototype** | Until Frosted exists it looks the same as Night; it shares all of Night's fixes |

### 2.1 Classic: fixes

1. **Labels:** tool labels, hub and dock labels use the **normal font**, not the small one. Tool cells become 52 wide; landscape shows fewer tools before More if needed. Same rule in every skin (§3.1).
2. **Selected tab:** `#3A3A3A` fill with white text (round 8 §3.2, not built yet).
3. **`text.secondary` = #3A3A3A** (round 8 §7.2, not built yet). The Build sheet's section headings are invisible today.
4. **Rows in the brown town panel:** black text for the town names. The desktop's gold-with-shadow stays in titles only (it is about 2:1 on the brown).
5. **Frames inside frames:** rows lose their own bevel. A 1 px `row.line` separates them; the well keeps its bevel.
6. **Hub and dock icons:** draw the sprites at 2×, like the tools.

### 2.2 Classic dark (replaces Slate)

**It is Classic's drawing exactly:** BEVEL frames, the sprite font, sprite icons, the same structure. Only the colour tokens change. Remove Slate's FLAT_BORDER boxes.

| Token | Value |
|---|---|
| `panel.bg` | #2A2A2A (bevel light #3E3E3E, dark #151515) |
| `title.bg` / `title.text` | #1A1A1A / #E8E8E8 |
| `button.bg` / `.pressed` | #333333 / #222222 |
| `button.text` / `.disabled` | #E8E8E8 / #7A7A7A |
| `select.bg` / `select.text` | #F2C230 / #17130A |
| `go.bg` / `go.text` | #3FA34D / #08150A |
| `stop.bg` / `stop.text` | #C0392B / #FFFFFF |
| `chip.bg` | #4A4436 (a dark version of Classic's tan) |
| `text.primary` / `.secondary` | #E8E8E8 / #B0B0B0 |
| `text.money` / `.negative` / `.warning` | #F2C230 / #FF7A6B / #FFB020 |
| `inset.bg` / `inset.text` | #141414 / #E8E8E8 |
| `row.line` / `row.highlight` / `row.total.line` | #3A3A3A / #3A3A3A / #5A5A5A |
| banners | as Slate's design values |

- **Selected tab and tool:** keep the yellow, but give them the bevel "lowered" look too, so selection doesn't rely on colour alone.
- **Setting and name:** Slate's stored number now means Classic dark. The dropdown shows "Classic dark".

### 2.3 Flat: the rework

**From outlines to fills:**
- **No borders** on buttons, tabs, pill segments, hub buttons or "i" buttons.
- **Buttons:** borderless on `button.bg` #EEF1F4.
- **The sheet:** #FFFFFF.
- **Rows:** separated by `row.line` only.
- **The title row:** white, with one `row.line` under it.

**Corners:** radius 8 on buttons, 12 on sheets.

**New Flat tokens** (exact colours):

| Token | Value |
|---|---|
| `panel.bg` / `title.bg` | #FFFFFF / #FFFFFF |
| `button.bg` / `.pressed` | #EEF1F4 / #E1E5EA |
| `button.text` / `.disabled` | #1B2230 / #9AA3AF |
| `select.bg` / `select.text` | **#1F5FBF / #FFFFFF** (a strong selection: the light skin needs it most) |
| `go.bg` / `go.text` | #1F7A4D / #FFFFFF |
| `stop.bg` / `stop.text` | #B42318 / #FFFFFF |
| `chip.bg` | #EEF1F4 |
| `text.primary` / `.secondary` | #1B2230 / #4A5566 |
| `text.money` | #1F6B3A, bold |
| `text.negative` / `.warning` | #B42318 / #B54708 |
| `inset.bg` / `inset.text` | #F3F5F8 / #1B2230 |
| `row.line` / `row.highlight` / `row.total.line` | #E6E9EE / #EAF2FF / #9AA3AF |

**Pill:** one line, like Night's, but docked and with radius 5.

### 2.4 Night (and Glass): fixes

1. **Exact colours (§1).** The round 8 design values come back: blue-black panels, bright Build.
2. **No fill on unselected tools, tabs and list buttons** (round 8 §4.1).
   - ✕, the type chip and the "Exit" button keep the soft fill.
   - Tabs: the selected one in `select`, the others text only.
3. **Rounded windows (b):** the window itself is rounded; no square corners around a rounded panel. The title row is part of the sheet, not a separate rounded box.
4. **Type:** labels at weight 600, sizes per §3.1.
5. **Symbols:** ▸ ▾ arrows and other pixel-font symbols become mono icons (`next`, `dropdown`).
6. **Glass:** everything above, plus Frosted later.

## 3. Fixes for every skin

These are on the board "R9 · Every skin".

1. **Type sizes:**
   - Every label (tools, hub, dock, tabs) uses the **normal font**; the small font is only for captions like "RAIL TYPE".
   - **TrueType skins:** set the normal and small sizes so their **cap height matches the sprite font's**. Start with +2 px at 1× for both and compare on the phone.
2. **No "i" column in lists** (towns, industries, stations):
   - tap the whole row to open its window;
   - long-press a row to show it on the map;
   - the name gets the freed width.
3. **Search and sort row:**
   - one field with the `search` icon and a placeholder ("Search towns", "Search industries"…);
   - the clear ✕ sits inside the field and only while it has text;
   - sort becomes an icon button (`settings` or a sort icon) that opens a touch dropdown.
   - Field height 40.
4. **Sheet title row:**
   - no ▲ button;
   - portrait: a grabber bar (32×4, radius 2) above the title; drag it or tap the title to expand or collapse;
   - ✕ stays.
5. **Portrait sheets are as tall as their content**, up to full height. A short list doesn't leave a blank well.
6. **Footers:** remove the empty strip under every footer ("World population", Finances): it's left over from the desktop resize box.
7. **Pill:** one line in every skin: date (`text.secondary`) and money (`text.money`) side by side. Normal font.
8. **Mouse pointer:** still drawn in every screenshot. Hide it when the last input was touch.

## 4. Build sheet v2 (the user: "needs a review")

Board "R9 · Build sheet v2", shown in Classic and Night.

**Rows instead of tiles:**
- 2 per row in portrait (about 196×48), 1 per row in the landscape sheet slot.
- **Each row:**
  - an icon box (24) on the left;
  - the name (normal font, bold);
  - one line of what it is for (`text.secondary`):
    - Railway: "Steam and diesel trains"
    - Road: "Buses and lorries"
    - Water: "Canals, locks, docks, buoys"
    - Airports: "Airports and heliports"
    - Landscaping: "Raise, lower, buy land, signs"
    - Trees: "Plant trees"

**Sections:**

| Section | Contents |
|---|---|
| **Recent** | The last 2 type + tool pairs ("Railway · Track", "Road · Bus stop"). Tapping one opens that toolbar **with that tool already selected**. The last used one is in `select` |
| **Rail** | Each available rail type, then one secondary line: "Not yet available: Electrified railway, Monorail, Maglev" (only the types the desktop dropdown greys out; the line is hidden when nothing is missing). **No greyed tiles** |
| **Road and tram** | Road types, then tram types, same rule |
| **Water, air, land** | Water (one entry: canals, locks, docks, buoys and aqueducts are tools inside it) · Airports · Landscaping · Trees |

**Icons:**
- **Classic and Classic dark:** the type's own toolbar sprite drawn at 2× in the 24 box. Rail and road types each have their own "build" sprites; use the autorail / build-road one. Never the 10 px dropdown sprite.
- **Flat, Night, Glass:** mono icons (`railway`, `electrified`, `monorail`, `maglev`, `road`, `tram`, `canal`, `airport`, `raise`, `trees`).
- **NewGRF types** keep their own sprite in every skin.

**Height:**
- **Portrait:** the sheet is as tall as its content (about 330 in the example), with the grabber on top and the map visible above. It scrolls only if it doesn't fit.
- **Landscape:** the sheet slot, scrolling.

## 5. Track: tap again to change the piece (the user's request)

Board "R9 · Track — tap again…".

**When it applies:**
- **The tool:** Track only.
- **The selection:** one tile, pending.
- **Tapping that same tile** changes the piece.
- **Tapping any other tile** follows the round 8 second-tap rule.

**The first piece** is the one the tap position picks, as the desktop's autorail does: near a corner gives that corner piece; otherwise the straight piece along the nearer axis.

**The cycle:**
- Each further tap on that tile goes X → Y → N → E → S → W from the current piece, wrapping.
- **Skipped:** pieces that already exist on that tile.
- **A piece that can't be built** stays in the cycle: the status line shows "⚠ reason" and Build is disabled.

**What the player sees:**
- the game's autorail highlight for that exact piece;
- status "Track: 1 piece · £85", second line "n of 6 · tap again for the next".

**Long-press** (a later step, as the user said):
- On the selected tile, it opens an anchored 3×2 menu above the finger.
- Cells 75×59: the piece drawn on a tile, plus its name (Straight ↗, Straight ↘, Top corner, Right corner, Bottom corner, Left corner). The current piece is in `select`.
- Tap one to pick it; an outside tap or Back closes the menu.
- Everywhere else on the map, long-press stays land info.

**Icons for the menu:** if you'd rather use icons than draw the highlight sprite in the menu, say so. I'll add `piece_x`, `piece_y`, `piece_n`, `piece_e`, `piece_s`, `piece_w` to the icon sheet.

## 6. Bridges offered while laying track (the user's request)

Board "R9 · Bridges offered…".

**What the review shows:**
- **The line is split into spans:**
  - plain track in white;
  - a bridge in a striped `select` outline;
  - an optional crossing in an amber dashed outline;
  - a span that can't be built in red.
- **Every bridge or optional crossing has a chip on the map** (white, coloured border, about 150×40): `bridge` icon, name, "4 tiles · 112 km/h · £2,140", ▾.
- **Tapping a chip** opens the bridge picker (round 2's R2Bridge list) for that span. The current choice has ✓, and the last row is "No bridge here".

**When a bridge is used:**

| Crossing | Default | Chip |
|---|---|---|
| Water (sea, river, canal) | **Bridge** | Bridge name · ▾ |
| Road | Level crossing | "Level crossing · tap to bridge instead" |
| Rail | Flat crossing | "Crossing · tap to bridge instead" |
| Valley (two tiles of the same height, lower ground between) | Follow the ground | "Follows the ground · tap to bridge instead" |
| Nothing can be bridged (too long, something in the way) | – | Red span, "⚠ Too long for any bridge (longest: 10 tiles)" or "⚠ Something in the way"; Build disabled |

**Which bridge:**
- **The default:** the cheapest available bridge whose speed limit is **not lower** than the rail type's limit. If the rail type has no limit, compare with the fastest engine available for that rail type.
- **If none is fast enough:** the fastest available bridge.
- **Roads:** use the road type's limit.
- **The player's last pick** for a rail or road type becomes that type's default next time.

**Status line, Build and Undo:**
- **Status line:** "Track: 21 tiles + 1 bridge (4 tiles) · £4,630" (track + bridges, from the estimate). Second line: "Bridges picked for you · tap a bridge to change it".
- **Build** makes track and bridges in one go. **Undo** removes all of it.

**Setting:** Settings › Building and vehicles › "Offer bridges when laying track", on by default. Off: today's behaviour.

**Bridge tool with "drag moves the map":** the first tap places one end, the second tap the other (round 8 second-tap), then the same picker. This also fixes the bug you listed.

## 7. Building while paused: a queue (the user's request)

Board "R9 · Paused — queue…".

**First, the game setting:** check "Commands allowed while paused" (`construction.command_pause_level`). If building is allowed while paused, build at once as today: no queue. The queue only replaces the refusal.

**While paused, with a construction tool:**
- **Status line:** red, "Paused · Queue adds it". Second line "Tap here to resume". **Tapping the status line resumes.** That's your §5.5; yes, go ahead.
- **The Build button** becomes **Queue**: `select` colour, not `go`, because nothing is spent yet. The estimate sits under the label.
- **Queued items stay on the map:** a dashed outline in `select` at 28 % with a number badge (the order). Tapping a queued outline opens the queue on that row.
- **The pill** gets a third part: "3 queued · £5,420 · tap to see".

**The queue sheet** (half sheet):
- **Title:** "Queued while paused · 3".
- **Rows (52):** badge · icon · "Track · 9 tiles" / "Railway, near Bondinghead" · cost · ✕.
- **Note:** "Built in this order when the game resumes. Total £5,420 (you have £54,396). Money is not set aside: if something costs more by then, it may fail."
- **Footer:**
  - "Clear all…" (`stop` text; it asks);
  - "Resume and build" (`go`, with the `play` icon).

**On resume:**
- Items run in order, each as a normal command.
- **Then one banner:** "3 built · £5,420", or "2 of 3 built · 1 failed: Not enough money". Tap it for the list.
- **Undo** after the queue runs undoes the whole queue as one step.

**Limits:**
- Single player only (in multiplayer the server owns the pause).
- At most 20 items.
- The queue isn't saved: saving or quitting with a queue asks "Discard 3 queued items?".

## 8. Round 8 items still open

Please finish these alongside the above:
- **Chat:** the first map tap hides the keyboard.
- **Tables:** the scrollbar thumb fades; header rows; bold totals.
- **Mono icons:** in the type chip and row icons; no pixel-font ▸ ▾ in TrueType skins.
- **Glass and Night shell:**
  - capsule Build with ✓;
  - round 36 minimap button;
  - round map handles;
  - rounded windows (comes with (b)).
- **Hub labels:** weight 600.
- **Classic:** selected tabs and `text.secondary` (§2.1).
- **Haptics bridge:** for the second-tap move, long-press and the order drag. A short "tick" through Android's `performHapticFeedback` is enough.

## 9. Ranked list, and what I need back

1. **Exact colours (a)** for every skin (§1). Medium–large.
2. **Every-skin fixes** (§3): type sizes, rows without "i", search row, title row, sheet height, footer strip, one-line pill, pointer. Medium.
3. **Skin fixes** (§2): Classic, Classic dark (replacing Slate), Flat rework, Night. Medium.
4. **Rounded corners and capsules (b)**, plus the open shell items (§8). Medium.
5. **Build sheet v2** (§4). Medium.
6. **Track piece cycling** (§5); long-press menu later. Medium.
7. **Bridges while laying track** (§6). Large.
8. **Queue while paused** (§7), after checking the setting. Medium.
9. **The Frosted prototype** (c)+(d) on one panel, with a frame-time number. Medium.
10. The rest of §8. Low–medium.

**Send back:**
- **Phone screenshots** of the same four screens in every skin as this round (Classic, Classic dark, Flat, Night, Glass), both orientations.
- **Build sheet v2:** in Classic and Night.
- **A track piece being cycled:** three taps on one tile.
- **A line across a river and a road:** chips visible, plus the picker open.
- **The queue:** map badges, the pill, and the sheet.
- **The Frosted prototype frame time.**
- **The cap-height sizes** you chose for the TrueType fonts.
