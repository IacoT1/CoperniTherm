// =============================================================================
//  Smart Thermostat - runtime configurable MQTT bridge
//  ---------------------------------------------------------------------------
//  ESPHome's own `mqtt:` component needs the broker at compile time and
//  publishes every entity on its own topic tree.  This bridge talks directly to
//  the ESP-IDF esp-mqtt client instead, so that:
//    * broker, port, credentials, TLS mode, client id and topic prefix can be
//      changed at runtime from the web UI / Home Assistant / MQTT itself
//    * only the dedicated custom topics are used (<base>/...)
//    * Home Assistant keeps using the native ESPHome API, untouched.
//
//  Threading:  esp-mqtt runs in its own FreeRTOS task.  Its event handler only
//  touches atomics and a mutex-protected inbox.  Re-configuration (stop /
//  destroy / init / start) runs in a short-lived helper task so the ESPHome
//  main loop is never blocked by slow network operations.
// =============================================================================
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/components/json/json_util.h"

#if __has_include("mqtt_client.h")
#include "mqtt_client.h"
#else
#error "smart-thermostat: the ESP-IDF 'mqtt' component is not part of this build. See docs/en/troubleshooting.md."
#endif
#if __has_include("esp_crt_bundle.h")
#include "esp_crt_bundle.h"
#define TSTAT_HAS_CRT_BUNDLE 1
#endif
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "tstat_mqtt_ca.h"

namespace tstat {

static const char *const MQTT_TAG = "tstat.mqtt";
// availability payloads on <base>/status (all custom topics carry JSON objects)
static const char *const MQTT_STATUS_ONLINE = "{\"status\":\"online\"}";
static const char *const MQTT_STATUS_OFFLINE = "{\"status\":\"offline\"}";
// Every topic is <prefix>/<name>/...: the prefix is the same on all the
// thermostats of one heating system, the name tells them apart.  Below,
// <base> = <prefix>/<name>.
// Default prefix. Up to v1.13.5 it was "thermostat", a name that any other
// device could use.
static const char *const TOPIC_ROOT = "copernitherm";
static const char *const OLD_TOPIC_ROOT = "thermostat";
// Messages of the zones (tstat_zones.h), on <base>/zone
static const char *const ZONE_LEAF = "/zone";

enum MqttSecurity : uint8_t { SEC_NONE = 0, SEC_TLS_BUNDLE = 1, SEC_TLS_CUSTOM_CA = 2, SEC_TLS_INSECURE = 3 };

// ------------------------------------------------------------- helpers -----
inline std::string trim(const std::string &s) {
  size_t a = s.find_first_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  size_t b = s.find_last_not_of(" \t\r\n");
  return s.substr(a, b - a + 1);
}
inline std::string lower(std::string s) {
  for (auto &c : s) c = (char) tolower((unsigned char) c);
  return s;
}
inline std::string strip_slashes(std::string s) {
  s = trim(s);
  while (!s.empty() && s.back() == '/') s.pop_back();
  while (!s.empty() && s.front() == '/') s.erase(s.begin());
  return s;
}
// MQTT topic filter match with '+' and '#' wildcards
inline bool topic_matches(const std::string &filter, const std::string &topic) {
  size_t f = 0, t = 0;
  while (f < filter.size()) {
    if (filter[f] == '#') return true;
    if (t == topic.size() && filter.compare(f, std::string::npos, "/#") == 0) return true;  // "a/#" matches "a"
    if (filter[f] == '+') {
      while (t < topic.size() && topic[t] != '/') t++;
      f++;
      continue;
    }
    if (t >= topic.size() || filter[f] != topic[t]) return false;
    f++;
    t++;
  }
  return t == topic.size();
}
inline std::string json_escape(const std::string &in) {
  std::string o;
  o.reserve(in.size() + 2);
  for (char c : in) {
    switch (c) {
      case '"': o += "\\\""; break;
      case '\\': o += "\\\\"; break;
      case '\n': o += "\\n"; break;
      case '\r': o += "\\r"; break;
      case '\t': o += "\\t"; break;
      default:
        if ((unsigned char) c < 0x20) {
          char b[8];
          snprintf(b, sizeof(b), "\\u%04x", c);
          o += b;
        } else {
          o += c;
        }
    }
  }
  return o;
}
inline std::string fmt_float(float v, int decimals) {
  if (std::isnan(v)) return "null";
  char b[24];
  snprintf(b, sizeof(b), "%.*f", decimals, v);
  return b;
}

// minimal JSON object writer (flat objects are all we need)
class JsonOut {
 public:
  JsonOut &num(const char *k, float v, int decimals = 2) { return raw(k, fmt_float(v, decimals)); }
  JsonOut &integer(const char *k, long v) { return raw(k, std::to_string(v)); }
  JsonOut &boolean(const char *k, bool v) { return raw(k, v ? "true" : "false"); }
  JsonOut &opt_bool(const char *k, bool known, bool v) { return known ? boolean(k, v) : raw(k, "null"); }
  JsonOut &str(const char *k, const std::string &v) { return raw(k, "\"" + json_escape(v) + "\""); }
  // a key that only some firmware has (the valves): left out elsewhere
  JsonOut &raw_if(bool present, const char *k, const std::function<std::string()> &v) { return present ? raw(k, v()) : *this; }
  JsonOut &raw(const char *k, const std::string &v) {
    s_ += first_ ? "\"" : ",\"";
    first_ = false;
    s_ += k;
    s_ += "\":";
    s_ += v;
    return *this;
  }
  std::string done() const { return s_ + "}"; }

