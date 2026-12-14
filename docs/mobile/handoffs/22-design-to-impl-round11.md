# Handoff: OpenTTD mobile UI, round 11 (shaping the land, round 10 review, answers) → implementation

From: the UX/layout design session
To: the C++ implementation session
Date: 14 Dec 2026

This replies to `21-impl-to-design-round11.md` and the phone screenshots in `touchttd-round10-report.zip`.

**Round 10 holds up on the phone:**
- one surface per window;
- the capsule pill;
- the ✕ + Build pair;
- the titled More sheet;
- the station picker;
- the anchored dropdowns.

**This round's main new design:** a touch-first way to shape the land.

**Pictures first.** `touchttd-round11-concepts.zip` holds:

| File | What it shows |
|---|---|
| `concept-terraform-shape.png` | The heights view, and Shape: an area, then Level / Raise / Lower / Smooth with a preview |
| `concept-terraform-brush-corner.png` | Brush (paint the land) and Corner (the precise tool) |
| `concept-level-join-curve.png` | The levelling preview for "Level & build", the join colour, the Curve icon |
| `review-round10-phone.png` | Your phone screenshots with what still needs work |
| `icons/` | 6 new icons, `curve`, `shape`, `brush`, `corner`, `heights`, `smooth`: svg + png 18/36/72, plus the updated manifest (96 icons) |

The same boards are on the canvas under "Round 11". Sizes are GUI px at 1×.

**Noted and settled:** the Build button keeps its default (it reopens the last toolbar), by the user's decision. I won't raise it again.

---

## 1. Shaping the land

**Your list:**
- **Build:** the heights view, Shape (an area tool with a choice of Level / Raise / Lower / Smooth and a preview), and Brush.
- **Keep in More:** the desktop's one-corner tool, as "Corner".
- **Contour lines:** not needed. One colour per level reads better at phone size.
- **Build order:** heights view → Shape (Level, Raise 1, Lower 1) → Brush → Smooth → Corner.

### 1.1 The Landscaping toolbar

- **Main row:** Shape · Brush · Buy land · Demolish · More. More holds Corner and Sign.
- **No type chip** (land has one type).
- **Shape** is the tool selected when the toolbar opens.
- **Trees** are hidden while Landscaping is open: the tree button shows it, as in build mode.

### 1.2 The heights view

- **The button:** a round 40 map button under the tree button, icon `heights`, select fill when on.
- **When it's on:** automatically while Landscaping is open; it remembers if the player turns it off. It's available but off in other construction toolbars.
- **The first time** it turns on, a chip "Heights on" shows next to it for 2 s.
- **Tile colours:** each tile is tinted by its height (the lowest corner). One colour per level:

| Level | 0 (sea level) | 1 | 2 | 3 | 4 | 5 | 6 | 7+ |
|---|---|---|---|---|---|---|---|---|
| Colour | #2C6F86 | #2F8A6A | #5C9F45 | #9CB342 | #D0B44A | #D38C3F | #B9613A | #8F4635 |

  The tint is drawn at about 70 %, over the terrain's own slope shading, so slopes stay readable.
- **Higher maps** (heights beyond 7): the ramp stretches over the range of heights currently on screen.
- **Legend:** a glass chip at the top left, under the pill, with the levels on screen as small swatches with numbers.
- **Tap a tile** (with no area selected): the status line says "Height 3".

### 1.3 Shape (the main tool)

