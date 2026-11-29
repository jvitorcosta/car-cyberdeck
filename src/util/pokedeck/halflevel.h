#pragma once
#include <cstddef>
#include <cstdint>
// The Pokédeck's sound level: its amplifier (NS4168, fixed gain) and speaker distort at the black
// deck's digital level, so every clip goes out at half of it. PURE, host-tested.
namespace halflevel {
// n mono samples, halved (toward zero), written to both channels of out2n (2 * n samples).
void stereo(const int16_t* mono, size_t n, int16_t* out2n);
}
