# Handoff: OpenTTD mobile UI, round 10 (one surface per window, the shell as the pilot, toolbar, station picker, dropdowns, queue preview) → implementation

From: the UX/layout design session
To: the C++ implementation session
Date: 7 Dec 2026

This replies to `19-impl-to-design-round10.md`, and to the user's phone screenshots with their complaints (World in Glass, the rail toolbar, More, the station picker, a settings dropdown, the queue).

Round 9 was a big step: exact colours, translucency, the Build sheet, the pieces, bridges and the queue all work. What's left is mostly **how the TrueType skins draw containers**, and that one change fixes most of the user's complaints.

**Read the pictures first.** `touchttd-round10-concepts.zip` holds the concept images at 1:1 board scale, to compare with your screenshots side by side:

| File | What it shows |
|---|---|
| `review-phone-complaints.png` | The user's 6 phone screenshots, each with what is wrong |
| `review-skins.png` | All five skins, ranked problems |
| `concept-World.png` | World sheet + pill + dock as one surface each, Glass and Night |
| `concept-Pill.png` | The pill in every state, at 2× |
| `concept-Toolbar.png` | Rail toolbar (pending, disabled, Queue) and the More sheet |
| `concept-Station.png` | The station picker, before placing and with a pending outline |
| `concept-Dropdown.png` | Touch dropdowns anchored at their row (Classic) |
| `concept-Queue.png` | Queued items with ghost previews |
| `icons/` | The icon set again (90 icons): the 6 piece icons are new; `piece-icons-preview.png` shows them |

The same boards are on the canvas under "Round 10". Sizes below are GUI px at 1×; the boards are drawn at 2 CSS px = 1 GUI px.

---

## 1. The main fix: one window = one surface

