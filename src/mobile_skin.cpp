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
#include "mobile_icons.h"
#include "palette_func.h"
#include "table/sprites.h"
#include "settings_type.h"
#include "gfx_func.h"
#include "zoom_func.h"
#include "fontcache.h"
#include "fileio_func.h"
#include "window_func.h"
#include "strings_func.h"
#include "viewport_func.h"
#include "window_gui.h"

#include "table/strings.h"
#include "debug.h"
#include "timer/timer_window.h"
#include "timer/timer.h"
#include "core/backup_type.hpp"
#include "blitter/factory.hpp"
#include "console_func.h"
#include <cmath>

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
		/* Round 9 design, 2.2: Classic dark replaces Slate (same stored number). Classic's drawing exactly (bevels, the
		 * sprite font, sprite icons), dark colours. */
		MobileSkinId::ClassicDark, STR_MOBILE_SKIN_CLASSIC_DARK, {
			.panel_bg = Rgb(0x2A2A2A), .panel_bar_bg = Rgb(0x2A2A2A), .panel_edge = Rgb(0x151515), .panel_highlight = Rgb(0x2A2A2A, 0),
			.title_bg = Rgb(0x1A1A1A), .title_text = Rgb(0xE8E8E8),
			.button_bg = Rgb(0x333333), .button_bg_pressed = Rgb(0x222222), .button_text = Rgb(0xE8E8E8), .button_text_disabled = Rgb(0x7A7A7A),
			.select_bg = Rgb(0xF2C230), .select_text = Rgb(0x17130A),
			.go_bg = Rgb(0x3FA34D), .go_text = Rgb(0x08150A), .stop_bg = Rgb(0xC0392B), .stop_text = Rgb(0xFFFFFF),
			.text_primary = Rgb(0xE8E8E8), .text_secondary = Rgb(0xB0B0B0), .text_money = Rgb(0xF2C230), .text_negative = Rgb(0xFF7A6B), .text_warning = Rgb(0xFFB020),
			.inset_bg = Rgb(0x141414), .inset_text = Rgb(0xE8E8E8),
			.news_bg = Rgb(0xF2C230), .news_text = Rgb(0x17130A), .error_bg = Rgb(0xC0392B), .error_text = Rgb(0xFFFFFF), .tip_bg = Rgb(0x2F6FD0), .tip_text = Rgb(0xFFFFFF),
			.row_line = Rgb(0x3A3A3A), .row_highlight = Rgb(0x3A3A3A), .row_total_line = Rgb(0x5A5A5A),
			.bevel_light = Rgb(0x3E3E3E), .bevel_dark = Rgb(0x151515),
		},
		MobileFrameStyle::Bevel, 0, 0, 0, nullptr, false,
	},
	{
		/* Round 9 design, 2.3: from outlines to fills. White sheets, borderless buttons on a light grey, a strong blue
		 * selection (the light skin needs it most). */
		MobileSkinId::Flat, STR_MOBILE_SKIN_FLAT, {
			.panel_bg = Rgb(0xFFFFFF), .panel_bar_bg = Rgb(0xFFFFFF), .panel_edge = Rgb(0xE1E5EA), .panel_highlight = Rgb(0xFFFFFF, 0),
			.title_bg = Rgb(0xFFFFFF), .title_text = Rgb(0x1B2230),
			.button_bg = Rgb(0xEEF1F4), .button_bg_pressed = Rgb(0xE1E5EA), .button_text = Rgb(0x1B2230), .button_text_disabled = Rgb(0x9AA3AF),
			.select_bg = Rgb(0x1F5FBF), .select_text = Rgb(0xFFFFFF),
			.go_bg = Rgb(0x1F7A4D), .go_text = Rgb(0xFFFFFF), .stop_bg = Rgb(0xB42318), .stop_text = Rgb(0xFFFFFF),
			.text_primary = Rgb(0x1B2230), .text_secondary = Rgb(0x4A5566), .text_money = Rgb(0x1F6B3A), .text_negative = Rgb(0xB42318), .text_warning = Rgb(0xB54708),
			.inset_bg = Rgb(0xF3F5F8), .inset_text = Rgb(0x1B2230),
			.news_bg = Rgb(0xFFE58A), .news_text = Rgb(0x1B2230), .error_bg = Rgb(0xB42318), .error_text = Rgb(0xFFFFFF), .tip_bg = Rgb(0x1F5FBF), .tip_text = Rgb(0xFFFFFF),
			.row_line = Rgb(0xE6E9EE), .row_highlight = Rgb(0xEAF2FF), .row_total_line = Rgb(0x9AA3AF),
		},
		MobileFrameStyle::FlatBorder, 12, 8, 0, "Inter-Medium.ttf", true, true,
	},
	{
		MobileSkinId::Glass, STR_MOBILE_SKIN_GLASS, {
			/* Round 8 design, 4.2: the Frosted target's tokens, through the palette rules until 32 bpp lands. */
			.panel_bg = Rgb(0x121820, 62), .panel_bar_bg = Rgb(0x121820, 62), .panel_edge = Rgb(0xFFFFFF, 18), .panel_highlight = Rgb(0x121820, 0),
			.title_bg = Rgb(0x121820, 0), .title_text = Rgb(0xF1F4F8), // Titles sit on the panel: no separate band.
			.button_bg = Rgb(0xFFFFFF, 10), .button_bg_pressed = Rgb(0xFFFFFF, 18), .button_text = Rgb(0xF1F4F8), .button_text_disabled = Rgb(0x8C98A8),
			.select_bg = Rgb(0x2F6FE0), .select_text = Rgb(0xFFFFFF), // 4.7:1; the pilot's #3D8BFF was 3.3:1.
			.go_bg = Rgb(0x2FB36B), .go_text = Rgb(0x06210F), .stop_bg = Rgb(0xC93C3C), .stop_text = Rgb(0xFFFFFF), // Dark text on the bright green: 7:1.
			.text_primary = Rgb(0xF1F4F8), .text_secondary = Rgb(0xB4BFCC), .text_money = Rgb(0xFFD34D), .text_negative = Rgb(0xFF8A80), .text_warning = Rgb(0xFFB020),
			.inset_bg = Rgb(0x000000, 25), .inset_text = Rgb(0xF1F4F8),
			.news_bg = Rgb(0xFFD34D), .news_text = Rgb(0x17130A), .error_bg = Rgb(0xC93C3C), .error_text = Rgb(0xFFFFFF), .tip_bg = Rgb(0x2F6FE0), .tip_text = Rgb(0xFFFFFF),
			.row_line = Rgb(0xFFFFFF, 8), .row_highlight = Rgb(0xFFFFFF, 12), .row_total_line = Rgb(0xFFFFFF, 35),
		},
		MobileFrameStyle::FlatBorder, 12, 7, 6, "Manrope-Variable.ttf", true, true,
	},
	{
		MobileSkinId::Night, STR_MOBILE_SKIN_NIGHT, {
			/* Round 8 design, 4.2: Glass's shapes with opaque panels. */
			.panel_bg = Rgb(0x141A21), .panel_bar_bg = Rgb(0x141A21), .panel_edge = Rgb(0x2C3644), .panel_highlight = Rgb(0x141A21, 0),
			.title_bg = Rgb(0x10151B), .title_text = Rgb(0xEEF2F7),
			.button_bg = Rgb(0x222A35), .button_bg_pressed = Rgb(0x2C3644), .button_text = Rgb(0xEEF2F7), .button_text_disabled = Rgb(0x6B778A),
			.select_bg = Rgb(0x2F6FE0), .select_text = Rgb(0xFFFFFF),
			.go_bg = Rgb(0x2FB36B), .go_text = Rgb(0x06210F), .stop_bg = Rgb(0xC93C3C), .stop_text = Rgb(0xFFFFFF),
			.text_primary = Rgb(0xEEF2F7), .text_secondary = Rgb(0x9AA6B5), .text_money = Rgb(0xFFD34D), .text_negative = Rgb(0xFF8A80), .text_warning = Rgb(0xFFB020),
			.inset_bg = Rgb(0x10151B), .inset_text = Rgb(0xEEF2F7),
			.news_bg = Rgb(0xFFD34D), .news_text = Rgb(0x17130A), .error_bg = Rgb(0xC93C3C), .error_text = Rgb(0xFFFFFF), .tip_bg = Rgb(0x2F6FE0), .tip_text = Rgb(0xFFFFFF),
			.row_line = Rgb(0x222A35), .row_highlight = Rgb(0x1C2A40), .row_total_line = Rgb(0x3A4658),
		},
		MobileFrameStyle::FlatBorder, 12, 7, 6, "Manrope-Variable.ttf", true, true,
	},
};
static_assert(std::size(_mobile_skins) == to_underlying(MobileSkinId::End));

bool _mobile_skin_viewport = false; ///< A viewport (the map) is being drawn: no skin colours there.
static MobileSkinSurface _mobile_skin_scope = MobileSkinSurface::Unknown; ///< What the widget being drawn is (set by the widget code).
static MobileSkinSurface _mobile_skin_surface = MobileSkinSurface::Unknown; ///< The surface of the last frame drawn in the scope.
static Rect _mobile_skin_frame{}; ///< Where the last frame was drawn (screen coordinates); text inside it takes its surface.
static Point _mobile_skin_text{}; ///< The middle of the text being drawn (screen coordinates).
static std::vector<Rect> _mobile_skin_darkened; ///< Translucent panels already darkened in the window being painted (screen coordinates).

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

bool _mobile_skin_ghost_buttons = false;
int _mobile_skin_radius = 0;
bool _mobile_skin_lowered_select = false;
bool _mobile_skin_capsule = false;
bool _mobile_skin_container = false;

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
static uint8_t TokenIndex(const MobileSkinColour &c, const MobileSkinColour *text = nullptr);

/**
 * Distance between a palette colour and a token: the measure of FindNearestColourIndex() in palette.cpp.
 * @param c The palette colour.
 * @param rgb The token, 0xRRGGBB.
 * @return The (squared, weighted) distance.
 */
static uint TokenDistance(const Colour &c, uint32_t rgb)
{
	int r = c.r - static_cast<int>((rgb >> 16) & 0xFF);
	int g = c.g - static_cast<int>((rgb >> 8) & 0xFF);
	int b = c.b - static_cast<int>(rgb & 0xFF);
	int avgr = (c.r + static_cast<int>((rgb >> 16) & 0xFF)) / 2;
	return static_cast<uint>((2 + avgr / 256.0) * r * r + 4 * g * g + (2 + (255 - avgr) / 256.0) * b * b);
}

/**
 * Relative luminance (WCAG 2) of a colour.
 * @param r Red.
 * @param g Green.
 * @param b Blue.
 * @return Luminance, 0..1.
 */
static double Luminance(int r, int g, int b)
{
	auto lin = [](int v) { double s = v / 255.0; return s <= 0.03928 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4); };
	return 0.2126 * lin(r) + 0.7152 * lin(g) + 0.0722 * lin(b);
}

/**
 * Contrast ratio (WCAG 2) of two colours.
 * @param a One colour.
 * @param b The other.
 * @return The ratio, 1..21.
 */
