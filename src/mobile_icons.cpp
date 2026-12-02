/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_icons.cpp The mono icon sheet of the mobile layout (round 8 design, section 6).
 *
 * The design session's 84 icons are packed into one atlas, `baseset/mobile_icons.png` (72x72 per icon, white on
 * transparent, 12 per row) with their ids in `baseset/mobile_icons.txt` (tools/mobile/pack_icons.sh). An icon is
 * scaled to the pixel size asked for and encoded like an anti-aliased font glyph: palette index 1 with the icon's
 * coverage as alpha. Drawing remaps index 1 to the colour of the surface, so one sprite serves every skin.
 */

#include "stdafx.h"
#include "mobile_icons.h"
#include "fileio_func.h"
#include "gfx_func.h"
#include "spritecache.h"
#include "blitter/factory.hpp"
#include "spriteloader/spriteloader.hpp"
#include "debug.h"

#ifdef WITH_PNG
#	include <png.h>
#endif

#include "safeguards.h"

static constexpr int ATLAS_ICON = 72; ///< Size of an icon in the atlas, in pixels.
static constexpr int ATLAS_COLUMNS = 12; ///< Icons per row of the atlas.

/** The atlas, once loaded. */
static struct {
	bool tried = false; ///< Loading was attempted (it is not retried after a failure).
	int width = 0; ///< Atlas width in pixels.
	int height = 0; ///< Atlas height in pixels.
	std::vector<uint8_t> alpha; ///< The coverage of every atlas pixel.
	std::unordered_map<std::string, int> index; ///< Icon id to its position in the atlas.
	Blitter *blitter = nullptr; ///< The blitter the cached sprites were encoded for.
	std::map<std::pair<int, int>, std::unique_ptr<std::byte[]>> sprites; ///< Encoded sprites by (icon, size).
} _icons;

/**
 * Read a whole baseset file.
 * @param name The file name.
 * @return Its contents; empty when it can't be read.
 */
static std::string ReadBasesetFile(std::string_view name)
{
	size_t size = 0;
	auto f = FioFOpenFile(name, "rb", Subdirectory::Baseset, &size);
	if (!f.has_value() || size == 0) return {};
	std::string data(size, '\0');
	if (fread(data.data(), 1, size, *f) != size) return {};
	return data;
}

/** Load the atlas and its ids, once. */
static void LoadMobileIcons()
{
	if (_icons.tried) return;
	_icons.tried = true;

	std::string ids = ReadBasesetFile("mobile_icons.txt");
	std::string png = ReadBasesetFile("mobile_icons.png");
	if (ids.empty() || png.empty()) {
		Debug(Facility::Misc, Severity::Warning, "Mobile icons: mobile_icons.png or mobile_icons.txt not found in the baseset directory");
		return;
	}

#ifdef WITH_PNG
	png_image image{};
	image.version = PNG_IMAGE_VERSION;
	if (!png_image_begin_read_from_memory(&image, png.data(), png.size())) {
		Debug(Facility::Misc, Severity::Warning, "Mobile icons: can't read the atlas: {}", image.message);
		return;
	}
	image.format = PNG_FORMAT_GA; // Grey and alpha: the icons are white; only the alpha is used.
	std::vector<uint8_t> pixels(PNG_IMAGE_SIZE(image));
	if (!png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr)) {
		Debug(Facility::Misc, Severity::Warning, "Mobile icons: can't decode the atlas: {}", image.message);
		return;
	}
	_icons.width = image.width;
	_icons.height = image.height;
	_icons.alpha.resize(static_cast<size_t>(image.width) * image.height);
	for (size_t i = 0; i < _icons.alpha.size(); i++) _icons.alpha[i] = pixels[i * 2 + 1];
#else
	Debug(Facility::Misc, Severity::Warning, "Mobile icons: built without PNG support");
	return;
#endif

	int n = 0;
	size_t start = 0;
	while (start < ids.size()) {
		size_t end = ids.find('\n', start);
		if (end == std::string::npos) end = ids.size();
		std::string id = ids.substr(start, end - start);
		while (!id.empty() && (id.back() == '\r' || id.back() == ' ')) id.pop_back();
		if (!id.empty()) _icons.index[id] = n++;
		start = end + 1;
	}
}

/**
 * Whether an icon of the mono sheet exists.
 * @param id The icon's id, e.g. "grip".
 * @return \c true when it can be drawn.
 */
