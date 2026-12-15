/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file mobile_widget.h Types related to the widgets of the touch-first mobile layout. */

#ifndef WIDGETS_MOBILE_WIDGET_H
#define WIDGETS_MOBILE_WIDGET_H

/** Widgets of the #MobileStatusWindow class. */
enum MobileStatusWidgets : WidgetID {
	WID_MS_PAUSE, ///< Pause toggle.
	WID_MS_FFWD,  ///< Fast forward toggle.
	WID_MS_INFO,  ///< Date and company money; opens the finances.
	WID_MS_PAD_LEFT, ///< Glass and Night: the capsule's padding before pause.
	WID_MS_PAD_TOP, ///< Glass and Night: the capsule's padding above the buttons.
	WID_MS_PAD_BOTTOM, ///< Glass and Night: the capsule's padding below the buttons.
};

/** Widgets of the #MobileDockWindow class. */
enum MobileDockWidgets : WidgetID {
	WID_MD_MENU,     ///< Opens the menu flyout.
	WID_MD_COMPANY,  ///< Opens the company hub.
	WID_MD_WORLD,    ///< Opens the world hub.
	WID_MD_VEHICLES, ///< Opens the vehicles hub.
	WID_MD_BUILD,    ///< Reopens the last construction toolbar or opens the build flyout.
	WID_MD_GAP_LEFT, ///< Spacer filling the screen edge's inset on the left (landscape).
	WID_MD_GAP_TOP,  ///< Spacer filling the screen edge's inset at the top (landscape).
	WID_MD_GAP_BOTTOM, ///< Spacer filling the screen edge's inset at the bottom.
};

/** Widgets of the #MobileBuildMenuWindow class. */
enum MobileBuildMenuWidgets : WidgetID {
	WID_MB_RAIL,      ///< Rail construction.
	WID_MB_ROAD,      ///< Road construction.
	WID_MB_TRAM,      ///< Tram construction.
	WID_MB_WATER,     ///< Waterways construction.
	WID_MB_AIR,       ///< Airport construction.
	WID_MB_LANDSCAPE, ///< Landscaping.
	WID_MB_SEL_RAILTYPES, ///< Selection showing the rail types only when opened from the rail toolbar.
	WID_MB_RAILTYPES, ///< List of rail types.
};

/** Widgets of the #MobileBuildSheetWindow class. */
enum MobileBuildSheetWidgets : WidgetID {
	WID_MBS_TITLE, ///< Title: what do you want to build.
	WID_MBS_CLOSE, ///< Close.
	WID_MBS_LIST, ///< The sections and their tiles.
	WID_MBS_SCROLL, ///< Scrollbar of the list.
};

/** Widgets of the #MobileErrorWindow class. */
enum MobileErrorWidgets : WidgetID {
	WID_MERR_TEXT,    ///< The error; tapping it dismisses it.
	WID_MERR_DISMISS, ///< Dismiss the error.
};

/** Widgets of the #MobileToolCancelWindow class. */
enum MobileToolCancelWidgets : WidgetID {
	WID_MTC_CANCEL, ///< Stop placing with the selected tool.
};

/** Widgets of the #MobileMenuWindow class. */
enum MobileMenuWidgets : WidgetID {
	WID_MM_MESSAGES,     ///< Message history.
	WID_MM_GAME_OPTIONS, ///< Game options.
	WID_MM_SETTINGS,     ///< Advanced settings.
	WID_MM_SCRIPTS,      ///< AI and game script settings.
	WID_MM_NEWGRF,       ///< NewGRF settings.
	WID_MM_TRANSPARENCY, ///< Transparency options.
	WID_MM_MAP_TOOLS,    ///< Dropdown with the extra map tools.
	WID_MM_SAVE,         ///< Save game.
	WID_MM_LOAD,         ///< Load game.
	WID_MM_MUSIC,        ///< Music and sound.
	WID_MM_HELP,         ///< Help and manuals.
	WID_MM_ABOUT,        ///< About OpenTTD.
	WID_MM_QUIT,         ///< Quit to the main menu.
	WID_MM_QUIT_GAME,    ///< Quit the game.
	WID_MM_SEPARATOR,    ///< The line above Exit and Quit.
};

