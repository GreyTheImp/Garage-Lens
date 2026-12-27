// The game's side of the photos of the player's own cars. The studio under the ground, the camera and the copies of the layers come from ViceGaragePics 0.3.3
// (MIT, LICENSE-ViceGaragePics.txt), with its comments; the light is our own (studio.h). Nothing is written to the save, and while no photo is being taken
// the game has its camera back.
#include "real.h"
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <objidl.h>
#include <gdiplus.h>
#include "camera.h"
#include "cars.h"
#include "volume.h"
#include "studio.h"

namespace {
namespace fs = std::filesystem;
fs::path g_folder;
std::atomic<bool> g_quit{false};
std::atomic<int> g_apart{0};  // work on a thread of its own that uses what lies on the script's stack

// ---- The studio ----
constexpr uint64_t kPanel = 0x24C6D1CFA3E572F3ull;  // a plain door 9 x 4.8 m
// No lamps: the car is lit by our own sums (still.h). The game's lamps were dark or uneven for reasons not found, and as bright as the player's own view happened to be.
// Where the studio stands (2026-12-18): this far below the ground under the player. The detail is forced (hkWanted) and so is what the mirror may draw
// (volume.h), so the place no longer changes the picture. Not deeper: 300 and 600 m below the camera the game moved what we put there back up to the surface,
// right by the player, and the next move took the player down with it (08:49). 150 m below the camera held. Whatever is put is checked (stayed()).
constexpr float kDeep = 100, kShallower = 60, kBelowLeast = 40, kAwayMost = 200;  // the player's camera has to be this far in front of ours: the studio moves along before the picture would stop

struct Box3 { Vector3 lo, hi; };
Box3 sizeOf(uint64_t key) {  // only ever of a model that is loaded: asking for others froze the game
    alignas(16) Vector3 lo{}, hi{};
    nat::invoke<void>(0x2FAB58182347222Aull, key, reinterpret_cast<Any>(&lo), reinterpret_cast<Any>(&hi));
    return {lo, hi};
}
Vector3 turned(const Vector3& v, float pitch, float yaw) {
    const float y = v.y * std::cos(pitch) - v.z * std::sin(pitch), z = v.y * std::sin(pitch) + v.z * std::cos(pitch);
    return Vector3{v.x * std::cos(yaw) - y * std::sin(yaw), v.x * std::sin(yaw) + y * std::cos(yaw), z, 0};
}

// ---- Vehicles that don't fit into the room (trucks, buses, boats) ----
// They get no room but one wall behind them, square to the camera, as large as the picture needs, and the camera stands further back on the same line: `scale` times
// as far. Our own light only goes by the direction one looks from (still.h), so it stays the same. How far comes from the size of the vehicle's own model.
int g_layerWide = 1920, g_layerHigh = 1080;  // of the copies: the picture's shape, and how much of it the 16 points left free at its edge are
constexpr float kOut = 4.7376f, kUp = 1.4f, kLook = .7f;  // the camera at scale 1: from what it looks at, which is .7 m above the floor (still.h has the same)
constexpr float kMostScale = 9;
// Is a box of that size, its middle at `middle` above the floor, whole in the picture?
bool fits(const Vector3& size, float middle, float scale, float angle) {
    const float far_ = std::sqrt(2 * kOut * kOut + kUp * kUp), flat = kOut * std::sqrt(2.f) / far_, down = kUp / far_, h = std::sqrt(.5f);
    const float up = std::tan(angle * kPi / 360), side = up * g_layerWide / g_layerHigh, high = 1 - 40.f / g_layerHigh, wide = 1 - 40.f / g_layerWide;
    for (int i = 0; i < 8; i++) {
        const float x = (i & 1 ? .5f : -.5f) * size.x - kOut * scale, y = (i & 2 ? .5f : -.5f) * size.y - kOut * scale, z = middle + (i & 4 ? .5f : -.5f) * size.z - (kLook + kUp) * scale;
        const float ahead = -(x + y) * h * flat - z * down, right = (y - x) * h, over = -(x + y) * h * down + z * flat;
        if (ahead < .5f || std::fabs(right) > ahead * side * wide || std::fabs(over) > ahead * up * high) return false;
    }
    return true;
}

constexpr float kCarTurn = 3 * kPi / 2;  // the nose to +x: to the left of the picture, like the portraits. This game turns by radians

struct Studio {
    static constexpr int kMost = 160;
    alignas(16) Object parts[kMost][2] = {};
    alignas(16) Vehicle car[2] = {};
    Vector3 spot[kMost] = {};  // where each part stands in the room, and how it is turned
    float pitch[kMost] = {}, turn[kMost] = {};
    int n = 0;
    bool up = false;
    Vector3 mid{};
    float scale = 1;     // 1: the room; more: the wall, and the camera that many times as far away
    Vector3 carAt{};     // with the wall: where the car is, from the middle
    Vector3 carSize{};
    float wallAt = 0;    // how far behind the middle the wall is
    static constexpr float yaw = 0;  // never turned: our own light is worked out for a room that stands like this
    std::map<int, std::vector<uint8_t>> empty;  // the paint layer without a car, by the camera's angle (and place: view())
    int view(int angle) const { return angle + static_cast<int>(scale * 100 - 99.5f) * 1000; }
    std::map<int, still::Layer> emptyLayer;
    std::map<int, std::vector<uint8_t>> facing;  // and which way its surfaces face (still::outline)
    std::map<int, still::Layer> emptyFacing;

