// Host test of the OpenTherm boiler simulator (components/otsim/otsim_core.h).
//
// The thermostat side is a model of how ESPHome's opentherm component drives
// and reads the line, written from its documented behaviour:
//  - transmit: one half-bit per 500 us timer tick; its output pin is inverted
//    with respect to the protocol (LOW = active) and rests HIGH;
//  - receive: the input (HIGH = active, LOW at rest) is sampled every 200 us;
//    while listening, the first HIGH sample starts a frame; a level change that
//    comes 4 samples or more after the previous one (about 1 ms), or that comes
//    when the middle of a bit is expected, is a mid-bit transition and the bit
//    is the level before it; a short interval at a bit boundary only moves the
//    phase; a long interval where the middle of a bit was expected, or 8 samples
//    without change, is an error; after the start bit and 32 data bits the
//    stop bit must be 1 and the parity even. Listening gives up after 800 ms.
// The simulator is run against this model with random timer phases and jitter.
//
//   g++ -std=gnu++17 -O2 -I ../components/otsim otsim_test.cpp -o /tmp/otsim_test && /tmp/otsim_test

#include "otsim_core.h"

#include <cstdio>
#include <random>
#include <vector>

using namespace otcore;

static int failures = 0, checks = 0;
#define CHECK(cond, msg)               \
  do {                                 \
    checks++;                          \
    if (!(cond)) {                     \
      failures++;                      \
      std::printf("  FAIL %s\n", msg); \
    }                                  \
  } while (0)

static std::mt19937 rng(12345);
static uint32_t rnd(uint32_t lo, uint32_t hi) { return std::uniform_int_distribution<uint32_t>(lo, hi)(rng); }

struct Edge {
  uint32_t t;
  bool pin;
};

// ---- thermostat transmit -------------------------------------------------------
static uint32_t request_hb_lb(uint8_t type, uint8_t id, uint8_t hb, uint8_t lb) { return make_frame(type, id, uint16_t(hb) << 8 | lb); }
// edges of the thermostat's output pin for a frame whose first tick is at t0 + 500,
// with an interrupt latency of 1..max_latency us on the simulator side
static std::vector<Edge> thermostat_edges(uint32_t frame, uint32_t t0, uint32_t max_latency) {
  std::vector<bool> pin_levels;  // one per tick
  auto bit = [&](bool b) {
    pin_levels.push_back(!b);  // first half: active (LOW) for a 1
    pin_levels.push_back(b);
  };
  bit(true);
  for (int i = 31; i >= 0; i--) bit((frame >> i) & 1);
  bit(true);
  std::vector<Edge> e;
  bool pin = true;  // at rest
  for (size_t k = 0; k < pin_levels.size(); k++) {
    if (pin_levels[k] != pin) {
      pin = pin_levels[k];
      e.push_back({t0 + 500 * uint32_t(k + 1) + rnd(1, max_latency), pin});
    }
  }
  return e;
}

// ---- thermostat receive ------------------------------------------------------------
struct Waveform {  // the simulator's output pin: level changes at given times, LOW at rest
  std::vector<Edge> e;
  bool at(uint32_t t) const {
    bool v = false;
    for (const auto &x : e) {
      if (x.t > t) break;
      v = x.pin;
    }
    return v;
  }
};
static Waveform slave_waveform(uint32_t frame, uint32_t t0, uint32_t jitter) {
  bool half[68];
  encode(frame, half);
  Waveform w;
  bool pin = false;
  for (int i = 0; i < 68; i++) {
    if (half[i] != pin) {
      pin = half[i];
      w.e.push_back({t0 + 500 * uint32_t(i) + (jitter ? rnd(0, jitter) : 0), pin});
    }
  }
  if (pin) w.e.push_back({t0 + 500 * 68 + (jitter ? rnd(0, jitter) : 0), false});
  return w;
}
enum Result { RECEIVED, ERROR_PROTOCOL, ERROR_TIMEOUT };
struct ThermostatRx {
  enum { LISTEN, BITS } state = LISTEN;
  bool last = false, expect_mid = true;
  int since = 0, bits = 0;
  uint32_t data = 0, listen_ticks = 0;
  // one sample; returns true while the receiver keeps sampling
  bool sample(bool v, Result &res) {
    if (state == LISTEN) {
      if (v) {
        state = BITS;  // start of the start bit
        last = true;
        expect_mid = true;
        since = 0;
        bits = 0;
        data = 0;
        return true;
      }
      if (++listen_ticks >= 800 * 5) {
        res = ERROR_TIMEOUT;
        return false;
      }
      return true;
    }
    since++;
    if (v == last) {
      if (since >= 8) {
        res = ERROR_PROTOCOL;
        return false;
      }
      return true;
    }
    const bool long_gap = since >= 4;
    if (expect_mid && long_gap) {
      res = ERROR_PROTOCOL;
      return false;
    }
    if (expect_mid || long_gap) {  // middle of a bit
      if (bits == 33) {
        res = last && even_parity(data) ? RECEIVED : ERROR_PROTOCOL;
        return false;
      }
      data = (data << 1) | (last ? 1 : 0);
      bits++;
      expect_mid = false;
    } else {
      expect_mid = true;  // bit boundary
    }
    since = 0;
    last = v;
    return true;
  }
};
// the thermostat starts listening at t_listen; its 200 us timer is restarted
// when a frame starts, so every sample after that is 200 us apart from it
static Result thermostat_receive(const Waveform &w, uint32_t t_listen, uint32_t &data) {
  ThermostatRx rx;
  Result res = ERROR_TIMEOUT;
  uint32_t t = t_listen + 200;
  while (rx.sample(w.at(t), res)) t += 200;
  data = rx.data;
  return res;
}

