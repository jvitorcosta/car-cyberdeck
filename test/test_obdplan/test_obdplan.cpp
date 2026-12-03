#include <unity.h>
#include <cstdint>
#include <initializer_list>
#include "../../src/util/car/obdplan.h"

using obd::Pid;
using obd::Reply;
using obdplan::Link;

void setUp() {}
void tearDown() {}

static bool isFast(Pid p) {
    return p == Pid::Rpm || p == Pid::Speed || p == Pid::PedalD || p == Pid::PedalE || p == Pid::Throttle ||
           p == Pid::Maf || p == Pid::Map;
}
// Unread bits: every PID supported except those cleared.
static void allBut(uint32_t bits[4], std::initializer_list<uint8_t> off) {
    for (int i = 0; i < 4; ++i) bits[i] = 0xFFFFFFFFu;
    for (uint8_t pid : off) bits[(pid - 1) / 32] &= ~(1u << (31 - (pid - 1) % 32));
}

void test_fast_pair_every_cycle_slow_ones_in_turn() {
    obdplan::Plan plan;
    uint32_t t = 1000;
    int slow = 0, fast = 0, coolant = 0, load = 0;
    bool seen[(int)Pid::COUNT] = {};
    for (int i = 0; i < 600; ++i, t += 100) {            // 60 s of 100 ms requests (10 slow values)
        const Pid p = plan.next(t);
        seen[(int)p] = true;
        if (p == Pid::Coolant) ++coolant;
        else if (p == Pid::Load) ++load;
        else (isFast(p) ? fast : slow)++;
        plan.done(p, Reply::Ok, t);
    }
    TEST_ASSERT_INT_WITHIN(2, 30, slow);                 // one slow request per SLOW_MS
    TEST_ASSERT_INT_WITHIN(1, 10, coolant);              // and the coolant on its own turn, every COOLANT_MS
    TEST_ASSERT_INT_WITHIN(1, 20, load);                 // and the load, every LOAD_MS
    TEST_ASSERT_EQUAL_INT(600 - slow - coolant - load, fast);
    for (int i = 0; i < (int)Pid::COUNT; ++i)              // all of them, in turn; the fallbacks
        if ((Pid)i != Pid::PedalE && (Pid)i != Pid::Map && (Pid)i != Pid::CoolantX && (Pid)i != Pid::IntakeX)  // fallbacks
            TEST_ASSERT_TRUE(seen[i]);
}

// The coolant is the slow reading that can matter in a hurry: it must not wait a slow round.
void test_the_coolant_is_asked_often_and_never_goes_stale_between_reads() {
    for (uint32_t gapMs : {80u, 170u, 250u}) {           // 12, 6 and 4 requests a second
        obdplan::Plan plan;
        uint32_t last = 0, worst = 0;
        bool any = false;
        for (uint32_t t = 0; t < 120000; t += gapMs) {
            const Pid p = plan.next(t);
            if (p == Pid::Coolant) {
                if (any && t - last > worst) worst = t - last;
                last = t;
                any = true;
            }
            plan.done(p, Reply::Ok, t);
        }
        TEST_ASSERT_TRUE(any);
        TEST_ASSERT_LESS_OR_EQUAL_UINT32(obdplan::COOLANT_MS + gapMs, worst);   // one round of requests at most late
        TEST_ASSERT_LESS_THAN_UINT32(obdplan::STALE_COOLANT_MS / 3, worst);      // two lost reads still leave it fresh
    }
}

// Before the scan, a car without PID 05 answers NO DATA: the extended coolant (67) must follow at once.
void test_coolant_falls_back_to_the_extended_one_at_once() {
    obdplan::Plan plan;
    const Pid first = plan.next(1000);
    TEST_ASSERT_EQUAL_INT((int)Pid::Coolant, (int)first);
    plan.done(first, Reply::NoData, 1000);
    TEST_ASSERT_EQUAL_INT((int)Pid::CoolantX, (int)plan.next(1100));   // not 6 s later
}

// The load moves with the pedal and is on the Cockpit screen: it must be read often and not go stale between reads.
void test_the_load_is_asked_every_few_seconds_and_never_goes_stale_between_reads() {
    for (uint32_t gapMs : {80u, 170u, 250u, 300u}) {
        obdplan::Plan plan;
        uint32_t last = 0, worst = 0;
        bool any = false;
        for (uint32_t t = 0; t < 120000; t += gapMs) {
            const Pid p = plan.next(t);
            if (p == Pid::Load) {
                if (any && t - last > worst) worst = t - last;
                last = t;
                any = true;
            }
            plan.done(p, Reply::Ok, t);
        }
        TEST_ASSERT_TRUE(any);
        TEST_ASSERT_LESS_OR_EQUAL_UINT32(obdplan::LOAD_MS + 2 * gapMs, worst);   // a couple of requests late at most
        TEST_ASSERT_LESS_THAN_UINT32(obdplan::STALE_LOAD_MS / 2, worst);          // one lost read still leaves it fresh
    }
}