static double ContrastRatio(const Colour &a, const Colour &b)
{
	double la = Luminance(a.r, a.g, a.b);
	double lb = Luminance(b.r, b.g, b.b);
	return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

/**
 * The palette colour for a token (UI drawing is palette based, in 8 bpp and 32 bpp alike). Rules (round 7 design, 2.3
 * and 2.4):
 * - the nearest entry, when one is close;
 * - otherwise, for a near-neutral token, the nearest entry that is no more saturated than it (a bluer, more saturated
 *   slate stood out);
 * - for a surface with text on it, only entries that keep a contrast of at least 4.5:1 with that text.
 * @param c The token.
 * @param text The token of the text drawn on it, or \c nullptr.
 * @return The palette index.
 */
/** Corners of a rounded rectangle, for #FillRoundedRect: which ones are rounded. */
enum RoundedCorners : uint8_t {
	CORNER_TL = 1, ///< Top left.
	CORNER_TR = 2, ///< Top right.
	CORNER_BL = 4, ///< Bottom left.
	CORNER_BR = 8, ///< Bottom right.
	CORNERS_ALL = 15, ///< All four.
};

/* --- Exact colours (round 9 design, 1 a) ---
 * With a 32 bpp blitter the skins draw their tokens with the exact design values. Drawing still takes palette
 * indices, so a token is lent one of the palette's twelve unused entries (214-225, all the same magenta, which no
 * sprite uses) holding its exact colour for the paint of one window; the entries get their colour back afterwards
 * (MobileSkinRestorePalette()). Translucent tokens are blended for real (GfxFillRectRGBA). */

static constexpr uint8_t EXACT_SLOT_FIRST = 214; ///< First palette entry lent to exact colours.
static constexpr uint8_t EXACT_SLOT_COUNT = 12; ///< Entries 214-225.
static struct {
	bool lent[EXACT_SLOT_COUNT] = {}; ///< The entry holds an exact colour now.
	Colour saved[EXACT_SLOT_COUNT] = {}; ///< Its own colour, to give back.
	uint next = 0; ///< The entry to lend next when no lent one has the colour.
} _exact;

/** @return Whether tokens are drawn with exact colours: a 32 bpp screen, and not on the map. */
static bool UseExactColours()
{
	return !_mobile_skin_viewport && BlitterFactory::GetCurrentBlitter()->GetScreenDepth() == 32;
}

/**
 * Lend a palette entry to an exact colour for this window's paint.
 * @param rgb The colour, 0xRRGGBB.
 * @return The palette index now holding it.
 */
static uint8_t ExactSlot(uint32_t rgb)
{
	Colour want(static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb));
	for (uint i = 0; i < EXACT_SLOT_COUNT; i++) {
		const Colour &c = _cur_palette.palette[EXACT_SLOT_FIRST + i];
		if (_exact.lent[i] && c.r == want.r && c.g == want.g && c.b == want.b) return EXACT_SLOT_FIRST + i;
	}
	/* A ring: a colour is used right after it is resolved, so twelve are plenty within one frame or string. */
	uint i = _exact.next;
	_exact.next = (_exact.next + 1) % EXACT_SLOT_COUNT;
	if (!_exact.lent[i]) {
		_exact.saved[i] = _cur_palette.palette[EXACT_SLOT_FIRST + i];
		_exact.lent[i] = true;
	}
	_cur_palette.palette[EXACT_SLOT_FIRST + i] = want;
	BlitterFactory::GetCurrentBlitter()->SetPaletteEntry(EXACT_SLOT_FIRST + i, want);
	return EXACT_SLOT_FIRST + i;
}

/** Frame-time statistics of the Frosted Glass panels, for the prototype's number (console `mobile_frosted_stats`). */
static struct {
	std::chrono::steady_clock::duration blur_time{}; ///< Time spent blurring.
	std::chrono::steady_clock::duration copy_time{}; ///< Time spent copying cached panels.
	uint64_t blurs = 0; ///< Panels (or parts) blurred.
	uint64_t copies = 0; ///< Panels (or parts) drawn from the cache.
	uint64_t pixels = 0; ///< Pixels blurred.
	std::chrono::steady_clock::duration worst{}; ///< The slowest single blur.
	uint64_t new_panel = 0; ///< Whole-panel blurs of a panel not in the cache.
	uint64_t map_moved = 0; ///< Whole-panel blurs because the map scrolled or zoomed.
	uint64_t refresh = 0; ///< Whole-panel blurs for the timed refresh.
	uint64_t parts = 0; ///< Blurs of a part, with nothing cached.
	uint64_t tint_only = 0; ///< Panels drawn with the plain tint while the map moved.
	uint64_t fast_blurs = 0; ///< Panels drawn with the fast blur while the map moved.
	uint64_t shifted = 0; ///< Panels drawn from the last blur, shifted with the map, while it moved.
	std::chrono::steady_clock::duration shift_time{}; ///< Time spent on the shifted panels.
	std::chrono::steady_clock::duration fast_time{}; ///< Time spent on the fast blurs.
} _frosted;

/** A blurred and tinted panel, reused while the map under it hasn't scrolled or zoomed (round 9 design, 4.3 e). */
struct FrostedCache {
	Rect screen; ///< The panel, in screen coordinates.
	int vp_left; ///< The main viewport's position and zoom when it was made.
	int vp_top;
	ZoomLevel zoom;
	std::chrono::steady_clock::time_point made; ///< When.
	std::vector<uint32_t> pixels; ///< The result, screen.Width() per row.
	bool stale_used = false; ///< Drawn from while older than the refresh time: refresh it.
};
static std::vector<FrostedCache> _frosted_cache;
static constexpr auto FROSTED_REFRESH = std::chrono::milliseconds(100); ///< While the map only animates, refresh this often.

/** @return The main viewport's position and zoom, which the cache depends on. */
static std::tuple<int, int, ZoomLevel> GetMainViewportState()
{
	const Window *w = GetMainWindow();
	if (w == nullptr || w->viewport == nullptr) return {0, 0, ZoomLevel::Normal};
	return {w->viewport->virtual_left, w->viewport->virtual_top, w->viewport->zoom};
}

/** While the map scrolls or zooms the panels get the fast blur; the full one once it has been still this long (round 10 design, 9.1). */
static constexpr auto FROSTED_SETTLE = std::chrono::milliseconds(150);
static std::tuple<int, int, ZoomLevel> _frosted_last_view{}; ///< The main viewport when a panel was last drawn.
static std::chrono::steady_clock::time_point _frosted_last_move{}; ///< When the map last scrolled or zoomed.
static bool _frosted_settle_pending = false; ///< Panels were drawn without blur while the map moved.
static int _frosted_fast_trial = 0; ///< Fast blurs timed so far (the first ten are).
static std::chrono::steady_clock::duration _frosted_fast_trial_time{}; ///< Their total time.
static bool _frosted_fast_too_slow = false; ///< The fast blur was too slow on this device: the plain tint while the map moves.

/** Refresh cached panels that were drawn stale: blurred content hides a short lag (round 9 design, 4.3 e). */
static const IntervalTimer<TimerWindow> _frosted_refresh = {FROSTED_REFRESH, [](auto) {
	/* The map stopped moving: blur the panels again. */
	if (_frosted_settle_pending && std::chrono::steady_clock::now() - _frosted_last_move >= FROSTED_SETTLE) {
		_frosted_settle_pending = false;
		MarkWholeScreenDirty();
	}
	for (FrostedCache &c : _frosted_cache) {
		if (!c.stale_used) continue;
		c.stale_used = false;
		c.made = {}; // Expired: the next paint blurs again.
		AddDirtyBlock(c.screen.left, c.screen.top, c.screen.right + 1, c.screen.bottom + 1);
	}
}};

/**
 * Draw a Frosted Glass panel: the map under it blurred and tinted, from the cache when it's still good. The pixels
 * outside its rounded corners keep the map as it is.
 * @param r The panel, in the current DrawPixelInfo's coordinates.
 * @param radius Its corner radius.
 * @param tint Its tint, with the alpha.
 * @return \\c false when the screen can't do it (not 32 bpp): draw the usual fill.
 */