/** Widgets of the #MobileHubTabsWindow class. */
enum MobileHubTabsWidgets : WidgetID {
	WID_MHUB_BACKGROUND, ///< Background panel, coloured like the content.
	WID_MHUB_CAPTION,    ///< Name of the hub.
	WID_MHUB_SEL_EXPAND, ///< Selection showing the expand button in portrait only.
	WID_MHUB_EXPAND,     ///< Toggle between half and full height sheet.
	WID_MHUB_CLOSE,      ///< Close the hub.
	WID_MHUB_SEL_TAB5,   ///< Selection hiding the fifth tab for hubs with four tabs.
	WID_MHUB_TAB_FIRST,  ///< First tab button; the other tabs follow.
	WID_MHUB_TAB_LAST = WID_MHUB_TAB_FIRST + 4, ///< Last possible tab button.
	WID_MHUB_TAB_TRACK, ///< Track of the segmented tabs (the TrueType skins).
	WID_MHUB_TAB_ROW,   ///< Row of the tabs inside the track.
};

/** Widgets of the #MobileNewsWindow class. */
enum MobileNewsWidgets : WidgetID {
	WID_MN_TEXT,    ///< Scrolling news text; opens the news item.
	WID_MN_DISMISS, ///< Hide the banner.
};

/** Widgets of the #MobileMinimapWindow class. */
enum MobileMinimapWidgets : WidgetID {
	WID_MMB_BUTTON, ///< Opens the map of the world.
};

/** Widgets of the queue sheet (#MobileBuildQueueWindow). */
enum MobileBuildQueueWidgets : WidgetID {
	WID_MBQ_TITLE, ///< The title, with the number of queued constructions.
	WID_MBQ_CLOSE, ///< Close the sheet.
	WID_MBQ_LIST, ///< The queued constructions.
	WID_MBQ_SCROLL, ///< Its scrollbar.
	WID_MBQ_NOTE, ///< The total and what happens on resume.
	WID_MBQ_CLEAR, ///< Clear all (asks first).
	WID_MBQ_RESUME, ///< Resume the game, which builds the queue.
};

/** Widgets of a bridge chip (#MobileBridgeChipWindow). */
enum MobileBridgeChipWidgets : WidgetID {
	WID_MBC_CHIP, ///< The chip: opens the span's list of bridges.
};

/** Widgets of the Shape picker (#MobileShapePickerWindow). */
enum MobileShapePickerWidgets : WidgetID {
	WID_MSHP_TITLE, ///< "Shape the land", and the area under it.
	WID_MSHP_CLOSE, ///< Close: cancels the area.
	WID_MSHP_LEVEL, ///< Action: level.
	WID_MSHP_RAISE, ///< Action: raise one level.
	WID_MSHP_LOWER, ///< Action: lower one level.
	WID_MSHP_SMOOTH, ///< Action: smooth; tapped again, one more pass.
	WID_MSHP_SEL_TARGET, ///< Shows the target height's row for Level only.
	WID_MSHP_TARGET_LABEL, ///< "LEVEL TO HEIGHT".
	WID_MSHP_LOWEST, ///< Level to the lowest height.
	WID_MSHP_COMMON, ///< Level to the most common height.
	WID_MSHP_HIGHEST, ///< Level to the highest height.
	WID_MSHP_PICK, ///< Level to a tapped tile's height.
	WID_MSHP_SUMMARY, ///< How many tiles go up and down, and how many stay.
};

/** Widgets of the Brush picker (#MobileBrushPickerWindow). */
enum MobileBrushPickerWidgets : WidgetID {
	WID_MBR_TITLE, ///< "Brush", and what it does.
	WID_MBR_CLOSE, ///< Close: drops the tool.
	WID_MBR_RAISE, ///< Mode: raise.
	WID_MBR_LOWER, ///< Mode: lower.
	WID_MBR_FLATTEN, ///< Mode: flatten to the first tile's height.
	WID_MBR_SIZE_LABEL, ///< "SIZE".
	WID_MBR_SIZE1, ///< One tile.
	WID_MBR_SIZE2, ///< 2 x 2 tiles.
	WID_MBR_SIZE3, ///< 3 x 3 tiles.
	WID_MBR_HINT, ///< How painting works.
};

/** Widgets of the Corner tool's buttons (#MobileCornerButtonsWindow). */
enum MobileCornerButtonsWidgets : WidgetID {
	WID_MCN_UP, ///< Raise the chosen corner one step.
	WID_MCN_DOWN, ///< Lower it one step.
};

