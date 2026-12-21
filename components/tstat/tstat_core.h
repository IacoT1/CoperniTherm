// =============================================================================
//  Smart Thermostat - control core
//  ---------------------------------------------------------------------------
//  Pure C++ (no ESPHome / ESP-IDF dependency) so it can be unit-tested on a PC.
//  Contains:
//    * Sources     - SHT3x / MQTT sample store, freshness check, MQTT->SHT3x
//                    automatic fallback, calibration offsets
//    * Pid         - PID with derivative-on-measurement, filtered D term and
//                    anti-windup (conditional integration + clamp 0..1)
//    * AutoTune    - relay (Astrom-Hagglund) auto-tuner with ZN / Tyreus-Luyben /
//                    no-overshoot tuning rules
//    * Controller  - hysteresis or PID control, heating or cooling, time-
//                    proportioning relay for PID, modulating outputs
//                    (OpenTherm, radiator valve) with a relay threshold, minimum
//                    ON / OFF times, fail-safe (outputs forced OFF on any fault)
//    * led_color() - diagnostic colour of the on-board WS2812 LED
// =============================================================================
#pragma once

#include <algorithm>
#include <cctype>
#include <utility>
#include <cmath>
#include <functional>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace tstat {

// ----------------------------------------------------------------- enums ----
enum Direction : uint8_t { DIR_HEAT = 0, DIR_COOL = 1 };
enum Algorithm : uint8_t { ALGO_HYSTERESIS = 0, ALGO_PID = 1 };
enum SourcePref : uint8_t { SRC_SHT3X = 0, SRC_MQTT = 1, SRC_ECOWITT = 2 };  // SHT3x = local ENV III
enum ActiveSource : uint8_t {
  ACTIVE_NONE = 0,
  ACTIVE_SHT3X = 1,           // local ENV III (SHT30 + QMP6988)
  ACTIVE_MQTT = 2,            // MQTT JSON sensor
  ACTIVE_SHT3X_FALLBACK = 3,  // remote source selected but timed out -> ENV III
  ACTIVE_ECOWITT = 4,         // Ecowitt gateway via MQTT
};
// origin / kind of the pressure in use (informative)
enum PressureSource : uint8_t {
  PRES_NONE = 0,
  PRES_LOCAL = 1,          // QMP6988, absolute (station) pressure
  PRES_LOCAL_SEA = 2,      // QMP6988 reduced to sea level (altitude)
  PRES_MQTT = 3,           // MQTT JSON, as received
  PRES_MQTT_SEA = 4,       // MQTT JSON reduced to sea level (altitude)
  PRES_ECOWITT_REL = 5,    // Ecowitt baromrelin (sea level, gateway calibration)
  PRES_ECOWITT_ABS = 6,    // Ecowitt baromabsin (station)
};
inline const char *pressure_source_text(PressureSource s) {
  switch (s) {
    case PRES_LOCAL: return "ENV III, absolute";
    case PRES_LOCAL_SEA: return "ENV III, sea level (altitude)";
    case PRES_MQTT: return "MQTT, as received";
    case PRES_MQTT_SEA: return "MQTT, sea level (altitude)";
    case PRES_ECOWITT_REL: return "Ecowitt, relative";
    case PRES_ECOWITT_ABS: return "Ecowitt, absolute";
    default: return "None";
  }
}
// text for the "Pressure source" entity: the altitude is shown when it is used,
// so that a sea-level switch with altitude 0 m (no reduction) is evident
inline std::string pressure_source_label(PressureSource s, float altitude_m) {
  std::string t = pressure_source_text(s);
  if (s == PRES_LOCAL_SEA || s == PRES_MQTT_SEA) {
    const size_t k = t.find(" (altitude)");
    if (k != std::string::npos) t.erase(k);
    char buf[48];
    if (std::isnan(altitude_m) || altitude_m == 0.0f)
      snprintf(buf, sizeof(buf), " (altitude 0 m: not reduced)");
    else
      snprintf(buf, sizeof(buf), " (%.0f m)", altitude_m);
    t += buf;
  }
  return t;
}
inline const char *pressure_source_key(PressureSource s) {
  switch (s) {
    case PRES_LOCAL: return "local_absolute";
    case PRES_LOCAL_SEA: return "local_sea_level";
    case PRES_MQTT: return "mqtt";
    case PRES_MQTT_SEA: return "mqtt_sea_level";
    case PRES_ECOWITT_REL: return "ecowitt_relative";
    case PRES_ECOWITT_ABS: return "ecowitt_absolute";
    default: return "none";
  }
}
enum TuneRule : uint8_t { RULE_ZIEGLER_NICHOLS = 0, RULE_TYREUS_LUYBEN = 1, RULE_NO_OVERSHOOT = 2 };
enum TuneState : uint8_t { TUNE_IDLE = 0, TUNE_RUNNING = 1, TUNE_DONE = 2, TUNE_FAILED = 3 };
enum Status : uint8_t {
  ST_STARTING = 0,
  ST_OFF,
  ST_IDLE,
  ST_HEATING,
  ST_COOLING,
  ST_WAITING,
  ST_FAULT,
  ST_AUTOTUNE,
  ST_OVERHEAT,
  ST_VALVES,  // zone control: a zone asks for heat, its valve is still opening
};

inline const char *status_text(Status s) {
  switch (s) {
    case ST_STARTING: return "Starting";
    case ST_OFF: return "Off";
    case ST_IDLE: return "Idle";
    case ST_HEATING: return "Heating";
    case ST_COOLING: return "Cooling";
    case ST_WAITING: return "Waiting (anti short-cycle)";
    case ST_FAULT: return "Sensor fault";
    case ST_AUTOTUNE: return "Autotuning";
    case ST_OVERHEAT: return "Overheat protection";
    case ST_VALVES: return "Waiting for the zone valves";
  }
  return "Unknown";
}
inline const char *status_key(Status s) {
  switch (s) {
    case ST_STARTING: return "starting";
    case ST_OFF: return "off";
    case ST_IDLE: return "idle";
    case ST_HEATING: return "heating";
    case ST_COOLING: return "cooling";
    case ST_WAITING: return "waiting";
    case ST_FAULT: return "fault";
    case ST_AUTOTUNE: return "autotune";
    case ST_OVERHEAT: return "overheat";
    case ST_VALVES: return "valves";
  }
  return "unknown";
}
inline const char *source_text(ActiveSource s) {
  switch (s) {
    case ACTIVE_SHT3X: return "ENV III";
    case ACTIVE_MQTT: return "MQTT";
    case ACTIVE_SHT3X_FALLBACK: return "ENV III (fallback)";
    case ACTIVE_ECOWITT: return "Ecowitt";
    default: return "None";
  }
}
inline const char *source_key(ActiveSource s) {
  switch (s) {
    case ACTIVE_SHT3X: return "sht3x";
    case ACTIVE_MQTT: return "mqtt";
    case ACTIVE_SHT3X_FALLBACK: return "sht3x_fallback";
    case ACTIVE_ECOWITT: return "ecowitt";
    default: return "none";
  }
}

inline const char *source_pref_key(int p) {
  switch (p) {
    case SRC_MQTT: return "mqtt";
    case SRC_ECOWITT: return "ecowitt";
    default: return "sht3x";
  }
}
// key names of the "Ecowitt sensor" select options (0 = gateway, 1..8 = CH1..CH8, 9 = outdoor,
// 10..17 = temperature-only sensors WN34, CH1..CH8)
inline const char *ecowitt_sensor_key(int i) {
  static const char *const k[] = {"gateway", "ch1",    "ch2",    "ch3",    "ch4",    "ch5",    "ch6",    "ch7",    "ch8",
                                  "outdoor", "tf_ch1", "tf_ch2", "tf_ch3", "tf_ch4", "tf_ch5", "tf_ch6", "tf_ch7", "tf_ch8"};
  return (i >= 0 && i <= 17) ? k[i] : "gateway";
}