static bool DrawFrostedPanel(const Rect &r, int radius, Colour tint, uint8_t corners = CORNERS_ALL)
{
	const DrawPixelInfo *dpi = _cur_dpi;
	if (dpi == nullptr || dpi->zoom != ZoomLevel::Min || !UseExactColours()) return false;
	Blitter *blitter = BlitterFactory::GetCurrentBlitter();
	Rect clip{std::max(r.left, dpi->left), std::max(r.top, dpi->top), std::min(r.right, dpi->left + dpi->width - 1), std::min(r.bottom, dpi->top + dpi->height - 1)};
	if (clip.left > clip.right || clip.top > clip.bottom) return true;
	int cw = clip.Width();
	int ch = clip.Height();
	Colour *video = (Colour *)blitter->MoveTo(dpi->dst_ptr, clip.left - dpi->left, clip.top - dpi->top);

	/* The map outside the rounded corners: keep it as it is. */
	std::vector<std::pair<Point, uint32_t>> kept;
	for (int y = 0; y < radius; y++) {
		double dy = radius - y - 0.5;
		int inset = static_cast<int>(std::ceil(radius - std::sqrt(std::max(0.0, static_cast<double>(radius) * radius - dy * dy))));
		for (int side = 0; side < 2; side++) {
			int row = side == 0 ? r.top + y : r.bottom - y;
			if (row < clip.top || row > clip.bottom) continue;
			for (int i = 0; i < inset; i++) {
				for (int c = 0; c < 2; c++) {
					if (!(corners & (side == 0 ? (c == 0 ? CORNER_TL : CORNER_TR) : (c == 0 ? CORNER_BL : CORNER_BR)))) continue;
					int col = c == 0 ? r.left + i : r.right - i;
					if (col < clip.left || col > clip.right) continue;
					kept.push_back({{col - clip.left, row - clip.top}, video[static_cast<size_t>(row - clip.top) * _screen.pitch + (col - clip.left)].data});
				}
			}
		}
	}

	/* Screen position: where the paint's DrawPixelInfo writes in the screen buffer is (dpi->left, dpi->top). */
	ptrdiff_t offset = static_cast<const uint32_t *>(dpi->dst_ptr) - static_cast<const uint32_t *>(_screen.dst_ptr);
	int sx = static_cast<int>(offset % _screen.pitch) - dpi->left;
	int sy = static_cast<int>(offset / _screen.pitch) - dpi->top;
	Rect screen{r.left + sx, r.top + sy, r.right + sx, r.bottom + sy};
	auto [vp_left, vp_top, zoom] = GetMainViewportState();
	auto now = std::chrono::steady_clock::now();
	/* Panning or zooming: the full blur of every panel every frame cost about 3.7 ms a frame on the phone (round 9 log,
	 * part T). The fast blur (8x, one pass) until the map has been still for a moment, without caching it (round 10
	 * design, 9.1). */
	if (std::make_tuple(vp_left, vp_top, zoom) != _frosted_last_view) {
		_frosted_last_view = {vp_left, vp_top, zoom};
		_frosted_last_move = now;
	}
	if (now - _frosted_last_move < FROSTED_SETTLE) {
		_frosted_settle_pending = true;
		/* Panning: the last full blur, shifted with the map; only the strip it uncovers gets the plain tint. One copy
		 * or blend per pixel, as cheap as the tint, and the panel stays blurred while it moves (round 11 design, 2).
		 * Only where the fast blur is too slow: on the phone (40bpp-anim) the fast blur took 0.2 ms a panel and the
		 * shift 0.87 ms, since that blitter also clears the palette indices of every pixel written. */
		auto cached = !_frosted_fast_too_slow ? _frosted_cache.end() : std::ranges::find_if(_frosted_cache, [&screen](const FrostedCache &c) { return c.screen.left == screen.left && c.screen.top == screen.top && c.screen.right == screen.right && c.screen.bottom == screen.bottom; });
		int pw = r.Width(), ph = r.Height();
		if (cached != _frosted_cache.end() && cached->zoom == zoom && cached->pixels.size() == static_cast<size_t>(pw) * ph) {
			int dx = UnScaleByZoom(vp_left - cached->vp_left, zoom);
			int dy = UnScaleByZoom(vp_top - cached->vp_top, zoom);
			if (std::abs(dx) < pw && std::abs(dy) < ph) {
				auto shift_start = std::chrono::steady_clock::now();
				/* Through the blitter, so the animated blitters forget the palette colours that were there. */
				auto blend = [&](Colour *from, int width) {
					if (width > 0) blitter->DrawRectRGBA(from, width, 1, tint);
				};
				/* The columns of the painted part that the shifted cache covers; the rest is the uncovered strip. */
				int base = clip.left - r.left + dx;
				int x_lo = Clamp(-base, 0, cw);
				int x_hi = Clamp(pw - base, x_lo, cw);
				for (int y = 0; y < ch; y++) {
					int qy = clip.top - r.top + y + dy;
					Colour *dst = video + static_cast<size_t>(y) * _screen.pitch;
					if (qy < 0 || qy >= ph) {
						blend(dst, cw);
						continue;
					}
					blend(dst, x_lo);
					if (x_hi > x_lo) blitter->WriteRGBA(dst + x_lo, cached->pixels.data() + static_cast<size_t>(qy) * pw + base + x_lo, x_hi - x_lo, 1, pw);
					blend(dst + x_hi, cw - x_hi);
				}
				for (const auto &[pt, data] : kept) blitter->WriteRGBA(blitter->MoveTo(video, pt.x, pt.y), &data, 1, 1, 1);
				_frosted.shift_time += std::chrono::steady_clock::now() - shift_start;
				_frosted.shifted++;
				return true;
			}
		}
		/* The design's rule: if the fast blur costs more than about 1.5 ms a frame, keep the plain tint. The first ten
		 * fast blurs are timed; above 0.75 ms a panel (two panels a frame), the plain tint for the rest of the session. */
		if (_frosted_fast_too_slow) {
			_frosted.tint_only++;
			return false;
		}
		auto fast_start = std::chrono::steady_clock::now();
		blitter->BlurRect(video, cw, ch, tint, nullptr, true);
		auto fast_time = std::chrono::steady_clock::now() - fast_start;
		_frosted.fast_time += fast_time;
		_frosted.fast_blurs++;
		if (_frosted_fast_trial < 10) {
			_frosted_fast_trial_time += fast_time;
			if (++_frosted_fast_trial == 10 && _frosted_fast_trial_time / 10 > std::chrono::microseconds(750)) _frosted_fast_too_slow = true;
		}
		for (const auto &[pt, data] : kept) blitter->WriteRGBA(blitter->MoveTo(video, pt.x, pt.y), &data, 1, 1, 1);
		return true;
	}
	auto it = std::ranges::find_if(_frosted_cache, [&screen](const FrostedCache &c) { return c.screen.left == screen.left && c.screen.top == screen.top && c.screen.right == screen.right && c.screen.bottom == screen.bottom; });
	bool same_map = it != _frosted_cache.end() && it->vp_left == vp_left && it->vp_top == vp_top && it->zoom == zoom;
	bool fresh = same_map && it->made != std::chrono::steady_clock::time_point{};
	bool whole = clip.left == r.left && clip.top == r.top && clip.right == r.right && clip.bottom == r.bottom;
	/* A part of a panel copies the cache even when it's due for a refresh: only a whole-panel paint blurs (the
	 * refresh timer asks for one), else every small dirty block would blur again (seen on the phone, 6 Dec). */
	bool use_cache = same_map && (fresh || !whole);

	auto start = std::chrono::steady_clock::now();
	if (use_cache) {
		/* From the cache: the part being painted. */
		blitter->WriteRGBA(video, it->pixels.data() + static_cast<size_t>(clip.top - r.top) * r.Width() + (clip.left - r.left), cw, ch, r.Width());
		if (now - it->made > FROSTED_REFRESH) it->stale_used = true;
		_frosted.copy_time += std::chrono::steady_clock::now() - start;
		_frosted.copies++;
	} else if (whole) {
		/* The whole panel is being painted: blur it and remember the result. */
		if (it == _frosted_cache.end()) {
			_frosted.new_panel++;
		} else if (!same_map) {
			_frosted.map_moved++;
		} else {
			_frosted.refresh++;
		}
		if (it == _frosted_cache.end()) {
			if (_frosted_cache.size() >= 16) _frosted_cache.erase(_frosted_cache.begin());
			it = _frosted_cache.insert(_frosted_cache.end(), FrostedCache{});
		}
		it->screen = screen;
		it->vp_left = vp_left;
		it->vp_top = vp_top;
		it->zoom = zoom;
		it->made = now;
		it->stale_used = false;
		it->pixels.resize(static_cast<size_t>(cw) * ch);
		blitter->BlurRect(video, cw, ch, tint, it->pixels.data());
		auto time = std::chrono::steady_clock::now() - start;
		_frosted.blur_time += time;
		_frosted.worst = std::max(_frosted.worst, time);
		_frosted.blurs++;
		_frosted.pixels += static_cast<uint64_t>(cw) * ch;
	} else {
		/* A part, with nothing usable cached (the map just settled, the screen repaints in pieces): the plain tint
		 * for now, and one whole-panel paint next that blurs. Blurring each piece cost about 65 ms a second on the
		 * phone (round 9 log, part T). */
		_frosted.parts++;
		AddDirtyBlock(screen.left, screen.top, screen.right + 1, screen.bottom + 1);
		return false;
	}

	for (const auto &[pt, data] : kept) {
		blitter->WriteRGBA(blitter->MoveTo(video, pt.x, pt.y), &data, 1, 1, 1);
	}
	return true;
}

/** Print the Frosted Glass statistics since the last call, and reset them. */
void MobileSkinPrintFrostedStats()
{
	using ms = std::chrono::duration<double, std::milli>;
	if (_frosted.blurs + _frosted.copies + _frosted.tint_only + _frosted.fast_blurs + _frosted.shifted == 0) {
		IConsolePrint(CC_INFO, "Frosted Glass: nothing drawn yet (it runs in the Glass skin on a 32 bpp screen).");
		return;
	}
	if (_frosted.blurs > 0) IConsolePrint(CC_INFO, "Frosted Glass: {} blurs, {:.3f} ms average, {:.3f} ms worst, {:.0f} kpixels average", _frosted.blurs, ms(_frosted.blur_time).count() / _frosted.blurs, ms(_frosted.worst).count(), _frosted.pixels / 1000.0 / _frosted.blurs);
	if (_frosted.copies > 0) IConsolePrint(CC_INFO, "Frosted Glass: {} drawn from the cache, {:.3f} ms average", _frosted.copies, ms(_frosted.copy_time).count() / _frosted.copies);
	if (_frosted.shifted > 0) IConsolePrint(CC_INFO, "Frosted Glass: {} panels shifted with the map while it moved, {:.3f} ms average", _frosted.shifted, ms(_frosted.shift_time).count() / _frosted.shifted);
	if (_frosted.fast_blurs > 0) IConsolePrint(CC_INFO, "Frosted Glass: {} fast blurs while the map moved, {:.3f} ms average", _frosted.fast_blurs, ms(_frosted.fast_time).count() / _frosted.fast_blurs);
	if (_frosted_fast_trial >= 10) IConsolePrint(CC_INFO, "Frosted Glass: while the map moves: {} (the first ten fast blurs took {:.3f} ms on average; the limit is 0.75 ms)", _frosted_fast_too_slow ? "the plain tint" : "the fast blur", ms(_frosted_fast_trial_time).count() / 10);
	IConsolePrint(CC_INFO, "Frosted Glass: blurs for a new panel {}, the map moved {}, refresh {}, parts {}; {} panels cached; {} drawn with the plain tint while the map moved", _frosted.new_panel, _frosted.map_moved, _frosted.refresh, _frosted.parts, _frosted_cache.size(), _frosted.tint_only);
	_frosted = {};
}

/** Give the lent palette entries their own colours back (after a window's paint). */
void MobileSkinRestorePalette()
{
	for (uint i = 0; i < EXACT_SLOT_COUNT; i++) {
		if (!_exact.lent[i]) continue;
		_cur_palette.palette[EXACT_SLOT_FIRST + i] = _exact.saved[i];
		BlitterFactory::GetCurrentBlitter()->SetPaletteEntry(EXACT_SLOT_FIRST + i, _exact.saved[i]);
		_exact.lent[i] = false;
	}
}

static uint8_t TokenIndex(const MobileSkinColour &c, const MobileSkinColour *text)
{
	if (UseExactColours()) return ExactSlot(c.rgb);
	/* Every frame drawn asks: remember the answers (a skin has a few dozen colours). */
	static std::unordered_map<uint64_t, uint8_t> cache;
	uint64_t key = c.rgb | (text != nullptr ? (static_cast<uint64_t>(text->rgb) | 1ULL << 24) << 24 : 0);
	auto it = cache.find(key);
	if (it != cache.end()) return it->second;

	/* Close enough: about 10 per channel. */
	static constexpr uint CLOSE = 9 * 10 * 10;
	static constexpr double MIN_CONTRAST = 4.5;
	const Colour *text_colour = text != nullptr ? &_cur_palette.palette[TokenIndex(*text)] : nullptr;
	auto chroma = [](int r, int g, int b) { return std::max({r, g, b}) - std::min({r, g, b}); };
	int token_chroma = chroma((c.rgb >> 16) & 0xFF, (c.rgb >> 8) & 0xFF, c.rgb & 0xFF);

	/* The UI's part of the palette: as FindNearestColourIndex(), without the company colour remaps. */
	auto search = [&](bool need_contrast, bool desaturated) {
		int best = -1;
		uint best_distance = UINT32_MAX;
		for (uint i = 1; i < 215; i++) {
			if (i >= 198 && i < 206) continue;
			const Colour &p = _cur_palette.palette[i];
			if (need_contrast && text_colour != nullptr && ContrastRatio(p, *text_colour) < MIN_CONTRAST) continue;
			if (desaturated && chroma(p.r, p.g, p.b) > token_chroma) continue;
			if (uint d = TokenDistance(p, c.rgb); d < best_distance) {
				best = i;
				best_distance = d;
			}
		}
		return std::make_pair(best, best_distance);
	};

	auto [index, distance] = search(true, false);
	if (index < 0) std::tie(index, distance) = search(false, false); // No entry keeps the contrast: the nearest.
	/* Only for near-neutral tokens (panels, slates): a colourful token keeps its hue rather than turning grey. */
	if (distance > CLOSE && token_chroma < 64) {
		auto [calmer, calmer_distance] = search(true, true);
		if (calmer >= 0) index = calmer;
	}
	cache[key] = static_cast<uint8_t>(index);
	return static_cast<uint8_t>(index);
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
	/* Colour is kept only where it means something (round 6 design, 2.5): red for negative money and warnings, in
	 * the skin's own red. Decorative colours of the desktop (gold, orange, yellow, cream, white captions) follow the
	 * surface's text token; grey is secondary or disabled. Money and company colours come as palette colours, which
	 * don't pass through here. */
	switch (colour) {
		case TextColour::Red:
			palette_index = TokenIndex(s == MobileSkinSurface::Stop || s == MobileSkinSurface::Select ? GetSurfaceText(t, s) : t.text_negative);
			break;
		case TextColour::Grey:
			palette_index = TokenIndex(s == MobileSkinSurface::Button ? t.button_text_disabled : t.text_secondary);
			break;
		default:
			palette_index = TokenIndex(GetSurfaceText(t, s));
			break;
	}
}

/** @return Whether the mobile layout draws with a skin other than Classic (skins never apply to the desktop layout). */
bool IsMobileSkinned()
{
	return IsMobileMenus() && GetMobileSkin().id != MobileSkinId::Classic;
}

/**
 * How a token with an alpha is drawn: UI drawing is palette based, so a real blend isn't available. A dark token
 * (Glass panels, wells) darkens what is below by repeating the game's transparency darkening (60 % brightness per
 * pass); a light one (Glass buttons and edges, white at 8-18 %) is mixed into the panel colour and drawn solid.
 * @param c The token.
 * @param under The colour it lies on, for light tokens.
 * @param[out] passes Darkening passes for a dark token; 0 for a solid colour.
 * @return The solid colour (when \a passes is 0).
 */
