// Host test of the OpenTherm guard (tstat::OtGuard in components/tstat/tstat_core.h).
//
// The master side is a model of ESPHome's opentherm hub, written from its
// source (esphome/components/opentherm/hub.cpp, 2026.11.2): a fixed cycle of
// messages, the status request built from the CH / DHW enables (CH only with a
// setpoint above 0), and the next message only after a valid answer -- after a
// timeout or a protocol error the same request is sent again.  Each request
// passes through OtGuard::before_send() and each answer through on_response(),
// as the "before_send" / "before_process_response" automations of the firmware
// do.  The boiler is the simulator of components/otsim, wrapped to add the
// quirks of real boilers: Data-IDs it never answers, a setpoint it caps or
// rejects, a maximum flow setpoint (ID 57).
//
//   g++ -std=gnu++17 -O2 -I ../components/tstat -I ../components/otsim otguard_test.cpp -o /tmp/otguard_test && /tmp/otguard_test

#include "tstat_core.h"
#include "otsim_core.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace tstat;

static int failures = 0, checks = 0;
#define CHECK(cond, msg)               \
  do {                                 \
    checks++;                          \
    if (!(cond)) {                     \
      failures++;                      \
      std::printf("  FAIL %s\n", msg); \
    }                                  \
  } while (0)

struct Frame {
  uint32_t t;
  uint8_t type, id, hb, lb;
};

// the boiler, with quirks
struct Boiler {
  otcore::Boiler sim;
  bool silent[256] = {};    // Data-IDs it never answers (no frame at all)
  bool unknown[256] = {};   // Data-IDs it answers with Unknown-DataId
  bool all_silent = false;  // no answer to anything (adapter unplugged)
  bool reject_zero = false; // Data-Invalid to a setpoint 0
  float cap = 0.0f;         // caps the flow setpoint: Write-Ack with the capped value
  float floor = 0.0f;       // raises the flow setpoint to its minimum: Write-Ack with the raised value
  float max_ch = 0.0f;      // its maximum flow setpoint (ID 57), 0 = the simulator's own
  uint32_t drop_once_at = 0;  // a single lost answer (noise) at the first request after this time
  std::vector<Frame> rx;    // what reached the boiler

  bool exchange(uint8_t &type, uint8_t &id, uint8_t &hb, uint8_t &lb, uint32_t now) {
    rx.push_back({now, type, id, hb, lb});
    if (all_silent || silent[id]) return false;
    if (drop_once_at != 0 && now >= drop_once_at) {
      drop_once_at = 0;
      return false;
    }
    uint16_t v = (uint16_t) (hb << 8 | lb);
    if (unknown[id]) {
      type = otcore::UNKNOWN_DATAID;
      return true;
    }
    if (id == 1 && type == otcore::WRITE_DATA) {
      const float t = otcore::f88(v);
      if (reject_zero && t <= 0.0f) {
        type = otcore::DATA_INVALID;
        return true;
      }
      if (cap > 0.0f && t > cap) v = otcore::to_f88(cap);
      if (floor > 0.0f && t < floor) v = otcore::to_f88(floor);
    }
    uint32_t resp = 0;
    if (id == 57 && type == otcore::READ_DATA && max_ch > 0.0f) {
      resp = otcore::make_frame(otcore::READ_ACK, 57, otcore::to_f88(max_ch));
    } else if (!sim.respond(otcore::make_frame(type, id, v), resp, now)) {
      return false;
    }
    type = otcore::frame_type(resp);
    id = otcore::frame_id(resp);
    hb = otcore::frame_value(resp) >> 8;
    lb = otcore::frame_value(resp) & 0xFF;
    return true;
  }
  int count(uint8_t id, uint32_t from = 0) const {
    int n = 0;
    for (const auto &f : rx)
      if (f.id == id && f.t >= from) n++;
    return n;
  }
  const Frame *last(uint8_t id) const {
    for (auto it = rx.rbegin(); it != rx.rend(); ++it)
      if (it->id == id) return &*it;
    return nullptr;
  }
  // longest interval between two status requests that reached it, from `from`
  uint32_t status_interval(uint32_t from) const {
    uint32_t prev = 0, worst = 0;
    for (const auto &f : rx) {
      if (f.id != 0 || f.t < from) continue;
      if (prev != 0 && f.t - prev > worst) worst = f.t - prev;
      prev = f.t;
    }
    return worst;
  }
};

