#include <unity.h>
#include <cstring>
#include <string>
#include "../../src/util/car/obdlog.h"

void setUp() {}
void tearDown() {}

static std::string dump(const obdlog::Book& b) {
    static char out[obdlog::DUMP];
    b.dump(out, sizeof out);
    return out;
}

void test_empty_book_says_so() {
    obdlog::Book b;
    TEST_ASSERT_EQUAL_STRING("(no [obd] lines yet)\n", dump(b).c_str());
}

void test_lines_come_back_in_order_with_uptime_seconds() {
    obdlog::Book b;
    b.add("connected Vgate", 1500);
    b.add("0168 -> \"41 68 01 4B\"", 62000);
    TEST_ASSERT_EQUAL_STRING("1.5 connected Vgate\n62.0 0168 -> \"41 68 01 4B\"\n", dump(b).c_str());
}

void test_a_trailing_newline_is_dropped_and_a_long_line_cut() {
    obdlog::Book b;
    b.add("rate 10.0s\n", 0);
    std::string longLine(obdlog::WIDTH * 2, 'x');
    b.add(longLine.c_str(), 0);
    const std::string d = dump(b);
    TEST_ASSERT_EQUAL_STRING("0.0 rate 10.0s\n", d.substr(0, d.find('\n') + 1).c_str());
    const std::string second = d.substr(d.find('\n') + 1);
    TEST_ASSERT_EQUAL_UINT(4 + obdlog::WIDTH - 1 + 1, second.size());   // "0.0 " + kept + '\n'
}

void test_the_first_lines_since_boot_stay_when_later_ones_wrap() {
    obdlog::Book b;
    char line[32];
    const int total = obdlog::FIRST + obdlog::RECENT * 3;
    for (int i = 0; i < total; ++i) {
        snprintf(line, sizeof line, "line %d", i);
        b.add(line, 0);
    }
    const std::string d = dump(b);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, d.find("0.0 line 0\n"));                    // setup kept
    snprintf(line, sizeof line, "line %d\n", obdlog::FIRST - 1);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, d.find(line));
    snprintf(line, sizeof line, " line %d\n", obdlog::FIRST);                             // the middle
    TEST_ASSERT_EQUAL(std::string::npos, d.find(line));                                 // is gone
    snprintf(line, sizeof line, " line %d\n", total - obdlog::RECENT);                  // oldest recent
    TEST_ASSERT_NOT_EQUAL(std::string::npos, d.find(line));
    snprintf(line, sizeof line, " line %d\n", total - 1);                               // newest last
    TEST_ASSERT_TRUE(d.size() >= strlen(line) && d.compare(d.size() - strlen(line), strlen(line), line) == 0);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, d.find("... "));                           // the gap is marked
}

void test_dump_never_overflows_a_small_buffer() {
    obdlog::Book b;
    for (int i = 0; i < obdlog::FIRST + obdlog::RECENT; ++i) b.add("0100 -> \"41 00 BE 3F A8 13\"", 0);
    char out[40];
    memset(out, '#', sizeof out);
    const size_t n = b.dump(out, 32);
    TEST_ASSERT_TRUE(n < 32);
    TEST_ASSERT_EQUAL_CHAR('\0', out[n]);
    TEST_ASSERT_EQUAL_CHAR('#', out[32]);
}

void test_null_line_is_ignored() {
    obdlog::Book b;
    b.add(nullptr, 0);
    TEST_ASSERT_EQUAL_STRING("(no [obd] lines yet)\n", dump(b).c_str());
}

void test_routine_lines_never_take_the_first_slots() {
    obdlog::Book b;
    for (int i = 0; i < obdlog::FIRST * 3; ++i) b.add("rate 10.0s 59 req", 0, obdlog::Keep::Ring);
    b.add("0100 -> \"41 00 BE 3F A8 13\"", 300000);   // after minutes of rate lines: still kept
    for (int i = 0; i < obdlog::RECENT * 3; ++i) b.add("rate 10.0s 59 req", 400000, obdlog::Keep::Ring);
    const std::string d = dump(b);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, d.find("300.0 0100 -> "));
    TEST_ASSERT_EQUAL_STRING("300.0 0100 -> \"41 00 BE 3F A8 13\"\n", d.substr(0, d.find('\n') + 1).c_str());
}

void test_first_slots_full_spill_into_the_ring() {
    obdlog::Book b;
    char line[32];
    for (int i = 0; i < obdlog::FIRST + 2; ++i) {
        snprintf(line, sizeof line, "key %d", i);
        b.add(line, 0);
    }
    const std::string d = dump(b);
    snprintf(line, sizeof line, "0.0 key %d\n", obdlog::FIRST + 1);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, d.find(line));
    TEST_ASSERT_EQUAL(std::string::npos, d.find("..."));             // nothing lost yet
}

void test_a_repeat_of_a_kept_line_goes_to_the_ring() {
    obdlog::Book b;
    for (int link = 0; link < obdlog::FIRST * 2; ++link) {   // many reconnects, the same replies
        b.add("connected Vgate", 0);
        b.add("0100 -> \"(timeout)\"\n", 0);
    }
    b.add("22 7029 -> \"62 70 29 2A\"", 900000);           // a new key line, late
    for (int i = 0; i < obdlog::RECENT * 3; ++i) b.add("rate 10.0s 59 req", 999000, obdlog::Keep::Ring);
    const std::string d = dump(b);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, d.find("900.0 22 7029 -> "));
    TEST_ASSERT_EQUAL_STRING("0.0 connected Vgate\n0.0 0100 -> \"(timeout)\"\n900.0 22 7029 -> \"62 70 29 2A\"\n",
                             d.substr(0, d.find("...")).c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_empty_book_says_so);
    RUN_TEST(test_lines_come_back_in_order_with_uptime_seconds);
    RUN_TEST(test_a_trailing_newline_is_dropped_and_a_long_line_cut);
    RUN_TEST(test_the_first_lines_since_boot_stay_when_later_ones_wrap);
    RUN_TEST(test_dump_never_overflows_a_small_buffer);
    RUN_TEST(test_null_line_is_ignored);
    RUN_TEST(test_routine_lines_never_take_the_first_slots);
    RUN_TEST(test_first_slots_full_spill_into_the_ring);
    RUN_TEST(test_a_repeat_of_a_kept_line_goes_to_the_ring);
    return UNITY_END();
}
