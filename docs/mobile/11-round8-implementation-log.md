# Round 8: choosing what to build, the vehicle window, Glass and Night, icons

Design input: `handoffs/16-design-to-impl-round8.md` (reply to `handoffs/15-impl-to-design-round8.md`). Icons: `media/mobile_icons/` (84 icons from the design session: `svg/` sources, `png/18|36|72` white on transparent, `manifest.json`).

## User decisions on the handoff

- **"Build reopens the last toolbar" is NOT added.** The design asked for a new setting, off by default, which would reverse round 1's default. The user decided to leave the existing setting as it is: `gui.mobile_build_picker` ("Build button always opens the category picker"), off by default, so the Build button keeps reopening the last toolbar. The Build sheet (§1.1) replaces the old category flyout wherever that flyout opened: no last toolbar yet, the picker setting on, or "Something else…" in a type chip.

## Progress (the design's ranked list, §8)

| # | Item | State |
|---|---|---|
| 1 | Vehicle window: list, page, card, orders drag (§3) | 1a list built (part B); 1b page, 1c orders drag, 1d card next |
| 2 | Build sheet + labelled toolbar (§1.1, §1.2; no new setting, see above) | Not started |
| 3 | Second-tap laying (§1.3) | Not started |
| 4 | "Tap the map to close panels" (§2) | Not started |
| 5 | Tables and scrolling tokens + overlay scrollbar (§5) | Not started |
| 6 | Icon integration (§6) | Loader and ⚠ built (part A); the other icons go in with items 2 and 7 |
| 7 | Night skin + the pilot shell for Glass and Night (§4.1, §4.2) | Not started |
| 8 | Glass: no map text under panels, tokens, shell (§4.3 c, §4.4) | Not started |
| 9 | Smaller fixes (§7) | Not started |
| 10 | Frosted estimate (§4.3), report only | Not started |

---

## Part A: the mono icon sheet in the game (§6, first because items 1, 2, 7 and 9 need it)

The order is changed on purpose: the vehicle page (grip, rename), the labelled toolbars, Night and the ⚠ all draw these icons.

- **Packing** (`tools/mobile/pack_icons.sh`): the 72 px PNGs go into one atlas, `media/baseset/mobile_icons.png` (12 per row, 864×504), with the ids in `mobile_icons.txt` (the manifest's order). `media/baseset/CMakeLists.txt` copies both to `baseset/`, which `os/android/build.sh` copies into the APK's assets, like the fonts. Rerun the script when the designer redraws icons. The sources stay in `media/mobile_icons/` (svg, png at 18/36/72, manifest).
- **Loading and drawing** (`src/mobile_icons.cpp`):
  - The atlas is read with the game's file functions (`FioFOpenFile`, baseset directory) and decoded with libpng's simplified API (grey + alpha; only the alpha is used). libpng is in both builds (`WITH_PNG`).
  - An icon at a pixel size is scaled from 72 px by averaging a 4×4 grid of samples per pixel, then encoded like an anti-aliased font glyph: palette index 1 with the coverage as alpha (`SpriteType::Font`). Without alpha (8 bpp) a pixel counts only above 112 coverage, so strokes don't grow.
  - Sprites are cached per (icon, size) and dropped when the blitter changes.
  - `GfxBlitTintedSprite` (`gfx.cpp`) draws such a sprite with index 1 remapped to the tint, so one sprite serves every skin's colour.
- **API** (`mobile_icons.h`): `HasMobileIcon(id)`, `DrawMobileIcon(id, x, y, size, colour)`, `DrawMobileIconCentred(id, rect, size, colour)`. They return false when the icon is missing, so the caller draws its classic fallback.
- **First use, ⚠ (§7.1):** `DrawMobileStatusWarning` (`mobile_gui.cpp`) starts every error in a build status line (rail, road and the generic toolbars). It draws the `warning` icon at the text's height, in `text.warning` (Classic: red, `PC_RED`), in every skin, falling back to the old warning sprite.
- **Verified headless:** a paused game's build estimate ("Paused · tap ▶ to build") shows the red ⚠ in Classic and the orange one in Flat (`screenshots/round8/P-status-warning-classic-flat.png`).

### Tips

- A forward `struct Sprite;` is enough for `gfx_func.h` (it's included by the script API, which doesn't see `spritecache_type.h`).
- `Blitter::GetScreenDepth()` isn't const: keep a non-const `Blitter *`.
- To get a red status line headless without hunting for an unbuildable tile: pause, then tap with a tool.

---

## Part B: the vehicle list (§3.1, batch 1a)

- **Tabs** (`MobileHubTabsWindow::GetWidgetString`, `mobile_gui.cpp`): the Vehicles hub's tabs count the company's vehicles, "Trains 3" (`group_all[type].num_vehicle`, `STR_MOBILE_TAB_COUNT`). The tabs window already redraws every 250 ms.
- **Filters**: the group and sort dropdowns are 40 tall.
- **Rows** (`MobileTrainListWindow`, 56 tall, `LIST_ROW`):
  - the vehicle's sprites, then the name over a status line, profit this year (`text.money` / `text.negative`) over "this year" (small font) at the end;
  - a line between rows.
- **Status line**: `GetMobileVehicleStatus()` follows the desktop vehicle window's status bar (`VehicleViewWindow::GetVehicleStatusString`), without its hover cases, in the mobile layout's words: "Heading to X", "Loading at X", "Stopped in depot", "Broken down", "Waiting for free path", "Can't reach X", "No orders", …
  - `GetMobileVehicleStatusLine()` adds " · 58 km/h" while the vehicle moves.
  - Problems (stopped, broken down, lost, …) use `text.negative`, the rest the secondary colour.
  - The vehicle page (1b) uses the same function.
- **Footer** (48, pinned): Manage groups · Replace · **+ New train** (green).
  - "+ New train" lists the company's depots of the type (`GetDepotVehicleType`, `IsTileOwner`); one depot opens directly, several open a dropdown of their names; then the mobile depot window.
  - It's hidden without a depot (`WID_MTL_SEL_NEW`).
  - New widgets, appended: `WID_MTL_MANAGE`, `WID_MTL_SEL_NEW`, `WID_MTL_NEW`.
- **Deviation:** the design's footer has only Manage groups and + New train. "Replace vehicles" (autoreplace) had no other place, so it stays as the middle button. The profit total line is gone (the design doesn't show it).
- Screenshot: `screenshots/round8/P-vehicle-list.png` (`b11test.sav`).
