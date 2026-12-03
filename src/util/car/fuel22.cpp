#include "fuel22.h"
#include <cctype>
#include <cmath>
#include <cstring>

namespace fuel22 {
namespace {
bool isHex(char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }
int hexVal(char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; }

// The reply's hex bytes into out (at most n): per line, an "N:" multi-frame prefix is dropped and a line
// that is only a 3-digit length is skipped. A line of bare hex (ATS0, the deck's setup) is read in pairs,
// -1 for an odd digit; a spaced line keeps only its two-digit hex tokens. Frames are checked, -1 otherwise
// (a lost or garbled frame would slide a later frame's bytes into the litre slot): the "N:" numbers run
// 0, 1, 2 .. (mod 16), each frame before the last carries exactly 6 (frame 0) or 7 bytes, and a frame line
// holds nothing but hex.
int bytesOf(const char* raw, uint8_t* out, int n) {
    int count = 0;
    int next = -1, frameAt = 0, frameNeed = 0;   // the frame expected next (-1: none open), its start and size
    const char* p = raw;
    while (*p && count < n) {
        const char* eol = std::strchr(p, '\n');
        const char* end = eol ? eol : p + std::strlen(p);
        const char* s = p;
        while (s < end && (*s == ' ' || *s == '\r')) ++s;
        // "0: " / "1: " ...: one or two hex digits and a colon
        const char* t = s;
        while (t < end && isHex(*t)) ++t;
        bool frame = false;
        if (t < end && *t == ':' && t - s >= 1 && t - s <= 2) {
            const int idx = t - s == 1 ? hexVal(s[0]) : hexVal(s[0]) * 16 + hexVal(s[1]);
            if (idx != 0) {
                if (next < 0 || idx != next % 16) return -1;       // a frame lost or out of order
                if (count - frameAt != frameNeed) return -1;       // the one before it came short
            }
            next = idx + 1;
            frameAt = count;
            frameNeed = idx == 0 ? 6 : 7;
            frame = true;
            s = t + 1;
        } else {
            int digits = 0;
            const char* u = s;
            while (u < end && isHex(*u)) { ++digits; ++u; }
            while (u < end && (*u == ' ' || *u == '\r')) ++u;
            if (digits == 3 && u == end) { p = eol ? eol + 1 : end; continue; }   // the length line
        }
        const char* last = end;                 // ATS0 (the deck's setup): "6270298FFC00", no spaces
        while (last > s && (last[-1] == ' ' || last[-1] == '\r')) --last;
        bool spaced = false, allHex = last > s;
        for (const char* c = s; c < last; ++c) {
            spaced = spaced || *c == ' ';
            allHex = allHex && (isHex(*c) || *c == ' ');
        }
        if (!spaced && allHex) {
            if ((last - s) % 2) return -1;      // an odd digit: a cut or garbled frame, not a level
            for (; s + 1 < last && count < n; s += 2)
                out[count++] = static_cast<uint8_t>(hexVal(s[0]) * 16 + hexVal(s[1]));
            p = eol ? eol + 1 : end;
            continue;
        }
        while (s < end && count < n) {
            while (s < end && (*s == ' ' || *s == '\r')) ++s;
            const char* tok = s;
            while (s < end && *s != ' ' && *s != '\r') ++s;
            if (s - tok == 2 && isHex(tok[0]) && isHex(tok[1]))
                out[count++] = static_cast<uint8_t>(hexVal(tok[0]) * 16 + hexVal(tok[1]));
            else if (frame && s > tok) return -1;   // a frame line with junk in it
        }
        p = eol ? eol + 1 : end;
    }
    return count;
}
}  // namespace

bool protocol29(const char* atdpnRaw) {
    if (!atdpnRaw) return false;
    // the last token of the reply, past any echo or newline: "A7" or "7"
    const char* last = nullptr;
    for (const char* p = atdpnRaw; *p;) {
        while (*p == ' ' || *p == '\r' || *p == '\n') ++p;
        if (!*p) break;
        last = p;
        while (*p && *p != ' ' && *p != '\r' && *p != '\n') ++p;
    }
    if (!last) return false;
    const char* e = last;
    while (*e && *e != ' ' && *e != '\r' && *e != '\n') ++e;
    const size_t n = static_cast<size_t>(e - last);
    if (n == 1) return last[0] == '7';
    return n == 2 && last[0] == 'A' && last[1] == '7';
}

bool parse(const char* raw, float* litres) {
    if (!raw || !litres) return false;
    uint8_t b[96];
    const int n = bytesOf(raw, b, static_cast<int>(sizeof b));
    for (int i = 0; i + 2 < n; ++i) {
        if (b[i] != 0x62 || b[i + 1] != 0x70 || b[i + 2] != 0x29) continue;
        const int body = i + 3;                 // the first data byte
        if (n < body + 14) return false;        // cut off before bytes 12-13
        const float v = static_cast<float>(b[body + 12] * 256 + b[body + 13]) / 100.0f;
        if (!(v >= 0.0f && v <= MAX_L)) return false;
        *litres = v;
        return true;
    }
    return false;
}

float freshLitres(float litres, uint32_t atMs, uint32_t nowMs) {
    return std::isfinite(litres) && nowMs - atMs < FRESH_MS ? litres : NAN;
}

void Plan::start(uint32_t nowMs, bool bus29) {
    started_ = true;
    off_ = !bus29;
    fails_ = 0;
    nextAt_ = nowMs + FIRST_MS;
}

bool Plan::due(uint32_t nowMs) const {
    return started_ && !off_ && static_cast<int32_t>(nowMs - nextAt_) >= 0;
}

void Plan::done(uint32_t nowMs, bool ok) {
    if (ok) fails_ = 0;
    else if (++fails_ >= MAX_FAILS) off_ = true;
    nextAt_ = nowMs + EVERY_MS;
}
}  // namespace fuel22
