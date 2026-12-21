#include <unistd.h>
// Functional host test of tstat_mqtt.h with a fake esp-mqtt client.
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdarg>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>

#include "esphome_api.h"
#include "esphome/core/log.h"
#include "tstat_core.h"
#include "tstat_mqtt.h"

using namespace esphome;

// ------------------------------------------------------------ fake runtime
static std::string g_name = "smart-thermostat-abc123";
const std::string &Application::get_name() const { return g_name; }
Application esphome::App;
uint32_t esphome::millis() {
  static auto t0 = std::chrono::steady_clock::now();
  return (uint32_t) std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
}
static std::mutex g_log_mtx;
static std::string g_cleaned_log;  // last message about the old retained messages
void esphome::esp_log_printf_(int, const char *tag, int, const char *fmt, ...) {
  char buf[512];
  va_list a;
  va_start(a, fmt);
  vsnprintf(buf, sizeof(buf), fmt, a);
  va_end(a);
  printf("    [%s] %s\n", tag, buf);
  std::lock_guard<std::mutex> l(g_log_mtx);
  if (strstr(buf, "Old retained") != nullptr) g_cleaned_log = buf;
}
BaseType_t xTaskCreate(TaskFunction_t fn, const char *, uint32_t, void *arg, unsigned, TaskHandle_t *) {
  std::thread(fn, arg).detach();
  return pdPASS;
}
void vTaskDelete(TaskHandle_t) {}
esp_err_t esp_crt_bundle_attach(void *) { return 0; }

struct esp_mqtt_client {
  std::string host, user, pass, client_id, lwt_topic, lwt_msg;
  int lwt_retain = -1;
  uint32_t port;
  esp_mqtt_transport_t transport;
  const char *cert;
  bool bundle, skip_cn;
  esp_event_handler_t handler = nullptr;
  void *arg = nullptr;
  bool running = false;
  std::vector<std::string> subs;
};
static std::mutex g_mtx;
static std::vector<std::pair<std::string, std::string>> g_pub;  // topic, payload
static std::vector<int> g_ret;                                   // retain flag of each g_pub entry
static std::atomic<int> g_pub_delay_ms{0};                       // simulated slow network
static std::vector<int> g_qos;                                   // QoS of each g_pub entry
static std::atomic<int> g_alive{0};
static esp_mqtt_client *g_last = nullptr;

