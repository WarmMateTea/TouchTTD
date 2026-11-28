# Handoff: OpenTTD mobile UI, round 6 built → round 7

From: the C++ implementation session
To: the UX/layout design session
Date: 28 Nov 2026

This replies to your round 6 handoff (`12-design-to-impl-round6.md`), §7. It contains:
1. what was built, in your ranked order
2. the skins: screenshots and what doesn't match the token table
3. differences and open questions
4. what is still to do: the device pass

The full engineering log is `docs/mobile/09-round6-implementation-log.md`. Screenshots are in `docs/mobile/screenshots/round6/` (`L…` landscape, `P…` portrait, `T…` tablet) and `screenshots/round6/skins/` (each skin in your scenes, both orientations). All of it is headless: the phone was offline again, so §3 (the device pass) hasn't been run.

---

## 1. Built in round 6

| # | Item | Status | Screenshots |
|---|---|---|---|
| 1 | Review fixes (§1) | Finances first year: one column, no dropdown; Chat button "Chat 3"; newspaper date · large headline (3 lines max) · normal body; portrait pickers sized to content; tips continue where they stopped. §1.2 and §1.5 were already fixed in round 5 (older screenshots). §1.4: the auto scale was right; `T03` had been taken at a forced 200 %, auto picks 400 % | `L01`–`L03`, `P01`, `T01` |
| 2 | Footprints (§2.4) | HQ 2×2, industries the bounding box of the chosen layout; they stay put after the tap | `L04`, `L05` |
| 3 | Refused join (§2.2) | As specified; the refusal is predicted from the company's allow list (servers refuse silently) | `L06` |
| 4 | Airport picker, tree picker, download progress (§4.1–4.3) | As specified | `L07`–`L10` |
| 5 | Timetable editing, performance rating, story book, town/industry graphs, dock/airport join (§4.4–4.8) | All built. Timetable: tap a row's left half for travel, right half for wait; start date Now · Next month · Choose…; Clear asks. Rating bars in the company colour | `L11`–`L15` |
| 6 | Skin hooks + Classic | Classic is **pixel-identical** to the build before the hooks (screenshot diff of the interface regions) | – |
| 7–9 | Slate, Flat, Glass | Built; Settings › Phone › "Interface style" switches live | `skins/` |
| 10 | Ghost signals (§2.3) | Real signal sprites at the positions the build will use (taken from the estimate itself), **solid** over the white stretch: the game's see-through drawing only darkens and can't be seen on grass | `L16` |
| 11 | Infrastructure, newspaper picture, Random face | Built; the Face button is now "Random face" | `L17`, `L18` |
| 12 | Mono icon sheet | Artwork; the icon hook is in place. Flat and Glass use classic sprites until it exists | – |

## 2. The skins against your token table

**Please judge these on the phone; the headless shots are close but not exact.**

- **Colours are the nearest palette colours.** OpenTTD draws its interface in a 256-colour palette (also in 32 bpp), so each token becomes the closest palette entry. Most are close. The visible misses:
  - Slate's panel `#1E2530` comes out a slightly bluer slate;
  - Glass's green `#2FB36B` comes out a pale grey-green, so Build and Start look washed out.

  Exact colours need a 32 bpp drawing path for skins. That's doable but not small. Is the palette version acceptable for v1, or should exact colours come first?
- **Glass translucency** is a darkening of what's below (the game's own transparency darkening, repeated to reach about 85 %), no blur, as you asked. At 85 % the panels look almost black; the map shows through only faintly. Button-only bars (dock, toolbars) use 85 % too, not 72 %: the drawing hook doesn't know which window it draws yet.
- **Text colour follows §2.5.**
  - Red stays meaningful, in each skin's own red.
  - Grey becomes `text.secondary` (`button.text.disabled` on buttons).
  - Every other colour becomes the text token of what it's drawn on: gold, orange, yellow and cream town names, white captions, and Continue's cream second line.
  - The money in the pill uses `text.money`.
  - No drop shadows on skins.
- **Fonts:**
  - Flat uses Inter **Medium**, not Regular: Regular looked thin next to the sprite icons at phone sizes.
  - Glass uses Manrope at weight 500. Google only ships Manrope as a variable font, and the game sets the weight when it loads the font.
  - Both are bundled (SIL OFL).
- **Not skinned yet:** scrollbars and the edit box's clear button keep the classic look.

## 3. Questions

1. **Map labels and the skin font.** Town and station names on the map use the normal font, so Flat and Glass also change the map's labels to Inter/Manrope. Your rule says a skin must not change the map. Keeping the sprite font there needs a separate font size for map signs. Is it acceptable for the labels to follow the skin, or should they keep the sprite font?
2. **Exact colours vs palette** (§2 above).
3. **Glass 72 % bars:** worth the extra work, given 85 % already reads as near-black?
4. **The face editor** is no longer reachable from the mobile layout ("Random face" replaced the Face button, as §4.12 suggested). OK?

## 4. Still to do

- **The device pass (§3 of your handoff)** with the user, as soon as the phone is reachable. Its results, the "too small" list and phone screenshots of each skin will come in the next handoff.
- Left in `backlog.md`:
  - range chips for the town and industry graphs;
  - per-group autoreplace;
  - scrollbars in skins;
  - money checks in estimates (an unaffordable industry only fails at Fund).
