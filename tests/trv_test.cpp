// Host tests of components/blutrv/trv_core.h against simulated Shelly BLU TRV valves.
// Build: g++ -std=gnu++17 -O2 -I ../components/blutrv trv_test.cpp -o /tmp/trv_test
#include "trv_core.h"

#include <algorithm>
#include <functional>
#include <map>
#include <random>
#include <set>

using namespace blutrv;

static int failures = 0, checks = 0;
#define CHECK(c, ...)                                           \
  do {                                                          \
    checks++;                                                   \
    if (!(c)) {                                                 \
      failures++;                                               \
      printf("  FAIL %s:%d %s  ", __FILE__, __LINE__, #c);      \
      printf(__VA_ARGS__);                                      \
      printf("\n");                                             \
    }                                                           \
  } while (0)

struct Faults {
  double drop = 0;          // probability of a link loss at every GATT operation
  double connect_fail = 0;  // status 133
  double ignore_move = 0;   // the valve answers ok and does not move
  double no_answer = 0;     // a call without an answer
  double auth_fail = 0;     // a good bond refused once
  int mtu = 250;
  bool blob = true;         // Bluedroid joins full packets of one read
  bool silent_close = false;
  bool late_reason = false;  // the link falls before the reason of the refusal arrives
  bool busy_error = false;   // while busy every write is refused with 0x85, else no answer
  bool busy_moving = false;
  bool busy_drops = false;  // the link falls while it calibrates
};

// One valve
struct SV {
  uint64_t addr = 0;
  bool bond_esp = false, bond_valve = false;
  bool enabled = true, calibrated = true;
  double pos = 0;
  int target = 0, steps = 0, moves = 0, calibrations = 0, connects = 0, refused_outside = 0;
  uint32_t pairing_until = 0, busy_until = 0, next_adv = 0;
  bool out_of_range = false, no_flag = false;
  int accepts = 15;        // security profiles accepted, one bit each
  long pin = -1;           // a PIN set from the app: only a keyboard profile, and the number
  uint32_t calibration = 10000;
  double travel = 8000;    // ms from 0 to 100
  bool ignore_move = false;
};

struct Sim : Port {
  Faults f;
  Engine *e = nullptr;
  std::vector<SV> v;
  std::mt19937 rng{1};
  uint32_t now = 1000;
  std::multimap<uint32_t, std::function<void()>> ev;
  bool radio = true;
  // radio
  int cur = -1;  // the valve of the link
  bool opening = false, up = false, encrypted = false, closing = false, fell = false;
  uint32_t down_at = 0;
  int gen = 0, profile = -1, saves = 0, writes_plain = 0;
  bool active = false, verbose = false, fast = false;
  std::set<int> profiles;
  std::string rx, out;
  uint32_t want = 0;
  size_t given = 0;
  std::vector<std::string> methods;
  std::vector<std::pair<uint64_t, int>> keypresses;  // valve, PIN given

  explicit Sim(int n = 1) {
    for (int i = 0; i < n; i++) {
      SV s;
      s.addr = 0x9C64A1C03E00ULL + i;
      v.push_back(s);
    }
  }
  int idx(uint64_t a) const {
    for (size_t i = 0; i < v.size(); i++)
      if (v[i].addr == a)
        return (int) i;
    return -1;
  }
  double rnd() { return std::uniform_real_distribution<>(0, 1)(rng); }
  void at(uint32_t d, std::function<void()> fn) { ev.emplace(now + d, fn); }
  void op(uint32_t d, std::function<void()> fn) {
    int g = gen;
    at(d, [=, this] { if (up && g == gen) fn(); });
  }
  void down(const std::string &why) {
    down_at = now;
    fell = true;
    e->link_down(why);
  }
  void lose(const char *why) {
    if (!up) return;
    encrypted = false;
    up = false;
    gen++;
    if (rnd() < 0.5) {
      down(why);
      return;
    }
    closing = true;
    e->link_lost(why);  // the stack needs a moment to free the link
    at(200 + (uint32_t) (rnd() * 900), [this, w = std::string(why)] { closing = false; down(w); });
  }

  bool ready() override { return radio; }
  bool connect(uint64_t a, uint8_t) override {
    CHECK(radio, "connect with the radio off");
    CHECK(!opening && !up, "connect twice");
    if (closing) return false;
    CHECK(!fell || now - down_at >= 2980, "connected again after %u ms", now - down_at);
    cur = idx(a);
    opening = true;
    int g = ++gen;
    if (cur < 0 || v[cur].out_of_range) {
      at(40000, [=, this] { if (opening && g == gen) { opening = false; down("timeout"); } });
      return true;
    }
    v[cur].connects++;
    const bool fail = rnd() < f.connect_fail;
    at(300 + (uint32_t) (rnd() * (fast && now < v[cur].pairing_until ? 700 : 8000)), [=, this] {
      if (!opening || g != gen) return;
      opening = false;
      if (fail) {
        down("status 133");
        return;
      }
      up = true;
      encrypted = false;
      rx.clear();
      out.clear();
      want = 0;
      e->link_up();
    });
    return true;
  }
  void disconnect() override {
    int g = ++gen;
    if (f.silent_close) {
      up = opening = encrypted = false;
      return;
    }
    at(60, [=, this] { if (g == gen) { up = opening = encrypted = false; gen++; down("closed"); } });
  }
  void do_secure() {
    SV &s = v[cur];
    if (s.bond_esp && s.bond_valve) {
      if (rnd() < f.auth_fail) { e->secured(false, "0x50"); return; }
      encrypted = true;
      e->secured(true, "");
      return;
    }
    const bool mode = now < s.pairing_until;
    if (mode && !s.bond_esp && (s.accepts >> std::max(profile, 0) & 1)) {
      if (s.pin >= 0) {  // passkey entry: only with a keyboard
        if (profile != PROFILE_KEYBOARD) { e->secured(false, "0x03 authentication requirements"); return; }
        const long given = e->passkey();
        keypresses.push_back({s.addr, (int) given});
        if (given != s.pin) { e->secured(false, "0x01 wrong PIN"); return; }
      }
      s.bond_esp = s.bond_valve = encrypted = true;
      e->secured(true, "");
    } else if (f.late_reason) {
      s.refused_outside += !mode;
      lose("0x13");
      e->secured(false, "late");
    } else {
      s.refused_outside += !mode;
      e->secured(false, s.bond_esp ? "key missing" : "pairing not allowed");
    }
  }
  bool secure() override { op(150, [this] { do_secure(); }); return true; }
  void forget_bond(uint64_t a) override { int i = idx(a); if (i >= 0) v[i].bond_esp = false; }
  void security(int p) override { CHECK(!up && !opening, "security on an open link"); profile = p; profiles.insert(p); }
  void scan_active(bool on) override { active = on; }
  size_t chunk() override { return f.mtu - 3; }
  void log(char l, const std::string &t) override { if (verbose) printf("%9.1f %c %s\n", now / 1000.0, l, t.c_str()); }
  void save() override { saves++; }

  bool write(Chr c, const uint8_t *d, size_t n) override {
    CHECK(up, "write on a closed link");
    CHECK(n <= (size_t) f.mtu - 3, "write of %zu bytes", n);
    std::string data((const char *) d, n);
    op(30, [=, this] {
      SV &s = v[cur];
      if (rnd() < f.drop) { lose("0x08"); return; }
      if (!encrypted) { writes_plain++; e->written(false, 15); return; }
      if (f.busy_error && (now < s.busy_until || (f.busy_moving && s.pos != s.target))) { e->written(false, 0x85); return; }
      if (c == Chr::TX_CTL) {
        want = (uint8_t) data[0] << 24 | (uint8_t) data[1] << 16 | (uint8_t) data[2] << 8 | (uint8_t) data[3];
        rx.clear();
        out.clear();
        given = 0;
      } else {
        rx += data;
        if (rx.size() >= want) handle(rx.substr(0, want));
      }
      e->written(true, 0);
    });
    return true;
  }
  bool read(Chr c) override {
    CHECK(up, "read on a closed link");
    op(30, [=, this] {
      if (rnd() < f.drop) { lose("0x08"); return; }
      if (!encrypted) { e->received(false, 15, nullptr, 0); return; }
      if (c == Chr::RX_CTL) {
        uint32_t n = out.size() - given;
        uint8_t b[4] = {(uint8_t) (n >> 24), (uint8_t) (n >> 16), (uint8_t) (n >> 8), (uint8_t) n};
        e->received(true, 0, b, 4);
      } else {
        size_t n = std::min<size_t>(out.size() - given, f.mtu - 1);
        if (f.blob) n = std::min<size_t>(out.size() - given, 600);
        std::string part = out.substr(given, n);
        given += n;
        e->received(true, 0, (const uint8_t *) part.data(), part.size());
      }
    });
    return true;
  }
  static std::string field(const std::string &req, const char *key) {  // tiny: the requests are ours
    size_t p = req.find(std::string("\"") + key + "\":");
    if (p == std::string::npos) return "";
    p += strlen(key) + 3;
    size_t q = p;
    while (q < req.size() && req[q] != ',' && req[q] != '}') q++;
    std::string r = req.substr(p, q - p);
    if (!r.empty() && r[0] == '"') r = r.substr(1, r.size() - 2);
    return r;
  }
  void handle(const std::string &req) {
    SV &s = v[cur];
    JVal d;
    CHECK(parse_json(req, d) && d.type == JVal::OBJ, "request not JSON: %s", req.c_str());
    const std::string m = field(req, "method");
    methods.push_back(m);
    if (rnd() < f.no_answer) return;
    std::string id = field(req, "id"), res = "null", err;
    if (now < s.busy_until) return;  // calibrating: ignores everything
    if (m == "Shelly.GetDeviceInfo")
      res = fmt(R"({"id":"shellyblutrv-%04x","mac":"9C64A1C03E08","fw_id":"20261019-132000/v1.5.1@caa0357e","bl_ver":5,"app":"BluTRV","model":"BluTRV","batch":"1","ver":"1.5.1","hw_id":"1"})", (unsigned) (s.addr & 0xFFFF));
    else if (m == "Trv.GetConfig")
      res = fmt(R"({"id":0,"enable":%s,"override_enable":true,"min_valve_position":0,"default_boost_duration":1800,"default_override_duration":2147483647,"default_override_target_C":8,"max_compensation_C":3,"min_target_C":4,"max_target_C":30,"flags":["power_save","silent_mode"]})", s.enabled ? "true" : "false");
    else if (m == "Trv.SetConfig") {
      s.enabled = field(req, "enable") == "true";
      res = R"({"restart_required":false})";
    } else if (m == "TRV.GetStatus")
      res = fmt(R"({"id":0,"pos":%d,"steps":%d,"current_C":22.55,"target_C":5,"schedule_rev":0,"errors":[%s]})", (int) std::lround(s.pos), s.steps, s.calibrated ? "" : "\"not_calibrated\"");
    else if (m == "TRV.SetPosition") {
      if (s.enabled) err = R"({"code":-109,"message":"thermostat enabled"})";
      else if (s.moves++, !s.ignore_move && rnd() >= f.ignore_move) s.target = atoi(field(req, "pos").c_str());
    } else if (m == "TRV.Calibrate") {
      s.calibrations++;
      s.busy_until = now + s.calibration;
      at(s.calibration, [this, c = cur] { v[c].calibrated = true; });
      if (f.busy_drops) at(5000, [this] { lose("0x08"); });
    } else if (m == "TRV.PairingComplete") {
    } else
      err = R"({"code":404,"message":"No handler"})";
    std::string a = "{\"id\":" + id + ",\"src\":\"shellyblutrv\",\"dst\":\"copernitherm\"," +
                    (err.empty() ? "\"result\":" + res : "\"error\":" + err) + "}";
    op(120, [=, this] { out = a; given = 0; });
  }
  void run(uint32_t ms) {
    for (uint32_t end = now + ms; now < end; now += 10) {
      for (size_t i = 0; i < v.size(); i++) {
        SV &s = v[i];
        if (s.pos != s.target) {
          double step = 100.0 / (s.travel / 10), b = s.pos;
          s.pos += std::clamp<double>(s.target - s.pos, -step, step);
          s.steps += b != s.pos;
        }
        if (now >= s.next_adv && !s.out_of_range && radio) {
          const bool pm = now < s.pairing_until;
          s.next_adv = now + (pm ? 350 : 8000) + (uint32_t) (i * 37);
          if (opening || up) continue;  // the scan is stopped while a link is in use
          Adv a;
          a.trv = true;
          a.battery = 93;
          a.temperature = 24.5f + i;
          a.pairing = pm && active && !s.no_flag;
          e->on_adv(s.addr, 0, -61 - (int) i, a);
        }
      }
      while (!ev.empty() && ev.begin()->first <= now) {
        auto fn = ev.begin()->second;
        ev.erase(ev.begin());
        fn();
      }
      e->tick(now);
    }
  }
  bool idle(uint32_t limit) {
    for (uint32_t t = 0; t < limit; t += 100) {
      run(100);
      if (!e->busy()) return true;
    }
    return false;
  }
  int connects() const { int n = 0; for (auto &s : v) n += s.connects; return n; }
};

struct Bench {
  Sim s;
  Engine e;
  explicit Bench(int n = 1) : s(n), e(s) {
    s.e = &e;
    s.fast = true;  // in pairing mode the valve is heard every 350 ms: connected at once
  }
  // pairs the valve `i` of the simulator: true if it worked
  bool pair(int i, long pin = -1) {
    s.run(9000);
    e.request_pairing(pin);
    s.v[i].pairing_until = s.now + 30000;
    s.idle(130000);
    return e.pairing == Pair::PAIRED && slot(i) >= 0;
  }
  int slot(int i) const {
    for (int k = 0; k < MAX_VALVES; k++)
      if (e.valves[k].used && e.valves[k].address == s.v[i].addr) return k;
    return -1;
  }
  const Valve &val(int i) const {
    static const Valve none;
    return slot(i) < 0 ? none : e.valves[slot(i)];
  }
};

static std::vector<uint8_t> bytes(const char *h) {
  std::vector<uint8_t> v;
  for (; h[0] && h[1]; h += 2) {
    unsigned b;
    sscanf(h, "%2x", &b);
    v.push_back(b);
  }
  return v;
}

static void test_json() {
  JVal d;
  CHECK(parse_json(R"({"id":7,"result":{"pos":80,"current_C":21.11,"errors":["a","b"],"x":null,"ok":true,"t":"q\"w"}})", d), "parse");
  const JVal *r = d.get("result");
  CHECK(r && r->get("pos")->integer(-1) == 80 && std::fabs(r->get("current_C")->n - 21.11) < 1e-9, "numbers");
  CHECK(r->get("errors")->items.size() == 2 && r->get("errors")->items[1].second.s == "b", "array");
  CHECK(r->get("x")->null() && r->get("ok")->b && r->get("t")->s == "q\"w", "null bool string");
  CHECK(d.get("id")->integer(-1) == 7 && d.get("nothing") == nullptr, "id");
  CHECK(parse_json(" { } ", d) && d.type == JVal::OBJ && d.items.empty(), "empty");
  CHECK(parse_json(R"({"error":{"code":-109,"message":"thermostat enabled"}})", d) && d.get("error")->get("code")->integer(0) == -109, "error");
  const char *bad[] = {"", "{", "{\"a\"}", "{\"a\":}", "[1,]", "{\"a\":1}x", "\"abc", "{\"a\":tru}", "[[[[[[[[[[[1]]]]]]]]]]]"};
  for (const char *b : bad) CHECK(!parse_json(b, d), "accepted: %s", b);
  std::mt19937 r2(5);  // random bytes never crash it
  const char alphabet[] = "{}[]\":,0123456789.-eEtruefalsn \\ux";
  for (int i = 0; i < 200000; i++) {
    std::string x(r2() % 40, ' ');
    for (auto &c : x) c = alphabet[r2() % (sizeof(alphabet) - 1)];
    parse_json(x, d);
  }
  CHECK(json_text("a\"b\\c\nd") == "\"a\\\"b\\\\c d\"", "%s", json_text("a\"b\\c\nd").c_str());
}

