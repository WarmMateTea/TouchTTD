# Mobile UI project docs

> **These are development notes**, for whoever continues the work: how the touch layout was designed (the handoffs) and built (the round logs). Players want [the player guide](../touchttd/player-guide.md) and [the changelog](../touchttd/changelog.md).

Work notes for the touch-first mobile layout of this OpenTTD fork. **Resuming work? Start with [`session-state.md`](session-state.md).** The project rule (see `/CLAUDE.md`) is that every step is documented here as it's done.

| File | What's in it |
|---|---|
| [`00-toolchain.md`](00-toolchain.md) | Build, run, headless screenshots; tips |
| [`01-shell-implementation-log.md`](01-shell-implementation-log.md) | Round 1 (app shell): steps, findings, bugs, verification |
| [`02-android-build-plan.md`](02-android-build-plan.md) | Android: what exists, how the build works, delivery options, what's needed from the user |
| [`03-android-build-log.md`](03-android-build-log.md) | Android: toolchain install, upstream merge, vcpkg, Gradle project, first APK, publishing |
| [`04-round2-implementation-log.md`](04-round2-implementation-log.md) | Round 2 (laying track): steps, findings, verification |
| [`05-device-polish-log.md`](05-device-polish-log.md) | Navigation bar, cancelling tools, sliding layout (user requests of 25 Nov) |
| [`06-round3-implementation-log.md`](06-round3-implementation-log.md) | Background survival and auto-pause on Android (part A); round 3: stations, depots, waypoints, info windows in the sheet, design fixes (part B) |
| [`07-round4-implementation-log.md`](07-round4-implementation-log.md) | Round 4: design fixes, touch dropdown, depot → train → orders (part A), the menus (part B) |
| [`08-round5-implementation-log.md`](08-round5-implementation-log.md) | Round 5: the big one, batch by batch |
| [`09-round6-implementation-log.md`](09-round6-implementation-log.md) | Round 6: polish, the remaining windows, skins |
| [`10-round7-implementation-log.md`](10-round7-implementation-log.md) | Round 7: the device pass, skin corrections, review fixes |
| [`11-round8-implementation-log.md`](11-round8-implementation-log.md) | Round 8: the Build sheet and labelled toolbars, the vehicle window, Night and Glass, mono icons, tables |
| [`12-round9-implementation-log.md`](12-round9-implementation-log.md) | Round 9: exact skin colours, every skin reviewed (Classic dark replaces Slate, Flat rework), Build sheet v2, track pieces, bridges while laying, queue while paused, tree toggle |
| [`13-round10-implementation-log.md`](13-round10-implementation-log.md) | Round 10: one surface per window, the pilot shell, toolbar and More, anchored dropdowns, station picker, queue preview, bold weight |
| [`16-round12-implementation-log.md`](16-round12-implementation-log.md) | Round 12: no cursor with touch, Undo labels, range estimates, queue rows with choices, scripted touch (`mobile_touch`) |
| [`15-round11-implementation-log.md`](15-round11-implementation-log.md) | Round 11: heights view, Shape, Brush, Smooth, Corner, levelling offers, round 10 phone fixes, Frosted shift, first phone test, queue and blitter fixes |
| [`14-history-rewrite.md`](14-history-rewrite.md) | 14 Dec 2026: the screenshots in the history recompressed, private addresses removed, old→new commit map |
| [`backlog.md`](backlog.md) | Things for later steps, with context |
| [`teaching-resume.md`](teaching-resume.md) | Where the learning stands and how to continue it with the new code |
| `handoffs/` | Documents passed between sessions (mentor, design, implementation), numbered in order |
| `screenshots/round1/` | The built shell (L = landscape, P = portrait, D = desktop) |
| `screenshots/round2/` | The built round 2 (L = landscape, P = portrait) |
| `screenshots/android/` | From the user's phone |
| `screenshots/round3/` | Round 3 (L = landscape, P = portrait headless; A = phone crops) |
| `screenshots/round4/` | Round 4, headless (L = landscape, P = portrait) |
| `screenshots/round5/` | Round 5, headless (L = landscape, P = portrait, T = tablet) |
| `screenshots/round6/` | Round 6, headless (L = landscape, P = portrait, T = tablet) |
| `screenshots/round2-reference/` | Desktop reference shots the designer asked for (rounds 2–4) |
| `screenshots/round11/` | Round 11 report, headless at phone size (Night, Glass) |
| `screenshots/round7/` … `round10/` | Rounds 7–10, headless (L = landscape, P = portrait); `round10/phone/` from the phone |
| `screenshots/device-polish/` | The device polish of 25 Nov |

