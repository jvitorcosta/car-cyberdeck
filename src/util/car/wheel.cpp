#include "wheel.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include "drivedash.h"
#include "fuelbook.h"
#include "gaugehud.h"
#include "obdplan.h"

namespace wheel {

Rect region(Region r) {
    switch (r) {
        case R_LEDS: return {LED_X, LED_Y, LED_SPAN - 1, LED_H};
        case R_SPEED: return {FRAME_X, FRAME_Y, FRAME_W, FRAME_H};
        case R_RPM: return {FRAME_X, 142, FRAME_W, 27};   // under the frame's bottom edge, over the bars
        case R_BARS: return {FRAME_X, 169, FRAME_W, 26};
        case R_COOL: return {BOX_LEFT_X, (int16_t)boxY(0), BOX_W, BOX_H};
        case R_INTAKE: return {BOX_LEFT_X, (int16_t)boxY(1), BOX_W, BOX_H};
        case R_BATT: return {BOX_LEFT_X, (int16_t)boxY(2), BOX_W, BOX_H};
        case R_KMPL: return {BOX_RIGHT_X, (int16_t)boxY(0), BOX_W, BOX_H};
        case R_FUEL: return {BOX_RIGHT_X, (int16_t)boxY(1), BOX_W, BOX_H};
        case R_RANGE: return {BOX_RIGHT_X, (int16_t)boxY(2), BOX_W, BOX_H};
        case R_STRIP: return {BANNER_X, BANNER_Y, W - 2 * BANNER_X, 40};   // the rule, the two values, or the banner
        default: return {0, 0, 0, 0};
    }
}

int revLit(float rpm) {
    if (!(rpm >= LED_FIRST_RPM)) return 0;   // NAN too
    const float step = (LED_FULL_RPM - LED_FIRST_RPM) / (float)(LEDS - 1);
    const int n = (int)std::floor((rpm - LED_FIRST_RPM) / step) + 1;
    return n > LEDS ? LEDS : n;
}

Zone ledZone(int i) { return i < LEDS / 3 ? Zone::Norm : i < 2 * LEDS / 3 ? Zone::Warn : Zone::Alert; }

bool shifting(float rpm) { return obdplan::rpmWarn(rpm, gaugehud::REDLINE); }

bool blinkOn(uint32_t nowMs) { return (nowMs / 125) % 2 == 0; }

int barLit(float pct) {
    if (!std::isfinite(pct)) return 0;
    const float f = pct < 0.0f ? 0.0f : pct > 100.0f ? 100.0f : pct;
    return (int)std::lround(f / 100.0f * (float)BAR_N);
}

void fuelText(float litres, char* out, size_t n) {
    if (!out || n == 0) return;
    if (!std::isfinite(litres)) {
        snprintf(out, n, "--");
        return;
    }
    const float pct = litres / fuelbook::TANK_L * 100.0f;
    snprintf(out, n, "%ld%%", std::lround(pct < 0.0f ? 0.0f : pct > 100.0f ? 100.0f : pct));
}

void clockText(uint32_t seconds, char* out, size_t n) {
    if (!out || n == 0) return;
    const uint32_t minutes = seconds / 60 > 99 * 60 + 59 ? 99 * 60 + 59 : seconds / 60;
    snprintf(out, n, "%lu:%02lu", (unsigned long)(minutes / 60), (unsigned long)(minutes % 60));
}

namespace {
// v with `decimals`, then a suffix; "--" when v is unknown (gaugehud::text), no suffix then.
void value(float v, int decimals, const char* suffix, char* out, size_t n) {
    gaugehud::text(v, decimals, out, n);
    if (!std::isfinite(v) || !n || (out[0] == '-' && out[1] == '-')) return;
    const size_t len = strlen(out), add = strlen(suffix);
    if (len + add < n) memcpy(out + len, suffix, add + 1);
}

void fill(Cell* c, const char* label, float v, int decimals, const char* suffix, bool bad) {
    snprintf(c->label, sizeof c->label, "%s", label);
    value(v, decimals, suffix, c->val, sizeof c->val);
    c->bad = bad;
}
}  // namespace

void scene(const obdwire::Live& l, bool coolBad, bool battBad, int storedCodes, bool mil, uint32_t nowMs, Scene* out) {
    if (!out) return;
    Scene s;
    const bool live = l.link == obdplan::Link::Live;
    s.live = live;
    const float nan = NAN;
    const float rpm = live ? l.rpm : nan, kmh = live ? l.kmh : nan;
    if (std::isfinite(kmh)) gaugehud::speedCells(kmh, s.speed);   // else "---"
    if (std::isfinite(rpm)) snprintf(s.rpm, sizeof s.rpm, "%ld", std::lround(rpm < 0.0f ? 0.0f : rpm > 9999.0f ? 9999.0f : rpm));
    s.rpmZone = rpm >= 6500.0f ? Zone::Alert : rpm >= 5000.0f ? Zone::Warn : Zone::Norm;
    s.revLit = (uint8_t)revLit(rpm);
    s.shift = shifting(rpm);
    s.blink = !s.shift || blinkOn(nowMs);
    s.redline = rpm >= gaugehud::REDLINE;
    // Left column COOL, INTAKE, BATT; right column KM/L, FUEL, RANGE. The battery is the adapter's own reading: shown
    // with or without the link; the range comes from the fuel book, so it stays too.
    fill(&s.cell[COOL], "COOL", live ? l.coolC : nan, 0, "\xB0", live && coolBad);
    fill(&s.cell[INTAKE], "INTAKE", live ? l.intakeC : nan, 0, "\xB0", false);
    fill(&s.cell[BATT], "BATT", l.volts, 1, "V", live && battBad);
    fill(&s.cell[KMPL], "KM/L", obdwire::shownTripKmL(l), 1, "", false);   // the trip's average since ignition
    fill(&s.cell[FUEL], "FUEL", nan, 0, "", false);
    if (live) fuelText(l.fuelL, s.cell[FUEL].val, sizeof s.cell[FUEL].val);
    fill(&s.cell[RANGE], "RANGE", nan, 0, "", false);
    if (std::isfinite(l.rangeKm) && l.rangeKm >= 0.0f)
        snprintf(s.cell[RANGE].val, sizeof s.cell[RANGE].val, "%ld", std::lround(std::fmin(9999.0f, l.rangeKm)));
    const float thr = live ? l.throttle : nan, load = live ? l.load : nan;
    gaugehud::text(thr, 0, s.thr, sizeof s.thr);
    gaugehud::text(load, 0, s.load, sizeof s.load);
    s.thrLit = (uint8_t)barLit(thr);
    s.loadLit = (uint8_t)barLit(load);
    gaugehud::text(std::isfinite(l.tripKm) ? std::fmin(l.tripKm, 999.9f) : l.tripKm, 1, s.trip, sizeof s.trip);
    if (live || l.tripS > 0) clockText(l.tripS, s.time, sizeof s.time);   // "--" before the engine ever ran
    if (l.link == obdplan::Link::NoEngine) {
        if (std::isfinite(l.volts)) snprintf(s.banner, sizeof s.banner, "KEY ON %.1fV", (double)l.volts);
        else snprintf(s.banner, sizeof s.banner, "KEY ON");
    } else if (!live) {
        snprintf(s.banner, sizeof s.banner, "NO LINK");
    } else {
        drivedash::warning(live && coolBad, live && battBad, l.coolC, l.volts, s.banner, sizeof s.banner);   // "" without one
    }
    if (l.demo) s.status = Status::Demo;
    else if (live && (mil || storedCodes > 0)) s.status = Status::Chk;
    *out = s;
}

namespace {
struct Hash {
    uint32_t h = 2166136261u;
    void bytes(const void* p, size_t n) {
        const uint8_t* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 16777619u;
    }
    void str(const char* s) { bytes(s, strlen(s) + 1); }
    void num(uint32_t v) { bytes(&v, sizeof v); }
};
}  // namespace

uint32_t key(const Scene& s, Region r) {
    Hash h;
    switch (r) {
        case R_LEDS:
            h.num(s.revLit);
            h.num(s.shift ? (s.blink ? 2u : 1u) : 0u);
            h.num(s.redline);
            break;
        case R_SPEED:
            h.str(s.speed);
            h.num((uint32_t)s.status);
            break;
        case R_RPM: h.str(s.rpm); h.num((uint32_t)s.rpmZone); break;
        case R_BARS:
            h.str(s.thr);
            h.str(s.load);
            h.num(s.thrLit);
            h.num(s.loadLit);
            break;
        case R_STRIP:
            h.str(s.banner);
            if (!s.banner[0]) { h.str(s.trip); h.str(s.time); }   // the banner covers both values
            break;
        default: {
            const int i = (int)r - (int)R_COOL;
            if (i < 0 || i >= BOXES) break;
            const Cell& c = s.cell[i];
            h.str(c.val);
            h.num(c.bad);
            break;
        }
    }
    return h.h;
}
}  // namespace wheel