static void test_adv() {
  // the advertisement of the real valve (report of 21/12): battery 100, target 5.0, current 21.1
  auto v = bytes("0201061116D2FC4400550164453200" "45D300540136");
  Adv a = decode_adv(v.data(), v.size());
  CHECK(a.trv && a.battery == 100 && std::fabs(a.temperature - 21.1f) < .01f, "trv %d battery %d %f", a.trv, a.battery, a.temperature);
  // in pairing mode, with the scan response (name SBTR-EU3E08 and Allterco data with the flag)
  v = bytes("0201061316D2FC4400CF01643A0145320045D4005401380C08534254522D45553345303810FFA90B0111000B08000A083EC0A1649C");
  a = decode_adv(v.data(), v.size());
  CHECK(a.trv && a.shelly && a.pairing && a.model == 8 && std::fabs(a.temperature - 21.2f) < .01f, "pairing %d model %d", a.pairing, a.model);
  // the other Shelly frame of the same valve: model 515 in BTHome, not a TRV reading
  v = bytes("0201061016D2FC4400790164F00302F100010501");
  a = decode_adv(v.data(), v.size());
  CHECK(!a.trv, "model 515");
  // BLU H&T: one temperature, another model
  v = bytes("0916D2FC4401644509010000");
  a = decode_adv(v.data(), 10);
  CHECK(!a.trv, "H&T is not a valve");
  // encrypted (a PIN was set): nothing read from it
  v = bytes("0816D2FC4501020304");
  a = decode_adv(v.data(), v.size());
  CHECK(a.encrypted && !a.trv && a.battery < 0, "encrypted");
  std::mt19937 r(3);  // truncated and random bytes never read outside
  for (int i = 0; i < 200000; i++) {
    std::vector<uint8_t> x(r() % 63);
    for (auto &b : x) b = r();
    if (x.size() > 8 && i % 2) {
      x[0] = x.size() - 1;
      x[1] = i % 4 == 1 ? 0x16 : 0xFF;
      x[2] = i % 4 == 1 ? 0xD2 : 0xA9;
      x[3] = i % 4 == 1 ? 0xFC : 0x0B;
      if (i % 4 == 1) x[4] = 0x44;
    }
    decode_adv(x.data(), x.size());
  }
  CHECK(close_enough(20, 23) && !close_enough(20, 24) && close_enough(0, 1) && !close_enough(0, 2) && !close_enough(100, 98) && !close_enough(50, -1), "tolerance");
}

