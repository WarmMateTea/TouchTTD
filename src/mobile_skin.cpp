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
#include "palette_func.h"
#include "settings_type.h"
#include "gfx_func.h"
#include "zoom_func.h"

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

bool _mobile_skin_viewport = false; ///< A viewport (the map) is being drawn: no skin colours there.
static MobileSkinSurface _mobile_skin_scope = MobileSkinSurface::Unknown; ///< What the widget being drawn is (set by the widget code).
static MobileSkinSurface _mobile_skin_surface = MobileSkinSurface::Unknown; ///< The surface of the last frame drawn in the scope.
static Rect _mobile_skin_frame{}; ///< Where the last frame was drawn (screen coordinates); text inside it takes its surface.
static Point _mobile_skin_text{}; ///< The middle of the text being drawn (screen coordinates).

/**
 * Tell the skins where the next text is drawn (DrawLayoutLine()).
 * @param left Left edge.
 * @param right Right edge.
 * @param top Top edge.
 */
void MobileSkinTextAt(int left, int right, int top)
{
	const DrawPixelInfo *dpi = _cur_dpi;
	if (dpi == nullptr) return;
	_mobile_skin_text = {(left + right) / 2 + dpi->left, top + GetCharacterHeight(FontSize::Normal) / 2 + dpi->top};
}

MobileSkinSurfaceScope::MobileSkinSurfaceScope(MobileSkinSurface surface) : previous(_mobile_skin_scope)
{
	_mobile_skin_scope = surface;
	_mobile_skin_surface = surface;
	_mobile_skin_frame = {};
}

MobileSkinSurfaceScope::~MobileSkinSurfaceScope()
{
	_mobile_skin_scope = this->previous;
	_mobile_skin_surface = this->previous;
	_mobile_skin_frame = {};
}

/** @return The skin in use (Settings › Phone › Interface style). */
const MobileSkinDesc &GetMobileSkin()
{
	uint8_t id = _settings_client.gui.mobile_skin;
	if (id >= to_underlying(MobileSkinId::End)) id = 0;
	return _mobile_skins[id];
}

/**
 * The palette colour nearest to a token (UI drawing is palette based, in 8 bpp and 32 bpp alike).
 * @param c The token.
 * @return The palette index.
 */
static uint8_t TokenIndex(const MobileSkinColour &c)
{
	/* Every frame drawn asks: remember the answers (a skin has a few dozen colours). */
	static std::unordered_map<uint32_t, uint8_t> cache;
	auto it = cache.find(c.rgb);
	if (it != cache.end()) return it->second;
	uint8_t index = GetNearestColourIndex(static_cast<uint8_t>(c.rgb >> 16), static_cast<uint8_t>(c.rgb >> 8), static_cast<uint8_t>(c.rgb));
	cache[c.rgb] = index;
	return index;
}

/**
 * The surface a frame stands for, from what the widget code set and the frame's colour and flags.
 * @param colour The widget's colour scheme.
 * @param flags The frame's flags.
 * @return The surface.
 */
static MobileSkinSurface GetFrameSurface(Colours colour, FrameFlags flags)
{
	/* Colours that carry meaning: the primary action, destruction, the banners. */
	switch (colour) {
		case Colours::Green: return MobileSkinSurface::Go;
		case Colours::Red: return MobileSkinSurface::Stop;
		case Colours::Yellow: return MobileSkinSurface::News;
		case Colours::LightBlue: case Colours::Blue: return MobileSkinSurface::Tip;
		default: break;
	}
	/* The widget's own kind, not the last frame drawn: a window's DrawWidget() draws many frames in one panel. */
	MobileSkinSurface s = _mobile_skin_scope;
	if (s == MobileSkinSurface::Unknown || s == MobileSkinSurface::Panel) {
		/* Frames drawn by a window's own code: a lowered frame is a well. */
		s = flags.Test(FrameFlag::Lowered) ? MobileSkinSurface::Inset : MobileSkinSurface::Panel;
	}
	if (s == MobileSkinSurface::Button && flags.Test(FrameFlag::Lowered)) s = MobileSkinSurface::Select;
	return s;
}

/**
 * The background token of a surface.
 * @param t The skin's tokens.
 * @param s The surface.
 * @return The token.
 */
