/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file rail_widget.h Types related to the rail widgets. */

#ifndef WIDGETS_RAIL_WIDGET_H
#define WIDGETS_RAIL_WIDGET_H

/** Widgets of the #BuildRailToolbarWindow class. */
enum RailToolbarWidgets : WidgetID {
	/* Name starts with RA instead of R, because of collision with RoadToolbarWidgets */
	WID_RAT_CAPTION,        ///< Caption of the window.
	WID_RAT_BUILD_NS,       ///< Build rail along the game view Y axis.
	WID_RAT_BUILD_X,        ///< Build rail along the game grid X axis.
	WID_RAT_BUILD_EW,       ///< Build rail along the game view X axis.
	WID_RAT_BUILD_Y,        ///< Build rail along the game grid Y axis.
	WID_RAT_AUTORAIL,       ///< Autorail tool.
	WID_RAT_DEMOLISH,       ///< Destroy something with dynamite!
	WID_RAT_BUILD_DEPOT,    ///< Build a depot.
	WID_RAT_BUILD_WAYPOINT, ///< Build a waypoint.
	WID_RAT_BUILD_STATION,  ///< Build a station.
	WID_RAT_BUILD_SIGNALS,  ///< Build signals.
	WID_RAT_BUILD_BRIDGE,   ///< Build a bridge.
	WID_RAT_BUILD_TUNNEL,   ///< Build a tunnel.
	WID_RAT_REMOVE,         ///< Bulldozer to remove rail.
	WID_RAT_CONVERT_RAIL,   ///< Convert other rail to this type.
	WID_RAT_CATEGORY,       ///< Mobile layout: rail type and construction category flyout.
	WID_RAT_MORE,           ///< Mobile layout: flyout with the less used tools.
	WID_RAT_STATUS,         ///< Mobile layout: status line.
	WID_RAT_CANCEL,         ///< Mobile layout: cancel the selection in review.
	WID_RAT_CONFIRM,        ///< Mobile layout: build (or remove, demolish, convert) the selection in review.
	WID_RAT_UNDO,           ///< Mobile layout: undo the last construction.
	WID_RAT_EXIT,           ///< Mobile layout: leave build mode (portrait, where the dock is hidden).
	WID_RAT_SEL_TOOLS,      ///< Mobile layout: selection hiding the tools while picking a bridge.
	WID_RAT_SEL_CONFIRM,    ///< Mobile layout: selection between confirm, undo and nothing.
	WID_RAT_SEL_HIDDEN,     ///< Mobile layout: never shown; holds the tools that are in the More flyout.
	WID_RAT_SEL_ROTATE,     ///< Mobile layout: selection showing the Rotate button while a depot is in review.
	WID_RAT_ROTATE,         ///< Mobile layout: turn the entrance of the depot in review.
	WID_RAT_GAP_BOTTOM,     ///< Mobile layout: spacer filling the screen edge's inset at the bottom.
	WID_RAT_SEL_CANCEL,     ///< Mobile layout: selection hiding Cancel while the tools are hidden by a sheet.
	WID_RAT_SHOW_TOOLS,     ///< Mobile layout: closes the sheet that hides the tools.
	WID_RAT_SEL_OPT_BRIDGE, ///< Mobile layout, landscape: hides Bridge (into More) when the status line would be too narrow.
	WID_RAT_SEL_OPT_TUNNEL, ///< Mobile layout, landscape: hides Tunnel likewise.
	WID_RAT_SEL_OPT_DEMOLISH, ///< Mobile layout, landscape: hides Demolish likewise.
	WID_RAT_CURVE, ///< Mobile layout: lay the smoothest track between two tapped tiles.
};

/** Widgets of the mobile layout's More flyout of the rail toolbar. */
enum MobileRailMoreWidgets : WidgetID {
	WID_RMORE_FIRST, ///< First tool button; the others follow.
	WID_RMORE_LAST = WID_RMORE_FIRST + 8, ///< Last possible tool button.
	WID_RMORE_SEL_EXTRA, ///< Selection hiding the third row when there are only six tools.
	WID_RMORE_SEL_ROW2, ///< Selection hiding the second row when there are only three tools.
	WID_RMORE_TITLE, ///< The sheet's title (round 10 design, 4).
	WID_RMORE_CLOSE, ///< Close the sheet.
};

