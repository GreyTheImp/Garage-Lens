// The second camera: the game's mirror camera, pointed where we want, its picture copied off the card and pictures of ours made into textures.
// A mirror is made up for the frames in which we need one; the game's real mirrors stay as they are.
#pragma once
#include "game.h"
#include <array>
#include "still.h"

namespace camera {

constexpr uint32_t kSetCamera = 0x24931B0;    // (viewport, camera matrix, last frame's matrix)
constexpr uint32_t kMirrorCall = 0x1337413;    // the mirror's one call to it: E8 and a distance, the distance 4-byte aligned
constexpr CodeSum kSetCameraCode{kSetCamera, 16, 0x372A0D7C036F8CB0ull}, kMirrorCode{kMirrorCall, 9, 0xA0671AD8639F3BEEull};  // the call and what follows
constexpr uint32_t kFindMirror = 0xE43A60, kFindCall = 0x1337B79;  // the search, and its only call: at the start of the mirror's update
constexpr CodeSum kFindCode{kFindCall, 5, 0xC9A6B1C93DD03A62ull};
// Before the mirror's world is drawn, the screen's mirror pixels are marked (two calls, one after the other) and only those get drawn.
// With a made-up mirror nothing is marked, so the picture stays black: these can be left out or done another way.
constexpr uint32_t kMarkA = 0x25E83D0, kMarkB = 0x25EB040, kMarkCallA = 0x15B5532, kMarkCallB = 0x15B5537, kPipelineA = 0x7658A10, kPipelineB = 0x7658A20;
// The cause of the black picture (recorded frame, 2026-12-17): the mirror's depth starts at 1 = blocked, and the real mirror's surface then opens a hole in it.
// When 0x25E6AF0 says no, the game starts it at 0 = empty instead, without a hole. This is its call inside the mirror's clearing.
constexpr uint32_t kHole = 0x25E6AF0, kHoleCall = 0x25E6CB6;
constexpr CodeSum kHoleCode{kHoleCall, 5, 0x9B3C9D16CE8EDC9Eull};
// The last step of the mirror's drawing: its layers are handed over to be read. Its call in the drawing itself.
constexpr uint32_t kDone = 0x25E7060, kDoneCall = 0x329C0D1;
constexpr CodeSum kDoneCode{kDoneCall, 5, 0xBD3CFA16AED365A1ull};
// "May this mirror see outside?" (bit 6 of the switches): only then does its camera get the outdoor world and outdoor kinds of things. Its three calls, all in the mirror's own code.
constexpr uint32_t kOutside = 0xCDFF20, kOutsideCalls[3] = {0x1337066, 0x329B6B1, 0xCDFEA5};
constexpr CodeSum kOutsideCode[3] = {{kOutsideCalls[0], 5, 0x7C14B144AF77227Bull}, {kOutsideCalls[1], 5, 0x69C8F5E402D72012ull}, {kOutsideCalls[2], 5, 0x78A119F931F3F3B1ull}};
// The distance a call at `call` (E8 and 4 bytes) has to `target`: what the game's own calls hold, and what putBack writes back.
constexpr int32_t distance(uint32_t call, uint32_t target) { return static_cast<int32_t>(static_cast<int64_t>(target) - static_cast<int64_t>(call) - 5); }
// What the mirror's drawing gets for this frame, written just before its camera is set: one of three blocks of 0x180 bytes. +0x00 the mirror's camera seen from the
// player's, +0x80 its matrix, +0x150 / +0x160 / +0x170 the mirror's surface (what lies behind it is cut off) in world space, from the player's and from the mirror's camera.
constexpr uint32_t kFrameBlocks = 0x7658660, kFrameBlock = 0xA210D10, kPlayerCamera = 0x4F2B0E0;
constexpr float kAhead = 1.8f;  // how far the made-up mirror is from the player's camera, metres
constexpr float kCut = 0.15f;  // the surface goes this far in front of our camera, facing away from it
constexpr uint32_t kState = 0x68B91B0, kFade = 0x68BEC80, kRecord = 0x76584A0;


using SetCamera = void (GUEST_ABI *)(void*, const float*, const float*);
inline SetCamera g_real = nullptr;
inline uint8_t* g_relay = nullptr;  // never freed: a call may still be in it
inline bool g_hooked = false;
inline std::atomic<uint32_t> g_frames{0};  // frames drawn through our camera
inline std::atomic<float> g_angle{36};  // degrees from top to bottom
inline std::atomic<uint32_t> g_aimed{0};
inline float g_matrix[2][16] = {};

inline void look(float* m, const float* eye, const float* target) {
    float b[3] = {eye[0] - target[0], eye[1] - target[1], eye[2] - target[2]};
    const float n = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]), h = std::hypot(b[0], b[1]) / n;
    for (float& v : b) v /= n;
    const float r[3] = {-b[1] / h, b[0] / h, 0};
    const float u[3] = {b[1] * r[2] - b[2] * r[1], b[2] * r[0] - b[0] * r[2], b[0] * r[1] - b[1] * r[0]};
    memcpy(m, r, 12), memcpy(m + 4, u, 12), memcpy(m + 8, b, 12), memcpy(m + 12, eye, 12);
}

