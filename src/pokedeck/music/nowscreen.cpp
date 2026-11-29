// Copied from black/ui/screen_now.cpp and laid out for 480x272 (nowscreen.h).
#include "nowscreen.h"
#include <cstring>
#include "../board/canvas.h"
#include "../../black/core/mem.h"
#include "../../black/core/shared.h"
#include "../../black/images/walksprite.h"
#include "../../black/ui/battle.h"
#include "../../black/ui/icons.h"
#include "../../black/ui/labels.h"
#include "../../black/ui/pokeball.h"
#include "../../black/ui/textdraw.h"
#include "../../black/ui/theme.h"
#include "../../util/black/genre.h"
#include "../../util/black/genrebadge.h"
#include "../../util/black/glyphrun.h"
#include "../../util/black/interp.h"
#include "../../util/black/lyricface.h"
#include "../../util/black/walkanim.h"
#include "../../util/black/walkrect.h"
#include "../../util/common/text.h"

namespace pokeui {

// ---- layout (480x272 landscape) ----
static constexpr int W = 480, H = 272, STRIP_H = 24;
static constexpr int ART_BOX_X = 8, ART_BOX_Y = 28, ART_BOX = ART_W + 6;
static constexpr int INFO_X = 172, INFO_Y = 28, INFO_W = 300, INFO_H = 106;
static constexpr int TEXT_X = INFO_X + 10, TEXT_W = INFO_W - 20;
// The title: large on one row, else the middle size on two; then the artist (with the genre), then
// the playlist.
static constexpr int TITLE_Y = 31, TITLE_ONE_Y = 36, ARTIST_Y = 80, FROM_Y = 108;
// The walker (32 px) stands on the bar: its top, BAR_Y - 33, stays under the name row.
static constexpr int BAR_X = 174, BAR_Y = 198, BAR_W = 298, BAR_H = 9, VOL_Y = 209;
static constexpr int FILL_X = BAR_X + ui::HP_TAG_W + 1, FILL_W = BAR_W - ui::HP_TAG_W - 2;   // past the "HP" tag
static constexpr int DLG_X = 6, DLG_Y = 214, DLG_W = 468, DLG_H = 56;
static constexpr int NOTE = 2 * icons::SIZE, NOTE_X = DLG_X + 12, NOTE_BOB = 3;
static constexpr int CD_CY = 12;
static constexpr int NAME_X = INFO_X + 2, NAME_Y = 139, TIME_RIGHT = 470, TIME_CLEAR_X = 346, ROW_H = 23;
static constexpr int BADGE_W = 76, BADGE_H = 19;

using lyricface::Face;
static constexpr Face BIG = Face::SUNG, MID = Face::SUNG_SMALL, SMALL = Face::LINE;
static constexpr size_t MAX_ITEMS = 160;   // one item per byte at most

static int s_cdX = 100;
static int s_ballX = -1;
static int s_ballFrame = 0;
static char s_lastLyric[160] = "\x01";
static bool s_lastNotes = true;
static nightlook::Look s_look = nightlook::of(-1);

void setLook(const nightlook::Look& look) {
    s_look = look;
    theme::setCustom(nightlook::palette(look));
}

int picturePx(Face f) { return f == BIG ? 32 : f == MID ? 24 : 16; }
template <int PX> static int wideAt(uint32_t cp, void* ctx) { return ui::wideWidth(cp, ctx) * PX / 16; }
template <int PX> static int emojiAt(uint32_t key, void* ctx) { return ui::emojiWidth(key, ctx) * PX / 16; }

size_t decodeText(const char* text, glyphrun::Item* items, size_t cap, Face face, bool upper) {
    const int px = picturePx(face);
    return glyphrun::decode(text ? text : "", items, cap, ui::faceWidth,
                            px == 32 ? wideAt<32> : px == 24 ? wideAt<24> : wideAt<16>, ui::faceCtx(face), upper,
                            px == 32 ? emojiAt<32> : px == 24 ? emojiAt<24> : emojiAt<16>, ui::emojiSeq);
}

// A screen row's items; room for an ellipsis past the end.
static size_t decode(const char* text, glyphrun::Item* items, Face face, bool upper) {
    return decodeText(text, items, MAX_ITEMS, face, upper);
}

// A run in `face` with the screen's 1 px shadow; y is the row's top. Returns the width.
static int drawFaceRun(TFT_eSPI& t, const glyphrun::Item* it, size_t n, int x, int y, uint16_t fg,
                       uint16_t shadow, Face face) {
    ui::drawRunFace(t, it, n, x + 1, y + 1, shadow, face, picturePx(face));
    return ui::drawRunFace(t, it, n, x, y, fg, face, picturePx(face));
}

// Up to two rows of `text` in `face`, "..." past them, from x (or centred on x). A single row is
// drawn at oneY instead of y.
static void drawRows(TFT_eSPI& t, const char* text, int x, int y, int oneY, int maxW, int rows, uint16_t fg,
                     uint16_t shadow, Face face, bool upper = false, bool centred = false) {
    static glyphrun::Item items[MAX_ITEMS + 3];   // the loop task's only
    const size_t n = decode(text, items, face, upper);
    if (!n) return;
    const int dot = ui::faceWidth('.', ui::faceCtx(face));
    const glyphrun::Rows r = glyphrun::wrapRows(items, n, maxW, 3 * dot, rows);
    for (int i = 0; i < r.n; ++i) {
        size_t len = r.end[i] - r.start[i];
        if (r.ellipsis && i == r.n - 1) {   // items past the last row aren't drawn: "..." takes their place
            for (int k = 0; k < 3; ++k)
                items[r.end[i] + k] = {glyphrun::Kind::Ascii, '.', txt::Mark::None, '.', static_cast<uint8_t>(dot)};
            len += 3;
        }
        const glyphrun::Item* row = items + r.start[i];
        const int left = centred ? x - glyphrun::width(row, len) / 2 : x;
        drawFaceRun(t, row, len, left, r.n == 1 ? oneY : y + i * ROW_H, fg, shadow, face);
    }
}

// True when `text` fits one row of maxW in `face`.
static bool fitsRow(const char* text, int maxW, Face face, bool upper = false) {
    static glyphrun::Item items[MAX_ITEMS + 3];
    const size_t n = decode(text, items, face, upper);
    return glyphrun::width(items, n) <= maxW;
}

static int textW(const char* text, Face face) {
    static glyphrun::Item items[MAX_ITEMS + 3];
    return glyphrun::width(items, decode(text, items, face, false));
}

void drawCdFrame(TFT_eSPI& t, int frame) { ui::drawCd(t, s_cdX, CD_CY, frame, s_look.bg); }

// One row of text in one colour, no shadow to speak of (the screen is black).
static void row(TFT_eSPI& t, const char* text, int x, int y, int maxW, uint16_t col, Face face, bool upper = false) {
    drawRows(t, text, x, y, y, maxW, 1, col, s_look.bg, face, upper);
}

void drawTopStrip(TFT_eSPI& t, const AppState& st) {
    t.fillRect(0, 0, W, STRIP_H, s_look.bg);
    t.drawFastHLine(0, STRIP_H, W, s_look.frame);
    const char* title = ui::topTitle(st.isPlaying);
    row(t, title, 8, 1, 200, s_look.text, SMALL);
    s_cdX = 8 + textW(title, SMALL) + 14;
    drawCdFrame(t, 0);

    const int right = W - 8;
    const char* device = st.deviceName[0] ? st.deviceName : "device";
    const int nameW = textW(device, SMALL) < 160 ? textW(device, SMALL) : 160;
    row(t, device, right - nameW, 1, 160, s_look.mid, SMALL);
    const int devX = right - nameW - 6 - icons::SIZE;
    ui::drawIcon(t, icons::forDevice(st.deviceType), devX, 6, s_look.mid, s_look.bg);
    const int repX = devX - 22, shufX = repX - 20;
    ui::drawIcon(t, icons::Icon::Repeat, repX, 6, st.repeat ? s_look.text : s_look.off, s_look.bg);
    if (st.repeat == 2) {   // repeat-one: tiny "1"
        t.setTextColor(s_look.text);
        t.drawString("1", repX + icons::SIZE, 11, 1);
    }
    ui::drawIcon(t, icons::Icon::Shuffle, shufX, 6, st.shuffle ? s_look.text : s_look.off, s_look.bg);
}

// The ball sits centred on the time's digits.
static int ballY() {
    const lyricface::Font& f = lyricface::font(MID);
    const lyricface::Glyph& g = f.glyph['0' - f.first];
    return NAME_Y + lyricface::ascent(MID) + g.yOffset + g.height / 2 - pokeball::SIZE / 2;
}

static void drawBall(TFT_eSPI& t) {
    if (s_ballX < 0) return;
    const int top = ballY();
    for (int y = 0; y < pokeball::SIZE; ++y)
        for (int x = 0; x < pokeball::SIZE; ++x) {
            uint16_t c;
            switch (pokeball::pixel(x, y, s_ballFrame)) {
                case pokeball::Px::Red:   c = theme::POKE_RED; break;
                case pokeball::Px::White: c = TFT_WHITE; break;
                case pokeball::Px::Dark:  c = theme::BALL_DARK; break;
                default:                  c = s_look.bg; break;
            }
            t.drawPixel(s_ballX + x, top + y, c);   // into the frame: pushImage isn't virtual
        }
}

void drawPokeballFrame(TFT_eSPI& t, int frame) {
    s_ballFrame = frame;
    drawBall(t);
}

// What is left of the song as the Pokemon HP bar (green, yellow, red); the volume as a thin line
// under it.
static void drawBars(TFT_eSPI& t, float left, float volume) {
    if (volume < 0) volume = 0;
    if (volume > 1) volume = 1;
    ui::hpBarBattle(t, BAR_X, BAR_Y, BAR_W, BAR_H, left);
    const int vol = static_cast<int>(static_cast<float>(BAR_W) * volume);
    t.fillRect(BAR_X, VOL_Y, BAR_W, 2, s_look.bg);
    t.fillRect(BAR_X, VOL_Y, vol, 2, s_look.off);
}

void drawProgressRegion(TFT_eSPI& t, const AppState& st) {
    const uint32_t rem = st.durationMs > st.progressMs ? st.durationMs - st.progressMs : 0;
    const uint32_t tot = st.durationMs;
    const float hpFrac = tot ? static_cast<float>(rem) / static_cast<float>(tot) : 1.0f;
    char tbuf[24];
    snprintf(tbuf, sizeof tbuf, "%lu:%02lu/%lu:%02lu", static_cast<unsigned long>(rem / 60000),
             static_cast<unsigned long>((rem / 1000) % 60), static_cast<unsigned long>(tot / 60000),
             static_cast<unsigned long>((tot / 1000) % 60));
    t.fillRect(TIME_CLEAR_X, NAME_Y, TIME_RIGHT + 2 - TIME_CLEAR_X, ROW_H + 1, s_look.bg);
    int w = textW(tbuf, MID);
    if (w + 6 + pokeball::SIZE > TIME_RIGHT - TIME_CLEAR_X) {   // 10 minutes and more: only what is left
        snprintf(tbuf, sizeof tbuf, "-%lu:%02lu", static_cast<unsigned long>(rem / 60000),
                 static_cast<unsigned long>((rem / 1000) % 60));
        w = textW(tbuf, MID);
    }
    row(t, tbuf, TIME_RIGHT - w, NAME_Y, w + 1, s_look.mid, MID);
    s_ballX = TIME_RIGHT - w - 6 - pokeball::SIZE;
    if (s_ballX < TIME_CLEAR_X) s_ballX = -1;
    drawBall(t);
    drawBars(t, hpFrac, static_cast<float>(st.volume) / 100.0f);
}

// Gen-3 summary-style badge: rounded box in the genre's colour, darker border, white label.
static void drawBadge(TFT_eSPI& t, int x, int y, const char* label, uint16_t c) {
    const uint16_t edge = theme::darken(c);
    t.fillRoundRect(x, y, BADGE_W, BADGE_H, 4, c);
    t.drawRoundRect(x, y, BADGE_W, BADGE_H, 4, edge);
    drawRows(t, label, x + BADGE_W / 2, y - 3, y - 3, BADGE_W - 4, 1, TFT_WHITE, edge, SMALL, false, true);
}

// The artist, behind their genre's badge (the genre is looked up by artist, genre/apple).
void drawArtistRow(TFT_eSPI& t, const AppState& st, uint8_t genre) {
    t.fillRect(TEXT_X, ARTIST_Y, TEXT_W, ROW_H + 3, s_look.bg);   // a 24 px picture and its shadow
    int x = TEXT_X, maxW = TEXT_W;
    if (genre != genre::NONE && genre < genrebadge::count()) {
        const genrebadge::Badge& b = genrebadge::at(genre);
        drawBadge(t, x, ARTIST_Y + 4, b.label, b.color);
        x += BADGE_W + 8;
        maxW -= BADGE_W + 8;
    }
    row(t, st.artist[0] ? st.artist : "Artist", x, ARTIST_Y, maxW, s_look.mid, MID);
}

// The two notes at the ends of the verse's box, twice the icon's size. frame < 0: at rest; else
// they bob in opposite directions. Only their own columns are repainted, never the verse.
static void drawNotes(TFT_eSPI& t, int frame) {
    const int y = DLG_Y + (DLG_H - NOTE) / 2;
    const int bob = frame < 0 ? 0 : (frame & 1) ? NOTE_BOB : -NOTE_BOB;
    const int xs[2] = {NOTE_X, DLG_X + DLG_W - 12 - NOTE};
    for (int side = 0; side < 2; ++side) {
        t.fillRect(xs[side], y - NOTE_BOB, NOTE, NOTE + 2 * NOTE_BOB, s_look.bg);
        const int top = y + (side ? -bob : bob);
        for (int py = 0; py < icons::SIZE; ++py)
            for (int px = 0; px < icons::SIZE; ++px)
                if (icons::pixel(icons::Icon::Note, px, py)) t.fillRect(xs[side] + 2 * px, top + 2 * py, 2, 2, s_look.text);
    }
}

void drawNoteFrame(TFT_eSPI& t, int frame) {
    if (s_lastNotes && s_lastLyric[0] && s_lastLyric[0] != '\x01') drawNotes(t, frame);   // plain lyrics have none
}

static void paintLyric(TFT_eSPI& t, bool notes);

bool drawLyricArea(TFT_eSPI& t, const char* text, bool notes) {
    const char* line = text ? text : "";
    if (notes == s_lastNotes && strncmp(s_lastLyric, line, sizeof s_lastLyric) == 0) return false;
    s_lastNotes = notes;
    txt::copy(s_lastLyric, line, sizeof s_lastLyric);
    paintLyric(t, notes);
    return true;
}

// One verse: large on one row when it fits, else the middle size on two.
static void paintLyric(TFT_eSPI& t, bool notes) {
    t.fillRect(DLG_X, DLG_Y, DLG_W, DLG_H, s_look.bg);   // the whole box: descenders reach its frame
    t.drawRect(DLG_X, DLG_Y, DLG_W, DLG_H, s_look.frame);
    if (!s_lastLyric[0]) return;
    if (notes) drawNotes(t, -1);
    const int maxW = DLG_W - 2 * (12 + NOTE + 4), cx = DLG_X + DLG_W / 2;
    const bool one = fitsRow(s_lastLyric, maxW, BIG);
    const Face face = one ? BIG : MID;
    const int oneY = one ? DLG_Y + (DLG_H - lyricface::lineHeight(BIG)) / 2
                         : DLG_Y + (DLG_H - lyricface::lineHeight(MID)) / 2;
    drawRows(t, s_lastLyric, cx, DLG_Y + 3, oneY, maxW, one ? 1 : 2, s_look.text, s_look.bg, face, false, true);
}

// The walker's last rect on screen (walkrect); a fresh screen has none.
static walkrect::Rect s_walk{0, 0, 0, 0};

void forgetWalker() { s_walk = {0, 0, 0, 0}; }

void drawWalker(const AppState& st, uint32_t animMs, int step) {
    walkOnBar(st, animMs, step, FILL_X, FILL_W, BAR_Y, s_look.bg);
}

void walkOnBar(const AppState& st, uint32_t animMs, int step, int barX, int barW, int barY, uint16_t fill) {
    static constexpr int SLACK = 8;
    static uint16_t* buf = static_cast<uint16_t*>(
        mem::bigAlloc((walk::MAX_W + 2 * SLACK) * (walk::BAND_H + 1 + 2 * SLACK) * sizeof(uint16_t)));
    if (!buf) return;
    // The network task may promote() a new walker at any time; read frames under the lock.
    shared::Guard lockWalker;
    const walk::Info& wi = walk::info();
    if (!wi.ready) return;
    int fr = 0;
    if (wi.pmd) {
        uint16_t d[walk::MAX_FRAMES];
        for (int i = 0; i < wi.frames; ++i) d[i] = walk::durationMs(i);
        fr = walkanim::frameAt(animMs, d, wi.frames);
    }
    const uint16_t* spr = walk::pixels(fr);
    const uint8_t* msk = walk::mask(fr);
    const int w = wi.w, h = wi.h;
    const int bob = (!wi.pmd && (step % 2)) ? 1 : 0;   // fallback fake-walk only
    const bool mirror = !wi.pmd && ((step / 4) % 2);
    const float frac = st.durationMs ? static_cast<float>(st.progressMs) / static_cast<float>(st.durationMs) : 0.0f;
    const int cx = interp::walkX(frac, barX, barW, w);        // drained / remaining boundary
    const int x0 = cx - w / 2, y0 = barY - h - bob;           // feet on the bar's top
    const walkrect::Plan p = walkrect::plan(s_walk, {x0, barY - h - 1, w, h + 1}, SLACK);
    if (p.clearPrev) canvas::screen().fillRect(s_walk.x, s_walk.y, s_walk.w, s_walk.h, fill);
    const walkrect::Rect& r = p.push;
    const uint16_t fillBE = theme::be(fill);
    for (int i = 0; i < r.w * r.h; ++i) buf[i] = fillBE;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int sx = mirror ? (w - 1 - x) : x;
            if (!msk[y * w + sx]) continue;
            const int bx = x0 + x - r.x, by = y0 + y - r.y;
            if (bx >= 0 && bx < r.w && by >= 0 && by < r.h) buf[by * r.w + bx] = spr[y * w + sx];
        }
    canvas::blit(r.x, r.y, r.w, r.h, buf);
    s_walk = p.next;
}

