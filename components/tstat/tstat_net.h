#pragma once
// Thermostats of the network.
//
// Each thermostat announces the mDNS service _copernitherm._tcp with the name of its room, its model and
// version (ESPHome does it, from the YAML). Settings -> Network searches for the others only while it is
// open, in the web server task:
//   GET /network.json[?scan=1]       scan=1 starts a search of SEARCH_MS
//
// The parts without ESPHome are tested on the PC (net_test.cpp).
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#ifdef USE_WEBSERVER
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/components/wifi/wifi_component.h"
#ifdef USE_MDNS
#include <mdns.h>
#endif
#endif

namespace tstat {

static constexpr uint32_t NET_SEARCH_MS = 3000;           // one mDNS search
static constexpr int NET_MAX_PEERS = 24;              // other thermostats listed, this one apart

inline std::string net_json_str(const std::string &s) {
  std::string out = "\"";
  for (const char ch : s) {
    const unsigned char c = (unsigned char) ch;
    if (c == '"' || c == '\\') {
      out += '\\';
      out += ch;
    } else if (c < 0x20) {
      char buf[8];
      snprintf(buf, sizeof(buf), "\\u%04x", c);
      out += buf;
    } else {
      out += ch;
    }
  }
  return out + "\"";
}

struct NetPeer {
  std::string name;     // room (Settings -> System -> Name), may be empty
  std::string host;     // mDNS host name = device name
  std::string ip;
  std::string model;    // e.g. thermostat-shelly1g4
  std::string version;
  bool self = false;
};

inline std::string net_lower(std::string s) {
  for (auto &c : s) c = (char) std::tolower((unsigned char) c);
  return s;
}

// this thermostat first, then the others by name (the host name when there is none), each host once
inline std::vector<NetPeer> net_merge(const NetPeer &self, const std::vector<NetPeer> &found) {
  std::vector<NetPeer> out;
  out.push_back(self);
  out.back().self = true;
  for (const auto &p : found) {
    if (p.host.empty() && p.ip.empty()) continue;
    bool dup = false;
    for (auto &q : out) {
      const bool same_host = !p.host.empty() && net_lower(p.host) == net_lower(q.host);
      const bool same_ip = p.host.empty() && !p.ip.empty() && p.ip == q.ip;
      if (same_host || same_ip) {
        if (!q.self) {  // a second answer may carry what the first did not
          if (q.ip.empty()) q.ip = p.ip;
          if (q.name.empty()) q.name = p.name;
          if (q.model.empty()) q.model = p.model;
          if (q.version.empty()) q.version = p.version;
        }
        dup = true;
        break;
      }
    }
    if (!dup && (int) out.size() < NET_MAX_PEERS + 1) out.push_back(p);
  }
  auto key = [](const NetPeer &p) { return net_lower(p.name.empty() ? p.host : p.name); };
  std::stable_sort(out.begin() + 1, out.end(), [&](const NetPeer &a, const NetPeer &b) { return key(a) < key(b); });
  return out;
}

inline std::string net_list_json(bool searching, const std::vector<NetPeer> &peers) {
  std::string j = std::string("{\"searching\":") + (searching ? "true" : "false") + ",\"thermostats\":[";
  for (size_t i = 0; i < peers.size(); i++) {
    const auto &p = peers[i];
    if (i) j += ",";
    j += "{\"name\":" + net_json_str(p.name) + ",\"host\":" + net_json_str(p.host) + ",\"ip\":" + net_json_str(p.ip) +
         ",\"model\":" + net_json_str(p.model) + ",\"version\":" + net_json_str(p.version) +
         ",\"self\":" + (p.self ? "true" : "false") + "}";
  }
  return j + "]}";
}

#ifdef USE_WEBSERVER
static const char *const NET_TAG = "tstat.net";

// Settings -> Network. The search runs only in the web server task, when the page asks for it: nothing is
// added to the main loop. ESPHome itself announces the _copernitherm._tcp service of this thermostat
// (mdns: services: in the YAML); the room in its TXT follows the Zone name (set_room, from its on_value).
class NetService : public esphome::web_server_idf::AsyncWebHandler {
 public:
  // at boot, from the YAML
  void set_firmware(const char *model, const char *version) {
    std::lock_guard<std::mutex> lock(mutex_);
    model_ = model;
    version_ = version;
  }