// From the script: where the camera stands and what it looks at.
inline void aim(const Vector3& eye, const Vector3& at) {
    const uint32_t next = g_aimed + 1;
    const float e[3] = {eye.x, eye.y, eye.z}, t[3] = {at.x, at.y, at.z};
    look(g_matrix[next & 1], e, t);
    g_aimed = next;
}

// The record of a mirror, from its corners: 0 top right, 1 bottom right, 2 bottom left, 3 top left, as seen from in front.
#pragma pack(push, 1)
struct Record {
    uint64_t entity; uint32_t group, portal;
    float corner[4][4];
    float scale, unknown54; int64_t id;
    float right[4], down[4], normal[4];
    uint32_t flags, pad94[3];
    float corner2[4][4];
    float plane[4];
    uint8_t inView;
};
#pragma pack(pop)
static_assert(offsetof(Record, id) == 0x58 && offsetof(Record, flags) == 0x90 && offsetof(Record, corner2) == 0xA0 && offsetof(Record, plane) == 0xE0 && offsetof(Record, inView) == 0xF0);
inline void fill(Record& m, const float (&c)[4][3], uint32_t flags) {
    float r[3], u[3], n[3], rl = 0, ul = 0;
    for (int k = 0; k < 3; k++) r[k] = c[1][k] - c[2][k], u[k] = c[0][k] - c[1][k], rl += r[k] * r[k], ul += u[k] * u[k];
    rl = std::sqrt(rl), ul = std::sqrt(ul);
    for (int k = 0; k < 3; k++) r[k] /= rl, u[k] /= ul;
    n[0] = r[1] * u[2] - r[2] * u[1], n[1] = r[2] * u[0] - r[0] * u[2], n[2] = r[0] * u[1] - r[1] * u[0];
    m.entity = 0, m.scale = 1;
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++) m.corner[i][k] = m.corner2[i][k] = k < 3 ? c[i][k] : 0;
    float d = 0;
    for (int k = 0; k < 3; k++) m.right[k] = r[k], m.down[k] = -u[k], m.normal[k] = m.plane[k] = n[k], d += n[k] * c[0][k];
    m.right[3] = m.down[3] = m.normal[3] = 0, m.plane[3] = -d;
    m.flags = flags, m.id = 1, m.inView = 1;
}

inline std::atomic<bool> g_on{false}, g_drawing{false};  // a made-up mirror is wanted; this frame has one (read by the drawing thread)
using FindMirror = void (GUEST_ABI *)();
inline FindMirror g_find = nullptr;
inline std::atomic<uint32_t> g_cornersTurn{0};
inline float g_corners[2][4][3] = {};
constexpr float kOpen = 50;
inline std::atomic<float> g_half{4};  // half the made-up mirror: as wide as the player's view, so that nothing is left out; the opening before our camera

