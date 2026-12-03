#include <unity.h>
#include <cmath>
#include <cstring>
#include "../../src/util/black/lyricface.h"
#include "../../src/util/car/wheel.h"

using namespace wheel;

void setUp() {}
void tearDown() {}

static int wid(lyricface::Face f, const char* s) {
    int w = 0;
    for (; *s; ++s) w += lyricface::advance(f, (uint8_t)*s);
    return w;
}

static obdwire::Live city() {
    obdwire::Live l;
    l.link = obdplan::Link::Live;
    l.rpm = 1650;
    l.kmh = 42;
    l.coolC = 89;
    l.intakeC = 34;
    l.volts = 12.6f;
    l.throttle = 19;
    l.load = 34;
    l.kml = 11.4f;
    l.tripKm = 8.4f;
    l.tripKmL = 12.3f;
    l.tripS = 1080;
    l.rangeKm = 365;
    l.fuelL = 33.8f;
    return l;
}

static Scene made(const obdwire::Live& l, bool coolBad = false, bool battBad = false, int codes = 0, bool mil = false,
                  uint32_t nowMs = 0) {
    Scene s;
    scene(l, coolBad, battBad, codes, mil, nowMs, &s);
    return s;
}

void test_the_values_read_as_text() {
    const Scene s = made(city());
    TEST_ASSERT_TRUE(s.live);
    TEST_ASSERT_EQUAL_STRING(" 42", s.speed);
    TEST_ASSERT_EQUAL_STRING("1650", s.rpm);
    TEST_ASSERT_EQUAL_STRING("COOL", s.cell[COOL].label);
    TEST_ASSERT_EQUAL_STRING("89\xB0", s.cell[COOL].val);
    TEST_ASSERT_EQUAL_STRING("34\xB0", s.cell[INTAKE].val);
    TEST_ASSERT_EQUAL_STRING("12.6V", s.cell[BATT].val);
    TEST_ASSERT_EQUAL_STRING("12.3", s.cell[KMPL].val);   // the trip's average since ignition, not the instant 11.4
    TEST_ASSERT_EQUAL_STRING("77%", s.cell[FUEL].val);    // 33.8 of 44 L
    TEST_ASSERT_EQUAL_STRING("365", s.cell[RANGE].val);
    TEST_ASSERT_EQUAL_STRING("19", s.thr);
    TEST_ASSERT_EQUAL_STRING("34", s.load);
    TEST_ASSERT_EQUAL_STRING("8.4", s.trip);
    TEST_ASSERT_EQUAL_STRING("0:18", s.time);
    TEST_ASSERT_EQUAL_STRING("", s.banner);
    TEST_ASSERT_EQUAL_INT((int)Status::None, (int)s.status);
}

void test_the_fuel_level_is_a_percent_of_the_44_litre_tank() {
    char t[8];
    fuelText(44.0f, t, sizeof t);
    TEST_ASSERT_EQUAL_STRING("100%", t);
    fuelText(22.0f, t, sizeof t);
    TEST_ASSERT_EQUAL_STRING("50%", t);
    fuelText(0.0f, t, sizeof t);
    TEST_ASSERT_EQUAL_STRING("0%", t);
    fuelText(50.0f, t, sizeof t);   // over the tank: clamped
    TEST_ASSERT_EQUAL_STRING("100%", t);
    fuelText(-1.0f, t, sizeof t);
    TEST_ASSERT_EQUAL_STRING("0%", t);
    fuelText(NAN, t, sizeof t);
    TEST_ASSERT_EQUAL_STRING("--", t);
}

void test_an_unknown_or_stale_fuel_level_is_a_dash_and_needs_the_link() {
    obdwire::Live l = city();
    l.fuelL = NAN;   // never read, or stale (gauges::live)
    TEST_ASSERT_EQUAL_STRING("--", made(l).cell[FUEL].val);
    l = city();
    l.link = obdplan::Link::Off;
    TEST_ASSERT_EQUAL_STRING("--", made(l).cell[FUEL].val);
}

