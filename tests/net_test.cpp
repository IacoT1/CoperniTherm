// Host test of the parts of tstat_net.h without ESPHome: the list of the thermostats of the network.
#include <cstdio>

#include "tstat_net.h"

using namespace tstat;

static int failures = 0;
#define CHECK(cond, ...)              \
  do {                                \
    if (!(cond)) {                    \
      printf("  FAIL: " __VA_ARGS__); \
      printf("\n");                   \
      failures++;                     \
    }                                 \
  } while (0)

static NetPeer peer(const char *name, const char *host, const char *ip, const char *model = "", const char *version = "") {
  NetPeer p;
  p.name = name;
  p.host = host;
  p.ip = ip;
  p.model = model;
  p.version = version;
  return p;
}

static bool has(const std::string &s, const std::string &part) { return s.find(part) != std::string::npos; }

int main() {
  // ---- JSON text
  CHECK(net_json_str("a\"b\\c") == "\"a\\\"b\\\\c\"", "quotes and backslashes");
  CHECK(net_json_str(std::string("x\ny\x01")) == "\"x\\u000ay\\u0001\"", "control characters");
  CHECK(net_json_str("Soggiorno è") == "\"Soggiorno è\"", "UTF-8 as it is");

  // ---- list of the thermostats
  {
    const NetPeer self = peer("Studio", "thermostat-m5-aa0001", "192.168.1.10", "thermostat-m5", "1.20.0");
    std::vector<NetPeer> found = {
        peer("Kitchen", "thermostat-shelly1g4-bb0002", "192.168.1.21", "thermostat-shelly1g4", "1.20.0"),
        peer("", "THERMOSTAT-M5-AA0001", "192.168.1.10"),                     // this thermostat answering its own search
        peer("Bedroom", "thermostat-shelly1g3-cc0003", ""),                    // first answer without the address...
        peer("", "thermostat-shelly1g3-cc0003", "192.168.1.33", "thermostat-shelly1g3", "1.20.0"),  // ...then with it
        peer("", "", ""),                                                     // nothing to show
        peer("", "smart-thermostat-dd0004", "192.168.1.44", "smart-thermostat", "1.19.0"),
    };
    auto l = net_merge(self, found);
    CHECK(l.size() == 4, "four thermostats: %d", (int) l.size());
    CHECK(l.size() == 4 && l[0].self && l[0].name == "Studio" && !l[1].self, "this thermostat first");
    CHECK(l.size() == 4 && l[1].name == "Bedroom" && l[1].ip == "192.168.1.33" && l[1].model == "thermostat-shelly1g3",
          "two answers of the same host merged: %s %s", l[1].name.c_str(), l[1].ip.c_str());
    CHECK(l.size() == 4 && l[2].name == "Kitchen" && l[3].host == "smart-thermostat-dd0004", "by name, the host when there is no name");
    std::vector<NetPeer> many;
    for (int i = 0; i < 40; i++) many.push_back(peer("", ("t-" + std::to_string(i)).c_str(), "10.0.0.1"));
    CHECK((int) net_merge(self, many).size() == NET_MAX_PEERS + 1, "this thermostat and at most %d others", NET_MAX_PEERS);
    const std::string j = net_list_json(true, l);
    CHECK(j.compare(0, 36, "{\"searching\":true,\"thermostats\":[{\"n") == 0, "JSON start: %s", j.substr(0, 40).c_str());
    CHECK(has(j, "\"host\":\"thermostat-m5-aa0001\",\"ip\":\"192.168.1.10\",\"model\":\"thermostat-m5\",\"version\":\"1.20.0\",\"self\":true}"),
          "JSON of this thermostat");
    CHECK(net_list_json(false, {}) == "{\"searching\":false,\"thermostats\":[]}", "empty list");
  }

  printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
  return failures ? 1 : 0;
}