/** Widgets of the heights button (#MobileHeightsButtonWindow). */
enum MobileHeightsButtonWidgets : WidgetID {
	WID_MHT_BUTTON, ///< Switches the heights view.
	WID_MHT_SEL_CHIP, ///< Shows the chip.
	WID_MHT_CHIP, ///< "Heights on", for 2 seconds the first time.
};

/** Widgets of the heights legend (#MobileHeightsLegendWindow). */
enum MobileHeightsLegendWidgets : WidgetID {
	WID_MHG_LEGEND, ///< The swatches of the levels on screen.
};

/** Widgets of the tree button (#MobileTreeButtonWindow). */
enum MobileTreeButtonWidgets : WidgetID {
	WID_MTRE_BUTTON, ///< Hides or shows the trees.
};

/** Widgets of the mobile depot sheet (#MobileDepotWindow). */
enum MobileDepotWidgets : WidgetID {
	WID_MDEP_TITLE, ///< Title: the depot's name.
	WID_MDEP_CLOSE, ///< Close.
	WID_MDEP_LIST, ///< The vehicle chains in the depot.
	WID_MDEP_SCROLL, ///< Scrollbar of the list.
	WID_MDEP_NEW, ///< Build a new train.
	WID_MDEP_CLONE, ///< Clone a train.
};

/** Widgets of the mobile New train view (#MobileNewTrainWindow). */
enum MobileNewTrainWidgets : WidgetID {
	WID_MNT_BACK, ///< Back to the depot.
	WID_MNT_TITLE, ///< Title.
	WID_MNT_CLOSE, ///< Close.
	WID_MNT_STRIP, ///< The train being built, with a sell button per vehicle.
	WID_MNT_SUMMARY, ///< Summary line of the train being built.
	WID_MNT_TAB_ENGINES, ///< Tab: engines.
	WID_MNT_TAB_WAGONS, ///< Tab: wagons.
	WID_MNT_LIST, ///< List of engines or wagons to buy.
	WID_MNT_SCROLL, ///< Scrollbar of the list.
	WID_MNT_SPENT, ///< How much was spent.
	WID_MNT_NEXT, ///< Next: orders.
};

/** Widgets of the mobile train window (#MobileTrainWindow). */
enum MobileTrainWidgets : WidgetID {
	WID_MTR_TITLE, ///< Title: the train's name.
	WID_MTR_RENAME, ///< Rename.
	WID_MTR_CLOSE, ///< Close.
	WID_MTR_STATUS, ///< State and detail lines.
	WID_MTR_SEL_START, ///< Selection between Start and Stop.
	WID_MTR_START, ///< Start the train.
	WID_MTR_STOP, ///< Stop the train.
	WID_MTR_TAB_ORDERS, ///< Tab: orders.
	WID_MTR_TAB_DETAILS, ///< Tab: details.
	WID_MTR_SEL_CONTENT, ///< Selection between the orders and the details.
	WID_MTR_ORDERS, ///< List of orders.
	WID_MTR_ORDERS_SCROLL, ///< Scrollbar of the orders.
	WID_MTR_SEL_CHIPS, ///< Selection showing the suggested stations while adding stops.
	WID_MTR_CHIP_FIRST, ///< First suggested station; the others follow.
	WID_MTR_CHIP_LAST = WID_MTR_CHIP_FIRST + 2, ///< Last suggested station.
	WID_MTR_ADD_STOPS, ///< Start adding stops.
	WID_MTR_STRIP, ///< Details: the train, with a sell button per vehicle.
	WID_MTR_ADD_VEHICLES, ///< Details: add vehicles.
	WID_MTR_DETAILS, ///< Details: text.
	WID_MTR_SHOW_ON_MAP, ///< Show the train on the map.
	WID_MTR_DEPOT, ///< Send to depot.
	WID_MTR_CLONE, ///< Clone the train.
	WID_MTR_TAB_TIMETABLE, ///< Tab: timetable.
	WID_MTR_TIMETABLE, ///< Timetable: travel and wait times per order.
	WID_MTR_TIMETABLE_SCROLL, ///< Scrollbar of the timetable.
	WID_MTR_AUTOFILL, ///< Timetable: autofill on or off.
	WID_MTR_MORE_TIMETABLE, ///< Timetable: the desktop timetable window.
	WID_MTR_SERVICE, ///< Details: the service interval with - value +.
	WID_MTR_DETAILS_SCROLL, ///< Scrollbar of the details.
	WID_MTR_START_DATE, ///< Timetable: the start date dropdown.
	WID_MTR_CLEAR_TIMETABLE, ///< Timetable: clear all times (asks).
	WID_MTR_BACK, ///< Round 8 page: back to the list.
	WID_MTR_FOLLOW, ///< Round 8 page: the map follows the vehicle, on or off.
	WID_MTR_OVERVIEW, ///< Round 8 page: the Overview rows.
	WID_MTR_OVERVIEW_SCROLL, ///< Scrollbar of the Overview rows.
	WID_MTR_SEL_FOOTER, ///< Selection of the footer of the tab shown.
	WID_MTR_SKIP, ///< Orders footer: skip to an order.
	WID_MTR_DETAILS_BACK, ///< Engine details: back to Overview.
	WID_MTR_SEL_TABS, ///< Selection hiding the tabs on the card.
	WID_MTR_CARD, ///< The card: Orders, Timetable and Details summaries, and the grabber.
};

