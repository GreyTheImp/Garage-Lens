// Garage Lens snapshots: Windows/Vodka adaptation of the MIT-licensed ViceGaragePics capture engine.
#include "volume.h"
#include "cars.h"
#include "snapshots.h"
#include "worker.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <mutex>
#include <array>
#include <memory>
#include <thread>
#include <system_error>

namespace fs=std::filesystem;
namespace {
fs::path g_folder;
SnapshotWorker* g_worker=nullptr;
using PerfClock=std::chrono::steady_clock;
double elapsedMs(PerfClock::time_point start) {
    return std::chrono::duration<double,std::milli>(PerfClock::now()-start).count();
}

std::atomic<bool> g_stop{false};
std::atomic<bool> g_enabled{true};
struct Picture { uint64_t look; uint64_t model; std::shared_ptr<const std::vector<uint32_t>> pixels; };
std::mutex g_picsMutex;
std::map<uint32_t,Picture> g_pics;
struct Record {uint64_t look=0,model=0;uint32_t base=0;bool operator==(const Record&) const=default;};
std::map<uint32_t,Record> g_records;
uint64_t g_revision=1;
void invalidateRecords() { std::lock_guard lock(g_picsMutex);g_records.clear();g_pics.clear();++g_revision; }
fs::path fileOf(const cars::Car& car) {
    char name[64]; snprintf(name,sizeof(name),"%08X-%016llX.pic",car.key,static_cast<unsigned long long>(car.look));
    return g_folder/name;
}
bool load(const cars::Car& car,std::vector<uint32_t>& pixels) {
    std::ifstream input(fileOf(car),std::ios::binary);
    uint32_t header[3]{};
    if (!input.read(reinterpret_cast<char*>(header),sizeof(header)) || header[0]!=0x31504756) return false;
    const bool current = header[1]==kSnapshotWidth && header[2]==kSnapshotHeight;
    const bool legacy = header[1]==kLegacySnapshotWidth && header[2]==kLegacySnapshotHeight;
    if (!current && !legacy) return false;
    pixels.resize(size_t(header[1])*header[2]);
    return bool(input.read(reinterpret_cast<char*>(pixels.data()),pixels.size()*sizeof(uint32_t))) && input.peek()==EOF;
}
void save(const cars::Car& car,const std::vector<uint32_t>& pixels) {
    std::error_code ec; fs::create_directories(g_folder,ec); if(ec) return logf("cannot create snapshot cache");
    auto path=fileOf(car), temp=path; temp+=".tmp";
    uint32_t header[]={0x31504756,kSnapshotWidth,kSnapshotHeight};
    std::ofstream output(temp,std::ios::binary|std::ios::trunc);
    output.write(reinterpret_cast<const char*>(header),sizeof(header));
    output.write(reinterpret_cast<const char*>(pixels.data()),pixels.size()*sizeof(uint32_t)); output.close();
    if(output && MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return;
    fs::remove(temp,ec);logf("cannot persist car %08X's snapshot",car.key);
}
std::shared_ptr<const std::vector<uint32_t>> show(const cars::Car& car,std::vector<uint32_t> pixels) {
    if(pixels.size()!=size_t(kSnapshotWidth)*kSnapshotHeight &&
       pixels.size()!=size_t(kLegacySnapshotWidth)*kLegacySnapshotHeight) return {};
    std::lock_guard lock(g_picsMutex);
    auto record=g_records.find(car.key);
    if(record==g_records.end() || record->second.look!=car.look) return {};
    auto picture=std::make_shared<const std::vector<uint32_t>>(std::move(pixels));
    g_pics[car.key]={car.look,record->second.model,picture};
    ++g_revision;return picture;
}
struct CacheLoad {
    uint64_t look=0;
    std::atomic<bool> done{false};
    std::vector<uint32_t> pixels;
};
std::shared_ptr<CacheLoad> requestCache(const cars::Car& car) {
    auto job=std::make_shared<CacheLoad>();job->look=car.look;
    if(!g_worker->post([car,job] {
        const auto began=PerfClock::now();
        try {if(!load(car,job->pixels))job->pixels.clear();}catch(...){job->pixels.clear();}
        const auto ms=elapsedMs(began);
        if(ms>10)logf("performance: background cache read %.1f ms",ms);
        job->done.store(true,std::memory_order_release);
    }))job->done=true;
    return job;
}
void persist(const cars::Car& car,std::shared_ptr<const std::vector<uint32_t>> picture) {
    g_worker->post([car,picture=std::move(picture)] {
        const auto began=PerfClock::now();save(car,*picture);
        const auto ms=elapsedMs(began);
        if(ms>10)logf("performance: background cache write %.1f ms",ms);
    });
}
struct Again { uint64_t at=0;int tries=0; };
std::map<uint32_t,Again> g_again;
void wait(uint32_t key) {auto& retry=g_again[key];retry.at=GetTickCount64()+std::min(300000,30000<<std::min(retry.tries++,4));}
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
        g_skipTime = true;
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
    bool dryPlace(float depth, Vector3& out) const {
        const Vector3 below = under(depth);
        static const float kRing[] = {0, 40, 80, 120};
        for (const float r : kRing)
            for (int k = 0; k < (r ? 8 : 1); k++) {
                const float a = k * kPi / 4;
                const Vector3 at{below.x + r * std::cos(a), below.y + r * std::sin(a), below.z, 0};
                alignas(16) float h[4] = {};
                if (nat::invoke<bool>(0x5D9D3FC0230C96F5ull, at, reinterpret_cast<Any>(h))) continue;
                out = at;
                return true;
            }
        return false;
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
    // As nearAddress as the detail rule asks, but under everything: the game tells how far an object is above the ground, and for one below the ground how far the
    // ground is above it (60 m under the player on a roof 34 m up: -26.8). The roof of the studio is 4.4 m above its floor; the first panel's middle 2.15 m.
    Vector3 seen{};  // where the player's camera was when the studio was put here
    // To below the player; shallower when the game will not leave it at the usual depth. false: nowhere it stays.
    bool follow() {
        for (const float depth : {kDeep, kShallower}) {
            Vector3 to{};
            if (!dryPlace(depth, to)) { logf("studio: water everywhere nearAddress the player"); return false; }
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
            ENTITY::SET_ENTITY_HEADING(car[0], yaw);
        }
        aim();
    }
    void removeCar() {
        if (car[0].valid()) VEHICLE::DELETE_VEHICLE(reinterpret_cast<Any>(&car[0]));
        car[0] = {};
    }
    void forgetWalls() {  // and the narrow views: a copy can be over 30 MB
        for (auto i = empty.begin(); i != empty.end();)
            if (i->first >= 1000 || i->first < 36) emptyLayer.erase(i->first), emptyFacing.erase(i->first), facing.erase(i->first), i = empty.erase(i);
            else ++i;
    }
    void removeParts() {
        for (int i = 0; i < n; i++) ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&parts[i][0]));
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
        ENTITY::SET_ENTITY_HEADING(v, yaw);
        camera::frame();
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(v, FALSE);
        // So far down the game lets no car fall onto the floor: it stays where it was made, 0.8 m above the middle of the floor. For a lifted truck with big
        // wheels that is too low, the floor hid the lower part of its tyres and they were keyed out with it (the grey Caracara, 2026-12-18). So the car's own
        // model says how far its lowest point is below its middle, and that point goes onto the floor's top (half a panel's thickness above the floor's middle).
        const uint64_t model = nat::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v);  // its 64-bit model key
        if (scale > 1) {
            const Box3 m = sizeOf(model);
            carAt = Vector3{-(m.lo.x + m.hi.x) / 2, -(m.lo.y + m.hi.y) / 2, kLook * scale - m.lo.z - carSize.z / 2, 0};
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v, from(carAt.x, carAt.y, carAt.z), FALSE, FALSE, FALSE, -1.0f);
            ENTITY::SET_ENTITY_HEADING(v, yaw), VEHICLE::SET_VEHICLE_STEER_BIAS(v, 0.f);
            return logf("car of %.1f x %.1f x %.1f m before the wall", carSize.y, carSize.x, carSize.z);
        }
        const Box3 m = sizeOf(model), p = sizeOf(kPanel);
        const float floorTop = (p.hi.y - p.lo.y) / 2, lowest = m.lo.z;
        const bool sane = lowest < -0.2f && lowest > -3.f && floorTop >= 0 && floorTop < 0.5f;
        const float z = sane ? floorTop - lowest + 0.02f : (std::fabs(c.z - mid.z) < 1.8f ? c.z - mid.z : .6f);
        logf("car settled %.2f m from the middle, %.2f m up; its model reaches %.2f m below its middle and %.2f above, the floor's top is %.3f up: put %.2f m up%s",
             std::hypot(c.x - mid.x, c.y - mid.y), c.z - mid.z, -lowest, m.hi.z, floorTop, z, sane ? "" : " (the sizes looked wrong: as before)");
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v, Vector3{mid.x, mid.y, mid.z + z, 0}, FALSE, FALSE, FALSE, -1.0f);
        ENTITY::SET_ENTITY_HEADING(v, yaw);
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
uint32_t g_moved = 0;
bool wellPlaced() {  // the player still above it, roughly: with the detail forced, the camera's place no longer matters
    const Vector3 me = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), FALSE);
    return std::hypot(me.x - g_studio.mid.x, me.y - g_studio.mid.y) < kAwayMost;
}
void comeAlong() {
    if (!g_studio.up || (wellPlaced() && g_studio.stayed("before a picture"))) return;
    g_moved++;
    if (!g_studio.follow()) g_studio.down(), logf("studio taken down");
}
// Frames of the studio as it is now, while it stays where it has to be. false: it had to move, or stands wrong.
bool freshFrames(int n) {
    const uint32_t moved = g_moved;
    for (int i = 0; i < n; i++) {
        camera::frame();
        if (!wellPlaced()) return g_moved++, false;
    }
    return moved == g_moved;
}
uint32_t sumOf(const still::Layer& l) {
    uint32_t sum = 0;
    for (int y = l.height / 8; y < l.height * 7 / 8; y += 40)
        for (int x = l.width / 8; x < l.width * 7 / 8; x += 40) sum = sum * 31 + l.at(x, y);
    return sum;
}
// High up in the air the studio would be too far below for a good picture.

