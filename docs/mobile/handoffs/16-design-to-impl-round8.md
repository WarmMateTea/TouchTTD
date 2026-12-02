# Handoff: OpenTTD mobile UI, round 8 (choosing what to build, the vehicle window, Glass and Night, icons) → implementation

From: the UX/layout design session
To: the C++ implementation session
Date: 2 Dec 2026

This replies to `15-impl-to-design-round8.md`, plus the user's phone screenshots of the vehicle window. The user reviewed my proposals on the canvas and picked the directions below. Contents:
1. Choosing what to build: the Build sheet, the labelled toolbar, second-tap laying
2. New setting: tapping the map closes panels
3. The vehicle window, mobile first
4. Glass and Night
5. Tables and scrolling in the skins
6. The mono icon sheet (delivered)
7. Answers to your §5 and smaller fixes
8. Ranked list, and what I need back

Canvas boards (section "Round 8"):
- `R8 · Build A`: landscape and portrait
- `R8 · Build C`: the Build sheet
- `R8 · Vehicle window today`: the 10 problems
- `R8 · Vehicles A` and `R8 · Vehicles C`
- `R8 · Glass — what is wrong` and `R8 · Glass — today vs Frosted vs Night`
- `R8 · Glass and Night — shell`
- `R8 · Mono icon sheet`

The Build B and Vehicles B boards show the options that were not chosen.

Sizes are GUI px at 1×, as before.

---

## 1. Choosing what to build

**The user's decision:** the labelled toolbar (Build A), reached through a Build sheet that lists every type (Build C).

### 1.1 The Build sheet (replaces the Build flyout from round 2)

**Where it opens:**
- **Portrait:** a bottom sheet from under the pill to the dock.
- **Landscape:** the sheet slot.

**What it contains:**
- **Title:** "What do you want to build?" with ✕.
- **Sections:**
  - "Rail": one tile per available rail type.
  - "Road and tram": the road types, then the tram types.
  - "Water": canals, locks, docks.
  - "Air": airports.
  - "Land": landscaping, trees, signs.

  Only list types the desktop's dropdowns would list for this year. A NewGRF type shows its own name and its toolbar icon.
- **Tiles:**
  - 4 per row in portrait, 3 per row in landscape; about 84×56 each.
  - Contents: the type's icon (24), then its name (normal font, at most 2 lines).
- **The last type used** is highlighted (`select`), so tapping it again is one tap from the dock.
- **Tapping a tile** closes the sheet and opens that type's toolbar.

**New setting (Settings › Phone): "Build reopens the last toolbar". Off by default.**
- **Off:** the Build button opens the sheet, with the last type highlighted.
- **On:** the Build button reopens the last toolbar with the type that was last used. This is today's behaviour.
- **This changes round 1's default.** Round 1 had "reopen the last toolbar" on.

### 1.2 The toolbar: rail type chip and labelled tools

The same pattern applies to every category (rail, road, tram, water, air, land).

**The type chip:**
- Width 100 in landscape, 76 in portrait.
- New token `chip.bg`:
  - Classic: tan #C9C2A8 with a bevel;
  - Slate and Flat: `button.bg.pressed`;
  - Glass and Night: a soft fill.

  It must not look like a tool.
- Contents: "RAIL TYPE" / "ROAD TYPE" / "TRAM TYPE" in the small font (`text.secondary`), the type's icon and name (normal font), and ▾.
- **Tap:** a touch dropdown (a bottom sheet in portrait, an anchored list in landscape), with rows 52 tall: icon · name · one line on what runs on it.
  - Railway: "Steam and diesel trains"
  - Electrified railway: "Every train on Railway, plus electric trains"
  - Monorail: "Monorail trains only"
  - Maglev: "Maglev trains only"
  - Road types and NewGRF types: the name only.
- **The dropdown's last row** is "Something else…", which opens the Build sheet. That's how you change category from inside a toolbar in portrait (the dock is hidden there).
- Categories with only one type (water, air, land) show no chip.

