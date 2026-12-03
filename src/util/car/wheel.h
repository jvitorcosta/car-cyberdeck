#pragma once
#include <cstddef>
#include <cstdint>
#include "cockpit.h"
#include "obdwire.h"
// The Wheel gauge screen (the sixth GAUGES screen): a race-wheel layout, the speed in a framed box in the middle
// with 15 rev lights above it. Left column COOL, INTAKE, BATT; right column KM/L (the trip's average since power-on, from 0.5 km), FUEL (percent of
// the 44 L tank) and RANGE; under the speed the RPM, then THR and LOAD as 11-tick bars; a strip with TRIP km and
// TRIP TIME at the bottom. The boxes have corner-bracket borders. An alert fills its box and, for a hot engine, a
// low battery, NO LINK or KEY ON, a banner covers the bottom strip. CHK and DEMO are a small pill in the speed's
// frame. There is no gear: the City's CVT gives none that the deck reads.
// Same VT323 faces and the same palette as Cockpit (cockpit::makePalette). Chosen from the 2026-12-01 mock round
// (variant A of "race wheel"); the pure layout, text and regions live here, black/ui/wheelview draws it. PURE, host-tested.
// Spec: docs/superpowers/specs/2026-12-01-wheel-screen-design.md
namespace wheel {
using cockpit::Palette;
using cockpit::Status;
using cockpit::Zone;

constexpr int W = 320, H = 240;

// ---- geometry (screen pixels) ----
constexpr int LEDS = 15, LED_X = 8, LED_Y = 8, LED_W = 17, LED_H = 13, LED_R = 5, LED_SPAN = 305;
inline int ledX(int i) { return LED_X + i * LED_SPAN / LEDS; }
constexpr int BOX_W = 76, BOX_H = 52, BOX_LEFT_X = 8, BOX_RIGHT_X = 236;
inline int boxY(int row) { return 28 + row * 56; }   // 28, 84, 140
constexpr int FRAME_X = 88, FRAME_Y = 24, FRAME_W = 144, FRAME_H = 118;   // the speed's frame
constexpr int SPD_X = 93, SPD_Y = 48, SPD_CW = 42, SPD_CH = 88, SPD_T = 10, SPD_GAP = 4, SPD_CELLS = 3;
constexpr int MID_X = 160, KMH_BASE = 41, PILL_Y = 27, PILL_H = 18, PILL_PAD = 14;
constexpr int RPM_BASE = 163, RPM_GAP = 4;
constexpr int BAR_N = 11, BAR_X = 121, BAR_W = 77, BAR_H = 7, BAR_LABEL_X = 92, BAR_VALUE_X = 228;
constexpr int THR_Y = 171, LOAD_Y = 183;   // a bar row's top; its text baseline is +8, its bar +1
constexpr int STRIP_RULE_Y = 197, STRIP_LABEL_BASE = 209, STRIP_VALUE_BASE = 235;
constexpr int STRIP_X0 = 84, STRIP_X1 = 236, STRIP_DIV_X = 160, STRIP_DIV_Y = 204, STRIP_DIV_H = 28;
constexpr int BANNER_Y = 196, BANNER_H = 38, BANNER_X = 8;

// The six boxes: left column top to bottom, then right column.
enum Box : uint8_t { COOL, INTAKE, BATT, KMPL, FUEL, RANGE, BOXES };

struct Rect { int16_t x, y, w, h; };
// What the view repaints on its own: a region whose key() did not change is left alone.
enum Region : uint8_t {
    R_LEDS, R_SPEED, R_RPM, R_BARS, R_COOL, R_INTAKE, R_BATT, R_KMPL, R_FUEL, R_RANGE, R_STRIP, REGIONS
};
Rect region(Region r);

// ---- the rev lights ----
// The first light comes on at LED_FIRST_RPM, all of them at LED_FULL_RPM. From the shift point (obdplan::rpmWarn
// against the redline, 85 %) the whole bar blinks; from the redline it blinks in the alert colour.
constexpr float LED_FIRST_RPM = 1500.0f, LED_FULL_RPM = 5500.0f;
int revLit(float rpm);                // 0..LEDS; 0 for NAN or under LED_FIRST_RPM
Zone ledZone(int i);                  // the colour of light i while lit: thirds, normal / warn / alert
bool shifting(float rpm);             // blinking: the shift point or more
bool blinkOn(uint32_t nowMs);         // the lit half of the blink (the Drive screen's SHIFT tag blinks the same way)

// ---- the values ----
struct Cell {
    char label[8] = "";
    char val[8] = "--";    // the value with its unit ("89\xB0", "12.6V", "77%", "11.4"); "--" when unknown
    bool bad = false;      // the alert: label and value black on the alert colour
};
struct Scene {
    bool live = false;
    char speed[4] = "---";   // three cells, right-aligned (spaces); "---" without a value
    char rpm[6] = "--";
    Zone rpmZone = Zone::Norm;
    uint8_t revLit = 0;      // rev lights on, 0..LEDS
    bool shift = false;      // the whole bar blinks
    bool blink = true;       // the lit half of the blink now (always true when not shifting)
    bool redline = false;    // the blink is in the alert colour
    Cell cell[BOXES];
    uint8_t thrLit = 0, loadLit = 0;   // ticks on, 0..BAR_N
    char thr[5] = "--", load[5] = "--";   // the number only, "19"
    char trip[8] = "--", time[8] = "--";
    char banner[16] = "";    // the bottom strip's alert ("TEMP 115C", "BATT 11.6V", "NO LINK", "KEY ON 12.4V"); "" for none
    Status status = Status::None;   // the pill in the speed's frame: only Chk and Demo (NoLink and KeyOn are the banner)
};
// The red states come from the caller's drivedash::Alerts. storedCodes: obdlink's count (-1 unknown), mil: the
// check-engine lamp; both count only while the link is live. nowMs: for the blink.
void scene(const obdwire::Live& l, bool coolBad, bool battBad, int storedCodes, bool mil, uint32_t nowMs, Scene* out);

// The first tick of a bar's danger part (the last 15 %).
constexpr int BAR_HOT = 10;
int barLit(float pct);                // a 0..100 % bar's ticks on (rounded, clamped; 0 for NAN)
// The fuel level as a percent of the 44 L tank ("77%"); "--" for NAN, clamped to 0..100.
void fuelText(float litres, char* out, size_t n);
// Seconds as h:mm ("0:18", "12:05"); "99:59" at most.
void clockText(uint32_t seconds, char* out, size_t n);
// A hash of what region r draws; equal keys mean the same pixels.
uint32_t key(const Scene& s, Region r);
}  // namespace wheel
