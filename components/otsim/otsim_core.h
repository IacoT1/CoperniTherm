#pragma once
// OpenTherm boiler simulator: the slave side of the protocol and a small
// thermal model of a modulating boiler. Pure C++ (no ESPHome / ESP-IDF), so the
// host tests run exactly this code (tests/otsim_test.cpp).
//
// Physical layer seen at the logic level: 1000 bit/s Manchester, 34 bits per
// frame (start bit 1, 32 data bits MSB first, stop bit 1). Every bit has a
// transition in the middle: active -> idle = 1, idle -> active = 0. "Active"
// is the OpenTherm high level; the line rests idle between frames.
// Data: bit 31 even parity, bits 30-28 message type, 27-24 spare, 23-16 data
// id, 15-0 value (f8.8 = signed 8.8 fixed point for temperatures).

#include <cmath>
#include <cstdint>
#include <cstdio>

#ifndef OTCORE_IRAM
#define OTCORE_IRAM  // IRAM_ATTR on the ESP32: the receiver runs in the GPIO interrupt
#endif

namespace otcore {

// ---- frames ----------------------------------------------------------------
enum MsgType : uint8_t {
  READ_DATA = 0, WRITE_DATA = 1, INVALID_DATA = 2,                         // master to slave
  READ_ACK = 4, WRITE_ACK = 5, DATA_INVALID = 6, UNKNOWN_DATAID = 7,       // slave to master
};

OTCORE_IRAM inline bool even_parity(uint32_t v) {
  v ^= v >> 16; v ^= v >> 8; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1;
  return (v & 1) == 0;
}
inline uint32_t make_frame(uint8_t type, uint8_t id, uint16_t value) {
  uint32_t f = (uint32_t(type & 7) << 28) | (uint32_t(id) << 16) | value;
  if (!even_parity(f)) f |= 0x80000000u;
  return f;
}
inline uint8_t frame_type(uint32_t f) { return (f >> 28) & 7; }
inline uint8_t frame_id(uint32_t f) { return (f >> 16) & 0xFF; }
inline uint16_t frame_value(uint32_t f) { return f & 0xFFFF; }
inline float f88(uint16_t v) { return int16_t(v) / 256.0f; }
inline uint16_t to_f88(float t) {
  if (t > 127.0f) t = 127.0f;
  if (t < -128.0f) t = -128.0f;
  return uint16_t(int16_t(std::lround(t * 256.0f)));
}

inline const char *type_name(uint8_t t) {
  static const char *const N[8] = {"Read-Data", "Write-Data", "Invalid-Data", "-", "Read-Ack", "Write-Ack", "Data-Invalid", "Unknown-DataId"};
  return N[t & 7];
}
inline const char *id_name(uint8_t id) {
  switch (id) {
    case 0: return "Status";
    case 1: return "CH setpoint";
    case 2: return "Master config";
    case 3: return "Slave config";
    case 5: return "Fault flags";
    case 14: return "Max modulation";
    case 17: return "Modulation";
    case 18: return "CH pressure";
    case 25: return "Flow temperature";
    case 26: return "DHW temperature";
    case 28: return "Return temperature";
    case 48: return "DHW setpoint bounds";
    case 49: return "CH setpoint bounds";
    case 56: return "DHW setpoint";
    case 57: return "Max CH setpoint";
    case 124: return "Master OT version";
    case 125: return "Slave OT version";
    case 126: return "Master product version";
    case 127: return "Slave product version";
    default: return "?";
  }
}

// "Read-Data 25 Flow temperature 0x0000" style text, for the logs and the web page
inline void describe(uint32_t f, char *buf, size_t n) {
  std::snprintf(buf, n, "%s %u %s 0x%04X", type_name(frame_type(f)), (unsigned) frame_id(f), id_name(frame_id(f)),
                (unsigned) frame_value(f));
}

// ---- receiver ----------------------------------------------------------------
// Feed every edge of the protocol-level signal (true = active) with its time in
// microseconds; edge() returns true when a complete frame with a valid stop bit
// and parity has been received (then frame() holds it).
class ManchesterRx {
 public:
  static constexpr uint32_t TOL = 240;  // 500 / 1000 us intervals; the margin covers interrupt latency

