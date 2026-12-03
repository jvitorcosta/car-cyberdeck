#pragma once
#include <cstdint>
// The gauge cluster's fuel economy (spec 2026-10-19-gauge-cluster "Derived values"): fuel burnt
// from the engine's air, km/l now, the trip average and km left. Air comes from the MAF, or by
// speed-density from manifold pressure, RPM and intake temperature; the stoichiometric ratio and
// density follow the ethanol blend (Brazilian pump gasoline is E30). Fuel cut (coasting off the
// pedal) burns nothing. NAN means "unknown" in and out. PURE, host-tested.
namespace fueleco {
struct Car { float displacementL, ve, tankL, ethanolPct; };   // the City: 1.497, 0.85, 44, 30

// Air mass flow, g/s: maf when it's a reading (>= 0), else speed-density; NAN without either.
float airGs(float maf, float mapKpa, float rpm, float intakeC, const Car& c);
float afr(float ethanolPct);             // stoichiometric for the blend (by mass): 14.7 .. 9.0
float densityKgL(float ethanolPct);      // blend density: 0.745 .. 0.789
// Fuel burnt, L/h: air / (stoichiometric ratio x lambda). lambda is the ECU's commanded equivalence ratio (PID 44):
// < 1 rich (more fuel for the same air), 1 stoichiometric (the default, and what a car without PID 44 gets).
float litresPerHour(float airGs, float ethanolPct, float lambda = 1.0f);
// lambda when it is a plausible running mixture (LAMBDA_MIN..LAMBDA_MAX), else 1.0: NAN (not read), 0 and the
// top of the J1979 scale (2.0: assumed for fuel cut, not yet seen on the City) never scale the fuel.
constexpr float LAMBDA_MIN = 0.6f, LAMBDA_MAX = 1.6f;
float lambdaOrStoich(float lambda);
// The trip's lambda: PID 44 is read only every ~20 s, so one reading caught mid-pull must not scale the next 20 s
// of cruise. A running mean (weight WEIGHT per reading, about the last 5) of the plausible readings; 1.0 until the
// first, which is taken as it is. Off-scale readings are skipped; lean ones count as 1.0 (never an under-count).
class LambdaMean {
public:
    void add(float lambda);
    float value() const { return mean_; }
    static constexpr float WEIGHT = 0.2f;
private:
    bool any_ = false;
    float mean_ = 1.0f;
};
// Coasting fuel cut: the pedal released (else the throttle, when there's no pedal reading), over
// 1200 RPM and 20 km/h. A fresh fuel-system status (PID 03) only confirms it (bit "4" = open loop:
// decel fuel cut, but also full-load enrichment, so it can't decide alone); a stale one is ignored.
bool fuelCut(float pedalPct, float throttlePct, float rpm, float speedKmh, float fuelSys, bool fuelSysFresh);

class Trip {
public:
    // One step at nowMs: speed km/h, air g/s (NAN = unknown), fuelCut (no fuel burnt), the
    // blend's ethanol %, the commanded lambda (lambdaOrStoich). Steps longer than MAX_STEP_MS count as MAX_STEP_MS (a Bluetooth stall); the air flow
    // is read every 1-3 s, and every second of the gap between two readings burns fuel and covers road, so a normal gap
    // must never be cut.
    void step(uint32_t nowMs, float speedKmh, float airGs, bool fuelCut, float ethanolPct, float lambda = 1.0f);
    float nowKmL() const { return now_; }   // smoothed; NAN below MIN_KMH or without air; 99.9 cap
    float avgKmL() const;                   // NAN until some fuel has been counted
    float kmLeft(float fuelPct, const Car& c) const;   // NAN under MIN_KM or without a fuel level
    float km() const { return km_; }
    float litres() const { return litres_; }   // burnt so far: what the fuel book is charged at trip end
    static constexpr uint32_t MAX_STEP_MS = 5000;
    static constexpr float MIN_KMH = 3.0f, MIN_KM = 2.0f, CAP = 99.9f, SMOOTH_S = 1.5f;
private:
    bool started_ = false;
    uint32_t lastMs_ = 0;
    float km_ = 0.0f, litres_ = 0.0f, now_ = __builtin_nanf("");
};
}
