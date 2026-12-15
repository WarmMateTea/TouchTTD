# Session state (for resuming after a context reset)

Last updated: 15 Dec 2026 (round 11 built, phone test next). Read this first, then `README.md` (the index) and `CLAUDE.md` (the project rules).

## Where the project is

- **Repo:** `/etc/easypanel/projects/touch-ttd` (the same checkout is also at `/root/projects/touch-ttd`). Branch **`mobile-shell`** on `github.com/WarmMateTea/TouchTTD`, a fork of OpenTTD. Push over HTTPS (`git push https://github.com/WarmMateTea/TouchTTD.git mobile-shell`); the server's SSH key isn't on the account.
- **Upstream:** merged up to `02fe4948be` (15 Nov 2026), which includes the SDL3 migration. Remote `upstream` = `github.com/OpenTTD/OpenTTD`.
- **Built and verified:**
  - **Round 1 (app shell):** status pill, hub dock, flyouts, hub sheets, mobile Town directory, news banner. Log: `01-shell-implementation-log.md`.
  - **Round 2 (track laying with review before building):** rail toolbar, pending selection with handles, live estimate, bridges, tunnels, undo, error routing. Log: `04-round2-implementation-log.md`.
  - **Touch gesture layer** (`src/mobile_touch.cpp`): tap on lift, pan, list scroll, long-press tooltips and land info, pinch and two-finger zoom. Verified on the phone; pinch tested by the user.
  - **Device polish (user requests of 25 Nov):** navigation bar setting, tool Cancel (✕ and the floating red Cancel), the sliding safe area, and a swiped-in bar moving the dock. Log: `05-device-polish-log.md`. The user confirmed it's "perfect".
  - **Background survival (26 Nov):** foreground service + notification while a game runs, pause and save when leaving the app, resume after a kill. Verified on the phone. Log: `06-round3-implementation-log.md` part A.
  - **Round 3 (26 Nov):** stations (tap/drag footprint, picker in the sheet, join, move, Undo), depots (auto-facing, Turn), waypoints, mobile town/station windows and minimap, edge-to-edge chrome, design fixes. Verified headless and on the phone (pinch on the minimap untested). Log: `06-round3-implementation-log.md` part B.
  - **Round 4 (27–28 Nov):** design fixes, touch dropdown, depot → New train → orders → Start, train list, main menu with Continue, New game with presets, confirmations, save/load, settings with search, top chrome against the cutout. Verified headless and partly on the phone. Log: `07-round4-implementation-log.md`.
  - **Android build:** `os/android/build.sh`, APK published as GitHub pre-releases (`android-<commit count>`); latest: `android-33331` (commit `86b70a1bc3`, 28 Nov, round 4). Logs: `02-android-build-plan.md`, `03-android-build-log.md`.

  - **Round 5 (28 Nov, in progress):** `handoffs/10-design-to-impl-round5.md`, built batch by batch in its order; progress table at the top of `08-round5-implementation-log.md`. Done: batch 1 (main menu logo/Continue, cells, settings fixes, dropdown titles), batch 2 (Settings with Game Options), batch 3 (signals), batch 4 (road and tram), batch 5 (other vehicles, refit), batch 6 (finances), batch 7 (industries), batch 8 (towns, subsidies, goals, news, land info), batch 9 (landscape, water, air), batch 10 (vehicle details, timetable, autoreplace, groups), batch 11 (company, colours, league, graphs), batch 12 (text input, numeric keyboard, help, about, high scores, text viewer, online content), batch 13 (tablets, first-run tips, multiplayer: server list, company choice, chat, "Building..."). **Round 5 is complete** and reported to the design session in `handoffs/11-impl-to-design-round6.md` (screenshots `screenshots/round5/`). Next: test round 5 on the phone (nothing was, the phone was offline all night).
  - **Round 6 (28 Nov, code done):** `handoffs/12-design-to-impl-round6.md`, items 1-11 of its ranked list built and tested headless (review fixes, footprints, refused join, airport/tree pickers, download progress, timetable editing, performance rating, story book, town/industry graphs, dock/airport join, skin hooks with Classic pixel-identical, Slate, Flat, Glass, ghost signals, infrastructure, newspaper picture, random face); item 12 (mono icon sheet) is artwork. Log: `09-round6-implementation-log.md`. Reported in `handoffs/13-impl-to-design-round7.md`. **Next: the device pass (§3 of the handoff), a script to run with the user on the phone**, then whatever the designer sends.

  - **Round 7 (29 Nov, in progress):** `handoffs/14-design-to-impl-round7.md`; log `10-round7-implementation-log.md`. Item 1 (device pass) partly done on the phone: 7 bugs fixed and pushed (`51de9e6887`, `13e76484b5`). **Waiting on the user** for the finger checks (1–5, 8–12, check 6 with a train's timetable), skin photos, and the "too small" list. Items 2–7 are built headless and pushed (review fixes, skin corrections and the Glass see-through fix, token changes, the face editor, money checks, graph chips, per-group autoreplace); item 8 (mono icons) is artwork. Reported in `handoffs/15-impl-to-design-round8.md` (revised 30 Nov as the whole round 8 package, sent to the designer by the user; the user also sends screenshots for a mobile-first UX review). Device pass done 30 Nov (round 7 log, part M); checks 3, 8 and 9 later. The round 7 APK (part K: Glass pan fix, borderless Glass buttons, menu text inset) is installed on the phone; the adb port changes when wireless debugging restarts (last: 43771); check typing on the phone (soft keyboard composition replaces the selection) and that text dialogs sit just above the keyboard (round 7 log, part I). **Next: wait for the round 8 design handoff**; the backlog's decided items (second-tap track laying) wait for it.

  - **Round 8 (2 Dec, started):** `handoffs/16-design-to-impl-round8.md`; log `11-round8-implementation-log.md`; icons in `media/mobile_icons/`. The user kept `gui.mobile_build_picker` as is (no "Build reopens the last toolbar" setting). Build in the design's ranked order (§8).
    - **Done (6 Dec):** all ten items built at least in part. See the progress table at the top of the round 8 log, parts A–T. The report to design is `handoffs/17-impl-to-design-round9.md`: what's built, the Night and Glass palette tables, the Frosted estimate, the user's new requests.
    - **Crash:** the "vanishing" game was fixed (`cee5b5e66b`): the year-end finances closed the toolbar with a construction pending, and the immediate invalidation asserted on `OWNER_NONE`. On Android the game now logs fatal errors with a backtrace (tag TouchTTD). Decode the offsets with the NDK's `llvm-addr2line` and that build's `libmain.so`, and keep a copy before the next build. Exit reasons are in `crash/exit-reasons.txt`.
    - **Round 9 (6 Dec):** `handoffs/18-design-to-impl-round9.md` (boards in `handoffs/round9-boards/`); log `12-round9-implementation-log.md` with a progress table. All ten ranked items and the user's tree button are built (parts A–R), with open sub-items listed in each part.
    - **APK:** the phone has `0b0ca0a413` (round 9, items 1–8 and the tree button), checked on the phone (round 9 log, part O).

    - **Round 10 (10–12 Dec, built):** `handoffs/20-design-to-impl-round10.md`; log `13-round10-implementation-log.md` (parts A–X, progress table at the top). All 11 ranked items built except §8's default (the user's decision) and what is listed as left in the table. The report is drafted in `handoffs/21-impl-to-design-round11.md` (two questions: the joined-station outline colour, Classic 2× sprites). **Next, with the phone:** install a fresh APK; check the touch rules (drag on the pill, tab drags, the grab band, long press on a queued item, the piece menu by long press), Frosted's frame time while panning (`mobile_frosted_stats`), bold in news and high scores; take the designer's screenshots (§11); publish the APK release and send the bundle. Phone has `7e1b93e4ec` (before parts L–AA). **Also built 12 Dec at the user's request:** stations level their ground (part Y), the Curve tool (parts Z, AA), a terraforming request in the handoff. The phone tests were interrupted (the user needed the phone): do them next, with a fresh APK; the user's own game must not be changed (review and cancel only).

    - **Round 10 reported (14 Dec):** release `android-33495`; the round 11 handoff is `handoffs/22-design-to-impl-round11.md` (concepts in `handoffs/round11-concepts/`, 6 new icons, 96 in the atlas).
  - **Docs for distribution (14 Dec):** TouchTTD front page in `README.md`, player docs in `docs/touchttd/` (player guide, changelog: one entry per release), a TouchTTD section in `CREDITS.md`, public-repo rules in `CLAUDE.md`. **History rewritten** (`14-history-rewrite.md`): screenshots recompressed in every commit, private addresses removed; commit hashes before 14 Dec changed, see `history-rewrite-commit-map.txt`.
  - **Round 11 (14–15 Dec, built):** log `15-round11-implementation-log.md`, parts A–G. All seven ranked items are built and tested headless:
    - A: heights view + Shape;
    - B: round 10 phone fixes;
    - C: levelling offered by constructions;
    - D: Brush;
    - E: Smooth and Corner;
    - F: join outline, Curve icon, cargo line;
    - G: Frosted shifted cache.

    **Next: the phone test and the report to design.** Build an APK and take the §4 screenshots in Glass and Night. Run `mobile_shape_bench 10` on hilly land for the estimate time, and `mobile_frosted_stats` while panning. Try Brush with a finger (two fingers pan), HQ and an industry on a slope, and the station cargo line. Reproduce the long-press cursor bug (backlog). Then write `handoffs/23-impl-to-design-round12.md`, publish the APK, add a player changelog entry and update the player guide (Shape, Brush, Corner, heights view).

