#include "nightlook.h"
#include "../common/rgb565.h"
#include "../common/termpal.h"

namespace nightlook {
namespace {
constexpr int FRAME_PCT = 55, OFF_PCT = 45;

uint16_t at(uint32_t rgb, int pct = 100) {
    const auto ch = [pct, rgb](int shift) { return static_cast<uint8_t>(((rgb >> shift) & 255) * pct / 100); };
    return rgb565::rgb(ch(16), ch(8), ch(0));
}
}  // namespace

Look of(int swatch) {
    const uint32_t text = termpal::rgb(termpal::TEXT, swatch, true);
    const uint32_t dim = termpal::rgb(termpal::DIM, swatch, true);
    return {0, at(text), at(termpal::rgb(termpal::MID, swatch, true)), at(dim), at(text, FRAME_PCT), at(dim, OFF_PCT)};
}

theme::Palette palette(const Look& l) {
    // Field order as theme::Palette: top, topText, iconOff, sky, horizon, grass, boxFill, boxBorder,
    // boxShadow, text, textShadow, dlgFrame, dlgLine, dlgFill, dlgShadow, note.
    return {l.bg,   l.text, l.off,  l.bg,   l.bg,    l.bg, l.bg, l.frame,
            l.bg,   l.text, l.bg,   l.frame, l.bg,   l.bg, l.bg, l.text};
}

}  // namespace nightlook