// ESPHome's opentherm hub as configured by the firmware.  The order of its
// cycle comes from an unordered_map: the status is not necessarily first, so
// here it is last (the hardest case: nothing to copy before the first status).
struct Hub {
  std::vector<uint8_t> cycle{1, 14, 8, 25, 28, 17, 57, 0};
  size_t it = 0;
  float t_set = 0.0f;
  bool guarded = true;
  OtGuard guard;
  OtOptions opt;
  uint32_t now = 1000;

  void build(uint8_t id, uint8_t &type, uint8_t &hb, uint8_t &lb) {
    hb = lb = 0;
    switch (id) {
      case 0:
        type = otcore::READ_DATA;
        hb = (t_set > 0.0f ? 0x01 : 0) | 0x02;  // CH enabled only with a setpoint above 0, DHW enabled
        break;
      case 1:
      case 8:  // t_set_ch2: the same sensor as t_set
      case 14: {
        type = otcore::WRITE_DATA;
        const uint16_t v = otcore::to_f88(id == 14 ? 100.0f : t_set);
        hb = v >> 8;
        lb = v & 0xFF;
        break;
      }
      default:
        type = otcore::READ_DATA;
    }
  }
  // one conversation: 34 ms request, about 20-40 ms to the answer, 100 ms pause;
  // 800 ms timeout without an answer
  void step(Boiler &b) {
    uint8_t type, hb, lb, id = cycle[it];
    build(id, type, hb, lb);
    if (guarded) guard.before_send(type, id, hb, lb, now, opt);
    const bool ok = b.exchange(type, id, hb, lb, now);
    now += ok ? 70 : 834;
    if (ok) {
      if (guarded) guard.on_response(type, id, hb, lb, now);
      it = (it + 1) % cycle.size();
    }
    now += 100;
  }
  void run(Boiler &b, uint32_t ms) {
    const uint32_t end = now + ms;
    while ((int32_t) (end - now) > 0) step(b);
  }
};

static void test_f88() {
  std::printf("== f8.8 conversion\n");
  const float vals[] = {0.0f, 44.5f, -3.25f, 60.0f, 100.0f, 0.1f};
  bool ok = true;
  for (float v : vals) {
    uint8_t hb, lb;
    ot_set_f88(v, hb, lb);
    if (std::fabs(ot_f88(hb, lb) - v) > 0.002f) ok = false;
    if (((hb << 8) | lb) != otcore::to_f88(v)) ok = false;
  }
  CHECK(ok, "f8.8 round trip, same encoding as the simulator");
}

static void test_normal() {
  std::printf("== a boiler that answers everything\n");
  Hub h;
  Boiler b;
  h.t_set = 45.0f;
  h.opt.driven = true;
  h.run(b, 120000);
  CHECK(h.guard.sent() > 500 && h.guard.answered() == h.guard.sent() && h.guard.missed() == 0, "all requests answered");
  CHECK(b.status_interval(2000) < 1300, "status at least every 1.3 s");
  CHECK(h.guard.left_out_list(h.now).empty(), "nothing left out");
  CHECK(h.guard.setpoint_check() == OT_SP_OK, "setpoint accepted");
  CHECK(b.count(14) == 0, "maximum modulation not sent by default");
  CHECK(b.count(2) == 0, "MemberID not sent by default");
  CHECK(b.count(8) == 0, "CH2 setpoint not sent by default");
  CHECK(b.count(3) == 1 && h.guard.boiler_member_id() == 0 && h.guard.boiler_flags() == 1,
        "slave configuration read once: member 0, flags 1 (DHW present)");
  CHECK(b.rx.size() > 2 && b.rx[1].id == 0 && b.rx[1].hb == 0x02,
        "before the hub's first status, a request left out becomes the boot status (CH off, DHW on)");
  CHECK(b.sim.ch_enable() && std::fabs(b.sim.t_set() - 45.0f) < 0.01f, "the boiler has CH enabled at 45 C");
  const Frame *st = b.last(0);
  CHECK(st && st->lb == 0 && st->hb == 0x03, "status: CH and DHW enabled, nothing else, low byte 0");
  CHECK(ot_notice(h.guard, h.now, 60.0f).empty(), "no notice");
  CHECK(h.guard.status_gap_ms(h.now) < 1300, "status gap under 1.3 s");
}

