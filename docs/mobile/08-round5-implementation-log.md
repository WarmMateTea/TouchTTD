# Round 5 implementation log

Design input: [`handoffs/10-design-to-impl-round5.md`](handoffs/10-design-to-impl-round5.md), every remaining group in 13 batches, built in its order. The user asked for this to run through the night; an hourly reminder (session cron, :05) resumes the work from this log and `git log`.

## Progress

| Batch | Status |
|---|---|
| 1. Fonts, main menu, cells, fixes, leftovers | done, headless (order drag needs the phone: touch only) |
| 2. Settings with Game Options folded in | done, headless |
| 3. Signals | done, headless |
| 4. Road and tram | done, headless (tram untested: no tram types in the test game) |
| 5. Other vehicles and refit | done, headless with road vehicles (ships, aircraft need docks and airports: batch 9) |
| 6. Finances | done, headless |
| 7. Industries | done, headless |
| 8. Towns, news and land info | done, headless (land info needs a long press: phone; story book still desktop) |
| 9. Landscape, water and air | done, headless (locks, docks, buoys, aqueducts untested: no coast in the test area) |
| 10. Details, timetable, autoreplace, groups | done, headless (landscape and portrait) |
| 11. Company, league, graphs | done, headless (landscape and portrait) |
| 12. Online content, help, text input | done, headless (numeric keyboard needs the phone) |
| 13. Tablets, first run, multiplayer | done, headless (multiplayer against a local dedicated server) |

## Batch 1: fonts, main menu, cells, fixes, leftovers (§2, §3)

### Steps
- **Main menu logo (§2.1)** (`intro_gui.cpp`): the panel's header draws the same "OPENTTD" letter sprites as the title behind the menu (`DrawLogo()`, `GetLogoSize()`, widget `WID_SGI_VERSION` reused as the header), scaled to the header; no version text in it.
- **Continue (§2.2)**: one normal font, colour for the hierarchy: the play sprite, "Continue · <company>" in white over "<date> · <money> · <n min/h/days ago>" in cream. The company, date and money come from the save's header: `GetMobileSaveHeader()` (new, `mobile_saveload_gui.cpp`, shared with the save list). The file name is never shown.
- **Startup warning** ("missing 143 sprites") → `ShowMobileMenuBanner()` (new, `mobile_gui.cpp`): the red banner, beside the panel in landscape, above it in portrait (`PlaceMobileMenuBanner()`, called from `SelectGameWindow::PlaceMobile()`); closing it moves the panel back up (`MobileErrorWindow::Close()`).
- **Panel height fits its content** in landscape; Quit is a plain text button.
- **Vehicle cells (§3.2)** (`mobile_vehicle_gui.cpp`): `DrawTrainStrip()` draws cells of at least 40×40 with the sprite centred; a tap opens a touch dropdown Sell (+£x) · Refit… · Details (`ShowVehicleCellMenu()`), in New train and in the train window's Details tab. The separate Sell buttons are gone; selling the engine still asks.
- **Suggested stops (§3.3)**: full-width rows of 32 ("+ Bondinghead South"), only as many as there are, only while adding stops (`WID_MTR_CHIP_FIRST` is one panel).
- **Order rows (§3.4)**: 48 tall, flags line in the normal font.
- **Long-press reorder of orders (E2)**: new `Window` virtuals `OnLongPress()`, `OnLongPressMove()`, `OnLongPressEnd()` (`window_gui.h`); the gesture layer has a new mode `TouchMode::ItemDrag` (`mobile_touch.cpp`): a long press on a window that accepts it drags an item instead of showing the tooltip. The train window lifts the order, draws the drop line, and posts `MoveOrder` on release.
- **Settings (§3.5)**: help in the normal font, 2 lines with "...", tapping the row's text shows all of it; values in the normal font; the page label over a search hit is black; the search box is 32 tall.
- **Portrait dropdown title (§3.6, E1)** (`dropdown.cpp`): a title row (`WID_DM_TITLE`, in `WID_DM_TITLE_SEL`) over the portrait sheet, from the opening button's text, or its tooltip for a dropdown button (whose text is the current value). Windows whose dropdowns open from a list name them with a new virtual, `Window::GetMobileDropDownTitle()`: Settings (the setting's name), the train window (the order's destination, the vehicle model) and New train (the vehicle model).
- **Settings over the shell**: `WindowClass::MobileSettings` now has its own z-priority level between dropdowns and the shell windows (`GetWindowZPriority()`); round 4 had put it with the on-screen keyboard, which is *below* the shell, so the status pill covered its title row.
- Normal font everywhere the handoff's global text rule asks (save/load rows, New game, minimap legend, train window).
- **"Building…" for multiplayer (E3)**: moved to batch 13 with multiplayer, as the handoff says.

- **Dropdowns from colourless widgets**: the vehicle cell menu opens from the strip (a `WWT_EMPTY`, no colour), and the dropdown copies its button's colour: an assertion in `DrawFrameRect()`. `ShowDropDownListAt()` now uses grey for a widget without a colour.
- Screenshots: `screenshots/round5/` (`L01`–`L08` landscape, `P01`–`P03` portrait), headless.

### Findings
- **An edit box ignores `SetMinimalSize()` for its height**: `NWidgetLeaf::SetupSmallestSize()` *assigns* `size.height` from the font for `WWT_EDITBOX` instead of taking the maximum. Set the height in the window's `UpdateWidgetSize()`, which runs afterwards.
- **`GetWindowZPriority()` counts down through fall-throughs**: a class listed *earlier* in the switch is higher. The shell classes are above `OnScreenKeyboard`; anything that must cover the shell needs a case above them.
- A dropdown button (`WWT_DROPDOWN`) shows the current value as its text; its tooltip is the only label it has.
- The headless runner's 300% asks for 300 but the game picked 250% at 1222×2714 portrait (`_gui_scale`), so pixel coordinates from older screenshots can be off.

## Batch 2: Settings with Game Options folded in (§4)

### Steps
- **Shared Game Options functions** (`settings_gui.cpp`, declared in `settings_gui.h`): the Game Options window's dropdown and slider handlers became free functions, and the desktop window now calls them, so the two can't drift apart: `BuildCurrencyDropDownList()`/`GetCurrencyLabel()`/`ChangeCurrency()`, `BuildAutosaveDropDownList()`/`GetAutosaveLabel()`/`ChangeAutosaveInterval()`, `BuildLanguageDropDownList()`/`ChangeLanguage()`, `BuildBaseSetDropDownList()`/`GetBaseSetLabel()`/`ChangeBaseSet()` (new `enum class BaseSetType`), `ChangeVolume()`, `ChangeGUIScale()`.
- **Option rows** (`mobile_settings_gui.cpp`): `MobileOption` is a row that isn't a setting of the tree: a dropdown, a − value + stepper, or a link that opens a window. Sections list them by key (`"opt.language"`) next to setting names; `MobileSettingRow::option` marks them. Search covers them too, with their section as the page.
- **Sections:** Phone · Display and sound (interface size, base graphics + "Check for updates", base sounds, base music, music and effects volume) · Language and units (language, currency, the seven `locale.units_*` settings) · Saving (autosave interval, autosaves to keep, autosave on exit) · Building and vehicles · Economy, towns, competitors · Add-ons (NewGRF, AI and game scripts, Online content) · All settings. The section that opened the Game Options window is gone.
- **Interface size:** 250–400% in 25% steps when the screen's short side is under 1600 px (phones), else 100% to the maximum. Applied like the desktop slider on release (`_gui_scale_cfg`, `AdjustGUIZoom()`, `ReInitAllWindows()`).
- **Base graphics** can only change at the main menu (as on desktop); it then reloads the menu (`_switch_mode = SwitchMode::Menu`, what the desktop does when its window closes). Its help line adds the missing-sprites warning.
- **Volumes:** steppers in 10% steps of the 0–127 range.
- **Row dropdowns open at the row's control** (`ShowRowDropDown()` → `ShowDropDownListAt()` with the control's rectangle): opened from the whole list widget, the landscape dropdown was placed against the list's top edge with room for one row, and the list was drawn lowered.
- **Settings refits after a rotation or a new interface size**: `RelocateMobileSettings()` (called from `RelocateAllWindows()`) fills the safe area again, or reopens the other orientation's layout on the same section. Before, Settings kept its old pixel size.
- **Setting names with the value in the middle** ("stop by default at the {value} of the platform") showed a double space; it's now "at the ... of the platform".
- Not done: hold-to-repeat on steppers (backlog); text size (the build has no separate font zoom, so the row is omitted as the handoff allows); Town name style already sits in New game › Advanced options (the desktop window).