// A car that lacks PID 04 is never asked for the load.
void test_an_unsupported_load_is_never_asked() {
    uint32_t bits[4];
    allBut(bits, {0x04});
    obdplan::Plan plan;
    plan.setSupported(bits);
    for (uint32_t t = 0; t < 40000; t += 100) {
        const Pid p = plan.next(t);
        TEST_ASSERT_FALSE(p == Pid::Load);
        plan.done(p, Reply::Ok, t);
    }
}

// The trip's fuel counts the time between two air readings: they must stay close.
void test_the_air_is_asked_twice_a_round_and_never_far_apart() {
    for (uint32_t gapMs : {120u, 170u, 250u, 300u}) {
        obdplan::Plan plan;
        uint32_t last = 0, worst = 0;
        int n = 0;
        uint32_t batteryAt = 0;
        for (uint32_t t = 0; t < 300000; t += gapMs) {
            Pid p = t - batteryAt >= 4000 ? Pid::Battery : plan.next(t);   // obdlink's own battery turn
            if (p == Pid::Battery) batteryAt = t;
            if (p == Pid::Maf) {
                if (n && t - last > worst) worst = t - last;
                last = t;
                ++n;
            }
            plan.done(p, Reply::Ok, t);
        }
        TEST_ASSERT_TRUE(n > 50);
        TEST_ASSERT_LESS_THAN_UINT32(4500, worst);   // fueleco::Trip counts a gap up to 5 s whole: stay under it, with the coolant and load turns in the way
    }
}

void test_rpm_and_speed_at_least_three_a_second() {
    obdplan::Plan plan;
    int rpm = 0, speed = 0;
    for (uint32_t t = 1000; t < 11000; t += 80) {          // 10 s at 80 ms a request
        const Pid p = plan.next(t);
        rpm += p == Pid::Rpm;
        speed += p == Pid::Speed;
        plan.done(p, Reply::Ok, t);
    }
    TEST_ASSERT_GREATER_OR_EQUAL(30, rpm);
    TEST_ASSERT_GREATER_OR_EQUAL(30, speed);
}

void test_pedal_falls_back_to_e_then_nothing() {
    uint32_t bits[4];
    allBut(bits, {0x49});
    obdplan::Plan plan;
    plan.setSupported(bits);
    bool d = false, e = false;
    for (uint32_t t = 0; t < 5000; t += 80) {
        const Pid p = plan.next(t);
        d |= p == Pid::PedalD;
        e |= p == Pid::PedalE;
        plan.done(p, Reply::Ok, t);
    }
    TEST_ASSERT_FALSE(d);
    TEST_ASSERT_TRUE(e);
    allBut(bits, {0x49, 0x4A});
    obdplan::Plan none;
    none.setSupported(bits);
    for (uint32_t t = 0; t < 5000; t += 80) {
        const Pid p = none.next(t);
        TEST_ASSERT_FALSE(p == Pid::PedalD || p == Pid::PedalE);
        none.done(p, Reply::Ok, t);
    }
}

void test_maf_preferred_map_otherwise() {
    uint32_t bits[4];
    allBut(bits, {});
    obdplan::Plan maf;
    maf.setSupported(bits);
    bool sawMaf = false;
    for (uint32_t t = 0; t < 5000; t += 80) {
        const Pid p = maf.next(t);
        sawMaf |= p == Pid::Maf;
        TEST_ASSERT_FALSE(p == Pid::Map);
        maf.done(p, Reply::Ok, t);
    }
    TEST_ASSERT_TRUE(sawMaf);
    allBut(bits, {0x10});
    obdplan::Plan map;
    map.setSupported(bits);
    bool sawMap = false;
    for (uint32_t t = 0; t < 5000; t += 80) {
        const Pid p = map.next(t);
        sawMap |= p == Pid::Map;
        TEST_ASSERT_FALSE(p == Pid::Maf);
        map.done(p, Reply::Ok, t);
    }
    TEST_ASSERT_TRUE(sawMap);
}

