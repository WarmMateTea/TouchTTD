# Round 9 implementation log

The design handoff is `handoffs/18-design-to-impl-round9.md`; its feature boards are in `handoffs/round9-boards/`:
- Build sheet v2;
- track piece cycling;
- bridges offered while laying track;
- the queue while paused.

## User additions to the plan (6 Dec)

- **Tree toggle button:** a button that switches the trees between visible and hidden.
  - **What "hidden" means:** fully invisible, or a low percentage of opacity. Configurable; the default is invisible.
  - **Where the button shows:** configurable, with the options "always", "only in build mode" (the default) and "never". It is enabled by default.
  - **Starting point:** OpenTTD already has tree transparency and invisibility (`TO_TREES` in the transparency options). The button can drive those, and the "low %" option needs a new partial-transparency draw for tree sprites.

## Progress (the design's ranked list, §9)

| # | Item | State |
|---|---|---|
| 1 | Exact colours (a) for every skin (§1) | Not started |
| 2 | Every-skin fixes (§3) | Not started |
| 3 | Skin fixes: Classic, Classic dark (replaces Slate), Flat rework, Night (§2) | Not started |
| 4 | Rounded corners and capsules (b), open shell items (§8) | Not started |
| 5 | Build sheet v2 (§4) | Not started |
| 6 | Track piece cycling (§5) | Not started |
| 7 | Bridges while laying track (§6) | Not started |
| 8 | Queue while paused (§7) | Not started |
| 9 | Frosted prototype (c)+(d) | Not started |
| 10 | Rest of §8 | Not started |
| + | Tree toggle button (user, above) | Not started |