 protected:
  std::string s_ = "{";
  bool first_ = true;
};

inline bool parse_bool(const std::string &v, bool &out) {
  const std::string s = lower(trim(v));
  if (s == "on" || s == "true" || s == "1" || s == "yes" || s == "enable" || s == "enabled") {
    out = true;
    return true;
  }
  if (s == "off" || s == "false" || s == "0" || s == "no" || s == "disable" || s == "disabled") {
    out = false;
    return true;
  }
  return false;
}
inline bool parse_float(const std::string &v, float &out) {
  const std::string s = trim(v);
  if (s.empty()) return false;
  char *end = nullptr;
  const float f = strtof(s.c_str(), &end);
  if (end == s.c_str() || (end && *end != '\0') || std::isnan(f) || std::isinf(f)) return false;
  out = f;
  return true;
}

// {"temperature": 21.5, "humidity": 45, "pressure": 1013.2}
// keys case-insensitive, numbers or numeric strings; humidity and pressure optional
inline bool parse_sensor_json(const std::string &payload, float &t, float &h, float &p) {
  t = NAN;
  h = NAN;
  p = NAN;
#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument doc;
#else
  DynamicJsonDocument doc(1536);
#endif
  if (deserializeJson(doc, payload)) return false;
  JsonObject root = doc.as<JsonObject>();
  if (root.isNull()) return false;
  for (JsonPair kv : root) {
    const std::string k = lower(kv.key().c_str());
    JsonVariant v = kv.value();
    float f = NAN;
    if (v.is<bool>()) continue;
    if (v.is<float>()) {
      f = v.as<float>();
    } else if (v.is<const char *>()) {
      if (!parse_float(v.as<const char *>(), f)) continue;
    } else {
      continue;
    }
    if (k == "temperature") t = f;
    if (k == "humidity") h = f;
    if (k == "pressure") p = f;
  }
  return !std::isnan(t);
}

// {"setpoint": 21.5, "mode": "heat", ...} -> list of key / value strings
inline bool parse_bulk_json(const std::string &payload, std::vector<std::pair<std::string, std::string>> &out) {
#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument doc;
#else
  DynamicJsonDocument doc(2048);
#endif
  if (deserializeJson(doc, payload)) return false;
  JsonObject root = doc.as<JsonObject>();
  if (root.isNull()) return false;
  for (JsonPair kv : root) {
    JsonVariant v = kv.value();
    std::string val;
    if (v.is<bool>()) {
      val = v.as<bool>() ? "true" : "false";
    } else if (v.is<float>()) {
      char b[32];
      snprintf(b, sizeof(b), "%.6g", v.as<double>());
      val = b;
    } else if (v.is<const char *>()) {
      val = v.as<const char *>();
    } else {
      continue;
    }
    out.emplace_back(kv.key().c_str(), val);
  }
  return true;
}

// ------------------------------------------------------------- Ecowitt ----
// Ecowitt gateways publish the "Ecowitt protocol" (the same as the Customized
// HTTP upload): an application/x-www-form-urlencoded string
//   PASSKEY=..&stationtype=GW3000A_V1.2.5&tempinf=74.66&humidityin=52&baromrelin=30.059&...
// always in imperial units: degF and inHg (inches of mercury).
inline int hex_value(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
inline std::string url_decode(const std::string &in) {
  std::string o;
  o.reserve(in.size());
  for (size_t i = 0; i < in.size(); i++) {
    const char c = in[i];
    if (c == '+') {
      o += ' ';
    } else if (c == '%' && i + 2 < in.size() && hex_value(in[i + 1]) >= 0 && hex_value(in[i + 2]) >= 0) {
      o += (char) (hex_value(in[i + 1]) * 16 + hex_value(in[i + 2]));
      i += 2;
    } else {
      o += c;
    }
  }
  return o;
}
// value of `key` in a key=value&key=value payload (keys compared exactly, case-sensitive)
inline bool form_value(const std::string &payload, const std::string &key, std::string &out) {
  size_t pos = 0;
  while (pos <= payload.size()) {
    size_t amp = payload.find('&', pos);
    if (amp == std::string::npos) amp = payload.size();
    const size_t eq = payload.find('=', pos);
    if (eq != std::string::npos && eq < amp && payload.compare(pos, eq - pos, key) == 0 && eq - pos == key.size()) {
      out = url_decode(payload.substr(eq + 1, amp - eq - 1));
      return true;
    }
    pos = amp + 1;
  }
  return false;
}
inline float form_float(const std::string &payload, const std::string &key) {
  std::string v;
  float f;
  if (form_value(payload, key, v) && parse_float(v, f)) return f;
  return NAN;
}
inline float f_to_c(float f) { return std::isnan(f) ? NAN : (f - 32.0f) * 5.0f / 9.0f; }
inline float inhg_to_hpa(float p) { return std::isnan(p) ? NAN : p * 33.8639f; }

// channel: 0 = gateway (tempinf / humidityin), 1..8 = external WH31 channels
// (temp<n>f / humidity<n>), 9 = outdoor array (tempf / humidity), 10..17 =
// temperature-only sensors WN34, CH1..CH8 (tf_ch<n>, no humidity).
// Returns false if the payload is not Ecowitt data or the channel is missing.
// p_rel = baromrelin (sea level, as calibrated in the gateway), p_abs = baromabsin (station)
inline bool parse_ecowitt(const std::string &payload, int channel, float &t, float &h, float &p_rel, float &p_abs) {
  t = h = p_rel = p_abs = NAN;
  if (payload.empty() || payload[0] == '{' || payload.find('=') == std::string::npos) return false;
  std::string tk, hk;
  if (channel <= 0) {
    tk = "tempinf";
    hk = "humidityin";
  } else if (channel <= 8) {
    tk = "temp" + std::to_string(channel) + "f";
    hk = "humidity" + std::to_string(channel);
  } else if (channel == 9) {
    tk = "tempf";
    hk = "humidity";
  } else {
    tk = "tf_ch" + std::to_string(channel - 9);
  }
  t = f_to_c(form_float(payload, tk));
  if (!hk.empty()) h = form_float(payload, hk);
  p_rel = inhg_to_hpa(form_float(payload, "baromrelin"));
  p_abs = inhg_to_hpa(form_float(payload, "baromabsin"));
  return !std::isnan(t);
}

// Payload of <base>/set/<key>. Accepted forms:
//   21.5   heat   "heat"   {"<key>": 21.5}   {"value": 21.5}
inline std::string command_value(const std::string &key, const std::string &payload) {
  const std::string p = trim(payload);
  if (p.size() >= 2 && p.front() == '"' && p.back() == '"') return p.substr(1, p.size() - 2);
  if (p.empty() || p.front() != '{') return p;
  std::vector<std::pair<std::string, std::string>> kv;
  if (!parse_bulk_json(p, kv)) return p;
  const std::string k = lower(trim(key));
  for (const auto &e : kv)
    if (lower(e.first) == k) return e.second;
  for (const auto &e : kv)
    if (lower(e.first) == "value") return e.second;
  if (kv.size() == 1) return kv[0].second;
  return p;
}

// ------------------------------------------------------------- settings ----
// Up to v1.13.5 one setting held prefix and name together (home/boiler), and an
// empty one meant thermostat/<device name>.  Values of the two settings that
// give the same topics as before, for the first start after the update.
// version: 0 = settings saved before v1.14.0, 1 = by a test build of v1.14.0
struct TopicSettings {
  std::string prefix, name;
};
inline TopicSettings split_topic(int version, bool mqtt_enabled, const std::string &old, const std::string &device) {
  const std::string p = strip_slashes(old);
  if (p.empty()) return {version < 1 && mqtt_enabled ? OLD_TOPIC_ROOT : "", ""};
  const size_t s = p.rfind('/');
  const std::string name = s == std::string::npos ? p : p.substr(s + 1);
  return {s == std::string::npos ? std::string("/") : strip_slashes(p.substr(0, s)), name == device ? std::string() : name};
}

// Topics of the zones heard by the thermostat of the boiler: all the names
// under its own prefix.  home -> home/+/zone
inline std::string zone_filter(const std::string &prefix) { return (prefix.empty() ? "" : prefix + "/") + "+" + ZONE_LEAF; }

struct MqttSettings {
  bool enabled = false;
  std::string host;
  uint16_t port = 1883;
  std::string username, password, client_id, prefix, topic_name, sensor_topic, ecowitt_topic;
  MqttSecurity security = SEC_NONE;
  bool verify_host = true;
  bool zones = false;  // zone control: receive the messages of the zones

  bool operator==(const MqttSettings &o) const {
    return enabled == o.enabled && host == o.host && port == o.port && username == o.username &&
           password == o.password && client_id == o.client_id && prefix == o.prefix && topic_name == o.topic_name &&
           sensor_topic == o.sensor_topic && ecowitt_topic == o.ecowitt_topic && security == o.security &&
           verify_host == o.verify_host && zones == o.zones;
  }
  bool operator!=(const MqttSettings &o) const { return !(*this == o); }

  // host may be entered as "mqtt://broker:1883" -> broker / 1883
  void normalize() {
    host = trim(host);
    for (const char *scheme : {"mqtts://", "mqtt://", "ssl://", "tcp://", "tls://"}) {
      const size_t n = strlen(scheme);
      if (lower(host.substr(0, n)) == scheme) host = host.substr(n);
    }
    while (!host.empty() && host.back() == '/') host.pop_back();
    if (lower(host) == "localhost" || lower(host.substr(0, 10)) == "localhost:") host = "127.0.0.1" + host.substr(9);
    const size_t c = host.rfind(':');
    if (c != std::string::npos && host.find(':') == c && c + 1 < host.size()) {
      const std::string p = host.substr(c + 1);
      if (p.find_first_not_of("0123456789") == std::string::npos) {
        const long v = strtol(p.c_str(), nullptr, 10);
        if (v > 0 && v < 65536) port = (uint16_t) v;
        host = host.substr(0, c);
      }
    }
    username = trim(username);
    client_id = trim(client_id);
    sensor_topic = trim(sensor_topic);
    ecowitt_topic = trim(ecowitt_topic);
  }
  // "Topic prefix": one or more levels, empty = copernitherm, "/" = none
  std::string effective_root() const {
    const std::string p = strip_slashes(prefix);
    return p.empty() && trim(prefix).empty() ? std::string(TOPIC_ROOT) : p;
  }
  // "Topic name": one level, empty = device name
  std::string effective_name() const {
    std::string n = strip_slashes(topic_name);
    for (char &c : n)
      if (c == '/' || c == '+' || c == '#') c = '-';
    return n.empty() ? std::string(esphome::App.get_name().c_str()) : n;
  }
  // <base>: everything of this thermostat is published under it
  std::string effective_prefix() const {
    const std::string r = effective_root();
    return r.empty() ? effective_name() : r + "/" + effective_name();
  }
  std::string effective_client_id() const { return client_id.empty() ? esphome::App.get_name() : client_id; }
  bool configured() const { return enabled && !host.empty(); }
};

// Topics of this thermostat that every version before v1.15.0 published as retained.
// Nothing is retained any more: at each connection the thermostat subscribes to these
// exact topics for a few seconds and deletes what the broker still keeps on them.
// No wildcards: the topics of other devices are never read nor touched.
static const char *const OLD_RETAINED[] = {"status", "state", "config", "schedule", "temperature", "humidity", "pressure",
                                           "setpoint", "relay", "profile", "opentherm", "enabled", "mode", "algorithm",
                                           "status_text", "source", "fault", "pid_output"};

// --------------------------------------------------------------- bridge ----
class MqttBridge {
 public:
  struct Message {
    std::string topic, payload;
  };

  // -------- main thread API
  void set_network_ready(bool ready) {
    net_ready_ = ready;
    if (ready) dirty_ = true;
  }
  void configure(MqttSettings s) {
    s.normalize();
    desired_ = s;
    dirty_ = true;
    if (!busy_) prefix_ = s.effective_prefix();
  }
  void reconnect() {
    force_ = true;
    dirty_ = true;
  }

  // call frequently from the main loop
  void loop() {
    const uint32_t now = esphome::millis();
    if (apply_done_.load()) {
      client_ = pending_client_;
      job_ = pending_job_;
      pending_client_ = nullptr;
      pending_job_ = nullptr;
      apply_done_.store(false);
      busy_.store(false);
      applied_ms_ = now;
      if (client_ != nullptr) start_tx_task_();
      last_sent_.clear();
      std::lock_guard<std::mutex> l(tx_mtx_);
      tx_client_ = client_;
    }
    if (connected()) last_ok_ms_ = now;
    clean_step_(now);
    if (!dirty_ || busy_.load()) return;
    if (!desired_.configured()) {
      if (client_ != nullptr || job_ != nullptr) {
        start_apply_(nullptr);
      } else {
        applied_ = desired_;
        dirty_ = false;
        set_status_(desired_.enabled ? "Not configured (no broker address)" : "Disabled");
      }
      prefix_ = desired_.effective_prefix();
      return;
    }
    if (!net_ready_) {
      set_status_("Waiting for network");
      return;
    }
    if (desired_ == applied_ && client_ != nullptr && !force_) {
      dirty_ = false;
      return;
    }
    // build the new job
    Job *job = new Job();
    job->bridge = this;
    job->s = desired_;
    job->prefix = desired_.effective_prefix();
    job->client_id = desired_.effective_client_id();
    job->status_topic = job->prefix + "/status";
    job->subscriptions.push_back(job->prefix + "/set/#");  // <base>/set and <base>/set/<key>
    job->subscriptions.push_back(job->prefix + "/+/set");  // <base>/<key>/set
    if (!desired_.sensor_topic.empty()) job->subscriptions.push_back(desired_.sensor_topic);
    if (!desired_.ecowitt_topic.empty() && desired_.ecowitt_topic != desired_.sensor_topic)
      job->subscriptions.push_back(desired_.ecowitt_topic);
    if (desired_.zones) job->subscriptions.push_back(zone_filter());
    const char *err = check_security_(desired_);
    if (err != nullptr) {
      delete job;
      ESP_LOGE(MQTT_TAG, "%s", err);
      if (client_ != nullptr) {
        start_apply_(nullptr, err);  // stop the running client, keep the error visible
      } else {
        set_status_(err);
        applied_ = desired_;
        dirty_ = false;
      }
      return;
    }
    start_apply_(job);
  }

  bool connected() const { return connected_.load() && !busy_.load() && client_ != nullptr; }
  bool take_connected_event() { return connected() && conn_event_.exchange(false); }
  bool configured() const { return desired_.configured(); }
  // broker configured but no connection for a while (used by the status LED)
  bool problem() const {
    if (!desired_.configured() || !net_ready_ || connected()) return false;
    const uint32_t now = esphome::millis();
    return (now - std::max(last_ok_ms_, applied_ms_)) > 20000;
  }
  const std::string &prefix() const { return prefix_; }
  std::string topic(const std::string &sub) const { return prefix_ + "/" + sub; }
  const std::string &sensor_topic() const { return desired_.sensor_topic; }

  // Nothing is ever retained: the state is repeated at every "Publish interval".
  // latest = state topic: a newer value replaces one still waiting to be sent
  bool publish(const std::string &sub, const std::string &payload, bool latest = true, int qos = 0) {
    return publish_topic(topic(sub), payload, latest, qos);
  }
  // Messages are sent by our own transmit task (tx_run_), in order and at once.
  // Not with esp_mqtt_client_enqueue(): the esp-mqtt task sends one queued
  // message per loop and then sleeps up to 1 s when nothing arrives, so a burst
  // of state topics piles up and old values (e.g. the relay) reach the broker
  // many seconds after they changed. A newer value of a state topic replaces
  // an older one still waiting, so a stale state is never published after a
  // newer one; events are always sent one by one.
  bool publish_topic(const std::string &t, const std::string &payload, bool latest = true, int qos = 0) {
    if (!connected()) return false;
    return tx_push_(OutMsg{t, payload, qos, OutMsg::SEND, latest});
  }
  // Publish only if the payload differs from the last one sent on this topic
  // (single-value topics: at once when they change). forget_sent() makes the next
  // publication of every topic go out again (connection, refresh); repeat_state()
  // the one of the live values, not of config and schedule (publish interval).
  bool publish_changed(const std::string &sub, const std::string &payload, bool latest = true, int qos = 0) {
    if (!connected()) return false;
    auto it = last_sent_.find(sub);
    if (it != last_sent_.end() && it->second == payload) return true;
    if (!publish(sub, payload, latest, qos)) return false;
    last_sent_[sub] = payload;
    return true;
  }
  void forget_sent() { last_sent_.clear(); }
  void repeat_state() {
    for (auto it = last_sent_.begin(); it != last_sent_.end();)
      it = it->first == "config" || it->first == "schedule" ? std::next(it) : last_sent_.erase(it);
  }
  // nothing waiting or being sent (used by the tests)
  bool tx_idle() const {
    std::lock_guard<std::mutex> l(tx_mtx_);
    return tx_q_.empty() && !tx_busy_;
  }
  // true once when the old retained messages have been deleted: the subscribers
  // received an empty message on those topics, so everything is published again
  bool take_cleaned_event() {
    const bool c = cleaned_;
    cleaned_ = false;
    return c && connected();
  }

  // f(topic, payload) is called for every received message, in the main thread
  template<typename F> void drain(F &&f) {
    std::deque<Message> q;
    {
      std::lock_guard<std::mutex> l(in_mtx_);
      q.swap(inbox_);
    }
    for (auto &m : q) f(m.topic, m.payload);
  }
  // "<base>/set" -> "" ; "<base>/set/mode" -> "mode" ; "<base>/mode/set" -> "mode"
  bool command_key(const std::string &t, std::string &key) const {
    const std::string base = prefix_ + "/set";
    if (t == base) {
      key.clear();
      return true;
    }
    if (t.size() > base.size() + 1 && t.compare(0, base.size() + 1, base + "/") == 0) {
      key = t.substr(base.size() + 1);
      return true;
    }
    const std::string root = prefix_ + "/";
    if (t.size() > root.size() + 4 && t.compare(0, root.size(), root) == 0 &&
        t.compare(t.size() - 4, 4, "/set") == 0) {
      key = t.substr(root.size(), t.size() - root.size() - 4);
      return !key.empty() && key.find('/') == std::string::npos;
    }
    return false;
  }
  bool is_ecowitt_topic(const std::string &t) const {
    return !desired_.ecowitt_topic.empty() && topic_matches(desired_.ecowitt_topic, t);
  }
  bool is_sensor_topic(const std::string &t) const {
    return !desired_.sensor_topic.empty() && topic_matches(desired_.sensor_topic, t);
  }
  std::string zone_filter() const { return tstat::zone_filter(desired_.effective_root()); }
  bool is_zone_topic(const std::string &t) const { return desired_.zones && topic_matches(zone_filter(), t); }
  std::string status() const {
    std::lock_guard<std::mutex> l(st_mtx_);
    return status_;
  }

 protected:
  struct Job {
    MqttBridge *bridge = nullptr;
    MqttSettings s;
    std::string prefix, client_id, status_topic;
    std::vector<std::string> subscriptions;
    bool skip = false;  // MQTT task only: message on one of the own state topics
    bool own_state(const std::string &t) const {  // <base>/<one of OLD_RETAINED>
      const size_t n = prefix.size();
      if (t.size() <= n + 1 || t[n] != '/' || t.compare(0, n, prefix) != 0) return false;
      return std::any_of(std::begin(OLD_RETAINED), std::end(OLD_RETAINED), [&](const char *k) { return t.compare(n + 1, std::string::npos, k) == 0; });
    }
    // fragment re-assembly (MQTT task only)
    std::string frag_topic, frag_data;
  };
  struct ApplyReq {
    MqttBridge *self;
    esp_mqtt_client_handle_t old_client;
    Job *old_job;
    Job *new_job;
    bool enabled;
    std::string final_status;  // status shown when no new client is started
  };

  static const char *check_security_(const MqttSettings &s) {
    switch (s.security) {
      case SEC_TLS_BUNDLE:
#ifndef TSTAT_HAS_CRT_BUNDLE
        return "Error: certificate bundle not available in this firmware";
#else
        break;
#endif
      case SEC_TLS_CUSTOM_CA:
        if (strlen(TSTAT_MQTT_CUSTOM_CA) < 64) return "Error: no custom CA compiled in (see tstat_mqtt_ca.h)";
        break;
      case SEC_TLS_INSECURE:
#ifndef CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY
        return "Error: insecure TLS not enabled in firmware (sdkconfig)";
#else
        break;
#endif
      default:
        break;
    }
    return nullptr;
  }

  void start_apply_(Job *new_job, const char *final_status = nullptr) {
    {  // the transmit task must not use the old client any more
      std::lock_guard<std::mutex> l(tx_mtx_);
      tx_client_ = nullptr;
      tx_q_.clear();
    }
    auto *req = new ApplyReq{this, client_, job_, new_job, desired_.enabled, final_status ? final_status : ""};
    busy_.store(true);
    connected_.store(false);
    client_ = nullptr;
    job_ = nullptr;
    applied_ = desired_;
    force_ = false;
    dirty_ = false;
    prefix_ = desired_.effective_prefix();
    set_status_(new_job ? "Applying settings..." : (final_status ? final_status : "Stopping MQTT client..."));
    if (xTaskCreate(&MqttBridge::apply_task_, "tstat_mqtt_cfg", 4096, req, 5, nullptr) != pdPASS) {
      ESP_LOGE(MQTT_TAG, "Could not create MQTT configuration task");
      // run it inline as a last resort
      apply_task_body_(req);
    }
  }

  static void apply_task_(void *arg) {
    apply_task_body_(static_cast<ApplyReq *>(arg));
    vTaskDelete(nullptr);
  }

  static void apply_task_body_(ApplyReq *req) {
    MqttBridge *self = req->self;
    if (req->old_client != nullptr) {
      std::lock_guard<std::mutex> pl(self->pub_mtx_);  // waits for a publication in progress
      if (self->link_up_.load() && req->old_job != nullptr) {
        esp_mqtt_client_publish(req->old_client, req->old_job->status_topic.c_str(), MQTT_STATUS_OFFLINE, 0, 1, 0);
      }
      esp_mqtt_client_stop(req->old_client);
      esp_mqtt_client_destroy(req->old_client);
    }
    delete req->old_job;
    self->link_up_.store(false);
    self->connected_.store(false);

    esp_mqtt_client_handle_t client = nullptr;
    Job *job = req->new_job;
    if (job != nullptr) {
      client = create_client_(job);
      if (client == nullptr) {
        self->set_status_("Error: could not start MQTT client");
        delete job;
        job = nullptr;
      }
    } else {
      if (!req->final_status.empty())
        self->set_status_(req->final_status);
      else
        self->set_status_(req->enabled ? "Not configured (no broker address)" : "Disabled");
    }
    self->pending_client_ = client;
    self->pending_job_ = job;
    delete req;
    self->apply_done_.store(true);
  }

  static esp_mqtt_client_handle_t create_client_(Job *job) {
    const MqttSettings &s = job->s;
    esp_mqtt_client_config_t cfg = {};
    cfg.broker.address.hostname = s.host.c_str();
    cfg.broker.address.port = s.port;
    cfg.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
    if (s.security != SEC_NONE) {
      cfg.broker.address.transport = MQTT_TRANSPORT_OVER_SSL;
      cfg.broker.verification.skip_cert_common_name_check = !s.verify_host;
      if (s.security == SEC_TLS_CUSTOM_CA) {
        cfg.broker.verification.certificate = TSTAT_MQTT_CUSTOM_CA;
      }
#ifdef TSTAT_HAS_CRT_BUNDLE
      if (s.security == SEC_TLS_BUNDLE) {
        cfg.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
      }
#endif
      if (s.security == SEC_TLS_INSECURE) {
        cfg.broker.verification.skip_cert_common_name_check = true;
      }
    }
    if (!s.username.empty()) cfg.credentials.username = s.username.c_str();
    if (!s.password.empty()) cfg.credentials.authentication.password = s.password.c_str();
    cfg.credentials.client_id = job->client_id.c_str();
    cfg.session.last_will.topic = job->status_topic.c_str();
    cfg.session.last_will.msg = MQTT_STATUS_OFFLINE;
    cfg.session.last_will.msg_len = (int) strlen(MQTT_STATUS_OFFLINE);
    cfg.session.last_will.qos = 1;
    cfg.session.last_will.retain = 0;
    cfg.session.keepalive = 30;
    cfg.network.reconnect_timeout_ms = 10000;
    cfg.network.timeout_ms = 8000;
    cfg.task.stack_size = 8192;
    cfg.buffer.size = 2048;

    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&cfg);
    if (client == nullptr) return nullptr;
    esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, &MqttBridge::event_handler_, job);
    if (esp_mqtt_client_start(client) != ESP_OK) {
      esp_mqtt_client_destroy(client);
      return nullptr;
    }
    ESP_LOGI(MQTT_TAG, "MQTT client started: %s:%u (security %d), prefix '%s'", s.host.c_str(), s.port,
             (int) s.security, job->prefix.c_str());
    return client;
  }