inline void GUEST_ABI hkFindMirror() {
    g_find();
    auto& m = *reinterpret_cast<Record*>(g_base + kRecord);
    if (!g_on || m.id != -1 || *reinterpret_cast<uint32_t*>(g_base + kState) != 3) { g_drawing = false; return; }  // a real mirror goes first
    fill(m, g_corners[g_cornersTurn & 1], 0x585);
    *reinterpret_cast<float*>(g_base + kFade) = 1;
    g_drawing = true;
}

using Hole = bool (GUEST_ABI *)();
inline Hole g_hole = nullptr, g_outside = nullptr;
void onDrawingThread();
inline bool GUEST_ABI hkHole() {
    onDrawingThread();
    return g_drawing ? false : g_hole();
}
void onDrawn();
using Done = void (GUEST_ABI *)();
inline Done g_done = nullptr;
inline void GUEST_ABI hkDone() { g_done(), onDrawn(); }
inline bool GUEST_ABI hkOutside() { return g_drawing || g_outside(); }
// Is our mirror being drawn? Not while the game shows a mirror of its own, and not while it draws no mirrors at all. id and state for the log.
inline bool drawing(int* id = nullptr, uint32_t* state = nullptr) {
    if (id) *id = static_cast<int>(reinterpret_cast<Record*>(g_base + kRecord)->id);
    if (state) *state = *reinterpret_cast<uint32_t*>(g_base + kState);
    return g_drawing;
}

using PlayerCamera = void (GUEST_ABI *)(float*);
inline PlayerCamera g_playerCamera = nullptr;

inline void moveSurface(const float* m) {
    const uint32_t which = *reinterpret_cast<uint32_t*>(g_base + kFrameBlock);
    if (which > 2) return;
    auto* b = reinterpret_cast<float*>(g_base + kFrameBlocks + which * 0x180);
    alignas(16) float player[4] = {};
    g_playerCamera(player);
    const float n[3] = {-m[8], -m[9], -m[10]};
    float world = 0, fromPlayer = 0;
    for (int k = 0; k < 3; k++) {
        const float at = m[12 + k] + n[k] * kCut;
        world -= n[k] * at, fromPlayer -= n[k] * (at - player[k]);
        b[k] = m[12 + k] - player[k];
        for (int row = 0; row < 4; row++) b[0x20 + row * 4 + k] = m[row * 4 + k];
    }
    const float d[3] = {world, fromPlayer, -kCut};
    for (int i = 0; i < 3; i++) memcpy(b + 0x54 + i * 4, n, 12), b[0x57 + i * 4] = d[i];
    auto& record = *reinterpret_cast<Record*>(g_base + kRecord);  // for what is sorted out before drawing; filled in again next frame
    // The frame too: only what can be seen through it from the mirror's camera is drawn at all. Same opening as the made-up mirror has for the player, right before our camera.
    float c[4][3];
    const int rs[4] = {-1, -1, 1, 1}, us[4] = {1, -1, -1, 1};  // from the front: top right, bottom right, bottom left, top left
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 3; k++) c[i][k] = m[12 + k] + n[k] * kCut + (m[k] * rs[i] + m[4 + k] * us[i]) * kOpen;
    fill(record, c, record.flags);
}