    Vector3 from(float x, float y, float z) const { return Vector3{mid.x + x * std::cos(yaw) - y * std::sin(yaw), mid.y + x * std::sin(yaw) + y * std::cos(yaw), mid.z + z, 0}; }
    Object add(uint64_t key, const Vector3& at) {
        const bool got = n < kMost && cars::spawnObject(key, at, &parts[n][0]);
        if (!got || !parts[n][0].valid()) return {};
        const Object o = parts[n++][0];
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(o, TRUE, TRUE), ENTITY::FREEZE_ENTITY_POSITION(o, TRUE), ENTITY::SET_ENTITY_COLLISION(o, FALSE, FALSE, FALSE);
        return o;
    }
    void place(int i) const {
        const Object o = parts[i][0];
        ENTITY::FREEZE_ENTITY_POSITION(o, FALSE);
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(o, from(spot[i].x, spot[i].y, spot[i].z), FALSE, FALSE, FALSE, 0.f);
        ENTITY::SET_ENTITY_ROTATION(o, Vector3{pitch[i], 0, yaw + turn[i], 0}, 2, TRUE);
        ENTITY::FREEZE_ENTITY_POSITION(o, TRUE);
    }
    // The last part, so that its middle is at that place of the room.
    void put(const Box3& b, const Vector3& at, float p, float t) {
        const Vector3 c = turned(Vector3{(b.lo.x + b.hi.x) / 2, (b.lo.y + b.hi.y) / 2, (b.lo.z + b.hi.z) / 2, 0}, p, t);
        const int i = n - 1;
        spot[i] = Vector3{at.x - c.x, at.y - c.y, at.z - c.z, 0}, pitch[i] = p, turn[i] = t;
        place(i);
    }
    // depth below the ground under the player (kDeep). Neither the place nor the player's camera changes the picture any more: what the mirror may draw is
    // forced (volume.h), and so is the car's detail (hkWanted).
    Vector3 under(float depth = kDeep) const {
        const Ped me = PLAYER::PLAYER_PED_ID();
        const Vector3 p = ENTITY::GET_ENTITY_COORDS(me, FALSE);
        const float above = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(me, FALSE);  // on a roof: the roof's height; the studio goes below the street
        return Vector3{p.x, p.y, p.z - (above > -5 && above < 600 ? above : 0) - depth, 0};
    }
    // A car the game makes below a water surface it puts on the surface (2026-12-18 09:3x: by the player's boat, and on the beach too: the sea's water reaches
    // under the beach). WATER::GET_WATER_HEIGHT_NO_WAVES(point, &height) says whether a point lies below water (tried at the beach: under the player yes, 100 m
    // inland no). So: below the player if that is dry, else the nearest dry place up to 120 m to the side; false when there is none.
    // skip: how many of them to pass by, because nothing could be seen in a studio there. When there are no more, the first one again.
    int skip = 0;
    bool dryPlace(float depth, Vector3& out) const {
        const Vector3 below = under(depth);
        int passed = 0;
        Vector3 first{};
        static const float kRing[] = {0, 40, 80, 120};
        for (const float r : kRing)
            for (int k = 0; k < (r ? 8 : 1); k++) {
                const float a = k * kPi / 4;
                const Vector3 at{below.x + r * std::cos(a), below.y + r * std::sin(a), below.z, 0};
                alignas(16) float h[4] = {};
                if (nat::invoke<bool>(0x5D9D3FC0230C96F5ull, at, reinterpret_cast<Any>(h))) continue;
                if (!passed) first = at;
                if (passed++ < skip) continue;
                out = at;
                return true;
            }
        return passed ? out = first, true : false;
    }
    // Did the game leave everything where it was put, and is the studio well below the player? false: something is wrong, said in the log.
    bool stayed(const char* when) const {
        const Vector3 me = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), FALSE);
        float moved = 0;
        for (int i = 0; i < n; i++) {
            const Vector3 a = ENTITY::GET_ENTITY_COORDS(parts[i][0], FALSE), b = from(spot[i].x, spot[i].y, spot[i].z);
            moved = (std::max)(moved, std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)));
        }
        if (car[0].valid()) {
            const Vector3 c = ENTITY::GET_ENTITY_COORDS(car[0], FALSE);
            if (scale > 1) moved = (std::max)(moved, std::hypot(c.x - mid.x - carAt.x, c.y - mid.y - carAt.y, c.z - mid.z - carAt.z));
            else moved = (std::max)(moved, (std::max)(std::hypot(c.x - mid.x, c.y - mid.y), std::fabs(c.z - mid.z - 1.5f) - 1.5f));  // the car: over the middle, 0 to 3 m up
        }
        const float below = me.z - mid.z;
        if (moved <= 1.f && below >= kBelowLeast) return true;
        logf("studio %s: NOT where it was put (moved %.1f m; %.0f m below the player)", when, moved, below);
        return false;
    }
    void aim() const {
        const float a = yaw + kPi / 4;  // from the corner at +x +y
        const Vector3 look = from(0, 0, kLook * scale);
        camera::aim(Vector3{look.x + 6.7f * scale * std::cos(a), look.y + 6.7f * scale * std::sin(a), look.z + kUp * scale, 0}, Vector3{look.x, look.y, look.z, 0});
    }
    // Everything to under the player again, the car too.
    // As near as the detail rule asks, but under everything: the game tells how far an object is above the ground, and for one below the ground how far the
    // ground is above it (60 m under the player on a roof 34 m up: -26.8). The roof of the studio is 4.4 m above its floor; the first panel's middle 2.15 m.
    Vector3 seen{};  // where the player's camera was when the studio was put here
    // To below the player; shallower when the game will not leave it at the usual depth. false: nowhere it stays.
    bool follow() {
        for (const float depth : {kDeep, kShallower}) {
            Vector3 to{};
            if (!dryPlace(depth, to)) { logf("studio: water everywhere near the player"); return false; }
            moveTo(to);
            for (int i = 0; i < 5; i++) camera::frame();
            if (!stayed("after a move")) continue;
            seen = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), FALSE);
            logf("studio %.0f m below the ground under the player, %.0f m below the player, %.0f m to the side", depth, seen.z - to.z, std::hypot(seen.x - to.x, seen.y - to.y));
            return true;
        }
        return false;
    }
    void moveTo(const Vector3& to) {
        const Vector3 was = mid;
        mid = to;
        for (int i = 0; i < n; i++) place(i);
        if (car[0].valid()) {
            const Vector3 c = ENTITY::GET_ENTITY_COORDS(car[0], FALSE);
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(car[0], Vector3{c.x - was.x + mid.x, c.y - was.y + mid.y, c.z - was.z + mid.z, 0}, FALSE, FALSE, FALSE, -1.0f);
            ENTITY::SET_ENTITY_HEADING(car[0], kCarTurn);
        }
        aim();
    }
    void removeCar() {
        if (car[0].valid() && yes(ENTITY::DOES_ENTITY_EXIST(car[0]))) VEHICLE::DELETE_VEHICLE(reinterpret_cast<Any>(&car[0]));
        car[0] = {};
    }
    void forgetWalls() {  // and the narrow views: a copy can be over 30 MB
        for (auto i = empty.begin(); i != empty.end();)
            if (i->first >= 1000 || i->first < 36) emptyLayer.erase(i->first), emptyFacing.erase(i->first), facing.erase(i->first), i = empty.erase(i);
            else ++i;
    }
    void removeParts() {
        for (int i = 0; i < n; i++)  // gone when a save was loaded meanwhile
            if (yes(ENTITY::DOES_ENTITY_EXIST(parts[i][0]))) ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&parts[i][0]));
        n = 0;
    }
    void down() {
        removeCar(), removeParts(), forgetWalls();
        up = false, scale = 1;  // the empty studio's picture is kept: the studio looks the same wherever it stands, by its own light (2026-12-18)
    }
    bool build() {
        if (!car[0].valid()) mid = under();
        up = true;
        if (scale > 1) return buildWall();
        const Object first = add(kPanel, mid);
        if (!first.valid()) return logf("the game gave no panel"), false;
        const Box3 b = sizeOf(kPanel);
        const float w = b.hi.x - b.lo.x, h = b.hi.z - b.lo.z;
        int made = 0;
        const auto panel = [&](float x, float y, float z, float pitch, float turn) {
            const bool level = pitch != 0, high = z > 2.5f;
            const Object o = made ? add(kPanel, mid) : first;
            const float apart = 0.01f * (made % 11);  // no two in one plane: they would flicker where they overlap
            const Vector3 at = level ? Vector3{x, y, z + (high ? apart : -apart), 0} : turn != 0 ? Vector3{x + (x > 0 ? apart : -apart), y, z, 0} : Vector3{x, y + (y > 0 ? apart : -apart), z, 0};
            if (!o.valid()) return;
            put(b, at, pitch, turn), made++;
            (void)high;  // no panel can be stood on: a floor that could be carried the player along when the studio moved (2026-12-18 08:49)
        };
        // A room of 11 x 11 x 4.3 m. Every surface reaches past the next one, and a second layer behind it covers the first one's seams.
        const float in = 5.5f, top = 4.3f, out = 0.12f;
        for (float s : {-1.f, 1.f}) {
            for (float e : {-1.f, 1.f}) panel(e * 2.2f, s * in, 2.15f, 0, 0), panel(s * in, e * 2.2f, 2.15f, 0, kPi / 2);
            panel(0, s * (in + out), 2.15f, 0, 0), panel(s * (in + out), 0, 2.15f, 0, kPi / 2);
            panel(s * (w / 2 + 2), in + out, 2.15f, 0, 0), panel(s * (w / 2 + 2), -in - out, 2.15f, 0, 0);
            for (float k : {-1.f, 0.f, 1.f}) panel(s * 2.2f, k * 4.2f, 0, kPi / 2, 0), panel(s * 2.2f, k * 4.2f, top, kPi / 2, 0);
        }
        for (int k = 0; k < 4; k++)  // second layers of floor and roof, laid the other way
            for (float e : {-1.f, 1.f}) panel((k - 1.5f) * (h - 0.9f), e * 2.2f, -out, kPi / 2, kPi / 2), panel((k - 1.5f) * (h - 0.9f), e * 2.2f, top + out, kPi / 2, kPi / 2);
        logf("studio: %d panels", made);
        if (made <= 30 || !follow()) return down(), logf("studio taken down again"), false;
        aim();
        return true;
    }
    // The wall: as far behind the middle as the car reaches, a little larger than the picture there. The panels overlap, no two in one plane.
    float reach() const { return std::hypot(carSize.x, carSize.y) / 2 + carSize.z * .15f + 1; }
    bool buildWall() {
        const float flat = kOut * std::sqrt(2.f), far_ = std::hypot(flat, kUp), behind = wallAt = reach();
        const float high = 2 * std::tan(18 * kPi / 180) * (far_ * scale + behind) * 1.06f, wide = high * g_layerWide / g_layerHigh;
        const Vector3 ahead{-kOut / far_, -kOut / far_, -kUp / far_, 0}, right{-std::sqrt(.5f), std::sqrt(.5f), 0, 0};
        const Vector3 over{-kUp / far_ * std::sqrt(.5f), -kUp / far_ * std::sqrt(.5f), flat / far_, 0};
        Box3 b{};
        int across = 1, rows = 1;
        for (int i = 0; i < across * rows; i++) {
            if (!add(kPanel, mid).valid()) return down(), logf("the game gave no panel"), false;
            if (!i) {
                b = sizeOf(kPanel);
                across = static_cast<int>(std::ceil(wide / (b.hi.x - b.lo.x - .4f))), rows = static_cast<int>(std::ceil(high / (b.hi.z - b.lo.z - .4f)));
                if (across * rows > kMost) return down(), logf("the wall would need %d panels", across * rows), false;
            }
            const float r = (i % across - (across - 1) / 2.f) * (b.hi.x - b.lo.x - .4f), o = (i / across - (rows - 1) / 2.f) * (b.hi.z - b.lo.z - .4f), d = behind + .15f * (i % across % 2 + i / across % 2 * 2);
            put(b, Vector3{right.x * r + over.x * o + ahead.x * d, right.y * r + over.y * o + ahead.y * d, right.z * r + over.z * o + ahead.z * d + kLook * scale, 0}, -std::asin(kUp / far_), kPi * .75f);
        }
        logf("a wall of %d x %d panels, %.1f m behind the middle; the camera %.2f times as far away", across, rows, behind, scale);
        if (!follow()) return down(), logf("studio taken down again"), false;
        return true;
    }
    // The scale the car in the studio needs: 1 when it fits into the room as it always was.
    float needs() {
        const Box3 m = sizeOf(nat::invoke<uint64_t>(0x6DEF2C9A2589560Cull, car[0]));
        carSize = Vector3{m.hi.x - m.lo.x, m.hi.y - m.lo.y, m.hi.z - m.lo.z, 0};
        if (!(carSize.x > .1f && carSize.y > .1f && carSize.z > .1f && carSize.x < 100 && carSize.y < 100 && carSize.z < 100)) return carSize = {}, 1.f;
        if (fits(carSize, carSize.z / 2 + .07f, 1, 50) && carSize.y < 9.5f && carSize.x < 9.5f) return 1;
        return wallScale();
    }
    float wallScale() const {
        float s = 1.25f;
        while (s < kMostScale && !fits(carSize, kLook * s, s, 36)) s += .25f;
        return s;
    }
    // The camera's angle to begin with: narrower for small ones, a bicycle was a sixth of the picture.
    int lens() const {
        if (scale > 1 || !(carSize.z > 0)) return 36;
        for (const int angle : {14, 20, 28})
            if (fits(carSize, carSize.z / 2 + .07f, 1, static_cast<float>(angle))) return angle;
        return 36;
    }
    // Something reaches out of the picture at the top that the model's own size leaves out (a yacht's mast, 2026-12-22): room for one and a half times the length.
    float taller() { return carSize.z += carSize.y * 1.5f, wallScale(); }
    // Another scale, around the car that stands there.
    bool rebuild(float to) {
        removeParts();
        scale = to, forgetWalls();
        if (car[0].valid()) stand();
        return build();
    }
    // Stands the car on the floor in the middle, wheels straight, dark and silent. Before the wall: its middle in the middle of the picture.
    void stand() {
        const Vehicle v = car[0];
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, TRUE);
        VEHICLE::SET_VEHICLE_ENGINE_ON(v, FALSE, TRUE, FALSE), VEHICLE::SET_VEHICLE_LIGHTS(v, 1), VEHICLE::SET_VEHICLE_HANDBRAKE(v, TRUE);
        // Frozen at once (2026-12-18 09:3x): left free for 14 frames under the sea, the bike rose 101.75 m, up to the player's boat. Its height comes from its
        // model below, so the game's settling is not needed.
        ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
        ENTITY::SET_ENTITY_HEADING(v, kCarTurn);
        camera::frame();
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(v, FALSE);
        // So far down the game lets no car fall onto the floor: it stays where it was made, 0.8 m above the middle of the floor. For a lifted truck with big
        // wheels that is too low, the floor hid the lower part of its tyres and they were keyed out with it (the grey Caracara, 2026-12-18). So the car's own
        // model says how far its lowest point is below its middle, and that point goes onto the floor's top (half a panel's thickness above the floor's middle).
        const uint64_t model = nat::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v);  // its 64-bit model key
        if (scale > 1) {
            const Box3 m = sizeOf(model);
            carAt = Vector3{-(m.lo.y + m.hi.y) / 2, (m.lo.x + m.hi.x) / 2, kLook * scale - m.lo.z - carSize.z / 2, 0};
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v, from(carAt.x, carAt.y, carAt.z), FALSE, FALSE, FALSE, -1.0f);
            ENTITY::SET_ENTITY_HEADING(v, kCarTurn), VEHICLE::SET_VEHICLE_STEER_BIAS(v, 0.f);
            return logf("car of %.1f x %.1f x %.1f m before the wall", carSize.y, carSize.x, carSize.z);
        }
        const Box3 m = sizeOf(model), p = sizeOf(kPanel);
        const float floorTop = (p.hi.y - p.lo.y) / 2, lowest = m.lo.z;
        const bool sane = lowest < -0.2f && lowest > -3.f && floorTop >= 0 && floorTop < 0.5f;
        const float z = sane ? floorTop - lowest + 0.02f : (std::fabs(c.z - mid.z) < 1.8f ? c.z - mid.z : .6f);
        logf("car settled %.2f m from the middle, %.2f m up; its model reaches %.2f m below its middle and %.2f above, the floor's top is %.3f up: put %.2f m up%s",
             std::hypot(c.x - mid.x, c.y - mid.y), c.z - mid.z, -lowest, m.hi.z, floorTop, z, sane ? "" : " (the sizes looked wrong: as before)");
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v, Vector3{mid.x, mid.y, mid.z + z, 0}, FALSE, FALSE, FALSE, -1.0f);
        ENTITY::SET_ENTITY_HEADING(v, kCarTurn);
        VEHICLE::SET_VEHICLE_STEER_BIAS(v, 0.f);
    }
} g_studio;

