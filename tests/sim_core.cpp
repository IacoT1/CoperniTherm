// Host-side simulation of tstat_core.h against a simple thermal model.
#include "../components/tstat/tstat_core.h"
#include "../components/tstat/tstat_clock.h"
#include <cassert>
#include <string>
#include <cstdio>
#include <random>
#include <vector>

using namespace tstat;

struct Room {
  // heating: Tout=5, full power -> +25K; cooling: Tout=32, full power -> -25K
  float T, Tout, gain, tau = 7200, lag_s = 600, sens_s = 60;
  float heat = 0, sensor;
  Room(float t0, float tout, float g) : T(t0), Tout(tout), gain(g), sensor(t0) {}
  void step(float dt, bool relay) {
    heat += (float(relay) - heat) * dt / lag_s;          // radiator / coil inertia
    T += dt / tau * (Tout + gain * heat - T);             // room
    sensor += (T - sensor) * dt / sens_s;                 // sensor lag
  }
};

struct Stats {
  double sum = 0, mn = 1e9, mx = -1e9;
  long n = 0, switches = 0;
  void add(float v) { sum += v; n++; mn = std::min<double>(mn, v); mx = std::max<double>(mx, v); }
};

static Stats run(Controller &c, Room &r, Settings s, uint32_t &now, uint32_t seconds, uint32_t stats_after,
                 bool quiet = true) {
  std::mt19937 rng(1);
  std::uniform_real_distribution<float> noise(-0.02f, 0.02f);
  Stats st;
  bool last = c.relay();
  for (uint32_t i = 0; i < seconds; i++) {
    float meas = std::round((r.sensor + noise(rng)) * 100.0f) / 100.0f;
    c.tick(now, meas, s);
    if (c.relay() != last) {
      last = c.relay();
      if (i >= stats_after) st.switches++;
    }
    r.step(1.0f, c.relay());
    if (i >= stats_after) st.add(r.sensor);
    now += 1000;
    if (!quiet && i % 600 == 0)
      printf("  t=%5us T=%.2f relay=%d u=%.2f %s\n", i, r.sensor, c.relay(), c.pid_output(), c.tune.message);
  }
  return st;
}

