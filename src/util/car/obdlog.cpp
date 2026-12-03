#include "obdlog.h"
#include <cstdio>
#include <cstring>

namespace obdlog {

void Book::put(Line& l, const char* text, uint32_t ms) {
    l.ms = ms;
    size_t i = 0;
    for (; text[i] && i < WIDTH - 1; ++i) l.text[i] = text[i];
    while (i && (l.text[i - 1] == '\n' || l.text[i - 1] == '\r')) --i;
    l.text[i] = '\0';
}

void Book::add(const char* line, uint32_t nowMs, Keep keep) {
    if (!line) return;
    if (keep == Keep::First && firstUsed_ < static_cast<uint32_t>(FIRST)) {
        Line& slot = first_[firstUsed_];           // the free slot doubles as the scratch copy (no stack)
        put(slot, line, nowMs);
        bool repeat = false;                       // the same text kept already (a reconnect's replies)
        for (uint32_t i = 0; i < firstUsed_ && !repeat; ++i) repeat = strcmp(first_[i].text, slot.text) == 0;
        if (!repeat) { ++firstUsed_; return; }
    }
    put(recent_[ringTotal_++ % RECENT], line, nowMs);
}

size_t Book::dump(char* out, size_t n) const {
    if (!n) return 0;
    size_t len = 0;
    out[0] = '\0';
    auto took = [&](int w) {                        // after each snprintf: clamp at the end
        if (w < 0) return;
        len = (static_cast<size_t>(w) < n - len) ? len + static_cast<size_t>(w) : n - 1;
        out[len] = '\0';
    };
    auto line = [&](const Line& l) {
        if (len + 1 >= n) return;
        took(snprintf(out + len, n - len, "%u.%u %s\n", static_cast<unsigned>(l.ms / 1000),
                      static_cast<unsigned>(l.ms % 1000 / 100), l.text));
    };
    if (!firstUsed_ && !ringTotal_) {
        took(snprintf(out, n, "%s", "(no [obd] lines yet)\n"));
        return len;
    }
    for (uint32_t i = 0; i < firstUsed_; ++i) line(first_[i]);
    const uint32_t later = ringTotal_;              // lines that went to the ring
    const uint32_t kept = later < static_cast<uint32_t>(RECENT) ? later : RECENT;
    if (later > kept && len + 1 < n)
        took(snprintf(out + len, n - len, "... %u lines not kept\n", static_cast<unsigned>(later - kept)));
    for (uint32_t k = later - kept; k < later; ++k) line(recent_[k % RECENT]);
    return len;
}

}  // namespace obdlog