template<typename T> inline T clampv(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Milliseconds from t to now; 0 when t is later than now.  Time stamps are
// often taken with millis() | 1 (0 = never) or in a callback that runs after
// `now` was read, so t can be 1 ms or a few ms ahead of now: a plain unsigned
// now - t would then be about 49 days (a false timeout, a stale reading, a
// stall that is not there).
inline uint32_t elapsed_ms(uint32_t now, uint32_t t) { return (int32_t) (now - t) > 0 ? now - t : 0; }

// --------------------------------------------------------------- Sources ----
struct Sample {
  float v = NAN;
  uint32_t t = 0;
  bool has = false;
  void set(float value, uint32_t now) {
    if (std::isnan(value)) return;  // a NaN never refreshes a sample
    v = value;
    t = now;
    has = true;
  }
  bool fresh(uint32_t now, uint32_t max_age_ms) const { return has && elapsed_ms(now, t) <= max_age_ms; }
};

inline bool plausible_temperature(float t) { return !std::isnan(t) && t > -40.0f && t < 125.0f; }
inline bool plausible_humidity(float h) { return !std::isnan(h) && h >= 0.0f && h <= 100.0f; }
inline bool plausible_pressure(float p) { return !std::isnan(p) && p >= 300.0f && p <= 1100.0f; }  // hPa

// Station (absolute) pressure -> sea-level pressure, international standard
// atmosphere: p0 = p * (1 - 0.0065 h / 288.15) ^ -5.25588   (h in metres)
inline float sea_level_pressure(float p, float altitude_m) {
  if (std::isnan(p) || std::isnan(altitude_m) || altitude_m == 0.0f) return p;
  const float k = 1.0f - 0.0065f * altitude_m / 288.15f;
  if (k <= 0.0f) return p;
  return p * std::pow(k, -5.25588f);
}

struct SourceResult {
  ActiveSource src = ACTIVE_NONE;
  float temperature = NAN;
  float humidity = NAN;
  float pressure = NAN;  // hPa, informative only (not used for control)
  bool pressure_sea_level = false;  // pressure reduced to sea level
  PressureSource pressure_src = PRES_NONE;
};

struct SourceConfig {
  SourcePref pref = SRC_SHT3X;
  uint32_t mqtt_timeout_ms = 120000;
  uint32_t sht_timeout_ms = 35000;
  float sht_t_off = 0, sht_h_off = 0, mqtt_t_off = 0, mqtt_h_off = 0;
  float altitude_m = 0;            // installation altitude for sea-level reduction
  bool sea_level_local = false;    // reduce the QMP6988 (station) pressure to sea level
  bool sea_level_mqtt = false;     // reduce the MQTT pressure to sea level
  bool ecowitt_relative = true;    // Ecowitt pressure is the relative (sea-level) value
};

class Sources {
 public:
  Sample sht_t, sht_h, mqtt_t, mqtt_h;
  Sample local_p, mqtt_p;  // QMP6988 (ENV III) and MQTT pressure
  Sample eco_t, eco_h, eco_p_rel, eco_p_abs;  // Ecowitt gateway (already converted to degC / % / hPa)

  void sht_temperature(float v, uint32_t now) {
    if (plausible_temperature(v)) sht_t.set(v, now);
  }
  void sht_humidity(float v, uint32_t now) {
    if (plausible_humidity(v)) sht_h.set(v, now);
  }
  void local_pressure(float v, uint32_t now) {
    if (plausible_pressure(v)) local_p.set(v, now);
  }
  // returns false when the temperature is missing / implausible
  // (humidity and pressure are optional in the MQTT payload)
  bool mqtt_reading(float t, float h, float p, uint32_t now) {
    if (!plausible_temperature(t)) return false;
    mqtt_t.set(t, now);
    if (plausible_humidity(h)) mqtt_h.set(h, now);
    if (plausible_pressure(p)) mqtt_p.set(p, now);
    return true;
  }
  // both Ecowitt pressures are kept: the relative / absolute choice applies at once
  bool ecowitt_reading(float t, float h, float p_rel, float p_abs, uint32_t now) {
    if (!plausible_temperature(t)) return false;
    eco_t.set(t, now);
    if (plausible_humidity(h)) eco_h.set(h, now);
    if (plausible_pressure(p_rel)) eco_p_rel.set(p_rel, now);
    if (plausible_pressure(p_abs)) eco_p_abs.set(p_abs, now);
    return true;
  }
  // last Ecowitt pressure of the requested kind (NAN if never received)
  float ecowitt_pressure(bool relative) const {
    const Sample &s = relative ? eco_p_rel : eco_p_abs;
    return s.has ? s.v : NAN;
  }

  SourceResult select(uint32_t now, const SourceConfig &c) const {
    SourceResult r;
    const bool sht_ok = sht_t.fresh(now, c.sht_timeout_ms);
    const bool sht_h_ok = sht_h.fresh(now, c.sht_timeout_ms);
    const bool mq_ok = mqtt_t.fresh(now, c.mqtt_timeout_ms);
    const bool mq_h_ok = mqtt_h.fresh(now, c.mqtt_timeout_ms);
    const bool eco_ok = eco_t.fresh(now, c.mqtt_timeout_ms);
    const bool eco_h_ok = eco_h.fresh(now, c.mqtt_timeout_ms);
    if (c.pref == SRC_MQTT && mq_ok) {
      r.src = ACTIVE_MQTT;
      r.temperature = mqtt_t.v + c.mqtt_t_off;
      if (mq_h_ok)
        r.humidity = mqtt_h.v + c.mqtt_h_off;
      else if (sht_h_ok)
        r.humidity = sht_h.v + c.sht_h_off;
    } else if (c.pref == SRC_ECOWITT && eco_ok) {
      // remote sensors share the MQTT calibration offsets
      r.src = ACTIVE_ECOWITT;
      r.temperature = eco_t.v + c.mqtt_t_off;
      if (eco_h_ok)
        r.humidity = eco_h.v + c.mqtt_h_off;
      else if (sht_h_ok)
        r.humidity = sht_h.v + c.sht_h_off;
    } else if (sht_ok) {
      r.src = (c.pref == SRC_SHT3X) ? ACTIVE_SHT3X : ACTIVE_SHT3X_FALLBACK;
      r.temperature = sht_t.v + c.sht_t_off;
      if (sht_h_ok) r.humidity = sht_h.v + c.sht_h_off;
    }
    if (!std::isnan(r.humidity)) r.humidity = clampv(r.humidity, 0.0f, 100.0f);
    // pressure follows the active source like humidity: MQTT value while the MQTT
    // sensor is in use (if it sends one), otherwise the local QMP6988
    const Sample &eco_p = c.ecowitt_relative ? eco_p_rel : eco_p_abs;
    if (r.src == ACTIVE_MQTT && mqtt_p.fresh(now, c.mqtt_timeout_ms)) {
      r.pressure = c.sea_level_mqtt ? sea_level_pressure(mqtt_p.v, c.altitude_m) : mqtt_p.v;
      r.pressure_sea_level = c.sea_level_mqtt;
      r.pressure_src = c.sea_level_mqtt ? PRES_MQTT_SEA : PRES_MQTT;
    } else if (r.src == ACTIVE_ECOWITT && eco_p.fresh(now, c.mqtt_timeout_ms)) {
      // Ecowitt: the gateway sends both values, the selection picks one
      r.pressure = eco_p.v;
      r.pressure_sea_level = c.ecowitt_relative;
      r.pressure_src = c.ecowitt_relative ? PRES_ECOWITT_REL : PRES_ECOWITT_ABS;
    } else if (local_p.fresh(now, c.sht_timeout_ms)) {
      // local ENV III: also used when the remote source sends no pressure
      r.pressure = c.sea_level_local ? sea_level_pressure(local_p.v, c.altitude_m) : local_p.v;
      r.pressure_sea_level = c.sea_level_local;
      r.pressure_src = c.sea_level_local ? PRES_LOCAL_SEA : PRES_LOCAL;
    }
    return r;
  }
};

// ------------------------------------------------------------------- PID ----
// Output range 0..1 (fraction of the time-proportioning cycle).
// Units (same as the ESPHome PID climate): Kp [1/degC], Ki [1/(degC*s)], Kd [s/degC]
class Pid {
 public:
  float kp = 0.5f, ki = 0.0005f, kd = 0.0f;

  void reset() {
    integral_ = 0;
    d_filt_ = 0;
    has_last_ = false;
    p_ = i_ = d_ = out_ = 0;
  }
  // sign = +1 heating, -1 cooling
  float update(float sp, float pv, float dt_s, float sign) {
    const float e = sign * (sp - pv);
    const float y = sign * pv;  // oriented process value: more output -> y rises
    // derivative on measurement, low-pass filtered (tau = Td/8, bounded)
    float dy = 0;
    if (has_last_ && dt_s > 0) {
      const float raw = (y - last_y_) / dt_s;
      float td = kp > 1e-6f ? kd / kp : 0.0f;
      float tau = clampv(td / 8.0f, 2.0f * dt_s, 300.0f);
      const float a = dt_s / (tau + dt_s);
      d_filt_ += a * (raw - d_filt_);
      dy = d_filt_;
    }
    last_y_ = y;
    has_last_ = true;

    p_ = kp * e;
    d_ = -kd * dy;
    float i_new = clampv(integral_ + ki * e * dt_s, 0.0f, 1.0f);
    const float u_new = p_ + i_new + d_;
    // conditional integration: never wind further into saturation
    const bool sat_high = (u_new > 1.0f && e > 0);
    const bool sat_low = (u_new < 0.0f && e < 0);
    if (!sat_high && !sat_low) integral_ = i_new;
    i_ = integral_;
    out_ = clampv(p_ + integral_ + d_, 0.0f, 1.0f);
    return out_;
  }
  float output() const { return out_; }
  float p_term() const { return p_; }
  float i_term() const { return i_; }
  float d_term() const { return d_; }

 protected:
  float integral_ = 0, d_filt_ = 0, last_y_ = 0;
  bool has_last_ = false;
  float p_ = 0, i_ = 0, d_ = 0, out_ = 0;
};

// -------------------------------------------------------------- AutoTune ----
// Relay feedback test: the relay is switched ON when the (oriented) error is
// above +noiseband and OFF when below -noiseband.  The ultimate gain Ku and the
// ultimate period Pu are obtained from the resulting limit cycle.
//  * cycles: number of complete cycles averaged for the result (1..5); one
//    more cycle is run first and discarded (transient)
//  * rise / fall limits: longest wait for the temperature to rise above
//    setpoint + band, or to fall below setpoint - band (1..24 h each);
//    the test fails if a phase takes longer
//  * if the oscillation is not regular (period and amplitude within 25 %),
//    the result is taken anyway after 2 x cycles + 4 cycles
class AutoTune {
 public:
  static constexpr int N = 8;  // ring buffer depth (>= max cycles + 1)
  static constexpr int MAX_CYCLES = 5;
  static constexpr uint32_t HOUR_MS = 3600UL * 1000UL;

  TuneState state = TUNE_IDLE;
  float kp = 0, ki = 0, kd = 0, ku = 0, pu_s = 0, amplitude = 0;
  char message[160] = "Idle";

  bool running() const { return state == TUNE_RUNNING; }
  int cycles() const { return n_on_ > 0 ? n_on_ - 1 : 0; }

  void start(uint32_t now, float setpoint, float sign, float noiseband, TuneRule rule, uint32_t rise_ms = 4 * HOUR_MS,
             uint32_t fall_ms = 4 * HOUR_MS, int cycles = 3) {
    state = TUNE_RUNNING;
    sp_ = setpoint;
    sign_ = sign;
    nb_ = std::max(0.02f, noiseband);
    rule_ = rule;
    rise_ms_ = clampv<uint32_t>(rise_ms, HOUR_MS, 24 * HOUR_MS);
    fall_ms_ = clampv<uint32_t>(fall_ms, HOUR_MS, 24 * HOUR_MS);
    cycles_ = clampv(cycles, 1, MAX_CYCLES);
    t0_ = last_switch_ = now;
    first_ = true;
    n_max_ = n_min_ = n_on_ = 0;
    std::snprintf(message, sizeof(message), "Running: waiting for first cycle");
  }
  void abort(const char *why) {
    if (state != TUNE_RUNNING) return;
    state = TUNE_FAILED;
    std::snprintf(message, sizeof(message), "Failed: %s", why);
  }
  void reject(const char *why) {
    state = TUNE_FAILED;
    std::snprintf(message, sizeof(message), "Failed: %s", why);
  }
  void clear() {
    state = TUNE_IDLE;
    std::snprintf(message, sizeof(message), "Idle");
  }
  float setpoint() const { return sp_; }

  // returns the relay request for this step
  bool step(uint32_t now, float pv) {
    if (state != TUNE_RUNNING) return false;
    const float y = sign_ * pv, ysp = sign_ * sp_, e = ysp - y;
    if (first_) {
      first_ = false;
      on_ = e > 0;
      extreme_ = y;
      last_switch_ = now;
      return on_;
    }
    if (on_) {
      extreme_ = std::min(extreme_, y);
      if (e < -nb_) {
        push_(mins_, n_min_, extreme_);
        on_ = false;
        extreme_ = y;
        last_switch_ = now;
      }
    } else {
      extreme_ = std::max(extreme_, y);
      if (e > nb_) {
        push_(maxs_, n_max_, extreme_);
        pushu_(on_t_, n_on_, now);
        on_ = true;
        extreme_ = y;
        last_switch_ = now;
        evaluate_();
      }
    }
    if (state == TUNE_RUNNING) {
      // relay ON heats (heating) or cools (cooling): which way the temperature should go now
      const bool rising = on_ == (sign_ > 0);
      const uint32_t limit = rising ? rise_ms_ : fall_ms_;
      if (elapsed_ms(now, last_switch_) > limit) {
        state = TUNE_FAILED;
        std::snprintf(message, sizeof(message), "Failed: temperature did not %s within %u h (relay %s)",
                      rising ? "rise above setpoint + band" : "fall below setpoint - band", (unsigned) (limit / HOUR_MS),
                      on_ ? "ON" : "OFF");
      } else if (n_on_ < 2) {
        std::snprintf(message, sizeof(message), "Running: approaching setpoint (%s)", on_ ? "relay ON" : "relay OFF");
      }
    }
    return state == TUNE_RUNNING ? on_ : false;
  }

 protected:
  float sp_ = 20, sign_ = 1, nb_ = 0.2f;
  TuneRule rule_ = RULE_TYREUS_LUYBEN;
  uint32_t rise_ms_ = 4 * HOUR_MS, fall_ms_ = 4 * HOUR_MS;
  int cycles_ = 3;
  uint32_t t0_ = 0, last_switch_ = 0;
  bool first_ = true, on_ = false;
  float extreme_ = 0;
  float maxs_[N] = {}, mins_[N] = {};
  uint32_t on_t_[N] = {};
  int n_max_ = 0, n_min_ = 0, n_on_ = 0;

  static void push_(float *buf, int &n, float v) {
    buf[n % N] = v;
    n++;
  }
  static void pushu_(uint32_t *buf, int &n, uint32_t v) {
    buf[n % N] = v;
    n++;
  }
  // i = 0 -> most recent
  static float last_(const float *buf, int n, int i) { return buf[(n - 1 - i) % N]; }
  static uint32_t lastu_(const uint32_t *buf, int n, int i) { return buf[(n - 1 - i) % N]; }

  void evaluate_() {
    const int cyc = n_on_ - 1;  // complete periods measured
    if (cyc < 1) return;
    const int m = cycles_, need = m + 1;  // the first period is a transient
    std::snprintf(message, sizeof(message), "Running: cycle %d of %d measured", cyc, need);
    if (n_on_ < need + 1 || n_max_ < need || n_min_ < need) return;
    float amax = 0, amin = 0, per = 0, pmin = 1e30f, pmax = 0, kmin = 1e30f, kmax = 0;
    for (int i = 0; i < m; i++) {
      const float mx = last_(maxs_, n_max_, i), mn = last_(mins_, n_min_, i);
      amax += mx;
      amin += mn;
      const float p = (float) (lastu_(on_t_, n_on_, i) - lastu_(on_t_, n_on_, i + 1)) / 1000.0f;
      per += p;
      pmin = std::min(pmin, p);
      pmax = std::max(pmax, p);
      const float a = (mx - mn) / 2.0f;
      kmin = std::min(kmin, a);
      kmax = std::max(kmax, a);
    }
    amax /= m;
    amin /= m;
    per /= m;
    const float a = (amax - amin) / 2.0f;
    const bool consistent = (pmax - pmin) <= 0.25f * per && (kmax - kmin) <= 0.25f * a;
    if (!consistent && cyc < 2 * m + 4) {
      std::snprintf(message, sizeof(message), "Running: cycle %d (waiting for stable oscillation)", cyc);
      return;
    }
    if (a < 0.01f || per < 10.0f) {
      abort("oscillation too small / too fast");
      return;
    }
    const float d = 0.5f;  // relay output swings 0 <-> 1
    // The oscillation did not go past the switching thresholds (typical of a sensor with
    // 0.1 degC steps): the amplitude measures the band, not the system, and Ku is too low.
    const bool at_band = !(a > nb_ * 1.05f);
    const float a_eff = at_band ? a : std::sqrt(a * a - nb_ * nb_);
    ku = 4.0f * d / (float) (M_PI * a_eff);
    pu_s = per;
    amplitude = a;
    float k, ti, td;
    switch (rule_) {
      case RULE_ZIEGLER_NICHOLS:
        k = 0.6f * ku;
        ti = 0.5f * per;
        td = 0.125f * per;
        break;
      case RULE_NO_OVERSHOOT:
        k = 0.2f * ku;
        ti = 0.5f * per;
        td = per / 3.0f;
        break;
      case RULE_TYREUS_LUYBEN:
      default:
        k = ku / 2.2f;
        ti = 2.2f * per;
        td = per / 6.3f;
        break;
    }
    kp = clampv(k, 0.0f, 100.0f);
    ki = clampv(k / ti, 0.0f, 1.0f);
    kd = clampv(k * td, 0.0f, 10000.0f);
    state = TUNE_DONE;
    if (at_band)
      std::snprintf(message, sizeof(message),
                    "Done: Kp=%.4f Ki=%.6f Kd=%.2f (Ku=%.3f Pu=%.0fs). Amplitude = noise band: Ku underestimated, gains on the safe side",
                    kp, ki, kd, ku, pu_s);
    else
      std::snprintf(message, sizeof(message), "Done: Kp=%.4f Ki=%.6f Kd=%.2f (Ku=%.3f Pu=%.0fs)", kp, ki, kd, ku, pu_s);
  }
};

// ------------------------------------------------------------ Radiator valves ----
// Filled by the valves component (valves.yaml, Shelly BLU TRV over Bluetooth) when it is in the
// firmware; without it everything here stays empty and the thermostat has no valves.
struct ValvesLink {
  std::function<bool()> output;            // the "TRV output" switch
  std::function<void(bool)> set_output;    // from a control profile or MQTT
  std::function<void(bool, float, uint32_t)> drive;  // every control step: output on, opening 0..1, PID cycle
  std::function<std::string()> mqtt;       // the valves, for the MQTT "state" message
  bool present() const { return (bool) output; }
  bool on() const { return output && output(); }
};
inline ValvesLink &valves_link() {
  static ValvesLink v;
  return v;
}

// ------------------------------------------------------------ Controller ----
struct Settings {
  bool enabled = false;
  Direction dir = DIR_HEAT;
  Algorithm algo = ALGO_HYSTERESIS;
  float setpoint = 20.0f;
  float hysteresis = 0.5f;  // total band, centred on the setpoint
  float kp = 0.5f, ki = 0.0005f, kd = 0.0f;
  uint32_t cycle_ms = 600000;  // PID time-proportioning cycle
  uint32_t min_on_ms = 60000;
  uint32_t min_off_ms = 60000;
  bool inhibit = false;  // external protection (e.g. device overheating): relay forced OFF
  int profile = 0;       // control profile: a change resets the algorithms and stops the auto-tune
  // Modulating outputs, together or one at a time: OpenTherm (flow setpoint of the
  // boiler, see flow_setpoint()) and TRV (opening of a radiator valve).  With either
  // of them the algorithm is always the PID and its output is used as it is, not
  // turned into ON / OFF pulses; relay() is then ON from relay_threshold up.
  bool opentherm = false;
  bool trv = false;
  int relay_threshold = 0;  // 0..100 % of PID output; 0 = any request
  bool modulating() const { return opentherm || trv; }
  // Zone control (tstat_zones.h): this thermostat drives the boiler for the
  // rooms, so the output follows the zones besides (or instead of) its own room.
  bool zones = false;
  bool own_room = true;       // the own room counts too; false = no sensor needed here
  bool zone_demand = false;   // at least one zone asks for heat and its valve is open
  bool zone_pending = false;  // a zone asks for heat, its valve is still opening
  float zone_output = 0;      // highest output of the calling zones, 0..1 (OpenTherm flow setpoint)
};

class Controller {
 public:
  static constexpr uint32_t PID_PERIOD_MS = 10000;
  static constexpr uint32_t STARTUP_GRACE_MS = 20000;
  // the relay switches OFF this many points of PID output below the threshold: a sensor
  // with 0.1 degC steps moves the output by a few points at a time
  static constexpr int THRESHOLD_BAND = 5;

  Pid pid;
  AutoTune tune;

  void begin(uint32_t now) {
    boot_ms_ = now;
    relay_.since = boiler_.since = now;  // treat boot as a change (compressor protection)
    cycle_start_ = now;
    begun_ = true;
  }

  // Start the relay auto-tuner.  Returns nullptr on success or an error text.
  const char *start_autotune(uint32_t now, const Settings &s, float noiseband, TuneRule rule, bool temp_valid,
                             uint32_t rise_ms = 4 * AutoTune::HOUR_MS, uint32_t fall_ms = 4 * AutoTune::HOUR_MS,
                             int cycles = 3) {
    if (tune.running()) return "already running";
    if (s.zones) {  // the zones would keep the boiler on: the measured cycles would mean nothing
      tune.reject("not available with zone control");
      return "not available with zone control";
    }
    if (!s.enabled) {
      tune.reject("thermostat is off");
      return "thermostat is off";
    }
    if (!temp_valid) {
      tune.reject("no valid temperature");
      return "no valid temperature";
    }
    tune.start(now, s.setpoint, s.dir == DIR_HEAT ? 1.0f : -1.0f, noiseband, rule, rise_ms, fall_ms, cycles);
    return nullptr;
  }
  void stop_autotune() { tune.abort("cancelled by user"); }

  // Main control step, call every second.
  void tick(uint32_t now, float temp, const Settings &in) {
    if (!begun_) begin(now);
    Settings s = in;
    const bool mod = s.modulating();
    if (mod) s.algo = ALGO_PID;
    const bool own = !s.zones || s.own_room;  // the room of this thermostat counts
    const bool valid = plausible_temperature(temp);
    if (valid) had_valid_ = true;
    // grace period only until the very first valid reading after boot
    starting_ = own && !valid && !had_valid_ && elapsed_ms(now, boot_ms_) < STARTUP_GRACE_MS;
    fault_ = own && !valid && !starting_;
    const float sign = (s.dir == DIR_HEAT) ? 1.0f : -1.0f;

    // ---- configuration changes -> bumpless reset of the algorithms
    if (!init_ || s.dir != last_.dir || s.algo != last_.algo || s.enabled != last_.enabled || s.profile != last_.profile ||
        mod != last_.modulating()) {
      pid.reset();
      pid_first_ = true;
      hyst_ = any_on_ = level_on_ = relay_.on;
      cycle_start_ = now;
      if (init_ && (s.dir != last_.dir)) tune.abort("operating mode changed");
      if (init_ && (s.profile != last_.profile)) tune.abort("control profile changed");
      if (init_ && !s.enabled) tune.abort("thermostat switched off");
    }
    if (tune.running() && std::fabs(s.setpoint - tune.setpoint()) > 0.001f) tune.abort("setpoint changed");
    if (tune.running() && fault_) tune.abort("sensor fault");
    if (tune.running() && s.inhibit) tune.abort("overheat protection");
    if (tune.running() && s.zones) tune.abort("zone control switched on");
    last_ = s;
    init_ = true;

    pid.kp = s.kp;
    pid.ki = s.ki;
    pid.kd = s.kd;

    bool want = false;       // relay, MQTT "relay" topic, request of this zone
    bool want_heat = false;  // OpenTherm: heating enabled
    const bool block = !s.enabled || s.inhibit;
    const bool own_ok = own && valid && !block;
    const bool zone = s.zones && s.zone_demand && !block;
    // no temperature of the own room: OFF at once, unless a zone asks for heat
    const bool force_off = block || (own && !valid && !zone);
    pid_active_ = own && (s.algo == ALGO_PID) && !tune.running();
    if (own_ok) {
      if (tune.running()) {
        want = want_heat = tune.step(now, temp);
      } else if (s.algo == ALGO_HYSTERESIS) {
        const float e = sign * (s.setpoint - temp);
        const float half = std::max(0.05f, s.hysteresis) / 2.0f;
        if (e >= half - 1e-4f)
          hyst_ = true;
        else if (e <= -half + 1e-4f)
          hyst_ = false;
        want = hyst_;
      } else {
        if (pid_first_ || elapsed_ms(now, last_pid_) >= PID_PERIOD_MS) {
          float dt = pid_first_ ? PID_PERIOD_MS / 1000.0f : (float) elapsed_ms(now, last_pid_) / 1000.0f;
          if (dt > 120.0f) dt = PID_PERIOD_MS / 1000.0f;  // after a long pause
          u_ = pid.update(s.setpoint, temp, dt, sign);
          last_pid_ = now;
          pid_first_ = false;
        }
        if (mod) {
          want_heat = any_demand_(u_);
          want = level_demand_(u_, s.relay_threshold);
        } else {
          want = pwm_(now, u_, s);
        }
      }
    } else {
      if (!s.enabled || !own) {
        pid.reset();
        pid_first_ = true;
      }
      u_ = 0;
      hyst_ = any_on_ = level_on_ = false;
    }
    // ---- heat asked to the boiler: the most demanding between own room and zones
    zones_ = s.zones;
    heat_ = own_ok ? (pid_active_ ? clampv(u_, 0.0f, 1.0f) : (want ? 1.0f : 0.0f)) : 0.0f;
    valve_ = heat_;  // the radiator valves of this room: its own output, never the one of the zones
    if (zone) {  // a calling zone counts as it is: the threshold is the one of the own room
      want = want_heat = true;
      heat_ = std::max(heat_, clampv(s.zone_output, 0.0f, 1.0f));
    }
    demand_ = want;

    // ---- outputs: fail-safe and minimum ON / OFF times.  OpenTherm drives a boiler:
    // in Cooling mode the boiler stays off, the relay and MQTT follow the request
    const bool r = relay_.step(now, want, force_off, s);
    const bool b = boiler_.step(now, want_heat, force_off || !s.opentherm || s.dir != DIR_HEAT, s);
    changed_ = r || b;

    // ---- status
    if (s.inhibit)
      status_ = ST_OVERHEAT;
    else if (starting_ && !active())  // active here only for the zones
      status_ = ST_STARTING;
    else if (fault_ && !active())
      status_ = ST_FAULT;
    else if (!s.enabled)
      status_ = ST_OFF;
    else if (tune.running())
      status_ = ST_AUTOTUNE;
    else if (active())
      status_ = (s.dir == DIR_HEAT) ? ST_HEATING : ST_COOLING;
    else if (want || (want_heat && s.opentherm && s.dir == DIR_HEAT))  // held by the minimum OFF time
      status_ = ST_WAITING;
    else if (s.zones && s.zone_pending)
      status_ = ST_VALVES;
    else
      status_ = ST_IDLE;
  }

  // request sent to the relay, to the MQTT "relay" topic and to the boiler of the zones
  bool relay() const { return relay_.on; }
  // OpenTherm: heating of the boiler enabled
  bool boiler() const { return boiler_.on; }
  // at least one output is working; relay() can still be below its threshold
  bool active() const { return relay_.on || boiler_.on; }
  bool output_changed() const { return changed_; }
  bool demand() const { return demand_; }
  bool fault() const { return fault_; }
  bool starting() const { return starting_; }
  bool pid_active() const { return pid_active_; }
  float pid_output() const { return pid_active_ ? u_ : NAN; }
  Status status() const { return status_; }
  float heat_output() const { return heat_; }  // 0..1, also with the hysteresis (0 or 1)
  // opening of the radiator valves of this room, 0..1: the PID output (ON / OFF steps during the
  // auto-tune), 0 with the thermostat off or without a valid temperature
  float valve_output() const { return valve_; }
  // OpenTherm flow (supply water) setpoint in degC: 0 = heating off (the boiler
  // enables central heating only with a setpoint above 0). PID output 0..1 ->
  // tmin..tmax; during the auto-tune (ON / OFF steps) and with the heating
  // enabled by the minimum ON time, the extremes of the range.  With zone
  // control the flow follows the most demanding zone.
  float flow_setpoint(float tmin, float tmax) const {
    if (!boiler_.on) return 0.0f;
    if (tmax < tmin) std::swap(tmin, tmax);
    if (!pid_active_ && !zones_) return tmax;
    const float t = tmin + heat_ * (tmax - tmin);
    return std::round(t * 10.0f) / 10.0f;
  }

 protected:
  // ON / OFF output with minimum times; `off` = OFF at once (faults, thermostat off)
  struct Gate {
    bool on = false;
    uint32_t since = 0;
    bool step(uint32_t now, bool want, bool off, const Settings &s) {  // true = changed
      const bool before = on;
      if (off)
        on = false;
      else if (want != on && elapsed_ms(now, since) >= (want ? s.min_off_ms : s.min_on_ms))
        on = want;
      if (on != before) since = now;
      return on != before;
    }
  };
  // modulating outputs: any request = from 1 % of PID output, down to 0.2 %
  bool any_demand_(float u) {
    if (u >= 0.01f)
      any_on_ = true;
    else if (u <= 0.002f)
      any_on_ = false;
    return any_on_;
  }
  // relay threshold: ON from `percent` of PID output, OFF from THRESHOLD_BAND points below;
  // 0 and 1 % = any request
  bool level_demand_(float u, int percent) {
    const float v = 100.0f * u;
    if (percent <= 1)
      level_on_ = any_on_;
    else if (v >= (float) percent - 0.05f)
      level_on_ = true;
    else if (v <= std::max(0.2f, (float) (percent - THRESHOLD_BAND)))
      level_on_ = false;
    return level_on_;
  }
  bool pwm_(uint32_t now, float u, const Settings &s) {
    const uint32_t cycle = std::max<uint32_t>(s.cycle_ms, 10000);
    uint32_t el = now - cycle_start_;
    if (el >= cycle) {
      cycle_start_ = now;
      el = 0;
    }
    uint32_t on = (uint32_t) (clampv(u, 0.0f, 1.0f) * (float) cycle);
    if (on < s.min_on_ms) on = 0;                                // too short to be worth a pulse
    if (on > 0 && (cycle - on) < s.min_off_ms) on = cycle;      // off-gap too short -> stay ON
    if (u >= 0.999f) on = cycle;
    return el < on;
  }

  bool begun_ = false, init_ = false;
  Settings last_{};
  uint32_t boot_ms_ = 0, cycle_start_ = 0, last_pid_ = 0;
  bool pid_first_ = true;
  Gate relay_, boiler_;
  bool changed_ = false, demand_ = false, hyst_ = false, any_on_ = false, level_on_ = false;
  bool fault_ = false, starting_ = true, pid_active_ = false, had_valid_ = false;
  bool zones_ = false;
  float u_ = 0, heat_ = 0;  // own PID output; heat asked to the boiler (own room and zones)
  float valve_ = 0;         // radiator valves of this room
  Status status_ = ST_STARTING;
};

// ------------------------------------------------------------- LED codes ----
struct RGB {
  uint8_t r, g, b;
};
struct LedInputs {
  bool factory_reset = false;   // reset triggered (solid white)
  bool reset_holding = false;   // button held > 1 s (white blink)
  bool ota = false;             // firmware update in progress
  bool ap = false;              // hotspot / captive portal active
  bool wifi = false;            // connected to the WiFi network
  bool starting = false;
  bool fault = false;           // no temperature from any source
  bool autotune = false;
  bool enabled = false;
  bool relay = false;
  bool pid = false;             // PID (green) or hysteresis (light blue)
  bool fallback = false;        // MQTT selected but running on SHT3x
  bool mqtt_problem = false;    // broker configured but not connected
  bool alarm = false;           // overheat protection or boiler fault (mono LED)
};

inline RGB scale(RGB c, float k) {
  return RGB{(uint8_t) (c.r * k), (uint8_t) (c.g * k), (uint8_t) (c.b * k)};
}

inline RGB led_color(uint32_t now, const LedInputs &in) {
  const RGB OFF{0, 0, 0}, WHITE{255, 255, 255}, RED{255, 0, 0}, GREEN{0, 255, 0}, SKY{0, 150, 255},
      BLUE{0, 0, 255}, PURPLE{150, 0, 255}, ORANGE{255, 70, 0}, YELLOW{255, 190, 0};
  const bool blink_fast = (now / 125) % 2 == 0;  // 4 Hz
  const bool blink_slow = (now / 500) % 2 == 0;  // 1 Hz
  if (in.factory_reset) return WHITE;
  if (in.reset_holding) return blink_fast ? WHITE : OFF;
  if (in.ota) return blink_fast ? BLUE : WHITE;
  if (in.ap) return (in.fault && !blink_slow) ? PURPLE : RED;      // WiFi setup hotspot
  if (in.fault) return PURPLE;                                      // no data from any sensor
  if (!in.wifi) return blink_slow ? BLUE : OFF;                     // connecting / WiFi lost
  if (in.starting) return blink_slow ? (in.pid ? GREEN : SKY) : OFF;
  if (in.autotune) return blink_slow ? GREEN : YELLOW;
  if (!in.enabled) return scale(WHITE, 0.30f);                      // standby
  // warning flashes inside a 3 s frame
  const uint32_t ph = now % 3000;
  if (in.fallback && ph < 250) return ORANGE;
  if (in.mqtt_problem && ph >= 450 && ph < 700) return YELLOW;
  const RGB base = in.pid ? GREEN : SKY;
  return in.relay ? base : scale(base, 0.45f);
}

// Single-colour LED (Shelly): the same information as blink patterns.
//   steady ON            heating / cooling active         OFF   idle or thermostat off
//   4 Hz                 firmware update                  8 Hz  reset button held
//   2 Hz                 no temperature, overheat or boiler fault
//   1 Hz                 WiFi setup hotspot               short flash every 2 s: no WiFi
//   2 / 3 short pulses   every 3 s: MQTT problem or remote sensor fallback / auto-tune
//                        (dark pulses while the LED is ON)
inline bool led_mono(uint32_t now, const LedInputs &in) {
  if (in.factory_reset) return true;
  if (in.reset_holding) return (now / 63) % 2 == 0;
  if (in.ota) return (now / 125) % 2 == 0;
  if (in.fault || in.alarm) return (now / 250) % 2 == 0;
  if (in.ap) return (now / 500) % 2 == 0;
  if (!in.wifi) return now % 2000 < 100;
  if (in.starting) return false;
  const bool base = in.enabled && in.relay;
  const int pulses = in.autotune ? 3 : ((in.mqtt_problem || in.fallback) ? 2 : 0);
  const uint32_t ph = now % 3000;
  if (pulses > 0 && ph < (uint32_t) pulses * 300 && ph % 300 < 120) return !base;
  return base;
}

// ------------------------------------------------------------- OpenTherm ----
// Link state shown to the user: `used` = the active profile drives the boiler
// over OpenTherm; `last_rx` = millis() of the last boiler response (0 = none).
enum OtLink : uint8_t { OT_UNUSED = 0, OT_CONNECTED_UNUSED, OT_WAITING, OT_NO_RESPONSE, OT_FAULT, OT_OK };
inline OtLink ot_link(bool used, uint32_t now, uint32_t last_rx, bool fault, uint32_t timeout_ms = 30000) {
  const bool comm = last_rx != 0 && elapsed_ms(now, last_rx) < timeout_ms;
  if (!used) return comm ? OT_CONNECTED_UNUSED : OT_UNUSED;
  if (!comm) return (last_rx == 0 && now < 60000) ? OT_WAITING : OT_NO_RESPONSE;
  return fault ? OT_FAULT : OT_OK;
}
// The boiler answered before but has been silent for timeout_ms: its last
// readings are no longer true and are cleared (unknown) until it answers again.
inline bool ot_silent(uint32_t now, uint32_t last_rx, uint32_t timeout_ms = 30000) {
  return last_rx != 0 && elapsed_ms(now, last_rx) >= timeout_ms;
}
inline const char *ot_link_key(OtLink l) {
  switch (l) {
    case OT_CONNECTED_UNUSED: return "connected_unused";
    case OT_WAITING: return "waiting";
    case OT_NO_RESPONSE: return "no_response";
    case OT_FAULT: return "fault";
    case OT_OK: return "ok";
    default: return "unused";
  }
}
inline const char *ot_link_text(OtLink l, bool flame) {
  switch (l) {
    case OT_CONNECTED_UNUSED: return "Boiler connected, not used by the control profile";
    case OT_WAITING: return "Waiting for the boiler";
    case OT_NO_RESPONSE: return "No response from the boiler";
    case OT_FAULT: return "Boiler fault";
    case OT_OK: return flame ? "Connected, flame on" : "Connected, flame off";
    default: return "Not used";
  }
}

// ---------------------------------------------------- OpenTherm: guard ----
// Every request to the boiler passes through OtGuard::before_send() (the
// opentherm "before_send" automation) and every answer through on_response()
// ("before_process_response").
//
// ESPHome's OpenTherm hub goes on to the next message of its cycle only after
// a valid answer.  A boiler that never answers one Data-ID (instead of the
// Unknown-DataId the specification asks for) would hold the whole cycle on
// that message: status and flow setpoint would stop reaching the boiler.
// OtGuard sees the same request coming back without an answer and, from the
// third attempt, sends a status read in its place: the boiler answers it and
// the hub goes on.  A reading skipped three times running is left out for 10
// minutes; the status and the flow setpoint are never left out.
//
// It also applies the boiler compatibility options (Settings -> OpenTherm
// boiler).  Their names and meanings are those of the OTGateway project
// (github.com/Laxilef/OTGateway), so that its list of boilers can be followed
// as it is; this code is written from scratch (OTGateway is GPL-3.0).
inline float ot_f88(uint8_t hb, uint8_t lb) {
  return (float) (int16_t) (uint16_t) ((uint16_t) hb << 8 | lb) / 256.0f;
}
inline void ot_set_f88(float v, uint8_t &hb, uint8_t &lb) {
  const long r = std::lround(clampv(v, -128.0f, 127.99f) * 256.0f);
  const uint16_t u = (uint16_t) (int16_t) r;
  hb = (uint8_t) (u >> 8);
  lb = (uint8_t) (u & 0xFF);
}

// OpenTherm message types and the status flags used here
enum OtMsgType : uint8_t { OT_READ_DATA = 0, OT_WRITE_DATA = 1, OT_READ_ACK = 4, OT_WRITE_ACK = 5, OT_DATA_INVALID = 6, OT_UNKNOWN_DATAID = 7 };
static constexpr uint8_t OT_STATUS_CH_ENABLE = 0x01, OT_STATUS_DHW_ENABLE = 0x02, OT_STATUS_CH2_ENABLE = 0x10, OT_STATUS_SUMMER = 0x20,
                         OT_STATUS_DHW_BLOCK = 0x40, OT_IMMERGAS_LB = 0xCA;

// "Circuit disabling action": how the heating is switched off (order of the select)
enum OtDisabling : uint8_t { OT_DISABLE_ONLY = 0, OT_ZERO_SETPOINT, OT_DISABLE_AND_ZERO };
enum OtSetpointCheck : uint8_t { OT_SP_UNKNOWN = 0, OT_SP_OK, OT_SP_LIMITED, OT_SP_REJECTED };

struct OtOptions {
  bool immergas = false;             // "Fix for Immergas boilers": status low byte 0xCA
  bool summer = false;               // "Summer/winter mode": status bit 5
  bool summer_from_heating = false;  // "Heating state as summer/winter mode": bit 5 = (heating enabled == summer)
  bool dhw_block = false;            // "DHW blocking": status bit 6
  bool ch2_always = false;           // "CH2 always enabled": status bit 4
  bool ch2_heating = false;          // "Duplicate heating to CH2": bit 4 with the heating, flow setpoint also on ID 8
  bool sync_max = false;             // "Sync max heating temp with target temp": ID 57 = flow setpoint
  uint8_t disabling = OT_DISABLE_AND_ZERO;  // "Circuit disabling action"
  bool driven = false;               // the thermostat drives the boiler (OpenTherm output, no update, no protection)
  uint8_t member_id = 0;             // "Master member ID" (ID 2 low byte); 0 = ID 2 not sent
  uint8_t master_flags = 0;          // "Master flags" (ID 2 high byte); 0 = those the boiler reports (ID 3)
  float max_modulation = 0.0f;       // "Max modulation level" (ID 14) in %; 0 = not sent
};

class OtGuard {
 public:
  static constexpr uint8_t RETRIES = 2;              // attempts of a request before the status read takes its place
  static constexpr uint8_t SKIPS_TO_LEAVE_OUT = 3;   // skips in a row before a reading is left out
  static constexpr uint32_t LEAVE_OUT_MS = 600000;   // 10 min, then it is asked again
  static constexpr uint32_t REINIT_MS = 1800000;     // slave configuration (ID 3) and ID 2 again every 30 min
  static constexpr uint32_t RETRY_MS = 60000;        // ... or after 1 min without an answer
  static constexpr uint32_t LINK_LOST_MS = 30000;    // status gap after which they are sent again
  static constexpr uint32_t GAP_WINDOW_MS = 60000;

  // opentherm before_send: may change the request in place
  void before_send(uint8_t &type, uint8_t &id, uint8_t &hb, uint8_t &lb, uint32_t now, const OtOptions &o) {
    const bool answered = rx_ != rx_at_send_;
    if (sent_ > 0 && !answered) missed_++;
    const uint8_t want = id;  // what the hub asks for: it asks again until it gets an answer
    if (sent_ > 0 && !answered && want == want_) {
      if (sub_ == SUB_NONE) attempts_++;  // our own request unanswered: the boiler is silent, not this Data-ID
    } else {
      attempts_ = 0;
    }
    uint8_t sub = SUB_NONE;
    if (want == 0) {
      status_options_(hb, lb, o);
      status_hb_ = hb;
      status_lb_ = lb;
      have_status_ = true;
    } else if (left_out(want, now)) {
      sub = SUB_STATUS;
    } else if (attempts_ >= RETRIES) {
      sub = SUB_STATUS;
      attempts_ = 0;
      // a reading is left out only while the boiler answers the status: when
      // nothing answers it is the link (adapter unplugged, boiler off), not that
      // Data-ID, and the hub stays on the same request anyway
      if (want != 1 && link_up(now) && ++skips_[want] >= SKIPS_TO_LEAVE_OUT) {
        skips_[want] = 0;
        until_[want] = (now + LEAVE_OUT_MS) | 1;
      }
    } else if (want == 1) {
      flow_setpoint_(hb, lb, o);
      req_setpoint_ = ot_f88(hb, lb);
    } else if (want == 8) {
      if (o.ch2_heating) flow_setpoint_(hb, lb, o);  // the same flow setpoint on the second circuit
      else sub = SUB_STATUS;                          // not duplicated: CH2 setpoint not sent
    } else if (want == 14) {
      if (o.max_modulation > 0.0f) ot_set_f88(clampv(o.max_modulation, 0.0f, 100.0f), hb, lb);
      else sub = SUB_STATUS;  // not set: the boiler keeps its own
    } else if (want == 57 && o.sync_max && req_setpoint_ > 0.0f) {
      type = OT_WRITE_DATA;  // maximum flow setpoint = flow setpoint
      ot_set_f88(req_setpoint_, hb, lb);
    }
    // the hub has no slot for ID 3 and ID 2: they take the place of a reading
    const bool slot = (sub == SUB_NONE && optional_read_(want, type)) || (want != 0 && left_out(want, now));
    if (slot && slave_due_(now)) {
      sub = SUB_SLAVE;
      slave_try_ = now | 1;
      type = OT_READ_DATA;
      id = 3;
      hb = lb = 0;
    } else if (slot && member_due_(now, o)) {
      sub = SUB_MEMBER;
      member_try_ = now | 1;
      member_ok_ = false;
      member_sent_ = member_data_(o);
      type = OT_WRITE_DATA;
      id = 2;
      hb = member_sent_ >> 8;
      lb = member_sent_ & 0xFF;
    } else if (sub == SUB_STATUS) {
      type = OT_READ_DATA;
      id = 0;
      if (have_status_) {
        hb = status_hb_;
        lb = status_lb_;
      } else {
        // no status from the hub yet (the order of its cycle is not fixed): the
        // one it sends at boot, heating disabled and hot water enabled
        hb = OT_STATUS_DHW_ENABLE;
        lb = 0;
        status_options_(hb, lb, o);
      }
    }
    want_ = want;
    sub_ = sub;
    rx_at_send_ = rx_;
    sent_++;
    last_send_ = now | 1;
  }

  // opentherm before_process_response: a valid frame from the boiler
  void on_response(uint8_t type, uint8_t id, uint8_t hb, uint8_t lb, uint32_t now) {
    rx_++;
    const bool own = sub_ == SUB_NONE && id == want_;  // the answer to the hub's own request
    if (own) skips_[id] = 0;
    switch (id) {
      case 0:
        if (type != OT_READ_ACK) break;
        if (last_status_rx_ == 0 || elapsed_ms(now, last_status_rx_) >= LINK_LOST_MS) link_back_();
        if (last_status_rx_ != 0) {
          const uint32_t gap = elapsed_ms(now, last_status_rx_);
          roll_(now);
          if (gap > win_max_) win_max_ = gap;
        }
        last_status_rx_ = now | 1;
        break;
      case 1: {
        if (!own || (type != OT_WRITE_ACK && type != OT_DATA_INVALID && type != OT_UNKNOWN_DATAID)) break;
        accepted_ = type == OT_WRITE_ACK ? ot_f88(hb, lb) : NAN;
        const bool kept = type == OT_WRITE_ACK && std::fabs(accepted_ - req_setpoint_) <= 0.3f;
        if (req_setpoint_ > 0.0f) {
          sp_check_ = kept ? OT_SP_OK : (type == OT_WRITE_ACK ? OT_SP_LIMITED : OT_SP_REJECTED);
        } else {
          // a setpoint 0 the boiler rejects or turns into its minimum: harmless
          // while the heating is disabled, not with "Set the target temperature
          // to 0" (the boiler would heat): that action gives way until chosen again
          sp_check_ = OT_SP_OK;
          if (!kept) zero_rejected_ = true;
        }
        break;
      }
      case 2:
        if (sub_ == SUB_MEMBER) member_ok_ = type == OT_WRITE_ACK;
        break;
      case 3:
        if (type == OT_READ_ACK) {
          slave_flags_ = hb;
          slave_member_ = lb;
        }
        have_slave_ = true;  // also with Unknown-DataId: nothing more to learn
        slave_at_ = now | 1;
        break;
      case 57: {
        const float v = ot_f88(hb, lb);
        max_ch_ = (type == OT_READ_ACK && v > 0.0f && v <= 127.0f) ? v : NAN;  // a write (sync) tells nothing
        break;
      }
      default:
        break;
    }
  }

  // ---- state for the firmware and the diagnostics
  uint32_t sent() const { return sent_; }
  // the boiler has answered a status request at least once / in the last 30 s
  bool status_heard() const { return last_status_rx_ != 0; }
  bool link_up(uint32_t now) const { return last_status_rx_ != 0 && elapsed_ms(now, last_status_rx_) < LINK_LOST_MS; }
  uint32_t answered() const { return rx_; }
  uint32_t missed() const { return missed_; }
  // longest gap between two status answers in the last 1-2 minutes, the
  // current one included (it grows while the boiler is silent); 0 = none yet
  uint32_t status_gap_ms(uint32_t now) {
    roll_(now);
    const uint32_t cur = last_status_rx_ != 0 ? elapsed_ms(now, last_status_rx_) : 0;
    return std::max(std::max(prev_max_, win_max_), cur);
  }
  bool left_out(uint8_t id, uint32_t now) const { return until_[id] != 0 && (int32_t) (until_[id] - now) > 0; }
  std::string left_out_list(uint32_t now) const {
    std::string s;
    for (int i = 1; i < 256; i++) {
      if (!left_out((uint8_t) i, now)) continue;
      if (!s.empty()) s += ", ";
      s += std::to_string(i);
    }
    return s;
  }
  // the hub has stopped sending (it is marked failed after a timer error)
  bool stalled(uint32_t now, uint32_t timeout_ms) const { return last_send_ != 0 && elapsed_ms(now, last_send_) > timeout_ms; }
  OtSetpointCheck setpoint_check() const { return sp_check_; }
  float requested_setpoint() const { return req_setpoint_; }
  float accepted_setpoint() const { return accepted_; }
  float max_ch_setpoint() const { return max_ch_; }
  // slave configuration (ID 3): MemberID code and flags reported by the boiler; -1 = not read yet
  int boiler_member_id() const { return have_slave_ ? slave_member_ : -1; }
  int boiler_flags() const { return have_slave_ ? slave_flags_ : -1; }
  bool member_id_acknowledged() const { return member_ok_; }
  // "Set the target temperature to 0" in force; zero_refused(): chosen, but the
  // boiler has refused a setpoint 0, so the heating is disabled instead
  bool keeps_heating_enabled() const { return keep_ch_; }
  bool zero_refused() const { return opt_zero_ && zero_rejected_; }

 protected:
  enum Sub : uint8_t { SUB_NONE = 0, SUB_STATUS, SUB_SLAVE, SUB_MEMBER };

  void status_options_(uint8_t &hb, uint8_t &lb, const OtOptions &o) {
    const bool heating = hb & OT_STATUS_CH_ENABLE;  // the hub enables the heating only with a setpoint above 0
    // "Set the target temperature to 0": the heating stays enabled, the burner
    // stops on the setpoint and the boiler runs its pump overrun, for boilers
    // that stop the pump at once when the heating is disabled.  Not if the
    // boiler has refused a setpoint 0, until the action is chosen again.
    const bool zero = o.disabling == OT_ZERO_SETPOINT;
    if (zero != opt_zero_) zero_rejected_ = false;
    opt_zero_ = zero;
    keep_ch_ = zero && o.driven && !zero_rejected_;
    if (keep_ch_) hb |= OT_STATUS_CH_ENABLE;
    const bool summer = o.summer_from_heating ? heating == o.summer : o.summer;
    hb = summer ? (hb | OT_STATUS_SUMMER) : (hb & ~OT_STATUS_SUMMER);
    hb = o.dhw_block ? (hb | OT_STATUS_DHW_BLOCK) : (hb & ~OT_STATUS_DHW_BLOCK);
    const bool ch2 = o.ch2_always || (o.ch2_heating && heating);
    hb = ch2 ? (hb | OT_STATUS_CH2_ENABLE) : (hb & ~OT_STATUS_CH2_ENABLE);
    if (o.immergas) lb = OT_IMMERGAS_LB;
  }
  // "Disable circuit only": with the heating off the boiler keeps the last flow
  // setpoint (the heating is disabled by the status flag alone)
  void flow_setpoint_(uint8_t &hb, uint8_t &lb, const OtOptions &o) {
    const float v = ot_f88(hb, lb);
    if (v > 0.0f) last_setpoint_ = v;
    else if (o.disabling == OT_DISABLE_ONLY && last_setpoint_ > 0.0f) ot_set_f88(last_setpoint_, hb, lb);
  }
  static bool optional_read_(uint8_t want, uint8_t type) {
    return type == OT_READ_DATA && want != 0 && want != 1 && want != 3 && want != 8 && want != 14;
  }
  bool slave_due_(uint32_t now) const {
    if (last_status_rx_ == 0) return false;  // the boiler has not answered yet
    if (have_slave_ && slave_at_ != 0 && elapsed_ms(now, slave_at_) < REINIT_MS) return false;
    return slave_try_ == 0 || elapsed_ms(now, slave_try_) >= RETRY_MS;
  }
  // ID 2: sent when "Master member ID" is set; "Master flags" 0 = the boiler's own (ID 3)
  uint16_t member_data_(const OtOptions &o) const {
    const uint8_t flags = o.master_flags != 0 ? o.master_flags : (have_slave_ ? slave_flags_ : 0);
    return (uint16_t) ((uint16_t) flags << 8 | o.member_id);
  }
  bool member_due_(uint32_t now, const OtOptions &o) const {
    if (o.member_id == 0 || last_status_rx_ == 0) return false;   // not set, or no answer from the boiler yet
    if (o.master_flags == 0 && !have_slave_) return false;         // its flags are needed first
    if (member_try_ == 0 || member_data_(o) != member_sent_) return true;
    return elapsed_ms(now, member_try_) >= (member_ok_ ? REINIT_MS : RETRY_MS);
  }
  // first status answer, or the first after a silence of 30 s or more (boiler
  // switched on, cable plugged in): every reading is asked again at once, and
  // the slave configuration and ID 2 are sent again
  void link_back_() {
    std::memset(skips_, 0, sizeof(skips_));
    std::memset(until_, 0, sizeof(until_));
    slave_try_ = member_try_ = slave_at_ = 0;
  }
  void roll_(uint32_t now) {
    if (win_start_ == 0) {
      win_start_ = now | 1;
    } else if (elapsed_ms(now, win_start_) >= GAP_WINDOW_MS) {
      prev_max_ = elapsed_ms(now, win_start_) >= 2 * GAP_WINDOW_MS ? 0 : win_max_;
      win_max_ = 0;
      win_start_ = now | 1;
    }
  }

  uint32_t sent_ = 0, rx_ = 0, rx_at_send_ = 0, missed_ = 0, last_send_ = 0;
  uint8_t want_ = 0, sub_ = SUB_NONE, attempts_ = 0;
  uint8_t skips_[256] = {};
  uint32_t until_[256] = {};
  bool have_status_ = false, keep_ch_ = false, opt_zero_ = false, zero_rejected_ = false;
  uint8_t status_hb_ = 0, status_lb_ = 0;
  float req_setpoint_ = 0.0f, last_setpoint_ = 0.0f, accepted_ = NAN, max_ch_ = NAN;
  OtSetpointCheck sp_check_ = OT_SP_UNKNOWN;
  bool have_slave_ = false;
  uint8_t slave_flags_ = 0, slave_member_ = 0;
  uint32_t slave_try_ = 0, slave_at_ = 0;
  uint32_t member_try_ = 0;
  uint16_t member_sent_ = 0;
  bool member_ok_ = false;
  uint32_t last_status_rx_ = 0, win_start_ = 0, win_max_ = 0, prev_max_ = 0;
};

// key of "Circuit disabling action" in the MQTT config and set commands
inline const char *ot_disabling_key(size_t i) {
  static const char *const k[] = {"disable", "zero_setpoint", "disable_and_zero"};
  return i < 3 ? k[i] : "disable_and_zero";
}

// Text of "OpenTherm notice": what the boiler does differently from what the
// thermostat asks (empty = nothing to report).  flow_max = "Flow temperature
// maximum" set on the thermostat.
inline std::string ot_notice(OtGuard &g, uint32_t now, float flow_max) {
  std::string out;
  char b[200];
  auto add = [&]() {
    if (!out.empty()) out += " ";
    out += b;
  };
  if (g.zero_refused()) {
    snprintf(b, sizeof(b), "The boiler does not accept the flow setpoint 0 °C: the heating is disabled instead.");
    add();
  }
  if (g.setpoint_check() == OT_SP_REJECTED) {
    snprintf(b, sizeof(b), "The boiler rejects the flow setpoint %.1f °C.", (double) g.requested_setpoint());
    add();
  } else if (g.setpoint_check() == OT_SP_LIMITED) {
    snprintf(b, sizeof(b), "The boiler accepts %.1f °C instead of %.1f °C.", (double) g.accepted_setpoint(),
             (double) g.requested_setpoint());
    add();
  }
  const float mx = g.max_ch_setpoint();
  if (!std::isnan(mx) && !std::isnan(flow_max) && flow_max > mx + 0.5f) {
    snprintf(b, sizeof(b), "Boiler maximum %.0f °C, below the flow temperature maximum (%.0f °C).", (double) mx,
             (double) flow_max);
    add();
  }
  const std::string lo = g.left_out_list(now);
  if (!lo.empty()) {
    snprintf(b, sizeof(b), "No answer to Data-ID %.40s: left out for 10 minutes.", lo.c_str());
    add();
  }
  return out;
}

// ------------------------------------------------------------- Schedule ----
// Weekly program: 7 days (0 = Monday) x 24 hourly setpoints, kept in tenths
// of degC.  Each day travels as text: 24 values separated by commas, e.g.
// "17.0,17.0,...,20.5" (also accepted: ';' or spaces as separators).
inline const char *day_key(int d) {
  static const char *const k[] = {"monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"};
  return (d >= 0 && d < 7) ? k[d] : "monday";
}
inline const char *day_short(int d) {
  static const char *const k[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  return (d >= 0 && d < 7) ? k[d] : "Mon";
}
// "monday" / "mon" / "1" (1 = Monday ... 7 = Sunday) -> 0..6, -1 if unknown
inline int day_index(const std::string &k) {
  for (int d = 0; d < 7; d++) {
    if (k == day_key(d)) return d;
    if (k.size() == 3 && std::string(day_key(d)).compare(0, 3, k) == 0) return d;
  }
  if (k.size() == 1 && k[0] >= '1' && k[0] <= '7') return k[0] - '1';
  return -1;
}

struct Schedule {
  int16_t t[7][24];
  Schedule() { defaults(); }
  // weekdays: 17.0 at night, 20.0 from 06 to 23; weekend: 20.0 from 07 to 23
  void defaults() {
    for (int d = 0; d < 7; d++)
      for (int h = 0; h < 24; h++) t[d][h] = (h >= (d < 5 ? 6 : 7) && h < 23) ? 200 : 170;
  }
  float at(int day, int hour) const { return t[day][hour] / 10.0f; }
  static bool parse_day(const std::string &in, int16_t out[24], float lo, float hi) {
    int16_t v[24];
    int n = 0;
    size_t i = 0;
    while (i < in.size()) {
      while (i < in.size() && (in[i] == ',' || in[i] == ';' || in[i] == ' ' || in[i] == '\t')) i++;
      if (i >= in.size()) break;
      const char *start = in.c_str() + i;
      char *end = nullptr;
      const float f = std::strtof(start, &end);
      if (end == start || n >= 24 || std::isnan(f)) return false;
      v[n++] = (int16_t) std::lround(clampv(f, lo, hi) * 10.0f);
      i += (size_t) (end - start);
      if (i < in.size() && !(in[i] == ',' || in[i] == ';' || in[i] == ' ' || in[i] == '\t')) return false;
    }
    if (n != 24) return false;
    std::memcpy(out, v, sizeof(v));
    return true;
  }
  static std::string format_day(const int16_t v[24]) {
    std::string o;
    char b[12];
    for (int h = 0; h < 24; h++) {
      std::snprintf(b, sizeof(b), "%s%.1f", h ? "," : "", v[h] / 10.0);
      o += b;
    }
    return o;
  }
  bool set_day(int day, const std::string &s, float lo, float hi) {
    if (day < 0 || day > 6) return false;
    return parse_day(s, t[day], lo, hi);
  }
  std::string day_string(int day) const { return format_day(t[(day >= 0 && day < 7) ? day : 0]); }
};

// Chrono: decides when the weekly program writes the setpoint.  The program
// value is applied when it changes (new value at an hour boundary, or the
// current hour edited) and when the schedule is (re)started; in between, a
// manual change of the setpoint is an override that lasts until the next
// change of the program value.
struct ChronoInput {
  bool enabled = false;      // setpoint mode = Schedule
  bool clock_valid = false;  // local time known
  bool paused = false;       // e.g. PID auto-tune running
  int day = 0, hour = 0;     // local time (0 = Monday)
  float setpoint = NAN;      // current setpoint
  float max_setpoint = NAN;  // "Setpoint maximum": program values above it are capped (NAN = no cap)
};
class Chrono {
 public:
  float scheduled = NAN;  // program value of the current hour (NAN = not following)
  bool override_active = false;
  std::string status = "Manual";

  // true -> set the setpoint to `out` now
  bool update(const ChronoInput &in, const Schedule &s, float &out) {
    if (!in.enabled) {
      force_ = true;
      scheduled = NAN;
      override_active = false;
      status = "Manual";
      return false;
    }
    if (!in.clock_valid) {
      force_ = true;
      scheduled = NAN;
      override_active = false;
      status = "Clock not synchronized: setpoint kept";
      return false;
    }
    const int16_t v = s.t[in.day][in.hour];
    scheduled = v / 10.0f;
    if (!std::isnan(in.max_setpoint) && scheduled > in.max_setpoint) scheduled = in.max_setpoint;
    if (in.paused) {
      force_ = true;  // re-apply the program when the pause ends
      override_active = false;
      status = "Paused during the PID auto-tune";
      return false;
    }
    const bool apply = force_ || v != last_value_;
    force_ = false;
    last_value_ = v;
    bool changed = false;
    if (apply && (std::isnan(in.setpoint) || std::fabs(in.setpoint - scheduled) > 0.001f)) {
      out = scheduled;
      changed = true;
    }
    const float sp = changed ? scheduled : in.setpoint;
    override_active = !std::isnan(sp) && std::fabs(sp - scheduled) > 0.049f;
    // next change of the program value
    char until[24] = "";
    const int slot = in.day * 24 + in.hour;
    for (int k = 1; k < 7 * 24; k++) {
      const int n = (slot + k) % (7 * 24);
      if (s.t[n / 24][n % 24] != v) {
        std::snprintf(until, sizeof(until), " until %s %02d:00", day_short(n / 24), n % 24);
        break;
      }
    }
    char b[112];
    if (override_active)
      std::snprintf(b, sizeof(b), "Override %.1f \u00b0C%s (program %.1f \u00b0C)", sp, until[0] ? until : "", scheduled);
    else
      std::snprintf(b, sizeof(b), "Program %.1f \u00b0C%s", scheduled, until[0] ? until : " (all week)");
    status = b;
    return changed;
  }
  void reapply() { force_ = true; }

 protected:
  bool force_ = true;
  int16_t last_value_ = INT16_MIN;
};

// ------------------------------------------------------- control profiles --
// A profile keeps the control parameters and the outputs used, so that one
// thermostat can drive e.g. a heat pump (through MQTT) or a boiler (relay)
// with settings suited to each.  The entities always show the ACTIVE profile;
// every profile is stored as one line of text (format_profile).
// The request always goes to the MQTT "relay" topic too.
//
// "output" key of the MQTT messages, as before v1.15.0, when one output was chosen
// from a list: relay, mqtt, both or opentherm.  The same words are still accepted.
inline const char *output_key(bool relay, bool opentherm) { return opentherm ? "opentherm" : (relay ? "both" : "mqtt"); }
inline bool parse_output(const std::string &in, bool &relay, bool &opentherm) {
  std::string k;
  for (char c : in)
    if (c != ' ') k += (char) std::tolower((unsigned char) c);
  if (k == "relay" || k == "0" || k == "both" || k == "2" || k == "relay+mqtt" || k == "relay_mqtt")
    relay = true, opentherm = false;
  else if (k == "mqtt" || k == "1")
    relay = opentherm = false;
  else if (k == "opentherm" || k == "ot" || k == "3")
    relay = false, opentherm = true;
  else
    return false;
  return true;
}
// Control algorithm for the "Output ON / OFF" log line; with the PID also its
// output (what the time-proportioning was asked for), when known.
inline std::string control_text(int algo, float pid_output) {
  if (algo != ALGO_PID) return "hysteresis";
  if (std::isnan(pid_output)) return "PID";
  char b[24];
  std::snprintf(b, sizeof(b), "PID %.1f %%", 100.0f * pid_output);
  return b;
}
// Outputs for the "Output ON / OFF" log line: the relay only if this profile uses it,
// with OpenTherm the flow setpoint sent to the boiler.
inline std::string output_where(bool relay_used, bool relay_on, bool mqtt_on, bool opentherm, float flow_sp) {
  std::string o = relay_used ? std::string("relay ") + (relay_on ? "ON" : "OFF") + ", " : std::string();
  o += std::string("MQTT ") + (mqtt_on ? "ON" : "OFF");
  if (opentherm && flow_sp > 0) {
    char b[48];
    std::snprintf(b, sizeof(b), ", OpenTherm flow setpoint %.1f C", flow_sp);
    o += b;
  } else if (opentherm) {
    o += ", OpenTherm heating off";
  }
  return o;
}

enum ProfileId : uint8_t { PROFILE_HEAT_PUMP = 0, PROFILE_BOILER = 1, PROFILE_CUSTOM = 2, PROFILE_COUNT = 3 };
inline const char *profile_key(int p) {
  return p == PROFILE_HEAT_PUMP ? "heat_pump" : (p == PROFILE_BOILER ? "boiler" : "custom");
}

struct ControlProfile {
  int algorithm = ALGO_HYSTERESIS;
  bool relay = true, opentherm = false, trv = false;  // outputs used, besides MQTT
  int relay_threshold = 0;                            // %, with OpenTherm or TRV
  float hysteresis = 0.5f;
  float kp = 0.5f, ki = 0.0005f, kd = 0.0f;
  float cycle_min = 10.0f;               // PID cycle time
  float min_on_s = 60.0f, min_off_s = 60.0f;
  int tune_rule = RULE_TYREUS_LUYBEN;
  float tune_band = 0.2f;
  float tune_rise_h = 4.0f, tune_fall_h = 4.0f;
  int tune_cycles = 3;
  // keep every value inside the range of its entity
  void clamp() {
    algorithm = clampv(algorithm, 0, 1);
    relay_threshold = clampv(relay_threshold, 0, 100);
    hysteresis = clampv(hysteresis, 0.1f, 5.0f);
    kp = clampv(kp, 0.0f, 100.0f);
    ki = clampv(ki, 0.0f, 1.0f);
    kd = clampv(kd, 0.0f, 10000.0f);
    cycle_min = clampv(cycle_min, 1.0f, 60.0f);
    min_on_s = clampv(min_on_s, 0.0f, 1800.0f);
    min_off_s = clampv(min_off_s, 0.0f, 1800.0f);
    tune_rule = clampv(tune_rule, 0, 2);
    tune_band = clampv(tune_band, 0.05f, 2.0f);
    tune_rise_h = clampv(tune_rise_h, 1.0f, 24.0f);
    tune_fall_h = clampv(tune_fall_h, 1.0f, 24.0f);
    tune_cycles = clampv(tune_cycles, 1, 5);
  }
};

// Factory values.  Custom = the historical defaults, so that an update from an
// older firmware keeps working exactly as before.
inline ControlProfile default_profile(int p) {
  ControlProfile c;
  if (p == PROFILE_HEAT_PUMP) {
    // on/off compressor behind a water circuit: few long cycles
    c.relay = false;  // driven over MQTT
    c.hysteresis = 0.3f;
    c.cycle_min = 60.0f;  // with 15 + 15 min minimum times: usable PID output 25-75 %
    c.min_on_s = 900.0f;
    c.min_off_s = 900.0f;
    c.tune_rise_h = 8.0f;
    c.tune_fall_h = 8.0f;
    c.tune_cycles = 2;
  }
  return c;
}

// "2,algo,outputs,threshold,hyst,kp,ki,kd,cycle,min_on,min_off,rule,band,rise,fall,cycles"
// outputs = 1 relay + 2 OpenTherm + 4 TRV.  Before v1.15.0: "1,algo,output,hyst,...",
// output = 0 relay, 1 MQTT, 2 both, 3 OpenTherm
inline std::string format_profile(const ControlProfile &c) {
  char b[200];
  std::snprintf(b, sizeof(b), "2,%d,%d,%d,%.1f,%.4f,%.6f,%.2f,%.0f,%.0f,%.0f,%d,%.2f,%.0f,%.0f,%d", c.algorithm,
                (c.relay ? 1 : 0) | (c.opentherm ? 2 : 0) | (c.trv ? 4 : 0), c.relay_threshold, c.hysteresis, c.kp, c.ki,
                c.kd, c.cycle_min, c.min_on_s, c.min_off_s, c.tune_rule, c.tune_band, c.tune_rise_h, c.tune_fall_h,
                c.tune_cycles);
  return b;
}
inline bool parse_profile(const std::string &in, ControlProfile &out) {
  static constexpr int MAX = 16;
  float f[MAX];
  int n = 0;
  const char *p = in.c_str();
  while (*p && n < MAX) {
    char *end = nullptr;
    const float x = std::strtof(p, &end);
    if (end == p || std::isnan(x) || std::isinf(x)) return false;
    f[n++] = x;
    p = end;
    while (*p == ' ') p++;
    if (*p == ',') p++;
    else if (*p) return false;
  }
  if (*p || n < 1) return false;
  const int version = (int) f[0];
  if (!(version == 1 && n == 15) && !(version == 2 && n == 16)) return false;
  ControlProfile c;
  c.algorithm = (int) std::lround(f[1]);
  const int o = (int) std::lround(clampv(f[2], 0.0f, 7.0f));
  const float *v = f + 3;  // what follows the outputs
  if (version == 1) {
    c.relay = o == 0 || o == 2;
    c.opentherm = o >= 3;
  } else {
    c.relay = o & 1;
    c.opentherm = o & 2;
    c.trv = o & 4;
    c.relay_threshold = (int) std::lround(clampv(*v++, 0.0f, 100.0f));
  }
  c.hysteresis = v[0];
  c.kp = v[1];
  c.ki = v[2];
  c.kd = v[3];
  c.cycle_min = v[4];
  c.min_on_s = v[5];
  c.min_off_s = v[6];
  c.tune_rule = (int) std::lround(v[7]);
  c.tune_band = v[8];
  c.tune_rise_h = v[9];
  c.tune_fall_h = v[10];
  c.tune_cycles = (int) std::lround(v[11]);
  c.clamp();
  out = c;
  return true;
}

// The three profiles.  `loaded` is the profile currently shown by the
// entities; -1 until the boot code has adopted the restored entity values.
class ProfileBank {
 public:
  ControlProfile p[PROFILE_COUNT];
  int loaded = -1;
  ProfileBank() {
    for (int i = 0; i < PROFILE_COUNT; i++) p[i] = default_profile(i);
  }
  bool ready() const { return loaded >= 0; }
  // boot: stored text of profile i (invalid / empty text = factory values)
  void restore(int i, const std::string &text) {
    if (i < 0 || i >= PROFILE_COUNT) return;
    ControlProfile c;
    p[i] = parse_profile(text, c) ? c : default_profile(i);
  }
  // boot: the entities hold the active profile (they are restored by ESPHome)
  void adopt(int active, const ControlProfile &cur) {
    loaded = clampv(active, 0, PROFILE_COUNT - 1);
    p[loaded] = cur;
    p[loaded].clamp();
  }
  // entities changed: store them in the active profile; true if something changed
  bool update(const ControlProfile &cur) {
    if (!ready()) return false;
    ControlProfile c = cur;
    c.clamp();
    if (format_profile(c) == format_profile(p[loaded])) return false;
    p[loaded] = c;
    return true;
  }
  // switch to profile `idx`: the current values stay in the old profile; returns
  // the values to load into the entities
  ControlProfile select(int idx, const ControlProfile &cur) {
    idx = clampv(idx, 0, PROFILE_COUNT - 1);
    if (ready()) {
      p[loaded] = cur;
      p[loaded].clamp();
    }
    loaded = idx;
    return p[idx];
  }
};

// ------------------------------------------------------------ singletons --
inline Controller &controller() {
  static Controller c;
  return c;
}
inline Sources &sources() {
  static Sources s;
  return s;
}
inline SourceResult &last_source() {
  static SourceResult r;
  return r;
}
inline Settings &last_settings() {
  static Settings s;
  return s;
}
inline Schedule &schedule() {
  static Schedule s;
  return s;
}
inline Chrono &chrono() {
  static Chrono c;
  return c;
}
inline ProfileBank &profiles() {
  static ProfileBank b;
  return b;
}
inline OtGuard &ot_guard() {
  static OtGuard g;
  return g;
}

}  // namespace tstat
