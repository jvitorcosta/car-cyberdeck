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

void Book::add(const char* line, uint32_t nowMs) {
    if (!line) return;
    if (total_ < static_cast<uint32_t>(FIRST)) put(first_[total_], line, nowMs);
    else put(recent_[(total_ - FIRST) % RECENT], line, nowMs);
    ++total_;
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
    if (!total_) {
        took(snprintf(out, n, "%s", "(no [obd] lines yet)\n"));
        return len;
    }
    const uint32_t firstKept = total_ < static_cast<uint32_t>(FIRST) ? total_ : FIRST;
    for (uint32_t i = 0; i < firstKept; ++i) line(first_[i]);
    if (total_ <= static_cast<uint32_t>(FIRST)) return len;
    const uint32_t later = total_ - FIRST;          // lines after the first ones
    const uint32_t kept = later < static_cast<uint32_t>(RECENT) ? later : RECENT;
    if (later > kept && len + 1 < n)
        took(snprintf(out + len, n - len, "... %u lines not kept\n", static_cast<unsigned>(later - kept)));
    for (uint32_t k = later - kept; k < later; ++k) line(recent_[k % RECENT]);
    return len;
}

}  // namespace obdlog
