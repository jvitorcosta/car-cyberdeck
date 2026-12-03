#pragma once
#include <cstddef>
#include <cstdint>
// The OBD link's own log lines ("[obd] ..." on serial), kept in RAM so a deck in the garage can be
// read over WiFi (the black deck's GET /obdlog) with no USB cable. It keeps the FIRST lines since
// boot (the adapter setup, ATDPN, the supported-PID list, the fuel-level reply: the ones that say
// what the car answers) and the RECENT ones in a ring; "... N lines not kept" marks the gap.
// Routine lines (the rate line, BLE connect attempts) go to the ring only, so minutes of them
// never push a late key line (a reconnect's setup, a first NO DATA) out of the kept slots. A key
// line whose text is kept already (the same reply on every reconnect) goes to the ring too.
// Read-only by design: it only stores text the link already printed. No heap, no locking (the
// caller serialises). PURE, host-tested.
namespace obdlog {
constexpr int FIRST = 40;
constexpr int RECENT = 40;
constexpr size_t WIDTH = 240;                       // per line, the '\0' included: the fuel reply's 200
constexpr size_t DUMP = (FIRST + RECENT + 2) * (WIDTH + 12);   // enough for a whole dump

enum class Keep { First, Ring };                    // First: a kept slot while one is free

class Book {
public:
    // A trailing '\n' is dropped, the rest cut to WIDTH-1.
    void add(const char* line, uint32_t nowMs, Keep keep = Keep::First);
    // Writes every kept line, oldest first, as "<s.d> <line>\n", always '\0'-terminated; returns
    // the length written (never n or more).
    size_t dump(char* out, size_t n) const;
private:
    struct Line { uint32_t ms; char text[WIDTH]; };
    static void put(Line& l, const char* text, uint32_t ms);
    Line first_[FIRST] = {};
    Line recent_[RECENT] = {};
    uint32_t firstUsed_ = 0;                        // kept slots filled
    uint32_t ringTotal_ = 0;                        // every line that went to the ring
};
}  // namespace obdlog
