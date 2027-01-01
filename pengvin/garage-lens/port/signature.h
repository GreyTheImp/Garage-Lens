#pragma once
// Signature HUD renderer for Garage Lens 0.6.0 (pure C++ Linux port, 720 x 432 logical units).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace Signature {

inline uint32_t argb_to_rgba(uint32_t argb) noexcept {
    const int a = int((argb >> 24) & 255u);
    const int r = int((argb >> 16) & 255u);
    const int g = int((argb >> 8) & 255u);
    const int b = int(argb & 255u);
    return pack_rgba(r, g, b, a);
}

inline void tint(Image& img, uint32_t a_argb, uint32_t b_argb, float start, float end) noexcept {
    const int y0 = std::max(0, int(std::floor(start)));
    const int y1 = std::min(img.h, int(std::ceil(end)));
    const float span = std::max(1e-4f, end - start);
    const int aa = int((a_argb >> 24) & 255u), ar = int((a_argb >> 16) & 255u),
              ag = int((a_argb >> 8) & 255u), ab = int(a_argb & 255u);
    const int ba = int((b_argb >> 24) & 255u), br = int((b_argb >> 16) & 255u),
              bg = int((b_argb >> 8) & 255u), bb = int(b_argb & 255u);
    for (int y = y0; y < y1; ++y) {
        float t = std::clamp((float(y) + 0.5f - start) / span, 0.f, 1.f);
        t = t * t * (3.f - 2.f * t);
        const int a = int(float(aa) * (1.f - t) + float(ba) * t + 0.5f);
        if (a <= 0) continue;
        const int r = int(float(ar) * (1.f - t) + float(br) * t + 0.5f);
        const int g = int(float(ag) * (1.f - t) + float(bg) * t + 0.5f);
        const int b = int(float(ab) * (1.f - t) + float(bb) * t + 0.5f);
        const uint32_t col = pack_rgba(r, g, b, a);
        for (int x = 0; x < img.w; ++x)
            img.at(x, y) = blend_over(img.at(x, y), col);
    }
}

inline void drawLineVertical(Image& img, uint32_t argb, float width, float x, float y1, float y2) noexcept {
    const int base_a = int((argb >> 24) & 255u);
    const int r = int((argb >> 16) & 255u);
    const int g = int((argb >> 8) & 255u);
    const int b = int(argb & 255u);
    const float half_w = width * 0.5f;
    const int ix0 = std::max(0, int(std::floor(x - half_w - 1.f)));
    const int ix1 = std::min(img.w - 1, int(std::ceil(x + half_w + 1.f)));
    const int iy0 = std::max(0, int(std::floor(y1 - 1.f)));
    const int iy1 = std::min(img.h - 1, int(std::ceil(y2 + 1.f)));
    for (int py = iy0; py <= iy1; ++py) {
        const float cy = std::clamp(std::min(float(py + 1), y2) - std::max(float(py), y1), 0.f, 1.f);
        if (cy <= 0.f) continue;
        for (int px = ix0; px <= ix1; ++px) {
            const float cx = std::clamp(std::min(float(px + 1), x + half_w) - std::max(float(px), x - half_w), 0.f, 1.f);
            const int a = int(float(base_a) * cx * cy + 0.5f);
            if (a > 0) img.at(px, py) = blend_over(img.at(px, py), pack_rgba(r, g, b, a));
        }
    }
}

// Only use model-year prefixes present in Garage Lens data.
inline int catalogYear(std::string_view name) noexcept {
    if (name.size() < 5 || name[0] != '\'' || name[3] != ' ' ||
        name[1] < '0' || name[1] > '9' || name[2] < '0' || name[2] > '9')
        return 0;
    const int yy = 10 * (name[1] - '0') + (name[2] - '0');
    // Model-year ranges in this catalog are '07 to '20 and '32 to '99.
    if (yy >= 32) return 1900 + yy;
    if (yy <= 20) return 2000 + yy;
    return 0;
}

inline int modelYear(const Car& car) noexcept {
    if (int y = catalogYear(car.name)) return y;
    const Car* base = nullptr;
    if (auto edition = cardEdition(car)) base = named(edition->base);
    else if (std::string_view(car.id) == "elegyventuras") base = named("elegy");
    return base ? catalogYear(base->name) : 0;
}

