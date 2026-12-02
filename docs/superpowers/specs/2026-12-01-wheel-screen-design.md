# The Wheel gauge screen (race-wheel layout) on the black deck

Date: 2026-12-01. Status: implemented; car check owed.

A sixth GAUGES screen, **Wheel**, next to Suki, Drive, Trip, Ride and Cockpit. João picked variant A of a
design-only mock round (the mocks are archived outside the repo). Picked like the others, while parked:
`GAUGES SCREEN wheel` (or `6`), WHEEL on the phone page, `GET /gauges?screen=wheel`.

No gear is shown (the City is a CVT and the estimate is not a reading), and no team, manufacturer or F1 art.

## Layout (320 x 240, 8 px margin)

- **Rev lights**: 15 rounded lights at y 8. The first lights at 1500 rpm, all by 5500; thirds in the normal,
  warn and alert colours. From 5525 rpm (`obdplan::rpmWarn`) the whole bar blinks together (125 ms phase, as the
  HUD's shift light); from 6500 it is the alert colour.
- **Left column** COOL, INTAKE, BATT; **right column** KM/L (instant, `--` standing still), FUEL, RANGE. Each a
  76 x 52 box with corner brackets; an alert (coolant over 105 C, battery under 12.0 V) fills its box with the
  alert colour. The alert hysteresis is `drivedash::Alerts`, as on Cockpit.
- **Centre**: the speed in three 7-segment cells inside a cut-corner frame; the CHK / DEMO pill takes the KM/H
  label's place; RPM (VT323 36 px) under it; THR and LOAD as 11-tick bars.
- **Bottom strip**: TRIP km and TRIP TIME (h:mm, the seconds the link was live). An alert banner (`NO LINK`,
  `KEY ON 12.4V`, `TEMP 108C`, `BATT 11.6V`) covers the strip.

## The one new reading

FUEL is `fuel22` litres (Honda Mode 22, DID 7029) as a percent of the 44 L tank. It was only used for the range;
it is now `obdwire::Live::fuelL` (NAN until read and when older than 300 s). It is **not** in the JSON wire
format (the other decks do not show it). No new request, `obd::allowed()` unchanged. The reading is unverified
on the City: compare with the car's own fuel gauge.

## Code

`util/car/wheel` (scene, text, keys, geometry; host-tested in `test/test_wheel`), `ui/wheelview` (drawing, a
PSRAM frame sprite, a region pushed when its key changed), `drivedash::Screen::Wheel`, dispatch in `main.cpp`.

## Car check for João

1. Park, pick WHEEL; the screen draws, the six boxes and the strip are readable.
2. FUEL % against the car's fuel gauge (and after a refill).
3. Rev lights: first light near 1500 rpm, blink above 5500 (the blink may look uneven: the HUD redraws at ~10 fps).
4. Unplug the adapter: `NO LINK` banner, dashes. Key on, engine off: `KEY ON`.
5. Colour follows the yellow deck's light/night choice.
