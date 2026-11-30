#include "obdstats.h"
#include <cstdio>

namespace obdstats {
namespace {
using obd::Pid;
constexpr const char* NAMES[] = {"rpm", "kmh", "thr", "ped", "air", "load"};

int indexOf(Pid p) {
    switch (p) {
        case Pid::Rpm: return 0;
        case Pid::Speed: return 1;
        case Pid::Throttle: return 2;
        case Pid::PedalD:
        case Pid::PedalE: return 3;
        case Pid::Maf:
        case Pid::Map: return 4;
        case Pid::Load: return 5;
        default: return -1;
    }
}
}  // namespace

void Window::start(uint32_t nowMs) {
    *this = Window{};
    fromMs_ = nowMs;
}

void Window::add(Pid p, obd::Reply r, uint32_t waitMs, uint32_t nowMs) {
    ++requests_;
    if (p != Pid::Battery) {                       // the car's answers only
        ++replies_;
        waitSum_ += waitMs;
        if (waitMs > waitMax_) waitMax_ = waitMs;
    }
    if (r != obd::Reply::Ok) {
        ++failed_;
        return;
    }
    const int i = indexOf(p);
    if (i < 0) return;
    Value& v = v_[i];
    if (v.seen && nowMs - v.lastMs > v.gapMs) v.gapMs = nowMs - v.lastMs;
    v.seen = true;
    v.lastMs = nowMs;
    ++v.n;
}

void Window::line(char* out, size_t n, uint32_t nowMs) {
    const uint32_t ms = nowMs - fromMs_;
    const unsigned tenths = ms ? static_cast<unsigned>((requests_ * 10000u + ms / 2) / ms) : 0u;
    int w = snprintf(out, n, "%u.%us %u req %u.%u/s reply %u/%ums fail %u | n/gap ms:",
                     static_cast<unsigned>(ms / 1000), static_cast<unsigned>(ms % 1000 / 100),
                     static_cast<unsigned>(requests_), tenths / 10, tenths % 10,
                     static_cast<unsigned>(replies_ ? waitSum_ / replies_ : 0),
                     static_cast<unsigned>(waitMax_), static_cast<unsigned>(failed_));
    size_t len = w > 0 ? static_cast<size_t>(w) : 0;
    for (int i = 0; i < VALUES; ++i) {
        Value& v = v_[i];
        // the gap still open counts too: a value that stopped arriving must not look fine
        if (v.seen && nowMs - v.lastMs > v.gapMs) v.gapMs = nowMs - v.lastMs;
        if (len < n) {
            w = v.seen ? snprintf(out + len, n - len, " %s %u/%u", NAMES[i], static_cast<unsigned>(v.n),
                                  static_cast<unsigned>(v.gapMs))
                       : snprintf(out + len, n - len, " %s 0/-", NAMES[i]);
            if (w > 0) len += static_cast<size_t>(w);
        }
        v.n = 0;
        v.gapMs = 0;
    }
    fromMs_ = nowMs;
    waitSum_ = waitMax_ = replies_ = requests_ = failed_ = 0;
}
}  // namespace obdstats