void test_the_time_is_hours_and_minutes() {
    char t[8];
    clockText(0, t, sizeof t);
    TEST_ASSERT_EQUAL_STRING("0:00", t);
    clockText(1080, t, sizeof t);
    TEST_ASSERT_EQUAL_STRING("0:18", t);
    clockText(3725, t, sizeof t);
    TEST_ASSERT_EQUAL_STRING("1:02", t);
    clockText(100u * 3600u, t, sizeof t);   // capped
    TEST_ASSERT_EQUAL_STRING("99:59", t);
}

void test_the_rev_lights() {
    TEST_ASSERT_EQUAL_INT(0, revLit(NAN));
    TEST_ASSERT_EQUAL_INT(0, revLit(780));
    TEST_ASSERT_EQUAL_INT(0, revLit(1499));
    TEST_ASSERT_EQUAL_INT(1, revLit(1500));
    TEST_ASSERT_EQUAL_INT(8, revLit(3500));
    TEST_ASSERT_EQUAL_INT(LEDS, revLit(5500));
    TEST_ASSERT_EQUAL_INT(LEDS, revLit(9000));
    int last = 0;
    for (float r = 0; r <= 7000; r += 50) {   // never fewer lights at a higher rpm
        const int n = revLit(r);
        TEST_ASSERT_TRUE(n >= last);
        last = n;
    }
    TEST_ASSERT_EQUAL_INT((int)Zone::Norm, (int)ledZone(0));
    TEST_ASSERT_EQUAL_INT((int)Zone::Norm, (int)ledZone(4));
    TEST_ASSERT_EQUAL_INT((int)Zone::Warn, (int)ledZone(5));
    TEST_ASSERT_EQUAL_INT((int)Zone::Warn, (int)ledZone(9));
    TEST_ASSERT_EQUAL_INT((int)Zone::Alert, (int)ledZone(10));
    TEST_ASSERT_EQUAL_INT((int)Zone::Alert, (int)ledZone(LEDS - 1));
}

void test_the_bar_blinks_from_85_percent_of_the_redline() {
    TEST_ASSERT_FALSE(shifting(5524));
    TEST_ASSERT_TRUE(shifting(5525));
    TEST_ASSERT_FALSE(shifting(NAN));
    obdwire::Live l = city();
    l.rpm = 5800;
    Scene a = made(l, false, false, 0, false, 0), b = made(l, false, false, 0, false, 125);
    TEST_ASSERT_TRUE(a.shift && b.shift);
    TEST_ASSERT_TRUE(a.blink);
    TEST_ASSERT_FALSE(b.blink);
    TEST_ASSERT_FALSE(a.redline);   // the alert colour comes at the redline
    l.rpm = 6500;
    TEST_ASSERT_TRUE(made(l).redline);
    l.rpm = 3000;   // not shifting: the blink phase never hides a light
    a = made(l, false, false, 0, false, 125);
    TEST_ASSERT_FALSE(a.shift);
    TEST_ASSERT_TRUE(a.blink);
}

void test_the_bars_round_and_clamp() {
    TEST_ASSERT_EQUAL_INT(0, barLit(NAN));
    TEST_ASSERT_EQUAL_INT(0, barLit(0));
    TEST_ASSERT_EQUAL_INT(0, barLit(-5));
    TEST_ASSERT_EQUAL_INT(2, barLit(19));   // 2.09
    TEST_ASSERT_EQUAL_INT(6, barLit(50));   // 5.5 rounds up
    TEST_ASSERT_EQUAL_INT(BAR_N, barLit(100));
    TEST_ASSERT_EQUAL_INT(BAR_N, barLit(150));
    TEST_ASSERT_TRUE(BAR_HOT < BAR_N);      // some ticks are red-by-position
    const Scene s = made(city());
    TEST_ASSERT_EQUAL_INT(2, s.thrLit);
    TEST_ASSERT_EQUAL_INT(4, s.loadLit);    // 3.74
}

void test_an_alert_fills_its_box_and_the_banner_says_it() {
    obdwire::Live l = city();
    l.coolC = 108;
    Scene s = made(l, true, false);
    TEST_ASSERT_TRUE(s.cell[COOL].bad);
    TEST_ASSERT_FALSE(s.cell[BATT].bad);
    TEST_ASSERT_EQUAL_STRING("TEMP 108C", s.banner);
    l = city();
    l.volts = 11.6f;
    s = made(l, false, true);
    TEST_ASSERT_TRUE(s.cell[BATT].bad);
    TEST_ASSERT_EQUAL_STRING("BATT 11.6V", s.banner);
    s = made(city(), false, false);   // the alerts are the caller's (hysteresis): the raw value alone is no alert
    TEST_ASSERT_EQUAL_STRING("", s.banner);
    TEST_ASSERT_FALSE(s.cell[COOL].bad);
}

