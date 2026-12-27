// The photo of a car, worked out from what the game draws before any light: colour, relief, gloss, mirror colour and clear coat of every pixel. Our own
// studio: four soft lamps, a pale grey room and a floor with the shadow of the car. No game calls in here: tested outside the game with recorded layers.
// Coordinates: the car's nose points to +y, its visible side to +x. In the room the nose points to +x (to the left of the picture, like the portraits):
// x and y are exchanged when a layer is read (Shot::swapped).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <random>
#include <vector>

namespace studio {
struct Plane {  // one layer, 4 bytes a pixel
    std::vector<uint32_t> px;
    int w = 0, h = 0;
    uint32_t at(int x, int y) const { return px[static_cast<size_t>(y) * w + x]; }
    bool fits(const Plane& o) const { return w == o.w && h == o.h && px.size() == static_cast<size_t>(w) * h && o.px.size() == px.size() && !px.empty(); }
};
struct Shot {
    Plane paint, relief, mirror, object, coat, empty;  // the game's layers 1, 2, 3, 4 and 6, and layer 1 of the empty room
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;                 // where the car is
    float angle = 36, scale = 1;                        // of the camera
    float wide = 2, length = 4.5f, high = 1.4f;         // the car, metres
    bool swapped = true;
};
struct Picture { int w = 0, h = 0; std::vector<uint32_t> px; const char* why = nullptr; };  // 0xAARRGGBB

// How the studio looks. coat: how much of the lamps the clear coat mirrors, seen straight; gleam: how bright they are in it; body: the light on the paint;
// haze: the soft glance of the paint below the coat; back, floor: the room; car: exposure; rich: colour; hue: how much of the colour's own hue the contrast leaves alone
// (at 0 an olive green turns plain green); deep: contrast; room: how much of the walls and the floor the clear coat mirrors (it lies on the colours like a veil);
// metal: the shine in the colour of the paint; strips: the narrow lights.
struct Look { float coat = .06f, gleam = 2, body = 1.5f, haze = .5f, back = .72f, car = 1.5f, rich = 1.08f, hue = .6f, deep = .4f, room = .35f, metal = 1.9f, strips = 1.3f; };
inline Look look;

struct V { float x = 0, y = 0, z = 0; };
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V unit(V a) { return a * (1 / (std::sqrt(dot(a, a)) + 1e-9f)); }
inline float clamp01(float x) { return x < 0 ? 0.f : x > 1 ? 1.f : x; }
inline float step(float a, float b, float x) { const float t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline float linear(float c) { return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); }
inline float encoded(float c) { c = clamp01(c); return c <= .0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - .055f; }
inline float sq(float x) { return x * x; }
inline float pow5(float x) { return x * x * x * x * x; }

// A surface direction, 12 bits each way, folded onto an octahedron.
inline V direction(uint32_t v, bool swapped) {
    float a = (v >> 8 & 4095) / 4095.f * 2 - 1, b = (v >> 20) / 4095.f * 2 - 1;
    const float z = 1 - std::fabs(a) - std::fabs(b), t = (std::max)(-z, 0.f);
    a -= a >= 0 ? t : -t, b -= b >= 0 ? t : -t;
    return unit(swapped ? V{b, a, z} : V{a, b, z});
}

struct Lamp { V at, u, v; float a, b, light; };
inline const Lamp kLamps[4] = {
    {{-.2f, .2f, 4.2f}, {1, 0, 0}, {0, 1, 0}, .75f, 3.0f, 5.5f},   // above, along the car
    {{5.0f, -1.6f, 2.5f}, {0, 1, 0}, {0, 0, 1}, 3.0f, .42f, 2.6f},  // the visible side
    {{.6f, 6.6f, 2.3f}, {1, 0, 0}, {0, 0, 1}, 2.2f, .32f, 2.6f},   // before the nose
    {{-5.f, 0, 2.4f}, {0, 1, 0}, {0, 0, 1}, 3.f, .6f, 1.6f}};      // the far side
// Long narrow lights only the clear coat mirrors, where the camera sees them from the flank, from the nose, and from the bonnet and the roof: the lines that show the shape.
inline const Lamp kStrips[3] = {
    {{4.4f, -4.4f, 1.75f}, {.7071f, .7071f, 0}, {0, 0, 1}, 5.5f, .20f, 3.0f},
    {{-4.4f, 4.4f, 1.75f}, {.7071f, .7071f, 0}, {0, 0, 1}, 4.0f, .20f, 2.4f},
    {{-4.8f, -4.8f, 2.75f}, {.7071f, -.7071f, 0}, {0, 0, 1}, 4.5f, .30f, .30f}};
// The light that comes to p from direction d; rough: how wide the glance is. k: the size of the studio.
inline float seen(V p, V d, float rough, float k, float room = 1, float strips = 0) {
    const float z = d.z, wall = .16f - .07f * step(.05f, .8f, z), low = .20f * (1 - .6f * step(0, 1, -z)), w = .02f + .55f * rough;
    float c = (low + (wall - low) * step(-w, w, z)) * room;
    const auto lamp = [&](const Lamp& l, float light) {
        const V nn = cross(l.u, l.v);
        const float den = dot(d, nn), t = dot(l.at * k - p, nn) / (std::fabs(den) < 1e-4f ? 1e-4f : den);
        if (t <= 0) return;
        const float a = l.a * k, b = l.b * k, e = (.10f + 1.3f * rough * (std::min)(t / k, 12.f)) * k;
        const V q = p + d * t - l.at * k;
        const float g = step(-1, 1, (a - std::fabs(dot(q, l.u))) / e) * step(-1, 1, (b - std::fabs(dot(q, l.v))) / e);
        if (g > 0) c = c * (1 - g) + g * light * (std::min)(1.f, (a * b) / ((a + e * .5f) * (b + e * .5f)));
    };
    if (strips > 0) for (const Lamp& l : kStrips) lamp(l, l.light * strips);
    for (const Lamp& l : kLamps) lamp(l, l.light);
    return c;
}

using Mask = std::vector<uint8_t>;
// The largest (or smallest) value within r pixels.
inline Mask spread(const Mask& m, int w, int h, int r, bool most) {
    Mask a(m.size()), b(m.size());
    const auto pick = [&](uint8_t p, uint8_t q) { return most ? (std::max)(p, q) : (std::min)(p, q); };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t v = m[static_cast<size_t>(y) * w + x];
            for (int i = (std::max)(0, x - r); i <= (std::min)(w - 1, x + r); i++) v = pick(v, m[static_cast<size_t>(y) * w + i]);
            a[static_cast<size_t>(y) * w + x] = v;
        }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t v = a[static_cast<size_t>(y) * w + x];
            for (int i = (std::max)(0, y - r); i <= (std::min)(h - 1, y + r); i++) v = pick(v, a[static_cast<size_t>(i) * w + x]);
            b[static_cast<size_t>(y) * w + x] = v;
        }
    return b;
}