static void test_pairing() {
  {  // one valve
    Bench b;
    CHECK(b.pair(0), "%s", pair_key(b.e.pairing));
    CHECK(!b.s.active, "scan left active");
    const Valve &v = b.val(0);
    CHECK(v.name == "TRV 3E00" && v.firmware == "1.5.1" && v.model == "BluTRV" && v.enabled == 1 && !v.driven, "%s %s %s", v.name.c_str(), v.model.c_str(), v.firmware.c_str());
    CHECK(b.s.saves > 0 && b.s.writes_plain == 0, "saved");
    b.s.run(10000);
    CHECK(!b.s.up, "link closed when idle");
    CHECK(!b.e.radio_needed(), "radio not needed: output off, own thermostat");
  }
  {  // six valves, then no room for a seventh; an already paired valve is never taken again
    Bench b(7);
    for (int i = 0; i < 6; i++) {
      b.s.v[0].pairing_until = i ? b.s.now + 30000 : 0;  // the first one too: it must not be chosen again
      CHECK(b.pair(i), "valve %d: %s", i, pair_key(b.e.pairing));
    }
    CHECK(b.e.count() == 6, "%d", b.e.count());
    b.e.request_pairing();
    CHECK(b.e.pairing == Pair::FULL && !b.e.busy(), "full");
    b.e.forget(b.slot(2));
    CHECK(b.e.count() == 5 && b.pair(6), "after forget: %s", pair_key(b.e.pairing));
  }
  {  // not in pairing mode: it ends, and says why
    Bench b;
    b.s.run(9000);
    b.e.request_pairing();
    CHECK(b.s.idle(130000), "ends");
    CHECK(b.e.pairing == Pair::REFUSED || b.e.pairing == Pair::TIMEOUT, "%s", pair_key(b.e.pairing));
    CHECK(b.e.count() == 0 && b.e.valves[0].address == 0, "slot left clean");
  }
  {  // nothing around
    Bench b;
    b.s.v[0].out_of_range = true;
    b.e.request_pairing();
    CHECK(b.s.idle(130000), "ends");
    CHECK(b.e.pairing == Pair::NONE, "%s", pair_key(b.e.pairing));
  }
  {  // the valve put in pairing mode late
    Bench b;
    b.s.run(9000);
    b.e.request_pairing();
    b.s.run(35000);
    b.s.v[0].pairing_until = b.s.now + 30000;
    CHECK(b.s.idle(90000), "ends");
    CHECK(b.e.pairing == Pair::PAIRED, "late: %s", pair_key(b.e.pairing));
    CHECK(b.s.v[0].refused_outside == 0, "tried too early: %d", b.s.v[0].refused_outside);
  }
  // every mix of what the valve accepts and of how it announces the pairing mode
  for (int only = 0; only < 4; only++)
    for (int flag = 0; flag < 2; flag++)
      for (int late = 0; late < 2; late++)
        for (unsigned seed = 1; seed < 15; seed++) {
          Bench b;
          b.s.rng.seed(seed);
          b.s.v[0].accepts = 1 << only;
          b.s.v[0].no_flag = flag;
          b.s.f.late_reason = late;
          b.s.fast = true;
          b.s.run(9000);
          b.e.request_pairing();
          b.s.run(5000 + seed * 500);
          CHECK(b.s.connects() == 0, "connected before the pairing mode");
          b.s.v[0].pairing_until = b.s.now + 30000;
          CHECK(b.s.idle(130000), "ends");
          CHECK(b.e.pairing == Pair::PAIRED, "only %d flag %d late %d seed %u: %s", only, !flag, late, seed, pair_key(b.e.pairing));
        }
  {  // forgotten and paired again with the same board: one key, not two
    Bench b;
    CHECK(b.pair(0), "first");
    b.e.forget(b.slot(0));
    CHECK(b.e.count() == 0 && !b.s.v[0].bond_esp, "forgotten");
    CHECK(b.pair(0), "again: %s", pair_key(b.e.pairing));
  }
}

