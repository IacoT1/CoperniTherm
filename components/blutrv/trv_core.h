#pragma once

// CoperniTherm: Shelly BLU TRV radiator valves over Bluetooth, without a gateway.
// Everything that does not touch the hardware:
//
//  * decode_adv()  the advertisements of the valves (Allterco data and BTHome v2)
//  * Engine        up to MAX_VALVES valves, one connection at a time. Jobs (pair, position,
//                  status, calibration, release) made of RPC calls over GATT; every command
//                  is checked by reading the valve again.
//
// No ESPHome and no ESP-IDF in here, so it also runs on a computer against a simulated
// valve (tests/trv_test.cpp). The radio is behind the Port interface.

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace blutrv {

inline std::string fmt(const char *f, ...) __attribute__((format(printf, 1, 2)));
inline std::string fmt(const char *f, ...) {
  char buf[400];
  va_list ap;
  va_start(ap, f);
  vsnprintf(buf, sizeof(buf), f, ap);
  va_end(ap);
  return buf;
}

inline std::string mac_text(uint64_t a) {
  return fmt("%02X:%02X:%02X:%02X:%02X:%02X", (unsigned) (a >> 40) & 0xFF, (unsigned) (a >> 32) & 0xFF,
             (unsigned) (a >> 24) & 0xFF, (unsigned) (a >> 16) & 0xFF, (unsigned) (a >> 8) & 0xFF, (unsigned) a & 0xFF);
}

// ---------------------------------------------------------------- JSON
// The answers of the valve are short: a small reader is enough, and needs no library.

struct JVal {
  enum Type : uint8_t { NUL, BOOL, NUM, STR, ARR, OBJ } type{NUL};
  bool b{false};
  double n{0};
  std::string s;
  std::vector<std::pair<std::string, JVal>> items;  // keys are empty in an array

  const JVal *get(const char *key) const {
    if (this->type != OBJ)
      return nullptr;
    for (const auto &it : this->items)
      if (it.first == key)
        return &it.second;
    return nullptr;
  }
  bool null() const { return this->type == NUL; }
  int integer(int dflt) const { return this->type == NUM ? (int) std::lround(this->n) : dflt; }
  std::string text(const char *dflt) const { return this->type == STR ? this->s : std::string(dflt); }
};

class JsonReader {
 public:
  JsonReader(const char *p, size_t n) : p_(p), end_(p + n) {}
  bool read(JVal &v) {
    if (!this->value_(v, 0))
      return false;
    this->ws_();
    return this->p_ == this->end_;
  }

 protected:
  void ws_() {
    while (this->p_ < this->end_ && (*this->p_ == ' ' || *this->p_ == '\n' || *this->p_ == '\r' || *this->p_ == '\t'))
      this->p_++;
  }
  bool word_(const char *w) {
    const size_t n = std::strlen(w);
    if ((size_t) (this->end_ - this->p_) < n || std::strncmp(this->p_, w, n) != 0)
      return false;
    this->p_ += n;
    return true;
  }
  bool string_(std::string &out) {
    if (this->p_ >= this->end_ || *this->p_ != '"')
      return false;
    this->p_++;
    while (this->p_ < this->end_ && *this->p_ != '"') {
      char c = *this->p_++;
      if (c == '\\') {
        if (this->p_ >= this->end_)
          return false;
        c = *this->p_++;
        if (c == 'u') {  // only for completeness: the valve sends plain text
          if (this->end_ - this->p_ < 4)
            return false;
          unsigned u = 0;
          for (int i = 0; i < 4; i++) {
            const char h = *this->p_++;
            u = u * 16 + (h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : 0);
          }
          c = u < 0x80 ? (char) u : '?';
        } else if (c == 'n') {
          c = '\n';
        } else if (c == 't') {
          c = '\t';
        } else if (c == 'r') {
          c = '\r';
        } else if (c == 'b' || c == 'f') {
          c = ' ';
        }
      }
      out += c;
    }
    if (this->p_ >= this->end_)
      return false;
    this->p_++;
    return true;
  }
  bool value_(JVal &v, int depth) {
    if (depth > 8)
      return false;
    this->ws_();
    if (this->p_ >= this->end_)
      return false;
    const char c = *this->p_;
    if (c == '{' || c == '[') {
      const bool obj = c == '{';
      v.type = obj ? JVal::OBJ : JVal::ARR;
      this->p_++;
      this->ws_();
      if (this->p_ < this->end_ && *this->p_ == (obj ? '}' : ']')) {
        this->p_++;
        return true;
      }
      for (;;) {
        std::string key;
        if (obj) {
          this->ws_();
          if (!this->string_(key))
            return false;
          this->ws_();
          if (this->p_ >= this->end_ || *this->p_++ != ':')
            return false;
        }
        if (v.items.size() >= 64)
          return false;
        v.items.emplace_back(std::move(key), JVal());
        if (!this->value_(v.items.back().second, depth + 1))
          return false;
        this->ws_();
        if (this->p_ >= this->end_)
          return false;
        const char d = *this->p_++;
        if (d == ',')
          continue;
        return d == (obj ? '}' : ']');
      }
    }
    if (c == '"') {
      v.type = JVal::STR;
      return this->string_(v.s);
    }
    if (this->word_("true")) {
      v.type = JVal::BOOL;
      v.b = true;
      return true;
    }
    if (this->word_("false")) {
      v.type = JVal::BOOL;
      return true;
    }
    if (this->word_("null"))
      return true;
    char buf[32];
    size_t n = 0;
    while (this->p_ < this->end_ && n < sizeof(buf) - 1 &&
           (std::strchr("+-.eE", *this->p_) != nullptr || (*this->p_ >= '0' && *this->p_ <= '9')))
      buf[n++] = *this->p_++;
    if (n == 0)
      return false;
    buf[n] = 0;
    char *stop = nullptr;
    v.type = JVal::NUM;
    v.n = std::strtod(buf, &stop);
    return stop == buf + n;
  }

  const char *p_, *end_;
};

inline bool parse_json(const std::string &text, JVal &out) {
  out = JVal();
  return JsonReader(text.data(), text.size()).read(out);
}

// Text for a JSON string: what the page and MQTT receive
inline std::string json_text(const std::string &s) {
  std::string r = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') {
      r += '\\';
      r += c;
    } else if ((unsigned char) c < 0x20) {
      r += ' ';
    } else {
      r += c;
    }
  }
  return r + "\"";
}

// ---------------------------------------------------------------- advertisements

struct Adv {
  bool shelly{false};   // Allterco manufacturer data
  bool trv{false};      // it is a BLU TRV
  bool pairing{false};  // pairing mode, as announced in the manufacturer data
  bool encrypted{false};
  int model{-1};
  int battery{-1};
  float temperature{NAN};
  std::string name;
};

inline constexpr uint16_t ALLTERCO = 0x0BA9;
inline constexpr int MODEL_TRV = 0x0008;

