#include <unity.h>
#include "../../src/util/pokedeck/logocard.h"

void setUp() {}
void tearDown() {}

// A 25-frame card at 10 fps, its last 5 the fade-out: a 3.8 s sound keeps frame 19 lit until the
// sound has 0.5 s left.
void test_a_long_sound_holds_the_lit_frame() {
    TEST_ASSERT_EQUAL(0, logocard::frame(0, 10, 25, 3800));
    TEST_ASSERT_EQUAL(19, logocard::frame(1900, 10, 25, 3800));
    TEST_ASSERT_EQUAL(19, logocard::frame(3299, 10, 25, 3800));
    TEST_ASSERT_EQUAL(20, logocard::frame(3300, 10, 25, 3800));
    TEST_ASSERT_EQUAL(24, logocard::frame(3799, 10, 25, 3800));
    TEST_ASSERT_EQUAL(25, logocard::frame(3800, 10, 25, 3800));
}

void test_a_short_or_no_sound_plays_the_card_as_it_is() {
    TEST_ASSERT_EQUAL(20, logocard::frame(2000, 10, 25, 1000));
    TEST_ASSERT_EQUAL(24, logocard::frame(2499, 10, 25, 1000));
    TEST_ASSERT_EQUAL(25, logocard::frame(2500, 10, 25, 0));
}

void test_nothing_to_show() {
    TEST_ASSERT_EQUAL(0, logocard::frame(100, 10, 0, 500));
    TEST_ASSERT_EQUAL(25, logocard::frame(0, 0, 25, 500));
}

void test_a_tiny_card_still_ends() {   // fewer frames than the fade-out
    TEST_ASSERT_EQUAL(0, logocard::frame(0, 10, 3, 0));
    TEST_ASSERT_EQUAL(3, logocard::frame(1000, 10, 3, 0));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_a_long_sound_holds_the_lit_frame);
    RUN_TEST(test_a_short_or_no_sound_plays_the_card_as_it_is);
    RUN_TEST(test_nothing_to_show);
    RUN_TEST(test_a_tiny_card_still_ends);
    return UNITY_END();
}
