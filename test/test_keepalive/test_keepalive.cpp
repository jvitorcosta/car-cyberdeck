#include <unity.h>
#include "../../src/util/yellow/keepalive.h"

using keepalive::Ask;
using keepalive::State;

void setUp() {}
void tearDown() {}

static State asked(uint32_t nextAt, int sentLight) {
    State s;
    s.asked = true;
    s.nextAt = nextAt;
    s.sentLight = sentLight;
    return s;
}

// The answer to a tap that switched karaoke on: Connected at the first 200, NoAnswer once after
// NO_ANSWER_MISSES misses in a row (still waiting: a later 200 is Connected), nothing otherwise.
void test_confirm_connected_at_first_answer() {
    keepalive::Confirm c;
    keepalive::start(c);
    TEST_ASSERT_EQUAL_INT((int)keepalive::Shown::Connected, (int)keepalive::answer(c, 200));
    TEST_ASSERT_EQUAL_INT((int)keepalive::Shown::None, (int)keepalive::answer(c, 200));
}

void test_confirm_no_answer_after_misses() {
    keepalive::Confirm c;
    keepalive::start(c);
    TEST_ASSERT_EQUAL_INT(2, keepalive::NO_ANSWER_MISSES);
    TEST_ASSERT_EQUAL_INT((int)keepalive::Shown::None, (int)keepalive::answer(c, -11));
    TEST_ASSERT_EQUAL_INT((int)keepalive::Shown::NoAnswer, (int)keepalive::answer(c, -1));
    TEST_ASSERT_EQUAL_INT((int)keepalive::Shown::None, (int)keepalive::answer(c, -11));
    TEST_ASSERT_EQUAL_INT((int)keepalive::Shown::Connected, (int)keepalive::answer(c, 200));
}

void test_confirm_quiet_without_a_tap() {
    keepalive::Confirm c;
    TEST_ASSERT_EQUAL_INT((int)keepalive::Shown::None, (int)keepalive::answer(c, 200));
    TEST_ASSERT_EQUAL_INT((int)keepalive::Shown::None, (int)keepalive::answer(c, -11));
    TEST_ASSERT_EQUAL_INT((int)keepalive::Shown::None, (int)keepalive::answer(c, -11));
}

void test_first_want_asks_on() {
    TEST_ASSERT_EQUAL_INT((int)Ask::On, (int)keepalive::due(State{}, true, 0, 1));
}

void test_waits_until_next() {
    TEST_ASSERT_EQUAL_INT((int)Ask::None, (int)keepalive::due(asked(10000, 1), true, 5000, 1));
    TEST_ASSERT_EQUAL_INT((int)Ask::On, (int)keepalive::due(asked(10000, 1), true, 10000, 1));
}

void test_light_change_asks_early() {
    TEST_ASSERT_EQUAL_INT((int)Ask::On, (int)keepalive::due(asked(10000, 1), true, 5000, 4));
}

void test_light_change_ignored_while_off() {
    TEST_ASSERT_EQUAL_INT((int)Ask::None, (int)keepalive::due(State{}, false, 5000, 4));
}

void test_stop_asks_off_once() {
    TEST_ASSERT_EQUAL_INT((int)Ask::Off, (int)keepalive::due(asked(10000, 1), false, 5000, 1));
}

// millis() wraps after ~49 days: the wait still counts across it.
void test_waits_across_the_wrap() {
    TEST_ASSERT_EQUAL_INT((int)Ask::None, (int)keepalive::due(asked(5000, 1), true, 0xFFFFF000u, 1));
}

// A deck that is away waits for its pace: a light change doesn't ask it at once.
void test_away_deck_ignores_a_light_change_until_due() {
    const State s = asked(20000, 2);
    TEST_ASSERT_EQUAL_INT((int)Ask::None, (int)keepalive::due(s, true, 5000, keepalive::heldLight(s, 5, true)));
    TEST_ASSERT_EQUAL_INT((int)Ask::On, (int)keepalive::due(s, true, 20000, keepalive::heldLight(s, 5, true)));
    TEST_ASSERT_EQUAL_INT((int)Ask::On, (int)keepalive::due(s, true, 5000, keepalive::heldLight(s, 5, false)));
}

// An ask that never went out leaves the check as it was: the new light is still due.
void test_unsent_ask_stays_due() {
    State s = asked(9000, 2);
    keepalive::note(s, false, 5, 14000);
    TEST_ASSERT_EQUAL_INT((int)Ask::On, (int)keepalive::due(s, true, 5000, 5));
    keepalive::note(s, true, 5, 14000);
    TEST_ASSERT_EQUAL_INT((int)Ask::None, (int)keepalive::due(s, true, 5000, 5));
    TEST_ASSERT_EQUAL_INT((int)Ask::On, (int)keepalive::due(s, true, 14000, 5));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_away_deck_ignores_a_light_change_until_due);
    RUN_TEST(test_unsent_ask_stays_due);
    RUN_TEST(test_confirm_connected_at_first_answer);
    RUN_TEST(test_confirm_no_answer_after_misses);
    RUN_TEST(test_confirm_quiet_without_a_tap);
    RUN_TEST(test_first_want_asks_on);
    RUN_TEST(test_waits_until_next);
    RUN_TEST(test_light_change_asks_early);
    RUN_TEST(test_light_change_ignored_while_off);
    RUN_TEST(test_stop_asks_off_once);
    RUN_TEST(test_waits_across_the_wrap);
    return UNITY_END();
}