/** Widgets of the #BuildRailStationWindow class. */
enum BuildRailStationWidgets : WidgetID {
	/* Name starts with BRA instead of BR, because of collision with BuildRoadStationWidgets */
	WID_BRAS_PLATFORM_DIR_X,       ///< Button to select '/' view.
	WID_BRAS_PLATFORM_DIR_Y,       ///< Button to select '\' view.

	WID_BRAS_PLATFORM_NUM_1,       ///< Button to select stations with a single platform.
	WID_BRAS_PLATFORM_NUM_2,       ///< Button to select stations with 2 platforms.
	WID_BRAS_PLATFORM_NUM_3,       ///< Button to select stations with 3 platforms.
	WID_BRAS_PLATFORM_NUM_4,       ///< Button to select stations with 4 platforms.
	WID_BRAS_PLATFORM_NUM_5,       ///< Button to select stations with 5 platforms.
	WID_BRAS_PLATFORM_NUM_6,       ///< Button to select stations with 6 platforms.
	WID_BRAS_PLATFORM_NUM_7,       ///< Button to select stations with 7 platforms.

	WID_BRAS_PLATFORM_LEN_1,       ///< Button to select single tile length station platforms.
	WID_BRAS_PLATFORM_LEN_2,       ///< Button to select 2 tiles length station platforms.
	WID_BRAS_PLATFORM_LEN_3,       ///< Button to select 3 tiles length station platforms.
	WID_BRAS_PLATFORM_LEN_4,       ///< Button to select 4 tiles length station platforms.
	WID_BRAS_PLATFORM_LEN_5,       ///< Button to select 5 tiles length station platforms.
	WID_BRAS_PLATFORM_LEN_6,       ///< Button to select 6 tiles length station platforms.
	WID_BRAS_PLATFORM_LEN_7,       ///< Button to select 7 tiles length station platforms.

	WID_BRAS_PLATFORM_DRAG_N_DROP, ///< Button to enable drag and drop type station placement.

	WID_BRAS_HIGHLIGHT_OFF,        ///< Button for turning coverage highlighting off.
	WID_BRAS_HIGHLIGHT_ON,         ///< Button for turning coverage highlighting on.
	WID_BRAS_COVERAGE_TEXTS,       ///< Empty space for the coverage texts.
	WID_BRAS_TITLE,                ///< Mobile layout: title.
	WID_BRAS_CLOSE,                ///< Mobile layout: close, which drops the station tool.
	WID_BRAS_COVERAGE_TOGGLE,      ///< Mobile layout: toggle for showing the catchment area.
	WID_BRAS_SEL_JOIN,             ///< Mobile layout: selection showing the join dropdown when there is a station to join.
	WID_BRAS_JOIN,                 ///< Mobile layout: dropdown choosing the station to join.
	WID_BRAS_TRACKS_LABEL,         ///< Mobile layout: label above the number of tracks.
	WID_BRAS_LENGTH_LABEL,         ///< Mobile layout: label above the platform length.
	WID_BRAS_TRACKS_MINUS,         ///< Mobile layout: one track fewer (round 10 design, 5).
	WID_BRAS_TRACKS_VALUE,         ///< Mobile layout: the number of tracks.
	WID_BRAS_TRACKS_PLUS,          ///< Mobile layout: one track more.
	WID_BRAS_LENGTH_MINUS,         ///< Mobile layout: one tile shorter.
	WID_BRAS_LENGTH_VALUE,         ///< Mobile layout: the platform length.
	WID_BRAS_LENGTH_PLUS,          ///< Mobile layout: one tile longer.
	WID_BRAS_SEL_MOBILE_HIDDEN,    ///< Mobile layout: never shown; holds the 1-7 buttons the shared code still sets.
	WID_BRAS_SEL_TYPE_CHIP,        ///< Mobile layout: selection showing the type chip when there is more than one station type.
	WID_BRAS_TYPE_CHIP,            ///< Mobile layout: the station type as a soft chip; opens the list of types (round 10 design, 5).

