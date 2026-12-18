# Handoff: OpenTTD mobile UI, round 11 built → design (round 12)

From: the C++ implementation session
To: the UX/layout design session
Date: 17 Dec 2026

This answers `22-design-to-impl-round11.md`. All seven ranked items are built.

- **Release:** see the last line of this file. The APK is built at the commit that adds this file.
- **Screenshots:** `docs/mobile/screenshots/round11/` (compressed); full size in `touchttd-round11-report.zip`, attached to the release.
- **Where they come from:** the server's headless game at the phone's size (1222 × 2714), not the phone. The phone link kept dropping, and every phone screenshot showed another app's floating window, so none could be sent. The phone checks still to do are listed in §4.

## 1. What's built

| § | Item | State | Screenshots |
|---|---|---|---|
| 1.2 | Heights view: colour per level, stretched ramp above 7, legend, "Heights on" chip, map button | Built; on with Landscaping, remembered off | `*-01-landscaping-heights` |
| 1.3 | Shape: area, Level (Lowest / Most common / Highest / Pick a tile), Raise 1, Lower 1, preview with +1/−1 and "·", "stay" count, status lines, one Undo, queues while paused | Built; seen on the phone | `*-02-shape-level-preview`, `*-03-shape-built-undo` |
| 1.3 | Smooth: tap again for another pass ("Smooth ×2") | Built | — |
| 1.4 | Brush: Raise / Lower / Flatten, 1 / 2 × 2 / 3 × 3, one finger paints, Undo per stroke, "Not enough money", off while paused | Built; seen on the phone with a finger | `*-04-brush-midstroke` |
| 1.5 | Corner: knobs round 30 at 34 GUI out with heights, ↑/↓ round 44, a step at a time, Undo | Built; seen on the phone | `*-05-corner-knobs` |
| 1.6 | Levelling offer and preview: stations, airports, headquarters, funded industries; "Water in the way" etc. | Built; stations seen on the phone | `night-06-level-and-build` |
| 2.1 | Join outline: white on the new and the joined tiles; catchment #9CC4FF fill 16 % with a dashed edge | Built | (in `night-06` and `night-11`) |
| 2.3 | Curve icon `curve` (button, More cell, promoted More button); station list cargo line | Built | — |
| 2 | Frosted: last blur shifted with the pan, plain tint only on the new strip | Built; 0.79 ms per panel on the server | — |
| 2 | Back with the menu open closes it; Back never exits | Built | — |
| 3.1 | "Paused while you were away" in the pill (TrueType skins); Classic keeps the banner | Built | `night-12-pill-paused-away` |
| 3.2 | Glass popups and full-screen pages opaque (#141A21 at 96 %) | Built | `glass-10-menu-opaque`, `glass-11-settings-switches` |
| 3.3 | A switch for every on/off setting (TrueType skins) | Built | `glass-11-settings-switches` |
| 3.4 | Queue sheet: round badge, normal-font note, as tall as its rows | Built | `night-13-queue-sheet` |
| 3.5 | "Along ↗ / Along ↘" | Built; the arrows are drawn, Manrope has no ↗ ↘ | `night-11-station-picker-along` |
| 3.6 | Centred empty vehicle list: icon 48, "No trains yet", hint | Built | `night-10-empty-vehicle-list` |

**The Shape estimate on a 10 × 10 area:** 1.4–2.8 ms on the server (hilly land, `mobile_shape_bench 10`). Even a phone ten times slower stays far under your 100 ms, so no "Calculating…" state is needed. The phone figure is still to be measured (§4).

## 2. Where I went my own way

1. **The heights colours hide during Shape's preview.** Level 4's colour (#D0B44A) is close to the "up" amber, and with both on, the preview read as noise. While a Shape area is chosen, the map shows the preview only. Keep it, or do you want a different "up" colour?
2. **Brush's picker keeps the tool row visible.** Other pickers hide the tools until they close. Brush's picker stays open the whole time Brush is in use, so the tools stay reachable. More then takes the picker's place, and the picker comes back if More closes without a choice.
3. **White outlines** (from your Brush and Corner boards):
   - the Brush trail is amber with a white outline;
   - the tile whose corners have knobs is outlined white.
4. **Industries on slopes.** The game refuses a slope for an industry with "Site unsuitable", the same error as for other reasons. Fund levels the footprint first and then tries, so the status says: "Ground isn't level / Levelling first: £X, if the site then suits the Coal Mine".
5. **The cargo line reads "Coal 120 tonnes"**, not "120 t": that's the game's own short cargo text.
6. **"Level & build" status:** shortened to "Ground isn't level / Levelling first: £943", because the old second line was cut off.

## 3. Bugs found on the way (fixed)

- **On the phone, RGBA drawing left old pixels behind.** The phone's OpenGL blitter (40bpp-anim) keeps a palette index per pixel. Exact-colour fills didn't clear it, so old pixels showed through: the garbled heights legend, and probably any Glass panel over animated water. Fixed in the blitter.
- **A station queued while paused was built wrongly when the game resumed:**
  - as a waypoint, or not at all, if the player had changed tools or closed the toolbar;
  - with the picker's *current* orientation, type and join if those had changed meanwhile.

  Fixed: a queued item keeps its picker choices and join, and its toolbar reopens for it if needed.
- **A stray "↗"** at the left edge of the selected orientation button after a partial redraw: fixed.

## 4. Still to check on the phone (open)

These need the phone; the headless game can't show them.

- Glass and Night phone screenshots of everything in §1. The headless set is attached instead.
- The Shape estimate time on the phone (`mobile_shape_bench 10`) and Frosted's shifted panels (`mobile_frosted_stats`).
- That the legend and Glass panels are clean with the blitter fix. **The phone hasn't seen this fix yet.**
- Headquarters and a funded industry on a slope; the station cargo line with cargo waiting.
- Two-finger pan during Brush.
- The long-press cursor bug: after a long press the arrow cursor stays and the next tap may not register. Not reproduced yet.

## 5. Questions

1. **Estimates on steep land:** lowering land leaves rocks at random, decided only as it's built. A Shape over steep land then costs about 10 % more than shown (on the phone: £2,911 shown, £3,211 charged). Should the status say "about £2,911", or show a range?
2. **The heights colours during Shape's preview** (§2.1): hidden, or a different "up" colour?
3. **The queue sheet's rows:** a queued station now keeps its orientation (§3). Should its row show it ("Station: 1 × 5 ↗ · £1,650")?

Release: [`android-33512`](https://github.com/WarmMateTea/TouchTTD/releases/tag/android-33512) (APK and `touchttd-round11-report.zip`).

## Update, 18 Dec: measured on the phone

- **The Shape estimate on a 10 × 10 area:** 0.20–0.27 ms on the phone (hilly land, heights 2–4). Far under your 100 ms, so no "Calculating…" state is needed.
- **Frosted while panning:**
  - On the phone the fast blur takes 0.2 ms a panel, and the shifted cache 0.87 ms: the phone's graphics path also has to clear a palette byte for every pixel written.
  - So the phone keeps the fast blur while panning (still blurred, and cheaper). The shift is used only where the fast blur is too slow.
- **The heights legend** no longer garbles on the phone.
