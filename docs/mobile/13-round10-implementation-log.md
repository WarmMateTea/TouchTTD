# Round 10 implementation log

The design handoff is `handoffs/20-design-to-impl-round10.md`; its concept images are in `handoffs/round10-concepts/`. The icons (90, with the six new `piece_*`) replaced `media/mobile_icons/`, and the atlas was repacked (`tools/mobile/pack_icons.sh`).

## User decisions on the handoff

- **§8 (the Build button's default):** ignored, at the user's request (7 Dec). This is the round 1 rule the user asked to keep: Build reopens the last toolbar unless "Build button always opens the category picker" is on. **Tell the designer in the next handoff** that this was the user's decision, and that the setting stays as it is.
  - The second part of §8, dropping the "Mobile layout:" prefix from rows in Settings › Phone, is separate and can be done.

## Progress (the design's ranked list, §11)

| # | Item | State |
|---|---|---|
| 1 | One surface per window, footer strip in TrueType skins (§1) | Built (part A): one surface; controls keep shapes. Tab track, padding 12 not yet |
| 2 | The pill as one capsule, minimap and tree buttons, dock without border (§2) | Pill built (part C); queue chip in the pill, button sizes 40 not yet |
| 3 | World and list sheets, Finances, Glass Build sheet rows (§3) | Not started |
| 4 | Toolbar and More (§4) | Not started |
| 5 | Dropdowns anchored at their row (§6) | Not started |
| 6 | The Build setting's default (§8) | **Not doing** (the user's decision, above); the "Mobile layout:" prefix only |
| 7 | Station picker redesign (§5) | Not started |
| 8 | Queue preview (§7) | Not started |
| 9 | Bold as a second weight; piece icons in the long-press menu (§9.2, §9.3) | Not started |
| 10 | Frosted ×8 while panning; drag/tap and tab rules (§9.1, §9.5, §9.6) | Not started |
| 11 | Round 9 leftovers | Not started |

## Part A: one window, one surface (§1)

- `NWidgetBackground::Draw` sets `_mobile_skin_container` around `WWT_PANEL` and `WWT_INSET` frames.
- In the TrueType skins (FlatBorder, radius > 0), `MobileSkinDrawFrame`: the first container of a window's paint draws `DrawWindowSurface` over the **whole window** (`MobileSkinBeginWindowPaint(w)` records its size); all later plain containers (panel, title, inset) draw nothing. Controls (buttons, edit boxes, select/go) keep their shapes.
- `DrawWindowSurface`: radius 16, no border line, a 1 px white 14 % top highlight. Glass: one blur + tint. A window in the sheet slot rounds only the corners that are the slot's corners (`GetMobileSheetRect`), so tabs window + content read as one sheet.
- `FillRoundedRect` and `DrawFrostedPanel` take a corner mask.
- Also fixes the footer strip in the TrueType skins (no separate box any more).
- Finding: a window can be a stack of containers with none behind them all (town list: search row, list, footer), so the surface is drawn for the window rect, not the first container's rect.
- Screenshot: `screenshots/round10/P-one-surface-glass-night-flat.png`.

## Part B: release and phone (10 Dec)

- **Published** `android-33459` (`a55cb9d134`) as a GitHub pre-release: the first since round 4. New project rule (CLAUDE.md): publish an APK with every designer bundle and name it in the handoff.
- **Phone:** the same build installed; World in landscape checked in Night and Glass (one surface, the tabs, the search row). Screenshot: `screenshots/round10/PHONE-world-night-glass-landscape.png`. The user's skin (Classic) was restored through Settings, and the phone was left on its home screen, as it was found (the new rule: leave the phone as found).
- **Finding:** console commands typed with `adb input text` now fail on the phone: the soft keyboard capitalises the first letter ("Setting … not found"). Use the Settings screen instead, or type a lowercase command another way.
- **Finding:** in Glass, the World sheet on a dark map looks nearly the same as Night: the blur + 62 % tint hides most of the map. Left for the designer.

## Part C: the pill as one capsule (§2)

- Glass and Night: `MobileStatusWindow::OnPaint` draws one capsule over the window (`DrawMobileCapsuleSurface`: the window surface with radius = half the height, blurred in Glass), then a round soft circle behind pause (`DrawMobileSoftCircle`) while not paused, then the widgets with ghost frames: pause in select while paused (▶), fast-forward in select while on, the date and money plain.
- Layout: new empty widgets `WID_MS_PAD_LEFT/TOP/BOTTOM` (end of the enum) give the 4 px inner padding only in the floating skins; pause and fast-forward are 32×32 there and the capsule is 40 tall. Other skins are unchanged (pads 0).
- `MobileSkinBeginWindowPaint(nullptr)` marks the surface as drawn, so the first container doesn't add a second one.
- Screenshot: `screenshots/round10/P-pill-one-capsule-night.png` (normal, paused, fast-forward).

## Part D: the queue chip, the round map buttons (§2)

- Glass and Night: while constructions are queued, `MobileStatusWindow::DrawWidget(WID_MS_INFO)` draws a chip "N queued" right after the money (`DrawMobileQueueChip` in `mobile_skin.cpp`: select at 35 %, radius = half its 24 px height, white text) instead of "Paused · N queued". The other skins keep the text.
- `UpdateWidgetSize` adds the chip's width (sized for two digits, `GetParamMaxDigits(2)`) while the queue is non-empty; `refresh_interval` re-inits the pill and calls `RelocateMobileWindows` when the queue goes between empty and non-empty (`shown_queue`).
- A tap on the chip opens the queue sheet (`queue_chip` remembers where it was drawn, in window coordinates); a tap elsewhere on the info opens the Company hub, as without a queue.
- Minimap and tree buttons: 6 from the right edge in the floating skins (was the 8 px chrome margin, also the screen-corner clamp), the tree button 6 below the minimap. They are already 40 and round there (capsule).
- New string `STR_MOBILE_STATUS_QUEUED_CHIP`.
- Tested headless (Glass, portrait): pause, lay track, Queue → chip appears; tap it → queue sheet; remove the item → the pill shrinks back. Screenshot: `screenshots/round10/P-pill-queue-chip-glass.png`.
- **Tip:** `Rect` has no `IsEmpty()`; for "maybe a rectangle" use `std::optional<Rect>`. `DrawWidget` is `const`, so a rect remembered there for clicks must be `mutable`.
- Still open in §2: the dock check on the phone.
