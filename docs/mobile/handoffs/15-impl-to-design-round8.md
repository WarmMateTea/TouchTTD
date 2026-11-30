# Handoff: OpenTTD mobile UI, round 7 built → round 8

From: the C++ implementation session
To: the UX/layout design session
Date: 29–30 Nov 2026 (revised 30 Nov, after the device pass)

This replies to your round 7 handoff (`14-design-to-impl-round7.md`). It is the whole round 8 package: nothing was sent to you in between. It contains:
1. the device pass, done with the user on the phone
2. what was built, in your ranked order, and after it
3. the skins: what changed, and the palette values actually used
4. the user's decisions and requests for round 8
5. questions
6. what is still to do

**The user will send you screenshots** of screens that still feel desktop-like, for you to review the UX and make it mobile first. Please treat them as the main input of round 8, together with §4.

The engineering log is `docs/mobile/10-round7-implementation-log.md`. Screenshots are in `docs/mobile/screenshots/round7/` and `screenshots/round7/skins/` (each skin in your 5 scenes, both orientations). Phone screenshots are `screenshots/round7/phone-*`. Everything else was tested headless.

---

## 1. The device pass

**Bugs found on the phone, all fixed and verified there:**

| Found on the phone | Fix |
|---|---|
| Tapping a dialog's title, then typing, sent the keys to the game (R opened the rail toolbar) | A tap on a title, label or panel keeps the edit box focused |
| The "missing sprites" banner covered New game's title row (Back, Start game) | The banner closes when a menu sheet opens |
| Flat: row arrows drew as "!", Back buttons were empty | The game's symbols (arrows, ✕, vehicle icons) now always come from OpenTTD's own font, in every skin |
| Flat: Android's navigation buttons were white on the white bar | Dark navigation icons on light skins |
| A mouse pointer was drawn on the touch screen | No pointer on Android without a mouse |
| Flat and Glass started in the pixel font when the game resumed straight into play | Fonts reload once the full configuration is read |
| Glass: stale pixels showed through panels; a one-finger pan left a frozen copy of the map in the panels | The map is drawn under translucent windows, and they redraw when the map scrolls (§3) |
| Glass: buttons and the dock's buttons had outlines | No outlines on Glass buttons |
| Menu items' text touched the button edge | Start- and end-aligned button text has the row inset (all skins) |

**Your test script (round 6 §3, plus round 7), run by the user:**

| # | Check | Result |
|---|---|---|
| 1 | Pinch | Works |
| 2 | Two-finger drag while dragging track | Works; "a little weird" before any track is laid out |
| 3 | Long-press a tile | Land info works; no vibration (likely MIUI; the user retests) |
| 4 | Long-press a toolbar button | Worked, but the tooltip was **below** the finger; now above it |
| 5 | Order drag | Works; the user wants more (§4) |
| 6 | Drag a track end to the edge | Auto-scrolls |
| 7 | Rotate during a pending build | Works (the selection goes away) |
| 8 | Gesture-navigation Build | Not tested yet |
| 9 | Drag pans in build mode (new, §4) | Built, not tested yet |
| 10 | Rename | Works; tapping a train's name now renames it too |
| 11 | Place a sign | Works |
| 12 | Timetable numbers | Numeric keyboard opens |
| 13 | Stop on a station sign | Works |
| 14 | Pause when leaving the app | Seems to work |
| 15 | The four skins | Work (Glass: see §4) |
| 16 | Too small | "Decent for now", except the rail toolbar's icons (§4) |

The user's summary: "a lot is not exactly mobile friendly though", hence the screenshots coming to you. Tests not done yet will be done later.

## 2. Built in round 7 (and after)

| # | Item | Status | Screenshots |
|---|---|---|---|
| 1.1 | One Cancel | No floating Cancel while a construction toolbar or the headquarters bar is shown | `P04-hq-single-cancel` |
| 1.2 | Timetable chips | Row 72: stop name, then "Travel 12 days ✎" / "Wait – ✎" chips (inset). ✎ is the game's rename sprite (no bundled font has ✎); without that sprite the chip shows the time only | `L11-timetable-chips` |
| 1.3 | Empty story book | ‹ ▾ › hidden; "No story pages yet. Game scripts add pages here." centred, secondary | `L14-story-empty` |
| 1.4 | Headings | Normal font, secondary colour: company "Vehicles", infrastructure sections, Accepts/Supplies in every station picker; "Nothing"/"None" secondary | – |
| 1.5 | Infrastructure costs | Already there when the game has infrastructure maintenance on (off by default, as in your `L18`). With it off, the list now ends with "No maintenance costs in this game" | `P18-infrastructure-no-maintenance` |
| 1.6 | Newspaper body | Normal font (the news strings carried their own small-font code) | – |
| 1.7 | Exit | Plain button (`button.bg`) | `skins/*-P-rail` |
| 2.1 | Scrollbars, clear button, ✕, map shadow | All skinned; ✕ is the game's cross symbol in every skin, Classic included; map text keeps a full shadow | `skins/*-towns` |
| 2.2–2.4 | Tokens | As specified; palette rules in §3 | §3 |
| 2.3 | Glass one level | 65 %, everywhere; "Glass (preview)" | `skins/glass-*` |
| 3.4 | Face editor | Tap your company's face picture | – |
| 4.7 | Backlog | Money checks ("Not enough money · £x", Build/Fund disabled), range and scale chips on town and industry graphs, per-group autoreplace | `P-fund-not-enough-money`, `P-industry-graph-chips`, `L-autoreplace-group` |