Screenshots are committed as 8-bit PNGs at most 1222 px wide (14 Dec: the full-size ones were removed from the history to keep clones small). Full-size designer bundles go on the GitHub release instead.

## Handoffs, in order

1. `00-mentor-handoff.md`: the original mentoring brief (goal, architecture, learning path)
2. `01-impl-to-design-initial-brief.md`: brief that started the design session
3. `02-design-to-impl-round1.md`: design round 1 (app shell), the spec that was built
4. `03-impl-to-design-round2.md`: round 1 results, answers to the feasibility questions, input for round 2
5. `04-design-to-impl-round2.md`: design round 2 (laying track): rail toolbar, review before building, bridges, tunnels, undo
6. `05-impl-to-design-round3.md`: round 2 results, answers to the round 3 questions, device findings
7. `06-design-to-impl-round3.md`: design round 3 (stations, depots, info windows, inset and polish fixes)
8. `07-impl-to-design-round4.md`: round 3 results, open questions, round 4 feasibility answers; asks for trains/orders **and the menus**
9. `08-design-to-impl-round4.md`: design round 4: buying a train, depot, train window, orders; the menus (main menu, new game, settings, save/load, confirmations)
10. `09-impl-to-design-round5.md`: round 4 results, user requests (title and Continue fonts), round 5 feasibility answers
11. `10-design-to-impl-round5.md`: design round 5, every remaining group in 13 batches (fonts, settings, signals, road, vehicles, finances, industries, towns/news, landscape/water/air, details/timetable/groups, company/graphs, content/help/text input, tablets/tips/multiplayer)
12. `11-impl-to-design-round6.md`: round 5 results (all 13 batches, headless only), differences from the spec, what fought, untested items, questions for round 6 (keyboard tracking, refused company joins, ghost signals, what a skin may change)
13. `12-design-to-impl-round6.md`: design round 6: review fixes, footprints, refused-join dialog, the remaining desktop windows ranked, a device test script, and the skins (what a skin may change, tokens for Classic / Slate / Flat / Glass, build order)
14. `13-impl-to-design-round7.md`: round 6 results (items 1-11, skins with screenshots in both orientations), token findings (palette mapping), questions (map labels and the skin font, Glass bar transparency), the device pass still to run
15. `14-design-to-impl-round7.md`: design round 7: review of round 6 (single Cancel, timetable chips, empty story book, headings, infrastructure costs, newspaper body, Exit colour), skin corrections (scrollbars, clear button, ✕ sprite, map text shadow, Flat select tokens, Glass green and 65 % darkening, Slate desaturation), answers (labels may follow the skin font, palette is fine for v1, Glass (preview), face editor on tapping the face), the round 7 ranking
16. `15-impl-to-design-round8.md`: round 7 results (device pass findings and fixes, review fixes, skin corrections, the Glass see-through fix, palette values actually used, backlog items), questions (⚠ in errors, Classic secondary grey, ✕ in Classic, Glass top strip, mono icons)
17. `16-design-to-impl-round8.md`: design round 8: the Build sheet and labelled toolbars with a type chip, second-tap laying, "tap the map to close panels", the vehicle window rebuilt (list, page, card, orders drag), Night skin and the Glass/Night shell, the Frosted Glass estimate, tables and scrolling tokens, the mono icon sheet (84 icons, `media/mobile_icons/`), answers and smaller fixes
18. `17-impl-to-design-round9.md`: round 8 report to design: what was built against the ranked list, the Night and Glass palette tables (as drawn), the Frosted Glass estimate, and new requests from the user's phone session (Build sheet review, cycling track pieces, autobridge, queueing while paused)
19. `18-design-to-impl-round9.md`: design round 9: exact RGB colours and anti-aliased corners, a ranked problem list per skin (Slate becomes Classic dark, Flat reworked), every-skin fixes (type sizes, rows without the "i" column, search row, sheet heights), Build sheet v2, track piece cycling, bridges offered while laying track, a build queue while paused. Its boards are in `handoffs/round9-boards/`
20. `19-impl-to-design-round10.md`: round 9 report to design: everything built against the ranked list, the Frosted Glass numbers from the phone, cap heights, the skins for a critical pass, and the decisions needed (font weight, piece icons, queue outlines, grabber gap, tab swipes)
21. `20-design-to-impl-round10.md`: design round 10: one surface per window in the TrueType skins, the pill as one capsule, World and list sheets, the toolbar and More, the station picker redesign, dropdowns anchored at their row, the queue drawn as ghosts, bold as a second weight, piece icons. Concepts in `handoffs/round10-concepts/`
- `handoffs/21-impl-to-design-round11.md`: round 10 report to design (sent 14 Dec, release `android-33495`).
- `handoffs/22-design-to-impl-round11.md`: design round 11: shaping the land (heights view, Shape, Brush, Corner), round 10 phone fixes, answers (concepts and 6 new icons in `handoffs/round11-concepts/`).
- `handoffs/23-impl-to-design-round12.md`: round 11 report: what's built, where it departs from the design, bugs fixed, phone checks still open, questions; screenshots in `screenshots/round11/`.
- `handoffs/24-design-to-impl-round12.md`: design round 12: fixes from the round 11 screenshots, answers, and the screens to send for round 13.