inline void decode_allterco(const uint8_t *p, size_t n, Adv &a) {
  a.shelly = true;
  size_t i = 0;
  while (i < n) {
    const uint8_t type = p[i++];
    if (type == 0x01 && i + 2 <= n) {  // flags, bit 4 = pairing mode
      a.pairing = ((p[i] | p[i + 1] << 8) & 0x10) != 0;
      i += 2;
    } else if (type == 0x0A && i + 6 <= n) {  // MAC address
      i += 6;
    } else if (type == 0x0B && i + 2 <= n) {  // model
      a.model = p[i] | p[i + 1] << 8;
      i += 2;
    } else {
      break;
    }
  }
}

inline void decode_bthome(const uint8_t *p, size_t n, Adv &a) {
  if (n < 1 || (p[0] >> 5) != 2)
    return;
  if (p[0] & 0x01) {  // encrypted (a PIN was set): the valve is read over the connection
    a.encrypted = true;
    return;
  }
  int temperatures = 0;
  size_t i = 1;
  while (i < n) {
    const uint8_t id = p[i++];
    const size_t left = n - i;
    if (id == 0x00 && left >= 1) {  // packet id
      i += 1;
    } else if (id == 0x01 && left >= 1) {
      a.battery = p[i];
      i += 1;
    } else if (id == 0x3A && left >= 1) {  // button
      i += 1;
    } else if (id == 0x45 && left >= 2) {  // target, current, external: in this order
      if (temperatures == 1)
        a.temperature = (int16_t) (p[i] | p[i + 1] << 8) / 10.0f;
      temperatures++;
      i += 2;
    } else if ((id == 0x53 || id == 0x54) && left >= 1) {  // text, raw: length + data
      i += 1 + p[i];
    } else if (id == 0xF0 && left >= 2) {
      a.model = p[i] | p[i + 1] << 8;
      i += 2;
    } else if (id == 0xF1 && left >= 4) {
      i += 4;
    } else if (id == 0xF2 && left >= 3) {
      i += 3;
    } else {
      break;  // unknown object: its length is not known
    }
  }
  if (temperatures >= 2)
    a.trv = true;
}

// `p` is the raw advertisement, with the scan response after it: length, type, data...
inline Adv decode_adv(const uint8_t *p, size_t n) {
  Adv a;
  size_t i = 0;
  while (i + 1 < n) {
    const size_t len = p[i];
    if (len == 0) {  // padding between the advertisement and the scan response
      i++;
      continue;
    }
    if (i + 1 + len > n)
      break;
    const uint8_t type = p[i + 1];
    const uint8_t *d = p + i + 2;
    const size_t dl = len - 1;
    if (type == 0xFF && dl >= 2 && (d[0] | d[1] << 8) == ALLTERCO)
      decode_allterco(d + 2, dl - 2, a);
    else if (type == 0x16 && dl >= 2 && (d[0] | d[1] << 8) == 0xFCD2)
      decode_bthome(d + 2, dl - 2, a);
    else if (type == 0x08 || type == 0x09)
      a.name.assign((const char *) d, dl);
    i += 1 + len;
  }
  if (a.model == MODEL_TRV || a.name.rfind("SBTR", 0) == 0)
    a.trv = true;
  else if (a.model >= 0)
    a.trv = false;  // another Shelly BLU device that also sends temperatures
  return a;
}

// ---------------------------------------------------------------- radio interface

enum class Chr : uint8_t { TX_CTL, DATA, RX_CTL };

class Port {
 public:
  virtual ~Port() = default;
  virtual bool ready() = 0;                                          // the radio is on
  virtual bool connect(uint64_t address, uint8_t address_type) = 0;  // -> link_up() or link_down()
  virtual void disconnect() = 0;                                     // -> link_down()
  virtual bool secure() = 0;                                         // -> secured()
  virtual void forget_bond(uint64_t address) = 0;
  virtual void security(int profile) = 0;  // what the next pairing asks for
  virtual void scan_active(bool on) = 0;   // ask the devices for their scan response too
  virtual bool write(Chr c, const uint8_t *data, size_t len) = 0;  // -> written()
  virtual bool read(Chr c) = 0;                                    // -> received()
  virtual size_t chunk() = 0;                                      // bytes in one write
  virtual void log(char level, const std::string &text) = 0;       // 'E' 'W' 'I' 'D'
  virtual void save() = 0;                                         // the list of valves changed
};

// ---------------------------------------------------------------- data

inline constexpr int MAX_VALVES = 6;
// %: a smaller change is not sent (the motor costs battery), and a valve this close has arrived
inline constexpr int TOLERANCE = 3;
// A valve not heard over the connection for so long is read again: moved by hand, it goes back
inline constexpr uint32_t RECHECK = 30UL * 60000;
inline constexpr size_t VALVE_NAME_MAX = 24;

// Closed and fully open are exact: 2 % open is not closed
inline bool close_enough(int target, int position) {
  if (position < 0)
    return false;
  const int d = std::abs(target - position);
  return (target <= 0 || target >= 100) ? d <= 1 : d <= TOLERANCE;
}

struct Valve {
  bool used{false};
  uint64_t address{0};
  uint8_t address_type{0};
  std::string name;
  bool driven{false};      // its own thermostat is off, the position comes from here (saved)
  bool forgetting{false};  // given back to its own thermostat, then removed
  bool calibrate{false};   // calibration asked
  // advertisements
  int rssi{0};
  uint32_t last_adv{0};  // ms | 1, 0 = never heard
  int battery{-1};
  float temperature{NAN};
  // read over the connection
  int position{-1};
  int enabled{-1};  // its own thermostat: 1 on, 0 off, -1 not known
  std::string errors, model, firmware;
  uint32_t contact{0};  // last job that worked, ms | 1
  uint32_t moved_at{0};  // last position confirmed, ms | 1
  // the last job
  int failures{0};
  uint32_t retry_at{0};
  std::string problem;
};

struct Found {
  uint64_t address;
  uint8_t address_type;
  int rssi;
  bool pairing;
  uint32_t seen;
  uint32_t steady;  // heard without long gaps since then
};

// What the central asks for in a pairing. The default of Bluedroid wants a PIN (MITM) and declares
// no keyboard and no display: accepted by the V2 with firmware 1.5.1, a stricter one can refuse it.
// With a keyboard the valve can ask for its PIN.
inline constexpr int PROFILES = 4;
inline constexpr int PROFILE_KEYBOARD = 2;
inline const char *profile_name(int p) {
  static const char *const NAMES[PROFILES] = {"default of the stack", "no PIN", "with keyboard", "legacy"};
  return p >= 0 && p < PROFILES ? NAMES[p] : "?";
}

// The pairing, as the page shows it
enum class Pair : uint8_t { IDLE, SEARCH, WAIT, TRYING, PAIRED, PIN, REFUSED, TIMEOUT, NONE, FULL };
inline const char *pair_key(Pair p) {
  static const char *const KEYS[] = {"idle", "search", "wait", "trying", "paired", "pin", "refused", "timeout", "unheard", "full"};
  return KEYS[(int) p];
}

