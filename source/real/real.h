// The player's own cars, as they look: photographed in the game when they are registered or changed, and matched to the rows of the garage app.
#pragma once
#include <cstdint>
#include <filesystem>
#include <vector>
struct vise_host_api_v1;

namespace real {
// Null when it runs, otherwise why it doesn't: Garage Lens then goes on with its own photos. folder: where the photos are kept.
const char* start(const vise_host_api_v1* api, const std::filesystem::path& folder);
void stop();
// A row was added to the garage app's page; title: the number of its text, 0 unknown. Only on the game's script thread, inside that call.
void rowAdded(uint64_t field, uint32_t title) noexcept;

struct Owned { uint32_t key = 0, base = 0; uint64_t look = 0; };  // key 0: no car, or one we don't know
struct Page { std::vector<Owned> cars; std::vector<uint32_t> empty; };  // the cars in the order of the screen; the numbers of the rows that say "Empty"
Page page();
// The photo to show for that car: of how it looks now, else the last one there is. Empty: none yet.
std::filesystem::path photo(const Owned& car);
// The one car of that model the game has a record of, as the last page was opened; none when there are more, or when the model is not known.
Owned onlyOne(uint64_t model);
unsigned turn();  // another number when the page or a photo is new
}  // namespace real