static void test_pin() {
  {  // a PIN set from the app: asked once, then given
    Bench b;
    b.s.v[0].pin = 123456;
    CHECK(!b.pair(0), "paired without the PIN");
    CHECK(b.e.pairing == Pair::PIN && b.e.pin_wanted(), "%s", pair_key(b.e.pairing));
    CHECK(b.e.count() == 0, "nothing kept");
    CHECK(b.pair(0, 123456), "with the PIN: %s", pair_key(b.e.pairing));
    CHECK(b.s.keypresses.back().second == 123456, "PIN sent");
    CHECK(!b.e.pin_wanted(), "PIN still wanted");
  }
  {  // a wrong PIN: refused, and the page says to reset the valve
    Bench b;
    b.s.v[0].pin = 123456;
    CHECK(!b.pair(0, 654321), "paired with a wrong PIN");
    CHECK(b.e.pairing == Pair::REFUSED, "%s", pair_key(b.e.pairing));
  }
  {  // no PIN on the valve: the PIN given is never used
    Bench b;
    CHECK(b.pair(0, 111111), "%s", pair_key(b.e.pairing));
    CHECK(b.s.keypresses.empty(), "PIN used");
  }
}

static int sum_moves(const Sim &s) { int n = 0; for (auto &x : s.v) n += x.moves; return n; }

