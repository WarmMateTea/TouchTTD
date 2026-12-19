/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file mobile_gui.h Functions of the touch-first mobile layout. */

#ifndef MOBILE_GUI_H
#define MOBILE_GUI_H

#include "window_type.h"
#include "core/geometry_type.hpp"
#include "gfx_type.h"
#include "strings_type.h"
#include "road_type.h"

/** Left and right inset of titles and list rows in sheets, in GUI pixels at 1x (round 3 design, section 9.1). */
static constexpr int MOBILE_TEXT_INSET = 8;

/** List sheets in the TrueType skins (round 10 design, 3): row height, text inset and footer height, GUI pixels at 1x. */
static constexpr int MOBILE_LIST_ROW = 44;
static constexpr int MOBILE_LIST_INSET = 16;
static constexpr int MOBILE_LIST_FOOTER = 32;

bool IsMobileLayout();
void ShowMobileBuildQueue(size_t focus = SIZE_MAX);
void ShowMobilePieceMenu(const Window *toolbar, WidgetID status, int current, const std::array<bool, 6> &there);
void ApplyMobileListSpacing(Window *w, WidgetID search, WidgetID footer);
void DrawMobileListFooterLine(const Rect &r);
Rect GetMobileListTextRect(const Rect &r);
bool IsMobileMenus();
bool IsMobileShellWindow(WindowClass cls);
void ShowMobileVitalWindows();
void RelocateMobileWindows();
bool MobileConsumeOutsideTap(const Window *w);
bool MobileHandleBack();
bool MobileCloseOnMapTap();
void MobileDockOverlayInSheet(Window *w);
Point GetMobileToolbarAlignedWindowPosition(int window_width);
void ApplyMobileLayoutSetting();
void ApplyMobileSystemBars();
int GetMobileKeyboardHeight();
void CloseMobileSheetFromPage();
void SetMobileSheetFull(bool full);
bool IsMobileSheetOverlay(const Window *w);
Rect DrawMobileStatusWarning(const Rect &tr, const Rect &r);
Rect GetMobileVisibleMapRect();
Rect GetMobileEdgeGaps();
Point GetMobileMapCentreOffset();
void MobileShowInSheet(Window *w);
bool MobileShowFinancesInHub();
bool IsMobileLandscapeLayout();
void ShowMobileTips();
bool MobileReopenHubTab();
void MobileShowInfoWindow(Window *w);
bool IsMobileSheetOpen();
void CloseMobileSheetPublic();
Window *GetMobileConstructionToolbar();
void SetMobileTreesHiddenForLandscaping(bool landscaping);
void ShowMobileResumeBanner();
void RelocateMobileMainMenu();
void ShowMobileMenuBanner(std::string &&text);
void PlaceMobileMenuBanner(Window *w);
void ShowMobileBuildSheet();
void NoteMobileRecentTool(const Window *toolbar, WidgetID tool);
StringID GetMobileToolLabel(const Window *w, WidgetID widget);
void FitMobileToolLabel(const Window *w, WidgetID widget, Dimension &size);
bool IsMobileGhostWidget(const Window *w, WidgetID widget);
bool IsMobileSegmentWidget(const Window *w, WidgetID widget);
std::string_view MobileWidgetMonoIcon(const Window *w, WidgetID widget);
void DrawMobileAlongArrow(int x, int y, int size, bool down);
bool MobileWidgetDrawsOwnDisabled(const Window *w, WidgetID widget);
void UpdateMobileBridgeChips();
bool GetMobileSheetRect(Rect &r);
bool IsMobileCapsuleWidget(const Window *w, WidgetID widget);
void DrawMobileMoreCell(const Rect &r, SpriteID sprite, StringID label, bool active, bool disabled, std::string_view mono = {});
void PlaceMobileMoreSheet(Window *more, const Window *toolbar);
bool IsMobileTramToolbar();
void DrawMobileMoreButton(const Rect &r);
void DrawMobileTypeChip(const Rect &r, StringID heading, SpriteID sprite, const std::string &name);
void ShowMobileTypeChipDropdown(Window *toolbar, WidgetID widget, bool road, RoadTramType rtt);
void OnMobileTypeChipSelect(int index, bool road);
void ShowMobileBuildFlyoutForToolbar(Window *toolbar, WidgetID widget);
bool ShowMobileError(const std::string &summary, const std::string &detail);
void DrawMobileIconButton(const Rect &r, SpriteID sprite, StringID label, bool lowered, bool disabled, FontSize font_size = FontSize::Normal, std::string_view mono = {});
void DrawMobileTitle(const Rect &r, std::string_view text);

void ShowMobileNewsBanner();
void CloseMobileNewsBanner();
bool IsMobileNewsBannerShown();

#endif /* MOBILE_GUI_H */