enum class JobType : uint8_t { STATUS, POSITION, RELEASE, CALIBRATE, PAIR };

struct Job {
  JobType type{JobType::STATUS};
  int slot{0};
  int value{0};
};

// ---------------------------------------------------------------- engine

class Engine {
 public:
  explicit Engine(Port &port) : port_(port) {}

  Valve valves[MAX_VALVES];
  std::vector<Found> found;
  Pair pairing{Pair::IDLE};
  uint64_t pair_address{0};  // the valve being paired, or the last one paired
  int pair_slot{-1};

  // ---------- requests ----------

  // At boot: a valve paired earlier
  void restore(int slot, uint64_t address, uint8_t address_type, const std::string &name, bool driven) {
    if (slot < 0 || slot >= MAX_VALVES || address == 0)
      return;
    Valve &v = this->valves[slot];
    v = Valve();
    v.used = true;
    v.address = address;
    v.address_type = address_type;
    v.name = name.empty() ? default_name(address) : name;
    v.driven = driven;
  }

  // Every second: the valves follow `position` (0..100) while `on`; off, they go back to their own thermostat.
  // A new opening goes at most once per `cycle_ms` (the PID cycle time: the motor costs battery);
  // closed and fully open go at once.
  void drive(bool on, int position, uint32_t cycle_ms = 0) {
    this->driving_ = on;
    this->wanted_ = on ? (position < 0 ? 0 : position > 100 ? 100 : position) : -1;
    this->cycle_ = cycle_ms;
  }

  void request_pairing(long pin = -1) {
    const int slot = this->free_slot_();
    if (slot < 0) {
      this->pairing = Pair::FULL;
      return;
    }
    this->pin_ = pin >= 0 && pin <= 999999 ? pin : -1;
    if (this->active_ && this->job_.type == JobType::PAIR) {
      this->profile_ = this->pin_ >= 0 ? PROFILE_KEYBOARD : this->profile_;
      return;
    }
    if (this->active_)
      this->abort_("stopped for a pairing");
    this->close_link_();  // a pairing starts with a new link
    this->queue_.clear();
    this->pairing = Pair::SEARCH;
    this->pair_slot = slot;
    this->pair_address = 0;
    this->bond_cleared_ = 0;
    this->attempts_ = this->refusals_ = 0;
    this->pin_asked_ = this->pin_sent_ = false;
    this->profile_ = this->tried_ = this->pin_ >= 0 ? PROFILE_KEYBOARD : 0;
    this->blind_at_ = this->pair_until_ = this->now_;
    this->port_.scan_active(true);  // the pairing mode is announced in the scan response
    this->queue_.push_back({JobType::PAIR, slot, 0});
  }

  // Given back to its own thermostat if it can be reached, then removed
  void forget(int slot) {
    if (!this->valid_(slot))
      return;
    Valve &v = this->valves[slot];
    if (this->active_ && this->job_.slot == slot && this->job_.type != JobType::PAIR)
      this->abort_("valve forgotten");
    this->drop_jobs_(slot);
    if (!v.driven) {
      this->remove_(slot);
      return;
    }
    v.forgetting = true;
    v.calibrate = false;
    v.failures = 0;
    v.retry_at = this->now_;
  }

  void calibrate(int slot) {
    if (!this->valid_(slot) || this->valves[slot].forgetting)
      return;
    this->valves[slot].calibrate = true;
    this->valves[slot].retry_at = this->now_;
  }

  bool rename(int slot, const std::string &name) {
    if (!this->valid_(slot))
      return false;
    std::string n;
    for (char c : name)
      if ((unsigned char) c >= 0x20 && c != '"' && c != '\\' && n.size() < VALVE_NAME_MAX)
        n += c;
    while (!n.empty() && n.back() == ' ')
      n.pop_back();
    while (!n.empty() && n.front() == ' ')
      n.erase(n.begin());
    if (n.empty())
      n = default_name(this->valves[slot].address);
    this->valves[slot].name = n;
    this->port_.save();
    return true;
  }

  static std::string default_name(uint64_t address) { return fmt("TRV %04X", (unsigned) (address & 0xFFFF)); }

  // ---------- state ----------

  int count() const {
    int n = 0;
    for (const auto &v : this->valves)
      n += v.used;
    return n;
  }
  bool driving() const { return this->driving_; }
  int wanted() const { return this->wanted_; }
  bool busy() const { return this->active_ || !this->queue_.empty(); }
  bool pairing_now() const { return this->active_ && this->job_.type == JobType::PAIR; }
  int working_slot() const { return this->active_ && this->job_.type != JobType::PAIR ? this->job_.slot : -1; }
  JobType working_type() const { return this->job_.type; }
  bool pin_wanted() const { return this->pairing == Pair::PIN; }

  // Bluetooth is needed: valves to drive, to give back, to calibrate or to forget, or a pairing
  bool radio_needed() const {
    if (this->driving_ && this->count() > 0)
      return true;
    if (this->busy() || this->link_ != Link::DOWN)
      return true;
    for (const auto &v : this->valves)
      if (v.used && (v.driven || v.forgetting || v.calibrate))
        return true;
    return false;
  }

  // What the valve is doing, for the page: ok, move, cal, wait, lost, self (regulated by its own thermostat), forget
  const char *state_key(int slot) const {
    const Valve &v = this->valves[slot];
    if (v.forgetting)
      return "forget";
    if (v.calibrate || (this->working_slot() == slot && this->job_.type == JobType::CALIBRATE))
      return "cal";  // asked, waiting for its turn or running
    if (v.failures > 0)
      return "lost";
    if (this->working_slot() == slot && this->job_.type == JobType::POSITION)
      return "move";
    if (!this->driving_)
      return v.driven ? "wait" : "self";
    if (v.contact == 0)
      return "wait";
    if (v.position >= 0 && v.enabled == 0 && !close_enough(this->wanted_, v.position))
      return "move";
    return "ok";
  }

  // ---------- events from the radio ----------

  void on_adv(uint64_t address, uint8_t address_type, int rssi, const Adv &a) {
    if (!a.trv)
      return;
    bool known = false;
    for (auto &f : this->found) {
      if (f.address == address) {
        f.rssi = rssi;
        f.address_type = address_type;
        if (this->now_ - f.seen > GAP)
          f.steady = this->now_;
        f.seen = this->now_;
        f.pairing = a.pairing;
        known = true;
      }
    }
    if (!known && this->found.size() < 12) {
      this->found.push_back({address, address_type, rssi, a.pairing, this->now_, this->now_});
      this->port_.log('D', fmt("Valve heard: %s, signal %d dBm%s", mac_text(address).c_str(), rssi,
                               a.pairing ? ", pairing mode" : ""));
    }
    for (auto &v : this->valves) {
      if (!v.used || v.address != address)
        continue;
      v.rssi = rssi;
      v.address_type = address_type;
      v.last_adv = this->now_ | 1;
      if (a.battery >= 0)
        v.battery = a.battery;
      if (!std::isnan(a.temperature))
        v.temperature = a.temperature;
    }
  }