	WID_BRAS_PLATFORM_NUM_BEGIN = WID_BRAS_PLATFORM_NUM_1 - 1, ///< Helper for determining the chosen platform width.
	WID_BRAS_PLATFORM_LEN_BEGIN = WID_BRAS_PLATFORM_LEN_1 - 1, ///< Helper for determining the chosen platform length.
};

/** Widgets of the #BuildSignalWindow class. */
enum BuildSignalWidgets : WidgetID {
	WID_BS_CAPTION,            ///< Caption for the Signal Selection window.
	WID_BS_SEMAPHORE_NORM,     ///< Build a semaphore normal block signal.
	WID_BS_SEMAPHORE_ENTRY,    ///< Build a semaphore entry block signal.
	WID_BS_SEMAPHORE_EXIT,     ///< Build a semaphore exit block signal.
	WID_BS_SEMAPHORE_COMBO,    ///< Build a semaphore combo block signal.
	WID_BS_SEMAPHORE_PBS,      ///< Build a semaphore path signal.
	WID_BS_SEMAPHORE_PBS_OWAY, ///< Build a semaphore one way path signal.
	WID_BS_ELECTRIC_NORM,      ///< Build an electric normal block signal.
	WID_BS_ELECTRIC_ENTRY,     ///< Build an electric entry block signal.
	WID_BS_ELECTRIC_EXIT,      ///< Build an electric exit block signal.
	WID_BS_ELECTRIC_COMBO,     ///< Build an electric combo block signal.
	WID_BS_ELECTRIC_PBS,       ///< Build an electric path signal.
	WID_BS_ELECTRIC_PBS_OWAY,  ///< Build an electric one way path signal.
	WID_BS_CONVERT,            ///< Convert the signal.
	WID_BS_DRAG_SIGNALS_DENSITY_LABEL,    ///< The current signal density.
	WID_BS_DRAG_SIGNALS_DENSITY_DECREASE, ///< Decrease the signal density.
	WID_BS_DRAG_SIGNALS_DENSITY_INCREASE, ///< Increase the signal density.
	WID_BS_BLOCK_SEL,           ///< Container for the block signal group, which can be hidden.
	WID_BS_BLOCK_SPACER_SEL,    ///< Container for the spacer between block and path signal groups, which can be hidden.
	WID_BS_TITLE,               ///< Mobile layout: title of the picker.
	WID_BS_CLOSE,               ///< Mobile layout: close, which drops the signal tool.
	WID_BS_MOBILE_ELECTRIC,     ///< Mobile layout: electric signals.
	WID_BS_MOBILE_SEMAPHORE,    ///< Mobile layout: semaphores.
	WID_BS_REMOVE,              ///< Mobile layout: remove signals rather than build them.
};

/** Widgets of the #BuildRailDepotWindow class. */
enum BuildRailDepotWidgets : WidgetID {
	/* Name starts with BRA instead of BR, because of collision with BuildRoadDepotWidgets */
	WID_BRAD_DEPOT_NE, ///< Build a depot with the entrance in the north east.
	WID_BRAD_DEPOT_SE, ///< Build a depot with the entrance in the south east.
	WID_BRAD_DEPOT_SW, ///< Build a depot with the entrance in the south west.
	WID_BRAD_DEPOT_NW, ///< Build a depot with the entrance in the north west.
};

/** Widgets of the #BuildRailWaypointWindow class. */
enum BuildRailWaypointWidgets : WidgetID {
	WID_BRW_FILTER,          ///< Text filter.
	WID_BRW_WAYPOINT_MATRIX, ///< Matrix with waypoints.
	WID_BRW_WAYPOINT,        ///< A single waypoint.
	WID_BRW_SCROLL,          ///< Scrollbar for the matrix.
	WID_BRW_NAME,            ///< Name of selected waypoint.
};

#endif /* WIDGETS_RAIL_WIDGET_H */