// ---- tests ---------------------------------------------------------------------
static void test_receiver() {
  std::printf("== receiver: frames written by the thermostat\n");
  ManchesterRx rx;
  int ok = 0;
  const int N = 3000;
  uint32_t t = 1000000;
  for (int n = 0; n < N; n++) {
    const uint32_t d = request_hb_lb(rnd(0, 2), rnd(0, 255), rnd(0, 255), rnd(0, 255));
    const auto e = thermostat_edges(d, t, n % 10 == 0 ? 150 : 40);
    bool got = false;
    for (const auto &x : e)
      if (rx.edge(!x.pin, x.t)) got = true;  // the simulator's input pin is inverted
    if (got && rx.frame() == d) ok++;
    t += 1000000 + rnd(0, 200000);
  }
  CHECK(ok == N, "every frame decoded exactly (latency up to 150 us)");
  CHECK(rx.errors() == 0, "no receive errors on clean frames");
  // a glitch inside a frame is rejected, and the next frame is still decoded
  {
    const uint32_t d = request_hb_lb(READ_DATA, 25, 0, 0);
    auto e = thermostat_edges(d, t, 20);
    e.insert(e.begin() + 20, {e[19].t + 120, !e[19].pin});
    e.insert(e.begin() + 21, {e[19].t + 160, e[19].pin});
    bool got = false;
    for (const auto &x : e)
      if (rx.edge(!x.pin, x.t)) got = true;
    CHECK(!got || rx.frame() == d, "a glitch inside a frame: rejected or ignored, never a wrong frame");
    t += 1000000;
    got = false;
    for (const auto &x : thermostat_edges(d ^ (1u << 5), t, 20))  // one data bit flipped: parity wrong
      if (rx.edge(!x.pin, x.t)) got = true;
    CHECK(!got, "a frame with a wrong parity is rejected");
    t += 1000000;
    const auto e2 = thermostat_edges(d, t, 20);
    got = false;
    for (const auto &x : e2)
      if (rx.edge(!x.pin, x.t)) got = true;
    CHECK(got && rx.frame() == d, "the next frame is decoded again");
  }
  // a frame cut short (thermostat reset) does not block the receiver
  {
    const uint32_t d = request_hb_lb(READ_DATA, 0, 3, 0);
    const auto e = thermostat_edges(d, t, 20);
    for (size_t i = 0; i < e.size() / 2; i++) rx.edge(!e[i].pin, e[i].t);
    t += 1000000;
    const auto e2 = thermostat_edges(d, t, 20);
    bool got = false;
    for (const auto &x : e2)
      if (rx.edge(!x.pin, x.t)) got = true;
    CHECK(got && rx.frame() == d, "after a frame cut in half the next one is decoded");
  }
}

