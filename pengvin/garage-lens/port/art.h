#pragma once
#include "standouts.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

constexpr int CW = 720, CH = 432;
constexpr int StageH = 322;

struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint32_t> px; // packed 0xAABBGGRR (RGBA8 little-endian)

    Image() = default;
    Image(int width, int height, uint32_t fill = 0)
        : w(width), h(height), px(static_cast<size_t>(width) * static_cast<size_t>(height), fill) {}

    uint32_t& at(int x, int y) noexcept { return px[static_cast<size_t>(y) * w + x]; }
    uint32_t at(int x, int y) const noexcept { return px[static_cast<size_t>(y) * w + x]; }
};

using Photo = std::shared_ptr<Image>;
using Pixels = std::vector<uint32_t>;

static inline uint32_t pack_rgba(int r, int g, int b, int a) noexcept {
    return (static_cast<uint32_t>(std::clamp(a, 0, 255)) << 24) |
           (static_cast<uint32_t>(std::clamp(b, 0, 255)) << 16) |
           (static_cast<uint32_t>(std::clamp(g, 0, 255)) << 8) |
           static_cast<uint32_t>(std::clamp(r, 0, 255));
}

static inline uint32_t blend_over(uint32_t dst, uint32_t src) noexcept {
    const unsigned sa = (src >> 24) & 255u;
    if (sa == 0u) return dst;
    if (sa == 255u) return src;
    const unsigned da = (dst >> 24) & 255u;
    const unsigned inv = 255u - sa;
    const unsigned out_a = sa + (da * inv + 127u) / 255u;
    if (out_a == 0u) return 0u;
    const unsigned sr = src & 255u, sg = (src >> 8) & 255u, sb = (src >> 16) & 255u;
    const unsigned dr = dst & 255u, dg = (dst >> 8) & 255u, db = (dst >> 16) & 255u;
    const unsigned r = (sr * sa + dr * da * inv / 255u) / out_a;
    const unsigned g = (sg * sa + dg * da * inv / 255u) / out_a;
    const unsigned b = (sb * sa + db * da * inv / 255u) / out_a;
    return pack_rgba(int(r), int(g), int(b), int(out_a));
}

using PngAllocFn = bool (*)(void* user, uint32_t w, uint32_t h, uint8_t** out_rgba);
using PngDecodeFn = bool (*)(const char* path, PngAllocFn alloc, void* user);

inline std::atomic<PngDecodeFn> g_png_decoder{nullptr};

static inline Photo loadPngFile(const fs::path& file) {
    const PngDecodeFn decode = g_png_decoder.load(std::memory_order_acquire);
    if (!decode) return {};
    Photo img;
    auto alloc = [](void* user, uint32_t w, uint32_t h, uint8_t** out_rgba) -> bool {
        if (!user || !out_rgba || w < 32u || h < 32u || w > 4096u || h > 4096u) return false;
        auto* slot = static_cast<Photo*>(user);
        *slot = std::make_shared<Image>(int(w), int(h), 0);
        *out_rgba = reinterpret_cast<uint8_t*>((*slot)->px.data());
        return true;
    };
    if (!decode(file.c_str(), alloc, &img)) return {};
    return img;
}

static inline Photo loadImageFromRoots(const std::vector<fs::path>& roots, const std::string& subdir, const std::string& id) {
    for (const auto& root : roots) {
        if (root.empty()) continue;
        fs::path file = subdir.empty() ? (root / (id + ".png")) : (root / subdir / (id + ".png"));
        if (fs::is_regular_file(file)) {
            if (auto img = loadPngFile(file)) return img;
        }
    }
    return {};
}