static void test_drive() {
  Bench b(3);
  for (int i = 0; i < 3; i++) CHECK(b.pair(i), "pair %d", i);
  b.s.run(15000);
  CHECK(!b.e.radio_needed(), "nothing to do yet");
  b.e.drive(true, 40);
  CHECK(b.e.radio_needed(), "radio needed");
  b.s.run(200000);
  for (int i = 0; i < 3; i++) {
    CHECK(std::lround(b.s.v[i].pos) == 40 && !b.s.v[i].enabled, "valve %d at %.0f", i, b.s.v[i].pos);
    CHECK(b.val(i).driven && b.val(i).position == 40 && std::strcmp(b.e.state_key(b.slot(i)), "ok") == 0, "valve %d: %s", i, b.e.state_key(b.slot(i)));
  }
  CHECK(b.s.saves >= 3, "driven saved");
  // small changes are not sent: the motor costs battery
  int moves = sum_moves(b.s);
  for (int p : {41, 42, 43, 41, 38}) { b.e.drive(true, p); b.s.run(20000); }
  CHECK(sum_moves(b.s) == moves, "moved for %d moves", sum_moves(b.s) - moves);
  b.e.drive(true, 44);
  b.s.run(120000);
  for (int i = 0; i < 3; i++) CHECK(std::lround(b.s.v[i].pos) == 44, "valve %d at %.0f", i, b.s.v[i].pos);
  // closed means closed
  b.e.drive(true, 2);
  b.s.run(120000);
  for (int i = 0; i < 3; i++) CHECK(std::lround(b.s.v[i].pos) == 2, "valve %d at %.0f", i, b.s.v[i].pos);
  b.e.drive(true, 0);
  b.s.run(120000);
  for (int i = 0; i < 3; i++) CHECK(std::lround(b.s.v[i].pos) == 0, "closed: valve %d at %.0f", i, b.s.v[i].pos);
  // the PID moves on while a command is under way: the newest value wins, no queue of old ones
  b.s.methods.clear();
  for (int p = 10; p <= 90; p += 10) { b.e.drive(true, p); b.s.run(1500); }
  b.s.run(200000);
  for (int i = 0; i < 3; i++) CHECK(std::lround(b.s.v[i].pos) == 90, "valve %d at %.0f", i, b.s.v[i].pos);
  int sets = 0;
  for (auto &m : b.s.methods) sets += m == "TRV.SetPosition";
  CHECK(sets <= 6, "%d commands for 3 valves", sets);
  // moved by hand: back within 30 minutes, not before, with few connections
  b.s.run(60000);
  b.s.v[1].target = 30;
  b.s.run(60000);
  CHECK(std::lround(b.s.v[1].pos) == 30, "moved by hand");
  const int c0 = b.s.connects();
  b.s.run(25 * 60000);
  CHECK(std::lround(b.s.v[1].pos) == 30 || std::lround(b.s.v[1].pos) == 90, "x");
  b.s.run(6 * 60000);
  CHECK(std::lround(b.s.v[1].pos) == 90, "not restored: %.0f", b.s.v[1].pos);
  b.s.run(4 * 3600000);
  const int per_hour = (b.s.connects() - c0) * 60 / (35 + 240) / 3;
  CHECK(per_hour >= 1 && per_hour <= 3, "%d connections per valve per hour", per_hour);
  // somebody switched its own thermostat on from an app
  b.s.v[2].enabled = true;
  b.s.v[2].target = 20;
  b.s.run(31 * 60000);
  CHECK(!b.s.v[2].enabled && std::lround(b.s.v[2].pos) == 90, "taken back: %d %.0f", b.s.v[2].enabled, b.s.v[2].pos);
  // output off: every valve goes back to its own thermostat, then the radio is free
  b.e.drive(false, 0);
  CHECK(b.s.idle(300000), "x");
  b.s.run(10000);
  for (int i = 0; i < 3; i++) CHECK(b.s.v[i].enabled && !b.val(i).driven && std::strcmp(b.e.state_key(b.slot(i)), "self") == 0, "valve %d not given back", i);
  CHECK(!b.e.radio_needed(), "radio still needed");
  const int c1 = b.s.connects();
  b.s.run(3 * 3600000);
  CHECK(b.s.connects() == c1, "connections with the output off");
}