inline std::string maker(const Car& car) {
    const Car* model = &car;
    if (auto e = cardEdition(car)) model = named(e->base);
    if (!model || std::string_view(model->id) == "voyager") return {};
    std::string_view full = model->full;
    if (catalogYear(full)) full.remove_prefix(4);
    if (full == model->name || full.find(' ') == std::string_view::npos) return {};
    auto first = full.substr(0, full.find(' '));
    if (first == "Ubermacht") return "\xC3\x9C""BERMACHT";
    std::string make(first.begin(), first.end());
    for (auto& ch : make)
        if (ch >= 'a' && ch <= 'z') ch = char(ch - 32);
    return make;
}

// Index into the 6 x 6 sheet (1944 x 1152, cells 324 x 192). Western is the motorcycle manufacturer.
inline constexpr std::string_view marks[] = {
    "ALBANY",
    "ANNIS", "BENEFACTOR", "BF", "BRAVADO", "BRUTE", "BUCKINGHAM",
    "CANIS", "CLASSIQUE", "COIL", "DECLASSE", "DINKA", "DUNDREARY",
    "EMPEROR", "FATHOM", "GROTTI", "IMPONTE", "INVETERO", "KARIN",
    "LCC", "MAIBATSU", "MAMMOTH", "MTL", "NAGASAKI", "OBEY",
    "OCELOT", "PEGASSI", "PFISTER", "PRINCIPE", "PROGEN", "SCHYSTER", "TRUFFADE",
    "\xC3\x9C""BERMACHT", "VAPID", "WESTERN", "WILLARD"
};

inline int badgeIndex(std::string_view make) noexcept {
    for (int i = 0; i < int(std::size(marks)); ++i)
        if (marks[i] == make) return i;
    return -1;
}

inline bool insideGallivanter(float lx, float ly) noexcept {
    if (lx < 0.f || lx > 78.f || ly < 0.f || ly > 54.f) return false;
    // Outer rounded corners (radius 10 at TL, BL, BR; sharp at TR).
    if (lx < 10.f && ly < 10.f) {
        const float dx = lx - 10.f, dy = ly - 10.f;
        if (dx * dx + dy * dy > 100.f) return false;
    } else if (lx < 10.f && ly > 44.f) {
        const float dx = lx - 10.f, dy = ly - 44.f;
        if (dx * dx + dy * dy > 100.f) return false;
    } else if (lx > 68.f && ly > 44.f) {
        const float dx = lx - 68.f, dy = ly - 44.f;
        if (dx * dx + dy * dy > 100.f) return false;
    }
    // Top bar, left bar, bottom bar, right lower stem, middle crossbar.
    if (ly <= 12.f || lx <= 12.f || ly >= 42.f) return true;
    if (lx >= 66.f && ly >= 21.f) return true;
    if (lx >= 51.f && ly >= 21.f && ly <= 32.f) return true;
    // Inner left fillets (radius 4 centered at (16, 16) and (16, 38)).
    if (lx < 16.f && ly < 16.f) {
        const float dx = lx - 16.f, dy = ly - 16.f;
        return dx * dx + dy * dy >= 16.f;
    }
    if (lx < 16.f && ly > 38.f) {
        const float dx = lx - 16.f, dy = ly - 38.f;
        return dx * dx + dy * dy >= 16.f;
    }
    return false;
}

inline void drawGallivanter(Image& img, float right, float centerY) noexcept {
    const float ox = right - 78.f, oy = centerY - 27.f;
    const int x0 = std::max(0, int(std::floor(ox)));
    const int x1 = std::min(img.w - 1, int(std::ceil(ox + 78.f)));
    const int y0 = std::max(0, int(std::floor(oy)));
    const int y1 = std::min(img.h - 1, int(std::ceil(oy + 54.f)));
    for (int py = y0; py <= y1; ++py) {
        const float t = std::clamp((float(py) + 0.5f - oy + 1.f) / 56.f, 0.f, 1.f);
        const int r = int(252.f * (1.f - t) + 210.f * t + 0.5f);
        const int g = int(230.f * (1.f - t) + 185.f * t + 0.5f);
        const int b = int(193.f * (1.f - t) + 142.f * t + 0.5f);
        for (int px = x0; px <= x1; ++px) {
            int hits = 0;
            for (int sy = 0; sy < 4; ++sy) {
                const float ly = (float(py) + (float(sy) + 0.5f) * 0.25f) - oy;
                for (int sx = 0; sx < 4; ++sx) {
                    const float lx = (float(px) + (float(sx) + 0.5f) * 0.25f) - ox;
                    if (insideGallivanter(lx, ly)) ++hits;
                }
            }
            if (hits > 0) {
                const int a = (hits * 255 + 8) / 16;
                img.at(px, py) = blend_over(img.at(px, py), pack_rgba(r, g, b, a));
            }
        }
    }
}