// The car, exactly: layer 4 has a number for every object. The number most of the changed pixels have is the car's.
inline Mask carMask(const Shot& s) {
    const int w = s.paint.w, h = s.paint.h;
    Mask changed(static_cast<size_t>(w) * h), m(changed.size());
    size_t votes[256] = {};
    for (size_t i = 0; i < changed.size(); i++) {
        const uint32_t a = s.paint.px[i], b = s.empty.px[i];
        for (int k = 0; k < 32; k += 8) changed[i] |= std::abs(static_cast<int>(a >> k & 255) - static_cast<int>(b >> k & 255)) > 6;
        if (changed[i]) votes[s.object.px[i] >> 16 & 255]++;
    }
    const uint32_t car = static_cast<uint32_t>(std::max_element(votes, votes + 256) - votes);
    // Something of the room could have the same number: only where enough changed around (a box of 13 x 13).
    std::vector<uint32_t> sum(static_cast<size_t>(w + 1) * (h + 1));
    for (int y = 0; y < h; y++)
        for (int x = 0, row = 0; x < w; x++) row += changed[static_cast<size_t>(y) * w + x], sum[static_cast<size_t>(y + 1) * (w + 1) + x + 1] = sum[static_cast<size_t>(y) * (w + 1) + x + 1] + row;
    for (int y = s.y0; y < s.y1; y++)
        for (int x = s.x0; x < s.x1; x++) {
            const size_t i = static_cast<size_t>(y) * w + x;
            if ((s.object.px[i] >> 16 & 255) != car) continue;
            const size_t xa = (std::max)(0, x - 6), xb = (std::min)(w, x + 7), ya = (std::max)(0, y - 6), yb = (std::min)(h, y + 7);
            m[i] = sum[yb * (w + 1) + xb] - sum[ya * (w + 1) + xb] - sum[yb * (w + 1) + xa] + sum[ya * (w + 1) + xa] > 26;
        }
    return m;
}
// Seen through a pane: half of layer 1's fourth byte. What is behind it is the inside of the car, or the room through two panes.
inline Mask glassMask(const Shot& s, const Mask& car) {
    const int w = s.paint.w, h = s.paint.h;
    Mask g(car.size()), both(car);
    for (size_t i = 0; i < g.size(); i++) g[i] = s.paint.px[i] >> 24 >= 120, both[i] |= g[i];
    const Mask near_ = spread(car, w, h, 4, true), inside = spread(both, w, h, 1, false);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const size_t i = static_cast<size_t>(y) * w + x;
            g[i] = g[i] && (near_[i] || inside[i]) && x >= s.x0 && x < s.x1 && y >= s.y0 && y < s.y1;
        }
    return g;
}
// The layers know nothing of the panes themselves. Each gets the slope of a windscreen or of a side window, told by the bodywork below it.
inline std::vector<V> panes(const Shot& s, const Mask& car, const Mask& glass) {
    const int w = s.paint.w, h = s.paint.h;
    std::vector<V> out(glass.size(), V{0, 0, 1});
    const Mask wide = spread(glass, w, h, 1, true), wider = spread(glass, w, h, 2, true);
    const int qw = w / 4, qh = h / 4;
    std::vector<int> piece(static_cast<size_t>(qw) * qh, 0);  // 0 nothing, -1 glass not looked at yet
    for (int y = 0; y < qh; y++)
        for (int x = 0; x < qw; x++) {
            int n = 0;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) n += wide[static_cast<size_t>(y * 4 + j) * w + x * 4 + i];
            piece[static_cast<size_t>(y) * qw + x] = n > 4 ? -1 : 0;
        }
    int count = 0;
    std::vector<int> todo;
    for (int start = 0; start < qw * qh; start++) {
        if (piece[start] != -1) continue;
        count++, todo.assign(1, start), piece[start] = count;
        int xa = qw, xb = -1, ya = qh, yb = -1;
        for (size_t k = 0; k < todo.size(); k++) {
            const int x = todo[k] % qw, y = todo[k] / qw;
            xa = (std::min)(xa, x), xb = (std::max)(xb, x), ya = (std::min)(ya, y), yb = (std::max)(yb, y);
            const auto go = [&](int nx, int ny) { if (nx >= 0 && ny >= 0 && nx < qw && ny < qh && piece[static_cast<size_t>(ny) * qw + nx] == -1) piece[static_cast<size_t>(ny) * qw + nx] = count, todo.push_back(ny * qw + nx); };
            go(x + 1, y), go(x - 1, y), go(x, y + 1), go(x, y - 1);
        }
        if (todo.size() < 25) continue;
        std::vector<int> ys;
        for (const int t : todo) ys.push_back(t / qw);
        std::nth_element(ys.begin(), ys.begin() + ys.size() / 2, ys.end());
        const int middle = ys[ys.size() / 2] * 4;
        V below, around;
        int nb = 0, na = 0;
        for (int y = (std::max)(0, ya * 4 - 6); y < (std::min)(h, yb * 4 + 10); y++)
            for (int x = (std::max)(0, xa * 4 - 6); x < (std::min)(w, xb * 4 + 10); x++) {
                const size_t i = static_cast<size_t>(y) * w + x;
                if (!car[i] || wider[i]) continue;
                bool by = false;
                for (const int d : {-6, 0, 6})
                    for (const int e : {-6, 0, 6}) {
                        const int qx = (x + d) / 4, qy = (y + e) / 4;
                        by = by || (x + d >= 0 && y + e >= 0 && qx < qw && qy < qh && piece[static_cast<size_t>(qy) * qw + qx] == count);
                    }
                if (!by) continue;
                const V n = direction(s.relief.px[i], s.swapped);
                around = around + n, na++;
                if (y >= middle) below = below + n, nb++;
            }
        if (na < 20) continue;
        const V q = nb > 20 ? below * (1.f / nb) : around * (1.f / na);
        const bool side = q.x > .55f * (std::max)({std::fabs(q.x), std::fabs(q.y), std::fabs(q.z)}) && q.x > q.y + .1f;
        for (const int t : todo)
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    const int x = t % qw * 4 + i, y = t / qw * 4 + j;
                    const float along = (x - xa * 4) / (std::max)(1.f, (xb - xa) * 4 + 3.f) - .5f, u = s.swapped ? -along : along, v = (y - ya * 4) / (std::max)(1.f, (yb - ya) * 4 + 3.f) - .5f;
                    out[static_cast<size_t>(y) * w + x] = unit(side ? V{.90f, .10f + .12f * u, .36f - .16f * v} : V{.02f - .40f * u, .62f, .74f - .12f * v});
                }
    }
    return out;
}
// Where the two wheels on the visible side stand: the ends of the longest edge along the bottom of the outline that runs down to the nose.
inline bool wheels(const Shot& s, const Mask& car, float (&rear)[2], float (&front)[2]) {
    const int w = s.paint.w;
    std::vector<std::pair<double, double>> hull;
    for (int i = s.x0; i < s.x1; i++) {
        const int x = s.swapped ? s.x1 - 1 - (i - s.x0) : i;  // always from the tail to the nose
        int y = s.y1 - 1;
        while (y >= s.y0 && !car[static_cast<size_t>(y) * w + x]) y--;
        if (y < s.y0) continue;
        const std::pair<double, double> q(i, y);
        while (hull.size() > 1) {
            const auto& a = hull[hull.size() - 2];
            const auto& b = hull.back();
            if ((b.first - a.first) * (q.second - a.second) - (b.second - a.second) * (q.first - a.first) < 0) break;
            hull.pop_back();
        }
        hull.push_back(q);
    }
    double best = 0;
    for (size_t i = 0; i + 1 < hull.size(); i++) {
        const double run = hull[i + 1].second > hull[i].second ? hull[i + 1].first - hull[i].first : 0;
        if (run <= best) continue;
        best = run;
        const auto real = [&](double x) { return static_cast<float>(s.swapped ? s.x1 - 1 - (x - s.x0) : x); };
        rear[0] = real(hull[i].first), rear[1] = static_cast<float>(hull[i].second), front[0] = real(hull[i + 1].first), front[1] = static_cast<float>(hull[i + 1].second);
    }
    return best > (s.x1 - s.x0) * .15;
}

