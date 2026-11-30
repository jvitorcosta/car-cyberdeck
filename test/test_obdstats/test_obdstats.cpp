#include <unity.h>
#include <cstring>
#include "../../src/util/car/obdstats.h"

using obd::Pid;
using obd::Reply;

void setUp() {}
void tearDown() {}

void test_due_every_period_from_start() {
    obdstats::Window w;
    w.start(1000);
    TEST_ASSERT_FALSE(w.due(1000 + obdstats::PERIOD_MS - 1));
    TEST_ASSERT_TRUE(w.due(1000 + obdstats::PERIOD_MS));
}

void test_line_has_rate_reply_time_failures_counts_and_worst_gap() {
    obdstats::Window w;
    w.start(0);
    w.add(Pid::Rpm, Reply::Ok, 100, 1000);
    w.add(Pid::Speed, Reply::Ok, 200, 1500);
    w.add(Pid::Rpm, Reply::Ok, 150, 4000);        // rpm's worst gap so far: 3000
    w.add(Pid::PedalE, Reply::Ok, 150, 5000);     // E stands in for D
    w.add(Pid::Map, Reply::Ok, 150, 6000);        // and MAP for MAF
    w.add(Pid::Load, Reply::Error, 2000, 8000);   // a timeout: a request, no reading
    char out[obdstats::LINE];
    w.line(out, sizeof out, 10000);
    TEST_ASSERT_EQUAL_STRING(
        "10.0s 6 req 0.6/s reply 458/2000ms fail 1 | n/gap ms: rpm 2/6000 kmh 1/8500 thr 0/- ped 1/5000 "
        "air 1/4000 load 0/-",
        out);
}

// ATRV is the adapter's own answer, no car round trip: a request, but not part of "reply".
void test_the_battery_is_left_out_of_the_reply_time() {
    obdstats::Window w;
    w.start(0);
    w.add(Pid::Rpm, Reply::Ok, 200, 1000);
    w.add(Pid::Battery, Reply::Ok, 20, 1100);
    char out[obdstats::LINE];
    w.line(out, sizeof out, 10000);
    TEST_ASSERT_NOT_NULL(strstr(out, "2 req 0.2/s reply 200/200ms fail 0"));
}

void test_the_next_window_starts_empty_but_remembers_the_last_reading() {
    obdstats::Window w;
    w.start(0);
    w.add(Pid::Rpm, Reply::Ok, 100, 9000);
    char out[obdstats::LINE];
    w.line(out, sizeof out, 10000);
    TEST_ASSERT_FALSE(w.due(10000 + obdstats::PERIOD_MS - 1));
    w.line(out, sizeof out, 20000);               // nothing asked: rpm's gap runs on from 9000
    TEST_ASSERT_EQUAL_STRING(
        "10.0s 0 req 0.0/s reply 0/0ms fail 0 | n/gap ms: rpm 0/11000 kmh 0/- thr 0/- ped 0/- air 0/- load 0/-",
        out);
}

void test_start_forgets_the_last_link() {
    obdstats::Window w;
    w.start(0);
    w.add(Pid::Rpm, Reply::Ok, 100, 500);
    w.start(50000);
    char out[obdstats::LINE];
    w.line(out, sizeof out, 60000);
    TEST_ASSERT_NOT_NULL(strstr(out, "rpm 0/- "));
}

void test_across_the_millis_wrap_and_a_short_buffer() {
    obdstats::Window w;
    w.start(0xFFFFF000u);
    w.add(Pid::Speed, Reply::Ok, 100, 0xFFFFFF00u);
    TEST_ASSERT_FALSE(w.due(100));
    TEST_ASSERT_TRUE(w.due(0xFFFFF000u + obdstats::PERIOD_MS));
    char out[16];
    w.line(out, sizeof out, 0xFFFFF000u + obdstats::PERIOD_MS);
    TEST_ASSERT_EQUAL_INT(15, static_cast<int>(strlen(out)));   // cut, still terminated
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_due_every_period_from_start);
    RUN_TEST(test_line_has_rate_reply_time_failures_counts_and_worst_gap);
    RUN_TEST(test_the_battery_is_left_out_of_the_reply_time);
    RUN_TEST(test_the_next_window_starts_empty_but_remembers_the_last_reading);
    RUN_TEST(test_start_forgets_the_last_link);
    RUN_TEST(test_across_the_millis_wrap_and_a_short_buffer);
    return UNITY_END();
}