**Tools:**
- **Cell:** 46 wide × 56 tall in landscape; equal widths in portrait (4 tools + More, about 52 wide).
- **Contents:** icon 18 on top, then a label in the small font, the same as the hub labels.
- **Icons:**
  - Classic and Slate draw the existing sprite at the next zoom level up (2× today's size).
  - Flat, Glass and Night use the mono icon sheet (§6).
- **Selected tool:** `select.bg` / `select.text`.
- **How many tools are shown:** as many as fit while the status line keeps at least 140 GUI in landscape. The rest go behind More. Portrait shows 4 plus More.
- **More:** opens a sheet with a grid of the remaining tools (4 columns, 68×68 cells, icon 24 + label). The last tool picked from More takes the last slot before More until the toolbar closes.
- **Order per category** (same tools as today, just this order):

| Category | Shown first | Behind More |
|---|---|---|
| Rail | Track · Station · Signals · Depot · Bridge · Tunnel · Demolish | Waypoint · Remove · Convert · the four one-direction track pieces |
| Road | Road · Bus stop · Lorry stop · Depot · Bridge · Tunnel · Demolish | One way · Remove · Convert |
| Tram | Tram track · Tram stop · Depot · Bridge · Tunnel · Demolish | Remove · Convert |
| Water | Canal · Lock · Dock · Ship depot · Buoy · Aqueduct · Demolish | (river in the scenario editor) |
| Air | Airport · Demolish | – |
| Land | Raise · Lower · Level · Buy land · Trees · Sign · Demolish | – |

**Layout:**
- **Landscape** (one row, 60 tall): [type chip] [separator] [tools … More] [status, fills the rest] [✕ 40] [Build 70].
- **Portrait** (two rows):
  - Row 1, 44 tall: [Exit 48] [status] [✕ 40] [Build 66].
  - Row 2, 56 tall: [type chip] [tools + More].

**Status line:** it always names the tool:
- "Track: tap to start"
- "Track: 1 tile · £120. Tap the other end"
- "Track: 8 tiles · £1,980"
- "Signals: 5 signals, every 2 tiles · £x"

### 1.3 Second-tap laying (the user's decision, as you described it)

Applies to every drag-line tool: track, road, tram, canal, and area tools such as Level and Demolish.

**First tap:**
- The first end is placed with its handle.
- Status: "<Tool>: 1 tile · £x. Tap the other end".

**Second tap:**
- If the two tiles make a valid selection for the tool (track: straight or diagonal; area tools: any rectangle), the tap becomes the other end. The selection is then pending as usual.
- If not, the first end moves to the tapped tile. Give the same light haptic tick as a long-press, so the move is noticeable.

**Dragging:**
- Dragging a handle always works.
- With "Dragging in build mode moves the map" on, dragging elsewhere pans.

**Once a selection is pending**, a tap on the map:
- **On a handle:** grabs it.
- **Anywhere else:** pans or does nothing. It must not start a new selection while a pending one is still showing; ✕ or Build come first.

## 2. New setting: "Tap the map to close panels" (Settings › Phone, on by default)

**The principle:** a single tap on the map that would do nothing else closes the panel you're looking at. Pans and pinches never close anything.
- **The closing tap is used up:** it doesn't also select a tile.
- **One tap closes one level:** an open ⋯ menu first, then the sheet.

**Closes:**

| Panel | Notes |
|---|---|
| Hub sheets: World, Vehicles, Company, in the sheet slot or bottom sheet | Only when **no construction tool is active and nothing is pending** |
| Information windows: town, station, industry, vehicle (incl. the C card), land info, infrastructure, performance rating, graphs, story book | |
| Newspaper, message history, the chat sheet | Chat: if the keyboard is up, the first tap only hides the keyboard |
| Menu flyout, ⋯ menus, touch dropdowns, tooltips | These already close on an outside tap and keep doing so even with the setting off |

**A tap on a map object that opens its own window** (a vehicle, station, town or industry) still opens that window in the slot. It does not just close the current one.

**Never closes** (the map tap belongs to something else, or the panel needs an answer):
- Anything while a construction tool is active or a selection is pending. Map taps belong to the tool, and its pickers (station, signals, airport, trees, Fund industry) belong to the tool too; ✕ closes them.
- The vehicle window while "adding stops" is on. Taps add stops.
- Dialogs: confirmations, text input, the refused-join dialog, error dialogs that need an answer. An outside tap does nothing.
- Full-screen screens: Settings, Save/Load, New game, Online content, Help.

**Setting off:** only ✕, ‹ and Android's Back close panels. This was the behaviour until now.

## 3. The vehicle window, mobile first

**The user's decision:** one page per vehicle (Vehicles A). When you tap a vehicle on the map in portrait, it opens first as a short card that leaves the map visible (Vehicles C). The problems this fixes are pinned on the board "R8 · Vehicle window today":
- five stacked header rows;
- two ✕ buttons and no ‹ back;
- type tabs inside a train;
- footer buttons cut off by the dock;
- a scroll inside a scroll;
- a ⋯ menu floating over the map.

### 3.1 The list (Vehicles hub, one level up)

- **Header (44):** "Vehicles" · ✕.
- **Type tabs (44):** Trains n · Road n · Ships n · Aircraft n, with counts. They exist **only at this level**.
- **Filters (40):** [All groups ▾] [Sort: Profit ▾].
- **Rows (56):**
  - left: a strip of the vehicle's sprites (one row, "+n" if it overflows), then the name (bold), then a status line;
  - status examples: "Heading to Lufield Valley · 58 km/h", "Loading at …", or "Stopped in depot" in `text.negative`;
  - right: profit this year (`text.money` or `text.negative`) over "this year".
- **Footer (48, pinned above the dock):**
  - "Manage groups";
  - "+ New train". This opens the list of your train depots; tap one to open its depot window. Hide it if you have no depot of that type.

### 3.2 The vehicle page

**Placement:**
- Portrait: a full sheet, from under the pill to the dock.
- Landscape: the sheet slot.
- The hub title bar and the type tabs are **hidden** on this page.

**Header (44), one row:**
- **[‹ Trains, 75]:** returns to the list. The label names the list it came from (Trains, or the group's name).
- **[Name, fills the rest]:** with the rename icon; tapping it opens the rename dialog.
- **[⋯ 40]**.
- **[✕ 40]:** closes the sheet.

**Summary block (about 86, always visible, does not scroll):**
- **Left:**
  - the sprite strip;
  - "Heading to Lufield Valley" (normal font, bold);
  - "58 km/h · this year −£375 · last year £0".
- **Right column:**
  - **Stop/Start (80×40):** `stop` when running, `go` when stopped.
  - **Follow (80×32):** "Follow: On/Off". It centres the map on the vehicle and keeps it there (the existing follow-vehicle viewport mode).
- **Status line text** follows today's vehicle status string, cut to one line: Heading to / Loading at / Stopped / Broken down / Waiting for free path, etc.

**Tabs (44):** Overview · Orders · Timetable.
- The selected tab uses `select.bg` / `select.text` in every skin. **In Classic that is a dark fill (#3A3A3A) with white text**, not the lighter grey. The same goes for the hub tabs.
- **Details is gone:** its content is in Overview.

**Content:** **one** scroll area below the tabs. No scrollbar inside a scroll area anywhere.

**Overview rows:**

| Row | Height | Content |
|---|---|---|
| Vehicles | 52 | "1 engine, 4 wagons" / "Coal · 80 t capacity, 0 t loaded" · [+ Add] (enabled only when it is stopped in a depot, as today). Tap the row: the vehicle cells expand (round 5 cells with the Sell/Refit/Details menu) |
| Service | 52 | "Service every 150 days" / "Last service 2 months ago" · [−] [+] |
| Reliability | 48 | "Reliability 75 %" / "0 breakdowns since service" · bar (`go` colour on `inset.bg`) |
| Age | 48 | "Age 0 of 15 years" / "Built 1950 · value £4,312" |
| Group | 48 | "Group" / "Ungrouped trains" · › opens the group list (✓ on the current group, "+ New group"), with ‹ back |
| Engine details | 48 | "<engine name> and wagons" / "Max speed · power · weight · running cost" · › opens the per-vehicle detail blocks from round 5 |

**Footer per tab** (48, pinned above the dock, never cut off):
- **Orders:** [+ Add stops] (2/3 of the width) · [Skip to…] (1/3).
- **Timetable:** [Autofill: Off] · [Start: running ▾] · [More ›].
- **Overview:** no footer.

**⋯:**
- A bottom sheet in portrait, an anchored list in landscape, titled with the vehicle's name.
- Rows: Show on map · Send to depot · Service at depot · Clone · Refit · Sell… (`stop` text; it asks for confirmation).
- Rename and grouping are no longer in this menu.

### 3.3 Orders tab: rows and dragging (your §4.5)

**Row (52):**
- [grip 28: the `grip` icon]
- [number badge 18 (a round badge with the order number)]
- [name (bold) / its options, two lines, fills the rest]
- [⋯ 36]

**The current order:** a 4 px bar on the left in `select.bg` and a "NOW" chip after the name. The tiny ▸ goes.

**Dragging:**
- **From the grip:** starts immediately.
- **From anywhere else on the row:** starts after a long-press (with the haptic tick).
- **The lifted row:**
  - follows the finger vertically, drawn on top with a shadow (a darker 2 px edge is enough);
  - offset so the grip stays under the finger.
- **The drop position:** the rows move aside, and an empty slot with a dashed outline (or the inset style) shows where the order will land.
- **Auto-scroll:** within 32 of the top or bottom edge of the list.
- **Releasing:** outside the list cancels; release on the slot moves the order.
- **No buttons for moving orders:** the ⋯ menu keeps the order's own options.

### 3.4 The card when tapping a vehicle on the map (portrait only)

- **A half sheet (about 260):** header and summary block as in §3.2, then three summary buttons (each about 120×56):
  - **Orders:** "3 stops".
  - **Timetable:** "not set", "on time" or "5 days late".
  - **Details:** "75 % · 0 yrs". This opens Overview.

  Below them, a grabber.
- **Opening the full page:** tapping a summary button, or dragging the sheet up, opens the full page on that tab.
- **Follow** is on when the card opens from the map.
- **Opened from the list**, a vehicle goes straight to the full page.
- **Landscape has no card:** the side panel shows the full page, and the map is visible anyway.

## 4. Glass and Night

### 4.1 Shell parts kept from the Glass pilot, in both Glass and Night

The user liked the pilot's left rail, top pill, minimap button, blue selected tool and round green Build button. Both skins keep them. The board "R8 · Glass and Night — shell" draws them. Classic, Slate and Flat keep today's docked chrome.

| Element | Spec (GUI px) |
|---|---|
| Hub rail (landscape) | Floats 6 from the left, top and bottom edges (after the safe area). Width 44, radius 11, padding 4, gap 3. Buttons have no fill: icon 18 + label (small font). Active hub: `select` fill, radius 7. **Build** at the bottom: `go` fill, radius 7, 36×44 |
| Dock (portrait) | A floating bar 6 from the sides and above the gesture inset, 46 tall, radius 12. Buttons have no fill; active hub `select`; Build `go`, radius 8 |
| Pill | A capsule (radius = half the height), 36 tall. Pause and fast-forward are round 28 buttons. Date (`text.secondary`) and money (`text.money`) on **one line**, side by side, gap 7, padding right 11 |
| Minimap | Its own round button, 36×36 |
| Construction toolbar | Floats 6 from the edges, radius 12 (two rows in portrait). The selected tool is `select` with radius 7. Other tools have no fill. The type chip and ✕ sit on a soft fill. **Build** is a capsule (radius 18), 66×36, `go` fill, the ✓ icon + "Build" |
| Map handles | Round knobs: white, with a 3 px ring in `select.bg` (Glass and Night only) |

**Colour change from the pilot, deliberately:**
- **Green:** white text on the pilot's green (#2FB36B) only reaches 2.7:1. **Keep the bright green and make its text and icon dark (#06210F, 7:1).**
- **Blue:** the pilot's blue (#3D8BFF) with white text reaches only 3.3:1. Use **#2F6FE0** (4.7:1); it looks almost the same.

### 4.2 Night (new skin, opaque)

**What it is:**
- The same shapes and font (Manrope) as Glass, with opaque panels.
- It works on today's palette path; corners are aliased until §4.3 (b) lands. That's acceptable for testing.
- It joins the "Interface style" dropdown: Classic · Slate · Flat · Night · Glass (preview).

| Token | Night | Glass (Frosted target) |
|---|---|---|
| `panel.bg` | #141A21 | #121820 at 62 % over the **blurred** map |
| `panel.edge` | #2C3644 | #FFFFFF at 18 % (and a 1 px top line at 18 %) |
| `title.bg` / `title.text` | #10151B / #EEF2F7 | same as the panel (no separate band) / #F1F4F8 |
| `button.bg` / `.pressed` | #222A35 / #2C3644 | white 10 % / 18 % |
| `button.text` / `.disabled` | #EEF2F7 / #6B778A | #F1F4F8 / #8C98A8 |
| `select.bg` / `select.text` | #2F6FE0 / #FFFFFF | same |
| `go.bg` / `go.text` | #2FB36B / #06210F | same |
| `stop.bg` / `stop.text` | #C93C3C / #FFFFFF | same |
| `chip.bg` | #222A35 | white 10 % |
| `text.primary` / `.secondary` | #EEF2F7 / #9AA6B5 | #F1F4F8 / #B4BFCC |
| `text.money` / `.negative` / `.warning` | #FFD34D / #FF8A80 / #FFB020 | same |
| `inset.bg` / `inset.text` | #10151B / #EEF2F7 | black 25 % / #F1F4F8 |
| `row.line` / `row.highlight` / `row.total.line` (§5) | #222A35 / #1C2A40 / #3A4658 | white 8 % / white 12 % / white 35 % |
| `banner.news` / `.error` / `.tip` | #FFD34D on #17130A text / #C93C3C / #2F6FE0 | same |
| radius (panels / buttons) | 12 / 7 | 12 / 7 |
| icons, font | mono, Manrope 500 (700 for labels on `go`/`select`) | same |

On the palette path, use your rules from round 8 §3 for Night: nearest palette entry, neutral tokens no more saturated, text-bearing fills ≥ 4.5:1. Send me the table again.

### 4.3 Frosted Glass: how big is it? Please estimate before building

The user wants to know the scope before committing. The look needs these pieces. **(a) and (b) also serve Night** (exact colours, smooth corners), so they're worth doing either way.

| # | Piece | What it means |
|---|---|---|
| a | **32 bpp fills and text colours** | Tokens drawn as exact RGB(A), not snapped to the palette. Needs the 32 bpp blitter on Android; which one runs there today? |
| b | **Smooth rounded corners and capsules** | Anti-aliased corners (alpha coverage at the edge) for panels, buttons, the pill and the Build capsule |
| c | **The map under panels without signs** | Draw the viewport region under each Glass panel with town, station and sign labels switched off. Fixes the text-behind-text problem now, even before blur |
| d | **Blur + tint** | Per Glass panel rect: take the map pixels from (c), downsample ×4, two box-blur passes, upsample, fill #121820 at 62 %. 1 px edge and top line on top |
| e | **When to refresh** | Cache (d) per panel. Rebuild when the map scrolls or zooms, at most once per frame. While the map only animates (vehicles moving), refresh at most every 100 ms: blurred content hides the lag |
| f | **Performance** | Target < 2 ms per frame for (c)–(e) on the phone at 300 % |

**Please send back:**
- a rough size for each piece (small / medium / large, or days);
- the blitter that runs on Android;
- if you can, a quick prototype of (c) + (d) on one panel with a frame-time number from the phone.

**Until then, Glass (preview) gets:**
- (c);
- the token values above, through the palette rules;
- the §4.1 shell.

With those, its translucency works on the darkening path.

### 4.4 Glass problems to fix regardless

From the board "R8 · Glass — what is wrong":
- No map text under panels (4.3 c).
- The Profit total row and other unskinned rows (§5).
- **No pixel-font symbols** (▸ ▾ ✕ ⋯ arrows) next to Manrope: use the mono icons (§6) in Flat, Glass and Night.
- **Hub labels:** Manrope at weight 600 minimum.
- **Shapes:** no rounded buttons inside square sheets that run to the screen edge. In Glass and Night, sheets float with radius 12 (portrait bottom sheets: radius 12 on the top corners, 6 from the sides).

## 5. Tables and scrolling in the skins (your §4.3)

**Applies to:** finances, infrastructure, league, station lists, vehicle lists, the performance rating, and any multi-column list. New tokens per skin:

| Token | Classic | Slate | Flat | Night | Glass |
|---|---|---|---|---|---|
| `row.line` (1 px between rows) | – (keeps bevelled rows) | #2B3442 | #E1E5EA | #222A35 | white 8 % |
| `row.highlight` (current/selected row) | `button.bg.pressed` | #2B3442 | #EAF2FF | #1C2A40 | white 12 % |
| `row.total.line` (1 px above a total) | – | #4A5568 | #9AA3AF | #3A4658 | white 35 % |

- **List well:** `inset.bg` with the skin's radius and 1 px `panel.edge`, inset 4 from the sheet's sides. Classic keeps its bevelled well.
- **Header row:** 28 tall, `text.secondary`, no band.
- **Total row (Profit etc.):**
  - In skins: **no band**. A `row.total.line` above it, text in `text.primary` with bold weight (TTF skins) or the normal font (sprite skins).
  - Negative values stay in `text.negative`.
  - In Classic the band stays, but it uses `button.bg.pressed` with `text.primary`, so red stays readable on it.
- **Numbers:** right-aligned in fixed columns. Each column's width comes from its widest value, and units go in the header ("£", "%"), not repeated per row.
- **Scrollbar:**
  - **Slate, Flat, Night, Glass:** an overlay thumb on the right edge inside the well, 4 wide (6 while dragged), radius 2, `text.secondary` at 60 %. No track, no arrows. It shows while scrolling and for 1 s after. Its touch area is 16 wide: drag it to scroll fast.
  - **Classic:** keeps its scrollbar with arrows.

## 6. The mono icon sheet (delivered)

**What's delivered:**
- **84 icons**, in `touchttd-mono-icons.zip`:
  - `svg/<id>.svg`: sources, 24×24;
  - `png/18`, `png/36`, `png/72`: 1×, 2×, 4× interface zoom, white on transparent;
  - `manifest.json`: id, label, group.
- They are also on the canvas board "R8 · Mono icon sheet".
- Groups: Shell, Generic, Windows, Vehicle types, Rail, Rail types, Road and tram, Water and air, Landscape.

**Style and tinting:**
- **Style:** 2 px stroke at 24, round caps and joins. A few icons are filled shapes (pause, play, fast, more, grip).
- **Tint:** at draw time, with the `…text` token of the surface the icon sits on (`button.text`, `select.text`, `go.text`, `text.warning` for ⚠ …).
- **Sizes:** 18 in tool buttons, the hub rail and the dock; 14 inside chips and rows; 24 on Build sheet tiles.

**Who uses them:**
- **Flat, Night, Glass:** all icons.
- **Classic and Slate:** keep the classic sprites, except **`warning`**, which every skin uses in the status line (tinted `text.warning`; Classic's is red).
- **NewGRF rail and road types** keep their own toolbar sprites in every skin. The mono rail-type icons are for the base types only.

If an icon reads wrongly on the phone, tell me which one and I'll redraw it. Don't edit the SVGs by hand: the canvas board is the source.

## 7. Answers to your §5, and smaller fixes

1. **⚠ in the status line:** yes, for every error, with the `warning` icon from §6, in every skin.
2. **Classic secondary text:** don't use the disabled grey. Classic `text.secondary` = **#3A3A3A** (about 6:1 on the grey panel). Disabled stays the classic grey.
3. **✕ as the game's cross symbol in Classic:** OK.
4. Fixed, thanks.
5. **Icons:** delivered (§6).

**Smaller fixes:**
- **Menu's red buttons (your §4.6):**
  - "Exit to main menu" becomes a normal button with `stop`-coloured text.
  - "Quit game" keeps the red fill.
  - An 8 gap between them, and a 1 px `row.line` with 12 space above the pair.
- **"Paused while you were away" banner** (problem 10 on the board):
  - one line, 32 tall, text vertically centred;
  - it sits **below** the pill, never over it;
  - text: "Paused while you were away · tap ▶ to continue". Use the `play` icon inline in TTF skins.
- **Selected tabs everywhere:** `select` tokens (§3.2), so the open tab is obvious in Classic too.

## 8. Ranked list for round 8, and what I need back

1. Vehicle window: list, page, card, orders drag (§3). Large.
2. Build sheet + labelled toolbar + "Build reopens the last toolbar" setting (§1.1, §1.2). Medium–large.
3. Second-tap laying (§1.3). Medium.
4. "Tap the map to close panels" (§2). Medium.
5. Tables and scrolling tokens + overlay scrollbar (§5). Medium.
6. Icon integration (§6). Medium.
7. Night skin + the pilot shell for Glass and Night (§4.1, §4.2). Medium.
8. Glass: no map text under panels, new tokens, shell (§4.3 c, §4.4). Low–medium.
9. Smaller fixes (§7). Low.
10. **The Frosted estimate (§4.3):** a report only, plus the optional (c)+(d) prototype.

**Send back:**
- **Phone screenshots of:**
  - the Build sheet and a toolbar in both orientations;
  - the vehicle list, page and card;
  - an order being dragged;
  - finances and the towns list in every skin;
  - Night and Glass (preview) shells in both orientations.
- **The Night palette table**, with the values actually used.
- **The Frosted estimate** (§4.3).
- **Device checks still open:** 3 (vibration), 8 (gesture navigation), 9 (drag pans), plus second-tap laying and tap-to-close on the phone.
