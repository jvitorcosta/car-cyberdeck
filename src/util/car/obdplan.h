#pragma once
#include <cstdint>
#include "obd.h"
// The yellow deck's OBD polling: which request goes next, whether the adapter is still there, when
// the gauges show, and the bars' colours. PURE, host-tested.
// Spec: docs/superpowers/specs/2026-10-28-car-health-check-design.md
namespace obdplan {
constexpr uint32_t SLOW_MS = 2000;     // one slow value per this long; RPM and speed otherwise
constexpr uint32_t COOLANT_MS = 6000;  // the coolant on its own turn, this often (else it would wait a whole slow round)
constexpr uint32_t LOAD_MS = 3000;     // the engine load on its own turn: it moves with the pedal and is on screen
constexpr uint32_t RETRY_MS = 30000;   // a PID the car doesn't support is asked again after this
                                       // (never RPM: its NO DATA means the engine is off)
constexpr uint32_t HOLD_MS = 5000;     // the gauges stay this long after the link leaves Live
constexpr uint32_t CODES_MS = 300000;  // trouble codes (03 / 07) are read this often
constexpr int LOST_AFTER = 3;          // failed requests in a row: the adapter is gone

enum class Link : uint8_t { Off, Connecting, NoEngine, Live };

// The request order. Fast, repeating: RPM, speed, then one of pedal (D, else E), throttle, air
// (MAF, else MAP) in turn, the air twice a round (pedal, air, throttle, air: the trip's fuel needs it); the coolant every
// COOLANT_MS, the load every LOAD_MS; one slow value (battery, fuel, intake, ethanol, fuel
// system, short and long fuel trim, module voltage, code count / lamp status, commanded lambda) every SLOW_MS. What the car's scan says it lacks is never asked (the adapter's battery
// always is); before setSupported() everything counts as supported.
class Plan {
public:
    obd::Pid next(uint32_t nowMs);
    void done(obd::Pid p, obd::Reply r, uint32_t nowMs);
    void setSupported(const uint32_t bits[4]);
    // The trouble codes (03 and 07) are not a Pid: the caller asks codesDue() between requests.
    // True at the first call after setSupported(), then CODES_MS after each codesDone().
    bool codesDue(uint32_t nowMs) const;
    void codesDone(uint32_t nowMs);
    // Waiting for the engine to start: only the battery (9 in 10) and RPM (first, then every 10th),
    // for the crank dip. Leaving it asks the battery once more straight away (the last reading is
    // the crank's, not the charging voltage).
    void crankWatch(bool on) {
        if (crank_ && !on) batteryNext_ = true;
        crank_ = on;
    }
private:
    bool blocked(obd::Pid p, uint32_t nowMs) const;   // unsupported, or backing off after NO DATA
    obd::Pid fastExtra(uint32_t nowMs);              // pedal / throttle / air in turn; COUNT if none
    bool started_ = false, crank_ = false, batteryNext_ = false, codesFirst_ = false, codesRead_ = false;
    uint32_t codesAt_ = 0;
    uint8_t slowNext_ = 0, fastStep_ = 0, fastExtra_ = 0, crankN_ = 0;
    bool coolantAsked_ = false, loadAsked_ = false;
    uint32_t coolantAt_ = 0, loadAt_ = 0;
    uint32_t lastSlowMs_ = 0;
    uint32_t supported_[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
    bool noData_[(int)obd::Pid::COUNT] = {};
    uint32_t noDataAt_[(int)obd::Pid::COUNT] = {};
};

constexpr uint32_t STALE_FAST_MS = 3000, STALE_SLOW_MS = 45000, STALE_COOLANT_MS = 20000, STALE_LOAD_MS = 9000;
// How old a reading may be before it's drawn as stale: STALE_FAST_MS for the fast set (RPM, speed,
// pedal, throttle, MAF/MAP), STALE_LOAD_MS for the load (read every LOAD_MS: two reads may fail before it blanks), STALE_COOLANT_MS for the coolant (read every COOLANT_MS: three reads may fail before it
// blanks), STALE_SLOW_MS for the slow ones (read only every ~20 s: a stalled ask or a trouble-code read fits in the slack).
uint32_t staleAfterMs(obd::Pid p);
// Warnings, drawn inverted: battery under 12.0 V with the engine running (Honda smart charging idles
// at ~12.3-12.8 V with a full battery, so 13 V would cry wolf; the car test 2026-10-19) or under
// 12.2 V with it off; coolant over 105 C; RPM from 85 % of the redline.
bool batteryWarn(float volts, bool engineRunning);
bool coolantWarn(float c);
bool rpmWarn(float rpm, float redline);

// The link's state from each reply to request p. Live only from a mode 01 value: the adapter
// reads the battery (ATRV) with the ignition off too. NoEngine from NoEngine, and from NO DATA
// on RPM (mandatory on every OBD-II car: no answer means the engine isn't on). NO DATA on another
// PID only means unsupported. Error: counted; LOST_AFTER in a row and lost() is true (the state
// stays as it was).
class Health {
public:
    Link reply(obd::Pid p, obd::Reply r);
    bool lost() const { return errors_ >= LOST_AFTER; }
    Link state() const { return state_; }
private:
    Link state_ = Link::Connecting;
    int errors_ = 0;
};

// Gauges on screen: at once when live, until live has been false for HOLD_MS.
class Hold {
public:
    bool update(bool live, uint32_t nowMs);
private:
    bool shown_ = false;
    uint32_t lastLiveMs_ = 0;
};

float frac(float v, float lo, float hi);  // clamped to 0..1; 0 for an empty range
}
