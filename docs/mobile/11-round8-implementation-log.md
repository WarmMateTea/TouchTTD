# Round 8: choosing what to build, the vehicle window, Glass and Night, icons

Design input: `handoffs/16-design-to-impl-round8.md` (reply to `handoffs/15-impl-to-design-round8.md`). Icons: `media/mobile_icons/` (84 icons from the design session: `svg/` sources, `png/18|36|72` white on transparent, `manifest.json`).

## User decisions on the handoff

- **"Build reopens the last toolbar" is NOT added.** The design asked for a new setting, off by default, which would reverse round 1's default. The user decided to leave the existing setting as it is: `gui.mobile_build_picker` ("Build button always opens the category picker"), off by default, so the Build button keeps reopening the last toolbar. The Build sheet (§1.1) replaces the old category flyout wherever that flyout opened: no last toolbar yet, the picker setting on, or "Something else…" in a type chip.

## Progress (the design's ranked list, §8)

| # | Item | State |
|---|---|---|
| 1 | Vehicle window: list, page, card, orders drag (§3) | Not started |
| 2 | Build sheet + labelled toolbar (§1.1, §1.2; no new setting, see above) | Not started |
| 3 | Second-tap laying (§1.3) | Not started |
| 4 | "Tap the map to close panels" (§2) | Not started |
| 5 | Tables and scrolling tokens + overlay scrollbar (§5) | Not started |
| 6 | Icon integration (§6) | Icons in the repo |
| 7 | Night skin + the pilot shell for Glass and Night (§4.1, §4.2) | Not started |
| 8 | Glass: no map text under panels, tokens, shell (§4.3 c, §4.4) | Not started |
| 9 | Smaller fixes (§7) | Not started |
| 10 | Frosted estimate (§4.3), report only | Not started |