constexpr size_t kCopyChunk=256*1024;
struct OwnedLayer {
    std::unique_ptr<uint8_t[]> bytes;
    int width=0,height=0,pitch=0;
    bool take(const still::Layer& layer,PerfClock::time_point& slice,double& worst) {
        if(!layer.data || layer.width<=0 || layer.height<=0 || layer.width>8192 || layer.height>8192 || layer.pitch<layer.width*4 || layer.pitch>65536)return false;
        width=layer.width;height=layer.height;pitch=layer.pitch;
        const size_t total=size_t(pitch)*height;
        bytes=std::make_unique_for_overwrite<uint8_t[]>(total);
        for(size_t offset=0;offset<total;offset+=kCopyChunk){
            const size_t n=std::min(kCopyChunk,total-offset);
            if(!copy(bytes.get()+offset,layer.data+offset,n))return false;
            const double ms=elapsedMs(slice);
            if(ms>=2.0){worst=std::max(worst,ms);camera::frame();slice=PerfClock::now();}
        }
        return true;
    }
    still::Layer view()const {return {bytes.get(),width,height,pitch};}
};
struct CutJob {
    std::array<OwnedLayer,7> layers;
    float angle=36;
    still::Result result;
    std::atomic<bool> done{false};
};
// Copy readback layers before releasing them. The background worker performs
// the expensive silhouette/shading calculation without touching title memory.
std::shared_ptr<CutJob> copyCutJob(const still::Layers& l,const still::Layer& empty,const still::Layer& facing) {
    auto job=std::make_shared<CutJob>();job->angle=l.angle;
    const std::array<still::Layer,7> layers{l.paint,l.surface,l.mirror,l.kind,l.coat,empty,facing};
    double worst=0;
    auto slice=PerfClock::now();
    for(size_t i=0;i<layers.size();++i) {
        if(i==6 && !layers[i].data)continue;
        if(!job->layers[i].take(layers[i],slice,worst))return {};
    }
    worst=std::max(worst,elapsedMs(slice));
    logf("performance: mirror copy worst script slice %.2f ms",worst);
    return job;
}
bool startCut(const std::shared_ptr<CutJob>& job) {
    return g_worker->post([job] {
        const auto began=PerfClock::now();
        try {
            const auto& b=job->layers;
            const still::Layers l{b[0].view(),b[1].view(),b[2].view(),b[3].view(),b[4].view(),job->angle};
            job->result=still::cut(l,b[5].view(),b[6].view(),kSnapshotWidth,kSnapshotHeight);
        }catch(...){job->result.why="background picture processing failed";}
        logf("performance: background image processing %.2f ms",elapsedMs(began));
        job->done.store(true,std::memory_order_release);
    });
}
still::Layer keep(const still::Layer& l, std::vector<uint8_t>& to) {
    const size_t total=static_cast<size_t>(l.pitch)*l.height;
    to.clear();to.reserve(total);
    auto slice=PerfClock::now();
    for(size_t offset=0;offset<total;offset+=kCopyChunk){
        const size_t n=std::min(kCopyChunk,total-offset);
        to.insert(to.end(),l.data+offset,l.data+offset+n);
        if(elapsedMs(slice)>=2.0){camera::frame();slice=PerfClock::now();}
    }
    return {to.data(), l.width, l.height, l.pitch};
}
void waitMs(int ms) { for (const uint64_t from = GetTickCount64(); GetTickCount64() - from < static_cast<uint64_t>(ms);) camera::frame(); }