static void test_cycle() {
  Bench b(2);
  for (int i = 0; i < 2; i++) CHECK(b.pair(i), "pair %d", i);
  const uint32_t cycle = 10 * 60000;
  b.e.drive(true, 40, cycle);
  b.s.run(120000);
  for (int i = 0; i < 2; i++) CHECK(std::lround(b.s.v[i].pos) == 40, "first position at once: %.0f", b.s.v[i].pos);
  const int m0 = sum_moves(b.s);
  for (int k = 0; k < 40; k++) { b.e.drive(true, 40 + k, cycle); b.s.run(10000); }  // the PID moves every 10 s
  const int m1 = sum_moves(b.s);
  CHECK(m1 - m0 <= 2 * 2, "%d moves in 400 s", m1 - m0);
  CHECK(std::lround(b.s.v[0].pos) != 79, "followed every step");
  b.s.run(cycle);
  CHECK(std::lround(b.s.v[0].pos) == 79 && std::lround(b.s.v[1].pos) == 79, "after a cycle: %.0f", b.s.v[0].pos);
  b.e.drive(true, 0, cycle);  // closed goes at once
  b.s.run(90000);
  CHECK(std::lround(b.s.v[0].pos) == 0 && std::lround(b.s.v[1].pos) == 0, "closed: %.0f", b.s.v[0].pos);
  b.e.drive(true, 100, cycle);  // so does fully open
  b.s.run(90000);
  CHECK(std::lround(b.s.v[0].pos) == 100, "open: %.0f", b.s.v[0].pos);
  // its own thermostat switched on from an app: taken back at once, whatever the cycle
  b.e.drive(true, 60, cycle);
  b.s.run(cycle + 120000);
  b.s.v[1].enabled = true;
  b.s.v[1].target = 20;
  b.s.run(31 * 60000);
  CHECK(!b.s.v[1].enabled && std::lround(b.s.v[1].pos) == 60, "taken back: %.0f", b.s.v[1].pos);
}