static PixelColour ResolveToken(const MobileSkinColour &c, const MobileSkinColour &under, int &passes, const MobileSkinColour *text = nullptr)
{
	passes = 0;
	if (c.alpha == 255) return PixelColour{TokenIndex(c, text)};
	if (UseExactColours()) {
		/* A real blend: the alpha travels as negative passes (see FillToken()). */
		passes = -static_cast<int>(c.alpha);
		return PixelColour{ExactSlot(c.rgb)};
	}
	auto channel = [](uint32_t rgb, int shift) { return static_cast<int>((rgb >> shift) & 0xFF); };
	int luma = (channel(c.rgb, 16) * 3 + channel(c.rgb, 8) * 6 + channel(c.rgb, 0)) / 10;
	if (luma < 128) {
		/* Brightness left after the overlay: 1 - alpha; each pass leaves 154/256 of it. */
		double left = 1.0 - c.alpha / 255.0;
		passes = std::clamp(static_cast<int>(std::lround(std::log(std::max(left, 0.01)) / std::log(154.0 / 256.0))), 1, 6);
		return PixelColour{0};
	}
	uint32_t mixed = 0;
	for (int shift : {16, 8, 0}) {
		int v = (channel(c.rgb, shift) * c.alpha + channel(under.rgb, shift) * (255 - c.alpha)) / 255;
		mixed |= static_cast<uint32_t>(v) << shift;
	}
	return PixelColour{TokenIndex({mixed, 255}, text)};
}

/**
 * Fill a rectangle: a solid colour, or darkening passes for a translucent token.
 * @param r The rectangle.
 * @param colour The solid colour.
 * @param passes Darkening passes instead (0 for solid).
 */
static void FillToken(const Rect &r, PixelColour colour, int passes)
{
	if (passes == 0) {
		GfxFillRect(r, colour);
		return;
	}
	if (passes < 0) {
		/* An exact colour with its alpha (ResolveToken() in 32 bpp). */
		Colour c = _cur_palette.palette[colour.p];
		c.a = static_cast<uint8_t>(-passes);
		GfxFillRectRGBA(r, c);
		return;
	}
	for (int i = 0; i < passes; i++) GfxFillRect(r, PALETTE_TO_TRANSPARENT, FillRectMode::Recolour);
}

/**
 * Fill a rectangle with rounded corners: each of the first and last \a radius rows is inset by the circle.
 * @param r The rectangle.
 * @param radius The corner radius in pixels.
 * @param colour The colour.
 */
static void FillRoundedRect(const Rect &r, int radius, PixelColour colour, int passes = 0, uint8_t corners = CORNERS_ALL)
{
	if (radius <= 0 || corners == 0) {
		FillToken(r, colour, passes);
		return;
	}
	/* Exact colours: the edge pixel of each corner row is blended by how much of it the circle covers (round 9
	 * design, 1 b). The darkening passes of a palette screen can't be blended. */
	bool aa = UseExactColours() && passes <= 0;
	Colour edge = _cur_palette.palette[colour.p];
	uint8_t alpha = passes < 0 ? static_cast<uint8_t>(-passes) : 255;
	for (int y = 0; y < radius; y++) {
		/* Where this row's middle crosses the circle, measured from the rectangle's side. */
		double dy = radius - y - 0.5;
		double x = radius - std::sqrt(std::max(0.0, static_cast<double>(radius) * radius - dy * dy));
		int inset = aa ? static_cast<int>(std::ceil(x)) : static_cast<int>(std::lround(x));
		for (int side = 0; side < 2; side++) {
			int row = side == 0 ? r.top + y : r.bottom - y;
			bool round_left = corners & (side == 0 ? CORNER_TL : CORNER_BL);
			bool round_right = corners & (side == 0 ? CORNER_TR : CORNER_BR);
			int l = round_left ? inset : 0;
			int rr = round_right ? inset : 0;
			FillToken({r.left + l, row, r.right - rr, row}, colour, passes);
			if (aa) {
				Colour c = edge;
				c.a = static_cast<uint8_t>(alpha * (inset - x));
				if (round_left && inset > 0) GfxFillRectRGBA({r.left + inset - 1, row, r.left + inset - 1, row}, c);
				if (round_right && inset > 0) GfxFillRectRGBA({r.right - inset + 1, row, r.right - inset + 1, row}, c);
			}
			if (r.bottom - y == r.top + y) break;
		}
	}
	if (r.top + radius <= r.bottom - radius) FillToken({r.left, r.top + radius, r.right, r.bottom - radius}, colour, passes);
}

/**
 * Draw only the outline of a rounded rectangle (for translucent panels, where filling the edge colour first would
 * cover the map).
 * @param r The rectangle.
 * @param radius The corner radius in pixels.
 * @param colour The colour.
 * @param px Line width.
 */