/** Widgets of the mobile train list (#MobileTrainListWindow). */
enum MobileTrainListWidgets : WidgetID {
	WID_MTL_SEL_TITLE, ///< Selection showing the title when the list is filtered to a station.
	WID_MTL_TITLE, ///< Title: "Trains calling at ...".
	WID_MTL_CLOSE, ///< Close (with the title).
	WID_MTL_SORT, ///< Sort order dropdown.
	WID_MTL_LIST, ///< The trains.
	WID_MTL_SCROLL, ///< Scrollbar of the list.
	WID_MTL_TOTAL, ///< Total profit this year.
	WID_MTL_GROUP, ///< Group filter dropdown.
	WID_MTL_REPLACE, ///< Replace vehicles (autoreplace).
	WID_MTL_MANAGE, ///< Manage groups.
	WID_MTL_SEL_NEW, ///< Selection hiding New vehicle when the company has no depot of the type.
	WID_MTL_NEW, ///< New vehicle: pick one of the company's depots.
};

/** Widgets of the mobile autoreplace sheet (round 5 design, batch 10). */
enum MobileAutoreplaceWidgets : WidgetID {
	WID_MAR_TITLE, ///< Title.
	WID_MAR_CLOSE, ///< Close.
	WID_MAR_LIST, ///< The models in use and what replaces them.
	WID_MAR_SCROLL, ///< Scrollbar of the list.
	WID_MAR_RENEW, ///< Renew old vehicles, on or off.
	WID_MAR_SEL_KEEP_LENGTH, ///< Selection showing the keep-length toggle for trains.
	WID_MAR_KEEP_LENGTH, ///< Remove wagons to keep the length, on or off.
	WID_MAR_GROUP, ///< Which group the replacements are for.
};

/** Widgets of the mobile Companies tab (round 5 design, batch 11). */
enum MobileCompaniesWidgets : WidgetID {
	WID_MCL_LIST, ///< The companies.
	WID_MCL_SCROLL, ///< Scrollbar of the list.
};

/** Widgets of the mobile company window (round 5 design, batch 11). */
enum MobileCompanyWidgets : WidgetID {
	WID_MCO_TITLE, ///< The company's name.
	WID_MCO_SEL_RENAME, ///< Selection showing Rename for the own company.
	WID_MCO_RENAME, ///< Rename the company or its president.
	WID_MCO_CLOSE, ///< Close.
	WID_MCO_SEL_BODY, ///< Selection: the information, or the colours.
	WID_MCO_FACE, ///< The president's face.
	WID_MCO_INFO, ///< President, founded, value.
	WID_MCO_DETAILS, ///< Vehicles per type.
	WID_MCO_INFRASTRUCTURE, ///< Infrastructure (the desktop window).
	WID_MCO_PRIMARY, ///< Colours: the main colour.
	WID_MCO_SECONDARY, ///< Colours: the second colour.
	WID_MCO_SEL_BUTTONS, ///< Selection: the own company's buttons, Done (colours), the headquarters review, or nothing.
	WID_MCO_COLOURS, ///< Colours.
	WID_MCO_FACE_BUTTON, ///< Random face.
	WID_MCO_HQ, ///< Build or move the headquarters.
	WID_MCO_DONE, ///< Colours: back to the information.
	WID_MCO_STATUS, ///< Headquarters review: the hint, cost or error.
	WID_MCO_CANCEL, ///< Headquarters review: cancel.
	WID_MCO_BUILD, ///< Headquarters review: build.
};

