#pragma once
#include <TFT_eSPI.h>
#include "app_state.h"
#include "../../util/black/glyphrun.h"
#include "../../util/black/lyricface.h"
#include "../../util/pokedeck/nightlook.h"
// The now-playing screen at 480x272, in the one look (util/pokedeck/nightlook: black, thin frames,
// the car light's colour): the cover left, the song beside it, the walking Pokémon on the bar and
// the verse across the bottom. It grew from the black deck's black/ui/screen_now.cpp, drawing into
// board/canvas. One type scale (the VT323 of the yellow deck and the karaoke, util/black/lyricface):
// 36 px for the song and the verse when they fit one row (else 24 px on two), 24 px for the artist,
// Pokémon and time, 19 px for the strip, genre badge, playlist and dex number. The cover is pushed by the
// caller into ART_*.
// The status scenes aren't ported. The karaoke screen is karaokescreen.h.
namespace pokeui {
constexpr int ART_X = 11, ART_Y = 31, ART_W = 150, ART_H = 150;

// The colours everything draws in (and theme::pal() for the shared code). Redraw all after it.
void setLook(const nightlook::Look& look);
// Everything: top strip, cover box, song box, Pokemon row, bar, verse box.
void drawNow(TFT_eSPI& t, const AppState& st, uint8_t genre);
void drawTopStrip(TFT_eSPI& t, const AppState& st);
void drawCdFrame(TFT_eSPI& t, int frame);          // the CD after "NOW PLAYING" (frame 0..3)
void drawPokeballFrame(TFT_eSPI& t, int frame);    // the ball before the time
void drawNoteFrame(TFT_eSPI& t, int frame);        // the dancing notes beside the verse
void drawProgressRegion(TFT_eSPI& t, const AppState& st);   // ball, time, song and volume bars
// The verse box's text, one verse: large on one row when it fits, else on two rows. True when it
// drew (the text changed).
bool drawLyricArea(TFT_eSPI& t, const char* text, bool notes);
void drawArtistRow(TFT_eSPI& t, const AppState& st, uint8_t genre);   // when the genre arrives
// The walking Pokémon on the bar, into the frame. animMs: the play-time clock; step: the
// frame counter for the fallback bob.
void drawWalker(const AppState& st, uint32_t animMs, int step);
// The same walker on another screen's bar (the karaoke's): feet on barY, between barX and
// barX + barW, over the colour fill.
void walkOnBar(const AppState& st, uint32_t animMs, int step, int barX, int barW, int barY, uint16_t fill);
void forgetWalker();   // a fresh screen: nothing of the walker to clear
// The height Japanese, Chinese and emoji take beside each size (their 16 px cell would look tiny),
// and UTF-8 as drawable items in `face` with them that wide; draw with ui::drawRunFace and the same
// height.
int picturePx(lyricface::Face face);
size_t decodeText(const char* text, glyphrun::Item* items, size_t cap, lyricface::Face face, bool upper);
}