inline bool manufacturer(Image& img, std::string_view make, const Photo& marksImage) noexcept {
    constexpr float right = 682.f, centerY = 363.f;
    if (make == "GALLIVANTER") {
        drawGallivanter(img, right, centerY);
        return true;
    }
    const int index = badgeIndex(make);
    if (!marksImage || index < 0) return false;
    const int sx0 = 324 * (index % 6);
    const int sy0 = 192 * (index / 6);
    if (sx0 + 324 > marksImage->w || sy0 + 192 > marksImage->h) return false;
    // Exact 3x3 premultiplied box filter from 324x192 -> 108x64 at (574, 331).
    for (int dy = 0; dy < 64; ++dy) {
        const int ty = 331 + dy;
        if (ty < 0 || ty >= img.h) continue;
        for (int dx = 0; dx < 108; ++dx) {
            const int tx = 574 + dx;
            if (tx < 0 || tx >= img.w) continue;
            unsigned sum_a = 0, sum_r = 0, sum_g = 0, sum_b = 0;
            for (int ky = 0; ky < 3; ++ky) {
                for (int kx = 0; kx < 3; ++kx) {
                    const uint32_t p = marksImage->at(sx0 + dx * 3 + kx, sy0 + dy * 3 + ky);
                    const unsigned a = (p >> 24) & 255u;
                    sum_a += a;
                    sum_r += (p & 255u) * a;
                    sum_g += ((p >> 8) & 255u) * a;
                    sum_b += ((p >> 16) & 255u) * a;
                }
            }
            if (sum_a == 0u) continue;
            const int a = int((sum_a + 4u) / 9u);
            const int r = int((sum_r + sum_a / 2u) / sum_a);
            const int g = int((sum_g + sum_a / 2u) / sum_a);
            const int b = int((sum_b + sum_a / 2u) / sum_a);
            img.at(tx, ty) = blend_over(img.at(tx, ty), pack_rgba(r, g, b, a));
        }
    }
    return true;
}

// Proportional 5x9 glyph bitmap (rows 0..1 diacritic/cap accent, rows 2..8 cap height 7, row 9..10 descender).
struct Glyph {
    uint32_t cp;
    uint8_t width; // active columns in bits (width-1)..0
    uint8_t rows[11];
};