static void test_silent_reading() {
  std::printf("== a boiler that never answers the return temperature (ID 28)\n");
  {
    Hub h;
    h.guarded = false;  // ESPHome alone
    Boiler b;
    b.silent[28] = true;
    h.t_set = 45.0f;
    h.run(b, 60000);
    CHECK(b.count(0, 10000) == 0, "without the guard the cycle stops on ID 28: no status after the first seconds");
  }
  Hub h;
  Boiler b;
  b.silent[28] = true;
  h.t_set = 45.0f;
  h.opt.driven = true;
  h.run(b, 60000);
  CHECK(b.status_interval(0) < 4000, "with the guard the status goes on (worst interval under 4 s)");
  CHECK(h.guard.left_out(28, h.now), "ID 28 left out");
  CHECK(h.guard.left_out_list(h.now) == "28", "only ID 28 left out");
  const uint32_t t0 = h.now;
  h.run(b, 60000);
  CHECK(b.status_interval(t0) < 1300, "once left out, status every 1.3 s again");
  CHECK(b.count(28, t0) == 0, "ID 28 no longer asked");
  CHECK(b.count(25, t0) > 30 && b.count(17, t0) > 30, "the other readings go on");
  CHECK(ot_notice(h.guard, h.now, 60.0f).find("No answer to Data-ID 28") != std::string::npos, "notice names ID 28");
  // after 10 minutes it is asked again
  const uint32_t t1 = h.now;
  h.run(b, OtGuard::LEAVE_OUT_MS);
  CHECK(b.count(28, t1) > 0, "asked again after 10 minutes");
  CHECK(h.guard.left_out(28, h.now), "and left out again");
  CHECK(b.sim.ch_enable() && std::fabs(b.sim.t_set() - 45.0f) < 0.01f, "the boiler still gets CH enable and the setpoint");
}

static void test_silent_setpoint() {
  std::printf("== a boiler that does not answer the flow setpoint (ID 1)\n");
  Hub h;
  Boiler b;
  b.silent[1] = true;
  h.t_set = 45.0f;
  h.run(b, 120000);
  CHECK(!h.guard.left_out(1, h.now), "the setpoint is never left out");
  CHECK(b.count(1, 60000) > 20, "it keeps being sent");
  CHECK(b.status_interval(2000) < 4000, "the status goes on");
}

static void test_noise() {
  std::printf("== a single lost answer\n");
  Hub h;
  Boiler b;
  h.t_set = 45.0f;
  h.run(b, 5000);
  b.drop_once_at = h.now;
  h.run(b, 60000);
  CHECK(h.guard.missed() == 1, "one answer missed");
  CHECK(h.guard.left_out_list(h.now).empty(), "nothing left out for one lost answer");
  CHECK(b.status_interval(2000) < 2300, "status interval barely changed");
}