void test_without_the_link_the_banner_and_the_dashes() {
    obdwire::Live l = city();
    l.link = obdplan::Link::Off;
    Scene s = made(l, true, true);   // a latched alert does not outlive the link
    TEST_ASSERT_EQUAL_STRING("NO LINK", s.banner);
    TEST_ASSERT_FALSE(s.cell[COOL].bad);
    TEST_ASSERT_FALSE(s.cell[BATT].bad);
    TEST_ASSERT_EQUAL_STRING("---", s.speed);
    TEST_ASSERT_EQUAL_STRING("--", s.rpm);
    TEST_ASSERT_EQUAL_STRING("--", s.cell[COOL].val);
    TEST_ASSERT_EQUAL_STRING("--", s.cell[INTAKE].val);
    TEST_ASSERT_EQUAL_STRING("12.3", s.cell[KMPL].val);   // the trip's average stays, like the trip
    TEST_ASSERT_EQUAL_STRING("--", s.thr);
    TEST_ASSERT_EQUAL_INT(0, s.revLit);
    TEST_ASSERT_EQUAL_STRING("12.6V", s.cell[BATT].val);   // the adapter's own reading stays
    TEST_ASSERT_EQUAL_STRING("365", s.cell[RANGE].val);    // the book's range and the trip stay
    TEST_ASSERT_EQUAL_STRING("8.4", s.trip);
    l.link = obdplan::Link::NoEngine;
    l.volts = 12.4f;
    s = made(l);
    TEST_ASSERT_EQUAL_STRING("KEY ON 12.4V", s.banner);
    l.volts = NAN;
    s = made(l);
    TEST_ASSERT_EQUAL_STRING("KEY ON", s.banner);
}

void test_the_time_shows_a_dash_before_the_engine_ever_ran() {
    obdwire::Live l;   // a fresh boot: link off, tripS 0
    TEST_ASSERT_EQUAL_STRING("--", made(l).time);
    l.tripS = 600;   // the link dropped after ten minutes: the trip's time stays
    TEST_ASSERT_EQUAL_STRING("0:10", made(l).time);
}

// KM/L is the trip's average (km / litres since the deck powered on with the car), shown from 0.5 km on:
// idling before the first metres would read 0.0. Standing still or losing the link keeps it, like the trip.
void test_km_per_l_is_the_trip_average() {
    obdwire::Live l = city();
    l.kmh = 0;
    l.kml = NAN;                                            // standing still: no instant figure
    TEST_ASSERT_EQUAL_STRING("12.3", made(l).cell[KMPL].val);
    TEST_ASSERT_EQUAL_STRING("  0", made(l).speed);
    l.tripKm = 0.49f;
    TEST_ASSERT_EQUAL_STRING("--", made(l).cell[KMPL].val);
    l.tripKm = 0.5f;
    TEST_ASSERT_EQUAL_STRING("12.3", made(l).cell[KMPL].val);
    l.tripKm = NAN;
    TEST_ASSERT_EQUAL_STRING("--", made(l).cell[KMPL].val);
    l.tripKm = 8.4f;
    l.tripKmL = NAN;                                        // no fuel counted yet
    TEST_ASSERT_EQUAL_STRING("--", made(l).cell[KMPL].val);
    l = city();
    l.link = obdplan::Link::Off;                            // the link dropped: the trip's average stays
    TEST_ASSERT_EQUAL_STRING("12.3", made(l).cell[KMPL].val);
}