static const MobileSkinColour &GetSurfaceBackground(const MobileSkinTokens &t, MobileSkinSurface s)
{
	switch (s) {
		case MobileSkinSurface::Button: return t.button_bg;
		case MobileSkinSurface::Select: return t.select_bg;
		case MobileSkinSurface::Go: return t.go_bg;
		case MobileSkinSurface::Stop: return t.stop_bg;
		case MobileSkinSurface::Inset: return t.inset_bg;
		case MobileSkinSurface::Title: return t.title_bg;
		case MobileSkinSurface::News: return t.news_bg;
		case MobileSkinSurface::Tip: return t.tip_bg;
		default: return t.panel_bg;
	}
}

/**
 * The text token of a surface.
 * @param t The skin's tokens.
 * @param s The surface.
 * @return The token.
 */
static const MobileSkinColour &GetSurfaceText(const MobileSkinTokens &t, MobileSkinSurface s)
{
	switch (s) {
		case MobileSkinSurface::Button: return t.button_text;
		case MobileSkinSurface::Select: return t.select_text;
		case MobileSkinSurface::Go: return t.go_text;
		case MobileSkinSurface::Stop: return t.stop_text;
		case MobileSkinSurface::Inset: return t.inset_text;
		case MobileSkinSurface::Title: return t.title_text;
		case MobileSkinSurface::News: return t.news_text;
		case MobileSkinSurface::Tip: return t.tip_text;
		default: return t.text_primary;
	}
}

/**
 * Hook of the text colour (SetColourRemap() in gfx.cpp): on a skin, black, white and grey text takes the colour of the
 * surface it is drawn on; colours that mean something (red, yellow, green...) stay. The map is never changed.
 * @param palette_index The palette colour the text would get; replaced when the skin decides.
 * @param colour The text colour asked for.
 */
void MobileSkinRemapText(uint8_t &palette_index, TextColour colour)
{
	/* Text drawn outside any widget surface (tooltips draw their own background) keeps its colour. */
	if (_mobile_skin_viewport || !IsMobileSkinned()) return;
	const MobileSkinTokens &t = GetMobileSkin().colours;
	/* Text inside the last frame drawn is on that frame; elsewhere it is on the widget itself. */
	MobileSkinSurface s = _mobile_skin_frame.Contains(_mobile_skin_text) ? _mobile_skin_surface : _mobile_skin_scope;
	if (s == MobileSkinSurface::Unknown) return;
	switch (colour) {
		case TextColour::Black:
		case TextColour::White:
			palette_index = TokenIndex(GetSurfaceText(t, s));
			break;
		case TextColour::Grey:
			palette_index = TokenIndex(s == MobileSkinSurface::Button ? t.button_text_disabled : t.text_secondary);
			break;
		default:
			break;
	}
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
bool MobileSkinDrawFrame(int left, int top, int right, int bottom, Colours colour, FrameFlags flags)
{
	if (!IsMobileSkinned() || _mobile_skin_viewport) return false;
	/* Transparent frames (the classic darkening recolour) stay as they are. */
	if (flags.Test(FrameFlag::Transparent)) return false;

	const MobileSkinDesc &skin = GetMobileSkin();
	const MobileSkinTokens &t = skin.colours;
	MobileSkinSurface s = GetFrameSurface(colour, flags);
	/* Text drawn inside this frame afterwards takes its colours. */
	_mobile_skin_surface = s;
	if (_cur_dpi != nullptr) _mobile_skin_frame = {left + _cur_dpi->left, top + _cur_dpi->top, right + _cur_dpi->left, bottom + _cur_dpi->top};

	Rect r{left, top, right, bottom};
	if (!flags.Test(FrameFlag::BorderOnly)) GfxFillRect(r, PixelColour{TokenIndex(GetSurfaceBackground(t, s))});

	if (skin.frame == MobileFrameStyle::Flat) return true;
	/* FlatBorder: a border of 1 GUI pixel in the edge token, and Slate's lighter line along the top inside. */
	int px = std::max(1, ScaleGUITrad(1));
	PixelColour edge{TokenIndex(t.panel_edge)};
	GfxFillRect(r.WithHeight(px), edge);
	GfxFillRect(r.WithHeight(px, true), edge);
	GfxFillRect(r.WithWidth(px, false), edge);
	GfxFillRect(r.WithWidth(px, true), edge);
	if (t.panel_highlight.alpha != 0 && s == MobileSkinSurface::Panel && r.Height() > 3 * px) {
		GfxFillRect(r.Shrink(px).WithHeight(px), PixelColour{TokenIndex(t.panel_highlight)});
	}
	return true;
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
