#pragma once
#include <cstdint>
#include "../../black/ui/theme.h"
// The Pokédeck's one look ("terminal", picked by the owner): black, thin frames, text in the colour
// of the car's INSIDE light as the yellow deck shows it at night (util/common/termpal's night
// palettes). RGB565, native order. PURE, host-tested.
namespace nightlook {

struct Look {
    uint16_t bg;      // black
    uint16_t text;    // the song, the verse, the played bar
    uint16_t mid;     // the artist, the Pokémon, the time
    uint16_t dim;     // the playlist and the dex number
    uint16_t frame;   // the boxes' lines
    uint16_t off;     // an icon that is off, the volume line
};

// swatch: a ledlook index (0..8), the light's; -1 or out of range is the yellow deck's green.
Look of(int swatch);
// The same look for the code that draws with theme::pal() (text drawing, icons, the status screen).
theme::Palette palette(const Look& l);

}  // namespace nightlook