static void test_status_options() {
  std::printf("== compatibility options of the status request (OTGateway names)\n");
  Hub h;
  Boiler b;
  h.t_set = 0.0f;
  h.opt.immergas = true;
  h.run(b, 3000);
  CHECK(b.last(0)->lb == 0xCA, "Fix for Immergas boilers: status low byte 0xCA");
  h.opt.immergas = false;
  h.opt.summer = true;
  h.run(b, 3000);
  CHECK(b.last(0)->lb == 0 && (b.last(0)->hb & 0x20), "Summer/winter mode: bit 5 on");
  h.opt.summer = false;
  h.opt.summer_from_heating = true;  // bit 5 = (heating == summer) = heating off
  h.run(b, 3000);
  CHECK(b.last(0)->hb & 0x20, "Heating state as summer/winter mode: bit 5 on while the heating is off");
  h.t_set = 50.0f;
  h.run(b, 3000);
  CHECK((b.last(0)->hb & 0x20) == 0 && (b.last(0)->hb & 0x01), "... and off while heating");
  h.opt.summer = true;  // both: bit 5 = heating on
  h.run(b, 3000);
  CHECK(b.last(0)->hb & 0x20, "both options: bit 5 on while heating");
  h.opt.summer = h.opt.summer_from_heating = false;
  h.opt.dhw_block = true;
  h.run(b, 3000);
  CHECK((b.last(0)->hb & 0x60) == 0x40, "DHW blocking: bit 6");
  h.opt.dhw_block = false;
  h.opt.ch2_always = true;
  h.t_set = 0.0f;
  h.run(b, 3000);
  CHECK((b.last(0)->hb & 0x10) && b.count(8) == 0, "CH2 always enabled: bit 4, no CH2 setpoint");
  h.opt.ch2_always = false;
  h.opt.ch2_heating = true;
  h.run(b, 3000);
  CHECK((b.last(0)->hb & 0x10) == 0, "Duplicate heating to CH2: bit 4 off with the heating off");
  h.t_set = 47.5f;
  const uint32_t t0 = h.now;
  h.run(b, 5000);
  const Frame *f8 = b.last(8);
  CHECK((b.last(0)->hb & 0x11) == 0x11 && b.count(8, t0) > 2 && f8 && std::fabs(ot_f88(f8->hb, f8->lb) - 47.5f) < 0.01f,
        "... bit 4 with the heating, CH2 setpoint = flow setpoint");
  h.opt.ch2_heating = false;
  // substitute status reads carry the same flags
  b.silent[28] = true;
  h.opt.immergas = true;
  h.run(b, 20000);
  bool same = true;
  for (const auto &f : b.rx)
    if (f.id == 0 && f.t > h.now - 15000 && f.lb != 0xCA) same = false;
  CHECK(same, "status reads sent in place of ID 28 carry the options");
}

static void test_heating_off() {
  std::printf("== heating off: setpoint 0 with the heating enabled\n");
  Hub h;
  Boiler b;
  h.opt.disabling = OT_ZERO_SETPOINT;
  h.opt.driven = true;
  h.t_set = 0.0f;
  h.run(b, 5000);
  CHECK(b.last(0)->hb & 0x01, "CH enable kept with setpoint 0");
  CHECK(b.sim.ch_enable() && b.sim.t_set() < 0.01f, "the boiler sees CH enabled, setpoint 0");
  CHECK(h.guard.setpoint_check() == OT_SP_OK, "setpoint 0 accepted");
  h.opt.driven = false;  // other output, firmware update or protection
  h.run(b, 3000);
  CHECK((b.last(0)->hb & 0x01) == 0, "CH disabled when the thermostat does not drive the boiler");
  // "Disable circuit only": the boiler keeps the last flow setpoint, heating disabled
  Hub h5;
  Boiler b5;
  h5.opt.disabling = OT_DISABLE_ONLY;
  h5.opt.driven = true;
  h5.t_set = 52.0f;
  h5.run(b5, 3000);
  h5.t_set = 0.0f;
  h5.run(b5, 3000);
  CHECK((b5.last(0)->hb & 0x01) == 0 && std::fabs(ot_f88(b5.last(1)->hb, b5.last(1)->lb) - 52.0f) < 0.01f,
        "Disable circuit only: CH disabled, setpoint kept at 52");
  CHECK(h5.guard.setpoint_check() == OT_SP_OK, "and accepted");
  // a boiler that rejects a setpoint 0: back to disabling the heating
  Hub h2;
  Boiler b2;
  b2.reject_zero = true;
  h2.opt.disabling = OT_ZERO_SETPOINT;
  h2.opt.driven = true;
  h2.run(b2, 6000);
  CHECK(h2.guard.zero_refused(), "setpoint 0 refused");
  CHECK((b2.last(0)->hb & 0x01) == 0 && !h2.guard.keeps_heating_enabled(), "falls back to disabling the heating");
  {
    const uint32_t t0 = h2.now;
    h2.run(b2, 30000);
    bool steady = true;
    for (const auto &f : b2.rx)
      if (f.id == 0 && f.t >= t0 && (f.hb & 0x01)) steady = false;
    CHECK(steady, "and stays disabled (no flip-flop of the CH enable)");
  }
  CHECK(ot_notice(h2.guard, h2.now, 60.0f).find("does not accept the flow setpoint 0") != std::string::npos,
        "notice: setpoint 0 not accepted");
  h2.opt.disabling = OT_DISABLE_AND_ZERO;
  h2.run(b2, 3000);
  CHECK(!h2.guard.zero_refused() && ot_notice(h2.guard, h2.now, 60.0f).empty(), "no notice once the option is back to default");
  // a boiler that turns setpoint 0 into its minimum (40 C) is refused the same way
  Hub h4;
  Boiler b4;
  b4.cap = -1.0f;  // unused
  h4.opt.disabling = OT_ZERO_SETPOINT;
  h4.opt.driven = true;
  b4.floor = 40.0f;
  h4.run(b4, 6000);
  CHECK(h4.guard.zero_refused() && (b4.last(0)->hb & 0x01) == 0, "setpoint 0 turned into 40 C: heating disabled instead");
  // default mode: a rejected setpoint 0 is harmless and not reported
  Hub h3;
  Boiler b3;
  b3.reject_zero = true;
  h3.run(b3, 6000);
  CHECK(h3.guard.setpoint_check() == OT_SP_OK && ot_notice(h3.guard, h3.now, 60.0f).empty(),
        "heating disabled: a rejected setpoint 0 is not reported");
}

