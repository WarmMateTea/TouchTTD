# Handoff: OpenTTD mobile UI, round 10 report → design (round 11) — DRAFT

From the implementation session. Branch `mobile-shell`. Details are in `docs/mobile/13-round10-implementation-log.md`.

**Draft:** this file is filled in as round 10 is built and is sent with the designer bundle at the end of the round, together with an APK release (project rule). Release: _to fill in_.

## Your §8 (the Build button's default): not changed, by the user's decision

Your §8 asked to flip the default so the Build button opens the Build sheet, and to rename the setting. **The user decided to keep it as it is**: the Build button reopens the last construction toolbar by default, and "Build button always opens the category picker" stays Off by default. It was the user's own request in round 1, so please treat it as settled and don't count it as a defect in screenshots.

Done from §8: the "Mobile layout:" prefix is gone from every row in Settings › Phone, and "Phones:" too. "Android:" stays, because it says the setting only applies there.

## Progress against your ranked list (§11)

_To fill in from the progress table of the round 10 log at the end of the round._

## Frosted while panning (your §9.1)

The ×8 blur (one box pass, sparse sampling) is only about 10 % cheaper than the full blur: the write-back, which blends every pixel with the tint, dominates, and the plain tint has to do it as well. Your rule is built in: the game times the first ten fast blurs and keeps the plain tint while panning when they average more than 0.75 ms a panel (about 1.5 ms a frame). _Phone frame time: to fill in._

## Questions

1. **Station picker, the outline of a station that joins another (§5):** the game's tile outline is a white sprite that can't take a company colour without new recolour sprites, and its blue is already the catchment ring. Would one fixed "joins" colour work for you (say select blue for the outline and a lighter ring for the catchment), or do you want the joined station's company colour (we'd add recolour sprites, or draw the outline as lines)?