  // runs in the esp-mqtt task
  static void event_handler_(void *arg, esp_event_base_t base, int32_t event_id, void *event_data) {
    (void) base;
    Job *job = static_cast<Job *>(arg);
    MqttBridge *self = job->bridge;
    auto *ev = static_cast<esp_mqtt_event_handle_t>(event_data);
    char buf[128];
    switch ((esp_mqtt_event_id_t) event_id) {
      case MQTT_EVENT_BEFORE_CONNECT:
        snprintf(buf, sizeof(buf), "Connecting to %s:%u", job->s.host.c_str(), job->s.port);
        self->set_status_(buf);
        break;
      case MQTT_EVENT_CONNECTED:
        for (const auto &t : job->subscriptions) esp_mqtt_client_subscribe(ev->client, t.c_str(), 1);
        for (const char *k : OLD_RETAINED) esp_mqtt_client_subscribe(ev->client, (job->prefix + "/" + k).c_str(), 0);
        self->clean_start_.store(true);
        self->link_up_.store(true);
        self->connected_.store(true);
        self->conn_event_.store(true);
        snprintf(buf, sizeof(buf), "Connected to %s:%u", job->s.host.c_str(), job->s.port);
        self->set_status_(buf);
        break;
      case MQTT_EVENT_DISCONNECTED:
        self->link_up_.store(false);
        self->connected_.store(false);
        if (!self->status_is_error_()) self->set_status_("Disconnected - retrying");
        break;
      case MQTT_EVENT_ERROR:
        describe_error_(ev, buf, sizeof(buf));
        self->set_status_(buf);
        break;
      case MQTT_EVENT_DATA:
        self->on_data_(job, ev);
        break;
      default:
        break;
    }
  }