static void test_transmitter() {
  std::printf("== transmitter: frames read by the thermostat\n");
  int ok = 0;
  const int N = 3000;
  for (int n = 0; n < N; n++) {
    const uint32_t f = make_frame(rnd(4, 7), rnd(0, 255), rnd(0, 65535));
    const uint32_t t_listen = 100000;
    const uint32_t t0 = t_listen + rnd(20000, 120000) + rnd(0, 199);  // any phase of the 200 us timer
    const Waveform w = slave_waveform(f, t0, n % 10 == 0 ? 60 : 15);
    uint32_t data = 0;
    if (thermostat_receive(w, t_listen, data) == RECEIVED && data == f) ok++;
  }
  CHECK(ok == N, "every frame received by the thermostat (any timer phase, jitter up to 60 us)");
  {
    Waveform idle;  // nothing sent: LOW at rest must not look like a start
    uint32_t data = 0;
    CHECK(thermostat_receive(idle, 0, data) == ERROR_TIMEOUT, "line at rest: the thermostat times out, no false start");
  }
  {
    Waveform high;  // wrong polarity (output HIGH at rest): the master must not decode garbage
    high.e.push_back({0, true});
    uint32_t data = 0;
    CHECK(thermostat_receive(high, 1000, data) == ERROR_PROTOCOL, "wrong polarity is detected as a protocol error");
  }
}

// one OpenTherm conversation through both models of the thermostat
static bool conversation(Boiler &b, uint8_t type, uint8_t id, uint16_t value, uint32_t now_ms, uint32_t &resp) {
  static ManchesterRx rx;
  static uint32_t t = 0;
  t += 1000000;
  const uint32_t req = request_hb_lb(type, id, value >> 8, value & 0xFF);
  bool got = false;
  for (const auto &x : thermostat_edges(req, t, 40))
    if (rx.edge(!x.pin, x.t)) got = true;
  if (!got || rx.frame() != req) return false;
  uint32_t reply = 0;
  if (!b.respond(req, reply, now_ms)) return false;
  // the thermostat listens right after its request; the reply comes 100 ms later
  // (time counted from the start of listening: the waveform times are relative)
  const Waveform w = slave_waveform(reply, 100000 + rnd(0, 199), 15);
  return thermostat_receive(w, 0, resp) == RECEIVED && resp == reply;
}