## Code map

- `src/mobile_gui.cpp`, `src/mobile_gui.h`, `src/widgets/mobile_widget.h`: the shell
- `src/town_gui.cpp`, `src/station_gui.cpp`, `src/smallmap_gui.cpp`: mobile layouts of the town directory and window, station window, minimap
- `src/mobile_vehicle_gui.cpp`: depot sheet, New train (and road vehicle, ship, aircraft), vehicle window with orders, adding stops, vehicle lists, refit
- `src/mobile_company_gui.cpp`: finances and the loan
- `src/mobile_industry_gui.cpp`: industry directory, industry window, Fund new industry
- `src/mobile_toolbar.cpp`: the construction toolbar base shared by the landscape, water and airport toolbars
- `src/mobile_saveload_gui.cpp`, `src/mobile_newgame_gui.cpp`, `src/mobile_settings_gui.cpp`: save/load, New game, Settings; the main menu is a layout in `src/intro_gui.cpp`
- `src/mobile_app.cpp`, `src/mobile_app.h`: app life cycle on phones (pause and save when leaving, resume after a kill)
- `src/mobile_touch.cpp`: the touch gesture layer
- `src/mobile_build.cpp`, `src/mobile_build.h`: review before building (pending selection, estimates, undo)
- `src/rail_gui.cpp`, `src/bridge_gui.cpp`: mobile layouts of the rail toolbar and bridge list
- `tools/mobile/`: headless run and screenshot scripts
- `src/os/android/android_bridge.cpp`: calls from the game into the Android activity (JNI)
- `os/android/`: Android build (`build.sh`, vcpkg manifest and triplet, Gradle project from SDL3's template)
- `src/mobile_skin.cpp`, `src/mobile_skin.h`: skins of the mobile layout (token table, drawing hooks), round 6
- `src/mobile_network_gui.cpp`: multiplayer in the mobile layout (company choice, chat button and sheet), round 5 batch 13.
