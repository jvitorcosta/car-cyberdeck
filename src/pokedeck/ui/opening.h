#pragma once
#include "bootpick.h"
// The Pokédeck's boot opening, as the black deck plays it (black/ui/intro and bootscene): the
// picked video full screen by the clock of its sound, the boot terminal typing over it; its last
// frame held until the deck is online; the WiFi chime; then the montage start sound over that frame
// and the Honda logo card with its sound (no photo montage: that is the black deck's). Without a
// video, the greeting and the logo, no wait (the drives aren't ported yet). Needs the plan's files
// read and the card unmounted. Blocks until it's over, feeding the caller's watchdog.
namespace opening {
// screen false: the panel didn't start, the sounds alone. online: is WiFi up.
void play(const bootpick::Plan& plan, bool screen, bool (*online)());
}