static void test_setpoint_check() {
  std::printf("== setpoint capped by the boiler, its maximum (ID 57)\n");
  Hub h;
  Boiler b;
  b.cap = 50.0f;
  b.max_ch = 50.0f;
  h.t_set = 60.0f;
  h.run(b, 5000);
  CHECK(h.guard.setpoint_check() == OT_SP_LIMITED, "setpoint limited");
  CHECK(std::fabs(h.guard.accepted_setpoint() - 50.0f) < 0.01f, "accepted 50");
  CHECK(std::fabs(h.guard.max_ch_setpoint() - 50.0f) < 0.01f, "maximum flow setpoint read: 50");
  const std::string n = ot_notice(h.guard, h.now, 60.0f);
  CHECK(n.find("accepts 50.0 °C instead of 60.0 °C") != std::string::npos, "notice: accepts 50 instead of 60");
  CHECK(n.find("Boiler maximum 50 °C, below the flow temperature maximum (60 °C)") != std::string::npos, "notice: boiler maximum");
  h.t_set = 45.0f;
  h.run(b, 3000);
  CHECK(h.guard.setpoint_check() == OT_SP_OK, "a setpoint within the cap is OK again");
  CHECK(ot_notice(h.guard, h.now, 50.0f).empty(), "no notice with flow maximum 50");
  // a boiler without ID 57: Unknown-DataId, no maximum
  Hub h2;
  Boiler b2;
  b2.unknown[57] = true;
  h2.run(b2, 3000);
  CHECK(std::isnan(h2.guard.max_ch_setpoint()), "no maximum when the boiler does not know ID 57");
}

static void test_sync_max() {
  std::printf("== Sync max heating temp with target temp (ID 57)\n");
  Hub h;
  Boiler b;
  b.max_ch = 50.0f;
  h.opt.sync_max = true;
  h.t_set = 44.0f;
  h.run(b, 5000);
  const Frame *f = b.last(57);
  CHECK(f && f->type == otcore::WRITE_DATA && std::fabs(ot_f88(f->hb, f->lb) - 44.0f) < 0.01f, "ID 57 written with the setpoint");
  CHECK(std::isnan(h.guard.max_ch_setpoint()) && ot_notice(h.guard, h.now, 60.0f).empty(), "no boiler maximum, no notice");
  h.t_set = 0.0f;
  h.run(b, 3000);
  CHECK(b.last(57)->type == otcore::READ_DATA, "heating off: ID 57 read, not written with 0");
}