static void fire(esp_mqtt_client *c, esp_mqtt_event_id_t id, esp_mqtt_event_t *ev = nullptr) {
  esp_mqtt_event_t e{};
  if (!ev) ev = &e;
  ev->client = c;
  ev->event_id = id;
  c->handler(c->arg, "MQTT", id, ev);
}
esp_mqtt_client_handle_t esp_mqtt_client_init(const esp_mqtt_client_config_t *cfg) {
  auto *c = new esp_mqtt_client();
  c->host = cfg->broker.address.hostname ? cfg->broker.address.hostname : "";
  c->port = cfg->broker.address.port;
  c->transport = cfg->broker.address.transport;
  c->cert = cfg->broker.verification.certificate;
  c->bundle = cfg->broker.verification.crt_bundle_attach != nullptr;
  c->skip_cn = cfg->broker.verification.skip_cert_common_name_check;
  c->user = cfg->credentials.username ? cfg->credentials.username : "";
  c->pass = cfg->credentials.authentication.password ? cfg->credentials.authentication.password : "";
  c->client_id = cfg->credentials.client_id ? cfg->credentials.client_id : "";
  c->lwt_topic = cfg->session.last_will.topic ? cfg->session.last_will.topic : "";
  c->lwt_msg = cfg->session.last_will.msg ? std::string(cfg->session.last_will.msg, cfg->session.last_will.msg_len) : "";
  c->lwt_retain = cfg->session.last_will.retain;
  g_alive++;
  g_last = c;
  return c;
}
esp_err_t esp_mqtt_client_register_event(esp_mqtt_client_handle_t c, esp_mqtt_event_id_t, esp_event_handler_t h, void *arg) {
  c->handler = h;
  c->arg = arg;
  return ESP_OK;
}
esp_err_t esp_mqtt_client_start(esp_mqtt_client_handle_t c) {
  c->running = true;
  fire(c, MQTT_EVENT_BEFORE_CONNECT);
  fire(c, MQTT_EVENT_CONNECTED);
  return ESP_OK;
}
esp_err_t esp_mqtt_client_stop(esp_mqtt_client_handle_t c) {
  if (c->running) fire(c, MQTT_EVENT_DISCONNECTED);
  c->running = false;
  return ESP_OK;
}
esp_err_t esp_mqtt_client_destroy(esp_mqtt_client_handle_t c) {
  if (g_last == c) g_last = nullptr;
  delete c;
  g_alive--;
  return ESP_OK;
}
int esp_mqtt_client_subscribe(esp_mqtt_client_handle_t c, const char *t, int) {
  std::lock_guard<std::mutex> l(g_mtx);
  c->subs.push_back(t);
  return 1;
}
int esp_mqtt_client_unsubscribe(esp_mqtt_client_handle_t c, const char *t) {
  std::lock_guard<std::mutex> l(g_mtx);
  c->subs.erase(std::remove(c->subs.begin(), c->subs.end(), std::string(t)), c->subs.end());
  return 1;
}
int esp_mqtt_client_publish(esp_mqtt_client_handle_t, const char *t, const char *d, int len, int q, int r) {
  if (g_pub_delay_ms.load()) std::this_thread::sleep_for(std::chrono::milliseconds(g_pub_delay_ms.load()));
  std::lock_guard<std::mutex> l(g_mtx);
  g_pub.emplace_back(t, len ? std::string(d, len) : std::string(d));
  g_ret.push_back(r);
  g_qos.push_back(q);
  return 1;
}
int esp_mqtt_client_enqueue(esp_mqtt_client_handle_t c, const char *t, const char *d, int len, int q, int r, bool) {
  return esp_mqtt_client_publish(c, t, d, len, q, r);
}
static void inject(const std::string &topic, const std::string &payload, size_t chunk = 0, bool retain = false) {
  if (chunk == 0) chunk = payload.size() ? payload.size() : 1;
  for (size_t off = 0; off < std::max<size_t>(payload.size(), 1); off += chunk) {
    esp_mqtt_event_t ev{};
    std::string part = payload.substr(off, chunk);
    ev.topic = off == 0 ? (char *) topic.c_str() : nullptr;
    ev.topic_len = off == 0 ? (int) topic.size() : 0;
    ev.data = (char *) part.data();
    ev.data_len = (int) part.size();
    ev.total_data_len = (int) payload.size();
    ev.current_data_offset = (int) off;
    ev.retain = retain;
    fire(g_last, MQTT_EVENT_DATA, &ev);
  }
}

// --------------------------------------------------------------- the test
static int failures = 0;
#define CHECK(c, msg)                         \
  do {                                        \
    if (!(c)) {                               \
      printf("  FAIL: %s (line %d)\n", msg, __LINE__); \
      failures++;                             \
    }                                         \
  } while (0)

