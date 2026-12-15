/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_skin.h Skins of the mobile layout (round 6 design, section 5): a table of colour tokens plus a few drawing
 * hooks. Classic is today's drawing; the hooks return the classic result for it, and on the desktop layout.
 */

#ifndef MOBILE_SKIN_H
#define MOBILE_SKIN_H

#include "gfx_type.h"
#include "strings_type.h"
#include "window_gui.h"

/** The skins, in the order of the setting. */
enum class MobileSkinId : uint8_t {
	Classic, ///< Today's drawing and colours; the default.
	ClassicDark, ///< Classic's drawing in dark colours (round 9; was Slate, keeping its stored number).
	Flat, ///< Light, flat, rounded.
	Glass, ///< Dark, translucent over the map, rounded.
	Night, ///< Dark and opaque, Glass's shapes and font (round 8 design, 4.2). After Glass: the setting stores the number.
	End,
};

/** How frames (panels, buttons, insets) are drawn. */
enum class MobileFrameStyle : uint8_t {
	Bevel, ///< The classic bevel.
	FlatBorder, ///< Flat, with a 1 px border.
	Flat, ///< Flat, no border.
};

/** A colour of the token table: 24-bit RGB and an alpha (255 opaque). */
struct MobileSkinColour {
	uint32_t rgb = 0; ///< 0xRRGGBB.
	uint8_t alpha = 255; ///< 255 is opaque.
};

/** What a text colour means; a skin maps each to a token (round 6 design, 5.2). */
enum class MobileSkinText : uint8_t {
	Primary, ///< Running text on panels.
	Secondary, ///< Second lines, hints.
	Money, ///< Money in the status pill.
	Negative, ///< Negative money, red percentages.
	Warning, ///< Warning status lines and errors.
	Button, ///< Button labels.
	ButtonDisabled, ///< Disabled button labels.
	Title, ///< Sheet title bars.
};

/** The colour tokens of a skin (round 6 design, table 5.2). */
struct MobileSkinTokens {
	MobileSkinColour panel_bg; ///< Sheet, bar and dock background.
	MobileSkinColour panel_bar_bg; ///< Button-only bars (Glass is more transparent there).
	MobileSkinColour panel_edge; ///< Outer border of flat styles.
	MobileSkinColour panel_highlight; ///< 1 px inner top line (Slate).
	MobileSkinColour title_bg; ///< Sheet title bars.
	MobileSkinColour title_text;
	MobileSkinColour button_bg; ///< Button face.
	MobileSkinColour button_bg_pressed; ///< Lowered or held.
	MobileSkinColour button_text; ///< Button label and icon tint.
	MobileSkinColour button_text_disabled;
	MobileSkinColour select_bg; ///< Active tool, chosen tab or option.
	MobileSkinColour select_text;
	MobileSkinColour go_bg; ///< Build, Start, Continue: the primary action.
	MobileSkinColour go_text;
	MobileSkinColour stop_bg; ///< Remove, Demolish, Stop, Quit: destructive.
	MobileSkinColour stop_text;
	MobileSkinColour text_primary; ///< Running text on panels.
	MobileSkinColour text_secondary; ///< Second lines, hints.
	MobileSkinColour text_money; ///< Money in the pill.
	MobileSkinColour text_negative; ///< Negative money.
	MobileSkinColour text_warning; ///< Warning lines.
	MobileSkinColour inset_bg; ///< Status line, edit boxes, list wells.
	MobileSkinColour inset_text;
	MobileSkinColour news_bg; ///< News banner.
	MobileSkinColour news_text;
	MobileSkinColour error_bg; ///< Error banner.
	MobileSkinColour error_text;
	MobileSkinColour tip_bg; ///< First-run tips.
	MobileSkinColour tip_text;
	MobileSkinColour row_line; ///< 1 px between list rows (round 8 design, 5).
	MobileSkinColour row_highlight; ///< The current or selected row.
	MobileSkinColour row_total_line; ///< 1 px above a total row.
	MobileSkinColour bevel_light{}; ///< Bevel skins (Classic dark): the light top and left edge.
	MobileSkinColour bevel_dark{}; ///< Bevel skins: the dark bottom and right edge.
};

/** A skin: colour tokens and the few drawing choices a skin may make (round 6 design, 5.1). */
struct MobileSkinDesc {
	MobileSkinId id; ///< Which skin.
	StringID name; ///< Its name in Settings.
	MobileSkinTokens colours; ///< The colours; unused for Classic.
	MobileFrameStyle frame; ///< How frames are drawn.
	uint8_t radius; ///< Corner radius of panels, GUI pixels at 1x.
	uint8_t button_radius; ///< Corner radius of buttons, GUI pixels at 1x.
	uint8_t chrome_margin; ///< Extra gap around floating chrome, GUI pixels at 1x (Glass).
	const char *font; ///< TrueType font file for the skin, or nullptr for the sprite font.
	bool mono_icons; ///< Mono icon sheet tinted with button_text (until it exists, classic sprites).
	bool borderless_buttons = false; ///< Buttons (also select, go, stop) without the border of a FlatBorder skin (Glass).
};