static inline uint32_t sample_bilinear(const Image& src, float fx, float fy, bool mirror_x = false) noexcept {
    auto wrap_coord = [](int v, int lim, bool mirror) noexcept {
        if (!mirror) return std::clamp(v, 0, lim - 1);
        if (lim <= 1) return 0;
        int period = lim * 2;
        v %= period;
        if (v < 0) v += period;
        return v < lim ? v : (period - 1 - v);
    };
    const int x0 = int(std::floor(fx));
    const int y0 = int(std::floor(fy));
    const float tx = fx - float(x0);
    const float ty = fy - float(y0);
    const int ix0 = wrap_coord(x0, src.w, mirror_x);
    const int ix1 = wrap_coord(x0 + 1, src.w, mirror_x);
    const int iy0 = std::clamp(y0, 0, src.h - 1);
    const int iy1 = std::clamp(y0 + 1, 0, src.h - 1);
    const uint32_t p00 = src.at(ix0, iy0), p10 = src.at(ix1, iy0);
    const uint32_t p01 = src.at(ix0, iy1), p11 = src.at(ix1, iy1);
    auto lerp_ch = [&](int shift) noexcept {
        float c00 = float((p00 >> shift) & 255u), c10 = float((p10 >> shift) & 255u);
        float c01 = float((p01 >> shift) & 255u), c11 = float((p11 >> shift) & 255u);
        float c0 = c00 + (c10 - c00) * tx;
        float c1 = c01 + (c11 - c01) * tx;
        return int(std::clamp(c0 + (c1 - c0) * ty + 0.5f, 0.f, 255.f));
    };
    return pack_rgba(lerp_ch(0), lerp_ch(8), lerp_ch(16), lerp_ch(24));
}

static inline void blit_scaled(Image& dst, int dx, int dy, int dw, int dh,
                               const Image& src, int sx, int sy, int sw, int sh,
                               bool blend = true, bool mirror_x = false) noexcept {
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    for (int j = 0; j < dh; ++j) {
        const int ty = dy + j;
        if (ty < 0 || ty >= dst.h) continue;
        const float fy = float(sy) + (float(j) + 0.5f) * float(sh) / float(dh) - 0.5f;
        for (int i = 0; i < dw; ++i) {
            const int tx = dx + i;
            if (tx < 0 || tx >= dst.w) continue;
            const float fx = float(sx) + (float(i) + 0.5f) * float(sw) / float(dw) - 0.5f;
            const uint32_t c = sample_bilinear(src, fx, fy, mirror_x);
            dst.at(tx, ty) = blend ? blend_over(dst.at(tx, ty), c) : c;
        }
    }
}

struct RectI { int x, y, w, h; };

static inline RectI visibleBounds(const Image& p) noexcept {
    int l = p.w, t = p.h, r = 0, b = 0;
    for (int y = 0; y < p.h; ++y) {
        for (int x = 0; x < p.w; ++x) {
            if ((p.at(x, y) >> 24) > 140u) {
                l = std::min(l, x); t = std::min(t, y);
                r = std::max(r, x); b = std::max(b, y);
            }
        }
    }
    if (r <= l || b <= t) return {0, 0, p.w, p.h};
    l = std::max(0, l - 3); t = std::max(0, t - 3);
    return {l, t, std::min(p.w, r + 4) - l, std::min(p.h, b + 4) - t};
}

// The stage is decoded once per preview worker.
struct Studio {
    Photo background;
    Photo badges;
};

static inline Studio loadStudio(const std::vector<fs::path>& roots) {
    auto sheet = loadImageFromRoots(roots, "", "badges");
    if (sheet && (sheet->w != 1944 || sheet->h != 1152)) sheet.reset();
    return {loadImageFromRoots(roots, "", "studio"), sheet};
}

static inline float sat(float f) noexcept { return std::clamp(f, 0.f, 1.f); }
static inline int ch8(float f) noexcept { return int(std::clamp(f + 0.5f, 0.f, 255.f)); }