static void test_restore() {
  {  // restart with the output on: status first, then the position
    Bench b(2);
    for (int i = 0; i < 2; i++) { b.s.v[i].bond_esp = b.s.v[i].bond_valve = true; b.s.v[i].enabled = false; b.s.v[i].pos = b.s.v[i].target = 60; }
    b.e.restore(0, b.s.v[0].addr, 0, "Window", true);
    b.e.restore(3, b.s.v[1].addr, 0, "", true);
    CHECK(b.e.count() == 2 && b.e.valves[3].name == "TRV 3E01", "%s", b.e.valves[3].name.c_str());
    b.e.drive(true, 61);
    b.s.run(120000);
    CHECK(b.s.v[0].moves == 0 && b.s.v[1].moves == 0, "moved for 1 %%");
    CHECK(b.e.valves[0].position == 60 && b.e.valves[0].contact != 0, "read");
    b.e.drive(true, 20);
    b.s.run(120000);
    CHECK(std::lround(b.s.v[0].pos) == 20 && std::lround(b.s.v[1].pos) == 20, "moved");
  }
  {  // restart with the output off and a valve still driven: it is given back
    Bench b(1);
    b.s.v[0].bond_esp = b.s.v[0].bond_valve = true;
    b.s.v[0].enabled = false;
    b.e.restore(0, b.s.v[0].addr, 0, "Sofa", true);
    b.e.drive(false, 0);
    CHECK(b.e.radio_needed(), "to give back");
    b.s.run(120000);
    CHECK(b.s.v[0].enabled && !b.e.valves[0].driven && !b.e.radio_needed(), "given back");
  }
  {  // the radio is still off: nothing starts, then everything goes
    Bench b(1);
    b.s.v[0].bond_esp = b.s.v[0].bond_valve = true;
    b.e.restore(0, b.s.v[0].addr, 0, "", false);
    b.s.radio = false;
    b.e.drive(true, 50);
    b.s.run(60000);
    CHECK(b.s.connects() == 0 && !b.e.busy(), "started without the radio");
    b.s.radio = true;
    b.s.run(120000);
    CHECK(std::lround(b.s.v[0].pos) == 50, "%.0f", b.s.v[0].pos);
  }
}

static void test_forget_calibrate() {
  {  // a driven valve: given back, then removed
    Bench b(2);
    CHECK(b.pair(0) && b.pair(1), "pair");
    b.e.drive(true, 70);
    b.s.run(120000);
    b.e.forget(b.slot(0));
    CHECK(std::strcmp(b.e.state_key(0), "forget") == 0, "%s", b.e.state_key(0));
    b.s.run(120000);
    CHECK(b.slot(0) < 0 && b.s.v[0].enabled && !b.s.v[0].bond_esp, "forgotten and given back");
    CHECK(b.slot(1) >= 0 && std::lround(b.s.v[1].pos) == 70, "the other one goes on");
  }
  {  // out of reach: forgotten all the same
    Bench b(1);
    CHECK(b.pair(0), "pair");
    b.e.drive(true, 70);
    b.s.run(120000);
    b.s.v[0].out_of_range = true;
    b.e.forget(b.slot(0));
    b.s.run(15 * 60000);
    CHECK(b.e.count() == 0, "still there");
  }
  // calibration, also while the valve refuses everything or drops the link
  for (int error = 0; error < 2; error++)
    for (int drops = 0; drops < 2; drops++)
      for (uint32_t ms : {8000u, 30000u, 100000u})
        for (unsigned seed = 1; seed < 6; seed++) {
          Bench b;
          b.s.rng.seed(seed);
          CHECK(b.pair(0), "pair");
          b.s.v[0].calibrated = false;
          b.s.v[0].calibration = ms;
          b.s.f.busy_error = error;
          b.s.f.busy_drops = drops;
          b.e.calibrate(b.slot(0));
          CHECK(std::strcmp(b.e.state_key(b.slot(0)), "cal") == 0, "calibrating from the request: %s", b.e.state_key(b.slot(0)));
          b.s.run(1000);
          CHECK(std::strcmp(b.e.state_key(b.slot(0)), "cal") == 0, "calibrating: %s", b.e.state_key(b.slot(0)));
          CHECK(b.s.idle(300000), "ends");
          CHECK(std::strcmp(b.e.state_key(b.slot(0)), "cal") != 0, "no longer calibrating: %s", b.e.state_key(b.slot(0)));
          CHECK(b.s.v[0].calibrations == 1, "%d calibrations (error %d, drops %d, %u ms)", b.s.v[0].calibrations, error, drops, ms);
          CHECK(b.s.v[0].calibrated && b.val(0).errors.empty() && b.val(0).failures == 0, "calibrated (error %d drops %d %u ms seed %u): %s", error, drops, ms, seed, b.val(0).problem.c_str());
        }
}