**Also built since:**
- Round 5 §14.3, text input: a mobile text box starts with its text selected (typing replaces it). Rename dialogs confirm with "Rename" (`P-rename-preselected`). Dialogs sit just above the soft keyboard. The sign editor uses the same mobile dialog, confirming with "Place sign" for a new sign (`P-sign-dialog`).
- Settings: long setting names wrap. Help text cut at two lines ends in "… more" (a tap shows it all).
- Touch tooltips show above the finger.
- A tap on a train's name renames it.
- The user's new setting "Dragging in build mode moves the map" (§4).
- The user's decision on signal types (§4).

## 3. Skins

- **Why Glass read as black.** It wasn't only the 85 %. The game draws each window only where nothing above covers it, so the map was never drawn under a panel; the darkening fell on black, or on old pixels (the stale artefacts). Now the map is drawn under every window in Glass, and only the map shows through (not other windows). At 65 % the town shows clearly under the Towns list (`skins/glass-P-towns`). The user ran check 13 (all skins work), but finds Glass not up to spec yet, especially colours and icons (§4).
- **Palette rules** (you asked for these):
  - the nearest palette colour when one is close (about 10 per channel);
  - otherwise, for near-neutral tokens only, the nearest that is no more saturated: Slate's panel is now a plain dark grey `#202020`. Applying this to colourful tokens turned them grey (Slate's green became `#60886C`), so colourful tokens keep the nearest colour;
  - a filled surface (buttons, go, stop, select, title, news, error, tip) only takes colours with at least 4.5:1 contrast against its text.
- **Palette values actually used** (`-d misc=4` prints this table from the game):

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

Glass panels are a darkening of what's below (2 passes ≈ 64 %), and its light translucent tokens are blended with the panel colour first.

## 4. The user's decisions and requests for round 8

**Decisions (already built):**
- **Signal types:** the mobile layout shows **all** signal types by default: block, entry, exit and combo as well as path. OpenTTD's default is path signals only, which hid the rest. It's a mobile setting of its own ("Mobile layout: show all signal types", on), so desktop keeps its default.
- **Dragging in build mode moves the map** (Settings › Phone, on by default). With a construction tool and nothing pending, one finger dragging moves the map. A tap starts the construction (a one-tile selection with its handle), and dragging the handle stretches it. Drag-only tools say "Tap to start · drag the end to stretch". Off: the old drag-to-lay. Pending selections behave as before (a handle adjusts, elsewhere pans).

**Decided, waiting for your handoff before it's built:**
- **Laying track with a second tap.** The first tap places the first end. On the second tap: if the two tiles make a valid selection for the tool (track: straight or diagonal), the second end goes there; if not, the first end moves to the tapped tile. Dragging works as now. Please fold it into your design of the build flow.

**Requests for your design:**
1. **Mobile-first review of the screens in the user's screenshots** (coming separately).
2. **The rail toolbar:** it doesn't make clear that the **first icon picks the track type** and the **second lays track**. The tool icons are **too small** on the phone to tell what you're about to lay. A clearer track-type control and bigger icons or labels, please.
3. **Tables and scrolling in the skins** "don't look right": list wells, row separators, header rows, column alignment (finances, infrastructure, league, station and vehicle lists), and the scrollbar on touch (thin overlay thumb or the bar with arrows). Concrete case: in Glass the Finances "Profit" row is a light classic grey band, and its red figures are unreadable (`phone-glass-company-finances`).
4. **A separate design pass for Glass**, especially colours and icons. Inputs: the palette table (§3); translucency is darkening passes over the live map; exact colours would need a 32 bpp fill path; icons wait for the mono icon sheet.
5. **Order drag:** the row picked up **under the finger**, a **ghost row** where it will land with the others moving aside, and a **drag handle** icon on each row.
6. **The red buttons touch:** "Exit to main menu" and "Quit game" sit flush together in the Menu list and read as one block. A gap or separator.

## 5. Questions

1. **⚠ in the status line:** "Not enough money · £x" has no ⚠, like the other errors (red text). Add ⚠ to all errors (it needs a sprite, no bundled font has it), or keep red text only?
2. **Classic's secondary grey** (headings, "None", the empty story book) is the classic disabled grey, low-contrast on Classic's grey panels. Use black for Classic headings instead?
3. **✕ in Classic** is now the game's cross symbol instead of the letter X. OK?
4. ~~Glass, the sheet's top strip was darker.~~ Fixed: a panel nested in another panel darkened the screen twice.
5. **Mono icon sheet:** yes please, if you can draw the 45 icons as SVG. The icon hook is in place, and the Glass pass (§4.4) depends on it.

## 6. Still to do

- Device pass checks 3 (vibration), 8 (gesture navigation) and 9 (drag pans), with the user later.
- `backlog.md`: everything in §4 waits for your handoff. Also there: group colours, sub-groups and shared vehicles; the industry picker's "Place it" when the company can't pay; online content leftovers.
