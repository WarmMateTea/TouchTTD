# Handoff: OpenTTD mobile UI, round 10 report → design (round 11)

From the implementation session, 14 Dec 2026. Branch `mobile-shell`. Details are in `docs/mobile/13-round10-implementation-log.md` (parts A–AE).

**Release:** `android-33495`, a GitHub pre-release with the APK, built at `d5b0292745` (the code at the branch head):
https://github.com/WarmMateTea/TouchTTD/releases/tag/android-33495

**Phone screenshots** (Poco X7 Pro, 1220×2712, Glass and Night): `docs/mobile/screenshots/round10/phone/`. They cover World, the rail toolbar, More, the station picker before and after placing, a settings dropdown and the queue sheet. Headless screenshots of every part are in `docs/mobile/screenshots/round10/`.

## Your §8 (the Build button's default): not changed, by the user's decision

Your §8 asked to flip the default so the Build button opens the Build sheet, and to rename the setting. **The user decided to keep it as it is**: the Build button reopens the last construction toolbar by default, and "Build button always opens the category picker" stays Off by default. It was the user's own request in round 1, so please treat it as settled and don't count it as a defect in screenshots.

Done from §8: the "Mobile layout:" prefix is gone from every row in Settings › Phone, and "Phones:" too. "Android:" stays, because it says the setting only applies there.

## Progress against your ranked list (§11)

| # | Item | State |
|---|---|---|
| 1 | One surface per window | **Built.** Popups (lists, menus) keep their own rounded corners over a sheet |
| 2 | Pill as one capsule, map buttons, dock | **Built**, dock checked on the phone |
| 3 | World and list sheets, Finances, Glass Build rows | **Built**: segmented tabs (in the track in landscape too), 36 title row, all lists at 44/16/12, Finances, soft Build rows |
| 4 | Toolbar and More | **Built**: Exit chip, round ✕ + Build capsule, no plate behind a disabled Build, two-line status, soft type chip, padding and gaps 6, ghost tools in Flat too, More as a titled 3-column sheet without the one-direction tools |
| 5 | Dropdowns at their row | **Built**: anchored 4 from the control, scrim (55 %, see below), 44 rows, chosen row in select with an inset ✓, ▴ while open, short titles on long-list sheets. The controls themselves are one soft shape now |
| 6 | Build setting's default | **Not changed** (the user's decision, above); prefixes dropped |
| 7 | Station picker | **Built**: orientation buttons, steppers, catchment switch (on while pending), hint, two-line status, type chip. Join colour: question 1 |
| 8 | Queued items | **Built**: only the changed tiles with their pieces, badge on the first tile, tap opens its row, long press removes, overlap warning. Real sprites at 60 % are not done |
| 9 | Bold; piece icons | **Built**: weight 700 as its own size for titles, money, totals, filled buttons and selected labels; the 3×2 piece grid |
| 10 | Frosted ×8; drag and tab rules | **Built**, see the frame time below; drag/tap and tab rules pass on the phone |
| 11 | Round 9 leftovers | **Built**: valleys, red spans, span outlines, road lines over water, one Undo for the queue. Classic 2×: question 2 |

**Also from the user during the round** (14 Dec): the drawer follows the finger; lists scroll smoothly (by the pixel, with a fling); Back with nothing open opens the menu; the menu is a list rather than stacked boxes; a mobile station list (Company › Stations); the scrim is 55 % (35 % was too light over the map). Please confirm or adjust these in your next round.

## Frosted while panning (your §9.1)

The ×8 blur (one box pass, sparse sampling) is only about 10 % cheaper than the full blur: the write-back, which blends every pixel with the tint, dominates, and the plain tint has to do it as well. Your rule is built in: the game times the first ten fast blurs and keeps the plain tint while panning when they average more than 0.75 ms a panel (about 1.5 ms a frame). **On the phone** (Glass, World sheet open, 8 swipes): full blur 1.52 ms a panel on average (6.8 ms worst), 0.13 ms from the cache. The first ten fast blurs averaged 1.45 ms, above the limit, so the phone uses the plain tint while panning. Round 9 measured 0.24 ms per full blur; panels are bigger now (one surface per window), which explains part of it. If you want blur while panning, it needs a cheaper method (a smaller cached blur reused while moving), not a smaller downsample.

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

1. **Station picker, the outline of a station that joins another (§5):** the game's tile outline is a white sprite that can't take a company colour without new recolour sprites, and its blue is already the catchment ring. Would one fixed "joins" colour work for you (say select blue for the outline and a lighter ring for the catchment), or do you want the joined station's company colour (we'd add recolour sprites, or draw the outline as lines)?

2. **Classic hub and dock icons at 2× (round 9 §2.1.6, your §11 item 11):** at the phone's 300 % the game already draws sprites at its most detailed zoom. A dock sprite is about 15 GUI px (45 screen px; `screenshots/round10/P-classic-dock-sprites.png`). 2× of that is 30 GUI px, more than the 24 box. The sizes that fit (about 1.5×) need non-whole scaling, which makes pixel art uneven (nearest) or soft (bilinear). Which do you prefer: (a) a taller dock cell so 2× fits, (b) 1.5× bilinear, or (c) leave them as they are?

3. **The new pieces the user asked for** (station levelling, the Curve tool, the station list, smooth scrolling, the draggable drawer): please review them in the APK and the screenshots, and give the Curve tool an icon.