bool HasMobileIcon(std::string_view id)
{
	LoadMobileIcons();
	return _icons.index.contains(std::string(id));
}

/**
 * The sprite of an icon at a size: scaled from the atlas (each pixel averages a 4x4 grid of samples) and encoded
 * like an anti-aliased font glyph, for the current blitter.
 * @param icon The icon's position in the atlas.
 * @param size The size in pixels.
 * @return The sprite.
 */
static const Sprite *GetMobileIconSprite(int icon, int size)
{
	Blitter *blitter = BlitterFactory::GetCurrentBlitter();
	if (blitter != _icons.blitter) {
		_icons.sprites.clear();
		_icons.blitter = blitter;
	}
	auto it = _icons.sprites.find({icon, size});
	if (it != _icons.sprites.end()) return reinterpret_cast<const Sprite *>(it->second.get());

	int ax = (icon % ATLAS_COLUMNS) * ATLAS_ICON;
	int ay = (icon / ATLAS_COLUMNS) * ATLAS_ICON;
	/* Without alpha (8 bpp) a pixel is drawn or not: keep the well covered ones so the strokes don't grow. */
	bool alpha = blitter->GetScreenDepth() == 32;

	SpriteLoader::SpriteCollection collection;
	SpriteLoader::Sprite &sprite = collection[ZoomLevel::Min];
	sprite.AllocateData(ZoomLevel::Min, static_cast<size_t>(size) * size);
	sprite.colours = SpriteComponent::Palette;
	if (alpha) sprite.colours.Set(SpriteComponent::Alpha);
	sprite.width = size;
	sprite.height = size;
	sprite.x_offs = 0;
	sprite.y_offs = 0;

	static constexpr int SAMPLES = 4;
	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			int sum = 0;
			for (int sy = 0; sy < SAMPLES; sy++) {
				int py = ay + ((y * SAMPLES + sy) * ATLAS_ICON + ATLAS_ICON / 2) / (size * SAMPLES);
				for (int sx = 0; sx < SAMPLES; sx++) {
					int px = ax + ((x * SAMPLES + sx) * ATLAS_ICON + ATLAS_ICON / 2) / (size * SAMPLES);
					if (px < _icons.width && py < _icons.height) sum += _icons.alpha[static_cast<size_t>(py) * _icons.width + px];
				}
			}
			int a = sum / (SAMPLES * SAMPLES);
			if (alpha ? a == 0 : a < 112) continue;
			SpriteLoader::CommonPixel &pixel = sprite.data[static_cast<size_t>(y) * size + x];
			pixel.m = 1; // Remapped to the colour of the surface when drawn.
			pixel.a = alpha ? static_cast<uint8_t>(a) : 0xFF;
		}
	}

	UniquePtrSpriteAllocator allocator;
	BlitterFactory::GetCurrentBlitter()->Encode(SpriteType::Font, collection, allocator);
	auto &slot = _icons.sprites[{icon, size}];
	slot = std::move(allocator.data);
	return reinterpret_cast<const Sprite *>(slot.get());
}

/**
 * Draw an icon of the mono sheet.
 * @param id The icon's id.
 * @param x Left edge.
 * @param y Top edge.
 * @param size Size in pixels (already scaled for the interface size).
 * @param colour The colour: the text token of the surface it sits on.
 * @return \c false when the icon doesn't exist (nothing is drawn): the caller draws its classic fallback.
 */
bool DrawMobileIcon(std::string_view id, int x, int y, int size, PixelColour colour)
{
	LoadMobileIcons();
	auto it = _icons.index.find(std::string(id));
	if (it == _icons.index.end() || size <= 0) return false;
	GfxBlitTintedSprite(GetMobileIconSprite(it->second, size), x, y, colour);
	return true;
}

/**
 * Draw an icon of the mono sheet centred in a rectangle.
 * @param id The icon's id.
 * @param r The rectangle.
 * @param size Size in pixels.
 * @param colour The colour.
 * @return \c false when the icon doesn't exist.
 */
bool DrawMobileIconCentred(std::string_view id, const Rect &r, int size, PixelColour colour)
{
	return DrawMobileIcon(id, CentreBounds(r.left, r.right + 1, size), CentreBounds(r.top, r.bottom + 1, size), size, colour);
}

/** Forget the encoded sprites (the interface size or the blitter changed). */
void ClearMobileIconCache()
{
	_icons.sprites.clear();
}