inline void GUEST_ABI hkSetCamera(void* viewport, const float* camera, const float* last) {
    if (!g_drawing) return g_real(viewport, camera, last);
    // Only what the viewport gets is changed: the game's own matrix stays as it was, so nothing needs undoing.
    alignas(32) float now[16], before[16];
    memcpy(now, camera, sizeof(now));
    memcpy(before, last, sizeof(before));
    const float* want = g_matrix[g_aimed & 1];
    for (int row = 0; row < 4; row++) memcpy(now + row * 4, want + row * 4, 12), memcpy(before + row * 4, want + row * 4, 12);
    moveSurface(now);
    // The camera's own angle instead of the player's, which changes with every zoom: the viewport is the mirror's own copy, filled in again each frame, and the game
    // works out the rest from these right after this call.
    if (const float angle = g_angle; angle > 0) {
        auto* v = static_cast<uint8_t*>(viewport);
        float shape;
        memcpy(&shape, v + 0x6DC, 4);
        if (shape > 1 && shape < 4) {
            const float up = std::tan(angle * kPi / 360), side = up * shape;
            float was, edges[4];  // the four edges of the view at one metre: what the projection is made from
            memcpy(&was, v + 0x6F4, 4), memcpy(edges, v + 0x550, 16);
            if (was > .01f && was < 10)
                for (float& e : edges) e *= up / was;
            memcpy(v + 0x550, edges, 16);
            memcpy(v + 0x6D8, &angle, 4), memcpy(v + 0x6E8, &angle, 4), memcpy(v + 0x6F0, &side, 4), memcpy(v + 0x6F4, &up, 4);
        }
    }
    g_frames++;
    g_real(viewport, now, before);
}

// Use PengVIn's near-code allocator and paused group patch operation.
// Every original call site must match before the host changes any of them.
inline constexpr uint32_t sites[] = {kDoneCall,kMirrorCall,kFindCall,kHoleCall,kOutsideCalls[0],kOutsideCalls[1],kOutsideCalls[2]};
inline constexpr uint32_t targets[] = {kDone,kSetCamera,kFindMirror,kHole,kOutside,kOutside,kOutside};
inline std::array<std::array<uint8_t,5>,7> originalCalls{}, patchedCalls{};
inline bool patchCalls(bool restore) {
    pengvin_code_patch_t patches[7]{};
    for (size_t i=0;i<7;i++) {
        patches[i] = {sizeof(pengvin_code_patch_t),5,reinterpret_cast<uintptr_t>(g_base+sites[i]),
                      (restore?patchedCalls:originalCalls)[i].data(),(restore?originalCalls:patchedCalls)[i].data(),nullptr};
    }
    const auto status=g_code.patch_paused(g_code.ctx,patches,7,30);
    if (status != PENGVIN_CODE_OK) logf("mirror patch status %u",status);
    return status==PENGVIN_CODE_OK;
}
inline void putBack() {
    g_on=false;
    if(g_hooked && patchCalls(true)) g_hooked=false;
    // Relay remains allocated until process exit, as a call can still be returning through it.
}
inline bool install() {
    if (!g_code.near_alloc || !g_code.near_protect || !g_code.patch_paused ||
        !codeIs(kSetCameraCode) || !codeIs(kMirrorCode) || !codeIs(kFindCode) || !codeIs(kHoleCode) || !codeIs(kDoneCode) || !codeIs(kOutsideCode[0]) || !codeIs(kOutsideCode[1]) || !codeIs(kOutsideCode[2]))
        return logf("mirror code or host capabilities do not match"), false;
    g_real=reinterpret_cast<SetCamera>(g_base+kSetCamera);
    g_playerCamera=reinterpret_cast<PlayerCamera>(g_base+kPlayerCamera);
    g_find=reinterpret_cast<FindMirror>(g_base+kFindMirror);
    g_done=reinterpret_cast<Done>(g_base+kDone);
    g_hole=reinterpret_cast<Hole>(g_base+kHole);
    g_outside=reinterpret_cast<Hole>(g_base+kOutside);
    g_relay=reinterpret_cast<uint8_t*>(g_code.near_alloc(g_code.ctx,4096,4));
    if(!g_relay) return logf("no near code for mirror"),false;
    const uint8_t jump[]={0xff,0x25,0,0,0,0};
    const void* destinations[]={reinterpret_cast<void*>(hkDone),reinterpret_cast<void*>(hkSetCamera),reinterpret_cast<void*>(hkFindMirror),reinterpret_cast<void*>(hkHole),reinterpret_cast<void*>(hkOutside),reinterpret_cast<void*>(hkOutside),reinterpret_cast<void*>(hkOutside)};
    bool ok=true;
    for(size_t i=0;i<7;i++) {
        auto* stub=g_relay+16*i;
        memcpy(stub,jump,6); memcpy(stub+6,&destinations[i],8);
        const auto displacement=static_cast<int64_t>(reinterpret_cast<uintptr_t>(stub))-static_cast<int64_t>(reinterpret_cast<uintptr_t>(g_base+sites[i]+5));
        if(displacement!=static_cast<int32_t>(displacement)) {ok=false;break;}
        int32_t old=distance(sites[i],targets[i]), fresh=static_cast<int32_t>(displacement);
        originalCalls[i][0]=patchedCalls[i][0]=0xe8;
        memcpy(originalCalls[i].data()+1,&old,4); memcpy(patchedCalls[i].data()+1,&fresh,4);
    }
    if(ok) ok=g_code.near_protect(g_code.ctx,reinterpret_cast<uintptr_t>(g_relay),4096,0x20);
    if(ok) ok=patchCalls(false);
    if(!ok) {g_code.near_free(g_code.ctx,reinterpret_cast<uintptr_t>(g_relay));g_relay=nullptr;return false;}
    return g_hooked=true;
}

