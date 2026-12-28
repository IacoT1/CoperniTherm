#pragma once
// Zone control: one thermostat per room, one boiler.
//
// Every room thermostat opens its own zone valve and, with "Heat request to
// boiler" on, sends this message on <prefix>/<name>/zone, at every change of the
// request and anyway every 30 s:
//   {"name":"Living room","demand":"ON","output":42.0,"mode":"heat","temperature":20.4,"setpoint":21.0}
// The thermostat wired to the boiler ("Zone control" on) switches it on while
// at least one zone asks for heat.  It hears all the names under its own prefix:
// same prefix = same heating system, so two boilers can share a broker.
//
// The messages are never retained: a thermostat that dies while it asks for
// heat must not leave an old "ON" in the broker.  A zone that stays silent for
// 2 minutes does not count any more, so without network the boiler goes off.
#include "tstat_core.h"
#include "tstat_mqtt.h"

namespace tstat {

static const char *const ZONE_TAG = "tstat.zones";

inline std::string zone_topic(const std::string &base) { return base + ZONE_LEAF; }
// Name in the topic: "home/floor1/bath/zone" -> "bath"; empty if it is another topic
inline std::string zone_device(const std::string &topic) {
  const size_t l = strlen(ZONE_LEAF);
  if (topic.size() <= l || topic.compare(topic.size() - l, l, ZONE_LEAF) != 0) return "";
  const std::string p = topic.substr(0, topic.size() - l);
  const size_t s = p.rfind('/');
  return s == std::string::npos ? p : p.substr(s + 1);
}
// Name of a zone as shown: no control characters, no separators of Zones::list(),
// at most 32 bytes without cutting a UTF-8 character.
inline std::string zone_name(const std::string &name, const std::string &fallback) {
  std::string o;
  for (const char c : trim(name))
    if ((unsigned char) c >= 0x20 && (unsigned char) c != 0x7F && c != '|' && c != ';') o += c;
  if (o.size() > 32) {
    size_t n = 32;
    while (n > 0 && ((unsigned char) o[n] & 0xC0) == 0x80) n--;
    o.resize(n);
  }
  o = trim(o);
  return o.empty() ? fallback : o;
}

inline std::string zone_message(const std::string &name, bool demand, float output, bool cool, float temperature, float setpoint) {
  return JsonOut()
      .str("name", name)
      .str("demand", demand ? "ON" : "OFF")
      .num("output", 100.0f * clampv(output, 0.0f, 1.0f), 1)
      .str("mode", cool ? "cool" : "heat")
      .num("temperature", temperature, 2)
      .num("setpoint", setpoint, 1)
      .done();
}

// ---------------------------------------------------- side of the rooms ----
// When the message of this thermostat has to be sent.
class ZoneLink {
 public:
  static constexpr uint32_t PERIOD_MS = 30000;
  enum Action : uint8_t { NONE = 0, SEND, LEAVE };  // LEAVE = empty message: the boiler forgets this zone at once

  void refresh() { refresh_ = true; }  // setpoint, mode, name... changed: send at the next step
  Action step(uint32_t now, bool enabled, bool connected, bool demand) {
    if (!connected) {
      up_ = false;
      return NONE;
    }
    if (!enabled) {
      const bool leave = joined_;
      joined_ = up_ = false;
      return leave ? LEAVE : NONE;
    }
    const bool send = !up_ || refresh_ || demand != demand_ || elapsed_ms(now, last_) >= PERIOD_MS;
    up_ = joined_ = true;
    refresh_ = false;
    demand_ = demand;
    if (send) last_ = now;
    return send ? SEND : NONE;
  }
  // The message goes out on `topic`. If the last one went elsewhere (the prefix
  // has changed) returns that topic, where this zone has to say goodbye.
  std::string moved(const std::string &topic) {
    std::string old;
    if (topic != topic_) old.swap(topic_);
    topic_ = topic;
    return old;
  }