/** What is drawn on: decides the background token of a frame and the colour of text drawn on it. */
enum class MobileSkinSurface : uint8_t {
	Unknown, ///< Not set by the widget code: decided from the frame's flags.
	Panel, ///< Sheets, bars, the dock.
	Button, ///< A button face.
	Select, ///< A lowered button: the active tool, chosen tab or option.
	Go, ///< A green button: the primary action.
	Stop, ///< A red button: destructive.
	Inset, ///< Status line, edit box, list well.
	Title, ///< A title bar.
	News, ///< The news banner (yellow).
	Tip, ///< The tips banner (blue).
};

/** Sets the surface widgets are drawn on for a scope (the widget code; restores the previous one). */
struct MobileSkinSurfaceScope {
	MobileSkinSurface previous; ///< The enclosing widget's surface, to restore.
	MobileSkinSurfaceScope(MobileSkinSurface surface);
	~MobileSkinSurfaceScope();
};

extern bool _mobile_skin_viewport;
extern int _mobile_skin_radius; ///< When above 0, the radius (GUI pixels at 1x) of the frames drawn while set.
extern bool _mobile_skin_ghost_buttons; ///< Plain button frames draw nothing while set (the floating dock).
extern bool _mobile_skin_container; ///< The frame being drawn is a container widget (WWT_PANEL, WWT_INSET), not a control.
extern bool _mobile_skin_capsule; ///< Frames are capsules or circles (radius half their shorter side).
extern bool _mobile_skin_lowered_select; ///< Lowered panels inside the window are the selection (the dock's active hub).

const MobileSkinDesc &GetMobileSkin();
void MobileSkinRemapText(uint8_t &palette_index, TextColour colour);
void MobileSkinTextAt(int left, int right, int top);
std::string GetMobileSkinFont(FontSize fs);
void ApplyMobileSkin();
bool MobileSkinNoTextShadow();
int GetMobileSkinFontWeight(FontSize fs);
FontSize MobileBoldFont();
bool IsMobileSkinned();
bool IsMobileSkinLight();
bool MobileSkinSeeThrough();
void MobileSkinBeginWindowPaint(const struct Window *w);
PixelColour MobileSkinSelectionColour(PixelColour classic);
PixelColour MobileSkinSelectColour(PixelColour classic);
PixelColour MobileSkinSelectTextColour(PixelColour classic);
bool MobileSkinDrawFrame(int left, int top, int right, int bottom, Colours colour, FrameFlags flags);
ExtendedTextColour MobileSkinTextColour(MobileSkinText meaning, TextColour classic);
PixelColour MobileSkinTextPixelColour(MobileSkinText meaning);
uint8_t MobileClassicColourIndex(uint32_t rgb);
SpriteID MobileSkinIcon(SpriteID classic);
int MobileSkinChromeMargin();
bool MobileSkinDrawScrollbar(const Rect &r, bool vertical, int arrow, bool first_clicked, bool second_clicked, int thumb_start, int thumb_end, bool dragged, std::chrono::steady_clock::time_point last_scrolled = {});
bool MobileSkinDrawClearButton(const Rect &r, bool empty, bool lowered);
void DrawMobileRowLine(int left, int right, int y);
std::string_view MobileMonoIcon(SpriteID sprite);
bool MobileSkinFloatingShell();
bool MobileSkinDrawHandleKnob(int cx, int cy);
void DrawMobileCapsuleSurface(const Rect &r);
void DrawMobileSoftCircle(const Rect &r);
void DrawMobileQueueChip(const Rect &r);
bool MobileSkinOneSurface();
void DrawMobileSegmentTrack(const Rect &r);
bool MobileSkinDrawSoftRow(const Rect &r);
void DrawMobileDisabledGo(const Rect &r);
void DrawMobileSoftFill(const Rect &r, int radius);
void DrawMobileScrim(const Rect &r);
void DrawMobileSwitch(const Rect &r, bool on);
void DrawMobileQueueBadge(int cx, int cy, int number);
void DrawMobileCornerKnob(int cx, int cy, int height, bool chosen);
void MobileSkinPrintTokens();
void MobileSkinRestorePalette();
void MobileSkinPrintFrostedStats();
int MobileSkinShellGap();
bool MobileSkinDrawMonoIcon(std::string_view id, const Rect &r, int size, bool selected, bool disabled);
void DrawMobileTotalRow(const Rect &r);
void DrawMobileRowHighlight(const Rect &r);
void DrawMobileGrabber(const Rect &r);

#endif /* MOBILE_SKIN_H */