bool playing() {
    const Ped me = PLAYER::PLAYER_PED_ID();
    return me.valid() && yes(ENTITY::DOES_ENTITY_EXIST(me)) && !yes(DLC::GET_IS_LOADING_SCREEN_ACTIVE()) && yes(CAM::IS_SCREEN_FADED_IN());
}
float away() {
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), FALSE);
    return std::hypot(p.x - g_studio.mid.x, p.y - g_studio.mid.y);
}
// Before every photograph: the studio comes along when the player is far from it. g_moved counts the moves.
uint32_t g_moved = 0, g_left = 0;  // g_left: only those because the player went too far from it
bool wellPlaced() {  // the player still above it, roughly: with the detail forced, the camera's place no longer matters
    const Vector3 me = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), FALSE);
    return std::hypot(me.x - g_studio.mid.x, me.y - g_studio.mid.y) < kAwayMost;
}
void comeAlong() {
    if (!g_studio.up || (wellPlaced() && g_studio.stayed("before a picture"))) return;
    g_moved++;
    if (!wellPlaced()) g_left++;
    if (!g_studio.follow()) g_studio.down(), logf("studio taken down");
}
// Frames of the studio as it is now, while it stays where it has to be. false: it had to move, or stands wrong.
bool freshFrames(int n) {
    const uint32_t moved = g_moved;
    for (int i = 0; i < n; i++) {
        camera::frame();
        if (!wellPlaced()) return g_moved++, g_left++, false;
    }
    return moved == g_moved;
}
uint32_t sumOf(const still::Layer& l) {
    uint32_t sum = 0;
    for (int y = l.height / 8; y < l.height * 7 / 8; y += 40)
        for (int x = l.width / 8; x < l.width * 7 / 8; x += 40) sum = sum * 31 + l.at(x, y);
    return sum;
}