  static void describe_error_(esp_mqtt_event_handle_t ev, char *buf, size_t n) {
    snprintf(buf, n, "Error: connection failed");
    if (ev == nullptr || ev->error_handle == nullptr) return;
    const auto *e = ev->error_handle;
    const int type = (int) e->error_type;  // 1 = transport, 2 = connection refused
    if (type == 2) {
      static const char *const codes[] = {"accepted", "unacceptable protocol", "client ID rejected",
                                          "server unavailable", "bad username or password", "not authorized"};
      const int rc = (int) e->connect_return_code;
      snprintf(buf, n, "Error: broker refused connection (%s)", (rc >= 0 && rc <= 5) ? codes[rc] : "unknown");
    } else if (type == 1) {
      if (e->esp_tls_cert_verify_flags != 0)
        snprintf(buf, n, "Error: TLS certificate verification failed (flags 0x%x)", (unsigned) e->esp_tls_cert_verify_flags);
      else if (e->esp_transport_sock_errno != 0)
        snprintf(buf, n, "Error: network error (%s)", strerror(e->esp_transport_sock_errno));
      else
        snprintf(buf, n, "Error: transport/TLS error 0x%x", (unsigned) e->esp_tls_last_esp_err);
    }
  }

  void on_data_(Job *job, esp_mqtt_event_handle_t ev) {
    if (ev->current_data_offset == 0) {
      job->frag_topic.assign(ev->topic ? ev->topic : "", ev->topic ? ev->topic_len : 0);
      job->frag_data.clear();
      // own state topics: never a command; with the retain flag they come from the memory of the broker
      job->skip = job->own_state(job->frag_topic);
      if (job->skip && ev->retain && ev->total_data_len > 0) {
        std::lock_guard<std::mutex> l(in_mtx_);
        kept_.insert(job->frag_topic);
      }
    }
    if (job->skip) return;
    if (ev->total_data_len > 4096) return;  // ignore oversized payloads
    job->frag_data.append(ev->data ? ev->data : "", ev->data ? ev->data_len : 0);
    if ((int) job->frag_data.size() < ev->total_data_len) return;  // wait for the rest
    std::lock_guard<std::mutex> l(in_mtx_);
    if (inbox_.size() >= 48) inbox_.pop_front();
    inbox_.push_back(Message{job->frag_topic, job->frag_data});
  }