/** Widgets of the mobile League tab (round 5 design, batch 11). */
enum MobileLeagueWidgets : WidgetID {
	WID_MLG_LIST, ///< The companies by performance.
	WID_MLG_SCROLL, ///< Scrollbar of the list.
	WID_MLG_RATING, ///< Performance rating (the desktop window).
};

/** Widgets of the mobile performance rating (round 6 design, 4.5). */
enum MobilePerformanceWidgets : WidgetID {
	WID_MPR_TITLE, ///< Title.
	WID_MPR_CLOSE, ///< Close.
	WID_MPR_COMPANY, ///< Which company (when there are several).
	WID_MPR_SEL_COMPANY, ///< Selection hiding the company dropdown with one company.
	WID_MPR_LIST, ///< The criteria.
	WID_MPR_SCROLL, ///< Scrollbar of the criteria.
	WID_MPR_TOTAL, ///< The total.
};

/** Widgets the graph windows add in the mobile layout (round 5 design, batch 11); above the desktop's #GraphWidgets. */
enum MobileGraphWidgets : WidgetID {
	WID_MGRAPH_SEL_TYPE = 100, ///< Selection hiding the graph dropdown (graphs outside the Graphs tab).
	WID_MGRAPH_TYPE, ///< Which graph.
	WID_MGRAPH_LEGEND, ///< The companies or cargoes, as chips that toggle.
	WID_MGRAPH_SEL_HIDDEN, ///< Selection hiding the desktop parts the graph code expects.
	WID_MGRAPH_BACK, ///< Back to the town or industry (town cargo and industry production graphs).
};

/** Widgets the help window adds in the mobile layout (round 5 design, batch 12); above the desktop's #HelpWindowWidgets. */
enum MobileHelpWidgets : WidgetID {
	WID_MHW_TITLE = 50, ///< Title.
	WID_MHW_CLOSE, ///< Close.
	WID_MHW_HIGHSCORES, ///< High scores.
	WID_MHW_ABOUT, ///< About.
	WID_MHW_SEL_HIDDEN, ///< Selection hiding the desktop parts the window expects.
};

/** Widgets the text file viewer adds in the mobile layout (round 5 design, batch 12); above the desktop's #TextfileWidgets. */
enum MobileTextfileWidgets : WidgetID {
	WID_MTF_BACK = 50, ///< Back (closes the viewer).
	WID_MTF_SEL_HIDDEN, ///< Selection hiding the horizontal scrollbar.
};

/** Widgets the about window adds in the mobile layout (round 5 design, batch 12); above the desktop's #AboutWidgets. */
enum MobileAboutWidgets : WidgetID {
	WID_MAB_TITLE = 50, ///< Title.
	WID_MAB_CLOSE, ///< Close.
	WID_MAB_LOGO, ///< The OpenTTD logo.
	WID_MAB_LICENCE, ///< Licence (the text viewer).
	WID_MAB_TEXT, ///< Version and copyright, wrapped.
};

/** Widgets the online content list adds in the mobile layout (round 5 design, batch 12); above #NetworkContentListWidgets. */
enum MobileContentWidgets : WidgetID {
	WID_MNCL_BACK = 50, ///< Back (closes the window).
	WID_MNCL_TITLE, ///< Title.
	WID_MNCL_TYPE, ///< Content type filter.
	WID_MNCL_UPDATES, ///< Updates only, on or off.
	WID_MNCL_SEL_DETAILS, ///< Selection showing the details of the tapped item.
	WID_MNCL_TOGGLE, ///< Select or unselect the tapped item.
	WID_MNCL_STATUS, ///< How many are selected, and their size.
	WID_MNCL_SEL_HIDDEN, ///< Selection hiding the desktop parts the window expects.
};

/** Widgets of the mobile company choice in multiplayer (round 5 design, batch 13). */
enum MobileCompanyChoiceWidgets : WidgetID {
	WID_MCC_TITLE, ///< Title.
	WID_MCC_CLOSE, ///< Close.
	WID_MCC_LIST, ///< Companies, New company, Spectate.
};

