/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file 32bpp_base.cpp Implementation of base for 32 bpp blitters. */

#include "../stdafx.h"
#include "32bpp_base.hpp"
#include "../core/math_func.hpp"
#include "common.hpp"

#include "../safeguards.h"

void *Blitter_32bppBase::MoveTo(void *video, int x, int y)
{
	return (uint32_t *)video + x + y * _screen.pitch;
}

void Blitter_32bppBase::SetPixel(void *video, int x, int y, PixelColour colour)
{
	*((Colour *)video + x + y * _screen.pitch) = LookupColourInPalette(colour.p);
}

void Blitter_32bppBase::DrawLine(void *video, int x, int y, int x2, int y2, int screen_width, int screen_height, PixelColour colour, int width, int dash)
{
	const Colour c = LookupColourInPalette(colour.p);
	this->DrawLineGeneric(x, y, x2, y2, screen_width, screen_height, width, dash, [=](int x, int y) {
		*((Colour *)video + x + y * _screen.pitch) = c;
	});
}

void Blitter_32bppBase::DrawRect(void *video, int width, int height, PixelColour colour)
{
	Colour colour32 = LookupColourInPalette(colour.p);

	do {
		Colour *dst = (Colour *)video;
		for (int i = width; i > 0; i--) {
			*dst = colour32;
			dst++;
		}
		video = (uint32_t *)video + _screen.pitch;
	} while (--height);
}

void Blitter_32bppBase::DrawRectRGBA(void *video, int width, int height, Colour colour)
{
	do {
		Colour *dst = (Colour *)video;
		for (int i = width; i > 0; i--) {
			*dst = ComposeColourRGBA(colour.r, colour.g, colour.b, colour.a, *dst);
			dst++;
		}
		video = (uint32_t *)video + _screen.pitch;
	} while (--height);
}

/**
 * Frosted Glass (round 9 design, 4.3 d): downsample 4x, two separable 3x3 box passes, upsample with bilinear
 * filtering, the tint blended in as each pixel is written. Each small row is widened once and shared by the output
 * rows between it and the next. Edges are clamped: pixels outside the rectangle are never read (they may already be
 * blurred). The fast blur (while the map moves; round 10 design, 9.1) downsamples 8x with one box pass: about the
 * same softness for a quarter of the work.
 */
bool Blitter_32bppBase::BlurRect(void *video, int width, int height, Colour tint, uint32_t *out, bool fast)
{
	const int F = fast ? 8 : 4;
	const int passes = fast ? 1 : 2;
	int sw = (width + F - 1) / F;
	int sh = (height + F - 1) / F;
	size_t n = static_cast<size_t>(sw) * sh;
	std::vector<uint16_t> planes(n * 4);
	uint16_t *pr = planes.data(), *pg = pr + n, *pb = pg + n, *tmp = pb + n;

	/* Downsample: the average of each F x F block; the fast blur averages every second pixel of it each way. */
	const int step = fast ? 2 : 1;
	for (int y = 0; y < sh; y++) {
		int ny = std::min(F, height - y * F);
		for (int x = 0; x < sw; x++) {
			int nx = std::min(F, width - x * F);
			uint32_t r = 0, g = 0, b = 0, count = 0;
			for (int dy = 0; dy < ny; dy += step) {
				const Colour *row = (const Colour *)video + static_cast<size_t>(y * F + dy) * _screen.pitch + x * F;
				for (int dx = 0; dx < nx; dx += step) {
					r += row[dx].r;
					g += row[dx].g;
					b += row[dx].b;
					count++;
				}
			}
			size_t i = static_cast<size_t>(y) * sw + x;
			pr[i] = r / count;
			pg[i] = g / count;
			pb[i] = b / count;
		}
	}

	/* Two separable 3-wide box passes per plane (x 21846 >> 16 divides by 3). */
	for (uint16_t *p : {pr, pg, pb}) {
		for (int pass = 0; pass < passes; pass++) {
			for (int y = 0; y < sh; y++) {
				const uint16_t *s = p + static_cast<size_t>(y) * sw;
				uint16_t *d = tmp + static_cast<size_t>(y) * sw;
				for (int x = 0; x < sw; x++) d[x] = (s[std::max(x - 1, 0)] + s[x] + s[std::min(x + 1, sw - 1)]) * 21846 >> 16;
			}
			for (int y = 0; y < sh; y++) {
				const uint16_t *a = tmp + static_cast<size_t>(std::max(y - 1, 0)) * sw;
				const uint16_t *b = tmp + static_cast<size_t>(y) * sw;
				const uint16_t *c = tmp + static_cast<size_t>(std::min(y + 1, sh - 1)) * sw;
				uint16_t *d = p + static_cast<size_t>(y) * sw;
				for (int x = 0; x < sw; x++) d[x] = (a[x] + b[x] + c[x]) * 21846 >> 16;
			}
		}
	}

	/* Upsample: widen two small rows, blend them for each output row, tint, write. */
	std::vector<int> cols(static_cast<size_t>(width) * 3);
	for (int x = 0; x < width; x++) {
		int fx = (x * 256 + 128) / F - 128;
		int x0 = Clamp(fx >> 8, 0, sw - 1);
		cols[x * 3] = x0;
		cols[x * 3 + 1] = std::min(x0 + 1, sw - 1);
		cols[x * 3 + 2] = fx < 0 ? 0 : (fx & 255);
	}
	std::vector<uint16_t> wide(static_cast<size_t>(width) * 6);
	uint16_t *slot[2] = {wide.data(), wide.data() + static_cast<size_t>(width) * 3};
	int slot_row[2] = {-1, -1};
	auto widen = [&](int sy, int s) {
		if (slot_row[s] == sy) return;
		slot_row[s] = sy;
		const uint16_t *r = pr + static_cast<size_t>(sy) * sw, *g = pg + static_cast<size_t>(sy) * sw, *b = pb + static_cast<size_t>(sy) * sw;
		uint16_t *o = slot[s];
		for (int x = 0; x < width; x++) {
			int a = cols[x * 3], c = cols[x * 3 + 1], wx = cols[x * 3 + 2];
			o[x] = (r[a] * (256 - wx) + r[c] * wx) >> 8;
			o[width + x] = (g[a] * (256 - wx) + g[c] * wx) >> 8;
			o[2 * width + x] = (b[a] * (256 - wx) + b[c] * wx) >> 8;
		}
	};
	const uint32_t keep = 256 - tint.a;
	const uint32_t tr = tint.r * tint.a, tg = tint.g * tint.a, tb = tint.b * tint.a;
	for (int y = 0; y < height; y++) {
		int fy = (y * 256 + 128) / F - 128;
		int y0 = Clamp(fy >> 8, 0, sh - 1);
		int y1 = std::min(y0 + 1, sh - 1);
		uint32_t w1 = fy < 0 ? 0 : (fy & 255);
		uint32_t w0 = 256 - w1;
		/* Slot 0 holds row y0, slot 1 row y1; moving down, the old y1 becomes the new y0. */
		if (slot_row[1] == y0 && slot_row[0] != y0) {
			std::swap(slot[0], slot[1]);
			std::swap(slot_row[0], slot_row[1]);
		}
		widen(y0, 0);
		widen(y1, 1);
		const uint16_t *ar = slot[0], *ag = ar + width, *ab = ag + width;
		const uint16_t *br = slot[1], *bg = br + width, *bb = bg + width;
		Colour *row = (Colour *)video + static_cast<size_t>(y) * _screen.pitch;
		uint32_t *out_row = out != nullptr ? out + static_cast<size_t>(y) * width : nullptr;
		for (int x = 0; x < width; x++) {
			uint32_t r = (((ar[x] * w0 + br[x] * w1) >> 8) * keep + tr) >> 8;
			uint32_t g = (((ag[x] * w0 + bg[x] * w1) >> 8) * keep + tg) >> 8;
			uint32_t b = (((ab[x] * w0 + bb[x] * w1) >> 8) * keep + tb) >> 8;
			row[x] = Colour(r, g, b);
			if (out_row != nullptr) out_row[x] = row[x].data;
		}
	}
	return true;
}