void test_unsupported_slow_pid_is_never_asked() {
    uint32_t bits[4];
    allBut(bits, {0x52, 0x2F});                           // no ethanol, no fuel level
    obdplan::Plan plan;
    plan.setSupported(bits);
    bool battery = false;
    for (uint32_t t = 0; t < 40000; t += 80) {
        const Pid p = plan.next(t);
        TEST_ASSERT_FALSE(p == Pid::Ethanol || p == Pid::Fuel);
        battery |= p == Pid::Battery;                     // ATRV is the adapter's: always asked
        plan.done(p, Reply::Ok, t);
    }
    TEST_ASSERT_TRUE(battery);
}

void test_crank_watch_is_mostly_battery() {
    obdplan::Plan plan;
    plan.crankWatch(true);
    TEST_ASSERT_EQUAL_INT((int)Pid::Rpm, (int)plan.next(0));   // first: is the engine running?
    int bat = 0, rpm = 1;
    for (uint32_t t = 100; t < 2000; t += 100) {
        const Pid p = plan.next(t);
        bat += p == Pid::Battery;
        rpm += p == Pid::Rpm;
        TEST_ASSERT_TRUE(p == Pid::Battery || p == Pid::Rpm);
    }
    TEST_ASSERT_EQUAL_INT(18, bat);
    TEST_ASSERT_EQUAL_INT(2, rpm);
    plan.crankWatch(false);
    bool other = false;
    for (uint32_t t = 2000; t < 4000; t += 100) {
        const Pid p = plan.next(t);
        other |= p != Pid::Battery && p != Pid::Rpm;
        plan.done(p, Reply::Ok, t);
    }
    TEST_ASSERT_TRUE(other);
}

// Final review: when the engine starts, the battery's last reading is the crank's; it must be read
// again at once, not ~14 s later in the slow round (a false "not charging" warning till then).
void test_battery_right_after_the_engine_starts() {
    obdplan::Plan plan;
    plan.crankWatch(true);
    for (uint32_t t = 0; t < 1000; t += 100) plan.done(plan.next(t), Reply::Ok, t);
    plan.crankWatch(false);
    TEST_ASSERT_EQUAL_INT((int)Pid::Battery, (int)plan.next(1000));
    plan.crankWatch(false);                                    // called every loop: no repeat
    TEST_ASSERT_FALSE(plan.next(1100) == Pid::Battery && plan.next(1200) == Pid::Battery);
}

// The car test: no 05/0F on the City, only 67/68: the slow round asks those instead.
void test_extended_coolant_and_intake_when_the_standard_ones_are_missing() {
    uint32_t bits[4];
    allBut(bits, {0x05, 0x0F});
    obdplan::Plan plan;
    plan.setSupported(bits);
    bool cx = false, ix = false;
    for (uint32_t t = 0; t < 40000; t += 80) {
        const Pid p = plan.next(t);
        TEST_ASSERT_FALSE(p == Pid::Coolant || p == Pid::Intake);
        cx |= p == Pid::CoolantX;
        ix |= p == Pid::IntakeX;
        plan.done(p, Reply::Ok, t);
    }
    TEST_ASSERT_TRUE(cx);
    TEST_ASSERT_TRUE(ix);
    obdplan::Plan std;                                       // both kinds: the standard ones only
    for (uint32_t t = 0; t < 40000; t += 80) {
        const Pid p = std.next(t);
        TEST_ASSERT_FALSE(p == Pid::CoolantX || p == Pid::IntakeX);
        std.done(p, Reply::Ok, t);
    }
}

void test_stale_and_warnings() {
    TEST_ASSERT_EQUAL_UINT32(3000, obdplan::staleAfterMs(Pid::Rpm));
    TEST_ASSERT_EQUAL_UINT32(3000, obdplan::staleAfterMs(Pid::PedalE));
    TEST_ASSERT_EQUAL_UINT32(20000, obdplan::staleAfterMs(Pid::Coolant));
    TEST_ASSERT_EQUAL_UINT32(20000, obdplan::staleAfterMs(Pid::CoolantX));
    TEST_ASSERT_EQUAL_UINT32(45000, obdplan::staleAfterMs(Pid::Battery));
    TEST_ASSERT_EQUAL_UINT32(9000, obdplan::staleAfterMs(Pid::Load));
    TEST_ASSERT_FALSE(obdplan::batteryWarn(12.4f, true));   // Honda smart charging idles here
    TEST_ASSERT_TRUE(obdplan::batteryWarn(11.9f, true));
    TEST_ASSERT_FALSE(obdplan::batteryWarn(12.9f, false));
    TEST_ASSERT_TRUE(obdplan::batteryWarn(12.1f, false));
    TEST_ASSERT_FALSE(obdplan::batteryWarn(14.1f, true));
    TEST_ASSERT_TRUE(obdplan::coolantWarn(106));
    TEST_ASSERT_FALSE(obdplan::coolantWarn(105));
    TEST_ASSERT_TRUE(obdplan::rpmWarn(5525, 6500));
    TEST_ASSERT_FALSE(obdplan::rpmWarn(5500, 6500));
}