// The made-up mirror: 8 by 8 m, 1.8 m before the player's own camera and facing it, so that it covers their whole view.
// It only has to cover the player's screen: of the mirror's picture the game draws the part the mirror covers there (a mirror of 1 m left most of it old).
// Where the studio may stand is decided elsewhere: by the surface in front of OUR camera (moveSurface) and the player's camera's place (main.cpp, under).
inline void hold() {
    const Vector3 e = CAM::GET_FINAL_RENDERED_CAM_COORD(), a = CAM::GET_FINAL_RENDERED_CAM_ROT(2);
    const float f[3] = {-std::sin(a.z) * std::cos(a.x), std::cos(a.z) * std::cos(a.x), std::sin(a.x)}, r[3] = {std::cos(a.z), std::sin(a.z), 0};
    const float u[3] = {r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]}, at[3] = {e.x, e.y, e.z};
    const uint32_t next = g_cornersTurn + 1;
    const float half = g_half;
    const int rs[4] = {1, 1, -1, -1}, us[4] = {1, -1, -1, 1};
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 3; k++) g_corners[next & 1][i][k] = at[k] + f[k] * kAhead + (r[k] * rs[i] + u[k] * us[i]) * half;
    g_cornersTurn = next;
}

// ---- Copies and textures ----
// All of it happens on the drawing thread while the mirror is drawn (its context then has a list open). The copy is taken right behind the mirror's drawing: later the layers' memory
// may be given to something else drawn in the same frame (on cards with little memory it is).
// The game's own functions, as its photo code and its video player use them: an item that copies a texture's first level, the copy into it (recorded, not waited for),
// its release; a texture's description (14 bytes), a texture made from pixels, its release.
constexpr uint32_t kItemNew = 0x5CAC460, kItemCopy = 0x979650, kItemFreeCopy = 0x1F79130, kItemFree = 0x18EF680, kTexDesc = 0x501F4A0, kTexNew = 0x5204E60, kTexLock = 0x5121690, kTexUnlock = 0x4E8ABE0;
constexpr uint32_t kAllocReadback=0x4F97130,kFreeReadback=0x4D9C130;
constexpr uint32_t kFinished = 0x7658968, kLayers = 0x76585A0;  // the mirror's colour layers: paint colour, surface direction, ...
// What a texture is used for next, told the way the game tells it before its own copies. The card may keep a layer that was drawn into packed, and unpacks it only when told
// that something else comes next. Said of a texture for the first time in a list, the game sends it ahead of the whole list; from the second time on it stands where it was said.
constexpr uint32_t kStateAsk = 0x4DBCE00, kStateSend = 0x4E34020, kTextureCount = 0xA943AB8;
constexpr uint16_t kRead = 0x103, kCopyFrom = 0x118;
constexpr CodeSum kStillCode[] = {{kItemNew,8,0x630C1CBC810CD398ull}, {kItemCopy,8,0x8D2A78D8959EC45Eull},
    {kItemFreeCopy,8,0x08AE6B056265385Cull}, {kItemFree,8,0x9D526B698567FC3Cull},
    {kAllocReadback,12,0x702FAE38CE737783ull},{kFreeReadback,12,0x17830B9AB9BF71D9ull},
    {kStateAsk,24,0x2230E5ED0D3AECDBull}, {kStateSend,16,0x44659014E96B6F0Dull}};