studio::Plane plane(const still::Layer& a) {
    studio::Plane p;
    if (!a.data || a.width <= 0 || a.height <= 0 || a.pitch < a.width * 4) return p;
    p.w = a.width, p.h = a.height, p.px.resize(static_cast<size_t>(a.width) * a.height);
    for (int y = 0; y < a.height; y++) memcpy(&p.px[static_cast<size_t>(y) * a.width], a.data + static_cast<size_t>(y) * a.pitch, static_cast<size_t>(a.width) * 4);
    return p;
}
// The layers belong to the game until they are released: a copy of our own, for the photo.
void keepLayers(const still::Layers& l, const still::Result& r, studio::Shot& s) {
    s.paint = plane(l.paint), s.relief = plane(l.surface), s.mirror = plane(l.mirror), s.object = plane(l.kind), s.coat = plane(l.coat);
    s.empty = plane(g_studio.emptyLayer[g_studio.view(static_cast<int>(l.angle))]);
    s.x0 = r.car.x0, s.y0 = r.car.y0, s.x1 = r.car.x1, s.y1 = r.car.y1, s.angle = l.angle, s.scale = g_studio.scale;
    s.wide = (std::min)(g_studio.carSize.x, g_studio.carSize.y), s.length = (std::max)(g_studio.carSize.x, g_studio.carSize.y), s.high = g_studio.carSize.z;
}
template <class F> void apart(const F& work) {  // on a thread of its own, the game runs on
    // The work's own copy of what it needs, and its end, lie on the heap: the script's stack may go first when the plugin is unloaded.
    const auto done = std::make_shared<std::atomic<bool>>(false);
    g_apart++;
    std::thread([work, done] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); try { work(); } catch (...) {} *done = true, g_apart--; }  /* out of memory: what is missing is noticed later */).detach();
    while (!*done) camera::frame();
}
still::Layer keep(const still::Layer& l, std::vector<uint8_t>& to) {
    to.assign(l.data, l.data + static_cast<size_t>(l.pitch) * l.height);
    return {to.data(), l.width, l.height, l.pitch};
}
void waitMs(int ms) {  // of play: a pause menu in between counts as one frame
    for (int64_t left = ms; left > 0;) {
        const uint64_t from = GetTickCount64();
        camera::frame();
        left -= static_cast<int64_t>((std::min)(GetTickCount64() - from, uint64_t{100}));
    }
}
const char* g_trouble = nullptr;  // what is wrong with the studio itself: no other car would come out either

// The empty studio's paint layer: what differs from it later is the car. First the picture has to be alive: with another angle of the camera it must change.
// An old picture taken for the empty studio would put the outline of whatever was in it into every still.
bool shootEmpty(int angle) {
    if (g_studio.emptyLayer.count(g_studio.view(angle))) return true;
    uint32_t sums[2] = {};
    const uint32_t drawn = camera::g_frames;
    const char* why = nullptr;
    for (int k = 0; k < 2 && !why; k++) {  // with another angle, then with this one
        comeAlong();
        camera::g_angle = static_cast<float>(k ? angle : angle == 36 ? 50 : 36);
        if (!freshFrames(12)) { why = "the studio would not stay behind the camera"; break; }
        if (!camera::copyLayers()) { why = "no copy of the layers"; break; }
        const still::Layer l = camera::layerOf(1);
        if (l.data) g_layerWide = l.width, g_layerHigh = l.height;
        if (!l.data) why = "the copy holds no picture";
        else if (!wellPlaced()) why = "the studio had to move";
        else if (k < 2 && (sums[k] = sumOf(l), k) && sums[0] == sums[1]) why = "the mirror's picture stands still";
        else if (k == 1) apart([&] { g_studio.emptyLayer[g_studio.view(angle)] = keep(l, g_studio.empty[g_studio.view(angle)]);
            if (const still::Layer f = camera::layerOf(2); f.data) g_studio.emptyFacing[g_studio.view(angle)] = keep(f, g_studio.facing[g_studio.view(angle)]); });
        camera::releaseLayers();
    }
    camera::g_angle = static_cast<float>(angle);
    if (why) logf("the empty studio: %s (%u frames through our camera)", why, camera::g_frames - drawn), g_trouble = why;
    return g_studio.emptyLayer.count(g_studio.view(angle)) != 0;
}

uint32_t g_lastSum = 0;
// The still of the car in the studio. When it doesn't come out, the empty studio is photographed anew where it stands now; too large for the view: with a wider one.
bool shoot(const cars::Car& c, studio::Shot& kept) {
    const auto emptyAgain = [&](int angle) {
        camera::g_angle = static_cast<float>(angle), g_studio.emptyLayer.erase(g_studio.view(angle));
        ENTITY::SET_ENTITY_VISIBLE(g_studio.car[0], FALSE), waitMs(700);
        const bool ok = shootEmpty(angle);
        ENTITY::SET_ENTITY_VISIBLE(g_studio.car[0], TRUE), waitMs(700);
        return ok;
    };
    int nothing = 0;  // so often there was no car to be seen
    bool roomAbove = false;  // made for something that reached out at the top
    for (int attempt = 0; attempt < 4; attempt++) {
        comeAlong();
        const int angle = static_cast<int>(camera::g_angle);
        const bool fresh = freshFrames(12);
        if (!camera::copyLayers()) return g_trouble = "no copy of the layers", logf("no copy of the car"), false;
        const bool stayed = fresh && wellPlaced();
        still::Layers l{camera::layerOf(1), camera::layerOf(2), camera::layerOf(3), camera::layerOf(4), camera::layerOf(6), static_cast<float>(angle)};
        still::Result r;
        apart([&] { r = still::cut(l, g_studio.emptyLayer[g_studio.view(angle)], g_studio.emptyFacing[g_studio.view(angle)], kWidth, kHeight); });  // read where the card's copies are: they stay until released
        const still::Layer& paint = l.paint;
        if (!r.why && (r.car.x0 > paint.width * .45f || r.car.x1 < paint.width * .55f || (g_studio.scale <= 1 && angle >= 36 && (r.car.y0 > paint.height * .5f || r.car.y1 < paint.height * .5f)) || r.car.x0 < 16 || r.car.y0 < 16)) r.why = "not where the car stands";
        if (!r.why && !roomAbove && (r.car.x1 - r.car.x0 < paint.width / 6 || r.car.y1 - r.car.y0 < paint.height / 8)) r.why = "too small for a car";
        if (!stayed) r.why = "the studio had to move";
        const uint32_t sum = l.paint.data ? sumOf(l.paint) : 0;
        if (!r.why && sum == g_lastSum) r.why = "the same picture as the car before";  // an old one
        if (!r.why) g_lastSum = sum;
        if (!r.why) apart([&] { keepLayers(l, r, kept); });
        camera::releaseLayers();
        if (!r.why && roomAbove && attempt < 3) {  // now its real height shows: from no further than that needs
            roomAbove = false;
            const float tall = static_cast<float>(r.car.y1 - r.car.y0) / paint.height * 2 * std::tan(18 * kPi / 180) * 6.845f * g_studio.scale * 1.05f, was = g_studio.carSize.z;
            g_studio.carSize.z = (std::min)(was, tall);
            const float to = g_studio.wallScale();
            if (to < g_studio.scale * .85f && g_studio.rebuild(to) && emptyAgain(36)) continue;
            if (!g_studio.up) return false;
        }
        if (!r.why) {
            logf("car %08X: picture from %d..%d x %d..%d, studio %.0f m to the side of the player", c.key, r.car.x0, r.car.x1, r.car.y0, r.car.y1, away());
            return true;
        }
        logf("car %08X: %s (%d..%d x %d..%d of %d x %d), studio %.0f m away, our mirror drawn %d", c.key, r.why, r.car.x0, r.car.x1, r.car.y0, r.car.y1, g_layerWide, g_layerHigh, away(), camera::drawing());
        // Four times nothing to be seen: something is wrong with this studio (seen 2026-12-25 with one that was set up while the save was still loading; it stood there for
        // every later try, and each failed the same way). It goes, and the next one stands somewhere else.
        if (strstr(r.why, "no car") && ++nothing == 4) return g_studio.skip = (g_studio.skip + 1) % 8, g_studio.down(), logf("nothing can be seen in this studio: the next one stands elsewhere"), false;
        const bool wider = strstr(r.why, "edge") || (g_studio.scale > 1 && r.car.x1 > r.car.x0 && (r.car.x0 < 16 || r.car.y0 < 16)) || (r.car.x1 > r.car.x0 && (r.car.x0 < 16 || r.car.y0 < 16) && r.car.x1 - r.car.x0 > paint.width / 3);
        // Not even with the wider angle, or already before the wall: from further away.
        const bool further = wider && (g_studio.scale > 1 || angle == 50);
        if (attempt < 3 && further) {
            const bool top = attempt == 0 && g_studio.scale > 1 && r.car.y0 < 16 && r.car.x0 >= 16 && r.car.x1 <= paint.width - 16 && r.car.y1 <= paint.height - 16;
            const float to = top ? g_studio.taller() : g_studio.scale * 1.25f;
            roomAbove = top;
            if (to > kMostScale || !g_studio.rebuild(to)) return false;
        }
        if (attempt < 3 && !emptyAgain(further ? 36 : wider ? 50 : angle)) return false;
    }
    return false;
}

