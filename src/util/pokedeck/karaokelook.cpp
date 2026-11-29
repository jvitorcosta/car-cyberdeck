#include "karaokelook.h"
#include "../common/termpal.h"

namespace karaokelook {
namespace {
constexpr uint32_t WHITE = 0xFFFFFF;
constexpr int SIDE_PCT = 45;   // the lines before and after: this share of the light's colour
// A colour too close to white (white itself, the green) would hide the sweep: its unsung words go
// down to UNSUNG_PCT, and the side lines with them.
constexpr double SWEEP_MIN = 1.4;
constexpr int UNSUNG_PCT = 75, SIDE_PALE_PCT = 38;
}  // namespace

karaokepal::Pal of(int swatch) {
    karaokepal::Pal p = karaokepal::of(swatch);
    const uint32_t text = p.lit;   // the light's full colour (green for none)
    const bool pale = termpal::contrastOnBlack(WHITE) < SWEEP_MIN * termpal::contrastOnBlack(text);
    p.lit = WHITE;
    p.unsung = pale ? karaokepal::tint(text, UNSUNG_PCT, p.bg) : text;
    p.prev = p.next = karaokepal::tint(text, pale ? SIDE_PALE_PCT : SIDE_PCT, p.bg);
    return p;
}
}  // namespace karaokelook