/** Widgets of the "Can't join" dialog in multiplayer (round 6 design §2.2). */
enum MobileJoinRefusedWidgets : WidgetID {
	WID_MJR_CAPTION, ///< "Can't join <company>".
	WID_MJR_TEXT, ///< Why, and what to do.
	WID_MJR_WATCH, ///< Watch (spectate).
	WID_MJR_NEW, ///< Start a new company.
};

/** Widgets of the mobile chat sheet (round 5 design, batch 13). */
enum MobileChatWidgets : WidgetID {
	WID_MCH_TITLE, ///< Title.
	WID_MCH_COMPANIES, ///< Choose a company.
	WID_MCH_CLOSE, ///< Close.
	WID_MCH_LIST, ///< The messages.
	WID_MCH_SCROLL, ///< Scrollbar of the messages.
	WID_MCH_TEXT, ///< The message to send.
	WID_MCH_SEND, ///< Send.
};

/** Widgets of the mobile chat button (round 5 design, batch 13). */
enum MobileChatButtonWidgets : WidgetID {
	WID_MCB_BUTTON, ///< The button, with the unread count.
};

/** Widgets the server list adds in the mobile layout (round 5 design, batch 13); above #NetworkGameWidgets. */
enum MobileServerListWidgets : WidgetID {
	WID_MSV_BACK = 100, ///< Back (closes the list).
	WID_MSV_TITLE, ///< Title.
	WID_MSV_SEARCH, ///< Refresh: search the internet and the LAN again.
	WID_MSV_SEL_HIDDEN, ///< Selection hiding the desktop parts the window expects.
};

/** Widgets of the first-run tips (round 5 design, batch 13). */
enum MobileTipsWidgets : WidgetID {
	WID_MTIP_TEXT, ///< The tip.
	WID_MTIP_SKIP, ///< Skip tips (turns them off).
	WID_MTIP_NEXT, ///< Next, or Got it on the last tip.
};

/** Widgets the tree picker adds in the mobile layout (round 6 design, 4.2); far above the tree type buttons. */
enum MobileTreeWidgets : WidgetID {
	WID_MTP_TITLE = 1000, ///< Title.
	WID_MTP_CLOSE, ///< Close.
};

/** Widgets the download progress window adds in the mobile layout (round 6 design, 4.3); above the desktop's. */
enum MobileContentDownloadWidgets : WidgetID {
	WID_MNCD_TITLE = 50, ///< Title.
};

/** Widgets of the mobile high scores (round 5 design, batch 12). */
enum MobileHighscoreWidgets : WidgetID {
	WID_MHS_TITLE, ///< Title.
	WID_MHS_CLOSE, ///< Close.
	WID_MHS_LIST, ///< The scores.
};

/** Widgets of the mobile group manager (round 5 design, batch 10). */
enum MobileGroupsWidgets : WidgetID {
	WID_MGR_TITLE, ///< Title.
	WID_MGR_CLOSE, ///< Close.
	WID_MGR_LIST, ///< The groups, with rename and delete.
	WID_MGR_SCROLL, ///< Scrollbar of the list.
};

/** Widgets of the mobile save and load list (#MobileSaveLoadWindow). */
enum MobileSaveLoadWidgets : WidgetID {
	WID_MSL_TITLE, ///< Title.
	WID_MSL_CLOSE, ///< Close (or back from the autosaves).
	WID_MSL_SEL_SAVE, ///< Selection showing the name field when saving.
	WID_MSL_NAME, ///< Name to save under.
	WID_MSL_SAVE, ///< Save.
	WID_MSL_LIST, ///< The saves.
	WID_MSL_SCROLL, ///< Scrollbar of the list.
	WID_MSL_SORT, ///< Sort order.
};