// What is put on a vehicle (a boat's roof, what lies on its deck) are objects of their own, and each is left out from some distance on, times the zoom of the player's
// camera: in the studio, some 110 m from it, they came and went from one copy to the next (2026-12-25). So all that hang on the one in the studio show from any distance.
void partsFromAfar() {
    const Vehicle v = g_studio.car[0];
    const int set = nat::invoke<int>(0xCCDFF9A55E50E9F7ull, FALSE);  // CREATE_ITEMSET
    if (!set) return;
    const int n = nat::invoke<int>(0xF9ACE1E1A64A83B4ull, ENTITY::GET_ENTITY_COORDS(v, FALSE), g_studio.reach() + 3, set, 3);  // _GET_ENTITIES_NEAR_POINT: objects
    for (int i = 0; i < n && i < 400; i++) {
        const Object o = nat::invoke<Object>(0xAFE31A23E7FECC6Dull, nat::invoke<int>(0xF05489EDD8A5D1D3ull, i, set));  // _GET_OBJECT_FROM_INDEXED_ITEM
        if (o.valid() && nat::invoke<BOOL>(0x6B68FAC1EAB5C3ADull, o, v)) nat::invoke<void>(0x58378840A04BF80Full, o, 2000);  // IS_ENTITY_ATTACHED_TO_ENTITY, SET_ENTITY_LOD_DIST
    }
    nat::invoke<void>(0xEFAB646D8ED43960ull, set);  // DESTROY_ITEMSET
}

// A car just made may still change while its model and paint come in (not proven: what looked like that on 2026-12-17 may have been the camera zooming). So
// before the photograph: copies of the paint layer a second apart until two show next to no change (an unchanged studio: under 0.008 of the samples), at most 5.
bool settled() {
    std::vector<uint32_t> last, now;
    int calm = 0, copies = 0;
    float change = -1;
    for (; copies < 5 && calm < 1; copies++) {
        partsFromAfar();  // each time: they come one after the other
        if (!camera::copyLayers()) return g_trouble = "no copy of the layers", false;
        const still::Layer l = camera::layerOf(1);
        now.clear();
        if (l.data)
            for (int y = l.height / 8; y < l.height * 7 / 8; y += 16)
                for (int x = l.width / 8; x < l.width * 7 / 8; x += 16) now.push_back(l.at(x, y));
        camera::releaseLayers();
        if (now.empty()) return false;
        if (last.size() == now.size()) {
            size_t n = 0;
            for (size_t i = 0; i < now.size(); i++) n += still::differs(now[i], last[i]);
            change = static_cast<float>(n) / now.size();
            calm = change < 0.02f ? calm + 1 : 0;
        }
        last.swap(now);
        if (calm < 1) waitMs(400);  // was 900 while the studio followed the camera
    }
    logf("car settled after %d copies (last change %.4f)", copies, change);
    return true;  // a car that keeps changing is photographed all the same
}

uint64_t detailRecord(Vehicle v);
int detailLevel(Vehicle v);
// Forcing the detail (2026-12-18). The car's update (0x3D43BD0) asks 0x4E6F7B0(record, the car's object, distance, scale) for the level it wants: the number
// of the model's own distance steps the car is past, 0 the nearest. It keeps that between a global least level and 4 (+0x4B0), and then steps the level it
// draws (+0x4AC, read from [0x4E34680(id) +0x10] +0xC4) one at a time towards it. Found with a hardware watch on +0x4AC (probe13): the only game code that
// changed it is at 0x3D44A47. The hook answers 0 for the one car in g_forced (its object) and asks the game for every other car.
std::atomic<uint64_t> g_forced{0};
using Wanted = int (*)(uint64_t, uint64_t, float, float);
Wanted g_wanted = nullptr;
int hkWanted(uint64_t record, uint64_t object, float distance, float scale) { return object && object == g_forced ? 0 : g_wanted(record, object, distance, scale); }
uint64_t objectOf(Vehicle v) {
    alignas(16) Vehicle h = v;
    return game<uint64_t>(0xD35050, &h);
}
// The car's record that VEHICLE::IS_VEHICLE_HIGH_DETAIL reads: 0x4E68150(object +0x9C).
uint64_t detailRecord(Vehicle v) {
    alignas(16) Vehicle h = v;
    const uint64_t e = game<uint64_t>(0xD35050, &h);
    if (!e || !readable(e + 0x9C, 4)) return 0;
    return game<uint64_t>(0x4E68150, *reinterpret_cast<uint32_t*>(e + 0x9C));
}
// The level it is drawn at, +0x4AC of that record. Measured with the bike: 1 at 14 m, 2 at 24 and 34 m, 3 from 44 m (view 50 degrees); in the pictures
// 1 and 2 are its own model, 3 the simple one. 0 only when forced. -1: no record.
int detailLevel(Vehicle v) {
    const uint64_t r = detailRecord(v);
    return r && readable(r + 0x4AC, 4) ? *reinterpret_cast<int32_t*>(r + 0x4AC) : -1;
}


// One car: the copy, its place in the studio, then its layers. The copy always goes again.
bool record(const cars::Car& c, studio::Shot& kept) {
    camera::g_angle = 36;
    comeAlong();
    if (!g_studio.up) return false;
    bool ok = cars::spawn(c, g_studio.from(0, 0, .8f), kCarTurn, &g_studio.car[0]);
    if (ok) {
        g_forced = objectOf(g_studio.car[0]);
        const float needs = g_studio.needs();
        g_studio.stand();
        if (needs != g_studio.scale || (needs > 1 && g_studio.reach() > g_studio.wallAt + .1f)) {
            ENTITY::SET_ENTITY_VISIBLE(g_studio.car[0], FALSE);
            ok = g_studio.rebuild(needs);
            if (ok) waitMs(700), ok = shootEmpty(36);
            if (g_studio.car[0].valid()) ENTITY::SET_ENTITY_VISIBLE(g_studio.car[0], TRUE), waitMs(300);
        }
        if (const int angle = g_studio.lens(); ok && angle != 36) {
            ENTITY::SET_ENTITY_VISIBLE(g_studio.car[0], FALSE);
            if (!g_studio.emptyLayer.count(g_studio.view(angle))) waitMs(300);
            ok = shootEmpty(angle), camera::g_angle = static_cast<float>(angle);
            if (g_studio.car[0].valid()) ENTITY::SET_ENTITY_VISIBLE(g_studio.car[0], TRUE), waitMs(300);
            else ok = false;
        }
    }
    if (ok) {
        const uint64_t asked = GetTickCount64();
        int level = detailLevel(g_studio.car[0]);
        while ((level < 0 || level > 1) && GetTickCount64() - asked < 3000) camera::frame(), level = detailLevel(g_studio.car[0]);
        ok = g_studio.stayed("with the car") && settled();
        const int drawn = detailLevel(g_studio.car[0]);
        logf("car %08X: detail level %d", c.key, drawn);
        ok = ok && drawn >= 0 && drawn <= 2 && shoot(c, kept) && !kept.paint.px.empty();
    }
    g_forced = 0;
    g_studio.removeCar();
    for (int i = 0; i < 8; i++) camera::frame();
    return ok;
}


bool giveBack() {
    g_studio.down(), camera::g_on = false;
    g_studio.empty.clear(), g_studio.emptyLayer.clear(), g_studio.facing.clear(), g_studio.emptyFacing.clear();  // some 10 MB
    for (int i = 0; i < 30; i++) frame();
    if (camera::g_hooked) camera::putBack(), camera::g_hooked = false;
    camera::g_drawing = false;  // only its hook would say so, and that is gone
    for (int i = 0; i < 30; i++) frame();
    return true;
}