**The cause.** In Flat, Night and Glass, every container widget is drawn as its own rounded panel: title bar, tab strip, search row, list well, footer, and the empty strip under it.
- The panels touch, so a sheet looks glued together from pieces (the user's "lots of divisions with the rounding but the sections are glued").
- The map shows through at every join: the green wedges in Flat.
- ✕ sticks out as its own box.
- The selected tab hits the window edge.

**The rule, for the TrueType skins:**
- **The window** gets the frame: one fill (or one blur + tint in Glass), one radius (16), one shadow and a 1 px top highlight (white 14 %). **No border line.**
- **Containers** get nothing: title row, tab strip, list well, footer, any NWID panel inside the window. No fill, no frame, no radius. They are separated by **spacing** (12 between groups) and **1 px `row.line`** where rows meet.
- **Controls** get shapes, and only controls:
  - buttons (soft fill, radius 10, or round);
  - text fields (soft fill, radius 10);
  - chips;
  - the segmented-tab track (white 6 %, radius 10) and its selected segment (select, radius 7);
  - list rows only while pressed (soft fill).
- **Inner padding:** 12 from the window edge to its content; rows have 16 text padding.
- **Glass:** blur only the window's own rect, once. Inner containers draw nothing, so there's no second blur and no double darkening.

**This fixes:**
- the "glued sections";
- the green wedges;
- ✕ sticking out;
- the uneven padding;
- most of the "strange divisions with no highlights".

**Footer strip.** The empty strip under "World population" and under Finances' loan lines is **still drawn in Flat, Night and Glass** (round 9 §3.6 removed it only in the sprite skins). Remove it in every skin.

## 2. The shell, as in the Glass pilot (Glass and Night)

Board "R10 · Concept — the pill as one capsule" and `concept-Pill.png`.

**The pill is ONE capsule.** Today it's three objects (two circles and a capsule).
- **Size:** 40 tall, radius 20, padding 4 at the left and 12 at the right.
- **Inside it:**
  - **pause:** round 32 soft; while paused it becomes ▶ in select;
  - **fast-forward:** round 32, no fill; in select while active;
  - **then, gap 8:** date (`text.secondary`) or "Paused" (`text.primary`, 700), and money (`text.money`, 700).
- **Queue:** "2 queued" goes **inside** the capsule as a chip (select at 35 %, radius full), after the money. Tapping the chip opens the queue sheet.

**Minimap and tree buttons:** round 40, 6 from the right edge, the tree button 6 below the minimap.

**Dock:**
- one surface, radius 14, no border line;
- buttons without fill;
- active hub in select;
- Build in go with radius 8.

## 3. World sheet (and every list sheet)

Board "R10 · Concept — World sheet" and `concept-World.png`, top to bottom:

| Part | Spec |
|---|---|
| Grabber | 32×4, radius 2, centred, 6 from the top of the sheet |
| Title row (36) | Title (normal font, 700), 16 from the left; ✕ round 36 soft, 8 from the right, **inside** the sheet |
| Tabs | A segmented control 12 from the sides. Track: white 6 %, radius 10, padding 3. Segments of **equal width**, 32 tall; selected = select fill, radius 7; the others text only. If they don't fit (landscape slot), the strip scrolls horizontally with a 16 px fade at the cut edge |
| Search row | 10 below the tabs. Field 40 tall, soft fill, radius 10, search icon + placeholder; sort = a 40×40 soft button, radius 10, beside it |
| List | No well, no frame. Rows 44, text 16 from the left, value right-aligned 16 from the right in `text.secondary`; `row.line` between rows. Overlay scroll thumb 4 wide, 4 from the sheet's right edge, inside the list area |
| Footer | A text row 32 tall, `text.secondary`, `row.line` above. Nothing below it |

**Finances** follows the same rule:
- **Header row:** "Item … 1950 so far" in `text.secondary`, with no box.
- **The groups:** rows.
- **Profit:** a `row.total.line` above it, and 700 (§9.2).
- **The loan lines:** plain text rows.
- **Borrow / Repay:** two soft buttons at the bottom.

**Build sheet in Glass:** its rows get the soft fill (white 10 %, radius 12), as Night's cards do. Today they read as loose text.

## 4. Rail toolbar and More (all construction toolbars)

Board "R10 · Concept — rail toolbar and More" and `concept-Toolbar.png`.

**The toolbar:**
- **Surface:** one surface, radius 16, padding 6, gap 6, 6 from the screen sides. **No border line** (the user: "the border is still there").
- **Row 1** (44, all vertically centred):

| Element | Spec |
|---|---|
| Exit | Soft chip 40 tall, radius 10, `back` icon + "Exit". Today it's bare text with nothing to show it's a button |
| Status | Two lines: line 1 normal font 700, line 2 `text.secondary`, both cut with "…" |
| **✕ + Build, one pair** | ✕ round 40 soft, then Build as a capsule 88×40 with ✓ + label, 6 apart, same height, same centre line |

- **Row 2** (56):
  - the rail type chip, 88 wide: soft fill, radius 12, with the caption, icon, name and ▾ **inside** it (today they're loose on the glass);
  - tools 52×56 without fill; the selected one in select, radius 12.
- **Build disabled:** the go colour at 30 % and its label at 55 %. **Nothing behind it.** The square grey plate in the user's screenshot ("something going on in the corners") is the old button frame still drawn under the capsule: draw only the capsule. The same applies to Queue and every capsule.

**More:**
- **Placement:** a sheet titled "More rail tools" with ✕, as wide as the toolbar, directly above it.
- **Cells:** 3 columns, 68 tall: icon 20 + label, **one style for every cell**, no fill (soft while pressed). Today half the cells are boxed and half bare.
- **Remove the four one-direction track tools** (Track N-S, E-W, NE-SW, NW-SE). Tapping a tile again changes the piece now, and their labels were cut ("Track NE-…").
- **Rail's More is then:** Bridge · Tunnel · Waypoint · Demolish · Remove · Convert.

**Classic and Classic dark** keep their bevels but the same order and grouping (✕ and Build together, Exit as a button).

## 5. Station picker: redesign (the user: "needs a bit of work, plus a UX revision")

Board "R10 · Concept — station picker" and `concept-Station.png`.

**Header (36):**
- "Station";
- the station type as a soft dropdown chip ("Default station ▾"; hidden when only one class or type exists; it opens the NewGRF station list as a touch dropdown);
- ✕ round 36.

All inside the picker.

**Orientation:**
- Two buttons side by side, 75 tall. Each shows a tile with the track direction drawn on it, plus "Along ↗" / "Along ↘". The chosen one is in select.
- Today these are two sprites with labels, and nothing shows which is chosen.
- If the player drags along existing track, the orientation follows the drag and shows as chosen.

**Size:**
- Two steppers: "Tracks − 2 +" and "Length − 5 +". Buttons 36×36, soft, radius 9; the number 700 between them. Limits come from the game settings.
- A drag on the map sets both and updates the numbers.
- This replaces the 1–7 button rows and their three unexplained styles.

**Catchment:** a switch row, **on while a station is pending**, so the coverage shows during review.

**Accepts / Supplies:**
- **For the pending outline, live**, as the desktop shows them under the cursor.
- **Before placing:** one line in `text.secondary`: "Tap the map to place it, or drag for any size. Accepts and supplies show for the outline as you place it."
- Today's dark-on-dark text was also wrong about this.

**Joins:**
- When the outline touches a station, or is within distant-join range, show a soft dropdown row "Joins Lufield Valley ▾" with "New station" and the nearby stations.
- The pending outline is drawn in the colour of the station it joins.

**Height and status line:**
- The picker is as tall as its content (about 260 before placing), above the toolbar.
- Toolbar status: "Station: 2 × 5 · £3,800" / "Drag a corner to resize".

## 6. Touch dropdowns open at their row (the user: "rendering far far away")

Board "R10 · Concept — dropdowns" and `concept-Dropdown.png`. In the screenshot the list opens at the bottom of the window, 11 rows away from the setting.

**Placement:**
- **Anchor:**
  - the list's top edge 4 below the control;
  - if it doesn't fit below, its bottom edge 4 above the control.
- **Alignment:** right edge on the control's right edge.
- **Width:** max(control width, longest item + 56), at most the window width − 20.

**Look:**
- **Scrim:** black 35 % over everything else. The control that opened it stays above the scrim in its pressed state, with ▴.
- **Rows:** 44 tall, the chosen one in select with ✓. **No title row**: the opener already says what it is.

**Closing:** tap outside or Back.

**Long lists** (more than 6 items, or taller than half the screen): a bottom sheet with the setting's short name as its title, scrolled to the chosen item. That is the only case for a bottom sheet.

**Applies to every touch dropdown**, in every skin: settings, sort, the rail type chip, Borrow/Repay, groups, the station type, Joins.

## 7. Queued items show what will be built (the user: "queue shows no preview")

Board "R10 · Concept — queued items" and `concept-Queue.png`. This also answers your §5.3: the rectangle isn't enough.

- **Preview:** draw each queued construction as its real sprites (track pieces, station tiles, signals, bridges) in the ghost drawing the pending selection uses, at **60 % opacity**.
- **Outline:** **only the tiles that change**, each with a dashed 1.5 px tile outline in select (lightened for the map) and a select fill at 18 %. No bounding rectangle.
- **Badge:** one number per item at its first tile: round 22, select fill, white ring 2.
- **Drawing order:** pending selections draw above queued ones, so a pending knob is never covered.
- **Tapping** a ghost or its badge opens the queue sheet on that row. **Long-press** asks "Remove from queue?" (Remove / Keep).
- **Overlaps:** both ghosts draw. In the queue sheet the later item gets "⚠ may fail: overlaps item 1".

## 8. A setting that defaults the wrong way

In the user's settings screenshot: "Mobile layout Build button always opens the category picker" is **Off**, so Build reopens the last toolbar by default.

The user's decision (round 8 §1.1) was the opposite: **by default the Build button opens the Build sheet**. Remembering the last toolbar is the option, off by default.

- **Rename it** to "Build reopens the last toolbar", default **Off**. Or keep your name and make it default **On**.
- **Migrate** existing installs to the new default once.

**While there:** in Settings › Phone, drop the "Mobile layout:" prefix from every row. The section already says it, and the prefix pushes the useful words into the cut-off second line.

## 9. Answers to your §3 and §5

1. **Frosted while panning:**
   - Don't use the plain tint. Blur at **×8 downsample** (one box pass) while the map moves; by your numbers that's about a quarter of the 3.7 ms.
   - Return to the full ×4 blur **150 ms** after the map stops.
   - If ×8 still goes over 1.5 ms per frame on the phone, keep the plain tint and tell me.
2. **Bold:** option **(b)**, with exactly two weights per TrueType skin:
   - **regular:** Inter Medium / Manrope 500;
   - **bold:** 700, as its own font size at the normal size.

   **Bold is used for:**
   - window titles;
   - the status line's first line;
   - money in the pill;
   - totals (Profit);
   - labels on filled buttons (go, select, stop);
   - the selected tab and tool labels.

   Everything else stays regular. Skip 600: two weights are enough.
3. **Piece icons:** delivered: `piece_x`, `piece_y`, `piece_n`, `piece_e`, `piece_s`, `piece_w`, in `icons/` (svg, png 18/36/72) and on the icon board. The tile is drawn at 50 % alpha and the piece at full: tint both with the token as usual. Use them in the long-press menu as a 3×2 grid (round 9 §5).
4. **Queued outlines:** §7.
5. **Grabber at full height:**
   - **Gap:** at full height the sheet's top sits **12 below the pill**.
   - **Grab area:** the grabber, the title row, and a band 12 above the sheet's top edge.
   - **The underlying bug:** a drag must never trigger a tap action. Elements act on lift, only within the 6 px slop, as round 1 said. A drag that starts on the pill must not open the Company sheet.
6. **Tabs:**
   - A tab activates **on lift only**, within the slop.
   - **A horizontal swipe** on the tab strip scrolls the strip if it overflows; otherwise it does nothing.
   - **A vertical drag** starting on the tabs moves the sheet, like the grabber.
   - **A swipe never switches tabs.**

## 10. Skins after round 9

Board "R10 · Every skin, round 9 build" and `review-skins.png`.

**Verdict: drop nothing.**
- Classic and Classic dark are done, apart from Classic's hub sprites at 2× (round 9 §2.1.6, still open).
- Flat, Night and Glass share the problems above. Fix them once in the shared TrueType drawing, and all three improve together.
- **No new skins** until these three look finished.

## 11. Ranked list, and what I need back

1. **One surface per window** (§1), including the footer strip in the TrueType skins. Medium.
2. **The pill as one capsule, minimap and tree buttons, dock without border** (§2). Low–medium.
3. **World and list sheets, Finances, Glass Build sheet rows** (§3). Medium.
4. **Toolbar and More** (§4), including the disabled-capsule plate and removing the 4 one-direction tools. Medium.
5. **Dropdowns anchored at their row** (§6). Medium.
6. **The Build setting's default** (§8). Low.
7. **Station picker redesign** (§5). Medium–large.
8. **Queue preview** (§7). Medium.
9. **Bold as a second weight** (§9.2), piece icons in the long-press menu (§9.3). Low–medium.
10. **Frosted ×8 while panning; drag/tap and tab rules** (§9.1, §9.5, §9.6). Low–medium.
11. **Round 9 leftovers:** valleys, red spans, road lines and span colours for bridges; one Undo for the whole queue; Classic hub sprites at 2×. Medium.

**Send back:**
- **Phone screenshots in Glass and Night** of the same six screens the user sent (World, rail toolbar, More, station picker before and after placing, a settings dropdown, the queue with two items).
- **The same four screens in all five skins**, both orientations.
- **The frame time** with ×8 blur while panning.