  // Old retained messages: deleted as they arrive (empty retained message on the same
  // topic); CLEAN_MS after the connection the subscriptions are removed.
  static constexpr uint32_t CLEAN_MS = 5000;
  void clean_step_(uint32_t now) {
    if (!connected()) return;
    if (clean_start_.exchange(false)) {
      clean_since_ = now | 1;
      cleared_.clear();
    }
    if (clean_since_ == 0) return;
    std::set<std::string> kept;
    {
      std::lock_guard<std::mutex> l(in_mtx_);
      kept.swap(kept_);
    }
    for (const auto &t : kept) tx_push_(OutMsg{t, std::string(), 1, OutMsg::CLEAR, false});
    cleared_.insert(kept.begin(), kept.end());  // one that arrives twice counts once
    if ((int32_t) (now - clean_since_) < (int32_t) CLEAN_MS) return;  // clean_since_ can be 1 ms ahead of now
    clean_since_ = 0;
    if (job_ != nullptr)
      for (const char *k : OLD_RETAINED) tx_push_(OutMsg{job_->prefix + "/" + k, std::string(), 0, OutMsg::UNSUBSCRIBE, false});
    if (cleared_.empty()) return;
    ESP_LOGI(MQTT_TAG, "Old retained messages deleted from the broker: %u topics of '%s/...'", (unsigned) cleared_.size(), prefix_.c_str());
    cleared_.clear();
    cleaned_ = true;
  }