// ---- The photos ----
// One file for each look of a car, KEY-LOOK.png: a look that comes back needs no new photo. The oldest go, kKept stay.
constexpr size_t kKept = 4;
constexpr uint64_t kStyle = 2;  // another number: every photo is made again
struct File { uint64_t look = 0; fs::path path; };
std::mutex g_lock;  // all below
std::map<uint32_t, std::vector<File>> g_files;  // the newest last
// A page of the app, row by row, and the cars found for it.
struct Row { uint32_t number = 0, title = 0, kind = 0; bool operator==(const Row&) const = default; };
struct Rows { std::vector<Row> rows; std::vector<uint32_t> empty; std::vector<real::Owned> cars; bool found = false; };
Rows g_now, g_before;  // g_before: the last page whose cars were found
std::map<uint32_t, uint64_t> g_models;  // the model of each base kit, as the game says
std::map<uint32_t, real::Owned> g_known;  // every car seen with a record since the start: the game can drop the record of an impounded one
std::vector<std::pair<uint64_t, real::Owned>> g_byModel;  // the cars with a record, and the player's own without one, as the page was opened
std::atomic<unsigned> g_turn{0};

uint64_t lookOf(const cars::Car& c) { return cars::mix(c.look, &kStyle, sizeof(kStyle)); }
void readFolder() {
    struct Found { fs::file_time_type at; uint32_t key; File file; };
    std::vector<Found> all;
    std::error_code e;
    for (fs::directory_iterator i(g_folder, e), end; !e && i != end; i.increment(e)) {
        const std::wstring n = i->path().filename().wstring();
        unsigned key = 0;
        unsigned long long look = 0;
        int used = 0;
        std::error_code no;
        if (n.size() == 29 && swscanf_s(n.c_str(), L"%8X-%16llX.png%n", &key, &look, &used) == 2 && used == 29) all.push_back({i->last_write_time(no), key, {look, i->path()}});
    }
    std::stable_sort(all.begin(), all.end(), [](const Found& a, const Found& b) { return a.at < b.at; });
    std::lock_guard l(g_lock);
    for (Found& f : all) g_files[f.key].push_back(std::move(f.file));
}
bool has(const cars::Car& c) {
    std::lock_guard l(g_lock);
    const auto f = g_files.find(c.key);
    return f != g_files.end() && std::any_of(f->second.begin(), f->second.end(), [&](const File& x) { return x.look == lookOf(c); });
}
const char* save(const cars::Car& c, studio::Picture& p) {
    char n[60];
    snprintf(n, sizeof(n), "%08X-%016llX.png", c.key, static_cast<unsigned long long>(lookOf(c)));
    const fs::path to = g_folder / n, part = fs::path(to).replace_extension(".part");
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &in, nullptr) != Gdiplus::Ok) return "no GDI+";
    bool ok = false;
    {
        const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
        Gdiplus::Bitmap b(p.w, p.h, p.w * 4, PixelFormat32bppARGB, reinterpret_cast<BYTE*>(p.px.data()));
        ok = b.Save(part.c_str(), &png) == Gdiplus::Ok;
    }
    Gdiplus::GdiplusShutdown(token);
    if (!ok || !MoveFileExW(part.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) return DeleteFileW(part.c_str()), "the file could not be written";
    std::vector<fs::path> old;
    {
        std::lock_guard l(g_lock);
        std::vector<File>& f = g_files[c.key];
        f.push_back({lookOf(c), to});
        while (f.size() > kKept) old.push_back(f.front().path), f.erase(f.begin());
    }
    std::error_code e;
    for (const fs::path& o : old) fs::remove(o, e);
    g_turn++;
    return nullptr;
}