static inline void showroom(Image& dst, const Image& pic, const Photo& studio) {
    if (studio) blit_scaled(dst, 0, 0, CW, StageH, *studio, 0, 0, studio->w, studio->h, false);
    const RectI src = visibleBounds(pic);
    const float k = std::min(642.f / float(src.w), 300.f / float(src.h));
    const int w = std::max(1, int(float(src.w) * k + 0.5f));
    const int h = std::max(1, int(float(src.h) * k + 0.5f));
    const int x = (CW - w) / 2, y = 314 - h;

    Image vehicle(w, h, 0);
    blit_scaled(vehicle, 0, 0, w, h, pic, src.x, src.y, src.w, src.h, false);

    std::vector<int> baseline(CW, 0);
    auto open = [&](int a, int b) noexcept {
        return (a < 0 || b < 0 || a >= w || b >= h) ? 1.f : 1.f - float(vehicle.at(a, b) >> 24) / 255.f;
    };
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            uint32_t& p = vehicle.at(i, j);
            const unsigned a = p >> 24;
            if (a < 45u) continue;
            if (a > 155u && x + i >= 0 && x + i < CW) baseline[x + i] = j + y;
            const float u = float(i) / float(w), v = float(j) / float(h), l = 1.f - u;
            float keyL = 0.f, keyR = 0.f;
            for (int d1 = 1; d1 <= 12; ++d1) {
                const float weight = 0.006f * float(13 - d1);
                keyL += weight * open(i - d1, j - d1 / 2);
                keyR += weight * open(i + d1, j - d1 / 2);
            }
            const float red = float(p & 255u), green = float((p >> 8) & 255u), blue = float((p >> 16) & 255u);
            const float light = (0.25f * red + 0.56f * green + 0.19f * blue) / 255.f;
            const float gleam = 0.22f + 0.78f * light;
            const float tintL = keyL * (0.32f + 0.68f * l) + 0.34f * l * l * gleam;
            const float tintR = keyR * (0.30f + 0.70f * u) + 0.42f * u * u * gleam;
            const float exposure = 0.81f + 0.27f * light - 0.09f * v - 0.31f * (l * l + u * u);
            float r = std::max(0.f, red * exposure - 4.f);
            float gc = std::max(0.f, green * exposure - 4.f);
            float bc = std::max(0.f, blue * exposure - 2.f);
            r += (255.f - r) * tintL * 0.95f;
            gc += (255.f - gc) * tintR * 0.83f;
            bc += (255.f - bc) * sat(tintR + tintL * 0.52f);
            p = pack_rgba(ch8(r), ch8(gc), ch8(bc), int(a));
        }
    }

    for (int i = 0; i < CW; ++i) {
        float sum = 0.f, weight = 0.f;
        for (int delta = -32; delta <= 32; ++delta) {
            if (i + delta < 0 || i + delta >= CW || baseline[i + delta] < 100) continue;
            const float q = 33.f - float(std::abs(delta));
            weight += q;
            sum += q * float(baseline[i + delta]);
        }
        const float edge = sum / std::max(weight, 1.f);
        for (int j = 0; j < StageH; ++j) {
            const float t = (float(j) - edge - 1.f) / ((j < edge) ? 25.f : 13.f);
            float shade = 0.93f * weight / 1089.f / (1.f + t * t);
            shade *= sat((float(j) - 73.f) / 79.f);
            const int sa = ch8(255.f * shade);
            if (sa > 0) dst.at(i, j) = blend_over(dst.at(i, j), pack_rgba(0, 0, 0, sa));
        }
    }

    blit_scaled(dst, x, y, w, h, vehicle, 0, 0, w, h, true);
}

#include "signature.h"

static inline Photo vehicleCard(const Car& car, const std::vector<fs::path>& roots, const Studio& studio,
                                bool prefer = true, bool* used = nullptr) {
    if (used) *used = false;
    if (auto e = cardEdition(car)) {
        if (prefer) {
            const int n = e->tile / 15, cell = e->tile % 15;
            auto sheet = loadImageFromRoots(roots, "standouts",
                                            std::string("atlas") + (n < 10 ? "0" : "") + std::to_string(n));
            if (sheet && sheet->w == 1448 && sheet->h == 1086) {
                const int x = cell % 3, y = cell / 3;
                const int x0 = x * 1448 / 3 + 2, x1 = (x + 1) * 1448 / 3 - 2;
                const int y0 = y * 1086 / 5 + 2, y1 = (y + 1) * 1086 / 5 - 2;
                auto pic = std::make_shared<Image>(508, 227, 0);
                blit_scaled(*pic, 0, 0, 508, 227, *sheet, x0, y0, x1 - x0, y1 - y0, false);
                if (used) *used = true;
                return Signature::render(car, pic, studio, true);
            }
        }
        auto base = named(e->base);
        return base ? vehicleCard(*base, roots, studio, prefer) : Signature::render(car, {}, studio, false);
    }
    const bool special = std::string_view(car.id) == "elegyventuras";
    if (prefer) {
        auto p = loadImageFromRoots(roots, "portraits", car.id);
        if (p && p->w == 508 && (p->h == 227 || p->h == 248)) {
            if (used) *used = true;
            return Signature::render(car, p, studio, true);
        }
    }
    auto p = loadImageFromRoots(roots, "images", car.id);
    if (p) return Signature::render(car, p, studio, false);
    if (special) {
        for (const auto& base : cars) {
            if (std::string_view(base.id) == "elegy")
                return vehicleCard(base, roots, studio, prefer, used);
        }
    }
    // Render a Signature nameplate card even when optional portrait assets are absent.
    return Signature::render(car, {}, studio, false);
}