int main() {
  int failures = 0;
#define CHECK(cond, ...)                 \
  do {                                   \
    if (!(cond)) {                       \
      printf("  FAIL: " __VA_ARGS__);    \
      printf("\n");                      \
      failures++;                        \
    }                                    \
  } while (0)

  for (int dir = 0; dir < 2; dir++) {
    const bool heat = dir == 0;
    printf("=== %s ===\n", heat ? "HEATING" : "COOLING");
    const float sp = heat ? 20.0f : 24.0f;
    Settings s;
    s.enabled = true;
    s.dir = heat ? DIR_HEAT : DIR_COOL;
    s.setpoint = sp;
    s.min_on_ms = 60000;
    s.min_off_ms = 60000;

    // ---------- hysteresis
    {
      Controller c;
      uint32_t now = 1000;
      c.begin(now);
      Room r(heat ? 17.0f : 27.0f, heat ? 5.0f : 32.0f, heat ? 25.0f : -25.0f);
      s.algo = ALGO_HYSTERESIS;
      s.hysteresis = 0.5f;
      Stats st = run(c, r, s, now, 6 * 3600, 3 * 3600);
      printf("hysteresis: mean=%.2f min=%.2f max=%.2f switches/3h=%ld\n", st.sum / st.n, st.mn, st.mx, st.switches);
      CHECK(std::fabs(st.sum / st.n - sp) < 0.4, "hysteresis mean off");
      CHECK(st.switches > 2, "hysteresis not cycling");
    }

    // ---------- autotune + PID
    {
      Controller c;
      uint32_t now = 1000;
      c.begin(now);
      Room r(sp + (heat ? -0.5f : 0.5f), heat ? 5.0f : 32.0f, heat ? 25.0f : -25.0f);
      s.algo = ALGO_PID;
      run(c, r, s, now, 60, 0);
      const char *err = c.start_autotune(now, s, 0.2f, RULE_TYREUS_LUYBEN, true);
      CHECK(err == nullptr, "autotune refused: %s", err ? err : "");
      uint32_t t = 0;
      while (c.tune.running() && t < 12 * 3600) {
        run(c, r, s, now, 60, 0);
        t += 60;
      }
      printf("autotune: %s after %u min\n", c.tune.message, t / 60);
      CHECK(c.tune.state == TUNE_DONE, "autotune not done");
      s.kp = c.tune.kp;
      s.ki = c.tune.ki;
      s.kd = c.tune.kd;
      s.cycle_ms = 600000;
      // setpoint step of 1 K away from the ambient side
      s.setpoint = sp + (heat ? 1.0f : -1.0f);
      Stats st = run(c, r, s, now, 12 * 3600, 6 * 3600);
      printf("PID: sp=%.1f mean=%.2f min=%.2f max=%.2f switches/6h=%ld kp=%.3f ki=%.6f kd=%.1f\n", s.setpoint,
             st.sum / st.n, st.mn, st.mx, st.switches, s.kp, s.ki, s.kd);
      CHECK(std::fabs(st.sum / st.n - s.setpoint) < 0.25, "PID mean error too large");
      CHECK(st.mx - st.mn < 1.2, "PID ripple too large");
      s.setpoint = sp;
    }
  }

  // ---------- fail-safe: invalid temperature forces relay OFF immediately (ignores min ON)
  {
    printf("=== FAIL-SAFE ===\n");
    Controller c;
    Settings s;
    s.enabled = true;
    s.algo = ALGO_HYSTERESIS;
    s.min_on_ms = 600000;
    s.min_off_ms = 0;
    uint32_t now = 1000;
    c.begin(now);
    for (int i = 0; i < 5; i++, now += 1000) c.tick(now, 15.0f, s);
    CHECK(c.relay(), "relay should be ON");
    c.tick(now, NAN, s);
    CHECK(!c.relay() && c.fault(), "relay must be OFF on fault");
    CHECK(c.status() == ST_FAULT, "status must be fault");
    now += 1000;
    c.tick(now, 15.0f, s);
    CHECK(c.relay(), "relay should restart after recovery when min_off=0");
    s.enabled = false;
    now += 1000;
    c.tick(now, 15.0f, s);
    CHECK(!c.relay() && c.status() == ST_OFF, "disabled -> off");
    printf("fail-safe checks done\n");
  }

  // ---------- overheat inhibit
  {
    Controller c;
    Settings s;
    s.enabled = true;
    s.min_on_ms = 600000;
    uint32_t now = 1000;
    c.begin(now);
    for (int i = 0; i < 3; i++, now += 1000) c.tick(now, 15.0f, s);
    s.min_off_ms = 0;
    for (int i = 0; i < 3; i++, now += 1000) c.tick(now, 15.0f, s);
    CHECK(c.relay(), "relay ON before overheat");
    s.inhibit = true;
    c.tick(now, 15.0f, s);
    CHECK(!c.relay() && c.status() == ST_OVERHEAT, "overheat forces relay OFF (ignores min ON)");
    s.inhibit = false;
    now += 1000;
    c.tick(now, 15.0f, s);
    CHECK(c.relay() && c.status() == ST_HEATING, "back to normal after overheat");
  }

  // ---------- startup grace
  {
    Controller c;
    Settings s;
    s.enabled = true;
    uint32_t now = 0;
    c.begin(now);
    c.tick(now + 5000, NAN, s);
    CHECK(c.status() == ST_STARTING && !c.fault(), "startup grace");
    c.tick(now + 25000, NAN, s);
    CHECK(c.status() == ST_FAULT, "fault after grace");
  }

  // ---------- source selection / fallback
  {
    printf("=== SOURCES ===\n");
    Sources src;
    SourceConfig cfg;
    cfg.pref = SRC_MQTT;
    cfg.mqtt_timeout_ms = 120000;
    cfg.sht_timeout_ms = 35000;
    cfg.sht_t_off = -0.5f;
    cfg.mqtt_h_off = 2.0f;
    uint32_t now = 10000;
    src.sht_temperature(21.0f, now);
    src.sht_humidity(40.0f, now);
    SourceResult r = src.select(now, cfg);
    CHECK(r.src == ACTIVE_SHT3X_FALLBACK && std::fabs(r.temperature - 20.5f) < 1e-4, "fallback before MQTT data");
    src.mqtt_reading(22.0f, NAN, NAN, now);
    r = src.select(now, cfg);
    CHECK(r.src == ACTIVE_MQTT && r.temperature == 22.0f && std::fabs(r.humidity - 40.0f) < 1e-4,
          "MQTT temp + SHT humidity (with SHT offset)");
    src.mqtt_reading(22.0f, 50.0f, NAN, now);
    r = src.select(now, cfg);
    CHECK(std::fabs(r.humidity - 52.0f) < 1e-4, "MQTT humidity offset");
    now += 30000;
    src.sht_temperature(21.0f, now);
    now += 100000;  // MQTT 130 s old, SHT 100 s old -> SHT stale too
    r = src.select(now, cfg);
    CHECK(r.src == ACTIVE_NONE && std::isnan(r.temperature), "both stale -> none");
    src.sht_temperature(21.2f, now);
    r = src.select(now, cfg);
    CHECK(r.src == ACTIVE_SHT3X_FALLBACK, "MQTT timeout -> SHT fallback");
    CHECK(!src.mqtt_reading(NAN, 40, NAN, now), "reject missing temperature");
    CHECK(!src.mqtt_reading(500, 40, NAN, now), "reject implausible temperature");
    cfg.pref = SRC_SHT3X;
    r = src.select(now, cfg);
    CHECK(r.src == ACTIVE_SHT3X, "SHT preferred");
    // ---- pressure follows the active source
    CHECK(std::isnan(r.pressure), "no pressure yet");
    src.local_pressure(1013.2f, now);
    src.local_pressure(50.0f, now);  // implausible -> ignored
    r = src.select(now, cfg);
    CHECK(std::fabs(r.pressure - 1013.2f) < 1e-3, "local QMP6988 pressure");
    cfg.pref = SRC_MQTT;
    src.mqtt_reading(21.0f, 45.0f, 1009.5f, now);
    r = src.select(now, cfg);
    CHECK(r.src == ACTIVE_MQTT && std::fabs(r.pressure - 1009.5f) < 1e-3, "MQTT pressure while MQTT active");
    src.mqtt_reading(21.0f, 45.0f, NAN, now + 200000);  // later message without pressure
    src.sht_temperature(21.0f, now + 200000);
    src.local_pressure(1012.0f, now + 200000);
    r = src.select(now + 200000, cfg);
    CHECK(r.src == ACTIVE_MQTT && std::fabs(r.pressure - 1012.0f) < 1e-3, "stale MQTT pressure -> local pressure");
    r = src.select(now + 400000, cfg);
    CHECK(r.src == ACTIVE_NONE && std::isnan(r.pressure), "everything stale -> no pressure");
    // ---- Ecowitt source
    {
      Sources s3; SourceConfig c3; uint32_t t = 1000;
      c3.pref = SRC_ECOWITT; c3.mqtt_t_off = 0.5f;
      s3.sht_temperature(20.0f, t); s3.local_pressure(943.0f, t);
      SourceResult q = s3.select(t, c3);
      CHECK(q.src == ACTIVE_SHT3X_FALLBACK, "Ecowitt selected, no data yet -> ENV III fallback");
      s3.mqtt_reading(30.0f, 40.0f, 1000.0f, t);  // a JSON sensor must not be used for Ecowitt
      q = s3.select(t, c3);
      CHECK(q.src == ACTIVE_SHT3X_FALLBACK, "JSON data ignored while Ecowitt is selected");
      CHECK(s3.ecowitt_reading(23.7f, 52.0f, 1017.9f, 943.1f, t), "Ecowitt reading accepted");
      q = s3.select(t, c3);
      CHECK(q.src == ACTIVE_ECOWITT && std::fabs(q.temperature - 24.2f) < 1e-3 && q.humidity == 52.0f &&
            std::fabs(q.pressure - 1017.9f) < 1e-3 && q.pressure_sea_level && q.pressure_src == PRES_ECOWITT_REL,
            "Ecowitt active (offset, humidity, relative pressure)");
      c3.ecowitt_relative = false;
      q = s3.select(t + 1000, c3);  // no new message needed
      CHECK(std::fabs(q.pressure - 943.1f) < 1e-3 && !q.pressure_sea_level && q.pressure_src == PRES_ECOWITT_ABS,
            "Ecowitt absolute pressure selected immediately");
      CHECK(std::fabs(s3.ecowitt_pressure(true) - 1017.9f) < 1e-3 && std::fabs(s3.ecowitt_pressure(false) - 943.1f) < 1e-3,
            "both Ecowitt pressures kept");
      CHECK(std::string(pressure_source_text(PRES_ECOWITT_ABS)) == "Ecowitt, absolute", "pressure source text");
      q = s3.select(t + 121000, c3);
      CHECK(q.src == ACTIVE_NONE, "Ecowitt timeout and stale ENV III -> none");
      s3.sht_temperature(20.0f, t + 121000);
      q = s3.select(t + 121000, c3);
      CHECK(q.src == ACTIVE_SHT3X_FALLBACK, "Ecowitt timeout -> ENV III fallback");
      CHECK(std::string(source_text(ACTIVE_ECOWITT)) == "Ecowitt", "source text");
    }
    // ---- sea-level reduction (ISA), applied per source
    CHECK(std::fabs(sea_level_pressure(1013.25f, 0.0f) - 1013.25f) < 1e-3, "altitude 0 -> unchanged");
    CHECK(std::fabs(sea_level_pressure(977.2f, 300.0f) - 1013.2f) < 0.5f, "300 m: 977.2 -> ~1013.2 hPa");
    CHECK(std::fabs(sea_level_pressure(898.7f, 1000.0f) - 1013.2f) < 0.6f, "1000 m: 898.7 -> ~1013.2 hPa");
    {
      Sources s2; SourceConfig c2; uint32_t t = 5000;
      c2.pref = SRC_MQTT; c2.altitude_m = 300.0f;
      s2.sht_temperature(21.0f, t); s2.local_pressure(977.2f, t);
      s2.mqtt_reading(21.0f, 45.0f, 1013.0f, t);
      c2.sea_level_mqtt = false; c2.sea_level_local = true;
      SourceResult q = s2.select(t, c2);
      CHECK(std::fabs(q.pressure - 1013.0f) < 1e-3, "MQTT flag off -> MQTT pressure unchanged");
      c2.sea_level_mqtt = true;
      q = s2.select(t, c2);
      CHECK(q.pressure > 1040.0f, "MQTT flag on -> MQTT pressure reduced");
      CHECK(q.pressure_src == PRES_MQTT_SEA, "pressure source: MQTT reduced");
      CHECK(pressure_source_label(PRES_MQTT_SEA, 300.0f) == "MQTT, sea level (300 m)", "pressure label with altitude");
      CHECK(pressure_source_label(PRES_MQTT_SEA, 0.0f) == "MQTT, sea level (altitude 0 m: not reduced)", "pressure label altitude 0");
      CHECK(pressure_source_label(PRES_ECOWITT_REL, 0.0f) == "Ecowitt, relative", "pressure label Ecowitt");
      {
        Sources s4; uint32_t t4 = 9000;  // MQTT JSON without pressure -> local QMP6988 is shown
        s4.sht_temperature(21.0f, t4); s4.local_pressure(977.2f, t4);
        s4.mqtt_reading(21.0f, 45.0f, NAN, t4);
        SourceConfig c4 = c2; c4.sea_level_local = false;
        SourceResult q4 = s4.select(t4, c4);
        CHECK(q4.src == ACTIVE_MQTT && q4.pressure_src == PRES_LOCAL && std::fabs(q4.pressure - 977.2f) < 1e-3,
              "MQTT without pressure -> ENV III pressure, reported as such");
      }
      c2.pref = SRC_SHT3X;
      q = s2.select(t, c2);
      CHECK(std::fabs(q.pressure - 1013.2f) < 0.5f, "local flag on -> QMP6988 reduced to sea level");
      c2.sea_level_local = false;
      q = s2.select(t, c2);
      CHECK(std::fabs(q.pressure - 977.2f) < 1e-3, "local flag off -> station pressure");
    }
    printf("source checks done\n");
  }

  // ---------- LED
  {
    LedInputs in;
    in.ap = true;
    RGB c = led_color(0, in);
    CHECK(c.r == 255 && c.g == 0 && c.b == 0, "AP red");
    in = LedInputs{};
    in.wifi = true;
    in.enabled = true;
    in.pid = true;
    in.relay = true;
    c = led_color(1000, in);
    CHECK(c.g == 255 && c.r == 0, "PID green");
    in.pid = false;
    c = led_color(1000, in);
    CHECK(c.b == 255 && c.r == 0, "hysteresis light blue");
    in.fault = true;
    c = led_color(1000, in);
    CHECK(c.r == 150 && c.b == 255 && c.g == 0, "fault purple");
  }

  printf("\n=== AUTOTUNE OPTIONS ===\n");
  {
    // averaged cycles: 1 is quicker, 5 takes longer; results close to each other
    Settings s;
    s.enabled = true;
    s.dir = DIR_HEAT;
    s.setpoint = 20.0f;
    s.algo = ALGO_PID;
    s.min_on_ms = s.min_off_ms = 60000;
    float ku[2] = {0, 0};
    uint32_t dur[2] = {0, 0};
    const int cyc[2] = {1, 5};
    for (int k = 0; k < 2; k++) {
      Controller c;
      uint32_t now = 1000;
      c.begin(now);
      Room r(19.5f, 5.0f, 25.0f);
      run(c, r, s, now, 60, 0);
      CHECK(c.start_autotune(now, s, 0.2f, RULE_TYREUS_LUYBEN, true, 4 * AutoTune::HOUR_MS, 4 * AutoTune::HOUR_MS, cyc[k]) == nullptr,
            "autotune start (%d cycles)", cyc[k]);
      uint32_t t = 0;
      bool saw_progress = false;
      while (c.tune.running() && t < 48 * 3600) {
        run(c, r, s, now, 60, 0);
        t += 60;
        char want[40];
        std::snprintf(want, sizeof(want), "of %d measured", cyc[k] + 1);
        if (std::string(c.tune.message).find(want) != std::string::npos) saw_progress = true;
      }
      printf("  %d cycle(s): %s after %u min\n", cyc[k], c.tune.message, t / 60);
      CHECK(c.tune.state == TUNE_DONE, "autotune with %d cycles not done", cyc[k]);
      CHECK(saw_progress, "progress shows the cycles needed (%d)", cyc[k] + 1);
      ku[k] = c.tune.ku;
      dur[k] = t;
    }
    CHECK(dur[0] < dur[1], "1 cycle is quicker than 5 (%u < %u min)", dur[0] / 60, dur[1] / 60);
    CHECK(std::fabs(ku[0] - ku[1]) < 0.3f * ku[1], "Ku consistent: %.3f vs %.3f", ku[0], ku[1]);

    // phase limits: a weak heater cannot pass setpoint + band -> fails after the rise limit
    {
      Controller c;
      uint32_t now = 1000;
      c.begin(now);
      Room r(18.0f, 5.0f, 14.0f);  // max ~19 C, setpoint 20 C never reached
      run(c, r, s, now, 60, 0);
      c.start_autotune(now, s, 0.2f, RULE_TYREUS_LUYBEN, true, 2 * AutoTune::HOUR_MS, 6 * AutoTune::HOUR_MS, 3);
      uint32_t t = 0;
      while (c.tune.running() && t < 10 * 3600) { run(c, r, s, now, 60, 0); t += 60; }
      printf("  weak heater: %s after %u min\n", c.tune.message, t / 60);
      CHECK(c.tune.state == TUNE_FAILED && std::string(c.tune.message).find("did not rise above setpoint + band within 2 h") !=
                std::string::npos, "rise limit 2 h reported");
      CHECK(t >= 120 * 60 && t <= 125 * 60, "failed right after 2 h (%u min)", t / 60);
    }
    {
      // slow cooling (well insulated house): the fall limit applies to the relay OFF phase
      Controller c;
      uint32_t now = 1000;
      c.begin(now);
      Room r(21.0f, 19.5f, 25.0f);  // outside almost at the setpoint: cools very slowly
      r.tau = 72000;
      run(c, r, s, now, 60, 0);
      c.start_autotune(now, s, 0.2f, RULE_TYREUS_LUYBEN, true, 4 * AutoTune::HOUR_MS, 3 * AutoTune::HOUR_MS, 3);
      uint32_t t = 0;
      while (c.tune.running() && t < 10 * 3600) { run(c, r, s, now, 60, 0); t += 60; }
      printf("  slow cooling: %s after %u min\n", c.tune.message, t / 60);
      CHECK(c.tune.state == TUNE_FAILED && std::string(c.tune.message).find("did not fall below setpoint - band within 3 h (relay OFF)") !=
                std::string::npos, "fall limit 3 h reported");
    }
    {
      // limits are clamped to 1..24 h and cycles to 1..5
      AutoTune a;
      a.start(0, 20, 1, 0.2f, RULE_TYREUS_LUYBEN, 0, 99 * AutoTune::HOUR_MS, 9);
      a.step(0, 21.0f);                        // starts OFF (above setpoint)
      a.step(AutoTune::HOUR_MS + 1000, 21.0f);  // > 1 h without a fall: rise limit clamped to 1 h is not this phase
      CHECK(a.running(), "fall phase uses the fall limit (clamped to 24 h), not the rise one");
      a.step(25 * AutoTune::HOUR_MS, 21.0f);
      CHECK(!a.running() && std::string(a.message).find("within 24 h") != std::string::npos, "fall limit clamped to 24 h");
    }
    {
      // a sensor with 0.1 degC steps: the readings bounce exactly at setpoint +/- band, so the
      // amplitude equals the band; the result is flagged (Ku underestimated)
      for (int over = 0; over < 2; over++) {
        AutoTune a;
        a.start(0, 20.0f, 1, 0.2f, RULE_TYREUS_LUYBEN, 4 * AutoTune::HOUR_MS, 4 * AutoTune::HOUR_MS, 2);
        const float top = over ? 20.4f : 20.2f, bottom = over ? 19.6f : 19.8f;
        float t = 19.7f;
        uint32_t now = 0;
        bool up = true;
        for (int i = 0; i < 400 && a.running(); i++) {
          a.step(now, t);
          now += 60000;
          if (up && t >= top - 0.001f) up = false;
          else if (!up && t <= bottom + 0.001f) up = true;
          t = std::round((t + (up ? 0.1f : -0.1f)) * 10.0f) / 10.0f;
        }
        const bool flagged = std::string(a.message).find("noise band") != std::string::npos;
        printf("  amplitude %s: %s\n", over ? "0.4" : "= band", a.message);
        CHECK(a.state == TUNE_DONE, "relay test with quantized readings completed (%s)", over ? "overshoot" : "at band");
        if (over)
          CHECK(!flagged && std::fabs(a.amplitude - 0.4f) < 0.01f, "amplitude past the band: no note");
        else
          CHECK(flagged && std::fabs(a.ku - 4 * 0.5f / (float) (M_PI * 0.2f)) < 0.01f, "amplitude = band: Ku = 4d/(pi*band), note shown");
      }
    }
  }

  printf("\n10) weekly schedule\n");
  {
    Schedule sc;
    CHECK(sc.at(0, 5) == 17.0f && sc.at(0, 6) == 20.0f && sc.at(5, 6) == 17.0f && sc.at(5, 7) == 20.0f && sc.at(6, 23) == 17.0f,
          "default program (weekdays from 06, weekend from 07, 17 at night)");
    const std::string d0 = sc.day_string(0);
    CHECK(d0.size() < 128 && std::count(d0.begin(), d0.end(), ',') == 23 && d0.rfind("17.0,", 0) == 0, "day text: 24 values");
    int16_t v[24];
    CHECK(Schedule::parse_day(d0, v, 5, 35) && std::memcmp(v, sc.t[0], sizeof(v)) == 0, "format/parse round trip");
    CHECK(!Schedule::parse_day("20,20", v, 5, 35), "23 values missing -> rejected");
    CHECK(!Schedule::parse_day(d0 + ",20.0", v, 5, 35), "25 values -> rejected");
    CHECK(!Schedule::parse_day("20.0,abc" + d0.substr(4), v, 5, 35), "garbage -> rejected");
    std::string spaced = "18 18 18 18 18 18 21.5;21.5;21.5;21.5;21.5;21.5;21.5;21.5;21.5;21.5;21.5;21.5;21.5;21.5;21.5;21.5;99;2";
    CHECK(Schedule::parse_day(spaced, v, 5, 35) && v[0] == 180 && v[6] == 215 && v[22] == 350 && v[23] == 50,
          "spaces / semicolons accepted, values clamped to 5..35");
    CHECK(day_index("monday") == 0 && day_index("sun") == 6 && day_index("3") == 2 && day_index("x") == -1, "day keys");

    Chrono ch;
    ChronoInput in;
    float out = 0;
    in.enabled = false;
    CHECK(!ch.update(in, sc, out) && ch.status == "Manual", "manual mode: nothing applied");
    in.enabled = true;
    CHECK(!ch.update(in, sc, out) && ch.status.find("Clock not synchronized") == 0, "no clock: setpoint kept");
    in.clock_valid = true;
    in.day = 0; in.hour = 5; in.setpoint = 21.0f;
    CHECK(ch.update(in, sc, out) && out == 17.0f && ch.status.find("Program 17.0") == 0 &&
              ch.status.find("until Mon 06:00") != std::string::npos, "schedule started: program applied, next change shown");
    in.setpoint = 17.0f;
    CHECK(!ch.update(in, sc, out) && !ch.override_active, "same hour: nothing to do");
    in.setpoint = 19.0f;  // manual change from the dial
    CHECK(!ch.update(in, sc, out) && ch.override_active && ch.status.find("Override 19.0") == 0, "manual change = override");
    in.hour = 6;
    CHECK(ch.update(in, sc, out) && out == 20.0f, "program change at 06:00 ends the override");
    in.setpoint = 20.0f;
    in.hour = 7;
    CHECK(!ch.update(in, sc, out), "07:00 same value: no write");
    in.setpoint = 21.0f;
    ch.update(in, sc, out);
    in.hour = 8;
    CHECK(!ch.update(in, sc, out) && ch.override_active, "override kept while the program value does not change");
    sc.t[0][8] = 205;  // current hour edited in the schedule page
    CHECK(ch.update(in, sc, out) && out == 20.5f, "edit of the current hour applied at once");
    in.setpoint = 20.5f;
    in.paused = true;
    CHECK(!ch.update(in, sc, out) && ch.status.find("Paused") == 0, "paused during auto-tune");
    in.paused = false;
    in.setpoint = 22.0f;  // the tuning left another setpoint
    CHECK(ch.update(in, sc, out) && out == 20.5f, "program re-applied after the pause");
    Schedule flat;
    for (auto &d : flat.t) for (auto &x : d) x = 190;
    Chrono c2;
    in.setpoint = 19.0f;
    c2.update(in, flat, out);
    CHECK(c2.status == "Program 19.0 °C (all week)", "constant program");
    in.day = 6; in.hour = 23;
    in.setpoint = 17.0f;
    Chrono c3;
    c3.update(in, sc, out);
    CHECK(c3.status.find("until Mon 06:00") != std::string::npos, "next change wraps to Monday");
  }

  printf("\n11) clock helpers\n");
  {
    int64_t e = 0;
    CHECK(parse_utc_datetime("2026-11-22 03:36:28", e) && e == 1795318588LL, "Ecowitt dateutc -> epoch");
    CHECK(parse_utc_datetime("2024-02-29 12:00:00", e) && e == 1709208000LL, "leap day");
    CHECK(!parse_utc_datetime("now", e) && !parse_utc_datetime("2026-13-01 00:00:00", e), "invalid dates rejected");
  }

  printf("\n12) control profiles\n");
  {
    // factory values
    const ControlProfile hp = default_profile(PROFILE_HEAT_PUMP), bo = default_profile(PROFILE_BOILER),
                         cu = default_profile(PROFILE_CUSTOM);
    CHECK(!hp.relay && bo.relay && cu.relay && !hp.opentherm && !bo.opentherm && !cu.opentherm && !cu.trv && cu.relay_threshold == 0,
          "default outputs: relay off for the heat pump, on for the others");
    CHECK(hp.min_on_s == 900 && hp.min_off_s == 900 && hp.cycle_min == 60 && hp.tune_cycles == 2, "heat pump: long cycles");
    // log line "Output ON / OFF" (log text: English in both versions)
    const std::string on = std::string("relay") + " ON";
    CHECK(control_text(ALGO_PID, 0.545f) == "PID 54.5 %" && control_text(ALGO_PID, NAN) == "PID" &&
          control_text(ALGO_HYSTERESIS, 0.5f) == std::string("hyster") + "esis", "log: algorithm and PID output");
    CHECK(output_where(true, true, true, false, 0) == on + ", MQTT ON", "log: relay and MQTT");
    CHECK(output_where(false, false, true, false, 0) == "MQTT ON", "log: relay not used");
    CHECK(output_where(false, false, true, true, 42.0f) == "MQTT ON, OpenTherm flow setpoint 42.0 C", "log: OpenTherm flow setpoint");
    CHECK(output_where(true, true, true, true, 0) == on + ", MQTT ON, OpenTherm heating off", "log: relay and OpenTherm");
    for (int p = 0; p < PROFILE_COUNT; p++) {
      const ControlProfile f = default_profile(p);
      CHECK(f.min_on_s + f.min_off_s < f.cycle_min * 60.0f * 0.75f,
            "factory profile %d: minimum times leave a usable PID range in the cycle", p);
    }
    CHECK(format_profile(cu) == format_profile(ControlProfile()), "custom = historical defaults");
    // "output" of the MQTT messages: the words of the older versions, in both directions
    for (const char *w : {"relay", "mqtt", "both", "opentherm"}) {
      bool r = false, o = false;
      CHECK(parse_output(w, r, o) && output_key(r, o) == std::string(std::string(w) == "relay" ? "both" : w), "output '%s'", w);
    }
    {
      bool r = false, o = true;
      CHECK(parse_output("Relay + MQTT", r, o) && r && !o && parse_output("1", r, o) && !r && !o && parse_output(" OT ", r, o) && !r && o,
            "output: other spellings");
      CHECK(!parse_output("", r, o) && !parse_output("4", r, o) && !parse_output("trv", r, o) && !r && o, "output: unknown words refused");
    }
    // text round trip
    ControlProfile x = hp;
    x.algorithm = ALGO_PID;
    x.relay = x.opentherm = x.trv = true; x.relay_threshold = 35;
    x.kp = 1.2345f; x.ki = 0.000321f; x.kd = 12.5f; x.tune_rule = RULE_NO_OVERSHOOT; x.tune_band = 0.35f;
    ControlProfile y;
    const std::string txt = format_profile(x);
    CHECK(parse_profile(txt, y) && format_profile(y) == txt && y.relay && y.opentherm && y.trv && y.relay_threshold == 35 && txt.size() < 120,
          "profile text round trip: %s", txt.c_str());
    CHECK(!parse_profile("", y) && !parse_profile("1,0,2", y) && !parse_profile("1" + txt.substr(1), y) && !parse_profile("3" + txt.substr(1), y) &&
          !parse_profile(txt + ",5", y) && !parse_profile("1,0,2,abc,0.5,0.0005,0,10,60,60,1,0.2,4,4,3", y), "invalid texts rejected");
    // texts stored by v1.14.0 and older: "Output" was a list (relay / MQTT / both / OpenTherm)
    const bool old_relay[] = {true, false, true, false}, old_ot[] = {false, false, false, true};
    for (int o = 0; o < 4; o++) {
      const std::string old = "1,1," + std::to_string(o) + ",0.3,1.2000,0.000300,5.00,60,900,900,2,0.35,8,8,2";
      CHECK(parse_profile(old, y) && y.relay == old_relay[o] && y.opentherm == old_ot[o] && !y.trv && y.relay_threshold == 0 &&
            y.algorithm == ALGO_PID && y.hysteresis == 0.3f && y.kp == 1.2f && y.ki == 0.0003f && y.kd == 5.0f && y.cycle_min == 60 &&
            y.min_on_s == 900 && y.min_off_s == 900 && y.tune_rule == RULE_NO_OVERSHOOT && y.tune_band == 0.35f && y.tune_rise_h == 8 &&
            y.tune_fall_h == 8 && y.tune_cycles == 2, "profile of an older version, output %d", o);
    }
    CHECK(parse_profile("2,7,99,500,99,500,5,1e9,0,-5,99999,9,9,0,99,0", y) && y.relay && y.opentherm && y.trv && y.relay_threshold == 100,
          "outputs and threshold clamped");
    CHECK(parse_profile("1,7,9,99,500,5,1e9,0,-5,99999,9,9,0,99,0", y) && y.algorithm == 1 && y.opentherm && y.hysteresis == 5.0f &&
          y.kp == 100.0f && y.ki == 1.0f && y.cycle_min == 1.0f && y.min_on_s == 0 && y.min_off_s == 1800 && y.tune_rule == 2 &&
          y.tune_rise_h == 1 && y.tune_fall_h == 24 && y.tune_cycles == 1, "out-of-range values clamped");
    // bank: boot adoption, edits, switching
    ProfileBank b;
    ControlProfile cur = default_profile(PROFILE_CUSTOM);
    CHECK(!b.ready() && !b.update(cur), "no update before the boot adoption");
    b.restore(PROFILE_HEAT_PUMP, "");          // first boot after the update: nothing stored
    b.restore(PROFILE_BOILER, "garbage");
    b.restore(PROFILE_CUSTOM, "");
    cur.kp = 0.9f;                             // values restored in the entities (user's settings)
    b.adopt(PROFILE_CUSTOM, cur);
    CHECK(b.ready() && b.loaded == PROFILE_CUSTOM && b.p[PROFILE_CUSTOM].kp == 0.9f, "user's settings kept in the active profile");
    CHECK(format_profile(b.p[PROFILE_BOILER]) == format_profile(bo), "invalid stored text -> factory values");
    CHECK(!b.update(cur), "no change, no update");
    cur.hysteresis = 0.7f;
    CHECK(b.update(cur) && b.p[PROFILE_CUSTOM].hysteresis == 0.7f, "edit stored in the active profile");
    ControlProfile load = b.select(PROFILE_HEAT_PUMP, cur);
    CHECK(b.loaded == PROFILE_HEAT_PUMP && format_profile(load) == format_profile(hp), "switch loads the heat pump values");
    CHECK(b.p[PROFILE_CUSTOM].hysteresis == 0.7f && b.p[PROFILE_CUSTOM].kp == 0.9f, "previous profile kept");
    load.kp = 2.0f;                            // autotune result in the heat pump profile
    b.update(load);
    ControlProfile back = b.select(PROFILE_CUSTOM, load);
    CHECK(back.kp == 0.9f && back.hysteresis == 0.7f && b.p[PROFILE_HEAT_PUMP].kp == 2.0f, "switching back restores each profile");
    ProfileBank b2;                            // reboot: texts restored
    b2.restore(PROFILE_HEAT_PUMP, format_profile(b.p[PROFILE_HEAT_PUMP]));
    CHECK(b2.p[PROFILE_HEAT_PUMP].kp == 2.0f && !b2.p[PROFILE_HEAT_PUMP].relay, "profile restored from its text");

    // controller: a profile change resets the algorithms and stops the auto-tune
    Settings s;
    s.enabled = true;
    s.setpoint = 20.0f;
    s.profile = PROFILE_BOILER;
    Controller c;
    uint32_t now = 1000;
    c.begin(now);
    Room r(19.5f, 5.0f, 25.0f);
    run(c, r, s, now, 60, 0);
    CHECK(c.start_autotune(now, s, 0.2f, RULE_TYREUS_LUYBEN, true) == nullptr && c.tune.running(), "autotune started");
    run(c, r, s, now, 30, 0);
    s.profile = PROFILE_HEAT_PUMP;
    run(c, r, s, now, 2, 0);
    CHECK(!c.tune.running() && std::string(c.tune.message).find("control profile changed") != std::string::npos,
          "profile change stops the auto-tune (%s)", c.tune.message);
  }

  printf("\n13) setpoint maximum and the weekly program\n");
  {
    Schedule sc;
    for (int h = 0; h < 24; h++) sc.t[0][h] = 450;  // 45.0 on Monday (water temperature)
    ChronoInput in;
    in.enabled = in.clock_valid = true;
    in.day = 0; in.hour = 10;
    in.setpoint = 20.0f;
    in.max_setpoint = 40.0f;
    Chrono ch;
    float out = NAN;
    CHECK(ch.update(in, sc, out) && out == 40.0f && ch.scheduled == 40.0f, "program value capped at the setpoint maximum");
    in.setpoint = 40.0f;
    ch.update(in, sc, out);
    CHECK(!ch.override_active && ch.status.find("Program 40.0") == 0, "capped value is not an override (%s)", ch.status.c_str());
    in.max_setpoint = NAN;
    ch.reapply();
    CHECK(ch.update(in, sc, out) && out == 45.0f, "no cap: program value applied");
  }

  printf("\n14) OpenTherm: modulating output (flow setpoint)\n");
  {
    const float tmin = 30.0f, tmax = 60.0f;
    Settings s;
    s.enabled = true;
    s.algo = ALGO_HYSTERESIS;  // ignored: OpenTherm always uses the PID
    s.opentherm = true;
    s.setpoint = 20.0f;
    s.kp = 0.5f;
    s.ki = 0.0005f;
    s.min_on_ms = 300000;
    s.min_off_ms = 300000;
    Controller c;
    uint32_t now = 1000;
    c.begin(now);
    // room heated by the boiler: power ~ flow temperature above the room
    Room r(17.0f, 5.0f, 25.0f);
    Stats st;
    long ch_switches = 0;
    bool last_ch = false;
    float fmin = 1e9f, fmax = -1e9f;
    bool range_ok = true, same = true;
    for (uint32_t i = 0; i < 12 * 3600; i++) {
      c.tick(now, std::round(r.sensor * 100.0f) / 100.0f, s);
      const float f = c.flow_setpoint(tmin, tmax);
      if (c.boiler() && (f < tmin - 1e-3f || f > tmax + 1e-3f)) range_ok = false;
      if (!c.boiler() && f != 0.0f) range_ok = false;
      const float power = f > 0 ? clampv((f - r.T) / (tmax - 20.0f), 0.0f, 1.0f) : 0.0f;
      r.heat += (power - r.heat) / r.lag_s;
      r.T += 1.0f / r.tau * (r.Tout + r.gain * r.heat - r.T);
      r.sensor += (r.T - r.sensor) / r.sens_s;
      same &= c.relay() == c.boiler();
      if (c.boiler() != last_ch) {
        last_ch = c.boiler();
        if (i >= 6 * 3600) ch_switches++;
      }
      if (i >= 6 * 3600) {
        st.add(r.sensor);
        if (f > 0) { fmin = std::min(fmin, f); fmax = std::max(fmax, f); }
      }
      now += 1000;
    }
    printf("OpenTherm: mean=%.2f min=%.2f max=%.2f CH switches/6h=%ld flow %.1f..%.1f\n", st.sum / st.n, st.mn, st.mx,
           ch_switches, fmin, fmax);
    CHECK(c.pid_active(), "OpenTherm forces the PID");
    CHECK(same, "threshold 0: the relay is ON whenever the boiler heats");
    CHECK(range_ok, "flow setpoint within the range while enabled, 0 while disabled");
    CHECK(std::fabs(st.sum / st.n - s.setpoint) < 0.2, "OpenTherm mean error too large");
    CHECK(st.mx - st.mn < 0.5, "OpenTherm ripple too large (%.2f)", st.mx - st.mn);
    CHECK(ch_switches <= 2, "OpenTherm should modulate, not cycle (%ld switches)", ch_switches);
    CHECK(fmax - fmin < 15.0f && fmin >= tmin, "flow setpoint modulates inside the range");
    // room above the setpoint: heating disabled (after the minimum ON time)
    s.setpoint = 15.0f;
    for (int i = 0; i < 1800; i++) { c.tick(now, 20.0f, s); now += 1000; }
    CHECK(!c.relay() && !c.boiler() && c.flow_setpoint(tmin, tmax) == 0.0f, "warm room: heating disabled, setpoint 0");
    // sensor fault: immediately 0
    s.setpoint = 25.0f;
    s.min_off_ms = 0;
    for (int i = 0; i < 120; i++) { c.tick(now, 18.0f, s); now += 1000; }
    CHECK(c.relay() && c.boiler() && c.flow_setpoint(tmin, tmax) > tmin, "cold room: heating enabled above the minimum");
    c.tick(now, NAN, s);
    now += 1000;
    CHECK(!c.relay() && !c.boiler() && c.flow_setpoint(tmin, tmax) == 0.0f, "fault: setpoint 0 at once (ignores the minimum ON time)");
    // auto-tune: ON / OFF at the maximum flow temperature
    for (int i = 0; i < 60; i++) { c.tick(now, 18.0f, s); now += 1000; }
    CHECK(c.start_autotune(now, s, 0.2f, RULE_TYREUS_LUYBEN, true) == nullptr, "auto-tune accepted on OpenTherm");
    c.tick(now, 18.0f, s);
    now += 1000;
    CHECK(c.relay() && c.boiler() && c.flow_setpoint(tmin, tmax) == tmax, "auto-tune heats at the maximum flow temperature");
    c.stop_autotune();
    // reversed limits are put in order
    CHECK(c.flow_setpoint(60.0f, 30.0f) >= 30.0f, "reversed limits");
    // Cooling mode: the boiler never heats, the relay and MQTT follow the request of cold
    {
      Settings k = s;
      k.dir = DIR_COOL;
      k.setpoint = 20.0f;
      Controller ck;
      uint32_t t = 1000;
      ck.begin(t);
      bool flow = false;
      for (int i = 0; i < 600; i++) { ck.tick(t, 26.0f, k); flow |= ck.boiler() || ck.flow_setpoint(tmin, tmax) > 0; t += 1000; }
      CHECK(!flow && !ck.fault(), "OpenTherm in Cooling mode: heating of the boiler off, setpoint 0");
      CHECK(ck.relay() && ck.active() && ck.pid_output() > 0.9f && ck.status() == ST_COOLING, "warm room in Cooling mode: relay and MQTT ON");
      for (int i = 0; i < 1800; i++) { ck.tick(t, 18.0f, k); t += 1000; }
      CHECK(!ck.relay() && ck.status() == ST_IDLE, "cold room in Cooling mode: OFF");
      k.dir = DIR_HEAT;
      for (int i = 0; i < 600; i++) { ck.tick(t, 18.0f, k); t += 1000; }
      CHECK(ck.boiler() && ck.relay() && ck.flow_setpoint(tmin, tmax) > tmin && ck.status() == ST_HEATING, "back to Heating: the boiler heats");
      k.dir = DIR_COOL;
      ck.tick(t, 18.0f, k);
      t += 1000;
      CHECK(!ck.boiler() && ck.flow_setpoint(tmin, tmax) == 0.0f, "to Cooling: boiler off at once, whatever the minimum ON time");
      CHECK(ck.start_autotune(t, k, 0.2f, RULE_TYREUS_LUYBEN, true) == nullptr, "auto-tune in Cooling mode, with the relay and MQTT");
    }
    // relay output: the same settings without OpenTherm stay hysteresis
    Settings h = s;
    h.opentherm = false;
    Controller c2;
    c2.tick(now, 18.0f, h);
    CHECK(!c2.pid_active(), "without OpenTherm the selected algorithm is kept");
    // link state
    CHECK(ot_link(false, 100000, 0, false) == OT_UNUSED, "link: unused");
    CHECK(ot_link(false, 100000, 95000, false) == OT_CONNECTED_UNUSED, "link: connected but unused");
    CHECK(ot_link(true, 20000, 0, false) == OT_WAITING, "link: waiting after boot");
    CHECK(ot_link(true, 100000, 0, false) == OT_NO_RESPONSE, "link: never answered");
    CHECK(ot_link(true, 100000, 60000, false) == OT_NO_RESPONSE, "link: answers stopped");
    CHECK(ot_link(true, 100000, 99000, true) == OT_FAULT, "link: boiler fault");
    CHECK(ot_link(true, 100000, 99000, false) == OT_OK && std::string(ot_link_text(OT_OK, true)) == "Connected, flame on",
          "link: ok");
    CHECK(!ot_silent(100000, 0), "silent: never answered, nothing to clear");
    CHECK(!ot_silent(100000, 75000), "silent: answered 25 s ago, readings kept");
    CHECK(ot_silent(100000, 65000) && ot_silent(100000, 1), "silent: 35 s without answers, readings cleared");
    CHECK(ot_silent(100000, 65000) == (ot_link(true, 100000, 65000, false) == OT_NO_RESPONSE),
          "silent exactly when the link shows no response");
  }

  printf("\n15) relay threshold with the modulating outputs\n");
  {
    // relay state for a constant PID output: P only, output = kp * error
    auto level = [](Controller &c, Settings s, uint32_t &now, float percent) {
      s.kp = 1.0f;
      s.ki = s.kd = 0;
      s.min_on_ms = s.min_off_ms = 0;
      s.setpoint = 20.0f;
      for (int i = 0; i < 30; i++) { c.tick(now, 20.0f - percent / 100.0f, s); now += 1000; }
      return c.relay();
    };
    for (int out = 1; out < 4; out++) {  // OpenTherm, TRV, both
      Settings s;
      s.enabled = true;
      s.opentherm = out & 1;
      s.trv = out & 2;
      s.relay_threshold = 30;
      Controller c;
      uint32_t now = 1000;
      c.begin(now);
      CHECK(!level(c, s, now, 0) && !level(c, s, now, 29), "outputs %d: below 30 %% the relay stays OFF", out);
      CHECK(c.boiler() == s.opentherm && c.active() == s.opentherm && c.status() == (s.opentherm ? ST_HEATING : ST_IDLE),
            "outputs %d: below the threshold only OpenTherm works", out);
      CHECK(level(c, s, now, 30) && level(c, s, now, 26), "outputs %d: ON at 30 %%, still ON at 26 %%", out);
      CHECK(!level(c, s, now, 25) && !level(c, s, now, 29), "outputs %d: OFF at 25 %%, until 30 %% again", out);
      CHECK(level(c, s, now, 100), "outputs %d: full output", out);
      s.relay_threshold = 100;
      CHECK(!level(c, s, now, 94) && !level(c, s, now, 99) && level(c, s, now, 100), "outputs %d: threshold 100 %%", out);
      for (int t : {0, 1}) {
        s.relay_threshold = t;
        level(c, s, now, 0);
        CHECK(!c.relay() && level(c, s, now, 1.5f) && level(c, s, now, 0.5f) && !level(c, s, now, 0), "outputs %d: threshold %d = any request", out, t);
      }
      s.relay_threshold = 3;
      CHECK(!level(c, s, now, 2) && level(c, s, now, 3) && level(c, s, now, 0.5f) && !level(c, s, now, 0), "outputs %d: threshold 3 %%", out);
      c.tick(now, NAN, s);
      CHECK(!c.active(), "outputs %d: fault, everything OFF at once", out);
    }
    {  // neither OpenTherm nor TRV: pulses of the PID or hysteresis, the threshold is ignored
      Settings s;
      s.enabled = true;
      s.algo = ALGO_PID;
      s.setpoint = 20.0f;
      s.ki = 0;
      s.kp = 1.0f;
      s.min_on_ms = s.min_off_ms = 0;
      s.relay_threshold = 90;
      Controller c;
      uint32_t now = 1000;
      c.begin(now);
      int on = 0;
      for (int i = 0; i < 6000; i++) { c.tick(now, 19.7f, s); on += c.relay(); now += 1000; }
      CHECK(std::abs(on - 1800) < 40, "PID without OpenTherm and TRV: 30 %% of the time ON (%d s of 6000)", on);
      CHECK(!c.boiler() && c.flow_setpoint(30, 60) == 0, "no OpenTherm: no flow setpoint");
      s.algo = ALGO_HYSTERESIS;
      c.tick(now, 19.7f, s);
      CHECK(c.relay() && !c.pid_active(), "hysteresis: ON below the band");
    }
    // a sensor with 0.1 degC steps and a day of slow outside temperature: few switches
    Settings s;
    s.enabled = s.opentherm = true;
    s.setpoint = 20.0f;
    s.relay_threshold = 35;
    Controller c;
    uint32_t now = 1000, sw = 0;
    c.begin(now);
    double T = 20, heat = 800;
    bool last = false;
    unsigned rnd = 1;
    for (long i = 0; i < 86400L * 4; i++, now += 1000) {
      const double tout = 8 + 4 * std::sin(2 * M_PI * i / 86400.0);
      rnd = rnd * 1103515245u + 12345u;
      const double noise = (((rnd >> 16) & 1023) / 1023.0 - 0.5) * 0.04;
      c.tick(now, (float) (std::round((T + noise) * 10) / 10), s);
      heat += (c.heat_output() * 3000 - heat) / 900.0;
      T += (heat + 200 - 100 * (T - tout)) / 8e6;
      if (i > 86400 && c.relay() != last) sw++;
      last = c.relay();
    }
    printf("relay switches with the threshold at 35 %%: %u in 3 days\n", (unsigned) sw);
    CHECK(sw >= 2 && sw <= 15, "the band below the threshold keeps the relay quiet (%u switches)", (unsigned) sw);
  }

  printf("\n15b) radiator valves: opening of the own room\n");
  {
    Settings s;
    s.enabled = s.trv = true;
    s.algo = ALGO_HYSTERESIS;  // ignored: the valves always use the PID
    s.setpoint = 20.0f;
    s.kp = 0.5f;
    s.ki = 0.0f;
    Controller c;
    uint32_t now = 1000;
    c.begin(now);
    for (int i = 0; i < 30; i++, now += 1000) c.tick(now, 19.0f, s);
    CHECK(c.pid_active() && std::fabs(c.valve_output() - c.pid_output()) < 1e-6f && c.valve_output() > 0.4f,
          "valves follow the PID output (%.2f / %.2f)", c.valve_output(), c.pid_output());
    for (int i = 0; i < 30; i++, now += 1000) c.tick(now, 22.0f, s);
    CHECK(c.valve_output() == 0.0f, "above the setpoint: closed (%.2f)", c.valve_output());
    for (int i = 0; i < 30; i++, now += 1000) c.tick(now, 19.0f, s);
    for (int i = 0; i < 70; i++, now += 1000) c.tick(now, NAN, s);
    CHECK(c.fault() && c.valve_output() == 0.0f, "no temperature: closed");
    for (int i = 0; i < 30; i++, now += 1000) c.tick(now, 19.0f, s);
    s.enabled = false;
    c.tick(now, 19.0f, s);
    CHECK(c.valve_output() == 0.0f, "thermostat off: closed");
    // a thermostat that drives the boiler for the zones: its valves follow its own room only
    s.enabled = s.zones = true;
    s.own_room = true;
    s.zone_demand = true;
    s.zone_output = 1.0f;
    for (int i = 0; i < 30; i++, now += 1000) c.tick(now, 22.0f, s);
    CHECK(c.heat_output() == 1.0f && c.valve_output() == 0.0f, "zones: boiler %.2f, own valves %.2f", c.heat_output(), c.valve_output());
    s.own_room = false;
    c.tick(now, NAN, s);
    CHECK(c.valve_output() == 0.0f, "no own room: closed");
  }

  printf("\n16) single-colour LED patterns (Shelly)\n");
  {
    auto on_ms = [](const LedInputs &in, uint32_t from, uint32_t len) {
      uint32_t n = 0;
      for (uint32_t t = from; t < from + len; t++) n += led_mono(t, in);
      return n;
    };
    auto edges = [](const LedInputs &in, uint32_t from, uint32_t len) {
      uint32_t n = 0;
      bool last = false;  // a window starting with the LED on counts as one flash
      for (uint32_t t = from; t < from + len; t++) {
        const bool v = led_mono(t, in);
        if (v && !last) n++;
        last = v;
      }
      return n;
    };
    LedInputs in;
    in.wifi = true;
    in.enabled = true;
    CHECK(on_ms(in, 100000, 3000) == 0, "idle: dark");
    in.relay = true;
    CHECK(on_ms(in, 100000, 3000) == 3000, "heating: steady on");
    in.mqtt_problem = true;
    CHECK(on_ms(in, 99000, 3000) == 3000 - 240, "heating + MQTT problem: two dark pulses every 3 s");
    in.relay = false;
    CHECK(edges(in, 99000, 3000) == 2 && on_ms(in, 99000, 3000) == 240, "idle + MQTT problem: two flashes every 3 s");
    in.autotune = true;
    CHECK(edges(in, 99000, 3000) == 3, "auto-tune: three flashes every 3 s");
    in = LedInputs();
    in.enabled = true;
    CHECK(edges(in, 100000, 10000) == 5 && on_ms(in, 100000, 10000) == 500, "no WiFi: short flash every 2 s");
    in.ap = true;
    CHECK(edges(in, 100000, 10000) == 10, "hotspot: 1 Hz");
    in.wifi = true;
    in.ap = false;
    in.fault = true;
    CHECK(edges(in, 100000, 10000) == 20, "fault: 2 Hz");
    in.fault = false;
    in.alarm = true;
    CHECK(edges(in, 100000, 10000) == 20, "overheat / boiler fault: 2 Hz");
    in.ota = true;
    CHECK(edges(in, 100000, 10000) == 40, "OTA: 4 Hz (has priority over the fault)");
    in.factory_reset = true;
    CHECK(on_ms(in, 100000, 3000) == 3000, "factory reset: steady on");
  }

  printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
  return failures ? 1 : 0;
}
