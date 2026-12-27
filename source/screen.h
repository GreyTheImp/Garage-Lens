#pragma once
// Places a picture in the game's own phone page, on the GPU, right after the
// game has finished drawing that page. The phone then shows it like any row.
#include "accordion.h"
#include <memory>
#include <string>
#include <vector>

namespace screen {
struct View {accordion::Row row;accordion::Line ground{};};
using Band=std::shared_ptr<const std::vector<uint32_t>>;

// Watch the end of page rendering. Safe to call again after a success.
bool install();
void uninstall();
// Follow the page and, once a band is set, draw. False stops all GPU work.
void show(bool on);
// The player has moved to another row. Its picture follows with set().
void select(unsigned choice);
// The picture for that row. An empty band closes the gap. PageW pixels per line.
void set(Band band,unsigned choice);
// Last known place of the selected row. False when it is not on the page.
bool view(View& out);
// Messages for the log, collected on the game's tick.
std::vector<std::string> messages();
unsigned drawn();
}
