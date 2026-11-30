#pragma once
#include <cstdint>
// The boot terminal over the opening's video (black/ui/bootterm), apart because it draws with
// TFT_eSPI, whose headers can't be included beside the panel's (board/panelgfx).
namespace term {
struct Overlay {
    const uint16_t* px;   // the terminal's pixels (termblend::KEY where no glyph); nullptr: none
    int x, y, w, h;       // where it sits on the video
};
bool begin(bool (*online)());   // false: no memory, no terminal
Overlay render(uint32_t t);     // the lines at t ms since the video's start
void retrying();                // WI-FI reads RETRYING... until the deck is online
void end();
}