/** Widgets of the mobile New game screen (#MobileNewGameWindow). */
enum MobileNewGameWidgets : WidgetID {
	WID_MNG_BACK, ///< Back to the main menu.
	WID_MNG_TITLE, ///< Title.
	WID_MNG_START, ///< Start the game.
	WID_MNG_PRESET_FIRST, ///< First rules preset; Classic, Relaxed, Sandbox follow.
	WID_MNG_CLIMATE_FIRST = WID_MNG_PRESET_FIRST + 3, ///< First climate; four follow.
	WID_MNG_SIZE_FIRST = WID_MNG_CLIMATE_FIRST + 4, ///< First map size; three follow.
	WID_MNG_TOWNS_FIRST = WID_MNG_SIZE_FIRST + 3, ///< First number of towns; three follow.
	WID_MNG_INDUSTRIES_FIRST = WID_MNG_TOWNS_FIRST + 3, ///< First number of industries; three follow.
	WID_MNG_TERRAIN_FIRST = WID_MNG_INDUSTRIES_FIRST + 3, ///< First terrain; three follow.
	WID_MNG_YEAR_DOWN = WID_MNG_TERRAIN_FIRST + 3, ///< Start year earlier.
	WID_MNG_YEAR, ///< Start year.
	WID_MNG_YEAR_UP, ///< Start year later.
	WID_MNG_ADVANCED, ///< The desktop world generation window.
};

/** Widgets of the mobile settings (#MobileSettingsWindow). */
enum MobileSettingsWidgets : WidgetID {
	WID_MSET_BACK, ///< Back (or close).
	WID_MSET_TITLE, ///< Title.
	WID_MSET_SEARCH, ///< Search all settings.
	WID_MSET_SECTIONS, ///< The sections.
	WID_MSET_SEL_PANE, ///< Portrait: sections or settings.
	WID_MSET_LIST, ///< The settings.
	WID_MSET_SCROLL, ///< Scrollbar of the settings.
};

/** Widgets of the bar shown while adding stops (#MobileStopsBarWindow). */
enum MobileStopsBarWidgets : WidgetID {
	WID_MSB_STATUS, ///< Status line.
	WID_MSB_DONE, ///< Stop adding stops.
	WID_MSB_GAP_BOTTOM, ///< Spacer filling the screen edge's inset at the bottom.
};

/**
 * Widgets shared by the mobile construction toolbars built on MobileToolbarWindow (landscape, water, air).
 * They start at 200 so they never meet the toolbars' own tool widgets.
 */
enum MobileToolbarWidgets : WidgetID {
	WID_MTB_STATUS = 200, ///< Status line.
	WID_MTB_CANCEL, ///< Cancel the selection in review, or drop the tool.
	WID_MTB_CONFIRM, ///< Build (or demolish) the selection in review.
	WID_MTB_UNDO, ///< Undo the last construction.
	WID_MTB_SHOW_TOOLS, ///< Close the sheet that hides the tools.
	WID_MTB_ROTATE, ///< Turn the depot in review.
	WID_MTB_EXIT, ///< Leave build mode (portrait).
	WID_MTB_CATEGORY, ///< Build flyout: build something else.
	WID_MTB_SEL_TOOLS, ///< Selection hiding the tools while a picker fills the sheet.
	WID_MTB_SEL_CONFIRM, ///< Selection between Build, Undo and Show tools.
	WID_MTB_SEL_CANCEL, ///< Selection hiding Cancel while the tools are hidden by a sheet.
	WID_MTB_SEL_ROTATE, ///< Selection showing Turn while a depot is in review.
	WID_MTB_GAP_BOTTOM, ///< Spacer filling the screen edge's inset at the bottom.
};

/** Widgets of the mobile local authority (round 5 design, 10.1). */
enum MobileTownAuthorityWidgets : WidgetID {
	WID_MTA_SEL_BACK, ///< Selection showing Back when opened over the town window.
	WID_MTA_BACK, ///< Back to the town.
	WID_MTA_TITLE, ///< "Local authority - <town>".
	WID_MTA_CLOSE, ///< Close.
	WID_MTA_LIST, ///< Ratings, then the actions.
	WID_MTA_SCROLL, ///< Scrollbar of the list.
};

/** Widgets of the mobile subsidies and goals lists (round 5 design, 10.2 and 10.4). */
enum MobileWorldListWidgets : WidgetID {
	WID_MWL_LIST, ///< The rows.
	WID_MWL_SCROLL, ///< Scrollbar of the list.
};

/** Widgets of the mobile newspaper (round 5 design, 10.5). */
enum MobileNewspaperWidgets : WidgetID {
	WID_MNP_SEL_BACK, ///< Selection showing Back when opened from the history.
	WID_MNP_BACK, ///< Back to the history.
	WID_MNP_TITLE, ///< The date.
	WID_MNP_CLOSE, ///< Close.
	WID_MNP_TEXT, ///< The headline and text.
	WID_MNP_SEL_LOCATION, ///< Selection showing Show on map when the item has a place.
	WID_MNP_SHOW_ON_MAP, ///< Scroll the map there.
};