  // Zone name changed (its on_value, also when it is restored at boot), and once at boot after mDNS
  void set_room(const std::string &room) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      room_ = room;
    }
#ifdef USE_MDNS
    // At boot the restored name comes before the mDNS server and fails here: the on_boot of priority -200
    // sets it again once ESPHome has added the service. Adds the room to the TXT the first time.
    mdns_service_txt_item_set("_copernitherm", "_tcp", "room", room.c_str());
#endif
  }

  // ---- web server (its own task) --------------------------------------------------------------------
  bool canHandle(esphome::web_server_idf::AsyncWebServerRequest *request) const override {
    return request->method() == HTTP_GET && path_(request) == "/network.json";
  }

  void handleRequest(esphome::web_server_idf::AsyncWebServerRequest *request) override {
    const bool scan = request->arg("scan") == "1";
    std::string body;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      bool searching = false;
#ifdef USE_MDNS
      collect_();
      if (scan && search_ == nullptr) {
        search_ = mdns_query_async_new(nullptr, "_copernitherm", "_tcp", MDNS_TYPE_PTR, NET_SEARCH_MS,
                                        2 * NET_MAX_PEERS, nullptr);  // the same host may answer twice (IPv4, IPv6)
        if (search_ == nullptr) ESP_LOGD(NET_TAG, "mDNS search not started");
      }
      searching = search_ != nullptr;
#else
      (void) scan;
#endif
      body = net_list_json(searching, net_merge(self_(), peers_));
    }
    auto *r = request->beginResponse(200, "application/json", body);
    r->addHeader("Cache-Control", "no-store");
    request->send(r);
  }

 protected:
  static std::string path_(esphome::web_server_idf::AsyncWebServerRequest *request) {
    char buf[esphome::web_server_idf::AsyncWebServerRequest::URL_BUF_SIZE];
    auto url = request->url_to(buf);
    return std::string(url.c_str(), url.size());
  }
  static std::string ip_() {  // esp_netif, safe from this task
    auto *wifi = esphome::wifi::global_wifi_component;
    if (wifi == nullptr || !wifi->is_connected()) return "";
    for (const auto &a : wifi->get_ip_addresses()) {
      if (a.is_set() && a.is_ip4()) {
        char buf[esphome::network::IP_ADDRESS_BUFFER_SIZE];
        a.str_to(buf);
        return buf;
      }
    }
    return "";
  }
  NetPeer self_() const {  // mutex held
    NetPeer s;
    s.name = room_;
    s.host = esphome::App.get_name();
    s.ip = ip_();
    s.model = model_;
    s.version = version_;
    return s;
  }

#ifdef USE_MDNS
  // the answers of the last search, once it has ended (mutex held); a search left by the page is collected
  // at the next request, and at most one exists
  void collect_() {
    if (search_ == nullptr) return;
    mdns_result_t *res = nullptr;
    uint8_t n = 0;
    if (!mdns_query_async_get_results(search_, 0, &res, &n)) return;  // still running
    std::vector<NetPeer> found;
    for (mdns_result_t *r = res; r != nullptr; r = r->next) {
      NetPeer p;
      if (r->hostname != nullptr) {
        p.host = r->hostname;
      } else if (r->instance_name != nullptr) {
        p.host = r->instance_name;  // ESPHome uses the device name for both
      }
      for (mdns_ip_addr_t *a = r->addr; a != nullptr; a = a->next) {
        if (a->addr.type == ESP_IPADDR_TYPE_V4) {
          char buf[16];
          snprintf(buf, sizeof(buf), IPSTR, IP2STR(&a->addr.u_addr.ip4));
          p.ip = buf;
          break;
        }
      }
      for (size_t i = 0; i < r->txt_count; i++) {
        const char *k = r->txt[i].key, *v = r->txt[i].value != nullptr ? r->txt[i].value : "";
        if (k == nullptr) continue;
        if (strcmp(k, "room") == 0) p.name = v;
        else if (strcmp(k, "model") == 0) p.model = v;
        else if (strcmp(k, "version") == 0) p.version = v;
      }
      found.push_back(p);
    }
    if (res != nullptr) mdns_query_results_free(res);
    mdns_query_async_delete(search_);
    search_ = nullptr;
    peers_ = found;
    ESP_LOGD(NET_TAG, "Thermostats found on the network: %u", (unsigned) found.size());
  }
  mdns_search_once_t *search_ = nullptr;
#endif

  mutable std::mutex mutex_;
  std::string room_, model_, version_;
  std::vector<NetPeer> peers_;
};

inline NetService &net() {
  static NetService n;
  return n;
}
// at boot, right after the login (tstat::web_gate_install), before the web server
inline void net_install() { esphome::web_server_base::global_web_server_base->add_handler_without_auth(&net()); }
#else
// tests on the PC
struct NetService {
  void set_firmware(const char *, const char *) {}
  void set_room(const std::string &) {}
};
inline NetService &net() {
  static NetService n;
  return n;
}
inline void net_install() {}
#endif

}  // namespace tstat
