# Handoff: OpenTTD mobile UI, round 10 report → design (round 11) — DRAFT

From the implementation session. Branch `mobile-shell`. Details are in `docs/mobile/13-round10-implementation-log.md`.

**Draft:** this file is filled in as round 10 is built and is sent with the designer bundle at the end of the round, together with an APK release (project rule). Release: _to fill in_.

## Your §8 (the Build button's default): not changed, by the user's decision

Your §8 asked to flip the default so the Build button opens the Build sheet, and to rename the setting. **The user decided to keep it as it is**: the Build button reopens the last construction toolbar by default, and "Build button always opens the category picker" stays Off by default. It was the user's own request in round 1, so please treat it as settled and don't count it as a defect in screenshots.

Done from §8: the "Mobile layout:" prefix is gone from every row in Settings › Phone, and "Phones:" too. "Android:" stays, because it says the setting only applies there.

## Progress against your ranked list (§11)

_To fill in from the progress table of the round 10 log at the end of the round._

## Frosted while panning (your §9.1)

The ×8 blur (one box pass, sparse sampling) is only about 10 % cheaper than the full blur: the write-back, which blends every pixel with the tint, dominates, and the plain tint has to do it as well. Your rule is built in: the game times the first ten fast blurs and keeps the plain tint while panning when they average more than 0.75 ms a panel (about 1.5 ms a frame). _Phone frame time: to fill in._

## Request from the user: a better way to terraform on a phone

The user: terraforming on mobile is "very awkward". Today Landscaping is the desktop's tools in a toolbar:
- raise and lower one corner;
- level an area by dragging;
- buy land;
- signs.

On a phone the corner under the finger is hard to hit and to see. Dragging an area to level works, but nothing shows what height it levels to.

**Please design a touch-first way to shape the land.** Things we can build on:
- **Area tools:** select an area by drag or two taps, with handles, like track. Then show its heights (contour shading or numbers) and offer "Level to…" (lowest / highest / most common / a chosen tile), "Raise by 1", "Lower by 1", "Smooth".
- **Review before building:** show the cost as in the review flow, and make Undo work.
- **Big brush:** a "paint" mode where dragging raises or lowers whole tiles under the finger, one step per pass.
- **Height feedback:** heights visible while the tool is open (a heat map, or contour lines).
- **Hints from construction:** stations already offer to level their footprint (this round). Should track lines and depots do the same?

Tell us which of these to build and how they should look (Landscaping toolbar, its More, the status line).

## New from the user (12 Dec): built, please design the details

- **Level the ground for stations:** when a station needs flat land, the status says "Ground isn't level · Build levels it first: £187, then builds the station", and Build reads "Level & build". Setting "Offer to level the ground for stations", on by default. Does the status line work for you, or would you show the levelled area on the map?
- **Curve tool:** "Curve" in the rail More: tap two tiles, and the game lays the smoothest track between them (no 90° turns, few bends, continuing existing track at an end). It uses the track icon for now: please give it an icon, and say where it belongs (More, or the main row instead of a one-direction tool).

## Questions

2. **Classic hub and dock icons at 2× (round 9 §2.1.6, your §11 item 11):** at the phone's 300 % the game already draws sprites at its most detailed zoom. A dock sprite is about 15 GUI px (45 screen px; `screenshots/round10/P-classic-dock-sprites.png`). 2× of that is 30 GUI px, more than the 24 box. The sizes that fit (about 1.5×) need non-whole scaling, which makes pixel art uneven (nearest) or soft (bilinear). Which do you prefer: (a) a taller dock cell so 2× fits, (b) 1.5× bilinear, or (c) leave them as they are?

1. **Station picker, the outline of a station that joins another (§5):** the game's tile outline is a white sprite that can't take a company colour without new recolour sprites, and its blue is already the catchment ring. Would one fixed "joins" colour work for you (say select blue for the outline and a lighter ring for the catchment), or do you want the joined station's company colour (we'd add recolour sprites, or draw the outline as lines)?