  void link_up() {
    if (this->link_ != Link::OPENING) {
      this->port_.log('W', "Connection not expected, closing it");
      this->link_ = Link::CLOSING;
      this->deadline_ = this->now_ + CLOSE_TIMEOUT;
      this->port_.disconnect();
      return;
    }
    this->link_ = Link::UP;
    this->secured_ = false;
    this->secure_tries_ = 0;
    this->port_.log('D', fmt("Connected in %.1f s", (this->now_ - this->open_started_) / 1000.0f));
    // Firmware up to 1.4 asks for encryption by itself, later ones wait for us
    this->secure_at_ = this->now_ + SECURE_DELAY;
    this->secure_started_ = false;
  }

  // The valve or the radio closed the link: link_down() follows when it is really free
  void link_lost(const std::string &reason) {
    if (this->link_ != Link::UP)
      return;
    this->port_.log('D', "Connection lost: " + reason);
    this->link_ = Link::CLOSING;
    this->secured_ = false;
    this->rpc_ = Rpc::NONE;
    this->deadline_ = this->now_ + CLOSE_TIMEOUT;
    if (this->active_)
      this->link_problem_();
  }

  void link_down(const std::string &reason) {
    const Link was = this->link_;
    this->link_ = Link::DOWN;
    this->secured_ = false;
    this->rpc_ = Rpc::NONE;
    this->closed_at_ = this->now_;
    this->closed_once_ = true;
    if (was == Link::CLOSING)
      return;
    if (was == Link::UP)
      this->port_.log('D', "Connection lost: " + reason);
    else if (was == Link::OPENING)
      this->port_.log('D', "Connection failed: " + reason);
    if (this->active_)
      this->link_problem_();
  }

  // The valve asks for its PIN while pairing: the number, or -1
  long passkey() {
    if (!this->pairing_now())
      return -1;
    if (this->pin_ >= 0) {
      this->pin_sent_ = true;
      this->port_.log('I', "The valve asks for its PIN: sent");
      return this->pin_;
    }
    this->pin_asked_ = true;
    this->port_.log('I', "The valve asks for its PIN");
    return -1;
  }

  void secured(bool ok, const std::string &reason) {
    if (!ok && this->pairing_now()) {
      this->refusals_++;
      this->port_.log('I', std::string("Pairing refused (") + profile_name(this->tried_) + "): " + reason);
    }
    if (this->link_ != Link::UP)
      return;
    if (ok) {
      if (!this->secured_)
        this->port_.log('D', "Link encrypted");
      this->secured_ = true;
      return;
    }
    this->port_.log('W', "Encryption refused: " + reason);
    if (this->pairing_now()) {  // the next attempt asks for something else
      this->drop_link_();
      return;
    }
    // Now and then one attempt fails although the bond is good: try once more on the same link
    if (this->secure_tries_ < 2) {
      this->secure_started_ = false;
      this->secure_at_ = this->now_ + 1000;
      return;
    }
    if (this->active_)
      this->fail_reason_ = "encryption refused: pair the valve again";
    this->drop_link_();
  }

  void written(bool ok, int status) {
    if (this->rpc_ != Rpc::WRITE_LENGTH && this->rpc_ != Rpc::WRITE_DATA)
      return;
    if (!ok && this->busy_(status))
      return;
    if (!ok) {
      this->rpc_failed_(fmt("write refused, status %d", status));
      return;
    }
    if (this->rpc_ == Rpc::WRITE_LENGTH)
      this->tx_sent_ = 0;
    if (this->tx_sent_ < this->tx_.size()) {
      this->rpc_ = Rpc::WRITE_DATA;
      size_t n = this->port_.chunk();
      if (n > this->tx_.size() - this->tx_sent_)
        n = this->tx_.size() - this->tx_sent_;
      const size_t from = this->tx_sent_;
      this->tx_sent_ += n;
      if (!this->port_.write(Chr::DATA, (const uint8_t *) this->tx_.data() + from, n))
        this->rpc_failed_("write not started");
    } else {
      this->rpc_ = Rpc::WAIT;
      this->poll_at_ = this->now_ + POLL_EVERY;
      if (this->step_ == Step::CALIBRATE)  // never twice: the answer may come late or not at all
        this->sent_ = true;
    }
  }

  void received(bool ok, int status, const uint8_t *data, size_t len) {
    if (this->rpc_ == Rpc::READ_LENGTH) {
      uint32_t want = 0;
      if (ok && len >= 4)
        want = (uint32_t) data[0] << 24 | (uint32_t) data[1] << 16 | (uint32_t) data[2] << 8 | data[3];
      if (!ok) {
        this->rpc_failed_(fmt("read refused, status %d", status));
      } else if (want == 0) {  // no answer yet
        this->rpc_ = Rpc::WAIT;
        this->poll_at_ = this->now_ + POLL_EVERY;
      } else if (want > MAX_ANSWER) {
        this->rpc_failed_(fmt("answer of %u bytes", (unsigned) want));
      } else {
        this->rx_want_ = want;
        this->rx_.clear();
        this->rpc_ = Rpc::READ_DATA;
        if (!this->port_.read(Chr::DATA))
          this->rpc_failed_("read not started");
      }
    } else if (this->rpc_ == Rpc::READ_DATA) {
      if (!ok) {
        this->rpc_failed_(fmt("read refused, status %d", status));
        return;
      }
      this->rx_.append((const char *) data, len);
      if (this->rx_.size() < this->rx_want_ && len > 0) {  // the valve gives the next piece at every read
        if (!this->port_.read(Chr::DATA))
          this->rpc_failed_("read not started");
        return;
      }
      if (this->rx_.size() > this->rx_want_)
        this->rx_.resize(this->rx_want_);
      this->answer_();
    }
  }

  // ---------- time ----------

  void tick(uint32_t now) {
    this->now_ = now;
    for (size_t i = 0; i < this->found.size();) {  // not heard for 3 minutes
      if (now - this->found[i].seen > 180000)
        this->found.erase(this->found.begin() + i);
      else
        i++;
    }
    this->tick_link_();
    if (this->active_)
      this->tick_job_();
    else
      this->tick_idle_();
  }