void test_the_pill_is_for_chk_and_demo() {
    obdwire::Live l = city();
    TEST_ASSERT_EQUAL_INT((int)Status::Chk, (int)made(l, false, false, 2, false).status);
    TEST_ASSERT_EQUAL_INT((int)Status::Chk, (int)made(l, false, false, -1, true).status);
    TEST_ASSERT_EQUAL_INT((int)Status::None, (int)made(l, false, false, -1, false).status);
    l.link = obdplan::Link::Off;
    TEST_ASSERT_EQUAL_INT((int)Status::None, (int)made(l, false, false, 2, true).status);   // counts only while live
    l = city();
    l.demo = true;
    TEST_ASSERT_EQUAL_INT((int)Status::Demo, (int)made(l, false, false, 2, true).status);   // demo wins
    l.link = obdplan::Link::Off;
    TEST_ASSERT_EQUAL_INT((int)Status::Demo, (int)made(l).status);
}

void test_a_key_changes_only_with_what_its_region_draws() {
    const Scene a = made(city());
    obdwire::Live l = city();
    l.coolC = 90;
    const Scene b = made(l);
    for (int r = 0; r < REGIONS; ++r) {
        const bool changed = key(a, (Region)r) != key(b, (Region)r);
        TEST_ASSERT_EQUAL_INT_MESSAGE(r == R_COOL ? 1 : 0, changed ? 1 : 0, "only the COOL box moves");
    }
    l = city();
    l.rpm = 2800;
    const Scene c = made(l);
    TEST_ASSERT_TRUE(key(a, R_RPM) != key(c, R_RPM));
    TEST_ASSERT_TRUE(key(a, R_LEDS) != key(c, R_LEDS));
    TEST_ASSERT_TRUE(key(a, R_SPEED) == key(c, R_SPEED));
    TEST_ASSERT_TRUE(key(a, R_STRIP) == key(c, R_STRIP));
    l = city();
    l.tripS = 1140;   // a minute more
    TEST_ASSERT_TRUE(key(a, R_STRIP) != key(made(l), R_STRIP));
    l = city();
    l.rpm = 5800;   // shifting: the lights' key follows the blink, the number's does not
    const Scene on = made(l, false, false, 0, false, 0), off = made(l, false, false, 0, false, 125);
    TEST_ASSERT_TRUE(key(on, R_LEDS) != key(off, R_LEDS));
    TEST_ASSERT_TRUE(key(on, R_RPM) == key(off, R_RPM));
    // a banner covers the strip: the values under it are not redrawn
    l = city();
    l.coolC = 108;
    const Scene hot = made(l, true, false);
    l.tripS = 1200;
    TEST_ASSERT_TRUE(key(hot, R_STRIP) == key(made(l, true, false), R_STRIP));
}

void test_the_regions_fit_the_screen_and_do_not_overlap() {
    for (int i = 0; i < REGIONS; ++i) {
        const Rect a = region((Region)i);
        TEST_ASSERT_TRUE(a.w > 0 && a.h > 0);
        TEST_ASSERT_TRUE(a.x >= 0 && a.y >= 0 && a.x + a.w <= W && a.y + a.h <= H);
        for (int j = i + 1; j < REGIONS; ++j) {
            const Rect b = region((Region)j);
            const bool apart = a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y;
            TEST_ASSERT_TRUE_MESSAGE(apart, "two regions overlap");
        }
    }
}

void test_what_each_region_draws_stays_inside_it() {
    const Rect leds = region(R_LEDS);
    TEST_ASSERT_TRUE(ledX(0) >= leds.x && ledX(LEDS - 1) + LED_W <= leds.x + leds.w + 1);
    TEST_ASSERT_TRUE(LED_Y >= leds.y && LED_Y + LED_H <= leds.y + leds.h);
    const Rect sp = region(R_SPEED);   // the frame is the region; the digits sit inside it with room
    TEST_ASSERT_TRUE(SPD_X > sp.x && SPD_X + SPD_CELLS * SPD_CW + (SPD_CELLS - 1) * SPD_GAP < sp.x + sp.w);
    TEST_ASSERT_TRUE(SPD_Y + SPD_CH < sp.y + sp.h);
    TEST_ASSERT_TRUE(PILL_Y + PILL_H <= SPD_Y);   // the CHK / DEMO pill is above the digits
    TEST_ASSERT_EQUAL_INT(BOX_RIGHT_X + BOX_W, W - 8);   // the 8 px margin
    TEST_ASSERT_EQUAL_INT(8, BOX_LEFT_X);
    TEST_ASSERT_TRUE(boxY(2) + BOX_H <= BANNER_Y);       // the boxes end above the strip
    TEST_ASSERT_TRUE(RPM_BASE - 21 >= region(R_RPM).y);   // the 36 px digits are 21 px tall: their top row is inside
    TEST_ASSERT_TRUE(RPM_BASE + 1 <= region(R_RPM).y + region(R_RPM).h);
    const Rect st = region(R_STRIP);
    TEST_ASSERT_TRUE(STRIP_VALUE_BASE <= st.y + st.h);
    TEST_ASSERT_TRUE(BANNER_Y + BANNER_H <= st.y + st.h);
}

