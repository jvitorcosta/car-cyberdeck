#pragma once
#include "../../black/core/media.h"
// The black deck's media:: (black/core/media.h) over the SD card, with what the boot opening needs
// besides: it reads its files ahead, unmounts the card, and frees them when it's over. Once the
// card is unmounted, media::get answers only with what was read.
namespace media {
bool preload(const char* name);   // reads /cardeck/<name> into PSRAM now; false: not there, or no memory
void forget(const char* name);    // frees it, once nothing reads it any more; safe for a name not kept
}
