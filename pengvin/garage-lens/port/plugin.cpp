// Garage Lens 0.6.0 ported to PengVIn native Linux x86-64.
#include <pengvin_mod.h>

#include "reader.h"
#include "standouts.h"
#include "art.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace std;

namespace {

struct Display {
    shared_ptr<const Pixels> pixels;
    unsigned revision = 0;
    const Car* car = nullptr;
    bool active = false;
};

struct State {
    vise::Host host{nullptr};
    vise_handle_t tick{}, phoneEvents[6]{};
    Reader reader;
    atomic<uint64_t> frameTime{0}, maxGap{0}, watchUntil{0};
    bool editionsOn = true;
    int row = -1;
    atomic<uint64_t> pulse{0};
    atomic<const Car*> wanted{nullptr};
    atomic<uint32_t> wantedKey{0};
    atomic<uint64_t> wantedModel{0};
    atomic<bool> running{true}, enabled{true};
    thread worker;
    mutex guard;
    Display panel;
    atomic<uint64_t> testUntil{0};
    bool verbose() const {
        auto end = testUntil.load();
        return debug || (end && gl_monotonic_ms() < end);
    }
    string note;
    uint64_t noteUntil = 0;
    uint32_t canvas = 0, uploaded = 0, reported = 0;
    bool autoVenturas = true;
    vector<fs::path> assetRoots;
    atomic<bool> portraits{true};
    bool automaticSnapshots = false;
    bool debug = false;
    float xPercent = 0.15f, yPercent = 0.345f, widthPercent = 0.211f;
};

fs::path g_mod_dir;
fs::path g_data_dir;
mutex g_instance_mtx;
State* instance = nullptr;

struct PendingConfig {
    bool set = false;
    bool portraits = true;
    bool standouts = true;
    bool autoVenturas = true;
    int leftPct = 15;
    int topPct = 34;
    int widthPct = 21;
};
PendingConfig g_pending_cfg;

int readIniInt(const fs::path& file, const string& section, const string& key, int defVal) {
    ifstream in(file);
    if (!in) return defVal;
    auto trim = [](string s) {
        size_t a = 0;
        while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
        size_t b = s.size();
        while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
        return s.substr(a, b - a);
    };
    auto ieq = [](const string& a, const string& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (tolower(static_cast<unsigned char>(a[i])) != tolower(static_cast<unsigned char>(b[i]))) return false;
        return true;
    };
    bool inSection = false;
    string line;
    while (getline(in, line)) {
        string t = trim(line);
        if (t.empty() || t[0] == ';' || t[0] == '#') continue;
        if (t.front() == '[' && t.back() == ']') {
            inSection = ieq(trim(t.substr(1, t.size() - 2)), section);
        } else if (inSection) {
            size_t eq = t.find('=');
            if (eq != string::npos && ieq(trim(t.substr(0, eq)), key)) {
                return static_cast<int>(strtol(trim(t.substr(eq + 1)).c_str(), nullptr, 0));
            }
        }
    }
    return defVal;
}

void tell(State& s, string msg) {
    lock_guard l(s.guard);
    s.note = std::move(msg);
    s.noteUntil = gl_monotonic_ms() + 2300;
}

void hide(State& s) {
    lock_guard l(s.guard);
    s.panel.active = false;
}

const Car* preview(State& s, int row) {
    return selectCard(s.reader.list, row, s.editionsOn, s.autoVenturas);
}

void choose(State& s) {
    if (s.automaticSnapshots) s.reader.refreshPageKeys();
    auto car = preview(s, s.row);
    const auto& list=s.reader.list;
    auto key=s.automaticSnapshots && s.row>=0?list.snapshotKey(unsigned(s.row)):0;
    const auto model=s.row>=0 && unsigned(s.row)<list.count?list.ids[s.row]:0;
    if(s.automaticSnapshots && model && !snapshots_key_matches(key,model)) key=snapshots_resolve_key(model,list.itemAt(unsigned(s.row)));
    const auto old=s.wanted.exchange(car);
    const auto oldKey=s.wantedKey.exchange(key);
    const auto oldModel=s.wantedModel.exchange(model);
    if(old!=car || oldKey!=key || oldModel!=model) hide(s);
    if (s.verbose() && car)
        s.host.log(VISE_LOG_INFO, "Garage Lens Native: row " + to_string(s.row) + " " + car->id + " vehicle key " + to_string(key) + " preset " + to_string(s.row>=0?list.itemAt(unsigned(s.row)):0));
}

void reset(State& s) {
    s.reader.stop();
    s.reader.list = {};
    s.row = -1;
    s.wanted = nullptr;
    s.wantedKey=0;
    s.wantedModel=0;
    lock_guard l(s.guard);
    s.panel.active = false;
}

void VISE_CALL phoneEvent(void* ctx, vise_str_view_t name, vise_str_view_t body) noexcept try {
    auto& s = *static_cast<State*>(ctx);
    auto topic = vise::view(name);
    if (topic == "GLNative:test") {
        s.testUntil = vise::view(body) == "1" ? gl_monotonic_ms() + 50000 : 0;
        return;
    }
    if (topic == "GLNative:clear") {
        s.pulse = 0;
        reset(s);
        return;
    }
    s.pulse = gl_monotonic_ms();
    if (topic == "GLNative:pulse") return;
    if (topic == "GLNative:begin") {
        reset(s);
        if (s.verbose()) {
            s.maxGap = 0;
            s.watchUntil = gl_monotonic_ms() + 2000;
        }
        if (s.enabled && !s.reader.begin())
            s.host.log(VISE_LOG_WARN, "Garage Lens Native: vehicle observer unavailable");
        return;
    }
    s.row = topic == "GLNative:row" ? rowNumber(vise::view(body)) : -1;
    choose(s);
} catch (...) {
    reset(*static_cast<State*>(ctx));
}

void detachPhone(State& s) {
    for (auto h : s.phoneEvents)
        if (h.id) (void)s.host.unsubscribe_event(h);
}

void VISE_CALL tick(void* ctx, double) noexcept try {
    auto& s = *static_cast<State*>(ctx);
    const auto now = gl_monotonic_ms();
    if (!s.reader.owned && s.pulse && now - s.pulse > 1250) {
        s.pulse = 0;
        reset(s);
    }
    if (s.verbose() && s.watchUntil && now >= s.watchUntil) {
        s.watchUntil = 0;
        s.host.log(VISE_LOG_INFO,
                   "Garage Lens Native: largest HUD gap in launch window " + to_string(s.maxGap.load()) + " ms");
    }
    auto result = s.reader.poll();
    if (result != Reader::waiting && s.verbose())
        s.host.log(VISE_LOG_INFO, "Garage Lens Native: capture " + to_string(s.reader.samples) + " ticks, " +
                                      to_string(gl_monotonic_ms() - s.reader.start) + " ms");
    if (result == Reader::complete) {
        s.pulse = gl_monotonic_ms();
        const auto& list = s.reader.list;
        if (s.verbose()) {
            s.host.log(VISE_LOG_INFO, "Garage Lens Native: list size " + to_string(list.count));
            for (unsigned i = 0; i < list.count; i++) {
                auto c = preview(s, int(i));
                s.host.log(VISE_LOG_INFO, "Garage Lens Native: label row " + to_string(i) + " " +
                                              to_string(list.titleAt(i)) + " " + (c ? c->id : "unknown"));
            }
        }
        choose(s);
    } else if (s.automaticSnapshots && !s.reader.owned && s.reader.refreshPageKeys()) {
        choose(s);
    } else if (result == Reader::failed) {
        reset(s);
        if (s.verbose()) s.host.log(VISE_LOG_INFO, "Garage Lens Native: no complete garage list");
    }
} catch (...) {
}

void workerLoop(State* s) {
    const auto studio = loadStudio(s->assetRoots);
    const Car* lastCar=nullptr;
    uint32_t lastKey=0;
    uint64_t lastModel=0,lastRevision=0;
    while (s->running) {
        this_thread::sleep_for(chrono::milliseconds(32));
        const auto* car=s->wanted.load();
        const auto key=s->wantedKey.load();
        const auto model=s->wantedModel.load();
        if(!s->enabled || !car) continue;
        const auto revision = s->automaticSnapshots ? snapshots_revision() : 0;
        {
            lock_guard l(s->guard);
            if(s->panel.active && lastCar==car && lastKey==key && lastModel==model && lastRevision==revision) continue;
        }
        auto pixels = s->automaticSnapshots ? snapshots_lookup(key, model) : nullptr;
        Photo photo;
        if(pixels && pixels->size()==size_t(kSnapshotWidth)*kSnapshotHeight) {
            photo=make_shared<Image>(kSnapshotWidth,kSnapshotHeight);photo->px=*pixels;
        } else if(pixels && pixels->size()==size_t(kLegacySnapshotWidth)*kLegacySnapshotHeight) {
            photo=make_shared<Image>(kLegacySnapshotWidth,kLegacySnapshotHeight);photo->px=*pixels;
        }
        auto pic = photo ? Signature::render(*car, photo, studio, false)
                         : vehicleCard(*car, s->assetRoots, studio, s->portraits);
        auto display=make_shared<Pixels>(std::move(pic->px));
        lock_guard l(s->guard);
        if(s->wanted!=car || s->wantedKey!=key || s->wantedModel!=model || !s->enabled) continue;
        s->panel.car=car;s->panel.pixels=std::move(display);s->panel.active=true;++s->panel.revision;
        if(s->verbose()) s->host.log(VISE_LOG_INFO,"Garage Lens Native: preview "+string(car->id)+" key "+to_string(key)+" art="+(photo?"snapshot":"catalog"));
        lastCar=car;lastKey=key;lastModel=model;lastRevision=revision;
    }
}

} // namespace