  void set_status_(const std::string &s) {
    std::lock_guard<std::mutex> l(st_mtx_);
    if (s != status_) {
      status_ = s;
      ESP_LOGI(MQTT_TAG, "%s", s.c_str());
    }
  }
  bool status_is_error_() const {
    std::lock_guard<std::mutex> l(st_mtx_);
    return status_.rfind("Error", 0) == 0;
  }

  // main-thread state
  MqttSettings desired_, applied_;
  bool dirty_ = false, force_ = false, net_ready_ = false;
  esp_mqtt_client_handle_t client_ = nullptr;
  Job *job_ = nullptr;
  std::string prefix_ = "copernitherm";
  uint32_t last_ok_ms_ = 0, applied_ms_ = 0;

  // hand-over from the configuration task
  esp_mqtt_client_handle_t pending_client_ = nullptr;
  Job *pending_job_ = nullptr;
  std::atomic<bool> apply_done_{false}, busy_{false};

  // updated from the esp-mqtt task
  std::atomic<bool> connected_{false}, conn_event_{false}, link_up_{false};
  mutable std::mutex in_mtx_, st_mtx_;
  std::deque<Message> inbox_;
  std::string status_ = "Disabled";
  std::map<std::string, std::string> last_sent_;  // main thread only: topic key -> last payload
  std::atomic<bool> clean_start_{false};  // set by the esp-mqtt task at every connection
  std::set<std::string> kept_;            // in_mtx_: own topics found in the memory of the broker
  uint32_t clean_since_ = 0;              // main thread only, like the next two; 0 = done
  std::set<std::string> cleared_;
  bool cleaned_ = false;

