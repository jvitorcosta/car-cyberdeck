#include "light.h"
#include <Preferences.h>
#include <atomic>
#include "../../util/black/karaokemode.h"

namespace lightfollow {
namespace {
constexpr const char* SPACE = "pokedeck";
constexpr const char* KEY = "light";
std::atomic<int> s_swatch{-1};
}  // namespace

void begin() {
    Preferences p;
    if (!p.begin(SPACE, true)) return;   // nothing saved yet
    s_swatch = karaokemode::keepLit(-1, p.getChar(KEY, -1));
    p.end();
}

void note(int light) {
    const int next = karaokemode::keepLit(s_swatch, light);
    if (next == s_swatch) return;        // NVS is written on a change only
    s_swatch = next;
    Preferences p;
    if (!p.begin(SPACE, false)) return;
    p.putChar(KEY, static_cast<int8_t>(next));
    p.end();
}

int swatch() { return s_swatch; }
}  // namespace lightfollow
