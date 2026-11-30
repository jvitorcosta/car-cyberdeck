#pragma once
#include <cstddef>
#include <cstdint>
#include "obd.h"
// How fast the adapter answers and how old each fast reading gets, one log line every PERIOD_MS:
//   10.0s 59 req 5.9/s reply 152/410ms fail 0 | n/gap ms: rpm 19/700 kmh 19/700 thr 5/2100 ...
// "reply" is the average / longest wait for the car's answer to one value (not ATRV, which the
// adapter answers itself; a timeout counts its whole wait, and the request after it the late
// reply's drain too, up to 2 s), "fail" the requests with no usable answer; per value, how many readings arrived in the window and
// the longest it went without a new one ("-": none yet on this link). Only the polled values count:
// the trouble-code and fuel-level reads show up as gaps. No heap. PURE, host-tested.
namespace obdstats {
constexpr uint32_t PERIOD_MS = 10000;
constexpr size_t LINE = 200;

class Window {
public:
    void start(uint32_t nowMs);   // a new link: forgets everything
    // One request for p: its reply, how long it waited, and when it ended.
    void add(obd::Pid p, obd::Reply r, uint32_t waitMs, uint32_t nowMs);
    bool due(uint32_t nowMs) const { return nowMs - fromMs_ >= PERIOD_MS; }
    void line(char* out, size_t n, uint32_t nowMs);   // writes the window and starts the next one
private:
    static constexpr int VALUES = 6;   // rpm, speed, throttle, pedal (D / E), air (MAF / MAP), load
    struct Value { uint32_t lastMs; uint32_t gapMs; uint16_t n; bool seen; };
    Value v_[VALUES] = {};
    uint32_t fromMs_ = 0, waitSum_ = 0, waitMax_ = 0, requests_ = 0, replies_ = 0, failed_ = 0;
};
}  // namespace obdstats