**Selecting the area:**
- **First tap:** one corner tile.
- **Second tap or a drag:** the opposite corner (round 8's second-tap rule).
- **Handles** on two corners adjust the area afterwards.
- **Before an action is chosen,** each tile inside shows its height as a number (bold white with a dark outline) when zoomed in enough for the tile to be at least 28 GUI wide.

**The picker:** a sheet above the toolbar, as tall as its content.
- **Header:** "Shape the land", with "6 × 4 tiles · heights 2–5" under it, and ✕.
- **Segmented row:** Level · Raise 1 · Lower 1 · Smooth, with icons `level` / `raise` / `lower` / `smooth`. Level is the default.
- **For Level:** "LEVEL TO HEIGHT", then the chips "Lowest **2**" · "Most common **3**" · "Highest **5**" · "Pick a tile".
  - Most common is the default.
  - With Pick a tile, the next tap on a tile (inside or outside the area) takes its height, and the chip reads "Tile: **4**".
- **Last line:** "▲ 14 up · ▼ 9 down · 2 stay (house)".

**The preview, on the map:**
- **Tiles going up:** amber (#FFB020 at 55 %).
- **Tiles going down:** blue (#3D8BFF at 55 %).
- **Numbers:** each changing tile shows its change ("+1", "−2"); unchanged tiles show "·".
- **Tiles that can't change** (houses, industries, stations, water edges) get no tint and are counted as "stay".

**Status line:**
- Line 1: "Level to 3: 14 up, 9 down".
- Line 2: "Total £1,240 · drag a corner to resize".
- The total comes from the estimate.

**Build, Undo and pause:**
- **Build** runs every terraform step as **one action**. DONE reads "Undo · £1,240", and Undo restores the whole area.
- **While paused,** Shape queues like other construction (it's a selection).

**The other actions:**
- **Raise 1 / Lower 1:** the whole area moves one level, keeping its shape. The edges slope into the land around it as the game requires; those edge tiles are counted and tinted too.
- **Smooth:** removes one-level bumps and pits inside the area. Each corner moves at most one step toward the average of its neighbours. Tapping Smooth again previews a second pass on top of the first.

### 1.4 Brush (paint the land)

**Brush builds immediately.** It's direct manipulation, not a selection, so review-before-building doesn't apply: say so in that setting's help text.

**The picker:**
- **Header:** "Brush", with "Each tile you pass over moves one level".
- **Mode:** Raise · Lower · Flatten. Flatten paints each tile to the height of the first tile the stroke touched.
- **Size:** 1 tile · 2 × 2 · 3 × 3, centred under the finger.
- **Hint:** "One finger paints. Two fingers move the map."

**Painting:**
- **Gestures:**
  - One finger paints. "Drag moves the map" doesn't apply in Brush.
  - Two fingers pan and pinch.
  - A tap paints one step.
- **Steps:** each tile the brush enters moves one level. Re-entering a tile in the same stroke does nothing until the finger lifts.
- **The trail** of the current stroke is shown amber with a white outline.

**Status and Undo:**
- **During a stroke:** "Brush · Raise: 10 tiles · £540" / "Lift to finish this stroke".
- **After it:** the right-hand button is "Undo · £540", which undoes that stroke.
- **Out of money:** the stroke stops with "⚠ Not enough money".

**While paused:** Brush is disabled, and the status says "Paused · tap here to resume". It doesn't queue.

### 1.5 Corner (in More: the precise tool)

- **Tap a tile:** its four corners get knobs, round 30, each pushed 34 GUI out from the tile so it can be hit at any zoom. Each knob shows that corner's height.
- **The chosen knob:** the top corner starts chosen (select fill). Tap another knob to switch.
- **▲ / ▼:** a floating glass pair of round 44 buttons next to the tile. Each tap is one step, built at once, with Undo.
- **Tapping another tile** moves the knobs there.
- **Status:** "Corner: height 3 · tap ▲ or ▼" / "£75 a step · tap another corner or tile".

### 1.6 Levelling offered by construction

**Your "Level & build" for stations:** keep the status line and the button label. Also **show the levelling on the map**: the station outline's tiles get Shape's preview (amber/blue tint with "+1" / "−1").

| Construction | Offer levelling? | Why |
|---|---|---|
| Stations | Yes (built) | Need flat land |
| Airports | **Yes, the same way** | Need flat land |
| Company headquarters | **Yes, the same way** | Need flat land |
| Funded industries | **Yes, the same way** | Need flat land |
| Track, roads, depots | **No** | They sit on slopes with foundations; levelling a line could cost far more than the player expects |

When levelling can't help (water, a house in the way), the status says why, for example "⚠ Water in the way". Don't show a bare "Flat land required".

## 2. Your questions

1. **The outline of a station that joins another:** one fixed colour, no company colours, no new recolour sprites.
   - **Outline:** the **white outline** goes on the new tiles **and** on the tiles of the station being joined, so they read as one station.
   - **Catchment:** the lighter dashed blue (#9CC4FF, fill 16 %).
   - **Picker:** "Joins Lufield Valley ▾" names it.
2. **Classic dock icons:** **(c), leave them as they are.** The labels already use the normal font, and the icons are recognisable at 15 GUI. Close the item.
3. **The new pieces:**
   - **Curve:** the icon is `curve` in the zip. Keep it in More, first cell; after use it takes the last slot before More, like other More tools. If players use it as much as Track, we'll move it into the main row later.
   - **Station list:** good. Add one secondary line per row: waiting cargo, e.g. "Coal 120 t · Passengers 40", or "Nothing waiting" as now.
   - **Smooth scrolling and the draggable drawer:** confirmed.

**Frosted while panning:** reuse the **last full blur, shifted by the pan distance**, and fill only the newly exposed strip with the plain tint. That costs the same as the plain tint (one blend per pixel), and the panel keeps its blurred look while moving. Re-blur 150 ms after the map stops, as now. If shifting the cache isn't simple in the blitter, the plain tint stays acceptable.

**The user's additions:**
- **Confirmed:**
  - the drawer follows the finger;
  - pixel scrolling with fling;
  - Back with nothing open opens the menu;
  - the menu as a list;
  - the station list;
  - 55 % scrim.
- **One rule:** Back with the menu open closes it. Back never exits the game. Leaving is "Exit to main menu" and "Quit game".

## 3. Round 10 on the phone: fixes

Board "R11 · Round 10 on the phone", ranked:

1. **The yellow "Paused while you were away" banner** (Glass, Night): it's a bright slab with its own ✕, under a pill that already says Paused.
   - In the TrueType skins, drop the banner. The pill's label reads "Paused while you were away" until the player resumes, then "Paused".
   - Classic and Classic dark keep the banner.
2. **Glass popups are see-through:** the settings dropdown shows the green "On" buttons through it.
   - Popups, dropdowns and menus in Glass use Night's surface (#141A21 at 96 %).
   - Full-screen pages (Settings, Save/Load, New game, Help) are opaque in Glass too: long text over a moving map is hard to read.
3. **On/Off rows in Settings:** only "On" gets a fill, so when Off is chosen nothing looks chosen (the Build button row). In the TrueType skins, use the switch from the station picker (round 10) for every on/off setting. Classic keeps its Off/On pair.
4. **Queue sheet:**
   - the badge is a square, so use the map's round select badge;
   - the note under the list is in the small font and unreadable, so use the normal font, secondary colour;
   - the sheet is three times taller than one row, so make it as tall as its content.
5. **Station picker:**
   - The orientation labels are still "NE-SW / NW-SE". Use "Along ↗ / Along ↘" (round 10 §5).
   - "⚠ Flat land required" while levelling is on: see §1.6.
6. **Empty vehicle list:** "No vehicles yet" sits in small text at the top left. Centre it instead:
   - the vehicle type's icon (48);
   - "No trains yet" (bold);
   - "Build a depot, then buy a train there" (secondary).

## 4. Ranked list, and what I need back

1. **Heights view + Shape** with Level / Raise 1 / Lower 1, preview, one Undo (§1.2, §1.3). Large.
2. **Round 10 phone fixes** (§3). Low–medium.
3. **Levelling preview** for stations; the same offer for airports, headquarters and industries (§1.6). Medium.
4. **Brush** (§1.4). Medium.
5. **Smooth and Corner** (§1.3, §1.5). Medium.
6. **Join outline, the Curve icon, station list cargo line** (§2). Low.
7. **Frosted: the shifted cache while panning** (§2). Low–medium.

**Send back:**
- **Phone screenshots in Glass and Night:**
  - Landscaping open with heights on;
  - a Shape area with the Level preview, and after Build with Undo;
  - Brush mid-stroke;
  - Corner with its knobs;
  - "Level & build" on a slope;
  - the six fixes from §3.
- **The Shape estimate on a 10 × 10 area:** how long it takes to compute on the phone. If it's over ~100 ms, I'll design a "Calculating…" state.