void test_the_text_fits_its_slots() {
    using lyricface::Face;
    const char* const widest[BOXES] = {"130\xB0", "99\xB0", "16.0V", "99.9", "100%", "9999"};
    for (int i = 0; i < BOXES; ++i) TEST_ASSERT_TRUE_MESSAGE(wid(Face::SUNG, widest[i]) <= BOX_W - 6, widest[i]);
    const char* const labels[BOXES] = {"COOL", "INTAKE", "BATT", "KM/L", "FUEL", "RANGE"};
    for (int i = 0; i < BOXES; ++i) TEST_ASSERT_TRUE_MESSAGE(wid(Face::LINE, labels[i]) <= BOX_W - 8, labels[i]);
    // the RPM line: the number, a gap and "RPM" fit inside the speed's frame
    TEST_ASSERT_TRUE(wid(Face::SUNG, "9999") + RPM_GAP + wid(Face::LINE, "RPM") <= FRAME_W - 8);
    // the banners fit between the hatches (8 + 5 * 9 px each side, plus a gap)
    const int room = W - 2 * (BANNER_X + 8 + 5 * 9 + 6);
    TEST_ASSERT_TRUE(wid(Face::SUNG, "KEY ON 12.4V") <= room);
    TEST_ASSERT_TRUE(wid(Face::SUNG, "BATT 11.6V") <= room);
    TEST_ASSERT_TRUE(wid(Face::SUNG, "TEMP 115C") <= room);
    TEST_ASSERT_TRUE(wid(Face::SUNG, "NO LINK") <= room);
    // the strip: two values, each centred on its half
    TEST_ASSERT_TRUE(wid(Face::SUNG, "999.9") <= STRIP_DIV_X - BANNER_X - 8);
    TEST_ASSERT_TRUE(wid(Face::SUNG, "99:59") <= STRIP_DIV_X - 8);
    TEST_ASSERT_TRUE(wid(Face::LINE, "TRIP TIME") <= STRIP_DIV_X - 8);
    // THR and LOAD: the label, the bar and the number in their row
    TEST_ASSERT_TRUE(BAR_LABEL_X + wid(lyricface::Face::SMALL, "LOAD") < BAR_X);
    TEST_ASSERT_TRUE(BAR_X + BAR_W < BAR_VALUE_X - wid(lyricface::Face::SMALL, "100"));
    TEST_ASSERT_TRUE(BAR_VALUE_X <= FRAME_X + FRAME_W);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_the_values_read_as_text);
    RUN_TEST(test_the_fuel_level_is_a_percent_of_the_44_litre_tank);
    RUN_TEST(test_an_unknown_or_stale_fuel_level_is_a_dash_and_needs_the_link);
    RUN_TEST(test_the_time_is_hours_and_minutes);
    RUN_TEST(test_the_rev_lights);
    RUN_TEST(test_the_bar_blinks_from_85_percent_of_the_redline);
    RUN_TEST(test_the_bars_round_and_clamp);
    RUN_TEST(test_an_alert_fills_its_box_and_the_banner_says_it);
    RUN_TEST(test_without_the_link_the_banner_and_the_dashes);
    RUN_TEST(test_the_time_shows_a_dash_before_the_engine_ever_ran);
    RUN_TEST(test_km_per_l_is_the_trip_average);
    RUN_TEST(test_the_pill_is_for_chk_and_demo);
    RUN_TEST(test_a_key_changes_only_with_what_its_region_draws);
    RUN_TEST(test_the_regions_fit_the_screen_and_do_not_overlap);
    RUN_TEST(test_what_each_region_draws_stays_inside_it);
    RUN_TEST(test_the_text_fits_its_slots);
    return UNITY_END();
}
