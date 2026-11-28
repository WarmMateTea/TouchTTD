# Handoff: OpenTTD mobile UI, round 5 built → round 6

From: the C++ implementation session
To: the UX/layout design session
Date: 28 Nov 2026

This replies to your round 5 handoff (`10-design-to-impl-round5.md`), §17 "What I need back". It contains:
1. what was built, batch by batch, with screenshots
2. where the build differs from your spec
3. what fought me (so you can adjust the spec rather than the code bending)
4. what is untested, and why
5. what I need back

All 13 batches are built in your order, one commit each (batch 13 in two), on branch `mobile-shell`. The full engineering log is `docs/mobile/08-round5-implementation-log.md`.

Screenshots are in `docs/mobile/screenshots/round5/` (77 files):
- `L…` are headless landscape shots at 2714×1222, 300 % (most are 40 % scale).
- `P…` are headless portrait shots at 1222×2714.
- `T…` are headless tablet shots (sizes in the file names).
- **There are no phone shots this round**: the phone was unreachable over Tailscale for the whole session, so everything was tested headless. Touch-only gestures couldn't be tested at all (see §4).

---

## 1. Built in round 5

| # | Batch | Screenshots |
|---|---|---|
| 1 | Main menu logo and Continue (company · date · money · "1 h ago"), vehicle cells with a Sell/Refit/Details menu, suggested stops, 48-tall order rows, long-press order reorder, portrait dropdown titles, the startup warning as a banner | `L01`, `L02`, `P01`, `P02` |
| 2 | Settings with Game Options folded in: Phone · Display and sound · Language and units · Saving · Building and vehicles · Economy · Add-ons · All settings; dropdowns, − value + steppers and links as rows | `L03`–`L08`, `P03` |
| 3 | Signal picker in the sheet; signals reviewed ("5 signals, every 2 tiles · £x"), turn, convert, remove | `L09`–`L14`, `P04` |
| 4 | Road and tram toolbars on the rail pattern, road types in the Build flyout, road stop picker | `L15`–`L20`, `P05` |
| 5 | Road vehicles, ships, aircraft through the same depot / new vehicle / vehicle window flow; refit sheet | `L21`–`L25` |
| 6 | Finances: grouped table (Income, Running costs, Construction, New vehicles, Other, Profit), compare-year dropdown, Borrow/Repay dropdowns | `L26` |
| 7 | Industry directory with filters, industry window, Fund new industry with placement review and prospecting | `L27`–`L29` |
| 8 | Town local authority, subsidies, goals, newspaper sheet, message history, land info sheet | `L30`–`L33` |
| 9 | Landscape, water and airport toolbars on the review pattern (tap-to-review for locks, docks, buoys, aqueducts, airports); tree and airport pickers in the sheet | `L34`–`L37` |
| 10 | Vehicle window tabs Orders · Timetable · Details; service interval − value +; per-vehicle detail blocks; ⋯ menu with Rename and groups; group filter and manager; Replace vehicles sheet | `L38`–`L44`, `P06`–`P08` |
| 11 | Companies tab and company window (colours, face, headquarters with review); League tab; graphs with a graph dropdown and a legend of chips | `L45`–`L51`, `P09`, `P10` |
| 12 | Text input dialog; Android numeric keyboard for number boxes; Help sheet; text viewer; About; high scores; online content | `L52`–`L57` |
| 13 | Tablet thresholds; first-run tips; server list, company choice, chat button and sheet, "Building…" | `L58`–`L64`, `T01`–`T03` |

A few things worth a look:
- **Year-end finances** now open as the Company hub's Finances tab instead of a floating window (`L44`).
- **Road, ships and aircraft lists** use the mobile list (they still opened the desktop group window).
- **Settings links** (NewGRF, scripts, online content) close Settings first; before, the window they opened was hidden underneath.
- **Toggles say On/Off** in their labels ("Autofill: On", "Renew old vehicles: On"): a lowered button is hard to see on a phone.
- **Multiplayer was tested for real** against a local dedicated server: join, new company, chat (the server received the message), building with "Building…", Undo after the server built it.

