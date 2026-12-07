# Round 10 implementation log

The design handoff is `handoffs/20-design-to-impl-round10.md`; its concept images are in `handoffs/round10-concepts/`. The icons (90, with the six new `piece_*`) replaced `media/mobile_icons/`, and the atlas was repacked (`tools/mobile/pack_icons.sh`).

## User decisions on the handoff

- **§8 (the Build button's default):** ignored, at the user's request (7 Dec). This is the round 1 rule the user asked to keep: Build reopens the last toolbar unless "Build button always opens the category picker" is on. **Tell the designer in the next handoff** that this was the user's decision, and that the setting stays as it is.
  - The second part of §8, dropping the "Mobile layout:" prefix from rows in Settings › Phone, is separate and can be done.

## Progress (the design's ranked list, §11)

| # | Item | State |
|---|---|---|
| 1 | One surface per window, footer strip in TrueType skins (§1) | Not started |
| 2 | The pill as one capsule, minimap and tree buttons, dock without border (§2) | Not started |
| 3 | World and list sheets, Finances, Glass Build sheet rows (§3) | Not started |
| 4 | Toolbar and More (§4) | Not started |
| 5 | Dropdowns anchored at their row (§6) | Not started |
| 6 | The Build setting's default (§8) | **Not doing** (the user's decision, above); the "Mobile layout:" prefix only |
| 7 | Station picker redesign (§5) | Not started |
| 8 | Queue preview (§7) | Not started |
| 9 | Bold as a second weight; piece icons in the long-press menu (§9.2, §9.3) | Not started |
| 10 | Frosted ×8 while panning; drag/tap and tab rules (§9.1, §9.5, §9.6) | Not started |
| 11 | Round 9 leftovers | Not started |