extern "C" {
void garage_lens_set_host(const pengvin_host_api_t* host) { snapshots_set_host(host); }

void garage_lens_set_dirs(const char* mod_dir, const char* data_dir) {
    if (mod_dir && *mod_dir) g_mod_dir = mod_dir;
    if (data_dir && *data_dir) g_data_dir = data_dir;
}

void garage_lens_set_png_decoder(PngDecodeFn decoder) {
    g_png_decoder.store(decoder, memory_order_release);
}

void garage_lens_toggle_enabled() {
    lock_guard lg(g_instance_mtx);
    if (!instance) return;
    const bool next = !instance->enabled.load();
    instance->enabled.store(next);
    if (instance->automaticSnapshots) snapshots_enabled(next);
    hide(*instance);
    tell(*instance, next ? "Garage Lens   ON" : "Garage Lens   OFF");
}

void garage_lens_set_config(bool portraits, bool standouts, bool auto_venturas,
                            int left_pct, int top_pct, int width_pct) {
    lock_guard lg(g_instance_mtx);
    g_pending_cfg.set = true;
    g_pending_cfg.portraits = portraits;
    g_pending_cfg.standouts = standouts;
    g_pending_cfg.autoVenturas = auto_venturas;
    g_pending_cfg.leftPct = clamp(left_pct, 0, 95);
    g_pending_cfg.topPct = clamp(top_pct, 0, 95);
    g_pending_cfg.widthPct = clamp(width_pct, 13, 32);
    if (instance) {
        instance->portraits = g_pending_cfg.portraits;
        hide(*instance);
        instance->editionsOn = g_pending_cfg.portraits && g_pending_cfg.standouts;
        instance->autoVenturas = g_pending_cfg.autoVenturas;
        instance->xPercent = float(g_pending_cfg.leftPct) * 0.01f;
        instance->yPercent = float(g_pending_cfg.topPct) * 0.01f;
        instance->widthPercent = float(g_pending_cfg.widthPct) * 0.01f;
    }
}

void garage_lens_draw_overlay(const pengvin_overlay_t* surface) {
    if (!surface) return;
    lock_guard lg(g_instance_mtx);
    State* s = instance;
    if (!s) return;

    if (s->verbose()) {
        auto stamp = gl_monotonic_ms();
        auto last = s->frameTime.exchange(stamp);
        if (last && stamp >= last && stamp < s->watchUntil && stamp - last > s->maxGap)
            s->maxGap = stamp - last;
    }

    Display p;
    string note;
    {
        lock_guard l(s->guard);
        p = s->panel;
        if (s->noteUntil > gl_monotonic_ms()) note = s->note;
    }
    const auto now = gl_monotonic_ms();
    const float W = surface->width, H = surface->height;
    if (W < 100.f || H < 100.f) return;

    if (!note.empty() && surface->rect && surface->text) {
        surface->rect(surface->ctx, W * 0.31f, H * 0.083f, W * 0.38f, H * 0.05f, 0.04f, 0.09f, 0.13f, 0.94f, 10.f);
        pengvin_utf8_t txt{reinterpret_cast<const uint8_t*>(note.data()), note.size()};
        surface->text(surface->ctx, W * 0.5f, H * 0.095f, txt, H / 900.f, 0.43f, 1.f, 0.85f, 1.f, 1);
    }

    if (!s->enabled || !p.active || !s->pulse || now - s->pulse > 1250 || !p.pixels || p.pixels->empty())
        return;
    if (!surface->canvas_create || !surface->canvas_update || !surface->canvas_draw)
        return;
    if (!s->canvas) s->canvas = surface->canvas_create(surface->ctx, CW, CH);
    if (!s->canvas) return;
    if (s->uploaded != p.revision) {
        if (!surface->canvas_update(surface->ctx, s->canvas,
                                    reinterpret_cast<const uint8_t*>(p.pixels->data()),
                                    p.pixels->size() * 4, CW * 4))
            return;
        s->uploaded = p.revision;
    }
    const float width = min(H * 0.51f, W * s->widthPercent);
    const float height = width * float(CH) / float(CW);
    const float x = min(W * s->xPercent, W - width);
    const float y = min(H * s->yPercent, H - height);
    const bool drawn=surface->canvas_draw(surface->ctx,s->canvas,x,y,width,height,1.f,1.f,1.f,1.f);
    if (drawn &&
        p.car && s->reported != p.revision) {
        s->reported = p.revision;
        if (s->verbose()) s->host.log(VISE_LOG_INFO, "Garage Lens Native: drawn " + string(p.car->id));
    }
}

vise_status_t VISE_CALL garage_lens_vise_plugin_init(const vise_host_api_v1* host, vise_plugin_info_v1* info) try {
    vise::Host api(host);
    if (api.check() != VISE_OK) return VISE_ERR_ABI_MISMATCH;
    {
        lock_guard lg(g_instance_mtx);
        if (instance) return VISE_ERR_ALREADY_REGISTERED;
    }
    if (vise::fill_info(info, "Garage Lens Snapshots", "0.7.0", "Garage Lens contributors") != VISE_OK)
        return VISE_ERR_INVALID_ARG;

    auto s = make_unique<State>();
    s->host = api;

    // Search data_dir first (user overrides / optional portraits pack), then mod_dir, then mod_dir/GarageLens.
    if (!g_data_dir.empty()) s->assetRoots.push_back(g_data_dir);
    if (!g_mod_dir.empty()) {
        s->assetRoots.push_back(g_mod_dir);
        s->assetRoots.push_back(g_mod_dir / "GarageLens");
    }

    fs::path cfg;
    for (const auto& r : s->assetRoots) {
        if (fs::is_regular_file(r / "GarageLens.ini")) {
            cfg = r / "GarageLens.ini";
            break;
        }
    }
    auto setting = [&](const char* key, int d, int lo, int hi) {
        return clamp(cfg.empty() ? d : readIniInt(cfg, "Preview", key, d), lo, hi);
    };
    s->automaticSnapshots = setting("AutomaticSnapshots", 0, 0, 1) != 0;
    s->portraits = setting("UsePortraits", 1, 0, 1) != 0;
    s->editionsOn = s->portraits && setting("Standouts", 1, 0, 1) != 0;
    s->debug = setting("NativeDebug", 0, 0, 1) != 0;
    s->autoVenturas = setting("AutoVenturas", 1, 0, 1) != 0;
    s->xPercent = float(setting("LeftPercent", 15, 0, 95)) * 0.01f;
    s->yPercent = float(setting("TopPercent", 34, 0, 95)) * 0.01f;
    s->widthPercent = float(setting("WidthPercent", 21, 13, 32)) * 0.01f;
    {
        lock_guard lg(g_instance_mtx);
        if (g_pending_cfg.set) {
            s->portraits = g_pending_cfg.portraits;
            s->editionsOn = g_pending_cfg.portraits && g_pending_cfg.standouts;
            s->autoVenturas = g_pending_cfg.autoVenturas;
            s->xPercent = float(g_pending_cfg.leftPct) * 0.01f;
            s->yPercent = float(g_pending_cfg.topPct) * 0.01f;
            s->widthPercent = float(g_pending_cfg.widthPct) * 0.01f;
        }
    }

    if (!s->reader.bind(api, s->automaticSnapshots))
        return VISE_ERR_NOT_SUPPORTED;
    if (api.register_tick(tick, s.get(), &s->tick) != VISE_OK)
        return VISE_ERR_UNAVAILABLE;

    const char* topics[] = {"GLNative:pulse", "GLNative:begin", "GLNative:clear",
                            "GLNative:hide",  "GLNative:row",   "GLNative:test"};
    for (int i = 0; i < 6; i++) {
        if (api.subscribe_event(topics[i], phoneEvent, s.get(), &s->phoneEvents[i]) != VISE_OK) {
            detachPhone(*s);
            (void)api.unregister_tick(s->tick);
            return VISE_ERR_UNAVAILABLE;
        }
    }

    if (s->automaticSnapshots && !snapshots_start(host, g_data_dir.c_str())) {
        api.log(VISE_LOG_WARN, "Garage Lens: capture unavailable, using Studio portraits");
        s->automaticSnapshots = false;
    }
    if (s->automaticSnapshots) snapshots_enabled(true);
    else api.log(VISE_LOG_INFO, "Garage Lens: catalog mode, automatic snapshots off");
    s->worker = thread(workerLoop, s.get());
    {
        lock_guard lg(g_instance_mtx);
        instance = s.release();
    }
    api.log(VISE_LOG_INFO, "Garage Lens Snapshots 0.7.0 loaded on VISE ABI " +
                               to_string(host->abi_major) + "." + to_string(host->abi_minor));
    return VISE_OK;
} catch (...) {
    return VISE_ERR_INTERNAL;
}

void VISE_CALL garage_lens_vise_plugin_shutdown(const vise_host_api_v1*) {
    State* s = nullptr;
    {
        lock_guard lg(g_instance_mtx);
        s = instance;
        instance = nullptr;
    }
    if (!s) return;
    s->running = false;
    detachPhone(*s);
    (void)s->host.unregister_tick(s->tick);
    s->reader.stop();
    if (s->worker.joinable()) s->worker.join();
    if (s->automaticSnapshots) snapshots_stop();
    delete s;
}

} // extern "C"
