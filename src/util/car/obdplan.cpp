#include "obdplan.h"

namespace obdplan {
namespace {
using obd::Pid;
// Coolant and load are not here: each has its own, quicker turn (COOLANT_MS, LOAD_MS). The coolant is the slow reading
// that can matter in a hurry; the load moves with every press of the pedal and sits on the Cockpit screen.
constexpr Pid SLOW[] = {Pid::Battery, Pid::Fuel, Pid::Intake, Pid::Ethanol,
                        Pid::FuelSys, Pid::TrimS, Pid::TrimL, Pid::ModuleV, Pid::Status,
                        Pid::Lambda};
constexpr int SLOW_N = (int)(sizeof SLOW / sizeof SLOW[0]);
// The mode 01 PID byte per Pid (0: the adapter's own reading, ATRV). Order matches obd::Pid.
constexpr uint8_t PID_BYTE[(int)Pid::COUNT] = {0x0C, 0x0D, 0x05, 0x04, 0x0F, 0x11, 0,
                                               0x49, 0x4A, 0x2F, 0x0B, 0x10, 0x52, 0x03, 0x67, 0x68,
                                               0x06, 0x07, 0x42, 0x01, 0x44};

bool isFast(Pid p) {
    return p == Pid::Rpm || p == Pid::Speed || p == Pid::PedalD || p == Pid::PedalE || p == Pid::Throttle ||
           p == Pid::Maf || p == Pid::Map;
}
}

bool Plan::blocked(Pid p, uint32_t nowMs) const {
    if (PID_BYTE[(int)p] && !obd::isSupported(supported_, PID_BYTE[(int)p])) return true;
    return noData_[(int)p] && nowMs - noDataAt_[(int)p] < RETRY_MS;
}

void Plan::setSupported(const uint32_t bits[4]) {
    for (int i = 0; i < 4; ++i) supported_[i] = bits[i];
    codesFirst_ = true;                                  // the scan is done: read the codes now
}

bool Plan::codesDue(uint32_t nowMs) const { return codesFirst_ || (codesRead_ && nowMs - codesAt_ >= CODES_MS); }

void Plan::codesDone(uint32_t nowMs) {
    codesFirst_ = false;
    codesRead_ = true;
    codesAt_ = nowMs;
}

// Pedal, air, throttle, air: the air flow feeds the trip's fuel (fueleco::Trip counts a step as long as the gap
// between two air readings), so it is asked twice per round, the pedal and the throttle once.
Pid Plan::fastExtra(uint32_t nowMs) {
    for (int j = 0; j < 4; ++j) {
        const int which = (fastExtra_ + j) % 4;
        Pid p = Pid::Throttle;
        if (which == 0) p = blocked(Pid::PedalD, nowMs) ? Pid::PedalE : Pid::PedalD;
        else if (which != 2) p = blocked(Pid::Maf, nowMs) ? Pid::Map : Pid::Maf;
        if (!blocked(p, nowMs)) {
            fastExtra_ = (uint8_t)((which + 1) % 4);
            return p;
        }
    }
    return Pid::COUNT;
}

Pid Plan::next(uint32_t nowMs) {
    if (crank_) return crankN_++ % 10 == 0 ? Pid::Rpm : Pid::Battery;
    if (batteryNext_) {
        batteryNext_ = false;
        return Pid::Battery;
    }
    // the coolant's turn, every COOLANT_MS (the City has it only as the extended 67): an overheating engine must not
    // wait a whole slow round, and its reading is allowed to go stale sooner (STALE_COOLANT_MS)
    {
        const Pid c = blocked(Pid::Coolant, nowMs) ? Pid::CoolantX : Pid::Coolant;
        if (!blocked(c, nowMs) && (!coolantAsked_ || nowMs - coolantAt_ >= COOLANT_MS)) {
            coolantAsked_ = true;
            coolantAt_ = nowMs;
            return c;
        }
    }
    // the load's turn, every LOAD_MS (after the coolant's, when both are due: the next request takes it)
    if (!blocked(Pid::Load, nowMs) && (!loadAsked_ || nowMs - loadAt_ >= LOAD_MS)) {
        loadAsked_ = true;
        loadAt_ = nowMs;
        return Pid::Load;
    }
    if (!started_ || nowMs - lastSlowMs_ >= SLOW_MS) {   // a slow value's turn
        started_ = true;
        lastSlowMs_ = nowMs;
        for (int k = 0; k < SLOW_N; ++k) {
            obd::Pid p = SLOW[(slowNext_ + k) % SLOW_N];
            // no standard intake (the City): its extended reading (68) instead
            if (p == Pid::Intake && blocked(p, nowMs)) p = Pid::IntakeX;
            if (!blocked(p, nowMs)) {
                slowNext_ = (uint8_t)((slowNext_ + k + 1) % SLOW_N);
                return p;
            }
        }
    }
    for (int k = 0; k < 3; ++k) {                        // RPM, speed, one extra
        const uint8_t step = fastStep_;
        fastStep_ = (uint8_t)((fastStep_ + 1) % 3);
        const Pid p = step == 0 ? Pid::Rpm : step == 1 ? Pid::Speed : fastExtra(nowMs);
        if (p != Pid::COUNT && !blocked(p, nowMs)) return p;
    }
    return Pid::Battery;   // everything else unsupported: the adapter's own reading
}

void Plan::done(obd::Pid p, obd::Reply r, uint32_t nowMs) {
    if (r == obd::Reply::NoData && p == obd::Pid::Coolant) coolantAsked_ = false;   // no 05 (the City): the 67 goes next, not in 6 s
    if (r == obd::Reply::NoData && p != obd::Pid::Rpm) {   // RPM's NO DATA: engine off, ask again
        noData_[(int)p] = true;
        noDataAt_[(int)p] = nowMs;
    } else if (r == obd::Reply::Ok) {
        noData_[(int)p] = false;
    }
}

Link Health::reply(obd::Pid p, obd::Reply r) {
    if (r == obd::Reply::Error) {
        ++errors_;
        return state_;
    }
    errors_ = 0;                                         // the adapter answered
    if (r == obd::Reply::NoEngine || (r == obd::Reply::NoData && p == obd::Pid::Rpm))
        state_ = Link::NoEngine;
    else if (r == obd::Reply::Ok && p != obd::Pid::Battery)
        state_ = Link::Live;
    return state_;
}

bool Hold::update(bool live, uint32_t nowMs) {
    if (live) {
        shown_ = true;
        lastLiveMs_ = nowMs;
    } else if (shown_ && nowMs - lastLiveMs_ > HOLD_MS) {
        shown_ = false;
    }
    return shown_;
}


uint32_t staleAfterMs(Pid p) {
    if (isFast(p)) return STALE_FAST_MS;
    if (p == Pid::Coolant || p == Pid::CoolantX) return STALE_COOLANT_MS;
    return p == Pid::Load ? STALE_LOAD_MS : STALE_SLOW_MS;
}

bool batteryWarn(float volts, bool engineRunning) { return volts < (engineRunning ? 12.0f : 12.2f); }
bool coolantWarn(float c) { return c > 105.0f; }
// 85 % as 17/20: 0.85f isn't exact, and a 32-bit x86 build keeps the excess past the boundary
bool rpmWarn(float rpm, float redline) { return rpm * 20.0f >= redline * 17.0f; }

float frac(float v, float lo, float hi) {
    if (!(hi > lo)) return 0.0f;
    const float f = (v - lo) / (hi - lo);
    return f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
}
}
