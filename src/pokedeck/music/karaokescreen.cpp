// Copied from black/ui/karaokeview.cpp and black/main.cpp's drawKaraokeView, laid out for 480x272
// (karaokescreen.h). No camera panel and no link tags here: this deck has neither GPS nor cameras.
#include "karaokescreen.h"
#include <Arduino.h>
#include <cstring>
#include "nowscreen.h"
#include "../../black/core/mem.h"
#include "../../black/ui/lyricmsg.h"
#include "../../black/ui/textdraw.h"
#include "../../util/black/glyphrun.h"
#include "../../util/black/karaokepal.h"
#include "../../util/black/karaokepick.h"
#include "../../util/black/lyricface.h"
#include "../../util/common/rgb565.h"

namespace karaokescreen {
namespace {
using lyricface::Face;

constexpr uint32_t BAR_MS = 250, SWEEP_MS = 80, WALK_MS = 120;

// ---- layout (480x272) ----
constexpr int W = 480, H = 272;
constexpr int TEXT_X = 16, TEXT_W = W - 2 * TEXT_X;
constexpr int SONG_Y = 2, SONG_GAP = 16, ARTIST_MAX_W = TEXT_W / 2;
// The walker (32 px) stands on the bar's top, under the song's row.
constexpr int BAR_Y = 68, BAR_H = 4;
constexpr int PREV_Y = 78;                  // the line just sung
constexpr int ROW1_Y = 110;                 // the sung line's first row
constexpr int NEXT_GAP = 4;                 // the next line, under the sung line's last row
constexpr Face SIDE = Face::SUNG_SMALL;     // the song's row and the lines around the sung one

struct Colours { uint16_t bg, song, artist, barOn, barOff, lit, unsung, prev, next; };
Colours s_c;
glyphrun::Item* s_items = nullptr;          // the sung line, decoded (PSRAM)
glyphrun::Rows s_rows{};                    // its rows; n 0 for nothing to sweep
Face s_face = Face::SUNG;
int s_w[glyphrun::MAX_ROWS] = {};           // its rows' widths; all 0 for a message
int s_lit = 0;                              // px swept so far

void setLook(int light) {
    const karaokepal::Pal p = karaokepal::of(light);
    s_c = {rgb565::hex(p.bg),     rgb565::hex(p.song),  rgb565::hex(p.artist),
           rgb565::hex(p.barOn),  rgb565::hex(p.barOff), rgb565::hex(p.lit),
           rgb565::hex(p.unsung), rgb565::hex(p.prev),  rgb565::hex(p.next)};
}

int rowY(int row) { return ROW1_Y + row * lyricface::lineHeight(s_face); }

void drawRow(TFT_eSPI& t, int row, uint16_t fg) {
    ui::drawRunFace(t, s_items + s_rows.start[row], s_rows.end[row] - s_rows.start[row], TEXT_X, rowY(row), fg,
                    s_face);
}

// The lit tone over a row, clipped to x0..x1 (from TEXT_X).
void litBand(TFT_eSPI& t, int row, int x0, int x1) {
    t.setViewport(TEXT_X + x0, rowY(row), x1 - x0, lyricface::lineHeight(s_face), false);
    drawRow(t, row, s_c.lit);
    t.resetViewport();
}

// One row of text in SIDE at y, cut with "..." to maxW, from TEXT_X or (right) ending at the row's
// end. Its width.
int drawLine(TFT_eSPI& t, const char* utf8, int y, uint16_t fg, bool upper = false, int maxW = TEXT_W,
             bool right = false) {
    constexpr size_t MAX_ITEMS = 96;
    static glyphrun::Item items[MAX_ITEMS];   // the loop task's only
    size_t n = glyphrun::decode(utf8, items, MAX_ITEMS, ui::faceWidth, ui::wideWidth, ui::faceCtx(SIDE), upper,
                                ui::emojiWidth, ui::emojiSeq);
    n = glyphrun::fit(items, n, MAX_ITEMS, maxW, ui::faceWidth, ui::faceCtx(SIDE));
    const int w = glyphrun::width(items, n);
    ui::drawRunFace(t, items, n, right ? TEXT_X + TEXT_W - w : TEXT_X, y, fg, SIDE);
    return w;
}

// The sung line (or a message) in s_items, wrapped in the largest face that fits it; "..." on the
// last row only when even the smaller one doesn't.
void layOut(const char* sung, size_t cap) {
    size_t n = 0;
    for (Face f : {Face::SUNG, Face::SUNG_SMALL}) {
        s_face = f;
        n = glyphrun::decode(sung, s_items, cap, ui::faceWidth, ui::wideWidth, ui::faceCtx(f), false,
                             ui::emojiWidth, ui::emojiSeq);
        s_rows = glyphrun::wrapRows(s_items, n, TEXT_W, 3 * ui::faceWidth('.', ui::faceCtx(f)), lyricface::rows(f));
        if (!s_rows.ellipsis) return;
    }
    // past the last row's end nothing is drawn, so "..." can overwrite it (s_items has room for 3)
    size_t& end = s_rows.end[s_rows.n - 1];
    for (int i = 0; i < 3; ++i)
        s_items[end++] = {glyphrun::Kind::Ascii, '.', txt::Mark::None, '.',
                          static_cast<uint8_t>(ui::faceWidth('.', ui::faceCtx(s_face)))};
}

void drawLines(TFT_eSPI& t, const shared::KaraokeLines& k, const char* message) {
    const int sideH = lyricface::lineHeight(SIDE);
    t.fillRect(0, PREV_Y, W, H - PREV_Y, s_c.bg);
    s_rows = {};
    s_w[0] = s_w[1] = s_w[2] = 0;
    s_lit = 0;

    // Before the first line the first line waits in the sung line's place, nothing under it.
    const bool intro = !message && !k.cur[0];
    const char* sung = message ? message : (intro ? k.next : k.cur);
    if (!message && k.prev[0]) drawLine(t, k.prev, PREV_Y, s_c.prev);

    constexpr size_t MAX_ITEMS = lyricmsg::TEXT_CAP;   // one item per byte at most; +3 for "..."
    if (!s_items) s_items = static_cast<glyphrun::Item*>(mem::bigAlloc((MAX_ITEMS + 3) * sizeof(glyphrun::Item)));
    int bottom = ROW1_Y;
    if (s_items && sung[0]) {
        layOut(sung, MAX_ITEMS);
        // A message reads in the lit tone at once; a lyric line starts unsung and gets swept.
        for (int r = 0; r < s_rows.n; ++r) drawRow(t, r, message ? s_c.lit : s_c.unsung);
        bottom = rowY(s_rows.n);
        if (!message)
            for (int r = 0; r < s_rows.n; ++r)
                s_w[r] = glyphrun::width(s_items + s_rows.start[r], s_rows.end[r] - s_rows.start[r]);
        if (message) s_rows.n = 0;
    }
    if (!message && !intro && k.next[0]) drawLine(t, k.next, min(bottom + NEXT_GAP, H - sideH), s_c.next);
}

void drawBar(TFT_eSPI& t, const AppState& st) {
    const float frac = st.durationMs ? static_cast<float>(st.progressMs) / static_cast<float>(st.durationMs) : 0.0f;
    const int fw = frac > 1.0f ? TEXT_W : static_cast<int>(frac * TEXT_W);
    // the played part solid; the rest a thin line through its middle (the yellow deck's bar)
    t.fillRect(TEXT_X, BAR_Y, fw, BAR_H, s_c.barOn);
    t.fillRect(TEXT_X + fw, BAR_Y, TEXT_W - fw, BAR_H, s_c.bg);
    if (fw < TEXT_W) t.drawFastHLine(TEXT_X + fw, BAR_Y + BAR_H / 2, TEXT_W - fw, s_c.barOff);
}

void drawFrame(TFT_eSPI& t, const AppState& st) {
    t.fillScreen(s_c.bg);
    const int artistW = st.artist[0]
        ? drawLine(t, st.artist, SONG_Y, s_c.artist, true, ARTIST_MAX_W, true) + SONG_GAP : 0;
    drawLine(t, st.trackName, SONG_Y, s_c.song, true, TEXT_W - artistW);
    drawBar(t, st);
    pokeui::forgetWalker();
}

void drawSweep(TFT_eSPI& t, int px) {
    const int total = s_w[0] + s_w[1] + s_w[2];
    if (!total) return;
    if (px > total) px = total;
    if (px < s_lit) {   // the song went back inside the line: unsung again, sweep from the start
        for (int r = 0; r < s_rows.n; ++r) drawRow(t, r, s_c.unsung);
        s_lit = 0;
    }
    if (px <= s_lit) return;
    int rowStart = 0;   // the row's first px in the whole line's sweep
    for (int r = 0; r < s_rows.n; ++r) {
        const int a = max(s_lit, rowStart), b = min(px, rowStart + s_w[r]);
        if (b > a) litBand(t, r, a - rowStart, b - rowStart);
        rowStart += s_w[r];
    }
    s_lit = px;
}
}  // namespace

bool tick(TFT_eSPI& t, const AppState& st, const shared::KaraokeLines& k, karaokemode::Screen sc, uint32_t gen,
          int light, bool walker, uint32_t animMs, int& step, bool whole) {
    using lyricstatus::Status;
    static uint32_t lastBar = 0, lastSweep = 0, lastWalk = 0, shownStart = 0;
    static char shownCur[sizeof k.cur], shownNext[sizeof k.next], shownMsg[lyricmsg::TEXT_CAP];
    static int shownPx = 0;
    static lyricmsg::Out msg;
    const uint32_t now = millis();
    bool drew = false;

    const char* message = nullptr;
    if (sc == karaokemode::Screen::NoLyrics || k.status == Status::Searching || k.status == Status::Retrying) {
        const Status s = sc != karaokemode::Screen::NoLyrics ? k.status
                         : k.status == Status::Instrumental ? Status::Instrumental : Status::None;
        lyricmsg::In in{s, 0, st.progressMs, 0, "", st.pokeName, gen};   // age 0: the first message
        lyricmsg::compose(in, msg);
        message = msg.text;
    }
    const char* msgNow = message ? message : "";
    if (whole || k.startMs != shownStart || strcmp(k.cur, shownCur) != 0 || strcmp(k.next, shownNext) != 0 ||
        strcmp(msgNow, shownMsg) != 0) {
        if (whole) {
            setLook(light);
            drawFrame(t, st);
        }
        shownPx = 0;
        drawLines(t, k, message);
        shownStart = k.startMs;
        strlcpy(shownCur, k.cur, sizeof shownCur);
        strlcpy(shownNext, k.next, sizeof shownNext);
        strlcpy(shownMsg, msgNow, sizeof shownMsg);
        lastSweep = lastWalk = 0;   // the sweep and the Pokémon at once, not a frame later
        drew = true;
    }
    if (now - lastBar >= BAR_MS) {
        lastBar = now;
        drawBar(t, st);
        drew = true;
    }
    if (now - lastSweep >= SWEEP_MS) {
        lastSweep = now;
        const int lineW = s_w[0] + s_w[1] + s_w[2];
        const int raw = k.cur[0] ? karaokepick::sweepPx(st.progressMs, k.startMs, k.endMs, lineW) : 0;
        const int px = karaokepick::steadyPx(shownPx, raw, lineW, k.startMs, k.endMs);
        if (px != shownPx) drew = true;
        shownPx = px;
        drawSweep(t, px);
    }
    if (walker && now - lastWalk >= WALK_MS) {
        lastWalk = now;
        if (st.isPlaying) step++;
        pokeui::walkOnBar(st, animMs, step, TEXT_X, TEXT_W, BAR_Y, s_c.bg);
        drew = true;
    }
    return drew;
}
}  // namespace karaokescreen