static void test_max_modulation() {
  std::printf("== maximum modulation (ID 14)\n");
  Hub h;
  Boiler b;
  h.run(b, 10000);
  CHECK(b.count(14) == 0, "0 = not sent");
  h.opt.max_modulation = 70.0f;
  const uint32_t t0 = h.now;
  h.run(b, 10000);
  const Frame *f = b.last(14);
  CHECK(b.count(14, t0) > 5 && f && f->type == otcore::WRITE_DATA && std::fabs(ot_f88(f->hb, f->lb) - 70.0f) < 0.01f,
        "70 % written");
}

static void test_member_id() {
  std::printf("== Master member ID / Master flags (ID 2), slave configuration (ID 3)\n");
  Hub h;
  Boiler b;
  h.opt.member_id = 11;
  h.run(b, 10000);
  CHECK(b.count(2) == 1 && b.last(2)->lb == 11 && b.last(2)->hb == 1 && b.last(2)->type == otcore::WRITE_DATA,
        "sent once: member 11, flags = those of the boiler (1)");
  CHECK(h.guard.member_id_acknowledged(), "acknowledged");
  h.run(b, 20 * 60000);
  CHECK(b.count(2) == 1, "not again within 30 minutes");
  h.run(b, 11 * 60000);
  CHECK(b.count(2) == 2 && b.count(3) >= 2, "again after 30 minutes, with the slave configuration");
  h.opt.member_id = 4;
  h.opt.master_flags = 5;
  h.run(b, 5000);
  CHECK(b.count(2) == 3 && b.last(2)->lb == 4 && b.last(2)->hb == 5, "sent at once when changed: member 4, flags 5");
  // a boiler that does not answer ID 2: tried again every minute, the cycle goes on
  Hub h2;
  Boiler b2;
  b2.silent[2] = true;
  h2.opt.member_id = 11;
  h2.t_set = 40.0f;
  h2.run(b2, 5 * 60000 + 30000);
  CHECK(b2.count(2) >= 5 && b2.count(2) <= 7, "unanswered: tried about once a minute");
  CHECK(b2.status_interval(2000) < 2300, "the status goes on");
  // a boiler that does not answer ID 3: asked again every minute, nothing breaks
  Hub h3;
  Boiler b3;
  b3.silent[3] = true;
  h3.opt.member_id = 11;
  h3.run(b3, 3 * 60000 + 30000);
  CHECK(b3.count(3) >= 3 && b3.count(3) <= 5 && b3.count(2) == 0, "ID 3 unanswered: retried, ID 2 waits for the flags");
  CHECK(h3.guard.boiler_member_id() < 0 && b3.status_interval(2000) < 2300, "member unknown, the status goes on");
}

static void test_counters() {
  std::printf("== counters and stall\n");
  Hub h;
  Boiler b;
  b.all_silent = true;  // adapter unplugged
  h.run(b, 20000);
  CHECK(h.guard.answered() == 0 && h.guard.missed() + 1 == h.guard.sent(), "every request missed");
  CHECK(h.guard.status_gap_ms(h.now) == 0 && !h.guard.status_heard() && !h.guard.link_up(h.now),
        "no status heard: no gap (published as unknown, not 0 s), link down");
  CHECK(!h.guard.stalled(h.now, 120000), "requests still sent: not stalled");
  Hub h2;
  Boiler b2;
  h2.run(b2, 10000);
  b2.all_silent = true;
  h2.run(b2, 15000);
  CHECK(h2.guard.status_gap_ms(h2.now) >= 14000, "the gap grows while the boiler is silent");
  CHECK(!h2.guard.stalled(h2.now + 60000, 120000) && h2.guard.stalled(h2.now + 121000, 120000),
        "stalled only after 120 s without requests");
  Hub h3;
  CHECK(!h3.guard.stalled(500000, 120000), "never stalled before the first request");
}