void drawNow(TFT_eSPI& t, const AppState& st, uint8_t genre) {
    s_walk = {0, 0, 0, 0};
    t.fillRect(0, 0, W, H, s_look.bg);
    drawTopStrip(t, st);

    t.drawRect(ART_BOX_X, ART_BOX_Y, ART_BOX, ART_BOX, s_look.frame);   // the cover goes inside
    t.drawRect(INFO_X, INFO_Y, INFO_W, INFO_H, s_look.frame);
    const char* name = st.trackName[0] ? st.trackName : "Track title";
    const bool one = fitsRow(name, TEXT_W, BIG, true);
    drawRows(t, name, TEXT_X, TITLE_Y, one ? TITLE_ONE_Y : TITLE_Y + ROW_H / 2, TEXT_W, one ? 1 : 2, s_look.text,
             s_look.bg, one ? BIG : MID, true);
    drawArtistRow(t, st, genre);
    row(t, st.context[0] ? st.context : "Playlist", TEXT_X, FROM_Y, TEXT_W, s_look.dim, SMALL);

    const char* poke = st.pokeName[0] ? st.pokeName : "Pokemon";
    char no[16] = "";
    if (st.pokedexNum > 0) snprintf(no, sizeof no, "#%04d", st.pokedexNum);
    // The number sits right after the name; a long name goes a size down to leave it room.
    const int noW = no[0] ? textW(no, SMALL) + 6 : 0;
    const int nameMax = TIME_CLEAR_X - NAME_X - 4 - noW;
    const Face nameFace = fitsRow(poke, nameMax, MID, true) ? MID : SMALL;
    const int nameY = nameFace == MID ? NAME_Y : NAME_Y + 3;
    row(t, poke, NAME_X, nameY, nameMax, s_look.mid, nameFace, true);
    if (no[0]) {
        static glyphrun::Item items[MAX_ITEMS + 3];
        const int w = glyphrun::width(items, decode(poke, items, nameFace, true));
        row(t, no, NAME_X + (w < nameMax ? w : nameMax) + 6, NAME_Y + 3, noW, s_look.dim, SMALL);
    }
    drawProgressRegion(t, st);

    s_lastLyric[0] = '\0';
    paintLyric(t, false);      // the empty box
    s_lastLyric[0] = '\x01';   // the box is fresh: the next line is drawn
    s_lastLyric[1] = '\0';
}
}  // namespace pokeui
