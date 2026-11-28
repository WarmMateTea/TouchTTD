/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file mobile_skin.cpp Skins of the mobile layout: the token table and the drawing hooks (round 6 design, section 5). */

#include "stdafx.h"
#include "mobile_skin.h"
#include "mobile_gui.h"

#include "table/strings.h"

#include "safeguards.h"

/** Shorthand for a token: 0xRRGGBB and an alpha in percent. */
static constexpr MobileSkinColour Rgb(uint32_t rgb, uint8_t alpha_percent = 100)
{
	return {rgb, static_cast<uint8_t>(alpha_percent * 255 / 100)};
}

/** The skins, by MobileSkinId (round 6 design, 5.2). Classic draws as today; its tokens are unused. */
static const MobileSkinDesc _mobile_skins[] = {
	{
		MobileSkinId::Classic, STR_MOBILE_SKIN_CLASSIC, {},
		MobileFrameStyle::Bevel, 0, 0, 0, nullptr, false,
	},
	{
		MobileSkinId::Slate, STR_MOBILE_SKIN_SLATE, {
			.panel_bg = Rgb(0x1E2530), .panel_bar_bg = Rgb(0x1E2530), .panel_edge = Rgb(0x3A4658), .panel_highlight = Rgb(0x2B3442),
			.title_bg = Rgb(0x161C25), .title_text = Rgb(0xE6EBF2),
			.button_bg = Rgb(0x262F3C), .button_bg_pressed = Rgb(0x323D4D), .button_text = Rgb(0xE6EBF2), .button_text_disabled = Rgb(0x6B778A),
			.select_bg = Rgb(0xF2C230), .select_text = Rgb(0x17130A),
			.go_bg = Rgb(0x3FA34D), .go_text = Rgb(0x08150A), .stop_bg = Rgb(0xC0392B), .stop_text = Rgb(0xFFFFFF),
			.text_primary = Rgb(0xE6EBF2), .text_secondary = Rgb(0xAEB8C6), .text_money = Rgb(0xF2C230), .text_negative = Rgb(0xFF7A6B), .text_warning = Rgb(0xFFB020),
			.inset_bg = Rgb(0x141A22), .inset_text = Rgb(0xE6EBF2),
			.news_bg = Rgb(0xF2C230), .news_text = Rgb(0x17130A), .error_bg = Rgb(0xC0392B), .error_text = Rgb(0xFFFFFF), .tip_bg = Rgb(0x2F6FD0), .tip_text = Rgb(0xFFFFFF),
		},
		MobileFrameStyle::FlatBorder, 0, 0, 0, nullptr, false,
	},
	{
		MobileSkinId::Flat, STR_MOBILE_SKIN_FLAT, {
			.panel_bg = Rgb(0xF6F7F9), .panel_bar_bg = Rgb(0xF6F7F9), .panel_edge = Rgb(0xCFD5DD), .panel_highlight = Rgb(0xF6F7F9, 0),
			.title_bg = Rgb(0xE9ECF0), .title_text = Rgb(0x1B2230),
			.button_bg = Rgb(0xF6F7F9), .button_bg_pressed = Rgb(0xE3E7EC), .button_text = Rgb(0x1B2230), .button_text_disabled = Rgb(0x9AA3AF),
			.select_bg = Rgb(0x1B2230), .select_text = Rgb(0xFFFFFF),
			.go_bg = Rgb(0x1F7A4D), .go_text = Rgb(0xFFFFFF), .stop_bg = Rgb(0xB42318), .stop_text = Rgb(0xFFFFFF),
			.text_primary = Rgb(0x1B2230), .text_secondary = Rgb(0x4A5566), .text_money = Rgb(0x1F6B3A), .text_negative = Rgb(0xB42318), .text_warning = Rgb(0xB54708),
			.inset_bg = Rgb(0xFFFFFF), .inset_text = Rgb(0x1B2230),
			.news_bg = Rgb(0xFFE58A), .news_text = Rgb(0x1B2230), .error_bg = Rgb(0xB42318), .error_text = Rgb(0xFFFFFF), .tip_bg = Rgb(0x1F5FBF), .tip_text = Rgb(0xFFFFFF),
		},
		MobileFrameStyle::FlatBorder, 5, 5, 0, "Inter-Regular.ttf", true,
	},
	{
		MobileSkinId::Glass, STR_MOBILE_SKIN_GLASS, {
			.panel_bg = Rgb(0x0E1218, 85), .panel_bar_bg = Rgb(0x0E1218, 72), .panel_edge = Rgb(0xFFFFFF, 14), .panel_highlight = Rgb(0x0E1218, 0),
			.title_bg = Rgb(0x0E1218, 85), .title_text = Rgb(0xEEF2F7),
			.button_bg = Rgb(0xFFFFFF, 8), .button_bg_pressed = Rgb(0xFFFFFF, 18), .button_text = Rgb(0xEEF2F7), .button_text_disabled = Rgb(0x8C98A8),
			.select_bg = Rgb(0x3D8BFF), .select_text = Rgb(0xFFFFFF),
			.go_bg = Rgb(0x2FB36B), .go_text = Rgb(0xFFFFFF), .stop_bg = Rgb(0xE5484D), .stop_text = Rgb(0xFFFFFF),
			.text_primary = Rgb(0xEEF2F7), .text_secondary = Rgb(0xA9B4C2), .text_money = Rgb(0xFFD34D), .text_negative = Rgb(0xFF7B7B), .text_warning = Rgb(0xFF9F43),
			.inset_bg = Rgb(0x000000, 30), .inset_text = Rgb(0xEEF2F7),
			.news_bg = Rgb(0xFFD34D), .news_text = Rgb(0x17130A), .error_bg = Rgb(0xE5484D), .error_text = Rgb(0xFFFFFF), .tip_bg = Rgb(0x3D8BFF), .tip_text = Rgb(0xFFFFFF),
		},
		MobileFrameStyle::FlatBorder, 8, 7, 6, "Manrope-Regular.ttf", true,
	},
};
static_assert(std::size(_mobile_skins) == to_underlying(MobileSkinId::End));