static void test_link() {
  std::printf("== nothing connected, then the boiler is switched on; the boiler lost and back\n");
  Hub h;
  Boiler b;
  b.all_silent = true;  // adapter unplugged or boiler off
  h.t_set = 45.0f;
  h.opt.driven = true;
  h.run(b, 300000);
  CHECK(h.guard.answered() == 0 && !h.guard.status_heard(), "no answer at all");
  CHECK(h.guard.left_out_list(h.now).empty(), "nothing answers: no reading left out (it is the link, not a Data-ID)");
  CHECK(ot_notice(h.guard, h.now, 60.0f).empty(), "nothing answers: no notice about Data-IDs");
  b.all_silent = false;  // the boiler is switched on
  const uint32_t t0 = h.now;
  h.run(b, 20000);
  CHECK(b.count(25, t0) > 5 && b.count(28, t0) > 5 && b.count(17, t0) > 5 && b.count(57, t0) > 5,
        "boiler switched on: flow, return, modulation and maximum asked at once");
  CHECK(h.guard.left_out_list(h.now).empty() && h.guard.missed() > 0, "nothing left out once it answers");
  CHECK(b.sim.ch_enable() && std::fabs(b.sim.t_set() - 45.0f) < 0.01f, "the boiler gets CH enable and the setpoint");
  // the boiler goes silent for 5 minutes (switched off, cable pulled), then comes back
  b.all_silent = true;
  h.run(b, 300000);
  b.all_silent = false;
  const uint32_t t1 = h.now;
  h.run(b, 3000);
  CHECK(h.guard.left_out_list(h.now).empty(), "boiler back: nothing left out from the silent time");
  h.run(b, 17000);
  CHECK(b.count(25, t1) > 5 && b.count(28, t1) > 5 && b.count(17, t1) > 5 && b.count(57, t1) > 5,
        "boiler back: readings asked again at once");
  CHECK(h.guard.status_gap_ms(h.now) >= 300000, "the silent time shows as the longest status gap");
  // a Data-ID the boiler really ignores is still left out
  b.silent[28] = true;
  h.run(b, 60000);
  CHECK(h.guard.left_out_list(h.now) == "28", "a Data-ID ignored by an answering boiler is still left out");
}

static void test_same_millisecond() {
  std::printf("== time stamps taken in the same millisecond (millis() | 1)\n");
  // the firmware's control step can run in the same millisecond as the
  // request or the answer it looks at: the stamp (t | 1) is then 1 ms ahead
  OtGuard g;
  OtOptions o;
  uint8_t type = OT_READ_DATA, id = 0, hb = 0x02, lb = 0;
  g.before_send(type, id, hb, lb, 400000, o);  // last request at 400001
  CHECK(!g.stalled(400000, 120000), "a request sent in the same millisecond is not a 2-minute stall");
  CHECK(g.stalled(400000 + 121000, 120000), "a real 2-minute stall is still seen");
  g.on_response(OT_READ_ACK, 0, 0, 0, 500000);  // status answer at 500001
  CHECK(g.link_up(500000), "an answer in the same millisecond: link up");
  CHECK(g.status_gap_ms(500000) < 1000, "an answer in the same millisecond: no huge status gap");
  CHECK(ot_link(true, 600000, 600001, false) == OT_OK, "OpenTherm status: an answer in the same millisecond is connected");
  CHECK(!ot_silent(600000, 600001), "an answer in the same millisecond does not clear the boiler readings");
  Sample smp;
  smp.set(21.5f, 700001);
  CHECK(smp.fresh(700000, 5000), "a reading taken in the same poll is fresh");
  CHECK(elapsed_ms(1000, 1001) == 0 && elapsed_ms(1001, 1000) == 1 && elapsed_ms(5, 0xFFFFFFF0u) == 21,
        "elapsed_ms: 0 when the stamp is later, wraps around millis()");
}

int main() {
  test_f88();
  test_normal();
  test_silent_reading();
  test_silent_setpoint();
  test_noise();
  test_status_options();
  test_heating_off();
  test_setpoint_check();
  test_sync_max();
  test_max_modulation();
  test_member_id();
  test_counters();
  test_link();
  test_same_millisecond();
  std::printf("OPENTHERM GUARD: %d checks, %d failures%s\n", checks, failures, failures ? "" : " - ALL PASSED");
  return failures ? 1 : 0;
}
