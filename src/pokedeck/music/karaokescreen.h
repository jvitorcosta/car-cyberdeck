#pragma once
#include <TFT_eSPI.h>
#include "app_state.h"
#include "../../black/core/shared.h"
#include "../../util/black/karaokemode.h"
// The karaoke screen at 480x272 (black/core/karaoke switches it on), grown from the black deck's
// black/ui/karaokeview: black, in the car light's colour (util/pokedeck/karaokelook). At the top the
// song left and the artist right, then the progress bar with the walking Pokémon on it; the line
// just sung, the line being sung (up to three rows, 36 px, else 24 px) and the next one. The sung
// words light up as the sweep crosses them (util/black/karaokepick). While the lyrics are searched
// for, and when there are none, a message takes the sung line's place.
namespace karaokescreen {
// One pass: draws what changed. whole: the whole screen (a new song, a new colour, back from another
// screen). light: the car light's swatch (-1: none, green). walker: the song's Pokémon has arrived;
// animMs and step are the walker's clocks. True when it drew.
bool tick(TFT_eSPI& t, const AppState& st, const shared::KaraokeLines& k, karaokemode::Screen sc, uint32_t gen,
          int light, bool walker, uint32_t animMs, int& step, bool whole);
}