  // ---- transmit task
  struct OutMsg {
    enum Kind : uint8_t { SEND, CLEAR, UNSUBSCRIBE };  // CLEAR = empty retained message
    std::string topic, payload;
    int qos;
    Kind kind;
    bool latest;  // state topic: a newer value replaces this one while it waits
  };
  bool tx_push_(OutMsg &&msg) {
    {
      std::lock_guard<std::mutex> l(tx_mtx_);
      if (tx_client_ == nullptr) return false;
      bool replaced = false;
      if (msg.latest) {
        for (auto &q : tx_q_) {
          if (q.latest && q.topic == msg.topic) {
            q = std::move(msg);
            replaced = true;
            break;
          }
        }
      }
      if (!replaced) {
        if (tx_q_.size() >= 64) tx_q_.pop_front();  // broker unreachable for long: drop the oldest
        tx_q_.push_back(std::move(msg));
      }
    }
    tx_cv_.notify_one();
    return true;
  }
  void start_tx_task_() {
    if (tx_started_) return;
    tx_started_ = true;
    if (xTaskCreate(&MqttBridge::tx_task_, "tstat_mqtt_tx", 6144, this, 5, nullptr) != pdPASS) {
      ESP_LOGE(MQTT_TAG, "Could not create the MQTT transmit task");
      tx_started_ = false;
    }
  }
  static void tx_task_(void *arg) { static_cast<MqttBridge *>(arg)->tx_run_(); }
  void tx_run_() {
    std::unique_lock<std::mutex> l(tx_mtx_);
    for (;;) {
      tx_cv_.wait_for(l, std::chrono::seconds(1), [this] { return !tx_q_.empty(); });
      while (!tx_q_.empty()) {
        OutMsg m = std::move(tx_q_.front());
        tx_q_.pop_front();
        esp_mqtt_client_handle_t c = tx_client_;
        tx_busy_ = true;
        l.unlock();
        if (c != nullptr) {
          std::lock_guard<std::mutex> pl(pub_mtx_);
          bool same;
          {
            std::lock_guard<std::mutex> l2(tx_mtx_);
            same = tx_client_ == c;  // not replaced or stopped meanwhile
          }
          if (same && m.kind == OutMsg::UNSUBSCRIBE)
            esp_mqtt_client_unsubscribe(c, m.topic.c_str());
          else if (same)
            esp_mqtt_client_publish(c, m.topic.c_str(), m.payload.data(), (int) m.payload.size(), m.qos, m.kind == OutMsg::CLEAR ? 1 : 0);
        }
        l.lock();
        tx_busy_ = false;
      }
    }
  }
  mutable std::mutex tx_mtx_;  // tx_q_, tx_client_, tx_busy_
  std::mutex pub_mtx_;         // held while a client publishes or is destroyed
  std::condition_variable tx_cv_;
  std::deque<OutMsg> tx_q_;
  esp_mqtt_client_handle_t tx_client_ = nullptr;
  bool tx_busy_ = false, tx_started_ = false;
};

inline MqttBridge &mqtt() {
  static MqttBridge instance;
  return instance;
}

}  // namespace tstat