  OTCORE_IRAM bool edge(bool level, uint32_t t) {
    switch (state_) {
      case IDLE:
        if (level) begin_(t);
        return false;
      case START: {
        const uint32_t dt = t - start_;
        if (!level && dt >= 500 - TOL && dt <= 500 + TOL) {  // middle of the start bit
          last_mid_ = t;
          count_ = 1;
          data_ = 0;
          state_ = BITS;
        } else {
          restart_(level, t);
        }
        return false;
      }
      case BITS: {
        const uint32_t dt = t - last_mid_;
        if (dt >= 500 - TOL && dt <= 500 + TOL)  // edge between two equal bits
          return false;
        if (dt < 1000 - TOL || dt > 1000 + TOL) {
          restart_(level, t);
          return false;
        }
        last_mid_ = t;
        const uint32_t bit = level ? 0 : 1;  // active -> idle in the middle = 1
        if (++count_ <= 33) {                // count 2..33: the 32 data bits
          data_ = (data_ << 1) | bit;
          return false;
        }
        state_ = IDLE;  // count 34: stop bit
        if (bit == 1 && even_parity(data_)) {
          frame_ = data_;
          frames_++;
          return true;
        }
        errors_++;
        return false;
      }
    }
    return false;
  }
  uint32_t frame() const { return frame_; }
  uint32_t frames() const { return frames_; }
  uint32_t errors() const { return errors_; }
  void reset_stats() { frames_ = errors_ = 0; }

 private:
  enum State : uint8_t { IDLE, START, BITS };
  OTCORE_IRAM void begin_(uint32_t t) {
    start_ = t;
    state_ = START;
  }
  // an edge that does not fit: count the broken frame, and treat a rising edge
  // as the possible start of a new one
  OTCORE_IRAM void restart_(bool level, uint32_t t) {
    if (state_ == BITS) errors_++;
    state_ = IDLE;
    if (level) begin_(t);
  }
  volatile State state_ = IDLE;
  uint32_t start_ = 0, last_mid_ = 0, data_ = 0, frame_ = 0;
  uint32_t frames_ = 0, errors_ = 0;
  uint8_t count_ = 0;
};

// ---- transmitter -----------------------------------------------------------
// The 68 half-bit levels (500 us each) of a frame, start bit first. The line
// goes back to idle (false) after the last one.
inline void encode(uint32_t frame, bool out[68]) {
  int k = 0;
  auto put = [&](bool bit) {
    out[k++] = bit;   // first half: active for a 1
    out[k++] = !bit;  // second half
  };
  put(true);
  for (int i = 31; i >= 0; i--) put((frame >> i) & 1);
  put(true);
}

// ---- boiler ------------------------------------------------------------------
struct Options {
  bool fault = false;        // lock-out: fault flag set, burner off
  bool no_response = false;  // the boiler stops answering
  bool minimal = false;      // only the mandatory messages: Unknown-DataId for the optional readings
  bool dhw_draw = false;     // a hot water tap is open
  float room = 20.0f;        // temperature of the water when the system is cold
};

// Thermal model, deliberately simple but with the behaviour that matters to a
// thermostat: the flow temperature follows the requested setpoint with a lag,
// the burner modulates between 10 % and 100 %, and below the lowest output
// (setpoint under about 41 degC) it cycles on and off like a real boiler.
class Boiler {
 public:
  Options opt;
  static constexpr float MIN_MOD = 10.0f;   // lowest modulation of the burner (%)
  static constexpr float TAU_ON = 90.0f;    // s, heating the water with the burner on
  static constexpr float TAU_OFF = 900.0f;  // s, the system cooling down
  static constexpr uint32_t ANTI_CYCLE_MS = 60000;  // burner pause after a stop on temperature
  static constexpr uint32_t LINK_TIMEOUT_MS = 10000;  // no message: the boiler stops heating