static void test_boiler() {
  std::printf("== boiler model through the protocol\n");
  Boiler b;
  uint32_t now = 0, r = 0;
  auto cycle = [&](float tset, bool ch, bool dhw, int seconds) {
    for (int s = 0; s < seconds; s++) {
      now += 1000;
      conversation(b, READ_DATA, 0, uint16_t((ch ? 1 : 0) | (dhw ? 2 : 0)) << 8, now, r);
      if (s % 2 == 0) conversation(b, WRITE_DATA, 1, to_f88(tset), now, r);
      b.step(1.0f, now);
    }
  };
  // status echo and flags
  CHECK(conversation(b, READ_DATA, 0, 0x0300, 1000, r), "status conversation completes");
  CHECK(frame_type(r) == READ_ACK && (frame_value(r) >> 8) == 0x03, "status: Read-Ack with the master flags echoed");
  CHECK(b.ch_enable() && b.dhw_enable(), "status: CH and DHW enable read from the master");
  CHECK(conversation(b, WRITE_DATA, 1, to_f88(44.5f), 1000, r) && frame_type(r) == WRITE_ACK &&
            std::fabs(b.t_set() - 44.5f) < 0.01f,
        "CH setpoint 44.5: Write-Ack, stored");
  // heating to a setpoint the burner can modulate on
  cycle(45.0f, true, true, 1800);
  CHECK(std::fabs(b.flow() - 45.0f) < 1.5f, "setpoint 45: flow temperature settles at 45 +- 1.5");
  CHECK(b.flame() && b.modulation() >= 10.0f && b.modulation() <= 100.0f, "setpoint 45: flame on, modulation 10..100 %");
  CHECK(b.ch_active() && b.ret() < b.flow(), "setpoint 45: heating active, return below flow");
  conversation(b, READ_DATA, 25, 0, now, r);
  CHECK(frame_type(r) == READ_ACK && std::fabs(f88(frame_value(r)) - b.flow()) < 0.01f, "id 25: flow temperature f8.8");
  conversation(b, READ_DATA, 28, 0, now, r);
  CHECK(frame_type(r) == READ_ACK && std::fabs(f88(frame_value(r)) - b.ret()) < 0.01f, "id 28: return temperature");
  conversation(b, READ_DATA, 17, 0, now, r);
  CHECK(frame_type(r) == READ_ACK && std::fabs(f88(frame_value(r)) - b.modulation()) < 0.01f, "id 17: modulation");
  conversation(b, READ_DATA, 0, 0x0100, now, r);
  CHECK((frame_value(r) & 0x0A) == 0x0A, "status: CH active and flame bits set");
  // low setpoint: the burner cycles
  const uint32_t starts = b.burner_starts();
  float lo = 1e9f, hi = -1e9f;
  for (int m = 0; m < 60; m++) {
    cycle(30.0f, true, true, 60);
    if (m >= 20) {
      lo = std::fmin(lo, b.flow());
      hi = std::fmax(hi, b.flow());
    }
  }
  CHECK(b.burner_starts() - starts >= 3, "setpoint 30 (below the lowest output): the burner cycles");
  CHECK(lo > 24.0f && hi < 38.0f, "setpoint 30: flow stays between 24 and 38");
  // no demand: setpoint 0
  cycle(0.0f, true, true, 600);
  CHECK(!b.flame() && !b.ch_active() && b.flow() < 30.0f, "setpoint 0: burner off, water cooling");
  // CH disabled by the master even with a setpoint
  cycle(50.0f, false, true, 300);
  CHECK(!b.flame() && !b.ch_active(), "CH enable off: no heating");
  // hot water draw
  b.opt.dhw_draw = true;
  cycle(0.0f, false, true, 60);
  conversation(b, READ_DATA, 0, 0x0200, now, r);
  CHECK(b.dhw_active() && b.flame() && (frame_value(r) & 0x0C) == 0x0C, "hot water draw: DHW active and flame bits");
  cycle(0.0f, false, false, 5);
  CHECK(!b.dhw_active(), "hot water draw with DHW disabled by the master: nothing");
  b.opt.dhw_draw = false;
  // fault
  b.opt.fault = true;
  cycle(50.0f, true, true, 10);
  conversation(b, READ_DATA, 0, 0x0100, now, r);
  CHECK((frame_value(r) & 0x01) && !b.flame(), "fault: fault flag, burner off");
  conversation(b, READ_DATA, 5, 0, now, r);
  CHECK(frame_value(r) == 0x0A01, "fault: id 5 lock-out flags and OEM code");
  b.opt.fault = false;
  // optional readings missing
  b.opt.minimal = true;
  conversation(b, READ_DATA, 28, 0, now, r);
  CHECK(frame_type(r) == UNKNOWN_DATAID && frame_id(r) == 28, "minimal: id 28 Unknown-DataId");
  conversation(b, READ_DATA, 17, 0, now, r);
  CHECK(frame_type(r) == UNKNOWN_DATAID, "minimal: id 17 Unknown-DataId");
  conversation(b, READ_DATA, 25, 0, now, r);
  CHECK(frame_type(r) == READ_ACK, "minimal: id 25 still answered");
  b.opt.minimal = false;
  // protocol corner cases
  conversation(b, READ_DATA, 99, 0x1234, now, r);
  CHECK(frame_type(r) == UNKNOWN_DATAID && frame_value(r) == 0x1234, "unknown id: Unknown-DataId with the value echoed");
  conversation(b, WRITE_DATA, 25, 0, now, r);
  CHECK(frame_type(r) == DATA_INVALID, "write to a read-only id: Data-Invalid");
  conversation(b, WRITE_DATA, 1, to_f88(120.0f), now, r);
  CHECK(frame_type(r) == DATA_INVALID && b.t_set() < 100.0f, "CH setpoint 120: Data-Invalid, not stored");
  // no response
  b.opt.no_response = true;
  uint32_t dummy = 0;
  CHECK(!b.respond(request_hb_lb(READ_DATA, 0, 1, 0), dummy, now), "no-response mode: nothing sent");
  b.opt.no_response = false;
  // thermostat gone: the boiler stops after the link timeout
  cycle(50.0f, true, true, 900);
  CHECK(b.flame() || b.ch_active(), "heating again at setpoint 50");
  for (int s = 0; s < 15; s++) {
    now += 1000;
    b.step(1.0f, now);
  }
  CHECK(!b.link() && !b.flame() && !b.ch_active(), "15 s without messages: link lost, burner off");
}

int main() {
  test_receiver();
  test_transmitter();
  test_boiler();
  if (failures) {
    std::printf("OTSIM: %d FAILURE(S) of %d checks\n", failures, checks);
    return 1;
  }
  std::printf("ALL CHECKS PASSED (%d)\n", checks);
  return 0;
}