 protected:
  std::string topic_;
  bool up_ = false, joined_ = false, refresh_ = false, demand_ = false;
  uint32_t last_ = 0;
};
inline ZoneLink &zone_link() {
  static ZoneLink z;
  return z;
}

// --------------------------------------------------- side of the boiler ----
struct Zone {
  std::string id, name;
  bool demand = false, cool = false;
  bool open = false;  // asking for heat for longer than the valve opening time
  bool lost = false;  // no message for TIMEOUT_MS
  float output = 0, temperature = NAN, setpoint = NAN;
  uint32_t last = 0, since = 0;  // last message, start of the request
};
struct ZoneCall {
  int total = 0, calling = 0, lost = 0;
  bool want = false;     // the boiler can run
  bool pending = false;  // somebody asks, but no valve is open yet
  float output = 0;      // highest output of the calling zones, 0..1
};

class Zones {
 public:
  static constexpr size_t MAX_ZONES = 32;
  static constexpr uint32_t TIMEOUT_MS = 120000;     // 4 messages missed
  static constexpr uint32_t FORGET_MS = 86400000UL;  // a lost zone stays in the list for a day

  // Topics heard now: if they change, the zones found on the old ones go away.
  void listen(const std::string &filter) {
    if (filter == filter_) return;
    if (!zones_.empty()) ESP_LOGI(ZONE_TAG, "Zones are now heard on '%s': list cleared", filter.c_str());
    clear();
    filter_ = filter;
  }

  // message of a zone; an empty one means that the zone leaves
  void message(const std::string &id, const std::string &payload, uint32_t now) {
    if (id.empty()) return;
    auto it = find_(id);
    if (payload.empty()) {
      if (it != zones_.end()) {
        ESP_LOGI(ZONE_TAG, "Zone '%s' removed", it->name.c_str());
        zones_.erase(it);
        changed_ = true;
      }
      return;
    }
    std::vector<std::pair<std::string, std::string>> kv;
    bool demand = false, has_demand = false;
    Zone n;
    if (parse_bulk_json(payload, kv)) {
      for (const auto &e : kv) {
        if (e.first == "demand") has_demand = parse_bool(e.second, demand);
        else if (e.first == "name") n.name = e.second;
        else if (e.first == "mode") n.cool = lower(e.second) == "cool";
        else if (e.first == "output" && parse_float(e.second, n.output)) n.output = clampv(n.output / 100.0f, 0.0f, 1.0f);
        else if (e.first == "temperature") parse_float(e.second, n.temperature);
        else if (e.first == "setpoint") parse_float(e.second, n.setpoint);
      }
    }
    if (!has_demand) {
      warn_(now, "Message of zone '" + id + "' not valid: " + payload.substr(0, 60));
      return;
    }
    n.name = zone_name(n.name, zone_name(id, "zone"));
    if (it == zones_.end()) {
      if (zones_.size() >= MAX_ZONES) {  // room for the new one in place of a lost one
        auto old = std::find_if(zones_.begin(), zones_.end(), [](const Zone &z) { return z.lost; });
        if (old == zones_.end()) {
          warn_(now, "Zone '" + id + "' ignored: the list is full");
          return;
        }
        zones_.erase(old);
      }
      Zone z;
      z.id = id;
      zones_.push_back(z);
      it = zones_.end() - 1;
      ESP_LOGI(ZONE_TAG, "Zone '%s' found (%s)", n.name.c_str(), id.c_str());
      changed_ = true;
    } else if (it->lost) {
      ESP_LOGI(ZONE_TAG, "Zone '%s' is back", n.name.c_str());
      changed_ = true;
    }
    if (demand != it->demand) {
      it->since = now;
      it->open = false;
      changed_ = true;
      ESP_LOGI(ZONE_TAG, "Zone '%s': request %s (T=%.2f, SP=%.1f, output %.0f %%)", n.name.c_str(), demand ? "ON" : "OFF",
               n.temperature, n.setpoint, 100.0f * n.output);
    }
    if (n.name != it->name || n.cool != it->cool || n.setpoint != it->setpoint) changed_ = true;
    it->name = n.name;
    it->demand = demand;
    it->cool = n.cool;
    it->output = n.output;
    it->temperature = n.temperature;
    it->setpoint = n.setpoint;
    it->lost = false;
    it->last = now;
  }