  static constexpr uint32_t OPEN_TIMEOUT = 45000;
  static constexpr uint32_t CLOSE_TIMEOUT = 12000;
  static constexpr uint32_t SECURE_DELAY = 400;
  static constexpr uint32_t SECURE_TIMEOUT = 35000;  // Bluetooth itself gives up after 30 s
  static constexpr uint32_t RPC_TIMEOUT = 15000;
  static constexpr uint32_t POLL_EVERY = 200;
  // From a closed link to the next one: others have lost the pairing by connecting again too early
  static constexpr uint32_t PAUSE = 3000;
  static constexpr uint32_t LINGER = 3000;         // a following job finds the link still open
  static constexpr uint32_t PAIR_WINDOW = 120000;  // from Pair to giving up
  static constexpr uint32_t PAIR_MODE = 26000;     // how long a valve stays in pairing mode, at least
  static constexpr uint32_t GAP = 2500;            // normally it is heard every 8 s
  static constexpr uint32_t STEADY = 4000;         // heard all the time for so long: pairing mode
  static constexpr uint32_t BLIND_AFTER = 45000;   // no sign of the pairing mode: try anyway
  static constexpr uint32_t BLIND_EVERY = 15000;
  static constexpr uint32_t JOB_TIMEOUT = 240000;
  static constexpr uint32_t BUSY_WAIT = 3000;
  static constexpr uint32_t BUSY_RELINK = 10;
  static constexpr uint32_t MOVE_TIMEOUT = 60000;  // from the command to the position read back
  static constexpr uint32_t CALIBRATION_WAIT = 20000;
  static constexpr uint32_t MAX_ANSWER = 4096;
  static constexpr uint32_t BACKOFF = 60000;  // after a failed job: 1, 2, 4 ... 30 minutes
  static constexpr int LINK_TRIES = 3;
  static constexpr int MOVE_TRIES = 3;

 protected:
  enum class Link : uint8_t { DOWN, OPENING, UP, CLOSING };
  enum class Rpc : uint8_t { NONE, WRITE_LENGTH, WRITE_DATA, WAIT, READ_LENGTH, READ_DATA };
  enum class Step : uint8_t { INFO, CONFIG, STATUS, PAIRED, SET_CONTROL, SET_POSITION, CHECK, CALIBRATE, DONE };

  bool valid_(int slot) const { return slot >= 0 && slot < MAX_VALVES && this->valves[slot].used; }
  int free_slot_() const {
    for (int i = 0; i < MAX_VALVES; i++)
      if (!this->valves[i].used)
        return i;
    return -1;
  }
  bool paired_address_(uint64_t a) const {
    for (const auto &v : this->valves)
      if (v.used && v.address == a)
        return true;
    return false;
  }
  void drop_jobs_(int slot) {
    for (auto it = this->queue_.begin(); it != this->queue_.end();)
      it = (it->slot == slot && it->type != JobType::PAIR) ? this->queue_.erase(it) : it + 1;
  }
  void remove_(int slot) {
    Valve &v = this->valves[slot];
    if (v.address != 0)
      this->port_.forget_bond(v.address);
    this->port_.log('I', "Valve forgotten: " + v.name + " (" + mac_text(v.address) + ")");
    v = Valve();
    this->drop_jobs_(slot);
    this->port_.save();
  }

  // ---------- link ----------

  void open_link_() {
    this->link_ = Link::OPENING;
    this->open_started_ = this->now_;
    this->deadline_ = this->now_ + OPEN_TIMEOUT;
    if (!this->port_.connect(this->target_, this->target_type_))
      this->link_down("not started");
  }
  // Closed on purpose: no job is waiting for it
  void close_link_() {
    if (this->link_ == Link::DOWN || this->link_ == Link::CLOSING)
      return;
    this->link_ = Link::CLOSING;
    this->rpc_ = Rpc::NONE;
    this->deadline_ = this->now_ + CLOSE_TIMEOUT;
    this->port_.disconnect();
  }
  // Closed because something went wrong: the running job starts again on a new link
  void drop_link_() {
    this->close_link_();
    if (this->active_)
      this->link_problem_();
  }

  void tick_link_() {
    if (this->link_ == Link::OPENING && this->passed_(this->deadline_)) {
      this->port_.log('D', "Connection failed: no answer");
      this->drop_link_();
    } else if (this->link_ == Link::CLOSING && this->passed_(this->deadline_)) {
      this->port_.log('W', "No confirmation of the disconnection");
      this->link_ = Link::DOWN;
      this->closed_at_ = this->now_;
      this->closed_once_ = true;
    } else if (this->link_ == Link::UP && !this->secured_) {
      if (!this->secure_started_ && this->passed_(this->secure_at_)) {
        this->secure_started_ = true;
        this->secure_tries_++;
        this->deadline_ = this->now_ + SECURE_TIMEOUT;
        if (!this->port_.secure())
          this->secured(false, "not started");
      } else if (this->secure_started_ && this->passed_(this->deadline_)) {
        this->secure_tries_ = 2;
        this->secured(false, "no answer");
      }
    }
  }

  // ---------- jobs ----------

  void start_(const Job &j) {
    this->job_ = j;
    this->active_ = true;
    this->job_started_ = this->now_;
    this->link_tries_ = 0;
    this->move_tries_ = 0;
    this->busy_count_ = 0;
    this->sent_ = false;
    this->fail_reason_.clear();
    this->restart_at_ = this->now_;
    this->last_use_ = this->now_;
    // a link left open is for the same valve only
    if (this->link_ == Link::UP && j.type != JobType::PAIR && this->target_ != this->valves[j.slot].address)
      this->close_link_();
    this->begin_steps_();
  }

  void tick_idle_() {
    if (!this->queue_.empty()) {
      const Job j = this->queue_.front();
      this->queue_.pop_front();
      this->start_(j);
      return;
    }
    if (this->plan_())
      return;
    if (this->link_ == Link::UP && this->now_ - this->last_use_ > LINGER)
      this->close_link_();
  }

  // The next job, one valve after the other
  bool plan_() {
    for (int k = 0; k < MAX_VALVES; k++) {
      const int i = (this->next_slot_ + k) % MAX_VALVES;
      Valve &v = this->valves[i];
      if (!v.used)
        continue;
      if (v.forgetting && !v.driven) {
        this->remove_(i);
        continue;
      }
      if (!this->port_.ready() || !this->passed_(v.retry_at))
        continue;
      Job j{JobType::STATUS, i, 0};
      if (v.forgetting) {
        j.type = JobType::RELEASE;
      } else if (v.calibrate) {
        j.type = JobType::CALIBRATE;
      } else if (this->driving_) {
        const bool take = v.enabled != 0;  // its own thermostat is on: taken back at once
        const bool end = this->wanted_ == 0 || this->wanted_ == 100;
        const bool due = v.moved_at == 0 || this->now_ - v.moved_at >= this->cycle_;
        if (v.contact != 0 && (take || (!close_enough(this->wanted_, v.position) && (end || due)))) {
          j.type = JobType::POSITION;
          j.value = this->wanted_;
        } else if (v.contact != 0 && this->now_ - v.contact < RECHECK) {
          continue;
        }
      } else if (v.driven) {
        j.type = JobType::RELEASE;
      } else {
        continue;
      }
      this->next_slot_ = (i + 1) % MAX_VALVES;
      this->start_(j);
      return true;
    }
    return false;
  }

