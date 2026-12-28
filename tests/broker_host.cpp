// Host harness of tstat_broker.h: runs the broker on real sockets and takes
// commands on stdin (used by broker_test.py):
//   config <enabled 0|1> <port> <username|-> <password|->
//   inject <topic> <payload...>
//   memory <bytes>    -> free RAM seen by the broker (on the device: the real one)
//   status            -> "STATUS <running> <port> <clients> | <status> | <client list>"
//   quit
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

#include "esphome_api.h"
#include "esphome/core/log.h"
#include "tstat_broker.h"

using namespace esphome;

uint32_t esphome::millis() {
  static auto t0 = std::chrono::steady_clock::now();
  return (uint32_t) std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
}
void esphome::esp_log_printf_(int, const char *tag, int, const char *fmt, ...) {
  va_list a;
  va_start(a, fmt);
  fprintf(stderr, "    [%s] ", tag);
  vfprintf(stderr, fmt, a);
  fprintf(stderr, "\n");
  va_end(a);
}
BaseType_t xTaskCreate(TaskFunction_t fn, const char *, uint32_t, void *arg, unsigned, TaskHandle_t *) {
  std::thread(fn, arg).detach();
  return pdPASS;
}
void vTaskDelete(TaskHandle_t) {}

int main(int argc, char **argv) {
  auto &b = tstat::broker();
  b.set_max_clients(argc > 1 ? atoi(argv[1]) : 32);
  b.set_network_ready(true);
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream in(line);
    std::string cmd;
    in >> cmd;
    if (cmd == "config") {
      int en = 0, port = 0;
      std::string u, p;
      in >> en >> port >> u >> p;
      tstat::BrokerSettings s;
      s.enabled = en != 0;
      s.port = (uint16_t) port;
      s.username = u == "-" ? "" : u;
      s.password = p == "-" ? "" : p;
      b.configure(s);
      std::cout << "OK" << std::endl;
    } else if (cmd == "inject") {
      std::string topic;
      in >> topic;
      std::string payload;
      std::getline(in, payload);
      if (!payload.empty() && payload[0] == ' ') payload.erase(0, 1);
      std::cout << (b.publish(topic, payload) ? "OK" : "FAIL") << std::endl;
    } else if (cmd == "memory") {
      size_t n = 0;
      in >> n;
      tstat::test_free_memory().store(n);
      std::cout << "OK" << std::endl;
    } else if (cmd == "status") {
      std::cout << "STATUS " << (b.running() ? 1 : 0) << " " << b.port() << " " << b.clients()
                << " | " << b.status() << " | " << b.client_list() << std::endl;
    } else if (cmd == "quit") {
      break;
    }
  }
  return 0;
}
