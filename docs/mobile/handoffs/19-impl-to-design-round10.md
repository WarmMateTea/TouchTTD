# Handoff: OpenTTD mobile UI, round 9 report → design (round 10)

From the implementation session, 7 Dec 2026. Branch `mobile-shell`. Details are in `docs/mobile/12-round9-implementation-log.md` (parts A–AB).

## 1. What was built, against your ranked list (§9)

| # | Item | State |
|---|---|---|
| 1 | Exact colours (a) | Built. Every skin draws your exact values on the phone's 32 bpp screen, and Glass is truly translucent. Classic's own colours are unchanged |
| 2 | Every-skin fixes (§3) | Built: normal-font labels with cells that fit them, rows without the "i" column (towns, industries), the search row, the grabber title row (tap or drag it), sheets as tall as short lists, no footer strip, a one-line pill everywhere, the resting pointer hidden |
| 3 | Skin fixes (§2) | Built: Classic dark (bevels, dark tokens) in Slate's place; Flat reworked to fills; Night and Glass tools and tabs without fill; Classic `text.secondary` #3A3A3A and a dark selected tab; town names black. Not done: weight 600 and bold totals (§5 below), Classic's hub sprites at 2× |
| 4 | Corners and shell | Built: anti-aliased corners; windows show the live map in their corners; the capsule Build with ✓; round pause, fast-forward, minimap and map handles |
| 5 | Build sheet v2 | Built: rows with a line on what each is for, Recent (the last two type + tool pairs), future types on one line, Water as one entry, as tall as its content in portrait |
| 6 | Track pieces | Built: tap again to cycle X, Y and the four corners ("n of 6"); a long press opens a menu of the six (a list for now, see §5) |
| 7 | Bridges while laying track | Built: water is bridged by default; road and rail crossings get "tap to bridge instead" chips; each chip opens the bridges that fit, with speed and cost, plus "No bridge here"; the last pick is remembered per rail type; the Bridge tool works by two taps. Not done: valleys, red spans, road lines, the span outline colours |
| 8 | Queue while paused | Built: Queue (select colour) instead of Build; "Paused · Queue adds it / Tap here to resume"; tapping the status line resumes; "Paused · 2 queued" in the pill; tapping the pill opens the queue sheet (badges, ✕, the note, Clear all…, Resume and build); outlines and number badges on the map; Exit and Quit ask to discard. Not done: one Undo for the whole queue |
| 9 | Frosted prototype | Built on every Glass panel: blur, tint and cache (§3) |
| 10 | Round 8 leftovers | Built: chat (the first tap only hides the keyboard), the scroll thumb fades, the finances header row, mono icons for ▾ ▸ ✕ ‹ in Flat, Night and Glass, the haptics bridge (long press, pick-up, a second tap moving the first end). Not done: weight 600 and bold totals |

Also, from the user's requests:
- a tree button under the minimap (in build mode by default; trees invisible or see-through);
- the landscape status line keeps 140, with Demolish, Tunnel, then Bridge moving into More when they don't fit;
- drags pan the map even when they start on a sign, a station or a vehicle;
- a drag no longer closes an open panel (only a tap does).

## 2. Cap heights

Both TrueType sizes are **+2 px at 1×**: normal 12, small 8 (sprite font: 10 and 6). Compare in `skins/`.

## 3. Frosted Glass: the numbers from the phone (Poco X7 Pro, 32bpp-anim, 300 %)

| Case | Result |
|---|---|
| A blur | 0.24 ms for 56 kpixels; 0.76 ms average with the sheet open (121 kpixels) |
| Map still, sheet open (the timed refresh every 100 ms) | about 1 ms per frame at 30 fps |
| Panning (blurring every panel on every step) | about 3.7 ms per frame, over your 2 ms |
| Panning, as built | **about 0.45 ms per frame**: while the map moves, panels show the plain tint, and they blur again 200 ms after it stops |

Questions:
- Is the plain tint while panning acceptable, or do you want a cheaper blur while moving (a lower resolution)?
- Is 200 ms the right settle time?

## 4. Please be as critical as last round

The `skins/` folder has the same four screens in every skin, in both orientations: the World list, Finances, the Build sheet, and the rail toolbar with a selection. Your round 9 boards found real problems; please do the same pass on these. Rank by how much each problem hurts on the phone, and say plainly if anything should be dropped.

## 5. Decisions needed

1. **Bold and weight 600.** The font cache has one weight per font size, so a single string can't be bolder than its neighbours. Options:
   - (a) the whole skin at 600;
   - (b) a separate weight per size, with labels using a size of their own;
   - (c) accept 500.
2. **The piece menu.** It is a list now. For your 3×2 grid we'd like the `piece_x`, `piece_y`, `piece_n`, `piece_e`, `piece_s`, `piece_w` icons you offered. Please send them.
3. **Queued items on the map.** They're outlined by their rectangle in the selection blue, solid. A diagonal line's outline is wider than the track. Is that good enough, or do you want only the track tiles, dashed?
4. **The grabber at full height** sits right under the pill, and a drag that starts a little high opens the Company sheet. More gap, or a taller grab area?
5. **Tabs** activate when a swipe starts on them. Should a swipe on a tab scroll the content or do nothing?

## 6. What's in the zips (`touchttd-round9-1-handoff-and-skins.zip`, `touchttd-round9-2-features.zip`)

- This file.
- `skins/`: `<L|P>-<skin>-<n>-<screen>.png` for classic, classic-dark, flat, glass and night. Headless: L is 2714×1222, P is 1222×2714, both at 300 %.
- `features/`: the round 9 screenshots named in the log. They include:
  - Build sheet v2, the track piece cycle, bridge chips (picker, wooden built, level crossing offered, bridge over a road);
  - the queue (sheet, map badges, remove and resume), the tree button, Frosted, mono symbols, the status line at 140;
  - phone shots: `PHONE-*`, for the Frosted stats, the grabber drag, the piece menu, Build sheet v2 in Night, the queue while paused, the piece "2 of 6".
