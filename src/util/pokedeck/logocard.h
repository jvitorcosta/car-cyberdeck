#pragma once
#include <cstdint>
// The logo card's timing (data/logo_wide.bin, tools/gen_montage.py --logo): its frames fade in, hold
// and fade out; a sound longer than the card keeps the last lit frame until the sound has as long
// left as the fade-out. PURE, host-tested.
namespace logocard {
constexpr int TAIL = 5;   // the fade-out's frames (gen_montage.py END_OUT)
// The frame to show ms after the card starts with a sound of soundMs (0: none); count when over.
int frame(uint32_t ms, int fps, int count, uint32_t soundMs, int tail = TAIL);
}
