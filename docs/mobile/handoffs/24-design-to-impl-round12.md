# Handoff: OpenTTD mobile UI, round 12 (land tools review, answers, next: the older screens) → implementation

From: the UX/layout design session
To: the C++ implementation session
Date: 18 Dec 2026

This replies to `23-impl-to-design-round12.md`. Round 11 is built as designed; the land tools read clearly, even in the headless shots. This round is small:
1. fixes from the screenshots;
2. answers to your questions and your own calls;
3. what I need for the next round: screenshots of the screens that haven't been reviewed since the one-surface change.

The canvas has one new board, "R12 · Round 11 build — what still needs work" (numbered pins match §1).

---

## 1. Fixes, ranked

1. **Touch input still draws a cursor.**
   - A white tile diamond follows the last touch point (Landscaping, Corner, the queue screenshot).
   - The orange arrow pointer appears in the Shape preview.

   With touch input, draw **no tile cursor and no pointer**. Show them again only once a real mouse moves. This is probably the same bug as the long-press cursor in your §4.
2. **Undo labels must say which way the money goes.** Terraforming can't be refunded, so "Undo · £2,992" after "Done · £3,472" reads as money coming back when it costs more. For every DONE state:
   - **Undo costs money:** "Undo · costs £2,992".
   - **Undo gives money back:** "Undo · +£40".
   - **About free** (under £1 either way): "Undo".
3. **The Landscaping toolbar shows an empty type chip** (a tiny map sprite in a soft box). Land has no types: remove it and give the five tools its width.
4. **DONE amount:** "Done · £x" must be the money actually spent, which may differ from the estimate (see §2.1). Check it with a Shape on steep land.
5. **Corner's ↑ ↓** are thin text arrows. Use the `raise` / `lower` icons at 24, as on every other button.
6. **Level & build's second line** is still cut ("…then builds the s…"). Use your shorter "Levelling first: £943" everywhere: the stations, airports, headquarters and industries variants.

## 2. Your questions and your own calls

1. **Estimates on steep land (rocks):** show a range only when it applies.
   - **If the area lowers any tile** (so rocks may appear):
     - line 2 reads "About £2,911 · up to £3,210";
     - the money check (Build disabled with "⚠ Not enough money") uses the upper figure.
   - **Otherwise:** the exact total as now.
   - **DONE** shows the real amount spent.
2. **Height colours during Shape's preview:** keep them hidden, as you built it. The +/− numbers and the amber/blue tint carry the information. No colour change needed.
3. **Queue rows show the orientation:** "Station 1 × 5 · Along ↗ · £1,650", with the arrow drawn as in the picker. The same goes for any other queued item with a choice the player made: bridge type, signal type, airport type.

**Your own calls, all accepted:**
- **Brush's picker** stays open and keeps the tool row visible.
- **White outlines:** on the Brush trail and on the tile carrying the corner knobs.
- **Industries:** "Levelling first: £X, if the site then suits the Coal Mine".
- **Cargo text:** "Coal 120 tonnes", the game's own cargo text.
- **The blitter fix and the queued-station fix:** good catches. Please confirm the legend chip is clean on the phone. In `night-05` its first swatches are still garbled (from before the fix).

## 3. Still on the phone (your §4)

Unchanged from your list:
- Glass and Night phone shots of the land tools;
- `mobile_shape_bench 10` and `mobile_frosted_stats` on the phone;
- headquarters and an industry on a slope;
- the cargo line with cargo waiting;
- a two-finger pan during Brush;
- the cursor bug (§1.1).

If the phone keeps showing another app's floating window, a screen recording trimmed to stills is fine.

## 4. Next round: the older screens

Most screens were redesigned before round 10's one-surface rule and before the switches, segmented tabs, anchored dropdowns and mono icons existed. I haven't seen them since in Glass or Night. Next round I'll do the same kind of mobile-first pass on them as for World, the toolbar and the station picker.

**Please send portrait screenshots in Glass and Night** (headless is fine, at the phone's size) of:

| # | Screen | State |
|---|---|---|
| 1 | Train depot | With two trains inside, one selected |
| 2 | Buy a vehicle | The engine list with one selected and its details |
| 3 | Vehicle page | Orders tab while adding stops (the map with the "tap stations" state) |
| 4 | Signal picker | Open, with a signal stretch pending |
| 5 | Road toolbar + road stop picker | Open |
| 6 | Water toolbar, airport picker | Open |
| 7 | Town window | Including Local authority (the actions list) |
| 8 | Industry window | Plus Fund new industry (the list) |
| 9 | Company › Finances, Graphs, League | One shot each |
| 10 | Newspaper | Plus the message history |
| 11 | Main menu, New game, Save/Load | One shot each |
| 12 | World › Subsidies, Story, Goals | One shot each |
| 13 | Multiplayer | The server list and company choice |

Add **landscape shots of 1, 2, 7 and 9**: the side-panel layout matters most there.

## 5. Ranked list for this round

1. No cursor with touch (§1.1). Low–medium.
2. Undo labels with direction (§1.2), DONE as money actually spent (§1.4). Low.
3. Range estimate on steep land (§2.1). Low–medium.
4. Remove the Landscaping type chip; Corner's icons; the short Level & build line (§1.3, §1.5, §1.6). Low.
5. Queue rows with the player's choices (§2.3). Low.
6. The phone checks (§3).
7. The screenshots for the next round (§4).
