#pragma once
#include <cstddef>
#include <cstdint>
// The OBD link's own log lines ("[obd] ..." on serial), kept in RAM so a deck in the garage can be
// read over WiFi (the black deck's GET /obdlog) with no USB cable. It keeps the FIRST lines since
// boot (the adapter setup, ATDPN, the supported-PID list, the fuel-level reply: the ones that say
// what the car answers) and the RECENT ones in a ring; "... N lines not kept" marks the gap.
// Read-only by design: it only stores text the link already printed. No heap, no locking (the
// caller serialises). PURE, host-tested.
namespace obdlog {
constexpr int FIRST = 40;
constexpr int RECENT = 40;
constexpr size_t WIDTH = 240;                       // per line, the '\0' included: the fuel reply's 200
constexpr size_t DUMP = (FIRST + RECENT + 2) * (WIDTH + 12);   // enough for a whole dump

class Book {
public:
    void add(const char* line, uint32_t nowMs);     // a trailing '\n' is dropped, the rest cut to WIDTH-1
    // Writes every kept line, oldest first, as "<s.d> <line>\n", always '\0'-terminated; returns
    // the length written (never n or more).
    size_t dump(char* out, size_t n) const;
private:
    struct Line { uint32_t ms; char text[WIDTH]; };
    static void put(Line& l, const char* text, uint32_t ms);
    Line first_[FIRST] = {};
    Line recent_[RECENT] = {};
    uint32_t total_ = 0;                            // every line ever added
};
}  // namespace obdlog