struct Grab { uint64_t texture = 0, item = 0, buffer=0; };
inline Grab g_grabs[7];  // 0 the finished picture, then the layers drawn before any light: 1 paint colour, 2 surface, 3 how much it mirrors, 4 kind, 6 the car's clear coat
inline std::atomic<bool> g_more{false};  // the finished picture and layer 5 too, which nothing needs
inline std::atomic<int> g_step{0};  // 0 nothing, 1 copy wanted, 2 copy recorded, 3 release wanted, 4 texture wanted, 5 its pixels, -1 failed
inline std::atomic<uint32_t> g_drawn{0};
inline const void* g_pixels = nullptr;
inline uint64_t g_made = 0;

// PengVIn resolves the title TLS slot on the current thread.
inline uint64_t threadBlock() { return g_memory.title_tls_block ? g_memory.title_tls_block() : 0; }
inline uint64_t drawingContext() {
    const uint64_t block = threadBlock();
    return block ? get<uint64_t>(block + 0x12A8) : 0;
}

inline bool layersAre(uint64_t context, uint16_t state) {
    for (const Grab& g : g_grabs) {
        if (!g.item) continue;
        if (static_cast<uint16_t>(get<uint16_t>(g.texture + 0x12) - 1) >= *reinterpret_cast<uint16_t*>(g_base + kTextureCount)) return false;
        alignas(8) uint8_t all[8];  // every part of it
        memset(all, 0xFF, sizeof(all));
        *reinterpret_cast<uint8_t*>(context + 0x121A4) = 1;
        game<void>(kStateAsk, context, uint64_t{0}, g.texture, static_cast<void*>(all), static_cast<uint32_t>(state));
    }
    game<void>(kStateSend, context + 0x12780);
    return true;
}