  // once per second: time-outs, valves open
  void update(uint32_t now, uint32_t valve_ms) {
    for (size_t i = 0; i < zones_.size();) {
      Zone &z = zones_[i];
      const uint32_t age = elapsed_ms(now, z.last);
      if (!z.lost && age >= TIMEOUT_MS) {
        z.lost = true;
        z.demand = z.open = false;
        changed_ = true;
        ESP_LOGW(ZONE_TAG, "Zone '%s' lost: no message for %u s, not counted any more", z.name.c_str(), (unsigned) (age / 1000));
      }
      if (z.lost && age >= FORGET_MS) {
        zones_.erase(zones_.begin() + i);
        changed_ = true;
        continue;
      }
      if (z.demand && !z.open && elapsed_ms(now, z.since) >= valve_ms) z.open = true;
      i++;
    }
  }

  // Heat asked by the zones in the same mode (heating / cooling) as the boiler.
  // `running` = boiler already on: it goes on while anybody asks, so that it
  // does not stop and start again when the last open zone closes while the
  // valve of another one is still opening.
  ZoneCall evaluate(bool cool, bool running) const {
    ZoneCall c;
    bool open = false;
    for (const Zone &z : zones_) {
      c.total++;
      if (z.lost) c.lost++;
      if (z.lost || !z.demand || z.cool != cool) continue;
      c.calling++;
      c.output = std::max(c.output, z.output);
      if (z.open) open = true;
    }
    c.want = open || (running && c.calling > 0);
    c.pending = c.calling > 0 && !c.want;
    return c;
  }

  void clear() {
    if (!zones_.empty()) changed_ = true;
    zones_.clear();
  }
  size_t size() const { return zones_.size(); }
  bool take_changed() {
    const bool c = changed_;
    changed_ = false;
    return c;
  }
  // "name|state|output %|temperature|setpoint|seconds since the last message;..." for the
  // web UI; state = on, off, lost or mode (heating / cooling different from the boiler)
  std::string list(uint32_t now, bool cool) const {
    std::string o;
    for (const Zone &z : zones_) {
      const char *st = z.lost ? "lost" : (z.cool != cool ? "mode" : (z.demand ? "on" : "off"));
      char b[64];
      snprintf(b, sizeof(b), "|%s|%.0f|%s|%s|%u", st, 100.0f * z.output, short_(z.temperature).c_str(), short_(z.setpoint).c_str(),
               (unsigned) (elapsed_ms(now, z.last) / 1000));
      if (!o.empty()) o += ";";
      o += z.name + b;
    }
    return o;
  }
  std::string calling_names(bool cool) const {
    std::string o;
    for (const Zone &z : zones_)
      if (!z.lost && z.demand && z.cool == cool) o += (o.empty() ? "" : ", ") + z.name;
    return o;
  }

 protected:
  std::vector<Zone>::iterator find_(const std::string &id) {
    return std::find_if(zones_.begin(), zones_.end(), [&](const Zone &z) { return z.id == id; });
  }
  static std::string short_(float v) {
    if (std::isnan(v)) return "";
    char b[16];
    snprintf(b, sizeof(b), "%.1f", v);
    return b;
  }
  void warn_(uint32_t now, const std::string &text) {  // at most one every 5 minutes
    if (warn_ms_ != 0 && elapsed_ms(now, warn_ms_) < 300000) return;
    warn_ms_ = now | 1;
    ESP_LOGW(ZONE_TAG, "%s", text.c_str());
  }
  std::vector<Zone> zones_;
  std::string filter_;  // topics heard (MqttBridge::zone_filter)
  bool changed_ = false;
  uint32_t warn_ms_ = 0;
};
inline Zones &zones() {
  static Zones z;
  return z;
}
inline ZoneCall &zone_call() {  // last evaluation, for the status topics
  static ZoneCall c;
  return c;
}

// text of the "Zone control status" entity
inline std::string zone_status(bool enabled, bool mqtt, const ZoneCall &c) {
  if (!enabled) return "Off";
  char b[96];
  if (c.total == 0) return mqtt ? "No zones yet" : "MQTT not connected: no data from the zones";
  snprintf(b, sizeof(b), "Zones asking for heat: %d of %d", c.calling, c.total);
  std::string o = b;
  if (c.pending) o += ", waiting for the valves";
  if (c.lost > 0) {
    snprintf(b, sizeof(b), ", %d without data", c.lost);
    o += b;
  }
  if (!mqtt) o += " (MQTT not connected)";
  return o;
}

}  // namespace tstat