// ---- When ----
// The game says when something may have changed, so nothing is looked through while nothing happens.
std::atomic<uint32_t> g_why{0};  // 1 the start, 2 a save was loaded, 4 a car's look was stored, 8 a car was linked to its owner (registered, delivered, put away)
std::atomic<uint64_t> g_at{0};
std::atomic<uint32_t> g_loads{0};  // how many saves were loaded
void happened(uint32_t what) { g_at = GetTickCount64(), g_why |= what; }
constexpr uint32_t kSaveLoaded = 0x288F130, kLookStored = 0x1C729D0, kLinked = 0x3E96110;
constexpr CodeSum kSaveCode{kSaveLoaded, 10, 0x1CACC216594B0851ull}, kLookCode{kLookStored, 12, 0x045AA609D2BDB0DEull}, kLinkedCode{kLinked, 9, 0xAADE2A0778F4436Dull}, kWantedCode{0x4E6F7B0, 19, 0x1721E682A2F2DB37ull};
using Four = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t);
Four g_saveLoaded, g_lookStored, g_linked;
uint64_t hkSaveLoaded(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { const uint64_t r = g_saveLoaded(a, b, c, d); g_loads++, happened(2); return r; }
uint64_t hkLookStored(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { const uint64_t r = g_lookStored(a, b, c, d); happened(4); return r; }
uint64_t hkLinked(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { const uint64_t r = g_linked(a, b, c, d); happened(8); return r; }

bool install() {
    if (!camera::codeAsExpected() || !codeIs(kWantedCode) || !codeIs(volume::kVolumeCode) || !codeIs(kSaveCode) || !codeIs(kLookCode) || !codeIs(kLinkedCode) || !codeIs(cars::kFindInventoryCode))
        return logf("the game's code is not what was expected: no photos of your own cars"), false;
    const auto one = [](uint32_t at, auto ours, auto* was) { return !host::hook(at, reinterpret_cast<void*>(ours), reinterpret_cast<void**>(was)); };
    if (volume::install() && one(0x4E6F7B0, hkWanted, &g_wanted) && one(kSaveLoaded, hkSaveLoaded, &g_saveLoaded) && one(kLookStored, hkLookStored, &g_lookStored) && one(kLinked, hkLinked, &g_linked)) return true;
    host::unhook();
    return logf("a hook was refused: no photos of your own cars"), false;
}

constexpr uint64_t kApart = 60000;  // between two photos of the same car: a look that keeps changing must not keep the game busy
std::map<uint32_t, uint64_t> g_taken;
struct Retry { int times = 0; uint64_t look = 0, at = 0; };
std::map<uint32_t, Retry> g_retry;
// When a photo of that car may be taken: 0 not any more. now or before: at once.
uint64_t due(const cars::Car& c) {
    const auto t = g_taken.find(c.key);
    const uint64_t rest = t == g_taken.end() ? 1 : t->second + kApart;
    const auto r = g_retry.find(c.key);
    if (r == g_retry.end()) return rest;
    return r->second.times < 4 || r->second.look != c.look ? (std::max)(rest, r->second.at) : 0;  // another look has to wait too: it may change all the time
}
void failed(const cars::Car& c) {
    Retry& r = g_retry[c.key];
    r.look = c.look, r.at = GetTickCount64() + (60000ull << (std::min)(r.times, 2) * 2), r.times++;  // 1, 4, 16 minutes, then not again before the next start or change
}

// Why no photo can be taken at the moment, null when one can. Not inside a building: in the mod shop the mirror is not drawn, and the game stores looks there while
// the player still chooses. The photo waits until they are out, and then shows the look they left with. Nor where there is water below everywhere: the game puts a
// car made under water on its surface. And a copy of a saved car needs one of the game's few presets.
const char* obstacle() {
    Vector3 dry{};
    if (g_quit) return "the plugin ends";
    if (!playing()) return "the game is not being played";
    if (INTERIOR::GET_INTERIOR_FROM_ENTITY(PLAYER::PLAYER_PED_ID()) != 0) return "the player is inside a building";
    if (!g_studio.dryPlace(kDeep, dry)) return "water everywhere near the player";
    return cars::presetsTaken() >= cars::presets() ? "the game has no free preset" : nullptr;
}
// The car to take next: one the garage app shows, or showed last, before the others.
size_t nextOf(const std::vector<cars::Car>& todo) {
    std::lock_guard l(g_lock);
    for (const real::Owned& shown : g_now.found ? g_now.cars : g_before.cars)
        for (size_t i = 0; i < todo.size(); i++)
            if (todo[i].key == shown.key) return i;
    return 0;
}

// One car after the other. When something other than the car is the reason that a photo did not come out, the round ends there: every other car would fail the same
// way, some 6 s each. Only the car in hand counts a failure, and only when nothing the player or the game did explains it.
struct Round { int made = 0; const char* stop = nullptr; };
template <class Game> Round goThrough(std::vector<cars::Car> todo, Game& game) {
    Round r;
    int inARow = 0;
    while (!todo.empty()) {
        if ((r.stop = game.obstacle()) != nullptr) break;
        const size_t i = nextOf(todo);
        const cars::Car c = todo[i];
        todo.erase(todo.begin() + static_cast<ptrdiff_t>(i));
        const uint64_t from = GetTickCount64();
        const char* const why = game.take(c);
        logf("car %08X: %s, %llu ms", c.key, why ? why : "photo taken", static_cast<unsigned long long>(GetTickCount64() - from));
        if (!why) { r.made++, g_retry.erase(c.key), g_taken[c.key] = GetTickCount64(), inARow = 0; continue; }
        if ((r.stop = game.disturbed()) != nullptr) break;
        failed(c);
        if ((r.stop = game.trouble()) != nullptr) break;
        if (++inARow == 2) { r.stop = "two cars in a row did not come out"; break; }
    }
    return r;
}
// After a round that ended early: longer and longer until a photo comes out, 1 to 8 minutes.
uint64_t g_rest = 0;
int g_rests = 0;
void rest(bool made) {
    if (made) g_rests = 0;
    g_rest = GetTickCount64() + (60000ull << (std::min)(g_rests++, 3));
}

struct InGame {
    uint32_t loads = g_loads, left = 0;
    // A mirror of the game's own goes first, and nothing comes out while it is in sight.
    static bool ours() {
        for (int i = 0; i < 30 && !camera::drawing(); i++) camera::frame();
        return camera::drawing();
    }
    const char* obstacle() const {
        if (const char* why = ::obstacle()) return why;
        return loads != g_loads ? "a save was loaded" : !ours() ? "our mirror is not drawn" : nullptr;
    }
    const char* disturbed() const {
        if (const char* why = obstacle()) return why;
        return left != g_left || (g_studio.up && !wellPlaced()) ? "the player went too far from the studio" : nullptr;
    }
    static const char* trouble() { return g_trouble; }
    const char* take(const cars::Car& c) {
        struct Job { studio::Shot shot; cars::Car car; const char* why = nullptr; };
        const auto job = std::make_shared<Job>();
        job->car = c, left = g_left, g_trouble = nullptr;
        if (!g_studio.up && !g_studio.build()) return g_trouble = "no studio";
        if (!record(c, job->shot)) return "the car did not come out";
        apart([job] {
            try {
                studio::Picture p = studio::develop(job->shot, 508, 227, [] { return g_quit.load(); });
                job->why = p.why ? p.why : save(job->car, p);
            } catch (...) { job->why = "out of memory"; }
        });
        return job->why;
    }
};

void photograph(const std::vector<cars::Car>& todo) {
    const uint64_t began = GetTickCount64();
    if (!camera::install()) return rest(false);
    g_times = {}, g_skipTime = true;
    InGame game;
    Round r;
    camera::hold(), camera::g_angle = 36;
    // The mirror only once the studio stands and our camera looks at it: before that it would draw the world a second time.
    if (!g_studio.build()) r.stop = "no studio";
    else {
        camera::g_on = true;
        waitMs(2500);  // the walls come in
        if (!shootEmpty(36)) r.stop = "the empty studio did not come out";
        else r = goThrough(todo, game);
    }
    const std::string during = g_times.text();
    giveBack();
    logf("photos: %d of %d in %llu ms, %s", r.made, static_cast<int>(todo.size()), static_cast<unsigned long long>(GetTickCount64() - began), during.c_str());
    if (r.stop) logf("photos stopped: %s", r.stop);
    if (r.stop && !obstacle()) rest(r.made > 0);
    else if (r.made) g_rests = 0;
}

// The game knows the model of every base kit (its code at 0x4AAAD00 looks the kit up and gives the model's 64-bit key). Asked until it does.
void learnModels() {
    for (const cars::Car& c : cars::records()) {
        {
            std::lock_guard l(g_lock);
            g_known[c.key] = {c.key, c.base, lookOf(c)};
            if (g_models.count(c.base)) continue;
        }
        const uint64_t model = nat::invoke<uint64_t>(0x745232A5EAF4CDBFull, static_cast<int>(c.base));
        std::lock_guard l(g_lock);
        if (model) g_models[c.base] = model;
    }
}

constexpr uint64_t kSettled = 45000;  // of play without a break, after a start, a load or a black screen
void script() {
    if (host::gameBuild() != kBuild) return logf("not the game version this was made for: no photos of your own cars");
    g_base = host::gameBase();
    if (!g_base) return;
    if (!install()) { g_base = nullptr; return; }
    logf("photos of your own cars: ready, in %s", g_folder.string().c_str());
    happened(1);
    uint64_t last = GetTickCount64(), played = 0, again = 0;  // again: when one that failed is due
    uint32_t loads = g_loads;
    uint64_t learned = 0;
    for (;;) {
        host::wait(250);
        const uint64_t now = GetTickCount64();
        // The game still changes its picture up to 24 s after a save is loaded, and photos taken over that did not come out (2026-12-27).
        played += (std::min)(now - last, uint64_t{500}), last = now;
        if (loads != g_loads) g_rest = 0, g_rests = 0;
        if (loads != g_loads || !playing()) loads = g_loads, played = 0;
        if (played > 2000 && now - learned > 10000) learned = now, learnModels();
        if ((!g_why && !(again && now >= again)) || now - g_at < 3000 || played < kSettled || now < g_rest) continue;  // a moment for the game to finish what it is at
        if (obstacle()) { host::wait(1000); continue; }
        const uint32_t why = g_why.exchange(0);
        again = 0;
        std::vector<cars::Car> todo;
        const std::vector<cars::Car> all = cars::all((why & (1 | 2 | 8)) != 0);
        if (all.empty() && (why & 3) && now - g_at < 120000) { g_why |= why; host::wait(5000); continue; }  // the save may not be read yet
        for (const cars::Car& c : all)
            if (const uint64_t at = due(c); !has(c) && at && at <= now) todo.push_back(c);
        if (!todo.empty() || (why & 3)) logf("your cars: %d, %d without a photo of how they look now", static_cast<int>(all.size()), static_cast<int>(todo.size()));
        if (!todo.empty()) photograph(todo);
        for (const cars::Car& c : all)
            if (!has(c)) {
                const uint64_t at = due(c), soon = GetTickCount64() + 10000;
                if (at) again = again ? (std::min)(again, (std::max)(at, soon)) : (std::max)(at, soon);
            }
    }
}

// ---- The rows ----
// The app shows three lists: cars that are out, impounded, in the garage. While it fills them, its script holds the cars themselves as three lists too, the addresses
// side by side: out, garage, impounded. Every row has its number, counted through all three in the order of the screen, "Empty" rows too.
// A list: its kind, +8 its array, +0x10 how many. An array: +8 how many, +0x10 the size of one, its elements from +0x28. An element of a row list is a box, +8 the row.
// Script memory lies elsewhere under another runner: an address counts when it is close to the page the game is adding a row to.
uint64_t g_field = 0;  // that page; script thread only, like all below
constexpr bool nearPage(uint64_t p, uint64_t page) { return p >= 0x10000 && !(p & 7) && (p > page ? p - page : page - p) < 0x10000000; }
bool inScript(uint64_t p) { return nearPage(p, g_field); }

// The keys of a list of cars, and how many of them are the player's; false when it is no such list.
bool keysOf(uint64_t list, const std::vector<uint32_t>& ours, std::vector<uint32_t>& keys, size_t& known) {
    const uint64_t array = get<uint64_t>(list + 8);
    const uint32_t n = get<uint32_t>(list + 0x10);
    keys.clear();
    if (!n) return true;
    if (n > 1000 || !inScript(array) || get<uint32_t>(array + 0x10) != 0x40 || n > get<uint32_t>(array + 8)) return false;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t key = get<uint32_t>(array + 0x28 + 0x40ull * i + 0x34);
        known += std::find(ours.begin(), ours.end(), key) != ours.end();
        keys.push_back(key);
    }
    return true;
}
// At least half of all the cars have to be the player's, counted over the three lists together (ViceGaragePics 0.3.4): an impounded car whose look the game
// had dropped, alone in its list, cost all the others their pictures.
bool listsAt(const uint64_t (&at)[3], const std::vector<uint32_t>& ours, std::vector<uint32_t>& out) {
    if (!inScript(at[0]) || !inScript(at[1]) || !inScript(at[2]) || at[0] == at[1] || at[1] == at[2] || at[0] == at[2]) return false;
    const uint64_t kind = get<uint64_t>(at[0]);
    if (!kind || get<uint64_t>(at[1]) != kind || get<uint64_t>(at[2]) != kind) return false;
    std::vector<uint32_t> garage, impounded;
    size_t known = 0;
    if (!keysOf(at[0], ours, out, known) || !keysOf(at[1], ours, garage, known) || !keysOf(at[2], ours, impounded, known)) return false;
    if (const size_t all = out.size() + garage.size() + impounded.size(); !all || known * 2 < all) return false;
    out.insert(out.end(), impounded.begin(), impounded.end()), out.insert(out.end(), garage.begin(), garage.end());
    return true;
}
// Looks for the three in the memory from 128 KB before the page to 4 KB after it, nearest first. Read this way a page that isn't there costs no fault.
bool scan(uint64_t field, const std::vector<uint32_t>& ours, std::vector<uint32_t>& out) {
    constexpr uint32_t kBack = 0x20000, kAhead = 0x1000;
    static std::vector<uint64_t> mem;
    if (field < 0x10000 + uint64_t{kBack}) return false;
    const uint64_t end = (field & ~uint64_t{0xFFF}) + kAhead, start = end - kBack - kAhead;
    mem.assign((kBack + kAhead) / 8, 0);
    for (uint64_t p = start; p < end; p += 0x1000) {
        SIZE_T got = 0;
        uint8_t* const to = reinterpret_cast<uint8_t*>(mem.data()) + (p - start);
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(p), to, 0x1000, &got) || got != 0x1000) memset(to, 0, 0x1000);
    }
    for (size_t i = mem.size() - 2; i-- > 0;) {
        const uint64_t at[3] = {mem[i], mem[i + 1], mem[i + 2]};
        if (listsAt(at, ours, out)) return true;
    }
    return false;
}
bool isEmpty(uint64_t row) { return !get<uint64_t>(row + 0x10) && !get<uint32_t>(row + 0x18) && get<uint32_t>(row + 0x30) == 1; }  // no name, no icon, switched off