// The console readback constructor assumes identity-mapped textures are directly CPU-readable.
// PengVIn uses identity addresses while its renderer can retain writes in the Vulkan image.
// Give our private readback item a separate title-allocated transfer destination, exactly
// as the console constructor does on non-identity mappings. The native item-free routine
// owns the allocation from this point onwards.
inline bool ensureCopyDestination(uint64_t item) {
    if(!item) return false;
    if(get<uint64_t>(item+0x50)) return true;
    const auto size=get<uint32_t>(item+0x24);
    const auto pitch=get<uint32_t>(item+0x58);
    const auto height=get<uint16_t>(item+0xA);
    if(!size||!pitch||!height||size<size_t(pitch)*height||size>256u*1024u*1024u) {
        logf("mirror copy item size %u pitch %u height %u",size,pitch,height);return false;
    }
    const auto dest=game<uint64_t>(kAllocReadback,uint64_t(size));
    if(!dest) return false;
    if(!g_memory.write(item+0x50,reinterpret_cast<const uint8_t*>(&dest),8)) {
        game<void>(kFreeReadback,dest);return false;
    }
    if(!g_memory.write(item+0x18,reinterpret_cast<const uint8_t*>(&dest),8)) return false;
    return true;
}
// PengVIn 0.3.1's D3D12X bridge treats render targets as Vulkan images. A raw
// CopyMemoryX only reads their guest backing address, so copy the actual texture
// into a placed linear buffer using the bridge's CopyTextureRegion implementation.
struct ResourceDesc {uint32_t dimension;uint64_t alignment,width;uint32_t height;uint16_t depth,mips;uint32_t format,samples,quality,layout,flags;};
struct Footprint {uint64_t offset;uint32_t format,width,height,depth,pitch;};
struct CopyLocation {uint64_t resource;uint32_t type;Footprint footprint;};
struct Guid {uint32_t a;uint16_t b,c;uint8_t d[8];};
static_assert(sizeof(ResourceDesc)==56 && sizeof(CopyLocation)==48);
inline constexpr Guid deviceGuid{0x189819f1,0x1db6,0x4b57,{0xbe,0x54,0x18,0x21,0x33,0x9b,0x85,0xf7}};
inline constexpr Guid resourceGuid{0x696442be,0xa72e,0x4059,{0xbc,0x79,0x5b,0x5c,0x98,0x04,0x0f,0xad}};
inline uint64_t method(uint64_t obj,uint32_t index) {
    const auto table=get<uint64_t>(obj);
    if(!table) throw std::runtime_error("missing graphics object vtable");
    const auto fn=get<uint64_t>(table+uint64_t(index)*8);
    if(!fn) throw std::runtime_error("missing graphics method");
    return fn;
}
inline void releaseGraphics(uint64_t resource) {
    if(resource) try {guestCall<uint32_t>(method(resource,2),resource);} catch(...) {}
}
inline bool textureReadback(uint64_t context,Grab& grab) {
    const uint64_t source=get<uint64_t>(grab.texture+0x20);
    const uint64_t dest=get<uint64_t>(grab.item+0x50);
    const uint32_t size=get<uint32_t>(grab.item+0x24),pitch=get<uint32_t>(grab.item+0x58);
    if(!source||!dest||!size||!pitch) {logf("mirror texture copy: missing resource or destination");return false;}
    ResourceDesc desc{};
    guestCall<void>(method(source,10),source,&desc);
    if(desc.dimension!=3||desc.samples!=1||!desc.width||!desc.height||desc.width>8192||desc.height>8192||pitch<desc.width*4||size<size_t(pitch)*desc.height) {
        logf("mirror source desc: dim %u format %u size %llux%u pitch %u bytes %u",desc.dimension,desc.format,static_cast<unsigned long long>(desc.width),desc.height,pitch,size);return false;
    }
    uint64_t device=0;
    if(guestCall<uint32_t>(method(source,7),source,&deviceGuid,&device)!=0||!device) return false;
    ResourceDesc bufferDesc{1,0,size,1,1,1,0,1,0,1,0};
    uint32_t hr=1;
    try {hr=guestCall<uint32_t>(method(device,133),device,dest,&bufferDesc,0u,nullptr,&resourceGuid,&grab.buffer);} catch(...) {releaseGraphics(device);throw;}
    releaseGraphics(device);
    if(hr||!grab.buffer) {logf("mirror buffer creation HRESULT %08X",hr);return false;}
    auto list=get<uint64_t>(context+0x127c8);
    if(!list) {game<void>(0x188430,context+0x12780);list=get<uint64_t>(context+0x127c8);}
    if(!list) return false;
    CopyLocation from{source,0,{}},to{grab.buffer,1,{0,desc.format,static_cast<uint32_t>(desc.width),desc.height,1,pitch}};
    guestCall<void>(method(list,16),list,&to,0u,0u,0u,&from,nullptr);
    return true;
}
inline int stillStep(int what) {
    try {
        const uint64_t context = drawingContext();
        if (!context || !readable(context+0x121A4,1) || !readable(context+0x12780,8)) return -1;
        if (what == 1) {
            const uint64_t layers = *reinterpret_cast<uint64_t*>(g_base + kLayers) ? reinterpret_cast<uint64_t>(g_base) + kLayers : 0;
            uint64_t from[7] = {*reinterpret_cast<uint64_t*>(g_base + kFinished)};
            for (int i = 1; i < 7; i++) {  // a layer is a target, its texture at +8
                const uint64_t target = layers ? get<uint64_t>(layers + 8ull * (i - 1)) : 0;
                from[i] = target ? get<uint64_t>(target + 8) : 0;
            }
            for (int i = 0; i < 7; i++) {
                const bool ours = from[i] && get<uint64_t>(from[i]) == reinterpret_cast<uint64_t>(g_base) + 0x61ECDB0;
                const bool wanted = i == 1 || i == 2 || i == 3 || i == 4 || i == 6;  // what our own light is worked out from
                if (!ours && wanted) return -1;
                if (!ours || (!wanted && !g_more)) continue;
                g_grabs[i].texture = from[i];
                g_grabs[i].item = game<uint64_t>(kItemNew, from[i]);
                if (wanted && !ensureCopyDestination(g_grabs[i].item)) return -1;
            }
            if (!layersAre(context, kRead)) return -1;
            bool copied=layersAre(context,kCopyFrom);
            for (Grab& g : g_grabs) {
                if(!copied) break;
                if (!g.item) continue;
                *reinterpret_cast<uint8_t*>(context + 0x121A4) = 1;
                if(!textureReadback(context,g)) copied=false;
            }
            const bool restored=layersAre(context,kRead);
            return copied&&restored?2:-1;
        }
        if (what == 3) {
            for (Grab& g : g_grabs)
                if (g.item) {releaseGraphics(g.buffer);game<void>(kItemFreeCopy,g.item);game<void>(kItemFree,g.item);g={};}
            return 0;
        }
    } catch (...) {
        return -1;
    }
    return what;
}