void test_unsupported_pid_backs_off_then_is_asked_again() {
    obdplan::Plan plan;
    uint32_t t = 0xFFFFF000u;                             // the back-off crosses the millis() wrap
    bool marked = false;
    uint32_t noDataAt = 0;
    for (int i = 0; i < 600; ++i, t += 100) {            // 60 s of 100 ms requests
        const Pid p = plan.next(t);
        if (p == Pid::Speed) {
            if (!marked) {                               // the car says NO DATA once
                marked = true;
                noDataAt = t;
                plan.done(p, Reply::NoData, t);
                continue;
            }
            // asked again only once RETRY_MS has passed, at the next fast turn after it
            TEST_ASSERT_UINT32_WITHIN(500, obdplan::RETRY_MS + 400, t - noDataAt);
            return;
        }
        plan.done(p, Reply::Ok, t);
    }
    TEST_FAIL_MESSAGE("speed was never asked again");
}

void test_every_pid_unsupported_still_gives_a_request() {
    obdplan::Plan plan;
    uint32_t t = 0;
    for (int i = 0; i < 100; ++i, t += 50) {
        const Pid p = plan.next(t);
        TEST_ASSERT_TRUE((int)p < (int)Pid::COUNT);
        plan.done(p, p == Pid::Battery ? Reply::Ok : Reply::NoData, t);
    }
}

void test_health_states() {
    obdplan::Health h;
    TEST_ASSERT_EQUAL_INT((int)Link::Connecting, (int)h.state());
    TEST_ASSERT_EQUAL_INT((int)Link::Live, (int)h.reply(Pid::Rpm, Reply::Ok));
    TEST_ASSERT_EQUAL_INT((int)Link::Live, (int)h.reply(Pid::Load, Reply::NoData));   // just unsupported
    TEST_ASSERT_EQUAL_INT((int)Link::NoEngine, (int)h.reply(Pid::Speed, Reply::NoEngine));
    h.reply(Pid::Rpm, Reply::Error);
    h.reply(Pid::Rpm, Reply::Error);
    TEST_ASSERT_FALSE(h.lost());
    TEST_ASSERT_EQUAL_INT((int)Link::Live, (int)h.reply(Pid::Rpm, Reply::Ok));       // errors reset
    for (int i = 0; i < obdplan::LOST_AFTER; ++i) h.reply(Pid::Rpm, Reply::Error);
    TEST_ASSERT_TRUE(h.lost());
}

// Ignition off: the adapter still reads the battery, and on CAN every PID may say NO DATA. The
// gauges must not come back for either (RPM is mandatory on every OBD-II car).
void test_ignition_off_never_reads_as_live() {
    obdplan::Health h;
    h.reply(Pid::Rpm, Reply::NoEngine);
    TEST_ASSERT_EQUAL_INT((int)Link::NoEngine, (int)h.reply(Pid::Battery, Reply::Ok));
    TEST_ASSERT_EQUAL_INT((int)Link::NoEngine, (int)h.reply(Pid::Rpm, Reply::NoData));
    obdplan::Health fresh;
    TEST_ASSERT_EQUAL_INT((int)Link::Connecting, (int)fresh.reply(Pid::Battery, Reply::Ok));
    TEST_ASSERT_EQUAL_INT((int)Link::Live, (int)h.reply(Pid::Rpm, Reply::Ok));       // engine back
}

// RPM is never backed off: after a NO DATA (ignition off) it is asked again at once, so the
// gauges return as soon as the engine runs.
void test_rpm_is_never_backed_off() {
    obdplan::Plan plan;
    uint32_t t = 0;
    for (int i = 0; i < 20; ++i, t += 100) {
        const Pid p = plan.next(t);
        plan.done(p, Reply::NoData, t);
    }
    bool rpm = false;
    for (int i = 0; i < 4 && !rpm; ++i, t += 100) rpm = plan.next(t) == Pid::Rpm;
    TEST_ASSERT_TRUE(rpm);
}

