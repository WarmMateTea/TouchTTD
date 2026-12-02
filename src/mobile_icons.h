/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_icons.h The mono icon sheet of the mobile layout (round 8 design, section 6): one-colour icons drawn
 * in the colour of the surface they sit on.
 */

#ifndef MOBILE_ICONS_H
#define MOBILE_ICONS_H

#include "gfx_type.h"
#include "core/geometry_type.hpp"

bool HasMobileIcon(std::string_view id);
bool DrawMobileIcon(std::string_view id, int x, int y, int size, PixelColour colour);
bool DrawMobileIconCentred(std::string_view id, const Rect &r, int size, PixelColour colour);
void ClearMobileIconCache();

#endif /* MOBILE_ICONS_H */