/** @return The skin in use (Classic until the skins are switched on in Settings). */
const MobileSkinDesc &GetMobileSkin()
{
	return _mobile_skins[to_underlying(MobileSkinId::Classic)];
}

/** @return Whether the mobile layout draws with a skin other than Classic (skins never apply to the desktop layout). */
bool IsMobileSkinned()
{
	return IsMobileMenus() && GetMobileSkin().id != MobileSkinId::Classic;
}

/**
 * Hook of DrawFrameRect(): panels, buttons and insets in the skin's frame style.
 * @param left Left edge.
 * @param top Top edge.
 * @param right Right edge.
 * @param bottom Bottom edge.
 * @param colour The widget's colour scheme.
 * @param flags Lowered (pressed, inset), Darkened, Transparent, BorderOnly.
 * @return \c true when the skin drew it; \c false to draw the classic bevel.
 */
bool MobileSkinDrawFrame([[maybe_unused]] int left, [[maybe_unused]] int top, [[maybe_unused]] int right, [[maybe_unused]] int bottom, [[maybe_unused]] Colours colour, [[maybe_unused]] FrameFlags flags)
{
	if (!IsMobileSkinned()) return false;
	return false;
}

/**
 * Hook for text colours by meaning.
 * @param meaning What the text is.
 * @param classic The colour Classic uses.
 * @return The colour to draw with.
 */
TextColour MobileSkinTextColour([[maybe_unused]] MobileSkinText meaning, TextColour classic)
{
	return classic;
}

/**
 * Hook for icons: the mono icon sheet replaces classic sprites in skins that use it.
 * @param classic The classic sprite.
 * @return The sprite to draw.
 */
SpriteID MobileSkinIcon(SpriteID classic)
{
	return classic;
}

/** @return The skin's extra gap around floating chrome, in GUI pixels at 1x (Glass). */
int MobileSkinChromeMargin()
{
	return IsMobileSkinned() ? GetMobileSkin().chrome_margin : 0;
}