// The empty studio's paint layer: what differs from it later is the car. First the picture has to be alive: with another angle of the camera it must change.
// An old picture taken for the empty studio would put the outline of whatever was in it into every still.
bool shootEmpty(int angle) {
    if (g_studio.emptyLayer.count(g_studio.view(angle))) return true;
    uint32_t sums[2] = {};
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
        else if (k == 1) {
            g_studio.emptyLayer[g_studio.view(angle)] = keep(l, g_studio.empty[g_studio.view(angle)]);
            if (const still::Layer f = camera::layerOf(2); f.data) g_studio.emptyFacing[g_studio.view(angle)] = keep(f, g_studio.facing[g_studio.view(angle)]);
        }
        camera::releaseLayers();
    }
    camera::g_angle = static_cast<float>(angle);
    if (why) logf("the empty studio: %s", why);
    return g_studio.emptyLayer.count(g_studio.view(angle)) != 0;
}

uint32_t g_lastSum = 0;
// The still of the car in the studio. When it doesn't come out, the empty studio is photographed anew where it stands now; too large for the view: with a wider one.
bool shoot(const cars::Car& c, std::vector<uint32_t>& pixels) {
    const auto emptyAgain = [&](int angle) {
        camera::g_angle = static_cast<float>(angle), g_studio.emptyLayer.erase(g_studio.view(angle));
        ENTITY::SET_ENTITY_VISIBLE(g_studio.car[0], FALSE), waitMs(700);
        const bool ok = shootEmpty(angle);
        ENTITY::SET_ENTITY_VISIBLE(g_studio.car[0], TRUE), waitMs(700);
        return ok;
    };
    bool roomAbove = false;  // made for something that reached out at the top
    for (int attempt = 0; attempt < 4; attempt++) {
        comeAlong();
        const int angle = static_cast<int>(camera::g_angle);
        const bool fresh = freshFrames(12);
        if (!camera::copyLayers()) return logf("no copy of the car"), false;
        const bool stayed = fresh && wellPlaced();
        still::Layers l{camera::layerOf(1), camera::layerOf(2), camera::layerOf(3), camera::layerOf(4), camera::layerOf(6), static_cast<float>(angle)};
        const still::Layer& paint=l.paint;
        const uint32_t sum=paint.data?sumOf(paint):0;
        std::shared_ptr<CutJob> job;
        try {job=copyCutJob(l,g_studio.emptyLayer[g_studio.view(angle)],g_studio.emptyFacing[g_studio.view(angle)]);}
        catch(...) {camera::releaseLayers();throw;}
        camera::releaseLayers();
        if(!job || !startCut(job))return logf("could not queue image processing"),false;
        camera::g_on=false;
        while(!job->done.load(std::memory_order_acquire)) {
            if(g_stop || !g_enabled)return false;
            ::frame();
        }
        camera::g_on=true;
        auto r=std::move(job->result);
        if (!r.why && (r.car.x0 > paint.width * .45f || r.car.x1 < paint.width * .55f || (g_studio.scale <= 1 && angle >= 36 && (r.car.y0 > paint.height * .5f || r.car.y1 < paint.height * .5f)) || r.car.x0 < 16 || r.car.y0 < 16)) r.why = "not where the car stands";
        if (!r.why && !roomAbove && (r.car.x1 - r.car.x0 < paint.width / 6 || r.car.y1 - r.car.y0 < paint.height / 8)) r.why = "too small for a car";
        if (!stayed) r.why = "the studio had to move";
        if (!r.why && sum == g_lastSum) r.why = "the same picture as the car before";  // an old one
        if (!r.why) g_lastSum = sum;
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
            pixels = std::move(r.pixels);
            return true;
        }
        logf("car %08X: %s (%d..%d x %d..%d), studio %.0f m away, our mirror drawn %d", c.key, r.why, r.car.x0, r.car.x1, r.car.y0, r.car.y1, away(), camera::drawing());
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


// A car just made may still change while its model and paint come in (not proven: what looked like that on 2026-12-17 may have been the camera zooming). So
// before the photograph: copies of the paint layer a second apart until two show next to no change (an unchanged studio: under 0.008 of the samples), at most 5.
bool settled() {
    std::vector<uint32_t> last, now;
    int calm = 0, copies = 0;
    float change = -1;
    for (; copies < 5 && calm < 1; copies++) {
        if (!camera::copyLayers()) return false;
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
void make(const std::vector<cars::Car>& missing) {
    const uint64_t began = GetTickCount64();
    const Times before = g_times;
    g_times = {};
    camera::hold(), camera::g_angle = 36;
    camera::g_on = true;
    int made = 0;
    if (!missing.empty()) {
        const bool stood = g_studio.up;
        if (stood) comeAlong();
        if (stood || g_studio.build()) {
            waitMs(stood || g_studio.emptyLayer.count(g_studio.view(36)) ? 300 : 2500);  // the walls come in; with a picture of the empty studio already kept, the car's own wait covers that
            if (!shootEmpty(36)) for (const cars::Car& c : missing) wait(c.key);
            else
                for (const cars::Car& c : missing) {
                    comeAlong();
                    if (!g_studio.up) { for (const cars::Car& w : missing) wait(w.key); break; }
                    camera::g_angle = 36;
                    const uint64_t from = GetTickCount64();
                    std::vector<uint32_t> pixels;
                    bool ok = cars::spawn(c, g_studio.from(0, 0, .8f), g_studio.yaw, &g_studio.car[0]);
                    if (ok) {
                        g_forced = objectOf(g_studio.car[0]);  // its own model, however far the player is
                        const float needs = g_studio.needs();  // first: it measures the car, and where it stands before the wall depends on that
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
                        // Until it is drawn at its own model (level 1 or 0: it steps towards the forced 0 a level at a time, and the model has to come in), 3 s at
                        // most. Waiting for 0 itself cost the full 3 s for every car (2026-12-18 10:23): they stay at 1, which is already the car's own model.
                        const uint64_t asked = GetTickCount64();
                        int level = detailLevel(g_studio.car[0]);
                        while ((level < 0 || level > 1) && GetTickCount64() - asked < 3000) camera::frame(), level = detailLevel(g_studio.car[0]);
                        logf("car %08X: at detail level %d after %llu ms", c.key, level, static_cast<unsigned long long>(GetTickCount64() - asked));
                        ok = g_studio.stayed("with the car") && settled();
                        if (ok) {  // never a picture of the simple model
                            const int drawn = detailLevel(g_studio.car[0]);
                            if (drawn > 2) logf("car %08X is drawn at detail level %d: the simple model, no picture now", c.key, drawn);
                            ok = drawn >= 0 && drawn <= 2;
                        }
                        ok = ok && shoot(c, pixels);
                        if(ok) {
                            auto picture=show(c,std::move(pixels));
                            ok=bool(picture);
                            if(ok) {persist(c,std::move(picture));g_again.erase(c.key);++made;}
                        }
                    }
                    if (!ok) wait(c.key);
                    g_forced = 0;
                    g_studio.removeCar();
                    for (int i = 0; i < 8; i++) camera::frame();
                    logf("car %08X: %s in %llu ms", c.key, ok ? "done" : "no picture", static_cast<unsigned long long>(GetTickCount64() - from));
                }
        }
        if (!made) for (const auto& car : missing) if (!g_again.contains(car.key)) wait(car.key);
        g_studio.down();
    }
    camera::g_on = false;
    logf("done: %d of %d made in %llu ms, interior %d, speed %.0f. Before: %s. During: %s", made, static_cast<int>(missing.size()), static_cast<unsigned long long>(GetTickCount64() - began), INTERIOR::GET_INTERIOR_FROM_ENTITY(PLAYER::PLAYER_PED_ID()), ENTITY::GET_ENTITY_SPEED(PLAYER::PLAYER_PED_ID()), before.text().c_str(), g_times.text().c_str());
    g_times = {};
}

// ---- How detailed the car in the studio is drawn ----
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

namespace events {
std::atomic<uint32_t> g_why{0};  // 1 the start, 2 a save was loaded, 4 a car's look was stored, 8 a car was linked to its owner (registered, delivered, put away), 16 the player asked for all anew
std::atomic<uint64_t> g_at{0};
void happened(uint32_t what) { g_at = GetTickCount64(), g_why |= what; }

constexpr uint32_t kSaveLoaded = 0x288F130, kLookStored = 0x1C729D0, kLinked = 0x3E96110;
constexpr CodeSum kSaveCode{kSaveLoaded, 10, 0x1CACC216594B0851ull}, kLookCode{kLookStored, 12, 0x045AA609D2BDB0DEull}, kLinkedCode{kLinked, 9, 0xAADE2A0778F4436Dull};
using Three = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t);
Three g_saveLoaded, g_lookStored, g_linked;
uint64_t hkSaveLoaded(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { const uint64_t r = g_saveLoaded(a, b, c, d); happened(2); invalidateRecords(); return r; }
uint64_t hkLookStored(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { const uint64_t r = g_lookStored(a, b, c, d); happened(4); return r; }
uint64_t hkLinked(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { const uint64_t r = g_linked(a, b, c, d); happened(8); return r; }

void install(bool captureAvailable) {
    const auto one = [](const CodeSum& code, Three hook, Three* real, const char* what) {
        const char* why = !codeIs(code) ? "the game's code is not what was expected" : host::hook(code.at, reinterpret_cast<void*>(hook), reinterpret_cast<void**>(real));
        if (why) logf("%s: not hooked: %s", what, why);
    };
    one(kSaveCode, hkSaveLoaded, &g_saveLoaded, "a loaded save");
    one(kLookCode, hkLookStored, &g_lookStored, "a stored look");
    one(kLinkedCode, hkLinked, &g_linked, "a registered car");
    if(!captureAvailable) return;
    constexpr CodeSum kWantedCode{0x4E6F7B0, 19, 0x1721E682A2F2DB37ull};
    const char* why = !codeIs(kWantedCode) ? "the game's code is not what was expected" : host::hook(0x4E6F7B0, reinterpret_cast<void*>(hkWanted), reinterpret_cast<void**>(&g_wanted));
    if (why) logf("the detail level: not hooked: %s", why);
}
}  // namespace events


void script() {
    g_base=host::gameBase();
    if(!g_base || host::gameBuild()!=kBuild) {logf("unsupported game build");return;}
    bool captureAvailable=camera::codeAsExpected() && camera::install();
    if(captureAvailable && !volume::install()) {
        camera::putBack();camera::g_hooked=false;captureAvailable=false;
        logf("capture disabled: volume hook unavailable");
    }
    events::install(captureAvailable);
    if(!captureAvailable) logf("capture unavailable; existing cached photos can still load");
    else logf("native capture ready; cache %s",g_folder.string().c_str());
    uint64_t next=0, nextOwners=0, ownerAllowed=0;
    uint64_t lastDeferred=0, captureAllowed=0;
    bool ownerRequested=false;
    std::map<uint32_t,uint64_t> modelsByPreset;
    std::map<uint32_t,std::shared_ptr<CacheLoad>> cacheLoads;
    while(!g_stop) {
        ::frame();
        const auto now=GetTickCount64();
        if(!g_enabled) continue;
        const auto pending=events::g_why.load();
        if(now<next && !pending && !(ownerRequested && now>=ownerAllowed)) continue;
        if(now<next && pending && now-events::g_at<1500) continue;
        if(!playing()) continue;
        const auto reasons=events::g_why.exchange(0);
        if(reasons & 2u)cacheLoads.clear();
        // Ownership is expensive to discover. Save-load and ownership-link
        // events refresh it immediately; the slow fallback covers missed hooks.
        // Appearance-only events and capture retries use the cached keys.
        if(reasons & 8u) ownerRequested=true;
        const bool refreshOwners=now>=nextOwners || (reasons & 2u) || (ownerRequested && now>=ownerAllowed);
        if(refreshOwners) {nextOwners=now+120000;ownerAllowed=now+30000;ownerRequested=false;}
        next=now+60000;
        try {
            const auto scanStart=PerfClock::now();
            auto owned=cars::all(refreshOwners);
            const auto scanMs=elapsedMs(scanStart);
            if(refreshOwners || scanMs>2)logf("performance: %s inventory scan %.2f ms (%zu cars, reason %u)",refreshOwners?"full":"cached",scanMs,owned.size(),reasons);
            const auto identityStart=PerfClock::now();
            if(events::g_why.load() & 2u) {next=0;continue;}
            if(refreshOwners && owned.empty()) {
                nextOwners=now+30000;
                next=nextOwners;
            }
            if(!g_enabled || g_stop) continue;
            std::map<uint32_t,Record> records;
            for(const auto& car:owned) {
                // Preset-to-model mapping is stable and only needs resolving once.
                auto& model=modelsByPreset[car.base];
                if(!model) model=host::native(0x745232A5EAF4CDBFULL,{car.base});
                records.emplace(car.key,Record{car.look,model,car.base});
            }
            {
                std::lock_guard lock(g_picsMutex);
                if(g_records!=records) {
                    size_t resolved=0;
                    for(const auto& [key,record]:records) {
                        if(record.model) ++resolved;
                        const auto previous=g_records.find(key);
                        if(previous==g_records.end()||previous->second.look!=record.look) g_again.erase(key);
                    }
                    g_records=std::move(records);++g_revision;
                    logf("registered vehicle identities: %zu records, %zu resolved models",g_records.size(),resolved);
                    for(const auto& [key,record]:g_records) logf("registered %08X preset %08X model %016llX",key,record.base,static_cast<unsigned long long>(record.model));
                }
                for(auto it=g_pics.begin();it!=g_pics.end();) {
                    auto r=g_records.find(it->first);
                    if(r==g_records.end() || r->second.look!=it->second.look) it=g_pics.erase(it);
                    else ++it;
                }
            }
            const auto identityMs=elapsedMs(identityStart);
            if(identityMs>2)logf("performance: model/identity update %.2f ms",identityMs);
            for(auto it=cacheLoads.begin();it!=cacheLoads.end();) {
                if(std::none_of(owned.begin(),owned.end(),[&](const cars::Car& car){return car.key==it->first && car.look==it->second->look;}))it=cacheLoads.erase(it);
                else ++it;
            }
            std::vector<cars::Car> todo;
            bool cachePending=false, retryPending=false;
            for(const auto& car:owned) {
                bool havePicture=false;
                {
                    std::lock_guard lock(g_picsMutex);
                    auto picture=g_pics.find(car.key);
                    havePicture=picture!=g_pics.end();
                    if(havePicture && picture->second.pixels->size()==size_t(kSnapshotWidth)*kSnapshotHeight) continue;
                }
                if(!havePicture) {
                    auto& job=cacheLoads[car.key];
                    if(!job || job->look!=car.look)job=requestCache(car);
                    if(!job->done.load(std::memory_order_acquire)){cachePending=true;continue;}
                    if(!job->pixels.empty()) {
                        auto pixels=std::move(job->pixels);job->pixels.clear();
                        const bool high=pixels.size()==size_t(kSnapshotWidth)*kSnapshotHeight;
                        if(show(car,std::move(pixels)) && high)continue;
                    }
                }
                // Keep old photos visible while the studio recaptures them at the new size.
                if(!g_again.contains(car.key) || now>=g_again[car.key].at) todo.push_back(car);
                else retryPending=true;
            }
            if(cachePending)next=std::min(next,now+1000);
            if(!captureAvailable)continue;
            if(retryPending)next=std::min(next,now+10000);
            if(todo.empty())continue;
            next=std::min(next,now+10000);
            if(now<captureAllowed)continue;
            Vector3 dry{};
            Ped me=PLAYER::PLAYER_PED_ID();
            const char* deferred=nullptr;
            if(ENTITY::GET_ENTITY_SPEED(me)>1.0f) deferred="player is moving";
            else if(INTERIOR::GET_INTERIOR_FROM_ENTITY(me)!=0) deferred="player is indoors";
            else if(!g_studio.dryPlace(kDeep,dry)) deferred="no dry location for the studio";
            else if(cars::presetsTaken()>=cars::presets()) deferred="all vehicle presets are in use";
            if(deferred) {
                if(now-lastDeferred>=30000 || !lastDeferred) {logf("capture deferred: %s (%zu pending)",deferred,todo.size());lastDeferred=now;}
                continue;
            }
            // Process one car at a time. This gives other mods and game actions time between captures.
            if(todo.size()>1) todo.resize(1);
            logf("capture queued registered car %08X (%zu registered)",todo.front().key,owned.size());
            make(todo);
            captureAllowed=GetTickCount64()+15000;
            next=captureAllowed;
        } catch(const std::exception& e) {
            camera::g_on=false;g_forced=0;g_studio.down();logf("capture failed: %s",e.what());
            next=GetTickCount64()+30000;
        }
    }
    camera::g_on=false;g_forced=0;g_studio.down();
}
} // namespace

bool snapshots_start(const vise_host_api_v1* api,const std::filesystem::path& data_dir) {
    if(data_dir.empty()) return false;
    g_folder=data_dir / L"vehicle-snapshots";
    if(const char* why=host::take(api)) {logf("capture host: %s",why);return false;}
    if(host::gameBuild()!=kBuild) {host::drop();return false;}
    g_stop=false;
    g_worker=new(std::nothrow) SnapshotWorker;
    if(!g_worker) {host::drop();return false;}
    if(!g_worker->start()) {delete g_worker;g_worker=nullptr;host::drop();return false;}
    if(!host::script(script)) {g_worker->stop();delete g_worker;g_worker=nullptr;host::drop();return false;}
    return true;
}
void snapshots_stop() {
    g_stop=true;
    camera::g_on=false;
    g_forced=0;
    // Cancel the capture fiber before restoring its render hooks.
    host::cancelScript();
    if(g_worker) {g_worker->stop();delete g_worker;g_worker=nullptr;}
    if(camera::g_hooked) {Sleep(150);camera::putBack();camera::g_hooked=false;}
    host::unhook();
    host::drop();
    invalidateRecords();
}
void snapshots_enabled(bool enabled) {g_enabled=enabled;}
uint64_t snapshots_revision() {std::lock_guard lock(g_picsMutex);return g_revision;}
std::shared_ptr<const std::vector<uint32_t>> snapshots_lookup(uint32_t key,uint64_t model) {
    if(!key) return {};
    std::lock_guard lock(g_picsMutex);
    auto p=g_pics.find(key);auto r=g_records.find(key);
    if(p==g_pics.end() || r==g_records.end() || p->second.look!=r->second.look || (model && r->second.model && model!=r->second.model)) return {};
    return p->second.pixels;
}

bool snapshots_key_matches(uint32_t key,uint64_t model) {
    std::lock_guard lock(g_picsMutex);const auto it=g_records.find(key);
    return it!=g_records.end()&&model&&it->second.model==model;
}

// A known preset ID disambiguates only when exactly one registered car uses it.
// A unique model is a safe fallback; duplicates always require their individual row key.
uint32_t snapshots_resolve_key(uint64_t model,uint32_t preset) {
    if(!model) return 0;
    std::lock_guard lock(g_picsMutex);
    uint32_t match=0,exact=0;unsigned count=0,exactCount=0;
    for(const auto& [key,record]:g_records) if(record.model==model) {
        match=key;++count;
        if(preset&&record.base==preset) {exact=key;++exactCount;}
    }
    if(exactCount==1) return exact;
    return count==1?match:0;
}
bool snapshots_read(uint64_t address,void* out,size_t size) {
    if(address<0x10000 || address>=0x00007ffffffff000ull || !out || !size || size>0x00007ffffffff000ull-address) return false;
    return copy(out,reinterpret_cast<const void*>(address),size);
}
template<class T> T pageRead(uint64_t address) {T value{};snapshots_read(address,&value,sizeof(value));return value;}
// Read the page's three vehicle lists using ViceGaragePics' proven layout.
// A result is accepted only when all records belong to the currently loaded story save.
std::vector<uint32_t> snapshots_page_keys(uint64_t field) {
    if(field<0x30000) return {};
    std::set<uint32_t> known;
    {std::lock_guard lock(g_picsMutex);for(const auto& [key,record]:g_records) known.insert(key);}
    if(known.empty()) return {};
    constexpr uint64_t span=0x20000, ahead=0x1000, proximity=0x10000000;
    const uint64_t end=(field&~uint64_t(0xfff))+ahead,start=end-span-ahead;
    std::vector<uint64_t> memory((end-start)/8);
    for(auto at=start;at<end;at+=0x1000) {
        auto* to=reinterpret_cast<uint8_t*>(memory.data())+(at-start);
        if(!copy(to,reinterpret_cast<const void*>(at),0x1000)) memset(to,0,0x1000);
    }
    auto nearAddress=[&](uint64_t at) {return at>=0x10000 && !(at&7) && (at>field?at-field:field-at)<proximity;};
    auto keys=[&](uint64_t list,std::vector<uint32_t>& out) {
        const auto count=pageRead<uint32_t>(list+0x10);const auto array=pageRead<uint64_t>(list+8);
        if(!count) return true;
        if(count>512 || !nearAddress(array) || pageRead<uint32_t>(array+0x10)!=0x40 || count>pageRead<uint32_t>(array+8)) return false;
        unsigned matched=0;
        for(uint32_t i=0;i<count;i++) {
            auto key=pageRead<uint32_t>(array+0x28+0x40ull*i+0x34);
            if(known.contains(key)) {out.push_back(key);++matched;}
            else out.push_back(0);
        }
        return matched*2>=count;
    };
    for(size_t i=memory.size()-2;i-->0;) {
        auto a=memory[i],b=memory[i+1],c=memory[i+2];
        if(!nearAddress(a)||!nearAddress(b)||!nearAddress(c)||a==b||b==c||a==c) continue;
        auto kind=pageRead<uint64_t>(a);if(!kind||kind!=pageRead<uint64_t>(b)||kind!=pageRead<uint64_t>(c)) continue;
        std::vector<uint32_t> out;
        // Delivery, impound, garage matches the UI order established by ViceGaragePics.
        if(!keys(a,out)||!keys(c,out)||!keys(b,out)||out.empty()) continue;
        std::set<uint32_t> unique;
        for(auto key:out) if(key&&!unique.insert(key).second) {unique.clear();break;}
        if(unique.empty()) continue;
        return out;
    }
    return {};
}
