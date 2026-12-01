#include "wheelview.h"
#include <Arduino.h>
#include <cstring>
#include "../../util/black/lyricface.h"
#include "../../util/car/cockpit.h"
#include "../../util/car/drivedash.h"
#include "../../util/car/wheel.h"

namespace ui {
namespace {
using lyricface::Face;
using namespace wheel;

TFT_eSprite* s_frame = nullptr;   // the screen as drawn (PSRAM)
int s_state = 0;                  // 0 not made yet, 1 ready, -1 no memory
cockpit::Palette s_pal;
int s_theme = -2;
drivedash::Alerts s_alerts;
uint32_t s_key[REGIONS];
bool s_batch = false;             // a whole redraw: regions are drawn, the frame pushed once at the end

// ---- text: VT323 from the karaoke view's tables, placed by baseline (as ui/cockpitview) ----
int width(Face f, const char* s) {
    int w = 0;
    for (; *s; ++s) w += lyricface::advance(f, (uint8_t)*s);
    return w;
}
enum Align : uint8_t { LEFT, RIGHT, CENTER };
int text(Face f, const char* s, int x, int base, uint16_t col, Align al = LEFT) {
    const int w = width(f, s);
    int px = al == RIGHT ? x - w : al == CENTER ? x - w / 2 : x;
    s_frame->setFreeFont(reinterpret_cast<const GFXfont*>(&lyricface::font(f)));
    for (const char* c = s; *c; ++c) {
        s_frame->drawChar(px, base, (uint8_t)*c, col, col, 1);   // bg == fg: drawn transparent
        px += lyricface::advance(f, (uint8_t)*c);
    }
    s_frame->setFreeFont(nullptr);
    return w;
}

void clear(Rect r) { s_frame->fillRect(r.x, r.y, r.w, r.h, s_pal.bg); }   // the panel's black back under r
void push(Rect r) {
    if (!s_batch) s_frame->pushSprite(r.x, r.y, r.x, r.y, r.w, r.h);
}

uint16_t zoneColour(Zone z) { return z == Zone::Alert ? s_pal.al : z == Zone::Warn ? s_pal.warn : s_pal.tx; }

// ---- the borders: a box with its four corners cut by one pixel, and the corner brackets ----
void outline(int x, int y, int w, int h, uint16_t c) {
    s_frame->drawFastHLine(x + 2, y, w - 4, c);
    s_frame->drawFastHLine(x + 2, y + h - 1, w - 4, c);
    s_frame->drawFastVLine(x, y + 2, h - 4, c);
    s_frame->drawFastVLine(x + w - 1, y + 2, h - 4, c);
    s_frame->drawPixel(x + 1, y + 1, c);
    s_frame->drawPixel(x + w - 2, y + 1, c);
    s_frame->drawPixel(x + 1, y + h - 2, c);
    s_frame->drawPixel(x + w - 2, y + h - 2, c);
}
void brackets(int x, int y, int w, int h, uint16_t c) {   // 8 px along each edge at each corner
    constexpr int L = 8;
    s_frame->drawFastHLine(x, y, L, c);
    s_frame->drawFastVLine(x, y, L, c);
    s_frame->drawFastHLine(x + w - L, y, L, c);
    s_frame->drawFastVLine(x + w - 1, y, L, c);
    s_frame->drawFastHLine(x, y + h - 1, L, c);
    s_frame->drawFastVLine(x, y + h - L, L, c);
    s_frame->drawFastHLine(x + w - L, y + h - 1, L, c);
    s_frame->drawFastVLine(x + w - 1, y + h - L, L, c);
}

// n ticks of a bar, `lit` on; from tick BAR_HOT on they are red.
void bar(int x, int y, int w, int h, int n, int lit, int hot) {
    for (int k = 0; k < n; ++k) {
        const int x0 = x + k * (w + 2) / n, x1 = x + (k + 1) * (w + 2) / n - 2;
        s_frame->fillRect(x0, y, x1 - x0, h, k >= lit ? s_pal.ghost : k >= hot ? s_pal.al : s_pal.tx);
    }
}

// ---- the parts ----
void drawLeds(const Scene& s) {
    const Rect r = region(R_LEDS);
    clear(r);
    for (int i = 0; i < LEDS; ++i) {
        uint16_t c = s_pal.ghost;
        if (s.shift) {
            if (s.blink) c = s.redline ? s_pal.al : s_pal.core;   // the whole bar, all together
        } else if (i < s.revLit) {
            c = zoneColour(ledZone(i));
        }
        s_frame->fillRoundRect(ledX(i), LED_Y, LED_W, LED_H, LED_R, c);
    }
    push(r);
}

void drawSpeed(const Scene& s) {
    const Rect r = region(R_SPEED);
    clear(r);
    outline(FRAME_X, FRAME_Y, FRAME_W, FRAME_H, s_pal.border);
    const bool pill = s.status == Status::Chk || s.status == Status::Demo;
    if (!pill) text(Face::LINE, "KM/H", MID_X, KMH_BASE, s_pal.md, CENTER);   // the pill takes the label's place
    for (int d = 0; d < SPD_CELLS; ++d) {
        const int x = SPD_X + d * (SPD_CW + SPD_GAP);
        const uint8_t on = drivedash::segments(s.speed[d]);
        for (int k = 0; k < 7; ++k) {
            const drivedash::Box b = drivedash::segment(k, x, SPD_Y, SPD_CW, SPD_CH, SPD_T);
            s_frame->fillRect(b.x, b.y, b.w, b.h, (on >> k) & 1 ? s_pal.tx : s_pal.ghost);
        }
    }
    if (pill) {
        const char* t = s.status == Status::Chk ? "CHK" : "DEMO";
        const int w = width(Face::LINE, t) + PILL_PAD;
        s_frame->fillRoundRect(MID_X - w / 2, PILL_Y, w, PILL_H, 3, s_pal.al);
        text(Face::LINE, t, MID_X, PILL_Y + 14, s_pal.bg, CENTER);
    }
    push(r);
}

void drawRpm(const Scene& s) {
    const Rect r = region(R_RPM);
    clear(r);
    const int rw = width(Face::SUNG, s.rpm) + RPM_GAP + width(Face::LINE, "RPM");
    const int rx = MID_X - rw / 2;
    const int nw = text(Face::SUNG, s.rpm, rx, RPM_BASE, zoneColour(s.rpmZone));
    text(Face::LINE, "RPM", rx + nw + RPM_GAP, RPM_BASE, s_pal.dm);
    push(r);
}

void drawBars(const Scene& s) {
    const Rect r = region(R_BARS);
    clear(r);
    const struct { int y; const char* label; const char* val; int lit; } row[2] = {
        {THR_Y, "THR", s.thr, s.thrLit}, {LOAD_Y, "LOAD", s.load, s.loadLit}};
    for (const auto& b : row) {
        text(Face::SMALL, b.label, BAR_LABEL_X, b.y + 8, s_pal.md);
        bar(BAR_X, b.y + 1, BAR_W, BAR_H, BAR_N, b.lit, BAR_HOT);
        text(Face::SMALL, b.val, BAR_VALUE_X, b.y + 8, s_pal.tx, RIGHT);
    }
    push(r);
}

void drawBox(Region reg, const Scene& s) {
    const Rect r = region(reg);
    clear(r);
    const Cell& c = s.cell[(int)reg - (int)R_COOL];
    if (c.bad) s_frame->fillRoundRect(r.x, r.y, r.w, r.h, 4, s_pal.al);
    else brackets(r.x, r.y, r.w, r.h, s_pal.border);
    text(Face::LINE, c.label, r.x + r.w / 2, r.y + 15, c.bad ? s_pal.bg : s_pal.md, CENTER);
    text(Face::SUNG, c.val, r.x + r.w / 2, r.y + r.h - 7, c.bad ? s_pal.bg : s_pal.tx, CENTER);
    push(r);
}

void drawStrip(const Scene& s) {
    const Rect r = region(R_STRIP);
    clear(r);
    if (s.banner[0]) {   // the alert covers the strip: a block of the alert colour, a hatch at each end
        s_frame->fillRoundRect(BANNER_X, BANNER_Y, W - 2 * BANNER_X, BANNER_H, 4, s_pal.al);
        text(Face::SUNG, s.banner, MID_X, BANNER_Y + 30, s_pal.bg, CENTER);
        for (int k = 0; k < 5; ++k) {
            s_frame->fillRect(BANNER_X + 8 + k * 9, BANNER_Y + 8, 5, 22, s_pal.bg);
            s_frame->fillRect(W - BANNER_X - 13 - k * 9, BANNER_Y + 8, 5, 22, s_pal.bg);
        }
    } else {
        s_frame->drawFastHLine(BANNER_X, STRIP_RULE_Y, W - 2 * BANNER_X, s_pal.border);
        s_frame->drawFastVLine(STRIP_DIV_X, STRIP_DIV_Y, STRIP_DIV_H, s_pal.ghost);
        text(Face::LINE, "TRIP km", STRIP_X0, STRIP_LABEL_BASE, s_pal.dm, CENTER);
        text(Face::SUNG, s.trip, STRIP_X0, STRIP_VALUE_BASE, s_pal.tx, CENTER);
        text(Face::LINE, "TRIP TIME", STRIP_X1, STRIP_LABEL_BASE, s_pal.dm, CENTER);
        text(Face::SUNG, s.time, STRIP_X1, STRIP_VALUE_BASE, s_pal.tx, CENTER);
    }
    push(r);
}

void drawRegion(Region r, const Scene& s) {
    switch (r) {
        case R_LEDS: drawLeds(s); break;
        case R_SPEED: drawSpeed(s); break;
        case R_RPM: drawRpm(s); break;
        case R_BARS: drawBars(s); break;
        case R_STRIP: drawStrip(s); break;
        default: drawBox(r, s); break;
    }
}
}  // namespace

bool wheelReady(TFT_eSPI& tft) {
    if (s_state == 0) {
        s_state = -1;
        s_frame = new TFT_eSprite(&tft);
        s_frame->setColorDepth(16);
        if (s_frame->createSprite(W, H)) {   // PSRAM: TFT_eSprite takes it when there is some
            s_state = 1;
        } else {   // not tried again
            delete s_frame;
            s_frame = nullptr;
        }
        Serial.printf("[screen] wheel %s\n", s_state == 1 ? "ready" : "out of memory");
    }
    return s_state == 1;
}

void drawWheel(TFT_eSPI& tft, const obdwire::Live& l, int storedCodes, bool mil, uint32_t nowMs, int theme, bool whole) {
    if (!wheelReady(tft)) return;
    if (theme != s_theme) {   // a new colour: the palette again, and all of it
        cockpit::makePalette(theme, &s_pal);
        s_theme = theme;
        whole = true;
    }
    const bool live = l.link == obdplan::Link::Live;
    s_alerts.feed(live, l.coolC, l.volts, l.rpm, nowMs, l.demo);
    static Scene sc;   // static: off the loop's stack
    scene(l, s_alerts.coolant(), s_alerts.volts(), storedCodes, mil, nowMs, &sc);
    if (whole) {
        s_batch = true;
        s_frame->fillSprite(s_pal.bg);
        for (int r = 0; r < REGIONS; ++r) {
            drawRegion((Region)r, sc);
            s_key[r] = key(sc, (Region)r);
        }
        s_batch = false;
        s_frame->pushSprite(0, 0);
        return;
    }
    for (int r = 0; r < REGIONS; ++r) {
        const uint32_t k = key(sc, (Region)r);
        if (k == s_key[r]) continue;
        s_key[r] = k;
        drawRegion((Region)r, sc);
    }
}
}  // namespace ui
