// Faster Frosted blur: flat arrays, shifts instead of divisions, precomputed column weights.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>
#include <algorithm>
struct Colour { uint8_t b, g, r, a; Colour() = default; Colour(uint r, uint g, uint b) : b(b), g(g), r(r), a(255) {} };
static int pitch;
static uint32_t tint_r = 0x12, tint_g = 0x18, tint_b = 0x20, tint_a = 159;
double tp[4];
void Blur(void *video, int width, int height)
{
	auto c0 = std::chrono::steady_clock::now();
	constexpr int F = 4;
	int sw = (width + F - 1) / F, sh = (height + F - 1) / F;
	/* Small image: 0x00RRGGBB-like packed per channel in separate planes of uint16. */
	std::vector<uint16_t> R(size_t(sw) * sh), G(R.size()), B(R.size()), T(R.size());
	for (int y = 0; y < sh; y++) {
		int ny = std::min(F, height - y * F);
		for (int x = 0; x < sw; x++) {
			int nx = std::min(F, width - x * F);
			uint32_t r = 0, g = 0, b = 0;
			for (int dy = 0; dy < ny; dy++) {
				const Colour *row = (const Colour *)video + size_t(y * F + dy) * pitch + x * F;
				for (int dx = 0; dx < nx; dx++) { r += row[dx].r; g += row[dx].g; b += row[dx].b; }
			}
			uint32_t n = nx * ny; size_t i = size_t(y) * sw + x;
			if (n == 16) { R[i] = r >> 4; G[i] = g >> 4; B[i] = b >> 4; } else { R[i] = r / n; G[i] = g / n; B[i] = b / n; }
		}
	}
	auto c1 = std::chrono::steady_clock::now();
	/* Two separable box passes (horizontal then vertical, 3 wide), per plane. */
	auto box = [&](std::vector<uint16_t> &P) {
		for (int pass = 0; pass < 2; pass++) {
			for (int y = 0; y < sh; y++) {
				const uint16_t *s = &P[size_t(y) * sw]; uint16_t *d = &T[size_t(y) * sw];
				for (int x = 0; x < sw; x++) d[x] = (s[std::max(x - 1, 0)] + s[x] + s[std::min(x + 1, sw - 1)]) * 21846 >> 16;
			}
			for (int y = 0; y < sh; y++) {
				const uint16_t *a = &T[size_t(std::max(y - 1, 0)) * sw], *b = &T[size_t(y) * sw], *c = &T[size_t(std::min(y + 1, sh - 1)) * sw];
				uint16_t *d = &P[size_t(y) * sw];
				for (int x = 0; x < sw; x++) d[x] = (a[x] + b[x] + c[x]) * 21846 >> 16;
			}
		}
	};
	box(R); box(G); box(B);
	auto c2 = std::chrono::steady_clock::now();
	/* Upsample: each small row is widened once (horizontal blend), then output rows blend two widened rows. */
	std::vector<int> cx0(width), cx1(width), cwx(width);
	for (int x = 0; x < width; x++) { int fx = (x * 256 + 128) / F - 128; int x0 = std::clamp(fx >> 8, 0, sw - 1); cx0[x] = x0; cx1[x] = std::min(x0 + 1, sw - 1); cwx[x] = fx < 0 ? 0 : (fx & 255); }
	std::vector<uint16_t> wide[2] = {std::vector<uint16_t>(size_t(width) * 3), std::vector<uint16_t>(size_t(width) * 3)};
	int wide_row[2] = {-1, -1};
	auto widen = [&](int sy, int slot) {
		if (wide_row[slot] == sy) return;
		wide_row[slot] = sy;
		const uint16_t *r = &R[size_t(sy) * sw], *g = &G[size_t(sy) * sw], *b = &B[size_t(sy) * sw];
		uint16_t *o = wide[slot].data();
		for (int x = 0; x < width; x++) {
			int a = cx0[x], c = cx1[x], wx = cwx[x];
			o[x] = (r[a] * (256 - wx) + r[c] * wx) >> 8;
			o[width + x] = (g[a] * (256 - wx) + g[c] * wx) >> 8;
			o[2 * width + x] = (b[a] * (256 - wx) + b[c] * wx) >> 8;
		}
	};
	for (int y = 0; y < height; y++) {
		int fy = (y * 256 + 128) / F - 128; int y0 = std::clamp(fy >> 8, 0, sh - 1), y1 = std::min(y0 + 1, sh - 1); int wy = fy < 0 ? 0 : (fy & 255);
		/* Keep slot 0 for y0 and slot 1 for y1, swapping when the window slides down. */
		if (wide_row[1] == y0 && wide_row[0] != y0) { std::swap(wide[0], wide[1]); std::swap(wide_row[0], wide_row[1]); }
		widen(y0, 0); widen(y1, 1);
		const uint16_t *a = wide[0].data(), *b = wide[1].data();
		uint32_t *row = (uint32_t *)video + size_t(y) * pitch;
		/* The tint folded in: out = blurred * (1 - alpha) + tint * alpha, alpha in 1/256. */
		const uint32_t keep = 256 - tint_a, tr = tint_r * tint_a, tg = tint_g * tint_a, tb = tint_b * tint_a;
		const uint32_t w0 = 256 - wy, w1 = wy;
		const uint16_t *ar = a, *ag = a + width, *ab = a + 2 * width, *br = b, *bg = b + width, *bb = b + 2 * width;
		for (int x = 0; x < width; x++) {
			uint32_t r = ((ar[x] * w0 + br[x] * w1) >> 8) * keep + tr;
			uint32_t g = ((ag[x] * w0 + bg[x] * w1) >> 8) * keep + tg;
			uint32_t bl = ((ab[x] * w0 + bb[x] * w1) >> 8) * keep + tb;
			row[x] = 0xFF000000u | (r >> 8) << 16 | (g >> 8) << 8 | (bl >> 8);
		}
	}
	auto c3 = std::chrono::steady_clock::now();
	tp[0] += std::chrono::duration<double, std::milli>(c1 - c0).count(); tp[1] += std::chrono::duration<double, std::milli>(c2 - c1).count(); tp[2] += std::chrono::duration<double, std::milli>(c3 - c2).count();
}
int main()
{
	pitch = 1222; int w = 1200, h = 1300;
	std::vector<Colour> screen(size_t(pitch) * 2714);
	for (size_t i = 0; i < screen.size(); i++) screen[i] = Colour(i * 7 % 256, i * 13 % 256, i * 29 % 256);
	auto t0 = std::chrono::steady_clock::now();
	for (int i = 0; i < 50; i++) Blur(screen.data(), w, h);
	double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 50;
	printf("%d x %d: %.2f ms per blur (down %.2f, box %.2f, up %.2f)\n", w, h, ms, tp[0] / 50, tp[1] / 50, tp[2] / 50);
}