inline void onDrawingThread() {
    g_drawn++;
    const int what = g_step;
    if (what == 3) g_step = stillStep(what);
}
inline void onDrawn() {
    if (g_drawing && g_step == 1) g_step = stillStep(1);
}

inline void frame() { hold(), ::frame(); }
inline bool waitStep(int until) {
    for (int i = 0; i < 150; i++) {
        if (g_step == until) return true;
        if (g_step < 0) break;
        frame();
    }
    return false;
}

inline bool codeAsExpected() {
    for (const CodeSum& c : kStillCode)
        // The program that runs the game may replace the copy functions with its own: those then start with a jump.
        if (!codeIs(c) && !((c.at == kItemCopy || c.at == kItemFreeCopy) && (g_base[c.at] == 0xE9 || g_base[c.at] == 0xFF))) {
            logf("the game's code at %X is not what was expected", c.at);
            return false;
        }
    return true;
}

// The mirror's layers as they are now; nothing waits for the card.
inline bool copyLayers() {
    if(g_step!=0) {g_step=3;if(!waitStep(0)) return false;}
    g_step = 1;
    if (!waitStep(2)) { g_step=3; waitStep(0); return false; }
    const uint32_t then=g_drawn;
    for(int i=0;i<150 && g_drawn-then<6;i++) frame();
    if(g_drawn-then<6) {g_step=3;waitStep(0);return false;}
    return true;
}
inline std::array<std::vector<uint8_t>,7> layerBuffers;
template<class T> T readItem(uint64_t at) {
    T value{};
    guestRead(at,&value,sizeof(value));
    return value;
}
inline still::Layer layerOf(int i) {
    const uint64_t item=g_grabs[i].item;
    if(!item) {logf("mirror layer %d: missing readback item",i);return {};}
    const auto dest=readItem<uint64_t>(item+0x50);
    const auto data=readItem<uint64_t>(item+0x18);
    const auto w=readItem<uint16_t>(item+8),h=readItem<uint16_t>(item+0xA);
    const auto pitch=readItem<uint32_t>(item+0x58);
    if(!dest||!data||!w||!h||w>8192||h>8192||pitch<uint32_t(w)*4||pitch>32768) {
        logf("mirror layer %d: readback dest=%d data=%d size=%ux%u pitch=%u",i,bool(dest),bool(data),w,h,pitch);return {};
    }
    auto& buffer=layerBuffers[i];buffer.resize(size_t(pitch)*h);
    if(!guestRead(data,buffer.data(),buffer.size())) {logf("mirror layer %d: could not read %zu bytes (copy dest %d)",i,buffer.size(),bool(dest));return {};}
    return {buffer.data(),w,h,static_cast<int>(pitch)};
}
inline void releaseLayers() { g_step = 3, waitStep(0); }

}  // namespace camera