  // Answer one request; false = no reply (Options::no_response).
  bool respond(uint32_t req, uint32_t &resp, uint32_t now_ms) {
    requests_++;
    last_rx_ms_ = now_ms;
    link_ = true;
    const uint8_t type = frame_type(req), id = frame_id(req);
    const uint16_t v = frame_value(req);
    if (opt.no_response) return false;
    answered_++;
    if (type == INVALID_DATA) {
      resp = make_frame(DATA_INVALID, id, v);
      return true;
    }
    const bool rd = type == READ_DATA, wr = type == WRITE_DATA;
    if (!rd && !wr) {  // a slave type from the master: not a valid request
      resp = make_frame(DATA_INVALID, id, v);
      return true;
    }
    auto ack = [&](uint16_t val) { resp = make_frame(rd ? READ_ACK : WRITE_ACK, id, val); };
    auto unknown = [&]() {
      unknown_++;
      resp = make_frame(UNKNOWN_DATAID, id, v);
    };
    auto invalid = [&]() { resp = make_frame(DATA_INVALID, id, v); };
    switch (id) {
      case 0: {  // status: master flags in, slave flags out
        if (!rd) return invalid(), true;
        const uint8_t m = v >> 8;
        ch_enable_ = m & 0x01;
        dhw_enable_ = m & 0x02;
        status_seen_ = true;
        uint8_t s = 0;
        if (opt.fault) s |= 0x01;
        if (ch_active()) s |= 0x02;
        if (dhw_active()) s |= 0x04;
        if (flame_) s |= 0x08;
        ack(uint16_t(m) << 8 | s);
        break;
      }
      case 1:  // CH water temperature setpoint
        if (wr) {
          const float t = f88(v);
          if (t < 0.0f || t > 100.0f) return invalid(), true;
          t_set_ = t;
          setpoint_seen_ = true;
          ack(v);
        } else {
          ack(to_f88(t_set_));
        }
        break;
      case 2:  // master configuration
      case 124:  // master OpenTherm version
      case 126:  // master product version
        if (!wr) return invalid(), true;
        ack(v);
        break;
      case 3:  // slave configuration: DHW present, modulating, no cooling, no CH2; member id 0
        if (!rd) return invalid(), true;
        ack(0x0100);
        break;
      case 5:  // application-specific fault flags + OEM fault code
        if (!rd) return invalid(), true;
        ack(opt.fault ? 0x0A01 : 0x0000);  // lock-out reset needed + gas/flame fault, OEM code 1
        break;
      case 14:  // maximum relative modulation
        if (wr) {
          const float m = f88(v);
          if (m < 0.0f || m > 100.0f) return invalid(), true;
          max_mod_ = m;
          ack(v);
        } else {
          ack(to_f88(max_mod_));
        }
        break;
      case 17:  // relative modulation level
        if (!rd) return invalid(), true;
        if (opt.minimal) return unknown(), true;
        ack(to_f88(modulation()));
        break;
      case 18:  // CH water pressure
        if (!rd) return invalid(), true;
        if (opt.minimal) return unknown(), true;
        ack(to_f88(1.5f));
        break;
      case 25:  // boiler flow water temperature
        if (!rd) return invalid(), true;
        ack(to_f88(flow_));
        break;
      case 26:  // DHW temperature
        if (!rd) return invalid(), true;
        if (opt.minimal) return unknown(), true;
        ack(to_f88(dhw_));
        break;
      case 28:  // return water temperature
        if (!rd) return invalid(), true;
        if (opt.minimal) return unknown(), true;
        ack(to_f88(ret()));
        break;
      case 48:  // DHW setpoint bounds: 60 / 35
        if (!rd) return invalid(), true;
        ack(60 << 8 | 35);
        break;
      case 49:  // max CH setpoint bounds: 80 / 20
        if (!rd) return invalid(), true;
        ack(80 << 8 | 20);
        break;
      case 56:  // DHW setpoint
        if (wr) {
          const float t = f88(v);
          if (t < 35.0f || t > 60.0f) return invalid(), true;
          dhw_set_ = t;
          ack(v);
        } else {
          ack(to_f88(dhw_set_));
        }
        break;
      case 57:  // max CH water setpoint
        if (wr) {
          const float t = f88(v);
          if (t < 20.0f || t > 80.0f) return invalid(), true;
          ch_max_ = t;
          ack(v);
        } else {
          ack(to_f88(ch_max_));
        }
        break;
      case 125:  // slave OpenTherm version 2.2
        if (!rd) return invalid(), true;
        ack(to_f88(2.2f));
        break;
      case 127:  // slave product type / version
        if (!rd) return invalid(), true;
        ack(0x0101);
        break;
      default:
        unknown();
    }
    return true;
  }

