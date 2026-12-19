# Round 12 implementation log

Design handoff: `handoffs/24-design-to-impl-round12.md` (18 Dec 2026). It replies to the round 11 report.

| # | Item (handoff §5) | State |
|---|---|---|
| 1 | No cursor with touch (§1.1) | Part A: built, tested headless with touch |
| 2 | Undo labels with direction; DONE = money spent (§1.2, §1.4) | Part A |
| 3 | Range estimate on steep land (§2.1) | Part A |
| 4 | No type chip in Landscaping; Corner icons; short Level & build line (§1.3, §1.5, §1.6) | Part A (the short line was already in round 11 part I) |
| 5 | Queue rows with the player's choices (§2.3) | Part A |
| 6 | Phone checks (§3) | open (backlog) |
| 7 | Screenshots of the older screens (§4) | |

## Part A (18–19 Dec)

### Steps

1. **No pointer and no tile cursor with touch** (§1.1):
   - `DrawMouseCursor()` (`gfx.cpp`) draws nothing in the mobile layout while touch is the last input (`IsTouchInputActive()`).
   - The hover highlight (`UpdateTileSelection`, `viewport.cpp`) shows only while a finger is down (`IsTouchFingerDown()`). Before, the white diamond stayed where the last finger lifted.
   - A real mouse moving (`SDL_EVENT_MOUSE_MOTION` that isn't `SDL_TOUCH_MOUSEID`, `sdl3_v.cpp`) switches back to mouse mode (`MobileRealMouseMoved()`), so pointer and hover return.
2. **Console `mobile_touch`** (`console_cmds.cpp`, `QueueScriptedTouch()` in `mobile_touch.cpp`): `tap`, `hold`, `drag`, `pan2` and `pinch` with real touch events, played by a 15 ms timer 0.7 s after the command (once the console has closed). The headless tests now use real touch (`hl.sh tap/drag/pan2`); `hl.sh mtap` is a mouse click.
3. **Undo labels** (§1.2): `GetMobileUndoLabel()` (`mobile_build.cpp`), used by the rail, road and shared toolbars: "Undo · costs £2,992", "Undo · +£40", or "Undo" when under £1 either way.
4. **DONE is the money spent** (§1.4): the result's cost was already the real one; now levelling first ("Level & build") is added to it.
5. **Range estimate** (§2.1): `MobileShapePlan::cost_max` assumes every tile a lowering step touches turns to rocks and every later step touching it pays `Price::ClearRocks`. When it's above the estimate, line 2 reads "About £18,832 · up to £52,732" (`STR_MOBILE_SHAPE_COST_RANGE`), and the money check uses it.
6. **No type chip in Landscaping** (§1.3): `MOBILE_TOOLBAR_LANDSCAPE_BEGIN_PLAIN` / `MOBILE_TOOLBAR_PORTRAIT_BEGIN_PLAIN` (`mobile_toolbar.h`); the five tools share the width. **The chip was the only way back to the other categories from Landscaping** (Build reopens the last toolbar), so More gained a last cell, "Build something else", which opens the build sheet.
7. **Corner's buttons** (§1.5): `raise` / `lower` mono icons at 24, drawn by `MobileCornerButtonsWindow::DrawWidget`.
8. **Queue rows with the player's choices** (§2.3), `DescribeQueuedChoices()`:
   - a station: "Station 1 × 5 · Along ↘ · £1,635", the arrow drawn by the new shared `DrawMobileAlongArrow()` (`mobile_gui.cpp`, also used by the picker);
   - signals: the type first ("Path · …"), and the replay uses that type (`PendingSelection::signal_choice`, `Get/SetMobileSignalChoice()`);
   - an airport: "Airport · Small · £X", replayed with that airport (`PendingSelection::airport`, `Get/SetMobileAirportChoice()` in `airport_gui.cpp`);
   - a line with a bridge: the bridge's name after the text.

### Tested (headless, Night, touch through `mobile_touch`)

- Landscaping, a two-tap Shape area: no pointer, no diamond where the finger lifted.
- Brush: a one-finger drag painted 6 tiles; a two-finger pan moved the map and painted nothing (money unchanged).
- Mountains, Level to lowest on a 6 × 12 area: "About £18,832 · up to £52,732". Built: "Done · £25,282", "Undo · costs £20,167".
- Corner: the icon buttons. Landscaping's row without the chip; More › Build something else opens the build sheet.
- Queue: "Station 1 × 5 · Along ↘ · £1,635".

### Findings

- **The upper bound is wide** (×2.8 in that test): the worst case is rare, since rocks appear with a chance of height/limit per lowered tile. The design wanted the upper figure for the money check; with this spread it can refuse a Shape the player could afford. To watch.
- `setting terrain_type` is refused in the console while a game runs ("only available to a network server"): the second `newgame` reused the earlier terrain. Set it before the first `newgame`.
