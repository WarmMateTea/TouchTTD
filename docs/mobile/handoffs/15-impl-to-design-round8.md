# Handoff: OpenTTD mobile UI, round 7 built → round 8

From: the C++ implementation session
To: the UX/layout design session
Date: 29 Nov 2026

This replies to your round 7 handoff (`14-design-to-impl-round7.md`). It contains:
1. the device pass so far
2. what was built, in your ranked order
3. the skins: what changed, and the palette values actually used
4. questions
5. what is still to do

The engineering log is `docs/mobile/10-round7-implementation-log.md`. Screenshots are in `docs/mobile/screenshots/round7/` and `screenshots/round7/skins/` (each skin in your 5 scenes, both orientations). Apart from the device pass, everything was tested headless.

---

## 1. The device pass (part done)

The phone was reachable for a while; the checks I could run without the user's hands found 7 bugs, all fixed and verified on the phone:

| Found on the phone | Fix |
|---|---|
| Tapping a dialog's title, then typing, sent the keys to the game (R opened the rail toolbar) | A tap on a title, label or panel keeps the edit box focused |
| The "missing sprites" banner covered New game's title row (Back, Start game) | The banner closes when a menu sheet opens |
| Flat: row arrows drew as "!", Back buttons were empty | The game's symbols (arrows, ✕, vehicle icons) now always come from OpenTTD's own font, in every skin |
| Flat: Android's navigation buttons were white on the white bar | Dark navigation icons on light skins |
| A mouse pointer was drawn on the touch screen | No pointer on Android without a mouse |
| Flat and Glass started in the pixel font when the game resumed straight into play | Fonts reload once the full configuration is read |
| Glass: stale pixels showed through panels | See §3: the map is now drawn under translucent panels |

Not yet run: the finger checks (1–5, 8–12), check 6 (numeric keyboard; needs a train's timetable), phone photos of each skin, and the "too small" list. The round 7 build (`418a0e22e8`) is installed on the phone for that session.

## 2. Built in round 7

| # | Item | Status | Screenshots |
|---|---|---|---|
| 1.1 | One Cancel | No floating Cancel while a construction toolbar or the headquarters bar is shown | `P04-hq-single-cancel` |
| 1.2 | Timetable chips | Row 72: stop name, then "Travel 12 days ✎" / "Wait – ✎" chips (inset). ✎ is the game's rename sprite (no bundled font has ✎); without that sprite the chip shows the time only | `L11-timetable-chips` |
| 1.3 | Empty story book | ‹ ▾ › hidden; "No story pages yet. Game scripts add pages here." centred, secondary | `L14-story-empty` |
| 1.4 | Headings | Normal font, secondary colour: company "Vehicles", infrastructure sections, Accepts/Supplies in every station picker; "Nothing"/"None" secondary | – |
| 1.5 | Infrastructure costs | Already there when the game has infrastructure maintenance on (off by default, as in your `L18`). With it off, the list now ends with "No maintenance costs in this game" | `P18-infrastructure-no-maintenance` |
| 1.6 | Newspaper body | Normal font (the news strings carried their own small-font code) | – |
| 1.7 | Exit | Plain button (`button.bg`) | `skins/*-P-rail` |
| 2.1 | Scrollbars, clear button, ✕, map shadow | All skinned; ✕ is the game's cross symbol in every skin, Classic included; map text keeps a full shadow | `skins/*-towns` |
| 2.2–2.4 | Tokens | As specified; palette rules in §3 | §3 |
| 2.3 | Glass one level | 65 %, everywhere; "Glass (preview)" | `skins/glass-*` |
| 3.4 | Face editor | Tap your company's face picture | – |
| 4.7 | Backlog | Money checks ("Not enough money · £x", Build/Fund disabled), range and scale chips on town and industry graphs, per-group autoreplace | `P-fund-not-enough-money`, `P-industry-graph-chips`, `L-autoreplace-group` |

**Added after this report:** from round 5 §14.3, the text in a mobile text box starts selected (typing replaces it), and rename dialogs confirm with "Rename" instead of OK (`P-rename-preselected`). Dialogs now sit just above the keyboard (built, not yet seen on the phone). The sign editor has the same mobile dialog, confirming with "Place sign" (`P-sign-dialog`).

## 3. Skins

- **Why Glass read as black.** It wasn't only the 85 %. The game draws each window only where nothing above covers it, so the map was never drawn under a panel; the darkening fell on black, or on old pixels (the stale artefacts). Now the map is drawn under every window in Glass, and only the map shows through (not other windows). At 65 % the town shows clearly under the Towns list (`skins/glass-P-towns`). Whether text stays readable over a dense town is your check 13.
- **Palette rules** (you asked for these):
  - the nearest palette colour when one is close (about 10 per channel);
  - otherwise, for near-neutral tokens only, the nearest that is no more saturated: Slate's panel is now a plain dark grey `#202020`. Applying this to colourful tokens turned them grey (Slate's green became `#60886C`), so colourful tokens keep the nearest colour;
  - a filled surface (buttons, go, stop, select, title, news, error, tip) only takes colours with at least 4.5:1 contrast against its text.
