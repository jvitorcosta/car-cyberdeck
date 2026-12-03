#include <unity.h>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include "../../src/util/car/fueleco.h"

void setUp() {}
void tearDown() {}

static const fueleco::Car CITY{1.497f, 0.85f, 44.0f, 30.0f};

void test_blend_for_e30() {
    TEST_ASSERT_FLOAT_WITHIN(0.02f, 12.92f, fueleco::afr(30));   // linear by mass (final review)
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 14.12f, fueleco::afr(10));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.7582f, fueleco::densityKgL(30));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 14.7f, fueleco::afr(0));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 9.0f, fueleco::afr(100));
}

void test_speed_density_and_maf() {
    TEST_ASSERT_FLOAT_WITHIN(0.2f, 12.3f, fueleco::airGs(NAN, 50, 2000, 26.85f, CITY));   // 300 K
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.34f, fueleco::airGs(12.34f, 50, 2000, 27, CITY));  // MAF wins
}

// Review focus 1: a car with neither MAF nor MAP (or no intake temperature).
void test_no_air_reading_gives_nothing() {
    TEST_ASSERT_TRUE(std::isnan(fueleco::airGs(NAN, NAN, 2000, 27, CITY)));
    TEST_ASSERT_TRUE(std::isnan(fueleco::airGs(NAN, 50, 2000, NAN, CITY)));
    fueleco::Trip t;
    for (uint32_t ms = 0; ms < 10000; ms += 250) t.step(ms, 80, NAN, false, 30);
    TEST_ASSERT_TRUE(std::isnan(t.nowKmL()));
    TEST_ASSERT_TRUE(std::isnan(t.avgKmL()));
    TEST_ASSERT_TRUE(std::isnan(t.kmLeft(50, CITY)));
}

// Km driven before the first air reading (the City has no MAF: speed density waits for the
// intake temperature) burn no counted fuel, so they must not count as distance either.
void test_distance_without_air_is_not_counted() {
    fueleco::Trip t;
    for (uint32_t ms = 0; ms <= 60000; ms += 250) t.step(ms, 80, NAN, false, 30);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, t.km());
    for (uint32_t ms = 60250; ms <= 260000; ms += 250) t.step(ms, 80, 12.3f, false, 30);
    TEST_ASSERT_FLOAT_WITHIN(0.3f, 17.7f, t.avgKmL());
}

// The commanded lambda (PID 44): a rich mixture (lambda < 1) burns more fuel for the same air. Off-scale
// readings (fuel cut's 2.0, a zero, NAN) fall back to 1.0, the stoichiometric mixture the maths assumed before.
void test_lambda_scales_the_fuel() {
    const float stoich = fueleco::litresPerHour(10.0f, 30.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, stoich, fueleco::litresPerHour(10.0f, 30.0f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, stoich / 0.9f, fueleco::litresPerHour(10.0f, 30.0f, 0.9f));
    for (float off : {0.0f, 0.4f, 1.8f, 1.999f, NAN})
        TEST_ASSERT_FLOAT_WITHIN(0.001f, stoich, fueleco::litresPerHour(10.0f, 30.0f, off));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, fueleco::lambdaOrStoich(NAN));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.85f, fueleco::lambdaOrStoich(0.85f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, fueleco::lambdaOrStoich(2.0f));
}

void test_a_rich_trip_reads_fewer_km_per_litre() {
    fueleco::Trip stoich, rich;
    for (uint32_t ms = 0; ms <= 200000; ms += 250) {
        stoich.step(ms, 80, 12.3f, false, 30);
        rich.step(ms, 80, 12.3f, false, 30, 0.9f);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.05f, stoich.avgKmL() * 0.9f, rich.avgKmL());
    TEST_ASSERT_FLOAT_WITHIN(0.05f, stoich.nowKmL() * 0.9f, rich.nowKmL());
}

// Lambda is read only every ~20 s: one reading caught mid-pull must not scale the next 20 s of cruise.
// The trip uses a running mean of the plausible readings (1.0 until the first one).
void test_lambda_mean_damps_one_odd_reading() {
    fueleco::LambdaMean m;
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, m.value());
    for (int i = 0; i < 20; ++i) m.add(1.0f);
    m.add(0.85f);                                            // one rich reading in a pull
    TEST_ASSERT_FLOAT_WITHIN(0.035f, 1.0f, m.value());       // moves it a few %, not 15 %
    TEST_ASSERT_LESS_THAN_FLOAT(1.0f, m.value());
    for (float off : {0.0f, 2.0f, NAN}) m.add(off);          // fuel cut / junk: skipped, not averaged
    TEST_ASSERT_FLOAT_WITHIN(0.035f, 1.0f, m.value());
    for (int i = 0; i < 30; ++i) m.add(0.95f);               // a car that really runs rich gets there
    TEST_ASSERT_FLOAT_WITHIN(0.005f, 0.95f, m.value());
    fueleco::LambdaMean lean;                                // lean readings never under-count fuel: lean counts as 1.0
    for (int i = 0; i < 30; ++i) lean.add(1.3f);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, lean.value());
    fueleco::LambdaMean first;
    first.add(0.9f);                                         // the first reading is taken as it is
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.9f, first.value());
}

void test_steady_cruise() {          // 12.3 g/s at 80 km/h, E30: ~17.7 km/l
    fueleco::Trip t;
    for (uint32_t ms = 0; ms <= 200000; ms += 250) t.step(ms, 80, 12.3f, false, 30);
    TEST_ASSERT_FLOAT_WITHIN(0.3f, 17.7f, t.nowKmL());
    TEST_ASSERT_FLOAT_WITHIN(0.3f, 17.7f, t.avgKmL());
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 4.44f, t.km());
    TEST_ASSERT_FLOAT_WITHIN(5.0f, 0.5f * 44 * 17.7f, t.kmLeft(50, CITY));
}