void test_hold_shows_at_once_and_leaves_after_5_s_off() {
    obdplan::Hold hold;
    uint32_t t = 0xFFFFFF00u;                             // across the millis() wrap
    TEST_ASSERT_FALSE(hold.update(false, t));
    TEST_ASSERT_TRUE(hold.update(true, t += 10));
    TEST_ASSERT_TRUE(hold.update(false, t += 10));
    TEST_ASSERT_TRUE(hold.update(true, t += 4000));       // a blip: still shown, timer resets
    const uint32_t live = t;
    TEST_ASSERT_TRUE(hold.update(false, live + 10));
    TEST_ASSERT_TRUE(hold.update(false, live + obdplan::HOLD_MS));
    TEST_ASSERT_FALSE(hold.update(false, live + obdplan::HOLD_MS + 1));
}

void test_frac_clamps() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, obdplan::frac(-5, 0, 100));
    TEST_ASSERT_EQUAL_FLOAT(1.0f, obdplan::frac(150, 0, 100));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, obdplan::frac(5, 10, 10));   // empty range: no division by 0
}

void test_codes_due_at_start_then_every_five_minutes() {
    obdplan::Plan p;
    const uint32_t all[4] = {~0u, ~0u, ~0u, ~0u};
    p.setSupported(all);
    TEST_ASSERT_TRUE(p.codesDue(1000));
    p.codesDone(1000);
    TEST_ASSERT_FALSE(p.codesDue(1000 + 299999));
    TEST_ASSERT_TRUE(p.codesDue(1000 + 300000));
    p.codesDone(1000 + 300000);
    TEST_ASSERT_FALSE(p.codesDue(1000 + 300001));
}

void test_slow_set_includes_trims_and_status() {
    obdplan::Plan plan;
    const uint32_t all[4] = {~0u, ~0u, ~0u, ~0u};
    plan.setSupported(all);
    bool seen[(int)Pid::COUNT] = {};
    uint32_t t = 0;
    for (int i = 0; i < 20 * 20; ++i, t += 100) {        // 20 SLOW_MS periods of 100 ms requests
        const Pid p = plan.next(t);
        seen[(int)p] = true;
        plan.done(p, Reply::Ok, t);
    }
    TEST_ASSERT_TRUE(seen[(int)Pid::TrimS]);
    TEST_ASSERT_TRUE(seen[(int)Pid::TrimL]);
    TEST_ASSERT_TRUE(seen[(int)Pid::ModuleV]);
    TEST_ASSERT_TRUE(seen[(int)Pid::Status]);
    TEST_ASSERT_TRUE(seen[(int)Pid::Lambda]);           // PID 44, for the km/l maths
    TEST_ASSERT_EQUAL_UINT32(obdplan::STALE_SLOW_MS, obdplan::staleAfterMs(Pid::Lambda));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_fast_pair_every_cycle_slow_ones_in_turn);
    RUN_TEST(test_the_coolant_is_asked_often_and_never_goes_stale_between_reads);
    RUN_TEST(test_the_load_is_asked_every_few_seconds_and_never_goes_stale_between_reads);
    RUN_TEST(test_an_unsupported_load_is_never_asked);
    RUN_TEST(test_the_air_is_asked_twice_a_round_and_never_far_apart);
    RUN_TEST(test_coolant_falls_back_to_the_extended_one_at_once);
    RUN_TEST(test_rpm_and_speed_at_least_three_a_second);
    RUN_TEST(test_pedal_falls_back_to_e_then_nothing);
    RUN_TEST(test_maf_preferred_map_otherwise);
    RUN_TEST(test_unsupported_slow_pid_is_never_asked);
    RUN_TEST(test_crank_watch_is_mostly_battery);
    RUN_TEST(test_battery_right_after_the_engine_starts);
    RUN_TEST(test_extended_coolant_and_intake_when_the_standard_ones_are_missing);
    RUN_TEST(test_stale_and_warnings);
    RUN_TEST(test_unsupported_pid_backs_off_then_is_asked_again);
    RUN_TEST(test_every_pid_unsupported_still_gives_a_request);
    RUN_TEST(test_health_states);
    RUN_TEST(test_ignition_off_never_reads_as_live);
    RUN_TEST(test_rpm_is_never_backed_off);
    RUN_TEST(test_hold_shows_at_once_and_leaves_after_5_s_off);
    RUN_TEST(test_frac_clamps);
    RUN_TEST(test_codes_due_at_start_then_every_five_minutes);
    RUN_TEST(test_slow_set_includes_trims_and_status);
    return UNITY_END();
}