  void begin_steps_() {
    const Valve &v = this->valves[this->job_.slot];
    switch (this->job_.type) {
      case JobType::PAIR:
        this->step_ = Step::INFO;
        break;
      case JobType::STATUS:
        this->step_ = v.enabled < 0 ? Step::CONFIG : Step::STATUS;
        break;
      case JobType::RELEASE:
        this->step_ = Step::SET_CONTROL;
        break;
      case JobType::POSITION:
        // The valve takes a position only with its own thermostat off
        this->step_ = this->sent_ ? Step::CHECK : v.enabled == 0 ? Step::SET_POSITION : Step::SET_CONTROL;
        break;
      case JobType::CALIBRATE:
        this->step_ = this->sent_ ? Step::STATUS : Step::CALIBRATE;
        break;
    }
    this->step_at_ = this->now_;
  }

  std::string job_text_() const {
    const std::string who = this->job_.type == JobType::PAIR ? std::string() : this->valves[this->job_.slot].name + ": ";
    switch (this->job_.type) {
      case JobType::PAIR:
        return "pairing";
      case JobType::STATUS:
        return who + "status";
      case JobType::RELEASE:
        return who + "back to its own thermostat";
      case JobType::POSITION:
        return who + fmt("position %d %%", this->job_.value);
      case JobType::CALIBRATE:
        return who + "calibration";
    }
    return "";
  }

  void tick_job_() {
    const bool pair = this->job_.type == JobType::PAIR;
    if (this->now_ - this->job_started_ > (pair ? PAIR_WINDOW : JOB_TIMEOUT)) {
      this->finish_(false, pair ? "no valve in pairing mode" : "it took too long");
      this->close_link_();
      return;
    }
    if (this->job_.type == JobType::POSITION && this->rpc_ == Rpc::NONE) {
      if (!this->driving_) {  // the output was switched off meanwhile
        this->abort_("not needed any more");
        return;
      }
      // the PID moved on: the newest value replaces the running one
      if (this->wanted_ != this->job_.value && !close_enough(this->wanted_, this->job_.value)) {
        this->port_.log('D', fmt("Position %d %% replaced by %d %%", this->job_.value, this->wanted_));
        this->job_.value = this->wanted_;
        this->job_started_ = this->now_;
        this->move_tries_ = 0;
        this->sent_ = false;
        this->begin_steps_();
      }
    }
    if (this->link_ == Link::DOWN) {
      if (!this->passed_(this->restart_at_) || (this->closed_once_ && this->now_ - this->closed_at_ < PAUSE) ||
          !this->port_.ready())
        return;
      if (pair) {
        if (!this->choose_valve_())
          return;
      } else {
        this->target_ = this->valves[this->job_.slot].address;
        this->target_type_ = this->valves[this->job_.slot].address_type;
      }
      this->open_link_();
      return;
    }
    if (this->link_ != Link::UP || !this->secured_)
      return;
    if (this->rpc_ != Rpc::NONE) {
      if (this->passed_(this->rpc_deadline_)) {
        this->rpc_failed_("no answer");
      } else if (this->rpc_ == Rpc::WAIT && this->passed_(this->poll_at_)) {
        this->rpc_ = Rpc::READ_LENGTH;
        if (!this->port_.read(Chr::RX_CTL))
          this->rpc_failed_("read not started");
      }
      return;
    }
    if (this->passed_(this->step_at_))
      this->run_step_();
  }

  // Is it in pairing mode? It says so, or it is heard all the time instead of every 8 s
  bool ready_(const Found &f) const {
    if (this->now_ - f.seen > GAP)
      return false;
    return f.pairing || f.seen - f.steady >= STEADY || !this->passed_(this->pair_until_);
  }

  // Pairing: a valve outside its pairing mode refuses, so wait for one that enters it.
  // Without any sign of it, after a while the one with the best signal is tried anyway.
  bool choose_valve_() {
    const Found *best = nullptr;
    for (const auto &f : this->found) {
      if (this->paired_address_(f.address))
        continue;
      if (best == nullptr || this->ready_(f) > this->ready_(*best) ||
          (this->ready_(f) == this->ready_(*best) && f.rssi > best->rssi))
        best = &f;
    }
    if (best == nullptr) {
      this->pairing = Pair::SEARCH;
      return false;
    }
    const bool ready = this->ready_(*best);
    if (!ready) {
      this->pairing = this->attempts_ > 0 ? Pair::TRYING : Pair::WAIT;
      if (this->now_ - this->job_started_ < BLIND_AFTER || !this->passed_(this->blind_at_))
        return false;
      this->blind_at_ = this->now_ + BLIND_EVERY;
    } else if (this->passed_(this->pair_until_)) {
      this->pair_until_ = this->now_ + PAIR_MODE;
    }
    this->tried_ = this->profile_;
    this->attempts_++;
    this->port_.log('I', fmt("Pairing attempt with %s, ", mac_text(best->address).c_str()) +
                             (best->pairing ? "pairing mode announced"
                              : ready       ? "pairing mode, from its rhythm"
                                            : "pairing mode not seen") +
                             ", " + profile_name(this->profile_));
    this->port_.security(this->profile_);
    if (this->bond_cleared_ != best->address) {  // a key left from an earlier pairing would be refused
      this->bond_cleared_ = best->address;
      this->port_.forget_bond(best->address);
    }
    this->target_ = best->address;
    this->target_type_ = best->address_type;
    this->pair_address = best->address;
    this->pairing = Pair::TRYING;
    return true;
  }

  void run_step_() {
    switch (this->step_) {
      case Step::INFO:
        this->call_("Shelly.GetDeviceInfo", "");
        break;
      case Step::CONFIG:
        this->call_("Trv.GetConfig", "{\"id\":0}");
        break;
      case Step::STATUS:
      case Step::CHECK:
        this->call_("TRV.GetStatus", "{\"id\":0}");
        break;
      case Step::PAIRED:
        this->call_("TRV.PairingComplete", "{\"id\":0,\"success\":true}");
        break;
      case Step::SET_CONTROL:
        this->call_("Trv.SetConfig", std::string("{\"id\":0,\"config\":{\"enable\":") +
                                         (this->job_.type == JobType::RELEASE ? "true" : "false") + "}}");
        break;
      case Step::SET_POSITION:
        this->move_tries_++;
        this->sent_ = false;
        this->move_started_ = this->now_;
        this->call_("TRV.SetPosition", fmt("{\"id\":0,\"pos\":%d}", this->job_.value));
        break;
      case Step::CALIBRATE:
        this->call_("TRV.Calibrate", "{\"id\":0}");
        break;
      case Step::DONE:
        this->finish_(true, "");
        break;
    }
  }

  void next_(Step s, uint32_t wait = 0) {
    this->step_ = s;
    this->step_at_ = this->now_ + wait;
  }