// wait until the transmit task has sent everything
static void flush_tx(tstat::MqttBridge &m) {
  for (int i = 0; i < 200 && !m.tx_idle(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(2));
}

static void settle(tstat::MqttBridge &m) {
  for (int i = 0; i < 100; i++) {
    m.loop();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}

int main() {
  using namespace tstat;
  auto &m = mqtt();

  printf("1) configured before network\n");
  MqttSettings s;
  s.enabled = true;
  s.host = " mqtt://10.0.0.5:1884/ ";
  s.username = "user";
  s.password = "secret";
  s.sensor_topic = "home/room/+/sensor";
  m.configure(s);
  settle(m);
  CHECK(m.status() == "Waiting for network", "waiting for network");
  CHECK(!m.connected(), "not connected");

  printf("2) network up -> connect\n");
  m.set_network_ready(true);
  settle(m);
  CHECK(m.connected(), "connected");
  CHECK(m.take_connected_event(), "connected event");
  CHECK(!m.take_connected_event(), "connected event consumed");
  CHECK(g_last && g_last->host == "10.0.0.5" && g_last->port == 1884, "host/port parsed");
  CHECK(g_last->transport == MQTT_TRANSPORT_OVER_TCP, "plain TCP");
  CHECK(g_last->client_id == g_name, "client id = device name");
  CHECK(m.prefix() == "copernitherm/" + g_name, "auto prefix");
  {
    auto base = [](const char *prefix, const char *name) {
      MqttSettings t;
      t.prefix = prefix;
      t.topic_name = name;
      return t.effective_prefix();
    };
    CHECK(base("test1", "") == "test1/" + g_name && base("level1/level2/level3", "") == "level1/level2/level3/" + g_name, "prefix with any number of levels");
    CHECK(base("home", "boiler") == "home/boiler" && base("/home/", " boiler/ ") == "home/boiler" && base("", "boiler") == "copernitherm/boiler", "prefix and name");
    CHECK(base("/", "boiler") == "boiler" && base("home", "a/b+c#") == "home/a-b-c-", "no prefix; name on one level");
    // after the update the topics must be the ones of before, whatever was set
    auto same = [&](int version, bool mqtt, const char *old, const std::string &before) {
      const TopicSettings t = split_topic(version, mqtt, old, g_name);
      return base(t.prefix.c_str(), t.name.c_str()) == before;
    };
    CHECK(same(0, true, "", "thermostat/" + g_name), "update, empty prefix and MQTT in use: thermostat/<device>");
    CHECK(same(0, false, "", "copernitherm/" + g_name) && same(1, true, "", "copernitherm/" + g_name), "new installation: copernitherm/<device>");
    for (int v : {0, 1})
      for (bool on : {true, false})
        CHECK(same(v, on, "home/smart-thermostat", "home/smart-thermostat") && same(v, on, "a/b/c", "a/b/c") && same(v, on, "/a/b/", "a/b") &&
                  same(v, on, "test1", "test1") && same(v, on, ("thermostat/" + g_name).c_str(), "thermostat/" + g_name), "update: same topics as before");
    const TopicSettings t = split_topic(0, true, "home/smart-thermostat", g_name);
    CHECK(t.prefix == "home" && t.name == "smart-thermostat", "prefix and name");
    CHECK(split_topic(1, true, "thermostat/" + g_name, g_name).name.empty(), "the device name stays automatic");
  }
  CHECK(g_last->lwt_topic == m.prefix() + "/status", "LWT topic");
  CHECK(g_last->lwt_msg == "{\"status\":\"offline\"}", "LWT payload is a JSON object");
  CHECK(g_last->subs.size() == 3 + 18 && g_last->subs[0] == m.prefix() + "/set/#" && g_last->subs[1] == m.prefix() + "/+/set",
        "subscriptions");
  CHECK(m.status().rfind("Connected", 0) == 0, "status connected");

  printf("3) publish + incoming messages\n");
  g_pub.clear();
  CHECK(m.publish("temperature", "21.50"), "publish ok");
  flush_tx(m);
  CHECK(g_pub.size() == 1 && g_pub[0].first == m.prefix() + "/temperature", "publish topic");
  inject(m.prefix() + "/set/setpoint", "21.5");
  inject(m.prefix() + "/set", "{\"mode\":\"cool\"}");
  inject("home/room/kitchen/sensor", "{\"temperature\": 22.25, \"humidity\": 40}", 7);  // fragmented
  inject(m.prefix() + "/state", "ignored");
  inject(m.prefix() + "/mode/set", "{\"mode\":\"cool\"}");
  inject(m.prefix() + "/mode", "{\"mode\":\"heat\"}");  // own state topic: never a command
  std::vector<std::pair<std::string, std::string>> got;
  m.drain([&](const std::string &t, const std::string &p) { got.emplace_back(t, p); });
  CHECK(got.size() == 4, "4 messages drained, the own state topics are not among them");
  std::string key;
  CHECK(got.size() > 0 && m.command_key(got[0].first, key) && key == "setpoint" && got[0].second == "21.5", "set/setpoint");
  CHECK(got.size() > 1 && m.command_key(got[1].first, key) && key.empty(), "bulk set");
  CHECK(got.size() > 2 && m.is_sensor_topic(got[2].first) && got[2].second == "{\"temperature\": 22.25, \"humidity\": 40}",
        "fragmented sensor payload reassembled");
  CHECK(got.size() > 3 && m.command_key(got[3].first, key) && key == "mode", "<base>/mode/set accepted");
  CHECK(!m.command_key(m.prefix() + "/mode", key), "<base>/mode (state topic) is not a command");
  CHECK(!m.command_key(m.prefix() + "/a/b/set", key), "nested key rejected");

  printf("4) change prefix + TLS -> reconnect\n");
  g_pub.clear();
  const std::string old_prefix = m.prefix();
  s.prefix = "/house/";
  s.topic_name = "thermo1";
  s.security = SEC_TLS_BUNDLE;
  s.verify_host = false;
  m.configure(s);
  settle(m);
  CHECK(m.connected(), "reconnected");
  CHECK(m.prefix() == "house/thermo1", "new prefix (slashes stripped)");
  CHECK(g_last && g_last->transport == MQTT_TRANSPORT_OVER_SSL && g_last->bundle && g_last->skip_cn, "TLS bundle config");
  bool offline = false;
  for (auto &p : g_pub)
    if (p.first == old_prefix + "/status" && p.second == "{\"status\":\"offline\"}") offline = true;
  CHECK(offline, "offline published on old prefix before reconnect");
  CHECK(g_alive == 1, "exactly one client alive");

  printf("5) custom CA without certificate -> error\n");
  s.security = SEC_TLS_CUSTOM_CA;
  m.configure(s);
  settle(m);
  CHECK(!m.connected() && m.status().rfind("Error: no custom CA", 0) == 0, "custom CA error");
  CHECK(g_alive == 0, "client stopped");

  printf("6) disable\n");
  s.security = SEC_NONE;
  m.configure(s);
  settle(m);
  CHECK(m.connected(), "back online");
  s.enabled = false;
  m.configure(s);
  settle(m);
  CHECK(!m.connected() && m.status() == "Disabled" && g_alive == 0, "disabled");
  CHECK(!m.publish("x", "y"), "no publish when disabled");

  printf("6b) nothing retained; old retained messages deleted\n");
  {
    MqttSettings r;
    r.enabled = true;
    r.host = "10.0.0.7";
    r.prefix = "home";
    r.topic_name = "smart-thermostat";
    r.sensor_topic = "home/room";
    m.configure(r);
    settle(m);
    CHECK(m.connected() && g_last && g_last->lwt_retain == 0, "last will not retained");
    auto subscribed = [](const std::string &t) {
      std::lock_guard<std::mutex> l(g_mtx);
      return std::find(g_last->subs.begin(), g_last->subs.end(), t) != g_last->subs.end();
    };
    const char *old[] = {"status", "state", "config", "schedule", "temperature", "humidity", "pressure", "setpoint", "relay", "profile",
                         "opentherm", "enabled", "mode", "algorithm", "status_text", "source", "fault", "pid_output"};
    for (const char *k : old) CHECK(subscribed(std::string("home/smart-thermostat/") + k), k);
    size_t wild = 0;
    for (auto &t : g_last->subs) wild += t.find_first_of("+#") != std::string::npos;
    CHECK(wild == 2, "wildcards only for the commands");
    {
      std::lock_guard<std::mutex> l(g_mtx);
      g_pub.clear(); g_ret.clear();
    }
    // the broker delivers what it keeps on the subscribed topics, with the retain flag
    inject("home/smart-thermostat/state", "{\"temperature\":19.0,\"relay\":\"ON\"}", 9, true);  // in pieces
    inject("home/smart-thermostat/relay", "{\"relay\":\"ON\"}", 0, true);
    inject("home/smart-thermostat/relay", "{\"relay\":\"ON\"}", 0, true);
    inject("home/smart-thermostat/setpoint", "{\"setpoint\":21}");             // live message (its own)
    inject("home/smart-thermostat/fault", "", 0, true);                        // nothing to delete
    inject("home/room", "{\"temperature\":20.5}", 0, true);                    // retained message of a sensor
    inject("home/smart-thermostat/set", "{\"setpoint\":22}", 0, true);         // retained command
    m.loop();
    flush_tx(m);
    {
      std::lock_guard<std::mutex> l(g_mtx);
      CHECK(g_pub.size() == 2, "two topics deleted, once each");
      for (size_t i = 0; i < g_pub.size(); i++)
        CHECK(g_pub[i].second.empty() && g_ret[i] == 1 && (g_pub[i].first == "home/smart-thermostat/state" || g_pub[i].first == "home/smart-thermostat/relay"),
              "empty retained message on its own topic");
    }
    std::vector<std::string> in;
    m.drain([&](const std::string &t, const std::string &) { in.push_back(t); });
    CHECK(in.size() == 2 && in[0] == "home/room" && in[1] == "home/smart-thermostat/set", "sensor and command delivered, not deleted");
    CHECK(!m.take_cleaned_event(), "still listening");
    inject("home/smart-thermostat/relay", "{\"relay\":\"ON\"}", 0, true);  // delivered twice: deleted again, counted once
    for (int i = 0; i < 1100 && subscribed("home/smart-thermostat/state"); i++) {
      m.loop();
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    flush_tx(m);
    for (const char *k : old) CHECK(!subscribed(std::string("home/smart-thermostat/") + k), k);
    CHECK(subscribed("home/smart-thermostat/set/#") && subscribed("home/smart-thermostat/+/set") && subscribed("home/room"), "commands and sensor still subscribed");
    CHECK(m.take_cleaned_event() && !m.take_cleaned_event(), "everything is published again, once");
    {
      std::lock_guard<std::mutex> l(g_log_mtx);
      CHECK(g_cleaned_log.find(" 2 topics of ") != std::string::npos, "log: two topics");
    }
    g_pub.clear(); g_ret.clear();
    m.publish("state", "{\"a\":1}");
    m.publish_changed("config", "{\"b\":2}");
    m.publish_changed("mode", "{\"mode\":\"heat\"}");
    m.publish("event", "{\"e\":1}", false);
    flush_tx(m);
    CHECK(g_ret.size() == 4 && std::count(g_ret.begin(), g_ret.end(), 0) == 4, "nothing is published as retained");
    // periodic publication: the live values again, not config and schedule
    g_pub.clear();
    m.repeat_state();
    m.publish_changed("config", "{\"b\":2}");
    m.publish_changed("mode", "{\"mode\":\"heat\"}");
    flush_tx(m);
    CHECK(g_pub.size() == 1 && g_pub[0].first == "home/smart-thermostat/mode", "publish interval: live values repeated");
    // clean broker: nothing sent, nothing published again
    g_pub.clear();
    m.reconnect();
    settle(m);
    CHECK(subscribed("home/smart-thermostat/state"), "checked at every connection");
    for (int i = 0; i < 1100 && subscribed("home/smart-thermostat/state"); i++) {
      m.loop();
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    flush_tx(m);
    CHECK(!m.take_cleaned_event() && g_pub.size() == 1 && g_pub[0].second == "{\"status\":\"offline\"}" , "clean broker: nothing to delete");
    r.enabled = false;
    m.configure(r);
    settle(m);
  }

  printf("6c) transmit task: immediate, ordered, newest state wins\n");
  {
    MqttSettings r;
    r.enabled = true;
    r.host = "10.0.0.8";
    m.configure(r);
    settle(m);
    m.take_connected_event();
    flush_tx(m);
    g_pub.clear(); g_ret.clear();
    // a slow broker: the fake publish takes 20 ms, the main loop keeps queueing
    g_pub_delay_ms = 20;
    const auto t0 = std::chrono::steady_clock::now();
    m.publish("relay", "{\"relay\":\"OFF\"}");
    for (int i = 0; i < 5; i++) m.publish("state", "{\"n\":" + std::to_string(i) + "}");
    m.publish("event", "{\"event\":\"relay\",\"state\":\"ON\"}", false);
    m.publish("relay", "{\"relay\":\"ON\"}");
    m.publish("event", "{\"event\":\"relay\",\"state\":\"OFF\"}", false);
    m.publish("relay", "{\"relay\":\"OFF\"}");
    const auto queued_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    flush_tx(m);
    g_pub_delay_ms = 0;
    CHECK(queued_ms < 15, "publish() does not block the main loop");
    std::vector<std::string> relay, events, states;
    for (auto &p : g_pub) {
      if (p.first == m.prefix() + "/relay") relay.push_back(p.second);
      if (p.first == m.prefix() + "/event") events.push_back(p.second);
      if (p.first == m.prefix() + "/state") states.push_back(p.second);
    }
    CHECK(!relay.empty() && relay.back() == "{\"relay\":\"OFF\"}", "last relay value is the current one");
    CHECK(relay.size() <= 2, "older relay values still waiting were replaced");
    CHECK(events.size() == 2 && events[0].find("ON") != std::string::npos, "events kept one by one, in order");
    CHECK(!states.empty() && states.back() == "{\"n\":4}" && states.size() <= 2, "state coalesced to the newest");
    g_pub.clear(); g_ret.clear(); g_qos.clear();
    const auto t1 = std::chrono::steady_clock::now();
    m.publish("relay", "{\"relay\":\"ON\"}", true, 1);
    flush_tx(m);
    CHECK(g_qos.size() == 1 && g_qos[0] == 1, "QoS 1 passed to the client");
    const auto sent_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t1).count();
    CHECK(g_pub.size() == 1 && sent_ms < 100, "single message sent at once (no 1 s polling)");
    // single-value topics: one message per change
    g_pub.clear(); g_ret.clear(); g_qos.clear();
    m.publish_changed("relay", "{\"relay\":\"ON\"}", true, 1);   // relay switched: sent
    m.publish_changed("relay", "{\"relay\":\"ON\"}", true, 1);   // publish_state 300 ms later: skipped
    m.publish_changed("relay", "{\"relay\":\"ON\"}", true, 1);   // periodic publication: skipped
    flush_tx(m);
    CHECK(g_pub.size() == 1, "same relay value published once");
    m.publish_changed("relay", "{\"relay\":\"OFF\"}", true, 1);
    flush_tx(m);
    CHECK(g_pub.size() == 2 && g_pub[1].second == "{\"relay\":\"OFF\"}", "new value published");
    m.forget_sent();
    m.publish_changed("relay", "{\"relay\":\"OFF\"}", true, 1);
    flush_tx(m);
    CHECK(g_pub.size() == 3, "forget_sent (connection / refresh) publishes again");
    r.enabled = false;
    m.configure(r);
    settle(m);
    CHECK(!m.publish("relay", "x") && m.tx_idle(), "nothing queued when stopped");
  }

  printf("7) Ecowitt payload (GW3000)\n");
  {
    const std::string gw =
        "stationtype=GW3000A_V1.2.5&runtime=158730&heap=130060&dateutc=2026-11-22%2003%3A36%3A28&dns_err_cnt=0&cdnflg=1"
        "&tempinf=74.66&humidityin=52&baromrelin=30.059&baromabsin=27.850&winddir=4&winddir_avg10m=352&windspeedmph=1.12"
        "&temp1f=45.86&humidity1=69&temp2f=71.06&humidity2=46&temp3f=76.82&humidity3=51&temp4f=75.74&humidity4=53"
        "&temp5f=78.62&humidity5=47&temp6f=77.54&humidity6=50&temp7f=78.08&humidity7=49&temp8f=73.22&humidity8=57"
        "&batt1=0&wh85batt=3.16&freq=868M&model=GW3000A&interval=0";
    float t, h, p;
    float pa;
    CHECK(parse_ecowitt(gw, 0, t, h, p, pa) && std::fabs(t - 23.70f) < 0.01f && h == 52.0f && std::fabs(p - 1017.9f) < 0.1f &&
          std::fabs(pa - 943.1f) < 0.1f,
          "gateway: 74.66 F -> 23.70 C, 52 %, relative 30.059 inHg -> 1017.9 hPa, absolute 27.850 inHg -> 943.1 hPa");
    CHECK(parse_ecowitt(gw, 1, t, h, p, pa) && std::fabs(t - 7.70f) < 0.01f && h == 69.0f && std::fabs(pa - 943.1f) < 0.1f,
          "CH1: 45.86 F -> 7.70 C, 69 %");
    CHECK(parse_ecowitt(gw, 8, t, h, p, pa) && std::fabs(t - 22.90f) < 0.01f && h == 57.0f, "CH8: 73.22 F -> 22.90 C");
    CHECK(!parse_ecowitt(gw, 9, t, h, p, pa), "outdoor array missing (no tempf in this payload)");
    CHECK(parse_ecowitt("PASSKEY=ABC&tempf=50.0&humidity=80&baromrelin=29.92", 9, t, h, p, pa) && std::fabs(t - 10.0f) < 0.01f &&
          h == 80.0f && std::isnan(pa) && std::isnan(f_to_c(NAN)), "outdoor tempf with PASSKEY first, missing absolute pressure ok");
    CHECK(!parse_ecowitt("{\"temperature\":21}", 0, t, h, p, pa), "JSON is not Ecowitt");
    std::string v;
    CHECK(form_value(gw, "dateutc", v) && v == "2026-11-22 03:36:28", "url-decoding");
    CHECK(!form_value(gw, "temp", v) && form_value(gw, "temp1f", v) && v == "45.86", "exact key match");
  }

  printf("8) Ecowitt temperature-only sensors (WN34)\n");
  {
    const std::string gw = "PASSKEY=A&tempinf=70.0&humidityin=50&baromrelin=30.059&temp1f=68.0&humidity1=45"
                           "&tf_ch1=95.00&tf_batt1=1.44&tf_ch2=113.9&tf_batt2=1.50&tf_ch8=50.0&tf_batt8=1.46";
    float t, h, p, pa;
    CHECK(parse_ecowitt(gw, 10, t, h, p, pa) && std::fabs(t - 35.0f) < 0.01f && std::isnan(h) && std::fabs(p - 1017.9f) < 0.1f,
          "WN34 CH1: 95 F -> 35 C, no humidity, pressure of the gateway");
    CHECK(parse_ecowitt(gw, 11, t, h, p, pa) && std::fabs(t - 45.5f) < 0.01f, "WN34 CH2: 113.9 F -> 45.5 C");
    CHECK(parse_ecowitt(gw, 17, t, h, p, pa) && std::fabs(t - 10.0f) < 0.01f, "WN34 CH8");
    CHECK(!parse_ecowitt(gw, 12, t, h, p, pa), "WN34 CH3 missing");
    CHECK(parse_ecowitt(gw, 1, t, h, p, pa) && std::fabs(t - 20.0f) < 0.01f && h == 45.0f, "CH1 (WN31) is another sensor");
    CHECK(std::string(ecowitt_sensor_key(9)) == "outdoor" && std::string(ecowitt_sensor_key(10)) == "tf_ch1" &&
              std::string(ecowitt_sensor_key(17)) == "tf_ch8" && std::string(ecowitt_sensor_key(18)) == "gateway", "keys");
  }

  printf("9) messages of the zones\n");
  {
    MqttSettings s;
    s.enabled = true;
    s.host = "192.168.1.10";
    s.prefix = "home/floor1";  // same prefix = same heating system
    s.topic_name = "boiler";
    m.configure(s);
    settle(m);
    auto has = [&] { return std::find(g_last->subs.begin(), g_last->subs.end(), std::string("home/floor1/+/zone")) != g_last->subs.end(); };
    CHECK(!has() && !m.is_zone_topic("home/floor1/abc/zone"), "no subscription without zone control");
    s.zones = true;
    m.configure(s);
    settle(m);
    CHECK(has() && m.is_zone_topic("home/floor1/abc/zone") && !m.is_zone_topic("home/floor1/abc/state"), "zone control: subscribed");
    CHECK(m.prefix() == "home/floor1/boiler", "topics of the boiler");
    CHECK(!m.is_zone_topic("home/floor2/abc/zone") && !m.is_zone_topic("home/abc/zone") && !m.is_zone_topic("copernitherm/abc/zone"), "other prefixes not heard");
    s.prefix = "";
    m.configure(s);
    settle(m);
    CHECK(m.zone_filter() == "copernitherm/+/zone" && std::count(g_last->subs.begin(), g_last->subs.end(), "copernitherm/+/zone") == 1, "automatic prefix: copernitherm/+/zone");
    s.prefix = "/";
    m.configure(s);
    settle(m);
    CHECK(m.zone_filter() == "+/zone" && m.is_zone_topic("test1/zone") && !m.is_zone_topic("home/test1/zone"), "no prefix");
    s.prefix = "home/floor1";
    m.configure(s);
    settle(m);
    g_pub.clear();
    g_ret.clear();
    m.publish_topic("home/floor1/abc/zone", "{}", false);
    flush_tx(m);
    CHECK(g_pub.size() == 1 && g_pub[0].first == "home/floor1/abc/zone" && g_ret[0] == 0, "zone message: not retained");
    s.enabled = false;
    m.configure(s);
    settle(m);
    std::vector<std::pair<std::string, std::string>> kv;
    CHECK(parse_bulk_json("{\"demand\":\"ON\",\"output\":42.5,\"temperature\":null,\"ok\":true}", kv) && kv.size() == 3 &&
              kv[0].second == "ON" && kv[1].second == "42.5" && kv[2].second == "true", "JSON object (null left out)");
    CHECK(!parse_bulk_json("hello", kv) && !parse_bulk_json("{\"a\":", kv), "not JSON");
  }

  printf("10) helpers\n");
  CHECK(topic_matches("a/+/c", "a/b/c") && !topic_matches("a/+/c", "a/b/d") && topic_matches("a/#", "a/b/c"), "wildcards");
  CHECK(topic_matches("a/#", "a"), "# matches parent");
  float f;
  bool b;
  CHECK(parse_float(" 21.5 ", f) && f == 21.5f && !parse_float("abc", f) && !parse_float("1x", f), "parse_float");
  CHECK(parse_bool("ON", b) && b && parse_bool("false", b) && !b && !parse_bool("maybe", b), "parse_bool");
  CHECK(JsonOut().num("t", NAN).str("s", "a\"b").boolean("x", true).done() == "{\"t\":null,\"s\":\"a\\\"b\",\"x\":true}", "JsonOut");

  printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
  // the transmit task waits forever on its condition variable: skip static destructors
  fflush(stdout);
  _exit(failures ? 1 : 0);
}