### Findings
- **Units, autosave on exit, volumes and the interface size are not all settings of the tree**: the units are (`locale.units_*`, dropdowns with `SettingFlag::GuiDropdown`), but language, currency, base sets and interface size are handled only by the Game Options window, and `gui.max_num_autosaves` has no title string (so it can't be listed as a setting row).

### Tips (batches 1–2)
- **The gesture layer only reads finger events** (`SDL_EVENT_FINGER_*`), so long presses and item drags can't be driven with `xdotool` on Xvfb; taps can, as mouse clicks.
- **Headless games left running eat the CPU**: eight forgotten instances made a full build take an hour (load average 25 on 4 cores). `tools/mobile/stop_headless.sh` now stops every headless OpenTTD using the private config, whatever its display, and checks that they're gone. Check with `ps -C openttd,Xvfb`.
- Changing `english.txt` or a widely included header rebuilds nearly everything (~20 min on this server when it's idle): group string changes.

## Batch 3: Signals (§5)

### Steps
- **Picker** (`rail_gui.cpp`, `_nested_mobile_signal_builder_widgets`, `BuildSignalWindow` with `mobile`): in the sheet slot (`MobileShowInSheet()`), title and ✕ (drops the tool), Electric / Semaphore, the type buttons in three columns (sprite and short name; path signals only unless the "show signal types" setting says all), spacing − "every N tiles" +, "Change existing signals" On/Off, and **"Remove signals" On/Off** (see below). The type buttons reuse the `WID_BS_ELECTRIC_*` widgets; the variant comes from the radio. New widgets `WID_BS_TITLE`, `WID_BS_CLOSE`, `WID_BS_MOBILE_ELECTRIC`, `WID_BS_MOBILE_SEMAPHORE`, `WID_BS_REMOVE`, appended to the enum.
- **The toolbar shows its picker plane** (status · ✕ · Build) while the signal picker is open, as with stations.
- **Review flow** (`mobile_build.cpp`): `DDSP_BUILD_SIGNALS` is always reviewed. A tap stores where in the tile it landed (`PendingSelection::fract`, from `_tile_fract_coords`), so the replay puts the signal on the same track and side. Status texts: "1 signal · £x", "5 signals, every 2 tiles · £x", "Turn signal · £x" (a tap on an existing signal; new `MobileBuildKind::Change`, green **Change**), "Turn signal 2 times" (each further tap on the pending signal adds a turn, `PendingSelection::cycles`, replayed that many times), "Convert 2 signals" (Change on, red **Convert**), "Remove 3 signals" (red **Remove**), and "Done · £x" after building.
- **Counts come from the cost**: every signal costs the same (`_price[Price::BuildSignals]`, plus `ClearSignals` when converting; `ClearSignals` alone when removing), so the estimate's cost divided by it is the count, end signal included. Counting from the spacing missed the end signal.
- **Spacing and type changes update the pending row live** (`MobileBuildReestimate()` after every picker click).
- **Dragging with Change on converts the stretch** in the mobile layout: `HandleAutoSignalPlacement()` passes `convert` to `BuildSignalLong` (the desktop ignores drags with its convert button on).
- Hints: "Tap a track for one signal, or drag along it" / "Tap or drag over signals to remove them".
- **Ghost signals**: the fallback from the handoff (the selection highlights the tiles; the count is in the status line). Real ghost sprites need a drawing pass of their own (backlog).
- Screenshots `L09`–`L14`, `P04`.

### Findings
- **The toolbar's Remove is hidden while a picker fills the sheet** (the tools row goes to the picker plane), so the handoff's "Remove mode" row had no way in. The picker got a "Remove signals" toggle that drives the toolbar's remove mode (`ToggleRailButton_Remove()`); Change and Remove switch each other off.
- `_tile_fract_coords` (`viewport_func.h`) is where in its tile the cursor is, 0–15 each way; `GenericPlaceSignals()` picks the track and side from it.
- Changing only the text of existing strings rebuilds in seconds; adding string IDs regenerates `table/strings.h` and rebuilds most files.

## Batch 4: Road and tram (§6)

### Steps
1. **Toolbar** (`road_gui.cpp`): `BuildRoadToolbarWindow` got the rail toolbar's mobile machinery: `mobile`/`landscape`, landscape bar and portrait two rows (`_nested_mobile_road_{landscape,portrait}_widgets`), status · Turn · ✕ · Build/Undo/Show tools, Exit, `UpdateMobileWidgets()`, `UpdateMobileHint()`, `GetToolKind()`. One layout serves road and tram; `OnInit()` sets the type's sprites and the tram tooltips. New widgets `WID_ROT_CATEGORY` … `WID_ROT_SHOW_TOOLS`, appended.
2. **More flyout** (`MobileRoadMoreWindow`, reusing `WindowClass::MobileRailMore` and the `WID_RMORE_*` buttons; new `WID_RMORE_SEL_ROW2` hides the second row for four tools or fewer): road — one-way, convert, road NE-SW, road NW-SE (portrait: bridge and tunnel first); tram — the same without one-way.
3. **Category** opens the Build flyout with **road or tram types** (`MobileBuildMenuWindow` now lists `TypeRow`s for rail or road); the flyout anchors to `WID_ROT_CATEGORY` for the road toolbar.
4. **Mobile layout of the shell**: `GetMobileConstructionToolbar()` (rail or road) replaces `GetMobileRailToolbar()` in the layout pass, rotation (`RecreateMobileRoadToolbar()`) and plane updates (`UpdateMobileRoadToolbarPlanes()`).
5. **Review flow** (`mobile_build.cpp`): selections know their toolbar (`PendingSelection::IsRoad()`); remove mode is per toolbar (`IsRemoveModeActive()`/`SetRemoveMode()`, new road exports `IsRoadRemoveModeActive()`, `SetRoadRemoveMode()`, `IsRoadOneWayModeActive()`, `SetRoadOneWayMode()`); depots (`PostRoadDepot()`, facing the only adjacent road of the kind being built) and tunnels (`PostRoadTunnel()`) as rail. Reviewed: autoroad/road X/Y (setting, or always when removing or one-way), stops, stop removal, road conversion, demolish, bridges.
6. **One-way roads**: a tool of its own in the mobile layout (the desktop's toggle). It's autoroad with the one-way flag over existing road: pending "Change one-way · £0" → **Change**; each further tap on the pending stretch adds a turn ("Change one-way 2 times"), replayed that many times (`PendingSelection::one_way`, `cycles`).
7. **Stops** behave as station footprints (`PendingSelection::IsRoadStop()`): a tap is one tile, a drag an area; catchment of bus or lorry stops; join candidates and the join dropdown as for stations (`PlaceRoadStop()` posts with the mobile join choice); Undo removes the stops (`RemoveRoadStop`, keeping the road). On a tapped tile a drive-through stop takes the road's axis and a bay faces the only adjacent road (`GetMobileRoadStopDirection()`). Status "1 bus stop · £150", "…, joins X", "Done · £x".
8. **Stop picker** (`_nested_mobile_road_stop_picker_widgets`, `BuildRoadStationWindow` with `mobile`): in the sheet; title Bus stop / Lorry stop / Tram stop / Freight tram stop; Drive-through / Bay with previews; Facing (four previews) or "Follows the road"; Show catchment area; join dropdown; accepts/supplies once placed. Trams and drive-through-only NewGRF stops hide the bay choice. New widgets `WID_BROS_TITLE` … `WID_BROS_JOIN`, appended.
9. Screenshots `L15`–`L20`, `P05`.

### Findings
- **A road stop's callback builds road to connect a bay** (`CcRoadStop` → `ConnectRoadToStructure()`), and that follow-up fails with "Already built" when the road is there. The capture took it for the result; road stops now use `CommandResultCapture::first_only`, as depots do.
- `ShowBuildRoadToolbar()` keeps the open toolbar only for the same road/tram kind; switching kind closes and reopens.
- The desktop's one-way button is disabled unless a road tool is selected (`UpdateOptionWidgetStatus()`); the mobile layout re-enables it after every click because it's a tool there.
- A widget ID from one toolbar's enum used on the other toolbar silently picks an unrelated widget (the flyout first anchored to a road button through `WID_RAT_CATEGORY`).

### Not done
- Road waypoints have no mobile tool (not in the handoff's toolbar table).
- The "Type" dropdown for NewGRF road stop classes (as for rail stations, backlog).

## Batch 5: Other vehicles, refit (§7)

### Steps
1. **One set of windows for every vehicle type** (`mobile_vehicle_gui.cpp`), rather than three copies:
   - `MobileDepotWindow` takes the depot's `VehicleType`: lists the primary vehicles in a road depot, ship depot or hangar (trains still with free wagon chains); "+ New road vehicle / ship / aircraft"; Clone with the type's cursor.
   - `MobileTrainWindow` works on any `Vehicle` (`GetTrain()` now returns `const Vehicle *`): stops are any station the vehicle can use (`CanVehicleUseStation()`), and buoys for ships (go-to-waypoint orders); the details strip is one cell for a non-train (`DrawVehicleStrip()`), summary `GetVehicleSummary()`; "+ Add vehicles" is for trains only.
   - `MobileTrainListWindow` lists any type, with descs for `TrainList`, `RoadVehicleList`, `ShipList`, `AircraftList`, so the Vehicles hub's Road/Ships/Aircraft tabs get the trains-list layout.
   - Hooks: `ShowDepotWindow()`, `ShowVehicleViewWindow()` and `ShowVehicleListWindowLocal()` use the mobile windows for every type.
2. **Buy view for road vehicles, ships and aircraft** (`MobileNewVehicleWindow`): one list (as the desktop filters it: the depot's road type, the hangar's airport), "+ £x" buys a complete vehicle with `CcBuildPrimaryVehicle`, whose vehicle window then opens **adding stops** (`_mobile_open_adding_stops`).
3. **Refit** (`MobileRefitWindow`, new widgets `WID_MRF_*`): an overlay in the sheet over the window it was opened from (‹ returns); for a train of several vehicles "Whole train" / "Only this vehicle" (preset to only this, since it opens from a vehicle cell); the cargoes the vehicle (or train) can take, with a colour swatch and "30 bags of mail → 40 …" from a `QueryCost` refit; "Cost £x" and Refit (disabled until another cargo is picked); "Stop in a depot to refit" otherwise. `ShowVehicleRefitWindow()` opens it in the mobile layout except for order refits.
4. **Depots and bays beside a road**: both now also face the one road that *runs past* them, not only road that ends at them (the depot's and stop's callbacks connect it). Before, a depot beside a straight road said "check the entrance".
5. Texts made generic: "No vehicles here yet", "Clone", "No vehicles yet", "Depot faces the road".
6. Screenshots `L21`–`L25`: road depot sheet, New road vehicle, a bus adding stops from the suggestions, the bus running, refit while running.

### Findings
- **Orders for road vehicles, ships and aircraft must have the stop location "far end"**: `CmdInsertOrder()` refuses near end and middle for anything but trains, and `Order`'s default isn't far end. The desktop sets it the same way.
- `CanVehicleUseStation()` covers bus vs lorry stops, articulated road vehicles on bays, helicopters vs planes; no need to check facilities by hand.
- Stock temperate vehicles hardly refit (engines and most wagons carry one cargo); the refit list was checked for layout and the "not in a depot" state only.

### Not done
- Subtypes of a cargo in the refit list (NewGRF), and refitting from the New train strip before the train exists is the same window.
- Ships and aircraft tested only through the shared code (no docks or airports in the mobile layout yet).

## Batch 6: Finances and the loan (§8)

### Steps
- **New file** `src/mobile_company_gui.cpp` (+ `.h`, in `src/CMakeLists.txt`) for the company's windows; `MobileFinancesWindow` (class `Finances`, so the Company hub's Finances tab and the status pill's money open it; `ShowCompanyFinances()` hooks it in the mobile layout). New widgets `WID_MFIN_*`.
- **Table**: "<year> so far" against a year picked in a dropdown (last year by default, or the year before); group rows Income · Running costs (vehicles, property maintenance, loan interest) · Construction · New vehicles · Other, a tap opens a group's non-zero categories; Profit, shaded. Costs red with "-", zero as "-". The table scrolls by pixel (rows of 32 and 24).
- **Loan**: "Loan £x of £max · interest y%" and the bank balance; **Borrow ▾** (£10,000 · £50,000 · Maximum) and **Repay ▾** (£10,000 · £50,000 · Everything) as touch dropdowns, impossible entries disabled with the reason as their text ("Maximum reached", "not enough money", "No loan to repay"); `IncreaseLoan`/`DecreaseLoan` with `LoanCommand::Amount` or `Max`, no confirmation.
- Screenshot `L26`.

### Findings
- **`Company::yearly_expenses` keeps costs positive and income negative** (`[0]` is this year, `[1]` last year, `[2]` the year before); the table negates them.
- The desktop's category names (`STR_FINANCES_SECTION_*`) carry `{GOLD}`; drawing them black needs `ExtendedTextColourFlag::Forced` (and `NoShade`, or they keep a shadow).
- `Money` is `OverflowSafeInt`: a `?:` with a literal `0` on one side doesn't compile; write `Money{0}`.

## Batch 7: Industries (§9)

### Steps
- **New file** `src/mobile_industry_gui.cpp` (+ `.h`), hooked into `ShowIndustryDirectory()`, `ShowIndustryViewWindow()` and `ShowBuildIndustryWindow()` in the mobile layout. New widgets `WID_MIND_*`, `WID_MIV_*`, `WID_MBI_*`.
- **Directory** (World › Industries): Produces / Accepts filters (any, or a cargo some industry type produces or accepts), sort (Name · Type · Production · Transported); rows of 48 with the map colour, name and "168 tonnes of coal · 0% transported" (two cargoes, then "..."), and an (i) button. A row scrolls the map to the industry; (i) opens it. "+ Fund new industry" at the bottom.
- **Industry window**: Produces (cargo colour, "<n> last month", "<p>% transported" red at 0) and Accepts (with what's waiting); the hint "Nobody serves this Coal Mine yet…" when nothing is transported; Show on map · Cargo chain · Production (the desktop windows; `ShowIndustryCargoChain()` is a new export wrapping the static `ShowIndustryCargoesWindow()`). ‹ returns to the directory when opened over it.
- **Fund new industry**: the types the game lets you fund (raw industries only when the setting allows), each with "Produces X · £cost"; a tap expands it to produces/accepts and **Place it · £x** (or **Prospect · £x** when raw industries are prospected; "Can't be funded now" when a NewGRF says no). Place it → tap the map → a review footer in the window: "Factory · £609,375", ✕, **Fund** (the seed and layout are kept, so the estimate and the construction are the same industry). Prospect asks first ("Prospect for a coal mine for £x? It may find nothing.").
- The floating red Cancel doesn't show for Fund new industry, which has its own ✕ (`WantToolCancel()`).
- Screenshots `L27`–`L29`.

### Findings
- **The script API generator chokes on non-ASCII characters in widget comments** (`‹` in a `///<` comment of `mobile_widget.h` broke the generated `script_window.hpp`). Keep widget enum comments ASCII.
- `TileArea::GetCentreTile()` (British spelling).
- The estimate of `BuildIndustry` under a `CommandResultCapture` doesn't check the money; "not enough cash" comes only when funding, in the error banner.
- Formatting `GetString(capture.error_summary)` when nothing failed is a crash (`INVALID_STRING_ID`).

### Not done
- The pending industry's footprint isn't highlighted (only the tapped tile); the layout is chosen at the tap.

## Batch 8: Towns, subsidies, story, goals, news, land info (§10)

### Steps
- **Local authority** (`MobileTownAuthorityWindow` in `town_gui.cpp`, widgets `WID_MTA_*`): over the town window in the sheet (Back returns); "Local authority · <town>"; ratings with the company icon and the rating word (green from Good up, red below); the actions the settings allow, each with its cost; a tap opens its description (the desktop's tooltip text) and "<action> · £x" (green; disabled actions say why: not enough money, statue already here, rights already held, no bribes now). **Bribe** asks first, with a red Bribe. `TownAuthorityWindow::GetTownRatingString()` became public for this.
- **Subsidies** (`MobileSubsidiesWindow` in `subsidy_gui.cpp`, widgets `WID_MWL_*` shared with goals): Offered and Awarded; rows "Coal from A to B" / "Offer ends <date>" (or the company and until when), with **From** and **To** buttons that scroll the map to each end.
- **Goals** (`MobileGoalsWindow` in `goal_gui.cpp`): global goals, then the company's; text / progress (green when completed); a tap goes to the goal's place (tile, industry, town, story page or company), as the desktop's click.
- **News**: the newspaper (`MobileNewspaperWindow` in `news_gui.cpp`, `WID_MNP_*`) is a sheet with the date as title, the headline large on white, and Show on map when the item has a place; opened from the message history it's an overlay with Back. The **message history** (`MobileMessageHistoryWindow`, `WID_MMH_*`) lists date / headline, newest first. Menu › Messages and the news banner use them.
- **Land info** (`LandInfoWindow` with `mobile`, new widgets `WID_LI_TITLE`, `WID_LI_CLOSE`): a sheet "Land info · <tile type>" with label ··· value rows (the desktop's lines split at ": "), Show on map, and the cargo acceptance below; another long press while it's open updates it in place.
- Screenshots `L30`–`L33`.

### Not done
- **Story book**: still the desktop window in the World hub's tab (the page renderer works there; the 40-tall buttons and the title row with a page dropdown aren't built).
- The newspaper doesn't show the news picture (vehicle, company face); the headline is the whole text.
- Land info is untested on the phone (long press).

## Batch 9: Landscape, water, air (§11)

### Steps
- **A shared mobile toolbar**: `src/mobile_toolbar.cpp` (+ `.h`) has `MobileToolbarWindow`, the status line, Turn, Cancel, Build/Undo/Show tools, Exit and the picker plane of the rail toolbar as one base class, with layout macros (`MOBILE_TOOLBAR_LANDSCAPE_BEGIN/END`, `MOBILE_TOOLBAR_PORTRAIT_BEGIN/END`, `MOBILE_TOOLBAR_TOOL`) and shared widgets `WID_MTB_*` (numbered from 200, so they never meet a toolbar's own tool widgets). The landscape, water and airport toolbars are built on it; the rail and road toolbars keep their own copies (older, and tested).
- **Landscape** (`MobileTerraformToolbarWindow`, `terraform_gui.cpp`): Raise · Lower · Level · Demolish · Trees · Buy land · Sign. Raise, lower, level and buy land are reviewed ("Raise 1 tile · £277", "Lower 6 tiles · £x", "Buy 4 tiles · £x"); Trees opens the desktop tree picker in the sheet (`ShowBuildTreesToolbar()`), whose placement is reviewed too ("Trees on 1 tile · £15"); Sign places at once and asks for the text, as the desktop.
- **Water** (`MobileDocksToolbarWindow`, `dock_gui.cpp`): Canal (drag, reviewed) · Lock · Dock · Ship depot · Buoy · Aqueduct · Demolish. Lock, dock, buoy and aqueduct use the new **tap pending** (`MobileBuildTapPending()`: the thing's tiles highlighted, its cost, Build, Undo by clearing it); the ship depot is a depot in review covering two tiles, with Turn switching its axis (`GetShipDepotAxis()`, `PostShipDepot()`, new `dock_gui.h`).
- **Airports** (`MobileAirToolbarWindow`, `airport_gui.cpp`): Airport · Demolish; the desktop airport picker in the sheet; a tap puts the selected airport, centred on it, in review ("Airport · £5,760"), then Build and Undo.
- **Review flow** (`mobile_build.cpp`): selections know their toolbar exactly (`IsRail()`, `IsRoad()`, `IsWater()` check the class too: the landscape toolbar's class `ScenarioGenerateLandscape` has window number 0, the same as rail); only rail and road have a remove mode and an Undo by removing; tapped things and depots are undone by clearing them. Area tools count their area (dx × dy).
- **Mobile layout pass**: `GetMobileToolbar()` finds these toolbars; rotation calls `Recreate()`; the Build flyout anchors to `WID_MTB_CATEGORY` and knows which category each toolbar is.
- Screenshots `L34`–`L37`.

### Findings
- The review flow invalidated only `BuildToolbar` windows; the landscape toolbar is `ScenarioGenerateLandscape`, so `SetMobileBuildDirty()` invalidates both.
- A header may not use `STR_*` ids (`table/strings.h` is generated and only included by .cpp files): the base class's default hint lives in the .cpp.
- Docks and airports join an adjacent station of the company without a choice (the desktop's join window would open over the review); a join dropdown for them is backlog.

### Not done
- The airport and tree pickers are the desktop windows in the sheet (functional, not restyled).
- No catchment or Accepts/Supplies for a pending dock or airport; no join choice.
- Transmitter and lighthouse (scenario editor only) and rivers are not in the mobile toolbars.

## Batch 10: Vehicle details, timetable, autoreplace, groups (§12)

### Steps
- **Widgets** (`widgets/mobile_widget.h`): appended to `MobileTrainWidgets` (`WID_MTR_TAB_TIMETABLE`, `WID_MTR_TIMETABLE(_SCROLL)`, `WID_MTR_AUTOFILL`, `WID_MTR_MORE_TIMETABLE`, `WID_MTR_SERVICE`, `WID_MTR_DETAILS_SCROLL`) and `MobileTrainListWidgets` (`WID_MTL_GROUP`, `WID_MTL_REPLACE`); new enums `MobileAutoreplaceWidgets` (`WID_MAR_*`) and `MobileGroupsWidgets` (`WID_MGR_*`). New `WindowClass::MobileGroups` at the end of the enum.
- **Vehicle window** (`MobileTrainWindow`, `mobile_vehicle_gui.cpp`), now three tabs, Orders · Timetable · Details (`SEL_CONTENT` planes 0/1/2; a `timetable` bool beside `details`):
  - **Timetable**: a row per order, "Travel X · wait Y" (`GetTimetableParameters()`, "not set" when not timetabled); a tap asks for the wait in timetable units and posts `Commands::ChangeTimetable` (`MTF_WAIT_TIME`, units × `TicksPerTimetableUnit()`, now exported from `timetable_gui.cpp` via `timetable.h`). "Autofill: On/Off" posts `Commands::AutofillTimetable`; "More timetable options ›" opens the desktop timetable window.
  - **Details**: the strip and "+ Add vehicles" as before, then a **service interval row** (− value +, step 10, or 5 in wallclock minutes; `GetServiceIntervalClamped()` then `Commands::ChangeServiceInterval`), then a scrollable text: the train summary, profit, running cost, and a block per vehicle (model in green, capacity, max speed, reliability and breakdowns, age of lifetime and build year). A cell's menu → Details opens this tab scrolled to that vehicle's block (`details_vehicle`, `ScrollToDetails()`).
  - **⋯ menu** (the old rename button, `WID_MTR_RENAME`): Rename, then a greyed "Add to group:" heading, Ungrouped, the groups and "+ New group" in **one** list (the current group ticked); a group posts `Commands::AddVehicleToGroup` (`NEW_GROUP` creates one and moves the vehicle into it). `OnQueryTextFinished` tells the wait-time query from the rename by `querying_wait`.
- **Vehicle lists**: a group filter beside the sort (All `ALL_GROUP`, Ungrouped `DEFAULT_GROUP`, each group, "+ New group" → `Commands::CreateGroup`, "Manage groups ›") and "Replace vehicles ›" beside the total.
- **Group manager** (`MobileGroupsWindow`, overlay in the sheet): a row per group with its vehicle count, Rename (`Commands::AlterGroup`, `AlterGroupMode::Rename`) and Delete (asks first; `Commands::DeleteGroup`, the vehicles become ungrouped).
- **Autoreplace** (`MobileAutoreplaceWindow`, class `ReplaceVehicle`, overlay in the sheet): a row per model in use (`GetGroupNumEngines(_local_company, ALL_GROUP, e) > 0`) with its replacement (`EngineReplacementForCompany()`); a tap opens, at that row, "Not replaced" plus the buildable models `CheckAutoreplaceValidity()` accepts, and posts `Commands::SetAutoreplace(ALL_GROUP, old, new, false)`. Toggles "Renew old vehicles: On/Off" and, for trains, "Remove wagons to keep the length: On/Off" (`Commands::ChangeCompanySetting` with `company.engine_renew` / `company.renew_keep_length`).
- **Every vehicle type gets the mobile list** (`ShowVehicleListWindow()` in `vehicle_gui.cpp`): the train-only exception from batch 5 is gone; with the default `advanced_vehicle_list` the Road, Ships and Aircraft tabs still opened the desktop group window.
- **Year-end finances in the sheet**: `ShowCompanyFinances()` for the local company goes through the Company hub's Finances tab (`MobileShowFinancesInHub()`, `mobile_gui.cpp`) unless the hub itself is opening the tab (`_opening_sheet_content`). Before, the yearly popup (`show_finances`) floated at the top left.
- Screenshots `L38`–`L44`, `P06`–`P08`.

### Findings
- `MakeDropDownListStringItem(str, value, masked)`: the third argument **greys the entry out**; it is not "selected". The tick comes from the `selected` argument of `ShowDropDownList()`.
- **A dropdown opened from `OnDropdownSelect`** (a second, nested menu) at the same place is picked by the same tap: the first version of "Add to group…" created a new group and moved the train at once. One list with a greyed heading avoids it; deferring to `OnMouseLoop` until the button was up didn't help with xdotool's instant clicks.
- `Commands::SetAutoreplace` (lower-case r) takes the **group first**: `(GroupID, EngineID old, EngineID new, bool when_old)`.
- There is no `INVALID_GROUP`: use `GroupID::Invalid()`. `NEW_GROUP`, `DEFAULT_GROUP` and `ALL_GROUP` are sentinels in `group_type.h`. The "is the button down" check is `IsLeftButtonDown()` (`gfx_func.h`).
- `Vehicle::age`/`max_age` are day counts: show years with `TimerGameCalendar::DateToYear()`, as the desktop does.
- What `DrawWidget()` draws is not clipped to the widget: a pixel-scrolled text must draw only whole lines inside `r`, or it spills over the row above.
- The console's `setting` command doesn't know company settings (`company.engine_renew` is "unknown").
- In portrait, dropdowns open as a sheet **above** the hub sheet: a crop of the bottom half misses them (cost me a debugging detour).

### Tips
- Save a test game from the console (`save NAME` → `/tmp/ttd-headless/save/NAME.sav`) and reload it in the other orientation with `START=menu tools/mobile/run_headless.sh 1222 2714 300 true -g FILE.sav`.
- A lowered `WWT_TEXTBTN` is hard to see at 40%: the toggles now say On/Off in their labels.

### Not done
- Autoreplace is for `ALL_GROUP` only (no per-group replacement), and "when old" only through the company renew toggle.
- No group colours, sub-groups or "add shared vehicles" in the mobile group manager.
- Travel times can't be typed (only waits); clearing and the start date are in the desktop timetable ("More timetable options ›").

## Batch 11: Company, colours, league, graphs (§13)

### Steps
- **Widgets** (`widgets/mobile_widget.h`): `WID_MCL_*` (Companies tab), `WID_MCO_*` (company window), `WID_MLG_*` (League tab), and `WID_MGRAPH_*` numbered from 100 (added to the desktop graph windows, so they must not meet `GraphWidgets`). New `WindowClass::MobileCompanies` at the end of the enum.
- **Companies tab** (`MobileCompaniesWindow`, `mobile_company_gui.cpp`): a 48-tall row per company (icon, name, "(you)", value), the local company first; a tap opens the company. The hub's tab now opens it instead of the local company's desktop window.
- **Company window** (`MobileCompanyWindow`, class `Company`; `ShowCompany()` routes to it in the mobile layout and `MobileShowInfoWindow()` puts it over the list):
  - Title with the company icon; for the own company a ⋯ menu: Rename company / Rename president (`Commands::RenameCompany`, `Commands::RenamePresident`).
  - The president's face (`DrawCompanyManagerFace()`), president, founded, value; vehicles per type; "Infrastructure ›" (desktop window, `ShowCompanyInfrastructureWindow()` exported from `company_gui.cpp`).
  - Own company: **Colours** swaps the body for Main colour / Second colour rows, each a dropdown of the desktop's colour items with their squares (`BuildCompanyColourDropDown()`, exported; other companies' main colours greyed) → `Commands::SetCompanyColour(LiveryScheme::Default, primary, colour)`; Done goes back. **Face** opens the desktop face window (`ShowCompanyManagerFaceWindow()`, exported). **Headquarters** places them with a review of its own, as the Fund industry window does: tap → "Build headquarters · £x" (estimate with `CommandResultCapture`) → Build; when they exist it says "Move headquarters · £x" and Build asks first.
- **League tab** (`MobileLeagueWindow`, class `CompanyLeague`; `ShowPerformanceLeagueTable()` routes to it): rank · icon · company / "title · N points" (`EndGameGetPerformanceTitleFromValue()`), sorted by performance; a tap opens the company; "Performance rating ›" docks the desktop detail window over the list (`MobileDockOverlayInSheet()`). A game script's league table still opens the desktop window (`ShowFirstLeagueTable()`).
- **Graphs tab** (`graph_gui.cpp`): the six desktop graph windows get a mobile `WindowDesc` (`_nested_mobile_graph_widgets`): a graph dropdown (Operating profit · Income · Cargo delivered · Performance · Company value · Cargo payment rates), the graph filling the sheet, and a legend of chips (company or cargo) that toggle the line. All in `BaseGraphWindow`:
  - `SetupMobileLayout()` hides a selection holding the desktop parts the graph code looks up (footer, cargo matrix and scrollbar).
  - `GetMobileLegend()` / `ToggleMobileLegend()` are virtual: companies in `BaseCompanyGraphWindow` (shares `_legend_excluded_companies` with the desktop legend), cargoes in `BaseCargoGraphWindow`.
  - The legend wraps to the sheet's width (`OnResize()` counts the rows and re-inits when they change, at most 4).
  - `DrawGraph()` labels every n-th point when the labels don't fit (only in the mobile layout).
  - Choosing another graph stores it (`_mobile_graph`) and re-opens the hub tab (`MobileReopenHubTab()`); `HubTab` got an optional `matches` so the Graphs tab counts all six classes as its own (`IsMobileGraphClass()`), for the tab highlight and for `OpenSheetContent()` finding the window it opened.
- Screenshots `L45`–`L51`, `P09`, `P10`.

### Findings
- **`window_class` is not set until `FinishInitNested()`** (it is copied from the desc in `InitializeData()`): code between `CreateNestedTree()` and `FinishInitNested()` must read `window_desc.cls`. The graph dropdown was hidden for that reason.
- `Scrollbar::SetCapacityFromWidget()` divides by the widget's resize step: a hidden matrix still needs `SetResize(0, 1)`, or the cargo graph crashes on its first resize (seen with Cargo payment rates).
- A `WWT_EMPTY` with only `SetMinimalSize` took half the row next to a filling sibling; give it `SetFill(0, 0)` explicitly.
- No share owners in this OpenTTD version (shares were removed upstream), so the company window has none.
- The year-end popup (`show_finances`) now switches the Company hub to Finances: while fast-forwarding through year ends a test tapping other tabs loses its place. Turn fast-forward off before testing the hub.

### Not done
- The face is the desktop size (92×119), not the 64-tall row of the design; the face editor and infrastructure are desktop windows.
- While placing the headquarters the 2×2 highlight follows the pointer, not the pending tile (on the phone the finger leaves it where it tapped).
- The town cargo graph and industry production graph keep the desktop layout (they have range and scale matrices).
- The performance detail window is the desktop one, docked in the sheet.

## Batch 12: Online content, help, text input (§14)

### Steps
- **Text input** (`QueryStringWindow`, `misc_gui.cpp`): a mobile desc (`_nested_mobile_query_string_widgets`): bold title, a 40-tall edit box, then Default/Move (when the query offers them), Cancel and a green OK, all 40 tall. Placed near the **top** of the visible map (full width in portrait, centred and at most 360 wide in landscape), where the soft keyboard can't cover it.
- **Numeric soft keyboard** instead of a custom keypad (the design's preferred option): `NotifyEditBoxGainedFocus()` (`window.cpp`) records in `_focused_editbox_numeric` whether the focused box takes `CS_NUMERAL` (mobile layout only) before calling the driver; `VideoDriver_SDL_Base::EditBoxGainedFocus()` (`sdl3_v.cpp`) starts text input with `SDL_StartTextInputWithProperties()` and `SDL_PROP_TEXTINPUT_TYPE_NUMBER` = `SDL_TEXTINPUT_TYPE_NUMBER`, restarting it when focus moves between a text and a number box.
- **Help** (`HelpWindow`, `help_gui.cpp`): a mobile desc in the sheet slot: Readme ›, Changelog ›, Known bugs ›, Licence ›, High scores ›, About ›; the web links aren't shown. The fonts button the constructor looks up sits in a hidden selection.
- **Text viewer** (`TextfileWindow`, `textfile_gui.cpp`): a mobile desc (‹ · title · history arrows; the jump list; the text, wrapped from the start; no horizontal scrollbar) chosen in the constructor; `FindWindowPlacementAndResize()` puts it over the visible map. Used by every text file (readmes, changelogs, NewGRF and content readmes).
- **About** (`AboutWindow`, `misc_gui.cpp`): a mobile desc: the OpenTTD logo (the main menu's letter sprites), version and copyright wrapped, the scrolling credits (6 lines), "Licence ›" (`ShowLicenceTextfile()`, new in `help_gui.cpp`). Over the Help sheet when it is open.
- **High scores** (`MobileHighscoresWindow`, `highscore_gui.cpp`, new `WindowClass::MobileHighscores`): rank · company / "N points · title" for the custom difficulty. The end-of-game chart stays the desktop full-screen window.
- **Online content** (`NetworkContentListWindow`, `network/network_content_gui.cpp`): a mobile desc over the visible map: ‹ · "Online content" · search; a type dropdown (All · Base graphics · Base sounds · Base music · NewGRF · AI · Game scripts · Scenarios · Heightmaps) and "Updates only"; rows of 48 (state icon: box, ticked box, green blot installed, yellow blot update, red blot missing; name; type · version · size). A tap on the icon selects (dependencies follow, as on desktop); a tap on the name shows a details panel (update note, description, "Requires: …", Select/Unselect). Footer: "1 selected · 254 KiB" (or "n selected, m required"), and a green Download. Settings › Check for updates opens it on Base graphics with Updates only on (`ShowNetworkContentListWindow(..., updates_only)`).
- **Settings links close Settings first** (`mobile_settings_gui.cpp`): Settings has a z-priority above other windows, so NewGRF, scripts and online content opened from it were hidden under it.
- Screenshots `L52`–`L57`.

### Findings
- The script API generator breaks on **non-ASCII characters in widget enum comments** again (a "·" this time): keep `mobile_widget.h` comments ASCII.
- `ResizeWindow()` asserts that a resize is a multiple of the window's resize step: windows whose text sets the step (text viewer: a monospace line; content list: a row) must round the size they want.
- `GameManualTextfileWindow` turns wrapping on by *toggling* it after loading: with the mobile layout starting wrapped, the toggle turned it off. It now only toggles when off.
- The vertical-container gotcha (one child with horizontal step 0 stops the whole column widening) hit the About sheet through a spacer with `SetResize(0, 1)`.
- `TextfileWindow` takes its `WindowDesc` in its constructor, so the layout is chosen there; the same goes for every window class that hard-codes its desc.
- There is no keyboard-height tracking in the project (the design assumed one from round 3); placing text input at the top avoids needing it.
- The headless server reaches the content server: the list, details and a real download work there.

### Not done
- Text in the edit box isn't preselected (OpenTTD's edit box has no selection); the ⌫ button clears it. The verb is always OK, not "Rename"/"Save".
- The numeric keyboard is untested on the phone.
- The download progress window is the desktop one (centred, works). Row details are a panel under the list rather than an inline expansion. The text viewer keeps the monospace font.

## Batch 13, part A: tablets and first-run tips (§15.1, §15.2)

### Steps
- **One orientation rule** (`IsMobileLandscapeLayout()`, `mobile_gui.cpp`): the landscape arrangement (side panel, dock on the left) in landscape, and in portrait when the short side is at least 520 GUI pixels (`MOBILE_TABLET_SHORT_SIDE`). The 16 places in the mobile code that compared `_screen.width > _screen.height` (toolbars, pickers, dropdowns, queries, main menu, settings, new game) use it.
- **Wider side panel**: 360 instead of 300 when the screen is at least 1100 GUI pixels wide (`GetSheetSlot()`).
- **Automatic GUI scale** (`GetAutomaticScale()`, `gfx.cpp`): with the mobile layout, the short side divided by 400, down to a multiple of 25 (1280×800 → 200 %, the reference phone → 300 %).
- **First-run tips** (`MobileTipsWindow`, `ShowMobileTips()`, new `WindowClass::MobileTips`, `WID_MTIP_*`): four tips in a light blue banner in the news banner's place ("Tip 1 of 4: …"), Skip tips and Next / Got it. Shown when the shell opens in a game (`ShowMobileVitalWindows()`) while the new setting `gui.mobile_show_tips` (Settings › Phone › Show tips, on by default) is on; Skip and Got it turn it off. The banners now stack in that place: news, error, tip.
- `tools/mobile/run_headless.sh` turns the tips off unless `TIPS=1`, so they don't cover test taps.
- Screenshots `L58`, `L59`, `T01`–`T03`.

### Tips
- Test tablet sizes headless with `tools/mobile/run_headless.sh 1280 800 -1` (automatic scale) or a fixed scale: `1600 2560 250` is a portrait tablet with a 640 GUI pixel short side.

### Not done
- If the game is left before the last tip, the next game starts the tips again from the first (no tip index is saved).

## Batch 13, part B: multiplayer (§15.3)

### Steps
- **Server list** (`NetworkGameWindow`, `network/network_gui.cpp`): a mobile desc, full screen: ‹ · "Multiplayer" · Refresh; search box and Add server; "Your name"; rows of 48 (lock when password protected, name over "players · map size · year", the compatibility blot); Host a game and a green Join. It searches the internet and the LAN as it opens. Desktop parts the code looks up (the sortable header, last joined, details, NewGRF buttons) sit in a hidden selection (`WID_MSV_SEL_HIDDEN`; prefix `WID_MSV_` because `WID_MNG_` and `WID_MSL_` were taken). Join asks for a password through the (mobile) text query, as before.
- **Mobile also at the main menu** for full-screen windows: the server list, online content, the text viewer and the text query now check `IsMobileMenus()` (mobile layout in a game *or* at the main menu); `IsMobileLayout()` is false at the main menu, so the Multiplayer button had opened the desktop list.
- **Choosing a company** (`MobileCompanyChoiceWindow`, new `src/mobile_network_gui.cpp`): rows of 48 (company icon, name, "n players"), "+ New company" (`Commands::CompanyControl`, `CompanyCtrlAction::New`), Spectate. `ShowClientList()` opens it in the mobile layout, so it appears on joining a server (the client calls `ShowClientList()` after loading the map) and wherever the client list is asked for.
- **Chat** (`mobile_network_gui.cpp`): a 40×40 chat button (`SPR_CHAT`) right of the status pill while online (`UpdateMobileChatButton()` from `ShowMobileVitalWindows()`, placed by the layout pass), with a red unread badge. It opens a chat sheet: the messages (newest at the bottom, wrapped, black), a text box and Send (`NetworkClientSendChat` / `NetworkServerSendChat` to everyone), and Companies (the company choice). `NetworkAddChatMessage()` also feeds `MobileAddChatMessage()`; `NetworkInitChatMessage()` clears it.
- **"Building..."** (round 3 design §1.2): the network code counts our own commands in flight (`NetworkOwnCommandsPending()`, `network_command.cpp`: up in `NetworkSendCommand()`, down when a packet marked `my_cmd` executes, forgotten after 10 s since a refused command never returns). While it is above zero the review's status line says "Building...", Build is disabled, and Undo is estimated only once the server has built it (`_mb.undo_after_build`, checked every 100 ms). The Done line uses the review's estimate for the cost (the sent command has none yet).
- `tools/mobile/local_server.sh` starts a local dedicated server on 127.0.0.1:3979 for tests; `tools/mobile/stop_headless.sh` now also stops every Xvfb it left (about 50 had piled up, one per display number used).
- New window classes `MobileCompanyChoice`, `MobileChat`, `MobileChatButton`; widgets `WID_MCC_*`, `WID_MCH_*`, `WID_MCB_*`, `WID_MSV_*`.
- Screenshots `L60`–`L64`.

### Findings
- `IsMobileLayout()` is only true in a game; the main menu's windows must use `IsMobileMenus()`.
- **Widget prefixes collide easily**: `WID_MNG_` (new game) and `WID_MSL_` (save/load) were already ours. Check with the enum scan in the batch 13 notes (a Python loop over `src/widgets/*.h` listing prefixes used by more than one enum); only upstream's `WID_C_`, `WID_GL_`, `WID_M_`, `WID_TF_`, `WID_TT_` are shared.
- A client joining a company created by another client identity may be refused (companies keep an allow list of client keys, and every headless run has a new key); the mobile choice makes the same request as the desktop client list.
- `pkill -f "<pattern>"` run from the shell tool kills that shell too (its command line contains the pattern): exit code 144. Use `ps` + `awk` on the config path, as the tools do.
- Over the network a command's result arrives later: anything that reads the map right after posting (Undo estimates, costs) must wait for it.

### Tips
- Multiplayer headless: `tools/mobile/local_server.sh`, then a client with `START=menu tools/mobile/run_headless.sh 2714 1222`; main menu > Multiplayer > Add server `127.0.0.1:3979` > Join. Stop the server with `tools/mobile/local_server.sh stop`.

### Not done
- No ping column (the server list has no ping data); no private messages or team chat from the chat sheet.
- Hosting ("Host a game") opens the desktop start-server window.
- The company choice has no company passwords/allow-list handling of its own.

## Round 5 summary
All 13 batches are built and tested headless; the phone was unreachable all night (Tailscale down). Device testing, the numeric keyboard and the touch-only gestures (order drag, land info long press) are the open items, with the per-batch "Not done" lists and `backlog.md`.