/** Widgets of the mobile message history (round 5 design, 10.5). */
enum MobileMessageHistoryWidgets : WidgetID {
	WID_MMH_TITLE, ///< Title.
	WID_MMH_CLOSE, ///< Close.
	WID_MMH_LIST, ///< The messages, newest first.
	WID_MMH_SCROLL, ///< Scrollbar of the list.
};

/** Widgets of the mobile industry window (round 5 design, 9.2). */
enum MobileIndustryWidgets : WidgetID {
	WID_MIV_SEL_BACK, ///< Selection showing Back when opened over the directory.
	WID_MIV_BACK, ///< Back to the directory.
	WID_MIV_TITLE, ///< The industry's name.
	WID_MIV_CLOSE, ///< Close.
	WID_MIV_INFO, ///< Produces, accepts, hint.
	WID_MIV_SHOW_ON_MAP, ///< Scroll the map there.
	WID_MIV_CHAIN, ///< The cargo chain (desktop window).
	WID_MIV_GRAPH, ///< The production graph (desktop window).
};

/** Widgets of the mobile industry directory (round 5 design, 9.1). */
enum MobileIndustryDirectoryWidgets : WidgetID {
	WID_MIND_PRODUCES, ///< Filter by produced cargo.
	WID_MIND_ACCEPTS, ///< Filter by accepted cargo.
	WID_MIND_SORT, ///< Sort order.
	WID_MIND_LIST, ///< The industries.
	WID_MIND_SCROLL, ///< Scrollbar of the list.
	WID_MIND_FUND, ///< Fund new industry.
};

/** Widgets of the mobile Fund new industry (round 5 design, 9.3). */
enum MobileBuildIndustryWidgets : WidgetID {
	WID_MBI_TITLE, ///< Title.
	WID_MBI_CLOSE, ///< Close.
	WID_MBI_LIST, ///< The industry types.
	WID_MBI_SCROLL, ///< Scrollbar of the list.
	WID_MBI_SEL_FOOTER, ///< Selection showing the review footer while placing.
	WID_MBI_STATUS, ///< What to do, the cost, or the error.
	WID_MBI_CANCEL, ///< Cancel the industry in review, or stop placing.
	WID_MBI_FUND, ///< Fund the industry in review.
};

/** Widgets of the mobile finances (round 5 design, batch 6). */
enum MobileFinancesWidgets : WidgetID {
	WID_MFIN_YEAR, ///< "<year> so far".
	WID_MFIN_COMPARE, ///< The year compared with.
	WID_MFIN_TABLE, ///< The groups, their categories and the profit.
	WID_MFIN_SCROLL, ///< Scrollbar of the table.
	WID_MFIN_LOAN, ///< Loan and bank balance.
	WID_MFIN_BORROW, ///< Borrow dropdown.
	WID_MFIN_REPAY, ///< Repay dropdown.
	WID_MFIN_SEL_COMPARE, ///< Selection hiding the compared year in the company's first year.
};

/** Widgets of the mobile refit window (round 5 design, 7.3). */
enum MobileRefitWidgets : WidgetID {
	WID_MRF_BACK, ///< Back to the window it was opened from.
	WID_MRF_TITLE, ///< "Refit <vehicle>".
	WID_MRF_CLOSE, ///< Close.
	WID_MRF_SEL_SCOPE, ///< Selection hiding the whole train / only this wagon choice (not a train, or a single vehicle).
	WID_MRF_WHOLE, ///< Refit the whole train.
	WID_MRF_ONLY_THIS, ///< Refit only this wagon.
	WID_MRF_LIST, ///< The cargoes.
	WID_MRF_SCROLL, ///< Scrollbar of the list.
	WID_MRF_COST, ///< Cost, or why it can't refit.
	WID_MRF_REFIT, ///< Refit.
};

/** Widgets of the long-press menu of track pieces (round 10 design, 9.3). */
enum MobilePieceMenuWidgets : WidgetID {
	WID_MPM_FIRST, ///< The first piece; the six follow in the cycle's order.
	WID_MPM_LAST = WID_MPM_FIRST + 5, ///< The last piece.
};

#endif /* WIDGETS_MOBILE_WIDGET_H */