  // Advance the model by dt seconds; now_ms is the same clock as respond().
  void step(float dt, uint32_t now_ms) {
    if (link_ && now_ms - last_rx_ms_ > LINK_TIMEOUT_MS) link_ = false;
    const float room = opt.room;
    dhw_on_ = opt.dhw_draw && dhw_enable_ && link_ && !opt.fault;
    const bool demand = ch_demand_();
    float mod = 0.0f;
    if (dhw_on_) {
      flame_ = true;
      mod = max_mod_;
      dhw_ += (dhw_set_ + 5.0f - dhw_) * dt / 30.0f;
      flow_ += (room - flow_) * dt / TAU_OFF;  // diverter valve on hot water: the heating water cools
    } else {
      dhw_ += (room + 20.0f - dhw_) * dt / 600.0f;
      if (!demand) {
        flame_ = false;
      } else if (flame_ && flow_ > t_set_ + 5.0f) {
        flame_ = false;  // lowest output still too much: stop and wait
        pause_until_ = now_ms + ANTI_CYCLE_MS;
      } else if (!flame_ && flow_ < t_set_ - 3.0f && int32_t(now_ms - pause_until_) >= 0) {
        flame_ = true;
      }
      if (flame_) {
        // proportional action on the temperature the water would reach
        const float target = t_set_ + 2.0f * (t_set_ - flow_);
        mod = (target - room - 15.0f) / 0.6f;
        const float top = max_mod_ < MIN_MOD ? MIN_MOD : max_mod_;
        if (mod < MIN_MOD) mod = MIN_MOD;
        if (mod > top) mod = top;
        flow_ += (room + 15.0f + 0.6f * mod - flow_) * dt / TAU_ON;
      } else {
        flow_ += (room - flow_) * dt / TAU_OFF;
      }
    }
    mod_ = flame_ ? mod : 0.0f;
    if (flame_ && !was_flame_) starts_++;
    was_flame_ = flame_;
  }

  // master requests
  bool ch_enable() const { return ch_enable_; }
  bool dhw_enable() const { return dhw_enable_; }
  float t_set() const { return t_set_; }
  bool link() const { return link_; }
  bool status_seen() const { return status_seen_; }
  bool setpoint_seen() const { return setpoint_seen_; }
  // boiler state
  float flow() const { return flow_; }
  float ret() const {
    const bool heating = flame_ && !dhw_on_;
    return opt.room + (flow_ - opt.room) * (heating ? 0.8f : 0.95f);
  }
  float dhw() const { return dhw_; }
  float modulation() const { return mod_; }
  bool flame() const { return flame_; }
  bool ch_active() const { return ch_demand_() && !dhw_on_; }
  bool dhw_active() const { return dhw_on_; }
  // statistics
  uint32_t requests() const { return requests_; }
  uint32_t answered() const { return answered_; }
  uint32_t unknown_ids() const { return unknown_; }
  uint32_t burner_starts() const { return starts_; }
  void reset_stats() { requests_ = answered_ = unknown_ = starts_ = 0; }

 private:
  bool ch_demand_() const { return ch_enable_ && t_set_ >= 5.0f && link_ && !opt.fault; }
  bool ch_enable_ = false, dhw_enable_ = false, link_ = false, status_seen_ = false, setpoint_seen_ = false;
  bool flame_ = false, was_flame_ = false, dhw_on_ = false;
  float t_set_ = 0.0f, max_mod_ = 100.0f, dhw_set_ = 50.0f, ch_max_ = 80.0f;
  float flow_ = 20.0f, dhw_ = 40.0f, mod_ = 0.0f;
  uint32_t last_rx_ms_ = 0, pause_until_ = 0;
  uint32_t requests_ = 0, answered_ = 0, unknown_ = 0, starts_ = 0;
};

}  // namespace otcore