static void DrawRoundedOutline(const Rect &r, int radius, PixelColour colour, int px, int passes = 0)
{
	FillToken({r.left + radius, r.top, r.right - radius, r.top + px - 1}, colour, passes);
	FillToken({r.left + radius, r.bottom - px + 1, r.right - radius, r.bottom}, colour, passes);
	FillToken({r.left, r.top + radius, r.left + px - 1, r.bottom - radius}, colour, passes);
	FillToken({r.right - px + 1, r.top + radius, r.right, r.bottom - radius}, colour, passes);
	/* The corners, as the edge pixels of the rounded fill. */
	int prev = radius;
	for (int y = 0; y < radius; y++) {
		double dy = radius - y - 0.5;
		int inset = radius - static_cast<int>(std::lround(std::sqrt(std::max(0.0, static_cast<double>(radius) * radius - dy * dy))));
		int from = std::min(inset, prev);
		int to = std::max(inset, prev) + px - 1;
		if (y == 0) from = inset, to = radius;
		FillToken({r.left + from, r.top + y, r.left + to, r.top + y}, colour, passes);
		FillToken({r.right - to, r.top + y, r.right - from, r.top + y}, colour, passes);
		FillToken({r.left + from, r.bottom - y, r.left + to, r.bottom - y}, colour, passes);
		FillToken({r.right - to, r.bottom - y, r.right - from, r.bottom - y}, colour, passes);
		prev = inset;
	}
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
/** The window being painted, in its own coordinates, and whether its one surface is drawn yet (round 10, 1). */
static Rect _paint_window{};
static bool _paint_surface_drawn = false;
static bool _paint_popup = false; ///< The window being painted is a popup (a list, a menu): its own rounded corners, even over a sheet.
static bool _paint_opaque = false; ///< The window being painted is a popup or a full-screen page: never see-through (round 11 design, 3.2).
static DrawPixelInfo *_paint_dpi = nullptr; ///< The clip of the window paint: the surface is drawn in it, not in a widget's own clip.

/**
 * Where the paint's coordinates are on the screen: add it to a window-relative point.
 * @return The offset.
 */
static Point GetPaintScreenOffset()
{
	const DrawPixelInfo *dpi = _cur_dpi;
	ptrdiff_t offset = static_cast<const uint32_t *>(dpi->dst_ptr) - static_cast<const uint32_t *>(_screen.dst_ptr);
	if (BlitterFactory::GetCurrentBlitter()->GetScreenDepth() != 32) {
		offset = static_cast<const uint8_t *>(dpi->dst_ptr) - static_cast<const uint8_t *>(_screen.dst_ptr);
	}
	return {static_cast<int>(offset % _screen.pitch) - dpi->left, static_cast<int>(offset / _screen.pitch) - dpi->top};
}

/**
 * Draw a window's one surface (round 10 design, 1): one fill (Glass: blur and tint), one radius, no border line, a
 * 1 px highlight along the top. A window in the sheet slot rounds only the corners that are the slot's corners, so
 * the windows of a sheet (tabs, content, filler) read as one sheet.
 * @param r The window's outer container.
 * @param s Its surface.
 */
static void DrawWindowSurface(const Rect &r, MobileSkinSurface s)
{
	const MobileSkinDesc &skin = GetMobileSkin();
	const MobileSkinTokens &t = skin.colours;
	int radius = std::min({ScaleGUITrad(16), r.Width() / 2, r.Height() / 2});
	if (_mobile_skin_capsule) radius = std::min(r.Width(), r.Height()) / 2;
	uint8_t corners = CORNERS_ALL;
	Point o = GetPaintScreenOffset();
	Rect screen = r.Translate(o.x, o.y);
	/* A sheet's window rounds only the slot's corners; a popup over a sheet (a list, the Borrow amounts) keeps its own. */
	if (Rect slot; !_paint_popup && GetMobileSheetRect(slot) && slot.Contains({screen.left, screen.top}) && slot.Contains({screen.right, screen.bottom})) {
		corners = 0;
		if (screen.top == slot.top && screen.left == slot.left) corners |= CORNER_TL;
		if (screen.top == slot.top && screen.right == slot.right) corners |= CORNER_TR;
		if (screen.bottom == slot.bottom && screen.left == slot.left) corners |= CORNER_BL;
		if (screen.bottom == slot.bottom && screen.right == slot.right) corners |= CORNER_BR;
	}

	int passes;
	const MobileSkinColour *surface = &GetSurfaceBackground(t, s == MobileSkinSurface::Title ? MobileSkinSurface::Panel : s);
	/* Glass: popups, menus and full-screen pages take Night's surface, #141A21 at 96 %: text over a moving map, or over
	 * other controls showing through, is hard to read (round 11 design, 3.2). */
	static const MobileSkinColour opaque_glass = Rgb(0x141A21, 96);
	if (skin.id == MobileSkinId::Glass && _paint_opaque && surface == &t.panel_bg) surface = &opaque_glass;
	const MobileSkinColour &token = *surface;
	PixelColour bg = ResolveToken(token, t.panel_bg, passes);
	bool frosted = false;
	if (skin.id == MobileSkinId::Glass && passes < 0 && surface != &opaque_glass) {
		frosted = DrawFrostedPanel(r, radius, Colour(static_cast<uint8_t>(token.rgb >> 16), static_cast<uint8_t>(token.rgb >> 8), static_cast<uint8_t>(token.rgb), token.alpha), corners);
	}
	if (!frosted) FillRoundedRect(r, radius, bg, passes, corners);
	/* Translucent panels inside it darken only once. */
	if (passes != 0 && _cur_dpi != nullptr) _mobile_skin_darkened.push_back({r.left + _cur_dpi->left, r.top + _cur_dpi->top, r.right + _cur_dpi->left, r.bottom + _cur_dpi->top});

	/* The top highlight: white at 14 %, between the rounded corners. */
	if ((corners & (CORNER_TL | CORNER_TR)) != 0 || screen.top <= 0) {
		int l = (corners & CORNER_TL) ? radius : 0;
		int rr = (corners & CORNER_TR) ? radius : 0;
		if (UseExactColours()) GfxFillRectRGBA({r.left + l, r.top, r.right - rr, r.top}, Colour(0xFF, 0xFF, 0xFF, 36));
	}
}

bool MobileSkinDrawFrame(int left, int top, int right, int bottom, Colours colour, FrameFlags flags)
{
	if (!IsMobileSkinned() || _mobile_skin_viewport) return false;
	/* Transparent frames (the classic darkening recolour) stay as they are. */
	if (flags.Test(FrameFlag::Transparent)) return false;

	const MobileSkinDesc &skin = GetMobileSkin();
	const MobileSkinTokens &t = skin.colours;
	MobileSkinSurface s = GetFrameSurface(colour, flags);
	/* The floating hub rail and dock (round 8 design, 4.1): the dock's own background is the frame at the window's
	 * origin; its hub buttons are panels inside it, the active one lowered. */
	bool ghost = _mobile_skin_ghost_buttons && (left != 0 || top != 0);
	if ((ghost || _mobile_skin_lowered_select) && (left != 0 || top != 0) && s == MobileSkinSurface::Inset) s = MobileSkinSurface::Select;
	/* Text drawn inside this frame afterwards takes its colours. */
	_mobile_skin_surface = s;
	if (_cur_dpi != nullptr) _mobile_skin_frame = {left + _cur_dpi->left, top + _cur_dpi->top, right + _cur_dpi->left, bottom + _cur_dpi->top};

	Rect r{left, top, right, bottom};
	/* The TrueType skins: one window, one surface (round 10 design, 1). The container at the window's origin is the
	 * surface; the containers inside it (title row, tab strip, list well, status line, footer) draw nothing. A
	 * container that is a control in disguise (the active hub, Build) keeps its fill. */
	/* A window whose first widget is a button (Settings' ‹ comes before its title panel): the surface first, or the
	 * first container would paint it over the button. A window that is one button (the minimap) has no surface. */
	if (!_mobile_skin_container && !_paint_surface_drawn && skin.frame == MobileFrameStyle::FlatBorder && skin.radius > 0 && !flags.Test(FrameFlag::BorderOnly)
			&& (r.Width() < _paint_window.Width() || r.Height() < _paint_window.Height())) {
		_paint_surface_drawn = true;
		/* In the window's clip: a button may draw in a clip of its own (Settings' ‹ does). */
		AutoRestoreBackup dpi(_cur_dpi, _paint_dpi != nullptr ? _paint_dpi : _cur_dpi);
		DrawWindowSurface(_paint_window, MobileSkinSurface::Panel);
	}
	if (_mobile_skin_container && skin.frame == MobileFrameStyle::FlatBorder && skin.radius > 0 && !flags.Test(FrameFlag::BorderOnly)) {
		bool plain = s == MobileSkinSurface::Panel || s == MobileSkinSurface::Title || s == MobileSkinSurface::Inset;
		/* The first container of the paint draws the surface of the whole window: a window can be a stack of
		 * containers with no one behind them all (a search row, a list, a footer). */
		if (!_paint_surface_drawn) {
			_paint_surface_drawn = true;
			{
				AutoRestoreBackup dpi(_cur_dpi, _paint_dpi != nullptr ? _paint_dpi : _cur_dpi);
				DrawWindowSurface(_paint_window, MobileSkinSurface::Panel);
			}
			if (plain || (left == 0 && top == 0)) return true;
		} else if (plain || (left == 0 && top == 0)) {
			return true;
		}
	}
	/* A fully transparent surface (Glass titles) shows the panel it is on: draw nothing. */
	if (GetSurfaceBackground(t, s).alpha == 0) return true;
	/* The floating hub rail and dock: plain buttons have no fill, only the active hub and Build (round 8 design, 4.1). */
	if (ghost && (s == MobileSkinSurface::Button || s == MobileSkinSurface::Panel)) return true;
	int bg_passes, edge_passes;
	/* Filled surfaces keep their text readable (round 7 design, 2.3). */
	const MobileSkinColour &surface_text = GetSurfaceText(t, s);
	PixelColour bg = ResolveToken(GetSurfaceBackground(t, s), t.panel_bg, bg_passes, &surface_text);
	PixelColour edge = ResolveToken(t.panel_edge, t.panel_bg, edge_passes);
	int px = std::max(1, ScaleGUITrad(1));

	/* Rounded corners: panels and titles take the panel radius, buttons and wells the button radius. */
	bool panel = s == MobileSkinSurface::Panel || s == MobileSkinSurface::Title;
	int radius = std::min({ScaleGUITrad(panel ? skin.radius : skin.button_radius), r.Width() / 2, r.Height() / 2});
	/* Capsules and round buttons: Build, the minimap button, the pill (round 8 design, 4.1). */
	if (_mobile_skin_capsule) radius = std::min(r.Width(), r.Height()) / 2;
	if (_mobile_skin_radius > 0) radius = std::min({ScaleGUITrad(_mobile_skin_radius), r.Width() / 2, r.Height() / 2});
	bool frosted = false; ///< The panel's map is blurred and tinted already: no fill.
	/* A translucent panel inside one already darkened in this window (a title panel in a sheet): darken only once. */
	if (bg_passes != 0 && _cur_dpi != nullptr) {
		Rect screen{left + _cur_dpi->left, top + _cur_dpi->top, right + _cur_dpi->left, bottom + _cur_dpi->top};
		bool inside = std::ranges::any_of(_mobile_skin_darkened, [&screen](const Rect &d) { return d.Contains({screen.left, screen.top}) && d.Contains({screen.right, screen.bottom}); });
		if (inside) {
			/* A control inside a translucent window (Glass): a soft tint, or it reads as bare text (round 10 design, 4:
			 * Exit as a soft chip; Settings' Off and value buttons, which are sunken). Ghost buttons returned above
			 * already; sunken containers (wells) stay part of the one surface. */
			bool control = s == MobileSkinSurface::Button || (s == MobileSkinSurface::Inset && !_mobile_skin_container);
			if (control && skin.borderless_buttons) {
				FillRoundedRect(r, radius, bg, bg_passes);
				return true;
			}
			/* Such inner panels are mostly button-like (the dock's hub buttons): no outline where buttons have none. */
			if (skin.frame == MobileFrameStyle::FlatBorder && !skin.borderless_buttons) DrawRoundedOutline(r, radius, edge, px, edge_passes);
			return true;
		}
		_mobile_skin_darkened.push_back(screen);
		/* Frosted Glass (round 9 design, 4.3 d): the map under the outermost panel is blurred and tinted. */
		if (skin.id == MobileSkinId::Glass && bg_passes < 0 && !flags.Test(FrameFlag::BorderOnly)) {
			const MobileSkinColour &bg_token = GetSurfaceBackground(t, s);
			frosted = DrawFrostedPanel(r, radius, Colour(static_cast<uint8_t>(bg_token.rgb >> 16), static_cast<uint8_t>(bg_token.rgb >> 8), static_cast<uint8_t>(bg_token.rgb), bg_token.alpha));
		}
	}
	/* Glass buttons are tints over the panel, without an outline. */
	bool button = s == MobileSkinSurface::Button || s == MobileSkinSurface::Select || s == MobileSkinSurface::Go || s == MobileSkinSurface::Stop;
	bool border = skin.frame == MobileFrameStyle::FlatBorder && !(skin.borderless_buttons && button);
	if (radius > 0) {
		if (border && bg_passes != 0) {
			/* Translucent: darken once, then draw the edge as a line and darken the inside further. */
			if (!flags.Test(FrameFlag::BorderOnly) && !frosted) FillRoundedRect(r.Shrink(px), std::max(0, radius - px), bg, bg_passes);
			DrawRoundedOutline(r, radius, edge, px, edge_passes);
			return true;
		}
		FillRoundedRect(r, radius, border ? edge : bg, border ? edge_passes : bg_passes);
		if (border && !flags.Test(FrameFlag::BorderOnly)) FillRoundedRect(r.Shrink(px), std::max(0, radius - px), bg, bg_passes);
		return true;
	}

	if (!flags.Test(FrameFlag::BorderOnly)) FillToken(r, bg, bg_passes);

	if (skin.frame == MobileFrameStyle::Bevel) {
		/* Classic dark: Classic's bevel in the skin's colours; lowered (wells, the selected tab or tool) swaps them. */
		bool lowered = flags.Test(FrameFlag::Lowered);
		PixelColour light{TokenIndex(t.bevel_light)};
		PixelColour dark{TokenIndex(t.bevel_dark)};
		GfxFillRect(r.WithHeight(px), lowered ? dark : light);
		GfxFillRect(r.WithWidth(px, false), lowered ? dark : light);
		GfxFillRect(r.WithHeight(px, true), lowered ? light : dark);
		GfxFillRect(r.WithWidth(px, true), lowered ? light : dark);
		return true;
	}

	if (!border) return true;
	/* FlatBorder: a border of 1 GUI pixel in the edge token, and Slate's lighter line along the top inside. */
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
 * Hook of the scrollbars. Vertical: a thin overlay thumb in `text.secondary` at 60 % on the list well's `inset.bg`,
 * without arrows (round 8 design, 5). Horizontal: the track in `inset.bg`, the thumb in `button.bg.pressed`
 * (`select.bg` while dragged) and the arrows as text symbols in `button.text` (round 7 design, 2.1).
 * @param r The whole scrollbar.
 * @param vertical Vertical, else horizontal.
 * @param arrow Length of each arrow button along the scrollbar.
 * @param first_clicked The up or left arrow is pressed.
 * @param second_clicked The down or right arrow is pressed.
 * @param thumb_start First pixel of the thumb along the scrollbar.
 * @param thumb_end Last pixel of the thumb.
 * @param dragged The thumb is being dragged.
 * @return \c true when the skin drew it; \c false to draw the classic scrollbar.
 */
/** While a thumb is showing, repaint once it's time to hide it (round 9 design, 8: the thumb fades). */
static bool _thumb_shown = false;
static const IntervalTimer<TimerWindow> _thumb_fade = {std::chrono::milliseconds(250), [](auto) {
	if (!_thumb_shown) return;
	_thumb_shown = false;
	MarkWholeScreenDirty();
}};

bool MobileSkinDrawScrollbar(const Rect &r, bool vertical, int arrow, bool first_clicked, bool second_clicked, int thumb_start, int thumb_end, bool dragged, std::chrono::steady_clock::time_point last_scrolled)
{
	if (!IsMobileSkinned() || _mobile_skin_viewport) return false;
	const MobileSkinDesc &skin = GetMobileSkin();
	const MobileSkinTokens &t = skin.colours;

	int passes;
	PixelColour track = ResolveToken(t.inset_bg, t.panel_bg, passes);
	FillToken(r, track, passes);

	if (vertical && skin.frame != MobileFrameStyle::Bevel) {
		/* The thumb shows while scrolling and for a second after (round 9 design, 8). */
		if (!dragged && std::chrono::steady_clock::now() - last_scrolled > std::chrono::seconds(1)) return true;
		_thumb_shown = true;
		/* Round 8 design, 5: an overlay thumb on the right edge of the list well, no track and no arrows. The thumb
		 * spans the whole height, so map it from the range between the (undrawn) arrows. */
		int range = std::max(1, r.Height() - 2 * arrow);
		int full = r.Height();
		int top = r.top + (thumb_start - r.top - arrow) * full / range;
		int bottom = r.top + (thumb_end - r.top - arrow) * full / range;
		top = Clamp(top, r.top, r.bottom);
		bottom = Clamp(bottom, top, r.bottom);
		int width = ScaleGUITrad(dragged ? 6 : 4);
		int inset = ScaleGUITrad(2);
		Rect thumb{r.right - inset - width + 1, top + inset, r.right - inset, bottom - inset};
		if (thumb.bottom < thumb.top) thumb.bottom = thumb.top;
		MobileSkinColour thumb_token{t.text_secondary.rgb, 153}; // text.secondary at 60 %.
		PixelColour thumb_colour = ResolveToken(thumb_token, t.inset_bg, passes);
		FillRoundedRect(thumb, std::min(ScaleGUITrad(2), width / 2), thumb_colour, passes);
		return true;
	}

	int gap = ScaleGUITrad(2);
	Rect thumb = vertical ? Rect{r.left + gap, thumb_start, r.right - gap, thumb_end} : Rect{thumb_start, r.top + gap, thumb_end, r.bottom - gap};
	int radius = std::min({ScaleGUITrad(skin.button_radius), thumb.Width() / 2, thumb.Height() / 2});
	PixelColour thumb_colour = ResolveToken(dragged ? t.select_bg : t.button_bg_pressed, t.inset_bg, passes);
	FillRoundedRect(thumb, radius, thumb_colour, passes);

	auto draw_arrow = [&](const Rect &a, StringID str, bool clicked) {
		if (clicked) {
			PixelColour pressed = ResolveToken(t.select_bg, t.inset_bg, passes);
			FillRoundedRect(a.Shrink(gap), std::min(radius, a.Shrink(gap).Width() / 2), pressed, passes);
		}
		ExtendedTextColour colour{PixelColour{TokenIndex(clicked ? t.select_text : t.button_text)}};
		DrawString(a.left, a.right, CentreBounds(a.top, a.bottom, GetCharacterHeight(FontSize::Normal)), str, colour, AlignmentH::Centre);
	};
	if (vertical) {
		draw_arrow(r.WithHeight(arrow, false), STR_MOBILE_ARROW_UP, first_clicked);
		draw_arrow(r.WithHeight(arrow, true), STR_MOBILE_ARROW_DOWN, second_clicked);
	} else {
		draw_arrow(r.WithWidth(arrow, false), STR_JUST_LEFT_ARROW, first_clicked);
		draw_arrow(r.WithWidth(arrow, true), STR_JUST_RIGHT_ARROW, second_clicked);
	}
	return true;
}

/**
 * Hook of the edit box's clear button: a skinned button with a ⌫ in `button.text` (round 7 design, 2.1). The ⌫ is
 * drawn here: none of the bundled fonts has it, and the classic sprite is black.
 * @param r The button.
 * @param empty The edit box is empty: the button is disabled.
 * @param lowered The button is pressed.
 * @return \c true when the skin drew it; \c false to draw the classic button.
 */
bool MobileSkinDrawClearButton(const Rect &r, bool empty, bool lowered)
{
	if (!IsMobileSkinned() || _mobile_skin_viewport) return false;
	const MobileSkinTokens &t = GetMobileSkin().colours;
	DrawFrameRect(r, Colours::Grey, lowered ? FrameFlag::Lowered : FrameFlags{});

	/* A tag pointing left (a triangle and a body), with an X cut out of the body. */
	int h = std::max(6, std::min(r.Height(), r.Width()) * 2 / 5) & ~1;
	int tip = h / 2;
	int w = tip + h * 9 / 10;
	int left = CentreBounds(r.left, r.right + 1, w);
	int top = CentreBounds(r.top, r.bottom + 1, h);
	PixelColour ink{TokenIndex(empty ? t.button_text_disabled : t.button_text)};
	for (int y = 0; y < h; y++) {
		int d = std::abs(2 * y + 1 - h) / 2; // Rows from the middle.
		GfxFillRect(left + d, top + y, left + w - 1, top + y, ink);
	}
	int passes;
	PixelColour hole = ResolveToken(lowered ? t.button_bg_pressed : t.button_bg, t.panel_bg, passes);
	if (passes != 0) hole = PixelColour{TokenIndex(t.panel_bg)};
	int size = h / 2;
	int px = std::max(1, ScaleGUITrad(1));
	int x0 = left + tip + (w - tip - size) / 2;
	int y0 = top + (h - size) / 2;
	for (int i = 0; i < size; i++) {
		GfxFillRect(x0 + i, y0 + i, x0 + i + px - 1, y0 + i + px - 1, hole);
		GfxFillRect(x0 + size - 1 - i, y0 + i, x0 + size - 1 - i + px - 1, y0 + i + px - 1, hole);
	}
	return true;
}

/**
 * Hook for text colours by meaning.
 * @param meaning What the text is.
 * @param classic The colour Classic uses.
 * @return The colour to draw with.
 */
/**
 * The token for a text meaning.
 * @param meaning What the text is.
 * @return The skin's token.
 */
static const MobileSkinColour &GetTextToken(MobileSkinText meaning)
{
	const MobileSkinTokens &t = GetMobileSkin().colours;
	switch (meaning) {
		case MobileSkinText::Primary: return t.text_primary;
		case MobileSkinText::Secondary: return t.text_secondary;
		case MobileSkinText::Money: return t.text_money;
		case MobileSkinText::Negative: return t.text_negative;
		case MobileSkinText::Warning: return t.text_warning;
		case MobileSkinText::Button: return t.button_text;
		case MobileSkinText::ButtonDisabled: return t.button_text_disabled;
		default: return t.title_text;
	}
}

/**
 * An exact colour outside the skins (Classic's own round 9 values), as a palette index for this paint.
 * @param rgb The colour, 0xRRGGBB.
 * @return The palette index drawing it.
 */
uint8_t MobileClassicColourIndex(uint32_t rgb)
{
	if (UseExactColours()) return ExactSlot(rgb);
	return GetNearestColourIndex(static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb));
}

ExtendedTextColour MobileSkinTextColour(MobileSkinText meaning, TextColour classic)
{
	if (!IsMobileSkinned()) {
		/* Classic's secondary text: dark grey, about 6:1 on its grey panels (round 9 design, 2.1.3). */
		if (meaning == MobileSkinText::Secondary && IsMobileLayout()) return ExtendedTextColour{PixelColour{MobileClassicColourIndex(0x3A3A3A)}};
		return classic;
	}
	/* A palette colour: the text hook leaves it alone. */
	return ExtendedTextColour{PixelColour{TokenIndex(GetTextToken(meaning))}};
}

/**
 * The colour of a text meaning, for drawing that isn't text (icons tinted like the text next to them).
 * @param meaning What the text is.
 * @return The colour; only call it with a skin.
 */
PixelColour MobileSkinTextPixelColour(MobileSkinText meaning)
{
	return PixelColour{TokenIndex(GetTextToken(meaning))};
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

/**
 * The weight to use for a variable TrueType font: the skin's font is the variable Manrope (Glass), whose default is
 * ExtraLight.
 * @return The weight (the font's 'wght' axis), or 0 to leave the font's default.
 */
int GetMobileSkinFontWeight(FontSize fs)
{
	if (!IsMobileSkinned()) return 0;
	/* Two weights (round 10 design, 9.2): regular 500, and bold 700 as its own font size, the large one. */
	return fs == FontSize::Large ? 700 : 500;
}

/**
 * The font for bold text in the skins with a TrueType font (round 10 design, 9.2): the large font size, which those
 * skins load as their font at weight 700 and at the normal size. Classic's large font is a big serif: normal there.
 * @return The font size to draw bold text with.
 */
FontSize MobileBoldFont()
{
	return IsMobileSkinned() && !GetMobileSkinFont(FontSize::Large).empty() ? FontSize::Large : FontSize::Normal;
}

/** @return Whether text is drawn without its drop shadow: the skins are flat (never on the map). */
bool MobileSkinNoTextShadow()
{
	return !_mobile_skin_viewport && IsMobileSkinned();
}

/**
 * The TrueType font of the skin in use, for the font cache (GetFontCacheFontName()).
 * @param fs The font size.
 * @return The full path of the font file, or empty for the sprite font (Classic, Slate, the desktop layout, or a font
 *         the player configured).
 */
std::string GetMobileSkinFont(FontSize fs)
{
	if (fs == FontSize::Monospace || !_settings_client.gui.mobile_layout) return {};
	const MobileSkinDesc &skin = GetMobileSkin();
	if (skin.font == nullptr) return {};
	return FioFindFullPath(Subdirectory::Baseset, skin.font);
}

/**
 * Debug output (`-d misc=4`): the palette colour each token of each skin is drawn with, for the design session
 * (round 7 design, section 5). Filled surfaces are mapped with their text, as MobileSkinDrawFrame() does.
 */
static void DebugMobileSkinTokens()
{
	if (!IsVisibleSeverity(Facility::Misc, Severity::Info)) return;
	struct Field { const char *name; MobileSkinColour MobileSkinTokens::*token; MobileSkinColour MobileSkinTokens::*text; };
	static const Field fields[] = {
		{"panel.bg", &MobileSkinTokens::panel_bg, &MobileSkinTokens::text_primary}, {"panel.edge", &MobileSkinTokens::panel_edge, nullptr},
		{"panel.highlight", &MobileSkinTokens::panel_highlight, nullptr}, {"title.bg", &MobileSkinTokens::title_bg, &MobileSkinTokens::title_text},
		{"title.text", &MobileSkinTokens::title_text, nullptr}, {"button.bg", &MobileSkinTokens::button_bg, &MobileSkinTokens::button_text},
		{"button.bg.pressed", &MobileSkinTokens::button_bg_pressed, &MobileSkinTokens::button_text}, {"button.text", &MobileSkinTokens::button_text, nullptr},
		{"button.text.disabled", &MobileSkinTokens::button_text_disabled, nullptr}, {"select.bg", &MobileSkinTokens::select_bg, &MobileSkinTokens::select_text},
		{"select.text", &MobileSkinTokens::select_text, nullptr}, {"go.bg", &MobileSkinTokens::go_bg, &MobileSkinTokens::go_text},
		{"go.text", &MobileSkinTokens::go_text, nullptr}, {"stop.bg", &MobileSkinTokens::stop_bg, &MobileSkinTokens::stop_text},
		{"stop.text", &MobileSkinTokens::stop_text, nullptr}, {"text.primary", &MobileSkinTokens::text_primary, nullptr},
		{"text.secondary", &MobileSkinTokens::text_secondary, nullptr}, {"text.money", &MobileSkinTokens::text_money, nullptr},
		{"text.negative", &MobileSkinTokens::text_negative, nullptr}, {"text.warning", &MobileSkinTokens::text_warning, nullptr},
		{"inset.bg", &MobileSkinTokens::inset_bg, &MobileSkinTokens::inset_text}, {"inset.text", &MobileSkinTokens::inset_text, nullptr},
		{"news.bg", &MobileSkinTokens::news_bg, &MobileSkinTokens::news_text}, {"news.text", &MobileSkinTokens::news_text, nullptr},
		{"error.bg", &MobileSkinTokens::error_bg, &MobileSkinTokens::error_text}, {"error.text", &MobileSkinTokens::error_text, nullptr},
		{"tip.bg", &MobileSkinTokens::tip_bg, &MobileSkinTokens::tip_text}, {"tip.text", &MobileSkinTokens::tip_text, nullptr},
	};
	for (const MobileSkinDesc &skin : _mobile_skins) {
		if (skin.id == MobileSkinId::Classic) continue;
		for (const Field &f : fields) {
			const MobileSkinColour &c = skin.colours.*f.token;
			if (c.alpha != 255) {
				Debug(Facility::Misc, Severity::Info, "skin {} {}: #{:06X} at {}% (translucent)", to_underlying(skin.id), f.name, c.rgb, c.alpha * 100 / 255);
				continue;
			}
			uint8_t index = TokenIndex(c, f.text != nullptr ? &(skin.colours.*f.text) : nullptr);
			const Colour &p = _cur_palette.palette[index];
			Debug(Facility::Misc, Severity::Info, "skin {} {}: #{:06X} -> #{:02X}{:02X}{:02X} (palette {})", to_underlying(skin.id), f.name, c.rgb, p.r, p.g, p.b, index);
		}
	}
}

/** The interface style changed: reload the fonts (the skin may use another) and lay everything out again. */
void ApplyMobileSkin()
{
	DebugMobileSkinTokens();
	FontCache::LoadFontCaches(FONTSIZES_ALL);
	FontCache::ClearFontCaches(FONTSIZES_ALL);
	CheckForMissingGlyphs();
	SetupWidgetDimensions();
	UpdateAllVirtCoords();
	ReInitAllWindows(true);
	ApplyMobileSystemBars();
}

/** @return Whether the skin's panels are light (Flat): Android then draws dark navigation bar icons over them. */
bool IsMobileSkinLight()
{
	if (!IsMobileSkinned()) return false;
	uint32_t rgb = GetMobileSkin().colours.panel_bg.rgb;
	/* Perceived brightness, 0..255. */
	return ((rgb >> 16 & 0xFF) * 299 + (rgb >> 8 & 0xFF) * 587 + (rgb & 0xFF) * 114) / 1000 > 128;
}

/**
 * The background of selected text in an edit box: half the selection token over the well, so the well's text stays
 * readable on it.
 * @param classic The colour without a skin.
 * @return The colour.
 */
PixelColour MobileSkinSelectionColour(PixelColour classic)
{
	if (!IsMobileSkinned()) return classic;
	const MobileSkinTokens &t = GetMobileSkin().colours;
	uint32_t base = t.inset_bg.alpha == 255 ? t.inset_bg.rgb : t.panel_bg.rgb;
	uint32_t mixed = 0;
	for (int shift : {16, 8, 0}) {
		uint32_t a = (t.select_bg.rgb >> shift) & 0xFF;
		uint32_t b = (base >> shift) & 0xFF;
		mixed |= ((a + b) / 2) << shift;
	}
	return PixelColour{TokenIndex({mixed, 255}, &t.inset_text)};
}

/**
 * The `select` fill of the skin: the active tool, the chosen tab, the current order's marks.
 * @param classic The colour without a skin.
 * @return The colour.
 */
PixelColour MobileSkinSelectColour(PixelColour classic)
{
	if (!IsMobileSkinned()) return classic;
	const MobileSkinTokens &t = GetMobileSkin().colours;
	return PixelColour{TokenIndex(t.select_bg, &t.select_text)};
}

/**
 * The text and icon colour on a `select` fill.
 * @param classic The colour without a skin.
 * @return The colour.
 */
PixelColour MobileSkinSelectTextColour(PixelColour classic)
{
	if (!IsMobileSkinned()) return classic;
	return PixelColour{TokenIndex(GetMobileSkin().colours.select_text)};
}

/** A window starts painting (DrawOverlappedWindow()): no panel of it has been darkened yet. */
void MobileSkinBeginWindowPaint(const Window *w)
{
	_mobile_skin_darkened.clear();
	if (w != nullptr) {
		_paint_window = {0, 0, w->width - 1, w->height - 1};
		WindowClass cls = w->window_class;
		_paint_popup = cls == WindowClass::DropdownMenu || cls == WindowClass::MobilePieceMenu || cls == WindowClass::MobileMenu || cls == WindowClass::MobileBuildMenu || cls == WindowClass::ConfirmPopupQuery || cls == WindowClass::ToolTips;
		_paint_opaque = _paint_popup || cls == WindowClass::MobileSettings || cls == WindowClass::GameOptions || cls == WindowClass::SaveLoad || cls == WindowClass::GenerateLandscape || cls == WindowClass::Help;
	}
	_paint_surface_drawn = w == nullptr; // A window that drew its own surface (the pill) gets no second one.
	if (w != nullptr) _paint_dpi = _cur_dpi;
}

/** @return Whether the skin's panels are translucent over the map (Glass): the map is drawn under every window. */
bool MobileSkinSeeThrough()
{
	if (!IsMobileSkinned()) return false;
	/* Translucent panels show the map; rounded windows show it in their corners (round 9 design, 2.4.3). */
	const MobileSkinDesc &skin = GetMobileSkin();
	return skin.colours.panel_bg.alpha != 255 || skin.radius > 0 || skin.button_radius > 0;
}

/** @return The skin's extra gap around floating chrome, in GUI pixels at 1x (Glass). */
int MobileSkinChromeMargin()
{
	return IsMobileSkinned() ? GetMobileSkin().chrome_margin : 0;
}

/**
 * Draw the 1 px line between two list rows: `row.line` in the skins (round 8 design, 5), the classic dark grey otherwise.
 * @param left Left edge.
 * @param right Right edge.
 * @param y The line.
 */
void DrawMobileRowLine(int left, int right, int y)
{
	if (!IsMobileSkinned() || _mobile_skin_viewport) {
		GfxFillRect(left, y, right, y, GetColourGradient(Colours::Grey, Shade::Dark));
		return;
	}
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour colour = ResolveToken(t.row_line, t.inset_bg, passes);
	FillToken({left, y, right, y}, colour, passes);
}

/**
 * Draw the background of a total row (Profit and the like). Classic: a band in `button.bg.pressed`. The skins: no
 * band, a 1 px `row.total.line` above it (round 8 design, 5).
 * @param r The row.
 */
void DrawMobileTotalRow(const Rect &r)
{
	if (!IsMobileSkinned() || _mobile_skin_viewport) {
		GfxFillRect(r, GetColourGradient(Colours::Grey, Shade::Lighter));
		return;
	}
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour colour = ResolveToken(t.row_total_line, t.inset_bg, passes);
	FillToken(r.WithHeight(1), colour, passes);
}

/**
 * Draw the background of the current or selected row: `row.highlight` in the skins, `button.bg.pressed` in Classic.
 * @param r The row.
 */
void DrawMobileRowHighlight(const Rect &r)
{
	if (!IsMobileSkinned() || _mobile_skin_viewport) {
		GfxFillRect(r, GetColourGradient(Colours::Grey, Shade::Lighter));
		return;
	}
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour colour = ResolveToken(t.row_highlight, t.inset_bg, passes);
	FillToken(r, colour, passes);
}

/**
 * The mono icon that replaces a classic sprite in skins that use the mono icon sheet (Flat, Glass, Night; round 8
 * design, 6). NewGRF rail and road types have their own sprites, which aren't listed, so they keep them.
 * @param sprite The classic sprite.
 * @return The icon's id, or empty to draw the sprite.
 */
std::string_view MobileMonoIcon(SpriteID sprite)
{
	if (!IsMobileSkinned() || _mobile_skin_viewport || !GetMobileSkin().mono_icons) return {};
	switch (sprite) {
		case SPR_IMG_AUTORAIL: case SPR_IMG_AUTOELRAIL: case SPR_IMG_AUTOMONO: case SPR_IMG_AUTOMAGLEV: return "track";
		case SPR_IMG_RAIL_STATION: return "station";
		case SPR_IMG_RAIL_SIGNALS: return "signals";
		case SPR_IMG_DEPOT_RAIL: case SPR_IMG_DEPOT_ELRAIL: case SPR_IMG_DEPOT_MONO: case SPR_IMG_DEPOT_MAGLEV: return "depot";
		case SPR_IMG_BRIDGE: return "bridge";
		case SPR_IMG_TUNNEL_RAIL: case SPR_IMG_TUNNEL_MONO: case SPR_IMG_TUNNEL_MAGLEV: case SPR_IMG_ROAD_TUNNEL: return "tunnel";
		case SPR_IMG_WAYPOINT: return "waypoint";
		case SPR_IMG_DYNAMITE: return "demolish";
		case SPR_IMG_REMOVE: return "remove";
		case SPR_IMG_CONVERT_RAIL: case SPR_IMG_CONVERT_ELRAIL: case SPR_IMG_CONVERT_MONO: case SPR_IMG_CONVERT_MAGLEV: case SPR_IMG_CONVERT_ROAD: return "convert";
		case SPR_IMG_AUTOROAD: return "road";
		case SPR_IMG_AUTOTRAM: return "tram";
		case SPR_IMG_BUS_STATION: return "busstop";
		case SPR_IMG_TRUCK_BAY: return "truckstop";
		case SPR_IMG_ROAD_DEPOT: return "roaddepot";
		case SPR_IMG_ROAD_ONE_WAY: return "oneway";
		case SPR_IMG_BUILD_CANAL: return "canal";
		case SPR_IMG_BUILD_LOCK: return "lock";
		case SPR_IMG_SHIP_DOCK: return "dock";
		case SPR_IMG_BUOY: return "buoy";
		case SPR_IMG_SHIP_DEPOT: return "shipdepot";
		case SPR_IMG_AQUEDUCT: return "aqueduct";
		case SPR_IMG_AIRPORT: return "airport";
		case SPR_IMG_TERRAFORM_UP: return "raise";
		case SPR_IMG_TERRAFORM_DOWN: return "lower";
		case SPR_IMG_LEVEL_LAND: return "level";
		case SPR_IMG_PLANTTREES: return "trees";
		case SPR_IMG_BUY_LAND: return "buyland";
		case SPR_IMG_SIGN: return "sign";
		case SPR_IMG_PAUSE: return "pause";
		case SPR_IMG_PLAY_MUSIC: return "play";
		case SPR_IMG_FASTFORWARD: return "fast";
		case SPR_IMG_SMALLMAP: return "minimap";
		case SPR_IMG_SETTINGS: return "settings";
		case SPR_IMG_COMPANY_FINANCE: return "finances";
		case SPR_IMG_TOWN: return "town";
		case SPR_IMG_INDUSTRY: return "industry";
		case SPR_IMG_TRAINLIST: return "train";
		case SPR_IMG_TRUCKLIST: return "roadveh";
		case SPR_IMG_SHIPLIST: return "ship";
		case SPR_IMG_AIRPLANESLIST: return "aircraft";
		case SPR_IMG_GRAPHS: return "graph";
		case SPR_IMG_COMPANY_LEAGUE: return "league";
		case SPR_IMG_STORY_BOOK: return "story";
		case SPR_IMG_GOAL: return "goal";
		/* The pixel arrows of dropdowns and back/forward buttons (round 9 design, 2.4.5). */
		case SPR_ARROW_DOWN: return "dropdown";
		case SPR_ARROW_UP: return "expand";
		case SPR_ARROW_LEFT: return "back";
		case SPR_ARROW_RIGHT: return "next";
		default: return {};
	}
}

/**
 * Draw a mono icon centred in a rectangle, tinted with the text token of its surface: `button.text`, `select.text`
 * on a selected button, `button.text.disabled` on a disabled one.
 * @param id The icon (see #MobileMonoIcon).
 * @param r Where to centre it.
 * @param size Its size in GUI pixels at 1x (18 on tools, 14 in rows and chips, 24 on tiles).
 * @param selected It sits on a selected or lowered button.
 * @param disabled It sits on a disabled button.
 * @return \c false when the icon doesn't exist: draw the classic sprite.
 */
bool MobileSkinDrawMonoIcon(std::string_view id, const Rect &r, int size, bool selected, bool disabled)
{
	if (id.empty() || !HasMobileIcon(id)) return false;
	const MobileSkinTokens &t = GetMobileSkin().colours;
	const MobileSkinColour &token = disabled ? t.button_text_disabled : (selected ? t.select_text : t.button_text);
	return DrawMobileIconCentred(id, r, ScaleGUITrad(size), PixelColour{TokenIndex(token)});
}

/**
 * Does the skin float its shell: the hub rail or dock, the construction toolbar and the sheet sit apart from the
 * screen edges, rounded (round 8 design, 4.1; Glass and Night)?
 * @return \c true for a floating shell.
 */
bool MobileSkinFloatingShell()
{
	if (!IsMobileSkinned()) return false;
	MobileSkinId id = GetMobileSkin().id;
	return id == MobileSkinId::Glass || id == MobileSkinId::Night;
}

/** @return The gap between the floating shell and the safe area's edges, in pixels; 0 when the shell is docked. */
int MobileSkinShellGap()
{
	return MobileSkinFloatingShell() ? ScaleGUITrad(6) : 0;
}

/**
 * Print the current skin's tokens and the palette entries they are drawn with (console command
 * `mobile_skin_tokens`), for the design session's palette table.
 */
void MobileSkinPrintTokens()
{
	const MobileSkinDesc &skin = GetMobileSkin();
	const MobileSkinTokens &t = skin.colours;
	IConsolePrint(CC_INFO, "Skin {}: token = design colour (alpha %) -> palette index = drawn colour", GetString(skin.name));
	const std::pair<const char *, const MobileSkinColour *> tokens[] = {
		{"panel_bg", &t.panel_bg},
		{"panel_bar_bg", &t.panel_bar_bg},
		{"panel_edge", &t.panel_edge},
		{"panel_highlight", &t.panel_highlight},
		{"title_bg", &t.title_bg},
		{"title_text", &t.title_text},
		{"button_bg", &t.button_bg},
		{"button_bg_pressed", &t.button_bg_pressed},
		{"button_text", &t.button_text},
		{"button_text_disabled", &t.button_text_disabled},
		{"select_bg", &t.select_bg},
		{"select_text", &t.select_text},
		{"go_bg", &t.go_bg},
		{"go_text", &t.go_text},
		{"stop_bg", &t.stop_bg},
		{"stop_text", &t.stop_text},
		{"text_primary", &t.text_primary},
		{"text_secondary", &t.text_secondary},
		{"text_money", &t.text_money},
		{"text_negative", &t.text_negative},
		{"text_warning", &t.text_warning},
		{"inset_bg", &t.inset_bg},
		{"inset_text", &t.inset_text},
		{"news_bg", &t.news_bg},
		{"news_text", &t.news_text},
		{"error_bg", &t.error_bg},
		{"error_text", &t.error_text},
		{"tip_bg", &t.tip_bg},
		{"tip_text", &t.tip_text},
		{"row_line", &t.row_line},
		{"row_highlight", &t.row_highlight},
		{"row_total_line", &t.row_total_line}
	};
	for (const auto &[name, c] : tokens) {
		uint8_t index = TokenIndex(*c);
		Colour drawn = _cur_palette.palette[index];
		IConsolePrint(CC_DEFAULT, "{} = #{:06X} ({}%) -> {} = #{:02X}{:02X}{:02X}", name, c->rgb, c->alpha * 100 / 255, index, drawn.r, drawn.g, drawn.b);
	}
}

/**
 * Draw a sheet's grabber bar (round 9 design, 3.4): `text.secondary` at 60 % in the skins, dark grey in Classic.
 * @param r The bar.
 */
void DrawMobileGrabber(const Rect &r)
{
	if (!IsMobileSkinned() || _mobile_skin_viewport) {
		GfxFillRect(r, GetColourGradient(Colours::Grey, Shade::Darker));
		return;
	}
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour colour = ResolveToken({t.text_secondary.rgb, 153}, t.title_bg, passes);
	FillRoundedRect(r, r.Height() / 2, colour, passes);
}

/**
 * Draw a filled circle with exact colours, its edge anti-aliased per row.
 * @param cx Centre x.
 * @param cy Centre y.
 * @param radius Radius in pixels.
 * @param colour The colour.
 */
static void FillCircleRGBA(int cx, int cy, double radius, Colour colour)
{
	int r = static_cast<int>(std::ceil(radius));
	for (int y = -r; y < r; y++) {
		double dy = y + 0.5;
		if (std::abs(dy) >= radius) continue;
		double half = std::sqrt(radius * radius - dy * dy);
		int solid = static_cast<int>(std::floor(half));
		if (solid > 0) GfxFillRectRGBA({cx - solid, cy + y, cx + solid - 1, cy + y}, colour);
		Colour edge = colour;
		edge.a = static_cast<uint8_t>(colour.a * (half - solid));
		GfxFillRectRGBA({cx - solid - 1, cy + y, cx - solid - 1, cy + y}, edge);
		GfxFillRectRGBA({cx + solid, cy + y, cx + solid, cy + y}, edge);
	}
}

/**
 * Draw a selection handle's knob on the map: in Glass and Night a round white knob with a 3 px ring in `select.bg`
 * (round 8 design, 4.1).
 * @param cx Centre x, in the current DrawPixelInfo.
 * @param cy Centre y.
 * @return \c true when the skin drew it; \c false to draw the classic square knob.
 */
bool MobileSkinDrawHandleKnob(int cx, int cy)
{
	if (!MobileSkinFloatingShell() || BlitterFactory::GetCurrentBlitter()->GetScreenDepth() != 32) return false;
	uint32_t ring = GetMobileSkin().colours.select_bg.rgb;
	double outer = ScaleGUITrad(7);
	FillCircleRGBA(cx, cy, outer, Colour(static_cast<uint8_t>(ring >> 16), static_cast<uint8_t>(ring >> 8), static_cast<uint8_t>(ring)));
	FillCircleRGBA(cx, cy, outer - ScaleGUITrad(3), Colour(0xFF, 0xFF, 0xFF));
	return true;
}

/**
 * Draw a queued construction's number badge on the map (round 9 design, 7): a round badge in `select.bg` (the
 * design's blue in Classic) with the number in white.
 * @param cx Centre x, in the current DrawPixelInfo.
 * @param cy Centre y.
 * @param number The item's place in the queue.
 */
void DrawMobileQueueBadge(int cx, int cy, int number)
{
	uint32_t rgb = IsMobileSkinned() ? GetMobileSkin().colours.select_bg.rgb : 0x2F6FE0;
	int radius = ScaleGUITrad(11);
	if (BlitterFactory::GetCurrentBlitter()->GetScreenDepth() == 32) {
		FillCircleRGBA(cx, cy, radius + ScaleGUITrad(2), Colour(0xFF, 0xFF, 0xFF));
		FillCircleRGBA(cx, cy, radius, Colour(static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb)));
	} else {
		GfxFillRect(cx - radius, cy - radius, cx + radius, cy + radius, PC_DARK_BLUE);
	}
	int line = GetCharacterHeight(FontSize::Normal);
	AutoRestoreBackup viewport(_mobile_skin_viewport, false);
	DrawString(cx - radius, cx + radius, cy - line / 2, GetString(STR_JUST_INT, number), TextColour::White, AlignmentH::Centre);
}

/**
 * A knob of the Corner tool (round 11 design, 1.5): round 30 with a white border, select when chosen, the panel colour
 * otherwise, and the corner's height in it.
 * @param cx Centre x.
 * @param cy Centre y.
 * @param height The corner's height.
 * @param chosen Whether it is the chosen corner.
 */
void DrawMobileCornerKnob(int cx, int cy, int height, bool chosen)
{
	uint32_t rgb = chosen ? (IsMobileSkinned() ? GetMobileSkin().colours.select_bg.rgb : 0x2F6FE0) : 0x141A21;
	int radius = ScaleGUITrad(15);
	if (BlitterFactory::GetCurrentBlitter()->GetScreenDepth() == 32) {
		FillCircleRGBA(cx, cy, radius + ScaleGUITrad(2), Colour(0xFF, 0xFF, 0xFF));
		FillCircleRGBA(cx, cy, radius, Colour(static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb)));
	} else {
		GfxFillRect(cx - radius, cy - radius, cx + radius, cy + radius, chosen ? PC_DARK_BLUE : PC_BLACK);
	}
	FontSize fs = MobileBoldFont();
	int line = GetCharacterHeight(fs);
	AutoRestoreBackup viewport(_mobile_skin_viewport, false);
	DrawString(cx - radius, cx + radius, cy - line / 2, GetString(STR_JUST_INT, height), TextColour::White, AlignmentH::Centre, false, fs);
}