  // Stopped from here: not a failure of the valve
  void abort_(const std::string &why) {
    this->port_.log('D', this->job_text_() + ": " + why);
    if (this->job_.type == JobType::PAIR) {
      this->port_.scan_active(false);
      this->clear_pair_slot_();
      this->pairing = Pair::IDLE;
    }
    this->active_ = false;
    this->rpc_ = Rpc::NONE;
    this->last_use_ = this->now_;
  }

  void clear_pair_slot_() {
    if (this->pair_slot >= 0 && !this->valves[this->pair_slot].used)
      this->valves[this->pair_slot] = Valve();
  }

  void finish_(bool ok, const std::string &why) {
    this->active_ = false;
    this->rpc_ = Rpc::NONE;
    this->last_use_ = this->now_;
    if (this->job_.type == JobType::PAIR) {
      this->port_.scan_active(false);
      if (ok) {
        this->port_.log('I', "Paired with " + mac_text(this->pair_address) + " (" + profile_name(this->tried_) + ")");
        return;
      }
      this->clear_pair_slot_();
      if (this->pin_asked_ && this->pin_ < 0)
        this->pairing = Pair::PIN;
      else if (this->refusals_ > 0)
        this->pairing = Pair::REFUSED;
      else
        this->pairing = this->found_unpaired_() ? Pair::TIMEOUT : Pair::NONE;
      this->port_.log('I', std::string("Pairing failed: ") + pair_key(this->pairing) + (why.empty() ? "" : ", " + why));
      return;
    }
    Valve &v = this->valves[this->job_.slot];
    if (!v.used)
      return;
    if (this->job_.type == JobType::CALIBRATE)
      v.calibrate = false;
    if (ok) {
      v.contact = this->now_ | 1;
      v.failures = 0;
      v.problem.clear();
      if (this->job_.type == JobType::POSITION) {
        v.moved_at = this->now_ | 1;
        this->port_.log('I', fmt("%s: position %d %% (attempt %d)", v.name.c_str(), this->job_.value, this->move_tries_));
      }
      if (this->job_.type == JobType::RELEASE) {
        v.driven = false;
        this->port_.save();
        if (v.forgetting)
          this->remove_(this->job_.slot);
      }
      return;
    }
    v.failures++;
    uint32_t wait = BACKOFF << std::min(v.failures - 1, 5);
    if (wait > RECHECK)
      wait = RECHECK;
    v.retry_at = this->now_ + wait;
    v.problem = why;
    this->port_.log('W', this->job_text_() + " failed: " + why + fmt(" (again in %u min)", (unsigned) (wait / 60000)));
    if (this->job_.type == JobType::RELEASE && v.forgetting && v.failures >= 2)
      this->remove_(this->job_.slot);  // out of reach: forgotten all the same
  }

  bool found_unpaired_() const {
    for (const auto &f : this->found)
      if (!this->paired_address_(f.address))
        return true;
    return false;
  }

  // The link failed under a running job: start the job again on a new one
  void link_problem_() {
    this->link_tries_++;
    if (this->job_.type == JobType::PAIR) {
      if (this->pin_asked_ && this->pin_ < 0) {  // nothing else to try without its PIN
        this->finish_(false, "");
        return;
      }
      if (this->pin_sent_) {  // the PIN was given and refused
        this->finish_(false, "PIN refused");
        return;
      }
      if (this->secure_started_ && this->pin_ < 0)
        this->profile_ = (this->profile_ + 1) % PROFILES;
      this->secure_started_ = false;
      this->restart_at_ = this->now_ + 500;  // the pairing mode does not last long
      this->begin_steps_();
      return;
    }
    if (this->link_tries_ >= (this->job_.type == JobType::CALIBRATE ? 2 * LINK_TRIES : LINK_TRIES)) {
      this->finish_(false, this->fail_reason_.empty() ? std::string("no connection") : this->fail_reason_);
      return;
    }
    this->restart_at_ = this->now_ + (this->link_tries_ == 1 ? 1500 : 4000);
    this->begin_steps_();
  }

  // ---------- RPC over GATT: length, request, then the length of the answer is polled ----------

  void call_(const char *method, const std::string &params) {
    this->method_ = method;
    this->rpc_id_++;
    this->tx_ = fmt("{\"id\":%u,\"src\":\"copernitherm\",\"method\":\"%s\"", (unsigned) this->rpc_id_, method) +
                (params.empty() ? std::string() : ",\"params\":" + params) + "}";
    const uint32_t n = this->tx_.size();
    const uint8_t len[4] = {(uint8_t) (n >> 24), (uint8_t) (n >> 16), (uint8_t) (n >> 8), (uint8_t) n};
    this->rpc_ = Rpc::WRITE_LENGTH;
    this->rpc_deadline_ = this->now_ + RPC_TIMEOUT;
    this->port_.log('D', "> " + this->method_ + " " + params);
    if (!this->port_.write(Chr::TX_CTL, len, 4))
      this->rpc_failed_("write not started");
  }

  // While it calibrates, the valve refuses with the generic error 0x85: wait, on the same link.
  // Without an end, the link is opened again: the error is also the one of a link that is gone.
  bool busy_(int status) {
    if (status != 0x85 || this->job_.type == JobType::PAIR || ++this->busy_count_ % BUSY_RELINK == 0)
      return false;
    if (this->busy_count_ == 1)
      this->port_.log('D', this->method_ + ": the valve is busy, waiting");
    this->rpc_ = Rpc::NONE;
    this->last_use_ = this->now_;
    this->next_(this->step_ == Step::CALIBRATE && this->sent_ ? Step::STATUS : this->step_, BUSY_WAIT);
    return true;
  }

  void rpc_failed_(const std::string &why) {
    this->rpc_ = Rpc::NONE;
    this->port_.log('D', this->method_ + ": " + why);
    this->fail_reason_ = this->method_ + ": " + why;
    this->drop_link_();
  }

  void answer_() {
    this->rpc_ = Rpc::NONE;
    this->last_use_ = this->now_;
    this->port_.log('D', "< " + this->rx_.substr(0, 300));
    JVal doc;
    if (!parse_json(this->rx_, doc) || doc.type != JVal::OBJ) {
      this->rpc_failed_("answer not understood");
      return;
    }
    this->rx_.clear();
    this->rx_.shrink_to_fit();
    const JVal *id = doc.get("id");
    if (id == nullptr || id->integer(-1) != (int) this->rpc_id_) {  // left over from an earlier call: ask for ours
      this->port_.log('W', "Answer to another call");
      this->rpc_ = Rpc::WAIT;
      this->poll_at_ = this->now_ + POLL_EVERY;
      return;
    }
    const JVal *err = doc.get("error");
    if (err != nullptr && !err->null()) {
      const JVal *msg = err->get("message");
      const JVal *code = err->get("code");
      this->refused_(fmt("%d ", code ? code->integer(0) : 0) + (msg ? msg->text("") : std::string()));
      return;
    }
    static const JVal NOTHING;
    const JVal *res = doc.get("result");
    this->accepted_(res ? *res : NOTHING);
  }