void addRow(uint64_t field, uint32_t title) {
    if (!g_base) return;
    g_field = field;
    const uint64_t list = get<uint64_t>(field), array = get<uint64_t>(list + 8);
    const uint32_t n = get<uint32_t>(list + 0x10);
    if (!inScript(list) || !inScript(array) || !n || n > 512 || n > get<uint32_t>(array + 8) || get<uint32_t>(array + 0x10) != 8) return;
    const uint64_t row = get<uint64_t>(get<uint64_t>(array + 0x28 + 8ull * (n - 1)) + 8);
    const uint32_t number = get<uint32_t>(row + 8);
    if (!inScript(row) || number >= 1000) return;
    static uint64_t searched = 0;  // the page the cars were last looked for
    static uint64_t searchedAt = 0;
    const uint64_t now = GetTickCount64();
    if (!number && n == 1) {  // the first row of a page
        const std::vector<cars::Car> known = cars::records();
        const std::vector<uint32_t> owned = cars::ownedKeys(false);
        std::lock_guard l(g_lock);
        std::map<uint32_t, real::Owned> now_;
        for (const uint32_t key : owned)
            if (const auto k = g_known.find(key); k != g_known.end()) now_[key] = k->second;
        for (const cars::Car& c : known) now_[c.key] = g_known[c.key] = {c.key, c.base, lookOf(c)};
        g_byModel.clear();
        for (const auto& [key, car] : now_)
            if (const auto m = g_models.find(car.base); m != g_models.end()) g_byModel.push_back({m->second, car});
        if (g_now.found) g_before = std::move(g_now);
        g_now = {}, searched = 0, g_turn++;
    }
    const bool empty = isEmpty(row);
    {
        std::lock_guard l(g_lock);
        if (g_now.rows.size() >= 1000 || std::any_of(g_now.rows.begin(), g_now.rows.end(), [&](const Row& r) { return r.number == number; })) return;
        g_now.rows.push_back({number, title, get<uint32_t>(row + 0x18)}), g_turn++;
        if (empty) return g_now.empty.push_back(number);
    }
    if (searched == field && now - searchedAt < 5000) return;  // one search for a page
    searched = field, searchedAt = now;
    // A car is theirs by its record or by who owns it: the game can drop the look of one that stays registered.
    const std::vector<cars::Car> saved = cars::records();
    const std::vector<uint32_t> owned = cars::ownedKeys(false);
    std::vector<uint32_t> ours = owned, keys;
    for (const cars::Car& c : saved) ours.push_back(c.key);
    // Not found: the page before still holds when every row is the same, see page(). Otherwise by the model, see onlyOne().
    // Opened again without the phone being closed, the page lies far from the lists; what it points to still lies by them (ViceGaragePics 0.3.4).
    if (!scan(field, ours, keys) && !scan(list, ours, keys)) {
        std::lock_guard l(g_lock);
        logf("the app's page: its cars were not found beside it, %d cars known by their model", static_cast<int>(g_byModel.size()));
        return;
    }
    std::vector<real::Owned> found;
    bool unknown = false;
    for (const uint32_t key : keys) {
        std::lock_guard l(g_lock);
        const auto k = g_known.find(key);  // no record any more: as it was last seen, else its last photo
        found.push_back(k == g_known.end() ? real::Owned{key, 0, 0} : k->second);
        unknown = unknown || std::find(owned.begin(), owned.end(), key) == owned.end();
    }
    if (unknown) happened(8);  // a car we don't know to be the player's: the script looks through what they own again
    std::lock_guard l(g_lock);
    logf("the app's page: %d cars found beside it, %d known by their model", static_cast<int>(found.size()), static_cast<int>(g_byModel.size()));
    g_now.cars = std::move(found), g_now.found = true, g_turn++;
}
}  // namespace

namespace real {
const char* start(const vise_host_api_v1* api, const fs::path& folder) {
    if (const char* why = host::take(api)) return why;
    g_quit = false, g_folder = folder;
    std::error_code e;
    fs::create_directories(folder, e);
    if (!fs::is_directory(folder, e)) return host::drop(), "its folder could not be made";
    readFolder();
    return host::script(script) ? nullptr : (host::drop(), "VISE gave it no script");
}
void stop() {
    g_quit = true, camera::g_on = false;
    if (camera::g_hooked) Sleep(150), camera::putBack(), camera::g_hooked = false, camera::g_drawing = false, Sleep(100);
    for (int i = 0; g_apart && i < 300; i++) Sleep(10);  // it gives up within a moment
    g_base = nullptr;
    host::drop();
}
void rowAdded(uint64_t field, uint32_t title) noexcept try { addRow(field, title); } catch (...) {}
Page page() {
    std::lock_guard l(g_lock);
    if (g_now.found) return {g_now.cars, g_now.empty};
    const bool known = std::all_of(g_now.rows.begin(), g_now.rows.end(), [](const Row& r) { return r.title || !r.kind; });
    return {known && !g_now.rows.empty() && g_now.rows == g_before.rows ? g_before.cars : std::vector<Owned>{}, g_now.empty};
}
fs::path photo(const Owned& car) {
    std::lock_guard l(g_lock);
    const auto f = car.key ? g_files.find(car.key) : g_files.end();
    if (f == g_files.end() || f->second.empty()) return {};
    for (const File& x : f->second) if (x.look == car.look) return x.path;
    return f->second.back().path;
}
Owned onlyOne(uint64_t model) {
    std::lock_guard l(g_lock);
    Owned found;
    for (const auto& [m, car] : g_byModel)
        if (m == model) {
            if (found.key) return {};
            found = car;
        }
    return found;
}
unsigned turn() { return g_turn; }
}  // namespace real