void test_fuel_cut_is_free() {
    fueleco::Trip t;
    for (uint32_t ms = 0; ms <= 60000; ms += 250) t.step(ms, 80, 12.3f, false, 30);
    const float before = t.avgKmL();
    for (uint32_t ms = 60250; ms <= 80000; ms += 250) t.step(ms, 70, 9.0f, true, 30);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 99.9f, t.nowKmL());
    TEST_ASSERT_GREATER_THAN_FLOAT(before, t.avgKmL());
}

// Review focus 3: long idle at 0 km/h.
void test_idle_counts_fuel_not_distance() {
    fueleco::Trip t;
    for (uint32_t ms = 0; ms <= 60000; ms += 250) t.step(ms, 0, 2.5f, false, 30);
    TEST_ASSERT_TRUE(std::isnan(t.nowKmL()));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, t.km());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, t.avgKmL());      // fuel burnt, no distance: 0 km/l
    TEST_ASSERT_TRUE(std::isnan(t.kmLeft(50, CITY)));
}

// Review focus 4: a long Bluetooth stall, across the millis() wrap.
void test_gap_is_capped_across_the_wrap() {
    fueleco::Trip t;
    t.step(0xFFFFF000u, 100, 15, false, 30);
    t.step(0x00002000u, 100, 15, false, 30);                 // ~12 s later, across the wrap
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f * 5 / 3600, t.km());   // counted as 5 s
}

// The air flow is read every 1-3 s: a normal gap between two readings is counted whole, not cut to 2 s.
void test_a_normal_gap_between_air_readings_is_counted_whole() {
    fueleco::Trip t;
    t.step(0, 80, 12.3f, false, 30);
    t.step(2750, 80, 12.3f, false, 30);                      // 2.75 s: the plan's gap at 4 requests a second
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 80.0f * 2.75f / 3600, t.km());
    const float perSecond = t.litres() / 2.75f;
    fueleco::Trip u;
    for (uint32_t ms = 0; ms <= 2750; ms += 250) u.step(ms, 80, 12.3f, false, 30);   // the same drive, read often
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, u.km(), t.km());       // slow and fast reading agree on distance and fuel
    TEST_ASSERT_FLOAT_WITHIN(perSecond * 0.02f, u.litres() / 2.75f, perSecond);
}

// Final review: PID 03 value 4 means "open loop: load OR decel fuel cut", and it's read only every
// ~14 s. Fuel cut needs the pedal released at speed; a fresh fuel-system reading only confirms it.
void test_fuel_cut_needs_the_pedal_released() {
    TEST_ASSERT_FALSE(fueleco::fuelCut(90, 85, 4500, 100, 4, true));   // full throttle, "4": not a cut
    TEST_ASSERT_TRUE(fueleco::fuelCut(0, 1, 1800, 60, NAN, false));     // coasting, no fuel system
    TEST_ASSERT_TRUE(fueleco::fuelCut(0, 1, 1800, 60, 4, true));        // coasting, confirmed
    TEST_ASSERT_FALSE(fueleco::fuelCut(0, 1, 1800, 60, 2, true));       // closed loop: still fuelling
    TEST_ASSERT_TRUE(fueleco::fuelCut(0, 1, 1800, 60, 2, false));       // stale reading: ignored
    TEST_ASSERT_FALSE(fueleco::fuelCut(0, 1, 900, 60, NAN, false));     // low revs: idle fuelling
    TEST_ASSERT_FALSE(fueleco::fuelCut(0, 1, 1800, 15, NAN, false));    // nearly stopped
    TEST_ASSERT_TRUE(fueleco::fuelCut(NAN, 1, 1800, 60, NAN, false));   // no pedal: the throttle decides
    TEST_ASSERT_FALSE(fueleco::fuelCut(NAN, NAN, 1800, 60, 4, true));   // neither: can't tell, no cut
}

// The trip's litres are what the fuel book burns at trip end, so they must be readable.
void test_litres_read_back_matches_km_over_kml() {
    fueleco::Trip t;
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, t.litres());
    for (uint32_t ms = 0; ms <= 200000; ms += 250) t.step(ms, 80, 12.3f, false, 30);
    TEST_ASSERT_GREATER_THAN_FLOAT(0.0f, t.litres());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, t.km() / t.avgKmL(), t.litres());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_blend_for_e30);
    RUN_TEST(test_speed_density_and_maf);
    RUN_TEST(test_no_air_reading_gives_nothing);
    RUN_TEST(test_distance_without_air_is_not_counted);
    RUN_TEST(test_lambda_scales_the_fuel);
    RUN_TEST(test_a_rich_trip_reads_fewer_km_per_litre);
    RUN_TEST(test_lambda_mean_damps_one_odd_reading);
    RUN_TEST(test_steady_cruise);
    RUN_TEST(test_fuel_cut_is_free);
    RUN_TEST(test_idle_counts_fuel_not_distance);
    RUN_TEST(test_gap_is_capped_across_the_wrap);
    RUN_TEST(test_a_normal_gap_between_air_readings_is_counted_whole);
    RUN_TEST(test_fuel_cut_needs_the_pedal_released);
    RUN_TEST(test_litres_read_back_matches_km_over_kml);
    return UNITY_END();
}
