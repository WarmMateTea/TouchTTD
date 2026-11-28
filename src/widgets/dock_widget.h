/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file dock_widget.h Types related to the dock widgets. */

#ifndef WIDGETS_DOCK_WIDGET_H
#define WIDGETS_DOCK_WIDGET_H

/** Widgets of the #BuildDocksDepotWindow class. */
enum BuildDockDepotWidgets : WidgetID {
	WID_BDD_BACKGROUND, ///< Background of the window.
	WID_BDD_X,          ///< X-direction button.
	WID_BDD_Y,          ///< Y-direction button.
};

/** Widgets of the #BuildDocksStationWindow window. */
enum BuildDocksStationWidgets : WidgetID {
	WID_BDSW_BACKGROUND, ///< Background panel.
	WID_BDSW_LT_OFF,     ///< 'Off' button of coverage high light.
	WID_BDSW_LT_ON,      ///< 'On' button of coverage high light.
	WID_BDSW_INFO,       ///< 'Coverage highlight' label.
	WID_BDSW_ACCEPTANCE, ///< Acceptance info.
	WID_BDSW_MOBILE_TITLE, ///< Mobile layout: title.
	WID_BDSW_MOBILE_CLOSE, ///< Mobile layout: close (drops the tool).
	WID_BDSW_MOBILE_COVERAGE, ///< Mobile layout: show catchment area, on or off.
	WID_BDSW_MOBILE_SEL_JOIN, ///< Mobile layout: selection showing the join row when there is a choice.
	WID_BDSW_MOBILE_JOIN, ///< Mobile layout: which station the pending dock joins.
	WID_BDSW_MOBILE_SEL_HIDDEN, ///< Mobile layout: selection hiding the desktop parts the window expects.
};

/** Widgets of the #BuildDocksToolbarWindow class. */
enum DockToolbarWidgets : WidgetID {
	WID_DT_CANAL,          ///< Build canal button.
	WID_DT_LOCK,           ///< Build lock button.
	WID_DT_DEMOLISH,       ///< Demolish aka dynamite button.
	WID_DT_DEPOT,          ///< Build depot button.
	WID_DT_STATION,        ///< Build station button.
	WID_DT_BUOY,           ///< Build buoy button.
	WID_DT_RIVER,          ///< Build river button (in scenario editor).
	WID_DT_BUILD_AQUEDUCT, ///< Build aqueduct button.
};

#endif /* WIDGETS_DOCK_WIDGET_H */