/**
 * The pill of Glass and Night (round 10 design, 2): one capsule in the panel surface (blurred in Glass), with the top
 * highlight.
 * @param r The capsule, in window coordinates.
 */
void DrawMobileCapsuleSurface(const Rect &r)
{
	AutoRestoreBackup capsule(_mobile_skin_capsule, true);
	MobileSkinBeginWindowPaint(nullptr);
	DrawWindowSurface(r, MobileSkinSurface::Panel);
}

/**
 * A round soft button (white 10 % in Glass, button.bg in Night), drawn behind a button whose own frame is ghosted.
 * @param r The button.
 */
void DrawMobileSoftCircle(const Rect &r)
{
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour c = ResolveToken(t.button_bg, t.panel_bg, passes);
	FillRoundedRect(r, std::min(r.Width(), r.Height()) / 2, c, passes);
}

/**
 * The queue chip in the pill (round 10 design, 2): select at 35 %, a full radius.
 * @param r The chip.
 */
void DrawMobileQueueChip(const Rect &r)
{
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour c = ResolveToken({t.select_bg.rgb, 89}, t.panel_bg, passes);
	FillRoundedRect(r, r.Height() / 2, c, passes);
}

/** @return Whether the skin draws each window as one surface (the TrueType skins: Flat, Glass, Night; round 10 design, 1). */
bool MobileSkinOneSurface()
{
	if (!IsMobileSkinned()) return false;
	const MobileSkinDesc &skin = GetMobileSkin();
	return skin.frame == MobileFrameStyle::FlatBorder && skin.radius > 0;
}