inline const Glyph* findGlyph(uint32_t cp) noexcept {
    // Normalize lowercase umlaut and smart apostrophe.
    if (cp == 0x2019u || cp == 0x2018u) cp = '\'';
    if (cp == 0x00FCu) cp = 0x00DCu;
    static constexpr Glyph kGlyphs[] = {
        {'A',5,{0,0,0x0E,0x11,0x11,0x1F,0x11,0x11,0x11,0,0}},
        {'B',5,{0,0,0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E,0,0}},
        {'C',5,{0,0,0x0E,0x11,0x10,0x10,0x10,0x11,0x0E,0,0}},
        {'D',5,{0,0,0x1C,0x12,0x11,0x11,0x11,0x12,0x1C,0,0}},
        {'E',5,{0,0,0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F,0,0}},
        {'F',5,{0,0,0x1F,0x10,0x10,0x1E,0x10,0x10,0x10,0,0}},
        {'G',5,{0,0,0x0E,0x11,0x10,0x17,0x11,0x11,0x0F,0,0}},
        {'H',5,{0,0,0x11,0x11,0x11,0x1F,0x11,0x11,0x11,0,0}},
        {'I',3,{0,0,0x07,0x02,0x02,0x02,0x02,0x02,0x07,0,0}},
        {'J',5,{0,0,0x07,0x02,0x02,0x02,0x12,0x12,0x0C,0,0}},
        {'K',5,{0,0,0x11,0x12,0x14,0x18,0x14,0x12,0x11,0,0}},
        {'L',5,{0,0,0x10,0x10,0x10,0x10,0x10,0x10,0x1F,0,0}},
        {'M',5,{0,0,0x11,0x1B,0x15,0x15,0x11,0x11,0x11,0,0}},
        {'N',5,{0,0,0x11,0x19,0x15,0x13,0x11,0x11,0x11,0,0}},
        {'O',5,{0,0,0x0E,0x11,0x11,0x11,0x11,0x11,0x0E,0,0}},
        {'P',5,{0,0,0x1E,0x11,0x11,0x1E,0x10,0x10,0x10,0,0}},
        {'Q',5,{0,0,0x0E,0x11,0x11,0x11,0x15,0x12,0x0D,0,0}},
        {'R',5,{0,0,0x1E,0x11,0x11,0x1E,0x14,0x12,0x11,0,0}},
        {'S',5,{0,0,0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E,0,0}},
        {'T',5,{0,0,0x1F,0x04,0x04,0x04,0x04,0x04,0x04,0,0}},
        {'U',5,{0,0,0x11,0x11,0x11,0x11,0x11,0x11,0x0E,0,0}},
        {'V',5,{0,0,0x11,0x11,0x11,0x11,0x11,0x0A,0x04,0,0}},
        {'W',5,{0,0,0x11,0x11,0x11,0x15,0x15,0x1B,0x11,0,0}},
        {'X',5,{0,0,0x11,0x11,0x0A,0x04,0x0A,0x11,0x11,0,0}},
        {'Y',5,{0,0,0x11,0x11,0x0A,0x04,0x04,0x04,0x04,0,0}},
        {'Z',5,{0,0,0x1F,0x01,0x02,0x04,0x08,0x10,0x1F,0,0}},
        {0x00DCu,5,{0x0A,0,0x11,0x11,0x11,0x11,0x11,0x11,0x0E,0,0}}, // Ü
        {'a',5,{0,0,0,0,0x0E,0x01,0x0F,0x11,0x0F,0,0}},
        {'b',5,{0,0,0x10,0x10,0x1E,0x11,0x11,0x11,0x1E,0,0}},
        {'c',5,{0,0,0,0,0x0E,0x11,0x10,0x11,0x0E,0,0}},
        {'d',5,{0,0,0x01,0x01,0x0F,0x11,0x11,0x11,0x0F,0,0}},
        {'e',5,{0,0,0,0,0x0E,0x11,0x1F,0x10,0x0E,0,0}},
        {'f',4,{0,0,0x03,0x04,0x0E,0x04,0x04,0x04,0x04,0,0}},
        {'g',5,{0,0,0,0,0x0F,0x11,0x11,0x0F,0x01,0x11,0x0E}},
        {'h',5,{0,0,0x10,0x10,0x1E,0x11,0x11,0x11,0x11,0,0}},
        {'i',2,{0,0,0x01,0,0x03,0x01,0x01,0x01,0x01,0,0}},
        {'j',3,{0,0,0x01,0,0x03,0x01,0x01,0x01,0x01,0x05,0x02}},
        {'k',4,{0,0,0x08,0x08,0x09,0x0A,0x0C,0x0A,0x09,0,0}},
        {'l',2,{0,0,0x03,0x01,0x01,0x01,0x01,0x01,0x01,0,0}},
        {'m',5,{0,0,0,0,0x1A,0x15,0x15,0x15,0x15,0,0}},
        {'n',5,{0,0,0,0,0x1E,0x11,0x11,0x11,0x11,0,0}},
        {'o',5,{0,0,0,0,0x0E,0x11,0x11,0x11,0x0E,0,0}},
        {'p',5,{0,0,0,0,0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
        {'q',5,{0,0,0,0,0x0F,0x11,0x11,0x0F,0x01,0x01,0x01}},
        {'r',4,{0,0,0,0,0x0B,0x0C,0x08,0x08,0x08,0,0}},
        {'s',5,{0,0,0,0,0x0F,0x10,0x0E,0x01,0x1E,0,0}},
        {'t',4,{0,0,0x04,0x04,0x0E,0x04,0x04,0x05,0x02,0,0}},
        {'u',5,{0,0,0,0,0x11,0x11,0x11,0x11,0x0F,0,0}},
        {'v',5,{0,0,0,0,0x11,0x11,0x11,0x0A,0x04,0,0}},
        {'w',5,{0,0,0,0,0x11,0x11,0x15,0x15,0x0A,0,0}},
        {'x',5,{0,0,0,0,0x11,0x0A,0x04,0x0A,0x11,0,0}},
        {'y',5,{0,0,0,0,0x11,0x11,0x11,0x0F,0x01,0x11,0x0E}},
        {'z',5,{0,0,0,0,0x1F,0x02,0x04,0x08,0x1F,0,0}},
        {'0',5,{0,0,0x0E,0x11,0x13,0x15,0x19,0x11,0x0E,0,0}},
        {'1',4,{0,0,0x02,0x06,0x02,0x02,0x02,0x02,0x07,0,0}},
        {'2',5,{0,0,0x0E,0x11,0x01,0x06,0x08,0x10,0x1F,0,0}},
        {'3',5,{0,0,0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E,0,0}},
        {'4',5,{0,0,0x02,0x06,0x0A,0x12,0x1F,0x02,0x02,0,0}},
        {'5',5,{0,0,0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E,0,0}},
        {'6',5,{0,0,0x0E,0x10,0x1E,0x11,0x11,0x11,0x0E,0,0}},
        {'7',5,{0,0,0x1F,0x01,0x02,0x04,0x08,0x08,0x08,0,0}},
        {'8',5,{0,0,0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E,0,0}},
        {'9',5,{0,0,0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C,0,0}},
        {'-',4,{0,0,0,0,0,0x0F,0,0,0,0,0}},
        {'.',2,{0,0,0,0,0,0,0,0x03,0x03,0,0}},
        {',',2,{0,0,0,0,0,0,0,0x03,0x01,0x02,0}},
        {'/',5,{0,0,0x01,0x01,0x02,0x04,0x08,0x10,0x10,0,0}},
        {'\'',2,{0,0,0x03,0x03,0x02,0,0,0,0,0,0}},
        {'&',5,{0,0,0x0C,0x12,0x14,0x08,0x15,0x12,0x0D,0,0}},
        {'(',3,{0,0,0x01,0x02,0x04,0x04,0x04,0x02,0x01,0,0}},
        {')',3,{0,0,0x04,0x02,0x01,0x01,0x01,0x02,0x04,0,0}},
        {'+',5,{0,0,0,0x04,0x04,0x1F,0x04,0x04,0,0,0}},
        {':',2,{0,0,0,0x03,0x03,0,0,0x03,0x03,0,0}},
        {'!',2,{0,0,0x03,0x03,0x03,0x03,0x03,0,0x03,0,0}},
    };
    for (const auto& g : kGlyphs)
        if (g.cp == cp) return &g;
    return nullptr;
}

inline std::vector<uint32_t> decodeUtf8(std::string_view s) {
    std::vector<uint32_t> out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const uint8_t c = static_cast<uint8_t>(s[i]);
        if (c < 0x80u) {
            out.push_back(c);
            ++i;
        } else if ((c & 0xE0u) == 0xC0u && i + 1 < s.size()) {
            out.push_back(((uint32_t(c & 0x1Fu) << 6) | uint32_t(static_cast<uint8_t>(s[i + 1]) & 0x3Fu)));
            i += 2;
        } else if ((c & 0xF0u) == 0xE0u && i + 2 < s.size()) {
            out.push_back((uint32_t(c & 0x0Fu) << 12) |
                          (uint32_t(static_cast<uint8_t>(s[i + 1]) & 0x3Fu) << 6) |
                          uint32_t(static_cast<uint8_t>(s[i + 2]) & 0x3Fu));
            i += 3;
        } else {
            ++i;
        }
    }
    return out;
}

inline float sampleGlyph(const Glyph& g, float u, float v) noexcept {
    // Bilinear sample over the padded glyph grid for smooth antialiased scaling.
    auto bit = [&](int gx, int gy) noexcept -> float {
        if (gx < 0 || gx >= int(g.width) || gy < 0 || gy >= 11) return 0.f;
        return (g.rows[gy] & (1u << (int(g.width) - 1 - gx))) ? 1.f : 0.f;
    };
    const int x0 = int(std::floor(u)), y0 = int(std::floor(v));
    const float tx = u - float(x0), ty = v - float(y0);
    const float c0 = bit(x0, y0) * (1.f - tx) + bit(x0 + 1, y0) * tx;
    const float c1 = bit(x0, y0 + 1) * (1.f - tx) + bit(x0 + 1, y0 + 1) * tx;
    const float val = c0 * (1.f - ty) + c1 * ty;
    return std::clamp((val - 0.34f) * 3.1f, 0.f, 1.f);
}

inline float drawLabel(Image& img, std::string_view text, float x, float cy, float maxW,
                       float fontSize, float spacing, uint32_t argb) {
    const auto cps = decodeUtf8(text);
    if (cps.empty()) return 0.f;
    // Cap height is 7 glyph units (~0.72 * fontSize, matching Segoe UI proportions).
    const float capH = fontSize * 0.72f;
    const float unit = capH / 7.f;
    const float baseGap = std::max(0.5f, unit * 1.15f + spacing * 0.55f);
    const float spaceW = unit * 3.2f + std::max(0.f, spacing * 0.55f);

    float totalW = 0.f;
    for (size_t i = 0; i < cps.size(); ++i) {
        if (cps[i] == ' ') {
            totalW += spaceW;
        } else if (const Glyph* g = findGlyph(cps[i])) {
            totalW += float(g->width) * unit;
            if (i + 1 < cps.size() && cps[i + 1] != ' ') totalW += baseGap;
        }
    }
    if (totalW <= 0.f) return 0.f;
    const float k = std::min(1.f, maxW / totalW);
    const float su = unit * k;
    const float gap = baseGap * k;
    const float spW = spaceW * k;
    // Center the cap-height rows [2..9) vertically on cy.
    const float topY = cy - (7.f * su) * 0.5f - 2.f * su;

    const int base_a = int((argb >> 24) & 255u);
    const int r = int((argb >> 16) & 255u);
    const int g_col = int((argb >> 8) & 255u);
    const int b = int(argb & 255u);

    float cx = x;
    for (size_t i = 0; i < cps.size(); ++i) {
        if (cps[i] == ' ') {
            cx += spW;
            continue;
        }
        const Glyph* gl = findGlyph(cps[i]);
        if (!gl) continue;
        const float gw = float(gl->width) * su;
        const int ix0 = std::max(0, int(std::floor(cx - 1.f)));
        const int ix1 = std::min(img.w - 1, int(std::ceil(cx + gw + 1.f)));
        const int iy0 = std::max(0, int(std::floor(topY - 1.f)));
        const int iy1 = std::min(img.h - 1, int(std::ceil(topY + 11.f * su + 1.f)));
        for (int py = iy0; py <= iy1; ++py) {
            const float gv = (float(py) + 0.5f - topY) / su - 0.5f;
            for (int px = ix0; px <= ix1; ++px) {
                const float gu = (float(px) + 0.5f - cx) / su - 0.5f;
                const float cov = sampleGlyph(*gl, gu, gv);
                if (cov > 0.01f) {
                    const int a = int(float(base_a) * cov + 0.5f);
                    if (a > 0) img.at(px, py) = blend_over(img.at(px, py), pack_rgba(r, g_col, b, a));
                }
            }
        }
        cx += gw;
        if (i + 1 < cps.size() && cps[i + 1] != ' ') cx += gap;
    }
    return k * totalW;
}

inline void typeset(Image& img, const Car& car, const Photo& badges) {
    const auto make = maker(car);
    std::string name(car.name);
    if (make.empty()) {
        drawLabel(img, name, 34.f, 363.f, 648.f, 51.f, -0.8f, 0xfffaf8f5u);
        return;
    }
    const int year = modelYear(car);
    if (year && catalogYear(car.name)) name.erase(0, 4);
    const float brandWidth = drawLabel(img, make, 36.f, 335.f, year ? 401.f : 501.f, 19.f, 4.3f, 0xffe4cca4u);
    if (year) {
        const float end = 36.f + brandWidth;
        drawLineVertical(img, 0xc7e4cca4u, 1.5f, end + 18.f, 326.5f, 343.5f);
        drawLabel(img, std::to_string(year), end + 36.f, 335.f, 76.f, 20.f, 2.0f, 0xffe4cca4u);
    }
    const bool withBadge = manufacturer(img, make, badges);
    const float available = withBadge ? 510.f : 648.f;
    drawLabel(img, name, 34.f, 381.f, available, 51.f, -0.8f, 0xfffaf8f5u);
}

inline void applySignatureFrame(Image& img) noexcept {
    // Rounded rectangle contour (1, 1, 718, 430) radius 24 with smooth AA clip and 1.25px brass rim 0x9ce0caaa.
    constexpr float left = 1.f, top = 1.f, right = 719.f, bottom = 431.f, r = 24.f;
    constexpr float rim_half = 0.625f;
    const uint32_t rim_rgba = argb_to_rgba(0x9ce0caaau);
    const int rim_r = int(rim_rgba & 255u), rim_g = int((rim_rgba >> 8) & 255u),
              rim_b = int((rim_rgba >> 16) & 255u), rim_a = int((rim_rgba >> 24) & 255u);
    for (int y = 0; y < img.h; ++y) {
        const float py = float(y) + 0.5f;
        float dy = 0.f;
        if (py < top + r) dy = (top + r) - py;
        else if (py > bottom - r) dy = py - (bottom - r);
        for (int x = 0; x < img.w; ++x) {
            const float px = float(x) + 0.5f;
            float dx = 0.f;
            if (px < left + r) dx = (left + r) - px;
            else if (px > right - r) dx = px - (right - r);
            const float dist = (dx > 0.f && dy > 0.f) ? std::sqrt(dx * dx + dy * dy) - r
                                                      : std::max(dx, dy) - r;
            const float fill_cov = std::clamp(0.5f - dist, 0.f, 1.f);
            uint32_t px_col = img.at(x, y);
            if (fill_cov <= 0.f) {
                px_col = 0u;
            } else if (fill_cov < 1.f) {
                const int a = int(float((px_col >> 24) & 255u) * fill_cov + 0.5f);
                px_col = (px_col & 0x00FFFFFFu) | (static_cast<uint32_t>(a) << 24);
            }
            const float rim_cov = std::clamp(rim_half + 0.5f - std::abs(dist), 0.f, 1.f);
            if (rim_cov > 0.f) {
                const int ra = int(float(rim_a) * rim_cov + 0.5f);
                if (ra > 0) px_col = blend_over(px_col, pack_rgba(rim_r, rim_g, rim_b, ra));
            }
            img.at(x, y) = px_col;
        }
    }
}

inline Photo render(const Car& car, const Photo& photo, const Studio& studio, bool portrait) {
    const uint32_t under = argb_to_rgba(0xff17181au);
    auto out = std::make_shared<Image>(CW, CH, under);
    if (photo) {
        if (portrait) {
            // Preserve the whole roofline and tires when a tall portrait needs side margins.
            const int side = std::max(0, (CW * photo->h / StageH - photo->w) / 2);
            blit_scaled(*out, 0, 0, CW, StageH, *photo, -side, 0, photo->w + 2 * side, photo->h, false, true);
            const int refl_y = std::max(0, photo->h - 4);
            const int refl_h = std::max(1, std::min(3, photo->h - refl_y));
            blit_scaled(*out, 0, StageH, CW, 45, *photo, -side, refl_y, photo->w + 2 * side, refl_h, false, true);
        } else {
            showroom(*out, *photo, studio.background);
        }
    } else if (studio.background) {
        blit_scaled(*out, 0, 0, CW, StageH, *studio.background, 0, 0, studio.background->w, studio.background->h, false);
    }
    tint(*out, 0x001a1b1du, 0xff17181au, 223.f, 366.f);
    for (int y = 364; y < CH; ++y)
        for (int x = 0; x < CW; ++x)
            out->at(x, y) = under;
    tint(*out, 0x0017181au, 0xff101114u, 344.f, 432.f);
    typeset(*out, car, studio.badges);
    applySignatureFrame(*out);
    return out;
}

} // namespace Signature
