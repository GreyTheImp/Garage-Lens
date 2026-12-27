// The files, the rows and the timing of real.cpp outside the game: the game's memory is made up here.
#include <fstream>
#define cars catalog_cars  // the catalogue and the game side both use that name; the plugin keeps them in separate files
#include "../../source/standouts.h"
#undef cars
#include "../../source/real/real.cpp"
#include "../../source/owned.h"
static int bad = 0;
#define CHECK(x) do { if (!(x)) printf("line %d: %s\n", __LINE__, #x), bad++; } while (0)
static uint8_t* g_script; static size_t g_used = 0x40000;
static uint64_t take(size_t n) { const uint64_t at = uint64_t(g_script) + g_used; g_used += (n + 15) & ~size_t{15}; return at; }
template <class T> static void put(uint64_t at, T v) { memcpy(reinterpret_cast<void*>(at), &v, sizeof v); }
static uint64_t carList(const std::vector<uint32_t>& keys) {
    const uint64_t l = take(0x20), a = take(0x28 + 0x40 * (keys.size() + 1));
    put<uint64_t>(l, 0x1234560), put(l + 8, a), put(l + 16, uint32_t(keys.size())), put(a + 8, uint32_t(keys.size() + 1)), put(a + 16, 0x40u);
    for (size_t i = 0; i < keys.size(); i++) put(a + 0x28 + 0x40 * i + 0x34, keys[i]);
    return l;
}
struct Drawn { uint64_t field, list, array; uint32_t n = 0; };
static Drawn rows() { Drawn r{take(16), take(0x20), take(0x28 + 8 * 40)}; put(r.field, r.list), put(r.list + 8, r.array), put(r.array + 8, 40u), put(r.array + 12, 40u), put(r.array + 16, 8u); return r; }
static void add(Drawn& r, uint32_t number, bool empty, uint32_t title = 77) {
    if (empty) title = 0;
    const uint64_t box = take(0x20), row = take(0x40);
    put(box + 8, row), put(row + 8, number), put(row + 0x10, uint64_t(empty ? 0 : row)), put(row + 0x18, empty ? 0u : 0x682549AAu), put(row + 0x30, empty ? 1u : 0u);
    put(r.array + 0x28 + 8 * r.n, box), put(r.list + 16, ++r.n), real::rowAdded(r.field, title);
}
// A round without the game: what stands in the way, and what each car does.
struct Made {
    int taken = 0, blockedAfter = 1000, brokenAt = -1, leftAt = -1, badAt = -1, badFrom = 1000;
    std::vector<uint32_t> order;
    const char* in = nullptr;
    const char* obstacle() const { return taken >= blockedAfter ? "inside" : nullptr; }
    const char* disturbed() const { return obstacle() ? obstacle() : taken - 1 == leftAt ? "too far" : nullptr; }
    const char* trouble() const { return in; }
    const char* take(const cars::Car& c) {
        const int n = taken++;
        order.push_back(c.key), in = n == brokenAt ? "stands still" : nullptr;
        return n == brokenAt || n == leftAt || n == badAt || n >= badFrom ? "did not come out" : nullptr;
    }
};
int main() {
    g_folder = fs::temp_directory_path() / ("gl_real_test" + std::to_string(GetCurrentProcessId())); fs::remove_all(g_folder); fs::create_directories(g_folder);
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0xB000000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_script = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x200000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    // Four saved cars; the third is not the player's.
    const uint32_t keys[4] = {0x11, 0x22, 0x33, 0x44}, kits[4] = {0x1ae1f4f1, 0x32ad4ee5, 0xda5c6966, 0x1ae1f4f1};
    static uint64_t records[4]; static uint32_t parts[3] = {1, 2, 3};
    for (int i = 0; i < 4; i++) { cars::Saved* s = new cars::Saved{}; s->key = keys[i], s->base = kits[i], s->count = 3, s->parts = uint64_t(parts), s->seed = uint16_t(i), records[i] = uint64_t(s); }
    put(uint64_t(g_base) + cars::kCount, 4u), put(uint64_t(g_base) + cars::kRecords, uint64_t(records));
    cars::g_owned = {0x11, 0x22, 0x44}, cars::g_ownedKnown = true;
    const auto all = cars::all(false); CHECK(all.size() == 3);

    // Drawn: "Empty" for the cars that are out, then one impounded, then two in the garage.
    const uint64_t at = take(24); put(at, carList({})), put(at + 8, carList({0x44, 0x11})), put(at + 16, carList({0x22}));
    Drawn p = rows(); add(p, 0, true), add(p, 1, false), add(p, 2, false), add(p, 3, false);
    real::Page g = real::page(); CHECK(g.cars.size() == 3 && g.cars[0].key == 0x22 && g.cars[1].key == 0x44 && g.cars[2].key == 0x11); CHECK(g.empty == std::vector<uint32_t>{0});
    GarageList l; const auto model = [](std::string_view id) { for (auto& m : models) if (id == m.id) return m.hash; return uint64_t{0}; };
    const uint64_t ganado = model("ganado"), other = model("tailgater2"); CHECK(ganado && other);
    const auto fill = [&](std::vector<uint64_t> ids) { l = {}; for (uint64_t i : ids) l.observe(GarageList::make, i), l.observe(GarageList::label, i); l.bound = unsigned(ids.size() + real::page().empty.size()); };
    const auto own_ = [&](int row) { return ownCar(l, g, carIndex(l, g, row)).key; };
    fill({other, ganado, ganado});
    CHECK(samePage(l, g)); CHECK(own_(0) == 0); CHECK(own_(1) == 0x22); CHECK(own_(2) == 0x44); CHECK(own_(3) == 0x11); CHECK(own_(4) == 0 && own_(-1) == 0);
    CHECK(!selectCard(l, carIndex(l, g, 0)) && std::string_view(selectCard(l, carIndex(l, g, 1), false, false)->id) == "tailgater2");  // the portrait counts like the photo
    l.bound--; CHECK(own_(1) == 0 && own_(2) == 0 && carIndex(l, g, 2) == 2); l.bound++;  // empty rows that don't add up
    fill({ganado, other, ganado}); CHECK(!samePage(l, g));  // another order
    fill({other, other, ganado}); CHECK(!samePage(l, g));   // one model, two kits
    fill({other, ganado}); CHECK(!samePage(l, g));          // a row short
    fill({ganado, other, other}); CHECK(!samePage(l, g));   // the kit of another model
    // The app opened again, its lists gone: the page before holds. Then another page with a car that is not theirs.
    memset(reinterpret_cast<void*>(at), 0, 24); Drawn q = rows(); add(q, 0, true); CHECK(real::page().cars.empty()); add(q, 1, false), add(q, 2, false), add(q, 3, false); g = real::page(); CHECK(g.cars.size() == 3 && g.empty.size() == 1);
    q = rows(); add(q, 0, true), add(q, 1, false), add(q, 2, false, 78), add(q, 3, false); CHECK(real::page().cars.empty());  // another car in one row
    q = rows(); add(q, 0, false); CHECK(real::page().cars.empty() && real::page().empty.empty());                       // another page
    q = rows(); add(q, 0, true), add(q, 1, false, 0), add(q, 2, false), add(q, 3, false); CHECK(real::page().cars.empty());   // a row without a known text
    q = rows(); add(q, 0, true), add(q, 1, false), add(q, 2, false), add(q, 3, false); CHECK(real::page().cars.size() == 3);  // the first one again
    const uint64_t at2 = take(24); put(at2, carList({0x11})), put(at2 + 8, carList({0x33, 0x22})), put(at2 + 16, carList({}));
    g_why = 0; Drawn t = rows(); add(t, 0, false); g = real::page(); CHECK(g.cars.size() == 3 && g.cars[0].key == 0x11 && g.cars[1].key == 0x33 && g.cars[2].key == 0x22 && g_why == 8);  // not known to be theirs yet: shown, and looked for
    real::rowAdded(0, 1), real::rowAdded(7, 1), real::rowAdded(0x7FF000000000, 1);  // not a page at all

    // The lists not found beside the page (2026-12-27: one car out, "Empty", one impounded): by the model, when the game has one car of it.
    memset(reinterpret_cast<void*>(at2), 0, 24); g_before = {}; g_now = {};
    g_models = {{kits[0], ganado}, {kits[1], other}, {kits[2], model("aleutian")}}; CHECK(model("aleutian"));
    t = rows(); add(t, 0, false), add(t, 1, true), add(t, 2, false); g = real::page(); CHECK(g.cars.empty() && g.empty == std::vector<uint32_t>{1});
    fill({other, model("aleutian")}); CHECK(own_(0) == 0x22 && own_(1) == 0 && own_(2) == 0x33 && own_(3) == 0);
    fill({other, ganado}); CHECK(own_(0) == 0x22 && own_(2) == 0);  // two of that model: not known which
    CHECK(real::onlyOne(0).key == 0 && real::onlyOne(1).key == 0);
    // An impounded car that is not among the player's at the moment, but has its record: the lists still count.
    cars::g_owned = {0x22, 0x44}; const uint64_t at3 = take(24); put(at3, carList({0x22})), put(at3 + 8, carList({})), put(at3 + 16, carList({0x11}));
    t = rows(); add(t, 0, false), add(t, 1, true), add(t, 2, false); g = real::page(); CHECK(g.cars.size() == 2 && g.cars[0].key == 0x22 && g.cars[1].key == 0x11 && own_(2) == 0x11);
    CHECK(cars::all(false).size() == 2 && cars::records().size() == 4); cars::g_owned = {0x11, 0x22, 0x44};
    // An impounded car the game keeps no record of (ViceGaragePics 0.3.4): still theirs, as it was last seen; after a start only its key is known.
    const uint64_t full = records[0]; cars::Saved gone{}; records[0] = uint64_t(&gone); CHECK(cars::records().size() == 3);
    t = rows(); add(t, 0, false), add(t, 1, true), add(t, 2, false); g = real::page(); CHECK(g.cars.size() == 2 && g.cars[1].key == 0x11 && g.cars[1].base == kits[0] && own_(0) == 0x22 && own_(2) == 0x11);
    g_known.clear(); t = rows(); add(t, 0, false), add(t, 1, true), add(t, 2, false); g = real::page(); CHECK(g.cars.size() == 2 && g.cars[1].key == 0x11 && !g.cars[1].base && own_(0) == 0x22 && own_(2) == 0x11);
    put(at3 + 16, carList({0x99, 0x98, 0x97})); g_now = {}; g_before = {}; t = rows(); add(t, 0, false); CHECK(real::page().cars.empty());  // more strangers than cars: not the lists
    records[0] = full;

    // Files: the look now, else the last one; four kept; found again after a start.
    studio::Picture pic; pic.w = 508, pic.h = 227, pic.px.assign(508 * 227, 0xFF336699);
    cars::Car c = all[0]; const auto own = [&] { return real::Owned{c.key, c.base, lookOf(c)}; };
    CHECK(real::photo(own()).empty()); CHECK(!has(c)); const unsigned was = real::turn(); CHECK(!save(c, pic)); CHECK(real::turn() != was); CHECK(has(c)); const fs::path first = real::photo(own()); CHECK(fs::exists(first));
    c.look++; CHECK(!has(c)); CHECK(real::photo(own()) == first);
    for (int i = 0; i < 5; i++) { CHECK(!save(c, pic)); Sleep(15); c.look++; }
    c.look--; CHECK(has(c)); CHECK(!fs::exists(first)); CHECK(std::distance(fs::directory_iterator(g_folder), {}) == 4);
    { std::ofstream(g_folder / "notes.png") << "x"; std::ofstream(g_folder / "0000001G-0000000000000000.png") << "x"; }
    const fs::path now = real::photo(own()); g_files.clear(); readFolder(); CHECK(g_files.size() == 1 && g_files[c.key].size() == 4); CHECK(real::photo(own()) == now); c.look += 50; CHECK(real::photo(own()) == now);
    CHECK(real::photo({}).empty());
    g_folder = "Z:\\nowhere"; CHECK(save(all[1], pic) != nullptr); CHECK(!has(all[1]));

    // When: a rest between two photos, longer and longer after a failure, then no more until the look changes.
    c = all[1]; CHECK(due(c) == 1); g_taken[c.key] = GetTickCount64(); CHECK(due(c) > GetTickCount64() + 50000); g_taken.clear();
    failed(c); CHECK(due(c) > GetTickCount64() + 50000 && due(c) < GetTickCount64() + 70000); failed(c); CHECK(due(c) > GetTickCount64() + 200000); failed(c), failed(c); CHECK(due(c) == 0); c.look++; CHECK(due(c) > GetTickCount64() + 800000); failed(c); CHECK(due(c) == 0);

    // A round of a hundred cars: it ends when it is not the car's fault, and only the car in hand ever counts a failure.
    std::vector<cars::Car> many(100);
    for (uint32_t i = 0; i < 100; i++) many[i].key = 0x1000 + i;
    const auto fresh = [] { g_retry.clear(), g_taken.clear(), g_now = {}, g_before = {}; };
    fresh(); { Made m; const Round r = goThrough(many, m); CHECK(r.made == 100 && !r.stop && g_retry.empty() && g_taken.size() == 100 && m.order[0] == 0x1000 && m.order[99] == 0x1063); }
    fresh(); { Made m; m.brokenAt = 3; const Round r = goThrough(many, m); CHECK(r.made == 3 && r.stop && m.taken == 4 && g_retry.size() == 1 && g_retry.count(0x1003)); }  // the studio
    fresh(); { Made m; m.blockedAfter = 40; const Round r = goThrough(many, m); CHECK(r.made == 40 && r.stop && m.taken == 40 && g_retry.empty()); }                        // into a building
    fresh(); { Made m; m.leftAt = 5; const Round r = goThrough(many, m); CHECK(r.made == 5 && r.stop && m.taken == 6 && g_retry.empty()); }                                  // driving off
    fresh(); { Made m; m.badAt = 7; const Round r = goThrough(many, m); CHECK(r.made == 99 && !r.stop && g_retry.size() == 1 && g_retry.count(0x1007)); }                    // one bad car
    fresh(); { Made m; m.badFrom = 10; const Round r = goThrough(many, m); CHECK(r.made == 10 && r.stop && m.taken == 12 && g_retry.size() == 2); }                         // none any more, no reason known
    fresh(); { Made m; g_now.found = true, g_now.cars = {{0x1032, 0, 0}, {0, 0, 0}, {0x1005, 0, 0}}; goThrough(many, m); CHECK(m.order[0] == 0x1032 && m.order[1] == 0x1005 && m.order[2] == 0x1000 && m.order.size() == 100); }  // the page of the app first
    fresh(); { const auto in = [] { return static_cast<int>((g_rest - GetTickCount64() + 5000) / 60000); };
        rest(false); CHECK(in() == 1); rest(false); CHECK(in() == 2); rest(false), rest(false); CHECK(in() == 8); rest(false); CHECK(in() == 8); rest(true); CHECK(in() == 1); }
    { Times t; t.add(33), t.add(60), t.add(11261); CHECK(t.n == 2 && t.slow == 1 && t.pauses == 1 && t.worst == 60); }
    fs::remove_all(fs::temp_directory_path() / ("gl_real_test" + std::to_string(GetCurrentProcessId())));
    printf("%d faults\n", bad); return bad != 0;
}
