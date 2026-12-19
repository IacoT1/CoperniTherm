// Host test of the zone control (tstat_zones.h with the Controller of tstat_core.h)
// and of the web login (tstat_login.h). The clock is simulated.
#include <unistd.h>
#include <cstdarg>

#include "esphome_api.h"
#include "esphome/core/log.h"
#include "tstat_login.h"
#include "tstat_zones.h"

using namespace esphome;
using namespace tstat;

static uint32_t g_now = 1000;
static std::string g_name = "boiler";
static std::vector<std::string> g_log;
const std::string &Application::get_name() const { return g_name; }
Application esphome::App;
uint32_t esphome::millis() { return g_now; }
void esphome::esp_log_printf_(int, const char *, int, const char *fmt, ...) {
  char b[256];
  va_list a;
  va_start(a, fmt);
  vsnprintf(b, sizeof(b), fmt, a);
  va_end(a);
  g_log.push_back(b);
}
BaseType_t xTaskCreate(TaskFunction_t, const char *, uint32_t, void *, unsigned, TaskHandle_t *) { return pdPASS; }
void vTaskDelete(TaskHandle_t) {}
esp_err_t esp_crt_bundle_attach(void *) { return 0; }
esp_mqtt_client_handle_t esp_mqtt_client_init(const esp_mqtt_client_config_t *) { return nullptr; }
esp_err_t esp_mqtt_client_register_event(esp_mqtt_client_handle_t, esp_mqtt_event_id_t, esp_event_handler_t, void *) { return 0; }
esp_err_t esp_mqtt_client_start(esp_mqtt_client_handle_t) { return 0; }
esp_err_t esp_mqtt_client_stop(esp_mqtt_client_handle_t) { return 0; }
esp_err_t esp_mqtt_client_destroy(esp_mqtt_client_handle_t) { return 0; }
int esp_mqtt_client_subscribe(esp_mqtt_client_handle_t, const char *, int) { return 0; }
int esp_mqtt_client_publish(esp_mqtt_client_handle_t, const char *, const char *, int, int, int) { return 0; }

static int failures = 0;
#define CHECK(cond, ...)              \
  do {                                \
    if (!(cond)) {                    \
      printf("  FAIL: " __VA_ARGS__); \
      printf("\n");                   \
      failures++;                     \
    }                                 \
  } while (0)

static bool logged(const std::string &t) {
  for (const auto &l : g_log)
    if (l.find(t) != std::string::npos) return true;
  return false;
}

// The boiler thermostat: one step per second, as in the YAML control loop.
struct Boiler {
  Controller c;
  Zones z;
  Settings s;
  ZoneCall call;
  uint32_t valve_ms = 180000;
  float temp = NAN;
  Boiler() {
    s.enabled = true;
    s.zones = true;
    s.own_room = false;
    s.min_on_ms = s.min_off_ms = 60000;
    c.begin(g_now);
  }
  void step() {
    z.update(g_now, valve_ms);
    call = z.evaluate(s.dir == DIR_COOL, c.active());
    s.zone_demand = call.want;
    s.zone_pending = call.pending;
    s.zone_output = call.output;
    c.tick(g_now, temp, s);
    g_now += 1000;
  }
  // `seconds` steps, with the messages of the zones every 30 s
  template<typename F> void run(int seconds, F &&messages) {
    for (int i = 0; i < seconds; i++) {
      if (i % 30 == 0) messages();
      step();
    }
  }
  void say(const char *id, bool demand, float out = 100, bool cool = false) {
    z.message(id, zone_message(id, demand, out / 100.0f, cool, 20.0f, 21.0f), g_now);
  }
};