  // The valve answered with an error
  void refused_(const std::string &error) {
    this->port_.log('D', this->method_ + " refused: " + error);
    this->fail_reason_ = this->method_ + " refused: " + error;
    if (this->step_ == Step::PAIRED) {  // only a message on the display: the bond is there
      this->complete_pairing_();
      return;
    }
    if (this->job_.type == JobType::POSITION && this->move_tries_ < MOVE_TRIES) {
      this->valves[this->job_.slot].enabled = -1;  // maybe its thermostat was switched on again from an app
      if (this->step_ == Step::SET_CONTROL)
        this->move_tries_++;
      this->next_(Step::SET_CONTROL, 1000);
      return;
    }
    this->finish_(false, this->fail_reason_);
  }

  void accepted_(const JVal &r) {
    Valve &v = this->valves[this->job_.slot];
    switch (this->step_) {
      case Step::INFO:
        this->info_(r);
        this->next_(Step::CONFIG);
        break;
      case Step::CONFIG: {
        const JVal *e = r.get("enable");
        if (e != nullptr && e->type == JVal::BOOL)
          v.enabled = e->b ? 1 : 0;
        if (this->job_.type == JobType::RELEASE) {
          if (v.enabled == 1)
            this->next_(Step::DONE);
          else
            this->finish_(false, "the valve did not change");
        } else {
          this->next_(Step::STATUS);
        }
        break;
      }
      case Step::STATUS:
        this->status_(r);
        if (this->job_.type == JobType::CALIBRATE) {
          const bool good = v.errors.find("not_calibrated") == std::string::npos;
          this->port_.log('I', v.name + fmt(": calibration %s after %u s", good ? "finished" : "not finished",
                                            (unsigned) ((this->now_ - this->job_started_) / 1000)));
          this->finish_(good, "not calibrated");
          break;
        }
        this->next_(this->job_.type == JobType::PAIR ? Step::PAIRED : Step::DONE);
        break;
      case Step::PAIRED:
        this->complete_pairing_();
        break;
      case Step::SET_CONTROL:
        if (this->job_.type == JobType::RELEASE) {
          v.enabled = -1;
          this->next_(Step::CONFIG, 300);
        } else {
          v.enabled = 0;
          if (!v.driven) {
            v.driven = true;
            this->port_.save();
          }
          this->next_(Step::SET_POSITION, 300);
        }
        break;
      case Step::SET_POSITION:
        this->sent_ = true;
        this->next_(Step::CHECK, 1000);
        break;
      case Step::CHECK:
        this->status_(r);
        this->check_position_();
        break;
      case Step::CALIBRATE:  // nothing else is answered meanwhile
        this->next_(Step::STATUS, CALIBRATION_WAIT);
        break;
      case Step::DONE:
        break;
    }
  }

  // The answer "ok" to a command only says that it arrived: the position read back decides
  void check_position_() {
    const Valve &v = this->valves[this->job_.slot];
    if (close_enough(this->job_.value, v.position)) {
      this->finish_(true, "");
      return;
    }
    if (this->now_ - this->move_started_ < MOVE_TIMEOUT) {  // still moving
      this->next_(Step::CHECK, 2000);
      return;
    }
    const std::string why = fmt("position %d %% not reached, the valve is at %d %%", this->job_.value, v.position);
    if (this->move_tries_ < MOVE_TRIES) {
      this->port_.log('I', v.name + ": " + why + ", sent again");
      this->valves[this->job_.slot].enabled = -1;
      this->next_(Step::SET_CONTROL);
    } else {
      this->finish_(false, why + (v.errors.empty() ? "" : " (" + v.errors + ")"));
    }
  }

  void complete_pairing_() {
    Valve &v = this->valves[this->job_.slot];
    v.used = true;
    v.driven = false;
    v.contact = this->now_ | 1;
    if (v.name.empty())
      v.name = default_name(v.address);
    for (const auto &f : this->found) {
      if (f.address == v.address) {
        v.rssi = f.rssi;
        v.last_adv = f.seen | 1;
      }
    }
    this->pairing = Pair::PAIRED;
    this->port_.save();
    this->finish_(true, "");
  }

  void info_(const JVal &r) {
    Valve &v = this->valves[this->job_.slot];
    if (this->job_.type == JobType::PAIR) {  // the slot gets the valve being paired
      v = Valve();
      v.address = this->target_;
      v.address_type = this->target_type_;
    }
    const JVal *model = r.get("model");
    const JVal *ver = r.get("ver");
    v.model = model ? model->text("?") : "?";
    v.firmware = ver ? ver->text("?") : "?";
  }

  void status_(const JVal &r) {
    Valve &v = this->valves[this->job_.slot];
    const JVal *x = r.get("pos");
    if (x != nullptr && x->type == JVal::NUM)
      v.position = x->integer(-1);
    x = r.get("current_C");
    if (x != nullptr && x->type == JVal::NUM)
      v.temperature = (float) x->n;
    std::string errors;
    x = r.get("errors");
    if (x != nullptr && x->type == JVal::ARR) {
      for (const auto &e : x->items) {
        if (!errors.empty())
          errors += ", ";
        errors += e.second.text("?");
      }
    }
    if (errors != v.errors && v.used)
      this->port_.log('I', v.name + ": errors " + (errors.empty() ? std::string("none") : errors));
    v.errors = errors;
  }

  bool passed_(uint32_t t) const { return (int32_t) (this->now_ - t) >= 0; }

  Port &port_;
  uint32_t now_{0};
  bool driving_{false};
  int wanted_{-1};
  uint32_t cycle_{0};
  int next_slot_{0};

  Link link_{Link::DOWN};
  uint64_t target_{0};
  uint8_t target_type_{0};
  int profile_{0}, tried_{0};             // for the next attempt, of the last one
  uint32_t blind_at_{0}, pair_until_{0};  // end of the pairing mode seen
  uint64_t bond_cleared_{0};
  int attempts_{0}, refusals_{0};
  long pin_{-1};
  bool pin_asked_{false}, pin_sent_{false};
  uint32_t open_started_{0}, deadline_{0}, closed_at_{0}, last_use_{0};
  bool closed_once_{false};
  bool secured_{false}, secure_started_{false};
  uint32_t secure_at_{0};
  int secure_tries_{0};

  std::deque<Job> queue_;
  Job job_;
  bool active_{false};
  Step step_{Step::DONE};
  uint32_t step_at_{0}, job_started_{0}, restart_at_{0}, move_started_{0};
  int link_tries_{0}, move_tries_{0};
  uint32_t busy_count_{0};
  bool sent_{false};  // the valve has the command: after a new link only look at the result
  std::string fail_reason_;

  Rpc rpc_{Rpc::NONE};
  uint32_t rpc_id_{0}, rpc_deadline_{0}, poll_at_{0};
  std::string method_, tx_, rx_;
  size_t tx_sent_{0};
  uint32_t rx_want_{0};
};

}  // namespace blutrv
