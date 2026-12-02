#pragma once
#include <TFT_eSPI.h>
// The black deck's boot opening: the photo montage (data/montage.bin, ending in the red-on-black
// logo card), silent, by the clock. Blocks until the last frame has had its time, then leaves the
// screen black. Returns at once with no montage (missing, empty or corrupt) or no memory for the
// JPEG workspace. Nothing here waits for WiFi: the network task joins it underneath.
namespace opening {
void play(TFT_eSPI& tft);
}