static void test_unreachable() {
  Bench b(3);
  for (int i = 0; i < 3; i++) CHECK(b.pair(i), "pair %d", i);
  b.e.drive(true, 50);
  b.s.run(120000);
  b.s.v[1].out_of_range = true;
  b.e.drive(true, 80);
  b.s.run(10 * 60000);
  CHECK(std::lround(b.s.v[0].pos) == 80 && std::lround(b.s.v[2].pos) == 80, "the others wait for the lost one");
  CHECK(std::strcmp(b.e.state_key(b.slot(1)), "lost") == 0 && !b.val(1).problem.empty(), "%s", b.e.state_key(b.slot(1)));
  const int tries = b.s.v[1].connects;
  b.s.run(3 * 3600000);
  CHECK(b.e.valves[b.slot(1)].failures <= 12, "%d attempts in 3 h", b.e.valves[b.slot(1)].failures);
  (void) tries;
  b.s.v[1].out_of_range = false;
  b.s.run(40 * 60000);
  CHECK(std::lround(b.s.v[1].pos) == 80 && b.val(1).failures == 0, "back: %.0f", b.s.v[1].pos);
}

// Everything goes wrong now and then: the engine never hangs and never claims a position that is not there
static void test_storm() {
  int claims = 0;
  for (int seed = 0; seed < 150; seed++) {
    Bench b(3);
    b.s.rng.seed(seed);
    for (int i = 0; i < 3; i++) CHECK(b.pair(i), "seed %d pair %d: %s", seed, i, pair_key(b.e.pairing));
    b.s.f.drop = 0.01 * (seed % 6);
    b.s.f.connect_fail = 0.05 * (seed % 5);
    b.s.f.ignore_move = 0.04 * (seed % 4);
    b.s.f.no_answer = 0.02 * (seed % 3);
    b.s.f.auth_fail = 0.1 * (seed % 3);
    b.s.f.mtu = seed % 7 == 0 ? 23 : 250;
    b.s.f.blob = seed % 3;
    b.s.f.silent_close = seed % 11 == 0;
    for (int k = 0; k < 10; k++) {
      const int p = b.s.rng() % 101;
      b.e.drive(true, p);
      b.s.run(4 * 60000 + b.s.rng() % 60000);
      for (int i = 0; i < 3; i++) {
        const Valve &v = b.val(i);
        if (v.failures == 0 && v.contact != 0 && v.position >= 0 && b.e.working_slot() != b.slot(i)) {
          claims++;
          // a valve read while it is still moving is taken as arrived within the tolerance
          CHECK(std::abs((int) std::lround(b.s.v[i].pos) - v.position) <= TOLERANCE || b.s.v[i].pos != b.s.v[i].target,
                "seed %d valve %d: thinks %d, it is at %.0f", seed, i, v.position, b.s.v[i].pos);
        }
      }
    }
    b.s.f = Faults();
    b.e.drive(true, 55);
    b.s.run(3 * 3600000);
    for (int i = 0; i < 3; i++)
      CHECK(close_enough(55, (int) std::lround(b.s.v[i].pos)) && b.val(i).failures == 0, "seed %d valve %d at %.0f, %s", seed, i, b.s.v[i].pos, b.val(i).problem.c_str());
    CHECK(b.s.writes_plain == 0, "plain write");
  }
  printf("storm: %d positions checked\n", claims);
}

static void debug_flag() {
  Bench b;
  b.s.verbose = true;
  b.s.v[0].pin = 123456;
  b.pair(0);
  printf("%s\n", pair_key(b.e.pairing));
}

int main(int argc, char **) {
  if (argc > 1) { debug_flag(); return 0; }
  test_json();
  test_adv();
  test_pairing();
  test_pin();
  test_drive();
  test_cycle();
  test_restore();
  test_forget_calibrate();
  test_unreachable();
  test_storm();
  printf("%d checks, %d failures\n", checks, failures);
  return failures != 0;
}