bool Blitter_32bppBase::WriteRGBA(void *video, const uint32_t *src, int width, int height, int src_pitch)
{
	for (int y = 0; y < height; y++) {
		std::copy_n(src + static_cast<size_t>(y) * src_pitch, width, (uint32_t *)video + static_cast<size_t>(y) * _screen.pitch);
	}
	return true;
}

void Blitter_32bppBase::CopyFromBuffer(void *video, const void *src, int width, int height)
{
	uint32_t *dst = (uint32_t *)video;
	const uint32_t *usrc = (const uint32_t *)src;

	for (; height > 0; height--) {
		std::copy_n(usrc, width, dst);
		usrc += width;
		dst += _screen.pitch;
	}
}

void Blitter_32bppBase::CopyToBuffer(const void *video, void *dst, int width, int height)
{
	uint32_t *udst = (uint32_t *)dst;
	const uint32_t *src = (const uint32_t *)video;

	for (; height > 0; height--) {
		std::copy_n(src, width, udst);
		src += _screen.pitch;
		udst += width;
	}
}

void Blitter_32bppBase::CopyImageToBuffer(const void *video, void *dst, int width, int height, int dst_pitch)
{
	uint32_t *udst = (uint32_t *)dst;
	const uint32_t *src = (const uint32_t *)video;

	for (; height > 0; height--) {
		std::copy_n(src, width, udst);
		src += _screen.pitch;
		udst += dst_pitch;
	}
}

void Blitter_32bppBase::ScrollBuffer(void *video, int &left, int &top, int &width, int &height, int scroll_x, int scroll_y)
{
	const uint32_t *src;
	uint32_t *dst;

	if (scroll_y > 0) {
		/* Calculate pointers */
		dst = (uint32_t *)video + left + (top + height - 1) * _screen.pitch;
		src = dst - scroll_y * _screen.pitch;

		/* Decrease height and increase top */
		top += scroll_y;
		height -= scroll_y;
		assert(height > 0);

		/* Adjust left & width */
		if (scroll_x >= 0) {
			dst += scroll_x;
			left += scroll_x;
			width -= scroll_x;
		} else {
			src -= scroll_x;
			width += scroll_x;
		}

		Blitter::MovePixels(src, dst, width, height, -_screen.pitch);
	} else {
		/* Calculate pointers */
		dst = (uint32_t *)video + left + top * _screen.pitch;
		src = dst - scroll_y * _screen.pitch;

		/* Decrease height. (scroll_y is <=0). */
		height += scroll_y;
		assert(height > 0);

		/* Adjust left & width */
		if (scroll_x >= 0) {
			dst += scroll_x;
			left += scroll_x;
			width -= scroll_x;
		} else {
			src -= scroll_x;
			width += scroll_x;
		}

		Blitter::MovePixels(src, dst, width, height, _screen.pitch);
	}
}

size_t Blitter_32bppBase::BufferSize(uint width, uint height)
{
	return sizeof(uint32_t) * width * height;
}

void Blitter_32bppBase::PaletteAnimate(const Palette &)
{
	/* By default, 32bpp doesn't have palette animation */
}

Blitter::PaletteAnimation Blitter_32bppBase::UsePaletteAnimation()
{
	return Blitter::PaletteAnimation::None;
}
