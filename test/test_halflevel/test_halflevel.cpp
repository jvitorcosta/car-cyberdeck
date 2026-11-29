#include <unity.h>
#include "../../src/util/pokedeck/halflevel.h"

void setUp() {}
void tearDown() {}

// Mono in, both channels out at half the level, rounded toward zero, full scale both ways.
void test_half_on_both_channels() {
    const int16_t in[4] = {32767, -32768, 3, -3};
    int16_t out[8];
    halflevel::stereo(in, 4, out);
    const int16_t want[8] = {16383, 16383, -16384, -16384, 1, 1, -1, -1};
    TEST_ASSERT_EQUAL_INT16_ARRAY(want, out, 8);
}

void test_nothing_in_nothing_written() {
    int16_t out[2] = {7, 7};
    halflevel::stereo(nullptr, 0, out);
    TEST_ASSERT_EQUAL_INT16(7, out[0]);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_half_on_both_channels);
    RUN_TEST(test_nothing_in_nothing_written);
    return UNITY_END();
}