int main() {
  printf("1) message and topic\n");
  {
    const std::string m = zone_message("Living room", true, 0.42f, false, 20.4f, 21.0f);
    CHECK(m == "{\"name\":\"Living room\",\"demand\":\"ON\",\"output\":42.0,\"mode\":\"heat\",\"temperature\":20.40,\"setpoint\":21.0}",
          "message: %s", m.c_str());
    CHECK(zone_message("x", false, 0, true, NAN, 21).find("\"temperature\":null") != std::string::npos, "no temperature = null");
    CHECK(zone_topic("copernitherm/thermostat-m5-d4e5f6") == "copernitherm/thermostat-m5-d4e5f6/zone" && zone_topic("a/b/c") == "a/b/c/zone", "topic");
    CHECK(zone_device("copernitherm/abc/zone") == "abc" && zone_device("level1/level2/level3/zone") == "level3" && zone_device("test1/zone") == "test1" &&
              zone_device("copernitherm//zone").empty() && zone_device("copernitherm/abc/state").empty() && zone_device("/zone").empty(),
          "last level of the prefix from the topic");
    CHECK(zone_filter("copernitherm") == "copernitherm/+/zone" && zone_filter("level1/level2/level3") == "level1/level2/level3/+/zone" &&
              zone_filter("test1") == "test1/+/zone" && zone_filter("") == "+/zone", "topics heard by the boiler");
    auto hears = [](const char *boiler, const char *room) { return topic_matches(zone_filter(boiler), zone_topic(std::string(room) + "/abc")); };
    CHECK(hears("copernitherm", "copernitherm") && hears("test1", "test1") && hears("level1/level2/level3", "level1/level2/level3"), "same prefix: heard");
    CHECK(!hears("smart/copernitherm", "test1") && !hears("test2", "test1") && !hears("home", "copernitherm") && !hears("building/flat2", "building/flat1") &&
              !hears("home", "home/floor1") && !hears("home/floor1", "home"), "another prefix: not heard");
    CHECK(zone_name("  Bagno | 1; ", "x") == "Bagno  1" && zone_name(" ; ", "id") == "id", "name without separators");
    const std::string cut = zone_name(std::string(31, 'a') + "\xC3\xA0 etc", "x");
    CHECK(cut == std::string(31, 'a'), "long name cut before the accented letter (%u bytes)", (unsigned) cut.size());
  }

  printf("2) when a room thermostat sends its message\n");
  {
    ZoneLink l;
    uint32_t t = 5000;
    CHECK(l.step(t, true, false, true) == ZoneLink::NONE, "not connected");
    CHECK(l.step(t, true, true, false) == ZoneLink::SEND, "first message at the connection");
    CHECK(l.step(t += 1000, true, true, false) == ZoneLink::NONE, "nothing new");
    CHECK(l.step(t += 1000, true, true, true) == ZoneLink::SEND, "request changed: at once");
    int sent = 0;
    for (int i = 0; i < 300; i++) sent += l.step(t += 1000, true, true, true) == ZoneLink::SEND;
    CHECK(sent == 10, "every 30 s: %d messages in 5 minutes", sent);
    l.refresh();
    CHECK(l.step(t += 1000, true, true, true) == ZoneLink::SEND && l.step(t += 1000, true, true, true) == ZoneLink::NONE, "refresh");
    l.step(t, true, false, true);
    CHECK(l.step(t += 1000, true, true, true) == ZoneLink::SEND, "again at the reconnection");
    CHECK(l.step(t += 1000, false, true, true) == ZoneLink::LEAVE && l.step(t += 1000, false, true, true) == ZoneLink::NONE,
          "switched off: one farewell message");
    CHECK(l.moved("a/b/zone").empty() && l.moved("a/b/zone").empty(), "same topic: nothing to say on another one");
    CHECK(l.moved("a/c/zone") == "a/b/zone" && l.moved("a/c/zone").empty(), "prefix changed: farewell on the old topic, once");
  }

  printf("2b) the boiler changes its prefix\n");
  {
    Zones z;
    z.listen("home/+/zone");
    z.message("bath", zone_message("Bath", true, 1, false, 20, 21), 1000);
    z.listen("home/+/zone");
    CHECK(z.size() == 1, "same topics: the list stays");
    z.take_changed();
    z.listen("smart/+/zone");
    CHECK(z.size() == 0 && z.take_changed() && !z.evaluate(false, true).want, "other topics: list cleared, no heat asked");
  }

  printf("3) the boiler follows the zones, without a sensor of its own\n");
  {
    Boiler b;
    b.run(120, [&] { b.say("living", false, 0); b.say("bath", false, 0); });
    CHECK(!b.c.relay() && b.c.status() == ST_IDLE && !b.c.fault(), "nobody asks: off, and no sensor fault (%s)", status_text(b.c.status()));
    CHECK(std::isnan(b.c.pid_output()), "no PID of its own");
    b.say("living", true, 40);
    int wait = 0;
    while (!b.c.relay() && wait < 1000) {
      if (wait % 30 == 0) { b.say("living", true, 40); b.say("bath", false, 0); }
      if (wait == 60) CHECK(b.c.status() == ST_VALVES, "status while the valve opens: %s", status_text(b.c.status()));
      b.step();
      wait++;
    }
    CHECK(wait >= 180 && wait <= 182, "boiler on after the valve opening time (%d s)", wait);
    CHECK(b.c.status() == ST_HEATING, "heating");
    b.run(300, [&] { b.say("living", true, 40); b.say("bath", false, 0); });
    CHECK(b.c.relay(), "on while a zone asks");
    b.say("living", false, 0);
    b.step();
    CHECK(!b.c.relay(), "off as soon as nobody asks");
  }

  printf("4) from one zone to another: the boiler does not stop and start\n");
  {
    Boiler b;
    b.run(400, [&] { b.say("a", true); b.say("b", false); });
    CHECK(b.c.relay(), "zone a: on");
    int off = 0;
    b.say("b", true);
    b.say("a", false);
    for (int i = 0; i < 300; i++) {
      if (i % 30 == 0) { b.say("a", false); b.say("b", true); }
      b.step();
      off += !b.c.relay();
    }
    CHECK(off == 0, "it stayed on while the valve of b was opening (%d s off)", off);
  }

  printf("5) minimum times protect the boiler\n");
  {
    Boiler b;
    b.valve_ms = 0;
    b.s.min_on_ms = 300000;
    b.run(70, [&] { b.say("a", true); });
    CHECK(b.c.relay(), "on");
    b.run(200, [&] { b.say("a", false); });
    CHECK(b.c.relay(), "minimum on time respected");
    b.run(100, [&] { b.say("a", false); });
    CHECK(!b.c.relay(), "then off");
  }

  printf("6) faults\n");
  {
    Boiler b;
    b.run(400, [&] { b.say("a", true); });
    CHECK(b.c.relay(), "on");
    int s = 0;  // network or MQTT server down: no more messages
    while (b.c.relay() && s < 1000) { b.step(); s++; }
    CHECK(s >= 90 && s <= 121, "silent zone: boiler off after %d s (2 minutes from the last message)", s);
    CHECK(b.z.size() == 1 && b.call.lost == 1 && b.call.calling == 0, "the zone is shown as lost");
    CHECK(logged("lost: no message for 120 s"), "logged");
    b.say("a", true);
    b.step();
    CHECK(!b.c.relay() && b.c.status() == ST_VALVES, "back: waits for the valve again");
    b.run(300, [&] { b.say("a", true); });
    CHECK(b.c.relay(), "then on");
    b.z.message("a", "", g_now);
    b.step();
    CHECK(!b.c.relay() && b.z.size() == 0, "zone removed: off at once");
    // the boiler thermostat restarts while a zone is asking
    Boiler r;
    r.step();
    CHECK(!r.c.relay(), "relay off at boot");
    r.run(240, [&] { r.say("a", true); });
    CHECK(r.c.relay(), "on again with the messages of the zones");
    r.s.enabled = false;
    r.step();
    CHECK(!r.c.relay() && r.c.status() == ST_OFF, "thermostat of the boiler off: no heat for anybody");
    r.s.enabled = true;
    r.s.inhibit = true;
    r.run(100, [&] { r.say("a", true); });
    CHECK(!r.c.relay() && r.c.status() == ST_OVERHEAT, "overheat protection wins");
    // messages that are not zones
    const size_t n = r.z.size();
    r.z.message("x", "hello", g_now);
    r.z.message("x", "{\"temperature\":20}", g_now);
    r.z.message("x", "{\"demand\":\"maybe\"}", g_now);
    CHECK(r.z.size() == n && logged("Message of zone 'x' not valid"), "invalid messages refused");
  }

  printf("7) own room besides the zones\n");
  {
    Boiler b;
    b.s.own_room = true;
    b.s.setpoint = 20;
    b.temp = 19.0f;  // hysteresis: asks for heat
    b.run(130, [&] { b.say("a", false); });
    CHECK(b.c.relay() && b.c.status() == ST_HEATING, "own room asks: on, no valve to wait for");
    b.temp = 21.0f;
    b.run(5, [&] { b.say("a", false); });
    CHECK(!b.c.relay(), "own room warm: off");
    b.run(300, [&] { b.say("a", true); });
    CHECK(b.c.relay(), "zone asks: on");
    b.temp = NAN;  // own sensor lost
    b.run(60, [&] { b.say("a", true); });
    CHECK(b.c.relay() && b.c.fault() && b.c.status() == ST_HEATING, "own sensor fault: the zones go on, the fault is shown");
    b.say("a", false);
    b.step();
    CHECK(!b.c.relay() && b.c.status() == ST_FAULT, "no zone left: off and sensor fault");
  }

  printf("8) heating and cooling\n");
  {
    Boiler b;
    b.valve_ms = 0;
    b.run(100, [&] { b.say("a", true, 100, true); });
    CHECK(!b.c.relay() && b.call.calling == 0, "a zone in Cooling does not start the heating");
    CHECK(b.z.list(g_now, false).find("a|mode|") == 0, "shown as another mode: %s", b.z.list(g_now, false).c_str());
    b.s.dir = DIR_COOL;
    b.run(100, [&] { b.say("a", true, 100, true); });
    CHECK(b.c.relay() && b.c.status() == ST_COOLING, "both in Cooling: on");
  }

  printf("9) OpenTherm: the flow follows the most demanding zone\n");
  {
    Boiler b;
    b.valve_ms = 0;
    b.s.opentherm = true;
    CHECK(b.c.flow_setpoint(30, 60) == 0, "no request: 0");
    b.run(100, [&] { b.say("a", true, 20); b.say("b", true, 60); b.say("c", false, 90); });
    CHECK(std::fabs(b.c.flow_setpoint(30, 60) - 48.0f) < 0.01f, "60 %% of 30..60 = 48 (%.1f)", b.c.flow_setpoint(30, 60));
    b.run(40, [&] { b.say("a", true, 20); b.say("b", false, 0); });
    CHECK(std::fabs(b.c.flow_setpoint(30, 60) - 36.0f) < 0.01f, "20 %% = 36 (%.1f)", b.c.flow_setpoint(30, 60));
    b.run(40, [&] { b.say("a", false, 0); });
    CHECK(b.c.flow_setpoint(30, 60) == 0, "nobody asks: 0");
    // own room too, with a relay threshold: it applies to the own room, a zone always counts
    b.s.own_room = true;
    b.s.setpoint = 20;
    b.s.kp = 1;
    b.s.ki = 0;
    b.s.relay_threshold = 30;
    b.valve_ms = 180000;
    b.temp = 19.9f;  // 10 % of PID output
    b.run(100, [&] { b.say("a", false, 0); });
    CHECK(b.c.boiler() && !b.c.relay() && std::fabs(b.c.flow_setpoint(30, 60) - 33.0f) < 0.1f, "own room at 10 %%: the boiler heats, the relay waits for 30 %%");
    b.run(100, [&] { b.say("a", true, 20); });
    CHECK(b.c.relay() && b.call.want && std::fabs(b.c.flow_setpoint(30, 60) - 36.0f) < 0.1f, "a zone asks: relay ON, no wait because the boiler is running");
    b.s.opentherm = false;
    b.s.trv = true;
    b.run(100, [&] { b.say("a", false, 0); });
    CHECK(!b.c.active() && b.c.flow_setpoint(30, 60) == 0, "valve of the own room at 10 %%: the boiler does not start");
    b.temp = 19.6f;  // 40 %
    b.run(100, [&] { b.say("a", false, 0); });
    CHECK(b.c.relay() && std::fabs(b.c.heat_output() - 0.4f) < 0.01f, "valve at 40 %%: relay ON");
  }

  printf("10) auto-tune not with zone control\n");
  {
    Boiler b;
    b.s.own_room = true;
    const char *e = b.c.start_autotune(g_now, b.s, 0.2f, RULE_TYREUS_LUYBEN, true);
    CHECK(e != nullptr && std::string(e) == "not available with zone control", "refused");
    Controller c;
    Settings s;
    s.enabled = true;
    c.begin(g_now);
    CHECK(c.start_autotune(g_now, s, 0.2f, RULE_TYREUS_LUYBEN, true) == nullptr, "allowed without zones");
    s.zones = true;
    c.tick(g_now, 19.0f, s);
    CHECK(!c.tune.running(), "stopped when zone control is switched on");
  }

  printf("11) list, full house and texts\n");
  {
    Zones z;
    for (int i = 0; i < 32; i++) z.message("t" + std::to_string(i), zone_message("Z" + std::to_string(i), i % 2, 0.5f, false, 20, 21), g_now);
    z.message("extra", zone_message("Extra", true, 1, false, 20, 21), g_now);
    CHECK(z.size() == 32 && logged("the list is full"), "at most 32 zones");
    g_now += 121000;
    for (int i = 1; i < 32; i++) z.message("t" + std::to_string(i), zone_message("Z" + std::to_string(i), i % 2, 0.5f, false, 20, 21), g_now);
    z.update(g_now, 0);
    z.message("extra", zone_message("Extra", true, 1, false, 20, 21), g_now);
    CHECK(z.size() == 32 && z.list(g_now, false).find("Extra|on|100|20.0|21.0|0") != std::string::npos, "a lost zone gives its place");
    const size_t len = z.list(g_now, false).size();
    CHECK(len < 1200, "list of 32 zones: %u characters", (unsigned) len);
    g_now += Zones::FORGET_MS + 1000;
    z.update(g_now, 0);
    CHECK(z.size() == 0, "lost zones forgotten after a day");
    ZoneCall c;
    CHECK(zone_status(false, true, c) == "Off" && zone_status(true, true, c) == "No zones yet" &&
              zone_status(true, false, c) == "MQTT not connected: no data from the zones", "status without zones");
    c.total = 5; c.calling = 2; c.lost = 1; c.pending = true;
    CHECK(zone_status(true, true, c) == "Zones asking for heat: 2 of 5, waiting for the valves, 1 without data", "status: %s",
          zone_status(true, true, c).c_str());
  }

  printf("12) without zone control nothing changes\n");
  {
    Controller c;
    Settings s;
    s.enabled = true;
    s.min_on_ms = s.min_off_ms = 0;
    s.zone_demand = true;  // ignored
    s.zone_output = 1;
    c.begin(g_now);
    c.tick(g_now += 1000, 25.0f, s);
    CHECK(!c.relay() && c.status() == ST_IDLE, "warm room: off");
    c.tick(g_now += 30000, NAN, s);
    CHECK(!c.relay() && c.status() == ST_FAULT, "no temperature: fault");
  }

  printf("13) web login\n");
  {
    WebLogin w;
    CHECK(!w.active() && std::string(w.username()).empty() && w.status() == "Off", "off by default");
    w.set("", "secret 1!");
    CHECK(w.active() && std::string(w.username()) == "admin" && std::string(w.password()) == "secret 1!" &&
              w.status() == "On, username admin", "password only: username admin");
    const char *old = w.username();
    w.set("luke", "x\"y:z");
    CHECK(std::string(w.username()) == "luke" && std::string(w.password()) == "x\"y:z" && std::string(old) == "admin",
          "changed, the previous texts still readable");
    w.set("luke", "");
    CHECK(!w.active() && std::string(w.username()).empty() && std::string(w.password()).empty(), "empty password: off");
    for (const char *bad : {"a\"b", "a:b", "a\\b", "a,b", "caff\xC3\xA8", "a\tb"}) {
      w.set(bad, "pw");
      CHECK(!w.active() && std::string(w.username()).empty() && w.status().find("Off: ") == 0, "username '%s' refused", bad);
    }
    w.set("admin", "caff\xC3\xA8");
    CHECK(!w.active(), "accented password refused");
    w.set(std::string(64, 'u'), std::string(64, 'p'));
    CHECK(w.active() && strlen(w.username()) == 64 && strlen(w.password()) == 64, "64 characters");
    w.set(std::string(65, 'u'), "p");
    CHECK(!w.active(), "too long: refused");
  }

  printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
  return failures ? 1 : 0;
}