/**
 * The track of a segmented control (round 10 design, 3): white 6 %, radius 10. Light skins (Flat) take their text
 * colour at 6 % instead, or the track would not show.
 * @param r The track.
 */
void DrawMobileSegmentTrack(const Rect &r)
{
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour c = ResolveToken({t.text_primary.rgb, 15}, t.panel_bg, passes);
	FillRoundedRect(r, std::min({ScaleGUITrad(10), r.Width() / 2, r.Height() / 2}), c, passes);
}

/**
 * Glass: a row of the Build sheet as a soft fill, white 10 %, radius 12, as Night's cards are (round 10 design, 3).
 * Glass buttons are tints without an outline, which leave such rows as loose text.
 * @param r The row.
 * @return Whether it was drawn (Glass); otherwise draw the row's usual frame.
 */
bool MobileSkinDrawSoftRow(const Rect &r)
{
	if (!IsMobileSkinned() || GetMobileSkin().id != MobileSkinId::Glass) return false;
	int passes;
	PixelColour c = ResolveToken({0xFFFFFF, 26}, GetMobileSkin().colours.panel_bg, passes);
	FillRoundedRect(r, std::min({ScaleGUITrad(12), r.Width() / 2, r.Height() / 2}), c, passes);
	return true;
}

/**
 * A disabled Build in the skins (round 10 design, 4): the go colour at 30 % as a capsule, nothing behind it.
 * @param r The button.
 */