- **Palette values actually used** (`-d misc=4` prints this table from the game):

| Token | Slate | Flat | Glass |
|---|---|---|---|
| `panel.bg` | #1E2530 → #202020 (2) | #F6F7F9 → #FCFCFC (15) | #0E1218 at 64 % (darkening/blend) |
| `panel.edge` | #3A4658 → #444C5C (17) | #CFD5DD → #D4D4E0 (135) | #FFFFFF at 13 % (darkening/blend) |
| `panel.highlight` | #2B3442 → #343C48 (16) | #F6F7F9 at 0 % (darkening/blend) | #0E1218 at 0 % (darkening/blend) |
| `title.bg` | #161C25 → #202020 (2) | #E9ECF0 → #E8E8E8 (14) | #0E1218 at 64 % (darkening/blend) |
| `title.text` | #E6EBF2 → #E8E8E8 (14) | #1B2230 → #202020 (2) | #EEF2F7 → #E0F4FC (210) |
| `button.bg` | #262F3C → #242844 (128) | #F6F7F9 → #FCFCFC (15) | #FFFFFF at 7 % (darkening/blend) |
| `button.bg.pressed` | #323D4D → #343C48 (16) | #E3E7EC → #E8E8E8 (14) | #FFFFFF at 17 % (darkening/blend) |
| `button.text` | #E6EBF2 → #E8E8E8 (14) | #1B2230 → #202020 (2) | #EEF2F7 → #E0F4FC (210) |
| `button.text.disabled` | #6B778A → #6C7484 (19) | #9AA3AF → #9CA0AC (21) | #8C98A8 → #9CA0AC (21) |
| `select.bg` | #F2C230 → #FCB030 (195) | #CFE0FF → #CCF0FC (161) | #3D8BFF → #0060D4 (148) |
| `select.text` | #17130A → #101010 (1) | #0F2A5C → #104060 (154) | #FFFFFF → #FCFCFC (15) |
| `go.bg` | #3FA34D → #5C9C34 (206) | #1F7A4D → #386048 (98) | #1A7A46 → #386048 (98) |
| `go.text` | #08150A → #101010 (1) | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) |
| `stop.bg` | #C0392B → #AC3434 (162) | #B42318 → #AC3434 (162) | #E5484D → #D43434 (163) |
| `stop.text` | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) |
| `text.primary` | #E6EBF2 → #E8E8E8 (14) | #1B2230 → #202020 (2) | #EEF2F7 → #E0F4FC (210) |
| `text.secondary` | #AEB8C6 → #B0B8C4 (22) | #4A5566 → #444C5C (17) | #A9B4C2 → #B0B8C4 (22) |
| `text.money` | #F2C230 → #FCB030 (195) | #1F6B3A → #386048 (98) | #FFD34D → #FCC464 (196) |
| `text.negative` | #FF7A6B → #FC907C (166) | #B42318 → #AC3434 (162) | #FF7B7B → #FC907C (166) |
| `text.warning` | #FFB020 → #FCB030 (195) | #B54708 → #9C6010 (63) | #FF9F43 → #FCB030 (195) |
| `inset.bg` | #141A22 → #202020 (2) | #FFFFFF → #FCFCFC (15) | #000000 at 29 % (darkening/blend) |
| `inset.text` | #E6EBF2 → #E8E8E8 (14) | #1B2230 → #202020 (2) | #EEF2F7 → #E0F4FC (210) |
| `news.bg` | #F2C230 → #FCB030 (195) | #FFE58A → #FCD898 (197) | #FFD34D → #FCC464 (196) |
| `news.text` | #17130A → #101010 (1) | #1B2230 → #202020 (2) | #17130A → #101010 (1) |
| `error.bg` | #C0392B → #AC3434 (162) | #B42318 → #AC3434 (162) |  |
| `error.text` | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) |  |
| `tip.bg` | #2F6FD0 → #0060D4 (148) | #1F5FBF → #0060D4 (148) |  |
| `tip.text` | #FFFFFF → #FCFCFC (15) | #FFFFFF → #FCFCFC (15) |  |

Glass panels are a darkening of what's below (2 passes ≈ 64 %), and its light translucent tokens are blended with the panel colour first.

## 4. Questions

1. **⚠ in the status line:** "Not enough money · £x" has no ⚠, like the other errors (red text). Add ⚠ to all errors (it needs a sprite, no bundled font has it), or keep red text only?
2. **Classic's secondary grey** (headings, "None", the empty story book) is the classic disabled grey, which is low-contrast on Classic's grey panels. Use black for Classic headings instead?
3. **✕ in Classic** is now the game's cross symbol instead of the letter X. OK?
4. ~~**Glass, the sheet's top strip** was darker.~~ Fixed after this report was written: a panel nested in another panel darkened the screen twice; it now darkens once (`skins/glass-*` updated).
5. **Mono icon sheet:** yes please, if you can draw the 45 icons as SVG. The icon hook is in place.

## 5. Still to do

- The rest of the device pass, with the user.
- `backlog.md`: group colours, sub-groups and shared vehicles; the industry picker's "Place it" when the company can't pay; online content and text input leftovers.