## Waiting on

- **Phone tests for round 5**: the numeric soft keyboard for number boxes (batch 12), order long-press drag (touch only), everything of round 4 not yet tried on the phone.
- **The user asked to switch the phone back to the Claude app** after device testing (`adb shell monkey -p com.anthropic.claude -c android.intent.category.LAUNCHER 1`).
- **User's request for later:** the top chrome (status pill, minimap button) should slide with the safe area like the dock and maybe sit closer to the top edge (`backlog.md`).

## Working with the user's phone (Poco X7 Pro, Android 16)

- Reached over Tailscale: the phone is `<phone-tailscale-ip>`, the server `<server-tailscale-ip>`. MIUI often puts Tailscale to sleep, so the phone shows "offline". Ask the user to open Tailscale; `tailscale ping <phone-tailscale-ip>` confirms the link.
- **Use short timeouts** on adb commands (`timeout 10 adb ...`) and say "LINK-DOWN" fast when Tailscale drops (the user asked). When adb says "protocol fault": `adb kill-server`, start it, rescan the connect port.
- **Floating windows of other apps** (Tailscale's bubble) take the taps; ask the user to close them. **Crop screenshots below the status bar**; delete any that show notifications or other apps.
- **Pairing:** the user sends a pairing port and code → `adb pair IP:PORT CODE`. The connect port differs: find it with a TCP scan of ports 30000–50000 (Python asyncio), then `adb connect IP:PORT`. Restart the adb server on "protocol fault". The connect port has been 40389 recently.
- **Install:** `adb push app.apk /data/local/tmp/x.apk && adb shell pm install -r /data/local/tmp/x.apk`. Plain `adb install` stalls over this link. Check with `dumpsys package io.github.warmmatetea.touchttd | grep lastUpdateTime` (phone clock is UTC−3).
- **Drive it:** `adb shell input tap/swipe`, `adb exec-out screencap -p`. Console: `input keyevent 68`, `input text "setting%sNAME%sVALUE"`, `keyevent 66`. Portrait coordinates: the dock is at y≈2510 (bar shown) or ≈2650 (hidden); New Game at (400,1000); Generate at (610,1660).
- **Privacy:** read only `adb logcat -s TouchTTD:* SDL:*`. Never grep the whole log (it shows other apps' data). Don't keep screenshots showing the user's notifications.

## Standing preferences

- Document every step in `docs/mobile/` as it's done (the `CLAUDE.md` rule).
- Send screenshots with a .zip of them (also in memory).
- The user is learning C++ GUI work. `teaching-resume.md` has the learning path to pick back up.
- Commit and push when asked, with the attribution trailer from the system reminder.

## Gotchas learned the hard way

- Never wait on or kill processes with `pgrep -f`/`pkill -f` using text from the waiting command's own command line: it matches itself (and `pkill -f` kills the tool's own shell: exit 144).
- `IsMobileLayout()` is false at the main menu; windows reachable from it use `IsMobileMenus()`.
- In a vertical NWidget container, hide with `SZSP_HORIZONTAL`, not `SZSP_NONE`, or the window can't widen.
- `CommandResultCapture` can't nest (an assert); close its scope before calling code that may capture.
- Unsigned widget sizes (`current_x`) underflow in position math; cast to `int`.
- Skins: `IsMobileSkinned()` gates every hook; Classic must stay pixel-identical. Check with `tools/mobile/skin_screenshots.sh` (old binary in its own directory, see the round 6 log, item 6).
- `Window::window_class` is only set in `FinishInitNested()`; before it, use `window_desc.cls`.
- `MakeDropDownListStringItem`'s third argument masks (greys) the entry; the tick is `ShowDropDownList`'s `selected`.
- A vertical NWidget container with a non-resizable child can't resize horizontally (the LCM of resize steps is 0).
