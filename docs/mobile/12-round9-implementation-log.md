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
| 1 | Exact colours (a) for every skin (§1) | Built (part A) |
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

## Part A: exact colours (§1 a)

### Steps

1. **`Blitter::DrawRectRGBA(video, w, h, Colour)`** (`blitter/base.hpp`): fills with an exact colour, blended by its alpha.
   - Default: the nearest palette colour where the alpha is at least half.
   - `Blitter_32bppBase`: blends each pixel (`ComposeColourRGBA`).
   - `Blitter_32bppAnim`: the same, and sets the animation buffer to 0 there, so palette animation never repaints those pixels.
   - **`GfxFillRectRGBA(rect, Colour)`** (`gfx.cpp`) clips to the current DrawPixelInfo and calls it.
2. **Lent palette entries** (`mobile_skin.cpp`, "Exact colours").
   - Drawing still takes palette indices: fills, text remaps and icon tints. So in 32 bpp a token's index is one of the palette's twelve spare entries, 214–225, which hold the same magenta and are used by no sprite. The entry holds the token's exact colour while one window paints (`ExactSlot`). The slots are a ring: a colour is used right after it is resolved.
   - `MobileSkinRestorePalette()` gives the entries their colour back. `DrawOverlappedWindow` calls it after every `OnPaint`.
   - **`Blitter::SetPaletteEntry(index, colour)`** (new; a no-op by default): `Blitter_32bppAnim` keeps its own copy of the palette, so lending and restoring update that copy as well.
3. **Tokens:**
   - `TokenIndex` returns the lent entry, skipping the palette rules (nearest entry, saturation and contrast checks), which only existed because colours were snapped.
   - `ResolveToken` returns a translucent token's alpha as negative `passes`, and `FillToken` then blends with `GfxFillRectRGBA` instead of the darkening passes.
   - `DrawRoundedOutline` takes the passes too, so Glass's white 18 % edge is a real 18 %. The "darken once" checks in `MobileSkinDrawFrame` became `!= 0`.
4. **8 bpp blitters** keep the old palette path unchanged. Classic is never skinned, so it is unchanged everywhere.

### Findings

- The first try drew every token magenta. `Blitter_32bppAnim` (and its SSE versions) looks colours up in **its own copy** of the palette (`this->palette`, refreshed in `PaletteAnimate`), not in `_cur_palette`. Hence `SetPaletteEntry`.
- Glass changes the most. Its panels were the game's darkening recolour repeated about 2 times; now they are #121820 at 62 % over the map, and the map reads through clearly.

### Tips

- `mobile_skin_tokens` in 32 bpp now lists the lent entries (214–225) rather than snapped colours.
- Screenshots: `screenshots/round9/L-exact-colours-night-glass.png`, `L-exact-colours-flat.png`.