struct Rgb { float c[3] = {}; float most() const { return (std::max)({c[0], c[1], c[2]}); } };

// quit: asked now and then, true to give up (the plugin is being unloaded).
inline Picture develop(const Shot& s, int W = 508, int H = 227, const std::function<bool()>& quit = {}) {
    Picture out;
    if (!s.paint.fits(s.relief) || !s.paint.fits(s.mirror) || !s.paint.fits(s.object) || !s.paint.fits(s.coat) || !s.paint.fits(s.empty)) return out.why = "the layers don't fit together", out;
    const int iw = s.paint.w, ih = s.paint.h;
    if (s.x0 < 0 || s.y0 < 0 || s.x1 > iw || s.y1 > ih || s.x1 - s.x0 < 16 || s.y1 - s.y0 < 16) return out.why = "no car in the picture", out;
    if (!(s.length > .5f && s.length < 60 && s.wide > .2f && s.high > .2f && s.scale >= 1 && s.angle > 1 && s.angle < 120)) return out.why = "sizes that can't be", out;
    const Mask car = carMask(s), glass = glassMask(s, car);
    size_t many = 0;
    for (const uint8_t c : car) many += c;
    if (many < static_cast<size_t>(s.x1 - s.x0) * (s.y1 - s.y0) / 12) return out.why = "too little of the car", out;
    const std::vector<V> pane = panes(s, car, glass);

    constexpr int S = 2;  // each pixel is made of 2 x 2
    const int w = W * S, h = H * S;
    const float per = (std::max)((s.x1 - s.x0) / (W * .80f), (s.y1 - s.y0) / (H * .82f)), cx = (s.x0 + s.x1) / 2.f, cy = s.y1 - (H * .885f - H / 2.f) * per;  // framed like the portraits
    const V eye0{4.7376f * s.scale, 4.7376f * s.scale, 2.1f * s.scale}, ahead = unit(V{0, 0, .7f * s.scale} - eye0);
    V right = unit(cross(ahead, V{0, 0, 1}));
    const V up = cross(right, ahead);
    if (s.swapped) right = right * -1.f;
    const float ty = std::tan(s.angle * 3.14159265f / 360), tx = ty * iw / ih;
    const auto ray = [&](float px, float py) { return unit(ahead + right * ((px / iw * 2 - 1) * tx) + up * ((1 - py / ih * 2) * ty)); };
    const float ground = s.scale > 1 ? .7f * s.scale - s.high / 2 : .07f, k = s.length / 4.5f;
    const V half{s.wide / 2, s.length / 2, s.high / 2}, o{eye0.x / half.x, eye0.y / half.y, (eye0.z - ground - s.high / 2) / half.z};
    const float inside = dot(o, o) - 1.35f;

    V round[32];
    for (int i = 0; i < 32; i++) {
        const float z = 1 - 2 * (i + .5f) / 32, r = std::sqrt(1 - z * z), f = 6.28318f * std::fmod(i * .618034f, 1.f);
        round[i] = V{r * std::cos(f), r * std::sin(f), z} * .98f;
    }
    float table[256];
    for (int i = 0; i < 256; i++) table[i] = linear(i / 255.f);

    // The shadow stands where the wheels do.
    const bool bike = s.wide < 1.2f;
    float a2[2], b2[2];
    float mid[2] = {0, 0}, along[2] = {0, 1}, base = s.length * .60f;
    if (wheels(s, car, a2, b2)) {
        const auto floorAt = [&](const float* q) { const V d = ray(q[0], q[1]); const float t = (ground - eye0.z) / (std::min)(d.z, -1e-3f); return V{eye0.x + d.x * t, eye0.y + d.y * t, 0}; };
        const V a = floorAt(a2), b = floorAt(b2);
        const float l = std::hypot(b.x - a.x, b.y - a.y);
        if (l > s.length * .3f && l < s.length * 1.1f) {
            base = l, along[0] = (b.x - a.x) / l, along[1] = (b.y - a.y) / l;
            const float c = std::clamp(l / (.60f * s.length), .75f, 1.1f), off = bike ? 0.f : s.wide * .41f * c;
            mid[0] = (a.x + b.x) / 2 - along[1] * off, mid[1] = (a.y + b.y) / 2 + along[0] * off;
        }
    }
    const float size = std::clamp(base / (.60f * s.length), .75f, 1.1f);
    const auto shade = [&](float gx, float gy, float hx, float hy, float soft) {
        const float qx = std::fabs(gx) - hx * size, qy = std::fabs(gy) - hy * size, d = std::hypot((std::max)(qx, 0.f), (std::max)(qy, 0.f)) + (std::min)((std::max)(qx, qy), 0.f);
        return 1 - step(-soft * k, soft * k, d);
    };

    std::vector<Rgb> img(static_cast<size_t>(w) * h);
    Mask hit(img.size()), coated(img.size());
    for (int y = 0; y < h; y++) {
        if (quit && y % 8 == 0 && quit()) return out.why = "stopped", out;
        for (int x = 0; x < w; x++) {
            const float px = cx + ((x + .5f) / S - W / 2.f) * per, py = cy + ((y + .5f) / S - H / 2.f) * per;
            const int ix = static_cast<int>(std::floor(px)), iy = static_cast<int>(std::floor(py));
            const V d = ray(px, py);
            const size_t to = static_cast<size_t>(y) * w + x, from = ix >= 0 && iy >= 0 && ix < iw && iy < ih ? static_cast<size_t>(iy) * iw + ix : SIZE_MAX;
            Rgb& c = img[to];
            if (from == SIZE_MAX || !(car[from] || glass[from])) {  // the room
                const float fy = static_cast<float>(y) / (h - 1), fx = static_cast<float>(x) / (w - 1) * 2 - 1;
                float g = (.17f + .19f * step(0, .62f, 1 - std::fabs(fy - .40f)) * std::exp(-sq(fx * .75f))) * (1 - .18f * step(.6f, 1, fy));
                if (d.z < -.02f) {
                    const float t = (ground - eye0.z) / d.z, wx = eye0.x + d.x * t - mid[0], wy = eye0.y + d.y * t - mid[1];
                    const float gx = wx * along[1] - wy * along[0], gy = wx * along[0] + wy * along[1];
                    float lit = (1 - (bike ? .35f : .66f) * shade(gx, gy, s.wide * .40f, s.length * .44f, .30f)) * (1 - .30f * shade(gx, gy, s.wide * .52f, s.length * .53f, 1.f));
                    for (const float ty2 : {base / 2, -base / 2})
                        for (const float side : {1.f, -1.f}) {
                            if (bike && side < 0) continue;
                            lit *= 1 - .85f * std::exp(-(sq((gx - (bike ? 0 : side * .41f * s.wide * size)) / .17f / k) + sq((gy - ty2) / .27f / k)) * 1.1f);
                        }
                    g *= lit;
                }
                g *= look.back;
                c.c[0] = g, c.c[1] = c.c[2] = g * .985f;
                continue;
            }
            hit[to] = 1;
            const uint32_t paint = s.paint.px[from], mirror = s.mirror.px[from];
            const V eye = d * -1.f, n = direction(s.relief.px[from], s.swapped);
            const bool coat = s.coat.px[from] != 0, pane_ = glass[from] != 0;
            coated[to] = coat;
            const float smooth = (s.relief.px[from] & 255) / 255.f;
            // Roughly where this point of the car is: on a rounded body as large as the car.
            const V r{d.x / half.x, d.y / half.y, d.z / half.z};
            const float qb = dot(r, o), qa = dot(r, r), t = (-qb - std::sqrt((std::max)(qb * qb - qa * inside, 0.f))) / qa;
            V p = eye0 + d * t;
            p.z -= ground;
            float D = 0;
            for (const V& q : round) D += seen(p, unit(n + q), .25f, k);
            D /= 32;
            const float ne = clamp01(dot(n, eye)), low = std::clamp(p.z / k, 0.f, 2.f), open = (.30f + .70f * step(0, .62f, low)) * (.35f + .65f * step(-.8f, .45f, n.z)), graze = pow5(1 - ne);
            const V R = n * (2 * ne) - eye;
            const float above = .35f + .65f * step(.02f, .55f, low + .6f * clamp01(R.z));
            if (pane_) {
                const V nv = pane[from];
                const float nev = std::clamp(dot(nv, eye), .02f, 1.f), f = .04f + .96f * pow5(1 - nev), glance = seen(p, nv * (2 * nev) - eye, .02f, k);
                for (int i = 0; i < 3; i++) c.c[i] = (car[from] ? table[paint >> (8 * i) & 255] * D * .42f * (.4f + .6f * open) : .012f) * (1 - f) + glance * f * 1.25f;
                continue;
            }
            const float flake = coat ? seen(p, R, .34f, k) * .95f : 0, plain = seen(p, R, std::pow(1 - smooth, 1.3f) * .9f, k);
            float clear = 0;
            if (coat) {  // the coat has a relief of its own, without the flakes
                const V nc = direction(s.coat.px[from], s.swapped);
                clear = seen(p, nc * (2 * clamp01(dot(nc, eye))) - eye, .012f, k, look.room, look.strips);
            }
            const float cf = coat ? look.coat + (1 - look.coat) * graze : 0;
            for (int i = 0; i < 3; i++) {
                const float a = table[paint >> (8 * i) & 255], f0 = table[mirror >> (8 * i) & 255], f = f0 + ((std::max)(smooth, f0) - f0) * graze;
                const float body = a * (D * D * 5.6f + .10f) * open * (1 - f) * (coat ? .55f : 1.f) * look.body + a * flake * open * look.metal + plain * f * above * (coat ? look.haze : 1.f) * (.35f + .65f * smooth);
                c.c[i] = body * (1 - cf) + clear * (coat ? look.coat * look.gleam + (1 - look.coat) * graze * .45f : 0) * above;
            }
        }
    }

    // Single bright points along the joints of the bodywork go, on painted parts only.
    {
        std::vector<Rgb> was = img;
        for (int y = 3; y < h - 3; y++) {
            if (quit && y % 32 == 0 && quit()) return out.why = "stopped", out;
            for (int x = 3; x < w - 3; x++) {
                const size_t i = static_cast<size_t>(y) * w + x;
                if (!hit[i]) continue;
                int n = 0;
                float most[49];
                for (int b = -3, m = 0; b <= 3; b++)
                    for (int a = -3; a <= 3; a++, m++) { const size_t q = i + static_cast<ptrdiff_t>(b) * w + a; n += coated[q]; most[m] = was[q].most(); }
                if (n <= 26) continue;
                std::nth_element(most, most + 24, most + 49);
                if (was[i].most() <= most[24] * 1.18f + .01f) continue;
                for (int c = 0; c < 3; c++) {
                    float v[49];
                    for (int b = -3, m = 0; b <= 3; b++)
                        for (int a = -3; a <= 3; a++, m++) v[m] = was[i + static_cast<ptrdiff_t>(b) * w + a].c[c];
                    std::nth_element(v, v + 24, v + 49), img[i].c[c] = v[24];
                }
            }
        }
    }
    // The brightest reflections shine a little beyond their edge.
    std::vector<Rgb> glow(img.size()), pass(img.size());
    {
        constexpr int R = 3 * 5 * S / 2;
        float weight[2 * R + 1], sum = 0;
        for (int i = -R; i <= R; i++) sum += weight[i + R] = std::exp(-.5f * sq(i / (5.f * S)));
        for (float& v : weight) v /= sum;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                for (int i = -R; i <= R; i++) { const Rgb& q = img[static_cast<size_t>(y) * w + std::clamp(x + i, 0, w - 1)]; for (int c = 0; c < 3; c++) pass[static_cast<size_t>(y) * w + x].c[c] += std::clamp(q.c[c] - 1, 0.f, 4.f) * weight[i + R]; }
        for (int y = 0; y < h; y++)
            for (int i = -R; i <= R; i++) { const Rgb* q = &pass[static_cast<size_t>(std::clamp(y + i, 0, h - 1)) * w]; for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) glow[static_cast<size_t>(y) * w + x].c[c] += q[x].c[c] * weight[i + R]; }
    }
    const auto film = [](float q) { return q * (2.51f * q + .03f) / (q * (2.43f * q + .59f) + .14f); };
    const float kHue = look.hue;
    std::minstd_rand noise(1);
    out.w = W, out.h = H, out.px.resize(static_cast<size_t>(W) * H);
    for (int Y = 0; Y < H; Y++)
        for (int X = 0; X < W; X++) {
            float sum[3] = {};
            for (int j = 0; j < S; j++)
                for (int i = 0; i < S; i++) {
                    const size_t at = static_cast<size_t>(Y * S + j) * w + X * S + i;
                    float v[3];
                    for (int c = 0; c < 3; c++) v[c] = img[at].c[c] * (hit[at] ? look.car : 1.12f) + glow[at].c[c] * .25f;
                    if (hit[at]) { const float g = (v[0] + v[1] + v[2]) / 3; for (float& c : v) c = (std::max)(g + (c - g) * look.rich, 0.f); }
                    const float top = (std::max)({v[0], v[1], v[2]}) + 1e-6f, shown = film(top);
                    for (int c = 0; c < 3; c++) { float q = clamp01(kHue * shown * v[c] / top + (1 - kHue) * film(v[c])); if (hit[at]) { const float e = encoded(q), t = e * e * (3 - 2 * e); q = linear(e + (t - e) * look.deep); } sum[c] += q; }
                }
            uint32_t p = 0xFF000000;
            for (int c = 0; c < 3; c++) p |= static_cast<uint32_t>(std::clamp(encoded(sum[c] / (S * S)) * 255 + noise() % 1000 / 1000.f, 0.f, 255.f)) << (16 - 8 * c);
            out.px[static_cast<size_t>(Y) * W + X] = p;
        }
    return out;
}
}  // namespace studio
