# TouchTTD changelog

What changed for players in each release. Releases are on [GitHub Releases](https://github.com/WarmMateTea/TouchTTD/releases); each installs over the previous one and keeps your saves. Newest first.

## android-33512 (17 Dec 2026)

**Shape the land.** Build › Landscaping is new:
- **Heights view:** the map is coloured by height, with a legend. It's on while Landscaping is open, and the round button under the tree button switches it.
- **Shape:** pick an area, then Level (to the lowest, most common or highest height, or a tile you tap), Raise 1, Lower 1 or Smooth. The map previews what goes up and down; one Undo puts it all back.
- **Brush:** paint the land with one finger (raise, lower, flatten; 1, 2 × 2 or 3 × 3 tiles). Undo takes back the last stroke.
- **Corner** (in More): move one corner of a tile a step at a time.

**Building:**
- Stations, airports, headquarters and funded industries offer to level uneven ground first, and show what will move. When levelling can't help, the status says what's in the way.
- A station that joins another outlines both; its catchment is a light dashed area.
- The station list shows every cargo waiting.
- Fixed: a station queued while paused could be built as a waypoint, not at all, or with picker settings changed afterwards.

**Look and feel:**
- Glass menus, lists and full-screen pages are no longer see-through. Glass panels keep their blur while the map moves.
- Settings: every on/off setting is a switch.
- The pill says "Paused while you were away" instead of a yellow banner.
- The queue sheet fits its rows; the empty vehicle list says what to do.
- Back never leaves the game.
- Fixed: garbled pixels in some panels on the phone.

## android-33495 (14 Dec 2026)

**Building**
- **Curve tool** (Track › More): tap two tiles and get the smoothest track between them. It has no sharp turns, can bridge water and tunnel through hills, and can level the ground on the way. A setting chooses tight, normal or gentle curves.
- **Level & build:** a station on uneven ground offers to level it first, and shows the cost. It works while paused too, through the queue. When levelling can't help, the status says why.
- Bridges are offered over valleys, and on road lines over water. Water that no bridge can cross is marked red.
- One Undo removes everything a resumed queue built. Queued items show their track pieces; a long press removes one.
- The track piece menu (long press on one piece) is a grid of pictures.

**Interface**
- New look in Flat, Glass and Night: one surface per window, tabs as a segmented control, roomier lists, bold titles and money.
- Construction toolbars: an Exit button, a round ✕ next to Build, a two-line status line. More is a titled sheet.
- Dropdowns open next to their button with the rest dimmed, and look the same everywhere.
- The station picker: big orientation buttons, − / + for tracks and length, a catchment switch.
- Company › Stations is a touch list: search, sort, one row per station.
- Sheets follow your finger when you drag them; lists scroll smoothly and glide.
- Back with nothing open opens the menu.

## android-33459 (10 Dec 2026)

- **Interface styles:** Classic, Classic dark, Flat, Glass (frosted, see-through panels) and Night.
- **Build sheet:** picks what to build, and remembers your recent tools.
- **Track:** tap a tile again to change the piece; second-tap laying (tap one end, then the other).
- **Bridges offered while laying track,** with chips to change or remove them.
- **Build while paused:** constructions wait in a queue and are built when the game resumes.
- **Other:** a button that hides trees, tap the map to close panels, grabber sheets.

## android-33331 (28 Nov 2026)

- **From depot to running train by touch:** tap a depot, "+ New train", buy an engine and wagons, add stops by tapping stations, Start.
- **Vehicles:** a trains list with profit.
- **Main menu:** Continue (your last game, paused), New game with presets, settings with search, save and load lists.
- **Controls:** finger-sized dropdowns everywhere; the top buttons sit beside the camera hole.

## android-33329 (26 Nov 2026)

- **Games survive switching apps:** leaving pauses and saves the game, and the next start continues where you left off.
- **Stations:** tap or drag a footprint, adjust it, move it, choose which station to join, Build and Undo.
- **Depots and waypoints:** depots face the track next to them; waypoints are reviewed before building.
- **Windows:** station, town and minimap windows made for touch.

## android-33327 (26 Nov 2026)

- **Review before building:** drag, see the cost, adjust the ends, Build, then Undo if needed. Bridges, tunnels, remove and demolish.
- **Touch gestures:** taps act on lift, one finger pans, lists scroll, a long press shows tooltips and land info, two fingers pinch to zoom.
- **Navigation bar:** the option to keep Android's navigation bar on screen.

## android-33320 and android-33318 (15 Nov 2026)

- **First test builds:** the touch shell (status pill, dock, Build and Menu, the World, Vehicles and Company sheets, news banner) on top of OpenTTD.