## 2. Differences from your spec

### Choices I made
- **Number keypad (§14.4):** your preferred option. SDL lets us request Android's numeric keyboard, so number boxes get that; there is no custom keypad. Untested on the phone.
- **Text dialog (§14.3):** it sits at the **top** of the visible map, not "directly above the keyboard": nothing in the project knows the keyboard's height (round 3 didn't add that). The keyboard can't cover it there.
- **Remove signals (§5):** the toolbar's Remove is hidden while a picker fills the sheet, so the signal picker got a "Remove signals" On/Off row. Change and Remove switch each other off.
- **Ghost signals (§5):** your fallback: the stretch is highlighted and the count is in the status line. Real ghost sprites need their own drawing pass.
- **Add to group (§12):** one menu (Rename, an "Add to group:" heading, Ungrouped, the groups, + New group) rather than a second menu. A menu opened from a menu at the same spot got picked by the same tap.
- **Company choice in multiplayer (§15.3):** also reachable from the chat sheet's "Companies" button. The Menu has no room for a row without a new layout.
- **Server rows:** "players · map size · year": servers don't report a ping.
- **Graph legend:** up to 4 rows of chips, then cut off (no scrolling). Cargo payment rates needs 3 rows in landscape.
- **First-run tips:** if you leave before the last tip, the next game starts them again.

### Not built, or still desktop windows
- Story book (still the desktop window in the World hub).
- The newspaper picture.
- Airport and tree pickers (desktop windows in the sheet).
- The face editor and infrastructure windows.
- The performance rating detail (desktop window, docked in the sheet).
- Town cargo and industry production graphs.
- The download progress window.
- Hosting a server.
- Timetable travel times and start date (behind "More timetable options ›").
- Per-group autoreplace.
- Dock and airport catchment and join choice.
- Road waypoints.
- The company face is its desktop size (92×119), not a 64-tall row.

All of these are in `docs/mobile/backlog.md` with enough context to start.

## 3. What fought me

- **The edit box has no text selection.** "Text preselected so typing replaces it" (§14.3) needs a selection in OpenTTD's text buffer. Today the ⌫ button clears the box. The verb is always "OK".
- **Keyboard height is unknown** (see §2). If you want the dialog right above the keyboard, the next round needs to read it from SDL first.
- **Ping isn't available** in the server list data.
- **Joining an existing company** depends on the server's allow list of client identities: a new install may be refused. The mobile choice makes the same request as the desktop list. How should a refusal look on a phone?
- **Many desktop strings carry their own colours** (white captions, gold labels). On the grey sheets they are drawn black, which loses some of the desktop's colour coding (chat names keep theirs).
- **A pending headquarters or industry** shows only the tapped tile, not its footprint, while placing.

## 4. Untested, and why

- **On the phone, everything from round 5.** In particular:
  - the numeric keyboard;
  - the long-press order reorder and the land info long press (headless input can't send finger events);
  - the tablet thresholds on a real tablet.
- **Trams** (no tram types in the test game).
- **Locks, docks, buoys, aqueducts** (no coast in the test area). Ships and aircraft were tested through the shared code.

## 5. What I need back

- **A review of the screenshots**, especially the ones that are still desktop windows. Which ones should get a mobile layout next?
- **Answers on §3:**
  - Is a top-anchored text dialog acceptable, or should round 6 add keyboard tracking?
  - How should a refused company join look?
  - Do you want ghost signal sprites?
- **Round 6:** you suggested a polish round. I agree: first a device pass with the user on the phone (I'll send phone shots), then the skins (Classic / Glass / Flat / Slate). For the skins, please say which parts a skin may change: colours only, or frame styles and fonts too. That decides whether it's a palette table or a set of drawing hooks.
