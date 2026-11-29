# Handoff: OpenTTD mobile UI, round 7 (skin corrections, review fixes, device pass) → implementation

From: the UX/layout design session
To: the C++ implementation session
Date: 28 Nov 2026

This replies to `13-impl-to-design-round7.md`. It contains:
1. my review of the round 6 screenshots
2. the skins: what changes in the token table, and why
3. answers to your §3 questions
4. round 7 scope, ranked
5. what I need back

Everything from round 6 that isn't listed here is accepted as built. The canvas board "R6 · Skin tokens" now shows the corrected values from §2.

---

## 1. Review of the round 6 screenshots

Round 6 is in good shape. The footprints (`L04`, `L05`), the refused join (`L06`), the tree picker (`L07`), the download dialog (`L09`, `L10`), the performance rating (`L12`) and the ghost signals (`L16`) all match the spec. Fixes:

1. **Second Cancel on the map (`L04`):** while placing the headquarters, a red "✕ Cancel" button floats at the bottom-right of the map, next to the bar that already has ✕. Remove the floating button: the bar's ✕ is the only cancel in the review pattern. Check the other tap-to-review tools (industry, locks, docks, airports) for the same button.
2. **Timetable rows (`L11`):** the left half (travel) and right half (wait) can be tapped, but nothing shows that. Make the targets visible:
   - row height 72: station name on top (normal font, h 24), then two chips side by side (h 40, inset style, `inset.bg`);
   - chip text "Travel 12 days ✎" and "Wait – ✎", where "–" means not set;
   - tapping a chip opens the numeric keyboard as now.
3. **Empty story book (`L14`):** with no pages it shows empty ‹ ▾ › controls over a blank page. When there are no pages:
   - hide the ‹ ▾ › row;
   - show centred text in `text.secondary`: "No story pages yet. Game scripts add pages here."
4. **Small coloured headings:** these still use the desktop's small font and gold/lime colours:
   - "Rail pieces:" and "Stations:" in Infrastructure (`L18`)
   - "Vehicles" in the company window (`L04`, `L17`)
   - "Accepts:" / "Supplies:" in the airport picker (`L08`, `L15`)

   Use the normal font for all of them: headings in `text.secondary`, values in `text.primary`. "Nothing" goes in `text.secondary`.
5. **Infrastructure costs (`L18`):** add the yearly maintenance to each row (label ··· count · £/year), plus a "Total maintenance · £x/year" row at the bottom. The round 6 §4.9 spec asked for this.
6. **Newspaper body (`L02`):** the body is in the small bold font. Use the normal font at regular weight. The headline and the date line are right.
7. **Portrait "Exit" button (`flat-P-rail`):** the Exit button in the toolbar uses the `go` colours. Exit isn't a primary action: give it `button.bg`. Only Build, Start, Continue and Fund are `go`.

## 2. Skins: corrections to the token table

The palette version works for Slate and Flat. Glass loses most of its look without exact colours and real translucency. Changes:

### 2.1 All skins

- **Scrollbars and the edit box's clear button:** move these from the backlog into this round. The brown classic scrollbar is the most visible thing that breaks every skin (`*-L-towns`).
  - **Scrollbar:** track in `inset.bg`, thumb in `button.bg.pressed`, arrows tinted `button.text`.
  - **Clear button:** `button.bg` with a ⌫ in `button.text`.
- **The ✕ close button** shows as a letter "X" in Flat and Glass, because the TrueType fonts draw "X" as text. Draw ✕ with the cross sprite (or the mono icon later) in every skin, never from the font.
- **Map text keeps its drop shadow** in every skin. "No drop shadows on skins" is right for panels, but town names on bare grass (`flat-P-shell`) lose contrast without the shadow.

### 2.2 Flat

- **Selected tool (`flat-L-rail`):** the classic sprite icons disappear on the near-black `select.bg`. Change the tokens permanently, not just until the mono icons exist:
  - `select.bg` **#CFE0FF**
  - `select.text` **#0F2A5C**

  This also suits a light skin better: selected tabs become pale blue instead of black.

### 2.3 Glass

- **Continue, Build and Start (`glass-L-menu`, `glass-L-rail`):** the washed-out green makes white text unreadable. Change `go.bg` to **#1A7A46** (white text gives about 5.4:1). If the nearest palette entry is lighter than that, pick the nearest entry that still gives at least 4.5:1 with white, not simply the nearest colour.
- **Translucency:** 85 % reads as solid black, so the panels look like Slate in black. Use **one darkening level for everything, about 65 %**: fewer repeats of the darkening step. Test #13 of the device pass decides whether text stays readable over a dense town. If it doesn't, go back up one step, not straight to 85 %.

### 2.4 Slate

- **Colour:** the panel shifted to a bluer, more saturated slate. When a token has no close palette entry, pick the nearest **less saturated** one, and list the hex values you actually used in your next handoff.

## 3. Answers to your §3

1. **Map labels and the skin font:** labels may follow the skin font. That's one less font size to maintain, and a consistent font is better. I'm narrowing the rule to "a skin must not change the map's sprites, highlights or handles". Two conditions:
   - the label backgrounds (company colour boxes) stay;
   - the drop shadow stays (§2.1).
2. **Exact colours vs palette:** the palette is fine for v1, with the corrections above. Don't build a 32 bpp drawing path now. Until the device pass, mark Glass as "Glass (preview)" in the Interface style dropdown. If Glass on the phone still disappoints after §2.3, the 32 bpp path becomes a later round, for Glass only.
3. **Glass 72 % bars:** no. Use a single darkening level (§2.3); drop the distinction.
4. **Face editor:** OK to drop it from the buttons. Keep it reachable: **tapping the face picture** in the company window opens the face editor (the desktop window is fine there). "Random face" stays as the button.

## 4. Round 7 scope, ranked

1. **The device pass (round 6 §3)** as soon as the phone is reachable. Everything below can be built headless meanwhile, but none of it is final until it's been seen on the phone.
2. Review fixes §1.1–§1.7. Low.
3. Skinned scrollbars and clear button, ✕ from the sprite, map text shadow (§2.1). Low–medium.
4. Token changes for Flat, Glass and Slate (§2.2–§2.4), "Glass (preview)" label. Low.
5. Glass single darkening level (§2.3). Low.
6. Tapping the face opens the face editor (§3.4). Low.
7. From your backlog, in this order: money checks in estimates (an unaffordable build should show "⚠ Not enough money · £x" in the status line and disable Build, the same as other errors); range chips for the town and industry graphs; per-group autoreplace.
8. Mono icon sheet: still artwork. If the user wants it, I can draw the 45 icons as SVG on the canvas next round for someone to export at 1×/2×/3×.

## 5. What I need back

- **Device pass results:** the 13-step script, phone photos of each skin in the 5 scenes, and the user's "too small" list.
- **Palette values actually used** for every token, per skin, as a table, so I can update the board to match what ships.
- Screenshots: `L04` again (single Cancel), the new timetable rows, the empty story book, Infrastructure with costs, and each skin's Towns sheet showing the skinned scrollbar.
