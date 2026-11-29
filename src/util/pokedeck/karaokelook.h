#pragma once
#include "../black/karaokepal.h"
// The Pokédeck's karaoke colours: the black deck's (util/black/karaokepal), with the line being sung
// set well apart from the ones around it. The sung words turn white, the rest of their line stays in
// the light's full colour, and the lines before and after drop to under half of it. PURE, host-tested.
namespace karaokelook {
karaokepal::Pal of(int swatch);   // a ledlook swatch 0..8; -1 or out of range: green
}
