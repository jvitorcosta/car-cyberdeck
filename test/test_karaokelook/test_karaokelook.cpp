#include <unity.h>
#include "../../src/util/black/karaokepal.h"
#include "../../src/util/common/termpal.h"
#include "../../src/util/pokedeck/karaokelook.h"

void setUp() {}
void tearDown() {}

static double c(uint32_t rgb) { return termpal::contrastOnBlack(rgb); }

// The line being sung stands well clear of the lines around it, in every light colour.
void test_sung_line_stands_out_from_its_neighbours() {
    for (int s = -1; s <= 8; ++s) {
        const karaokepal::Pal p = karaokelook::of(s);
        TEST_ASSERT_TRUE(c(p.unsung) >= 1.8 * c(p.prev));
        TEST_ASSERT_EQUAL_HEX32(p.prev, p.next);
        TEST_ASSERT_TRUE(c(p.prev) >= 1.5);   // still readable
    }
}
// The sweep still shows: sung words against the rest of their line.
void test_sweep_shows() {
    for (int s = -1; s <= 8; ++s) {
        const karaokepal::Pal p = karaokelook::of(s);
        TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, p.lit);
        TEST_ASSERT_TRUE(c(p.lit) >= 1.3 * c(p.unsung));
    }
}
// The rest of the screen is the black deck's.
void test_song_row_and_bar_unchanged() {
    for (int s = -1; s <= 8; ++s) {
        const karaokepal::Pal p = karaokelook::of(s), b = karaokepal::of(s);
        TEST_ASSERT_EQUAL_HEX32(b.bg, p.bg);
        TEST_ASSERT_EQUAL_HEX32(b.song, p.song);
        TEST_ASSERT_EQUAL_HEX32(b.artist, p.artist);
        TEST_ASSERT_EQUAL_HEX32(b.barOn, p.barOn);
        TEST_ASSERT_EQUAL_HEX32(b.barOff, p.barOff);
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_sung_line_stands_out_from_its_neighbours);
    RUN_TEST(test_sweep_shows);
    RUN_TEST(test_song_row_and_bar_unchanged);
    return UNITY_END();
}