void DrawMobileDisabledGo(const Rect &r)
{
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour c = ResolveToken({t.go_bg.rgb, 77}, t.panel_bg, passes);
	FillRoundedRect(r, std::min(r.Width(), r.Height()) / 2, c, passes);
}

/**
 * A soft fill: the skin's button colour as a rounded rectangle, without outline (round 10 design, 4: the type chip).
 * @param r The area.
 * @param radius Its radius, GUI pixels at 1x.
 */
void DrawMobileSoftFill(const Rect &r, int radius)
{
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour c = ResolveToken(t.button_bg, t.panel_bg, passes);
	FillRoundedRect(r, std::min({ScaleGUITrad(radius), r.Width() / 2, r.Height() / 2}), c, passes);
}

/**
 * A scrim: black 55 % (round 10 design, 6, darkened at the user's request), in every skin. A palette blitter darkens with the transparency recolour.
 * @param r The area.
 */
void DrawMobileScrim(const Rect &r)
{
	if (BlitterFactory::GetCurrentBlitter()->GetScreenDepth() == 32) {
		GfxFillRectRGBA(r, Colour(0, 0, 0, 140)); // 55 %: 35 % was too light over the map (the user, 14 Dec).
	} else {
		GfxFillRect(r, PALETTE_TO_TRANSPARENT, FillRectMode::Recolour);
	}
}

/**
 * A switch (round 10 design, 5: the station picker's catchment): a capsule, select while on, soft while off, with a
 * white knob at the end it is switched to.
 * @param r The switch.
 * @param on Whether it is on.
 */
void DrawMobileSwitch(const Rect &r, bool on)
{
	const MobileSkinTokens &t = GetMobileSkin().colours;
	int passes;
	PixelColour track = ResolveToken(on ? t.select_bg : t.button_bg, t.panel_bg, passes);
	FillRoundedRect(r, r.Height() / 2, track, passes);
	int pad = std::max(1, ScaleGUITrad(3));
	int d = r.Height() - 2 * pad;
	bool right = on != (_current_text_dir == TD_RTL);
	int left = right ? r.right - pad - d + 1 : r.left + pad;
	int knob_passes;
	PixelColour knob = ResolveToken({0xFFFFFF, 255}, t.panel_bg, knob_passes);
	FillRoundedRect({left, r.top + pad, left + d - 1, r.top + pad + d - 1}, d / 2, knob, knob_passes);
}
