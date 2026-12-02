#pragma once
#include <TFT_eSPI.h>
#include "../../util/car/obdwire.h"
// The GAUGES Wheel screen (race-wheel layout, variant A of the 2026-12-01 mock round), drawn from util/car/wheel's
// scene in the deck's colours: 15 rev lights, the speed in a framed box, the RPM, THR and LOAD bars, six corner-bracket
// boxes (COOL, INTAKE, BATT, KM/L, FUEL, RANGE) and a TRIP km / TRIP TIME strip that a banner covers on an alert.
// No film art, so it works on any build. A 320 x 240 frame sprite in PSRAM; only the regions whose key changed are
// pushed. UI loop only.
// Spec: docs/superpowers/specs/2026-12-01-wheel-screen-design.md
namespace ui {
bool wheelReady(TFT_eSPI& tft);   // the PSRAM frame is there (made once): else the caller draws another screen
// theme: the yellow deck's INSIDE light swatch (karaoke::themeLight()). storedCodes / mil: gauges::lamp().
// whole: a new screen, redrawn all over.
void drawWheel(TFT_eSPI& tft, const obdwire::Live& l, int storedCodes, bool mil, uint32_t nowMs, int theme, bool whole);
}
