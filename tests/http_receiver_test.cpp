// Host test of the Ecowitt HTTP receiver (tstat_http.h) with a fake ESP-IDF httpd.
// Build: g++ -std=gnu++17 -I stub -I ../components/tstat http_receiver_test.cpp -lpthread
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <cstdarg>
#include "tstat_mqtt.h"  // parse_ecowitt, form_value
#include "tstat_http.h"

// ------------------------------------------------------------ fake runtime
static uint32_t g_ms = 1000;
static std::string g_name = "thermostat-shelly1g3-abc123";
const std::string &esphome::Application::get_name() const { return g_name; }
esphome::Application esphome::App;
uint32_t esphome::millis() { return g_ms; }
void esphome::esp_log_printf_(int, const char *tag, int, const char *fmt, ...) {
  va_list a;
  va_start(a, fmt);
  printf("    [%s] ", tag);
  vprintf(fmt, a);
  printf("\n");
  va_end(a);
}
BaseType_t xTaskCreate(TaskFunction_t, const char *, uint32_t, void *, unsigned, TaskHandle_t *) { return pdPASS; }

// ------------------------------------------------------------ fake httpd
struct FakeServer {
  httpd_config_t cfg;
  std::map<int, httpd_uri_t> handlers;               // method -> handler
  std::map<int, httpd_err_handler_func_t> err;       // error code -> handler
};
static FakeServer *g_srv = nullptr;
static int g_starts = 0, g_stops = 0;
static bool g_fail_start = false;
static std::string g_resp, g_resp_type, g_status;
static int g_send_err_calls = 0;
static int g_resp_err = 0;
static std::string g_body;
static size_t g_body_off = 0, g_chunk = 0;

bool httpd_uri_match_wildcard(const char *, const char *, size_t) { return true; }
esp_err_t httpd_start(httpd_handle_t *h, const httpd_config_t *cfg) {
  if (g_fail_start) return ESP_FAIL;
  g_srv = new FakeServer{*cfg, {}};
  *h = g_srv;
  g_starts++;
  return ESP_OK;
}
esp_err_t httpd_stop(httpd_handle_t h) {
  delete static_cast<FakeServer *>(h);
  g_srv = nullptr;
  g_stops++;
  return ESP_OK;
}
esp_err_t httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t *u) {
  static_cast<FakeServer *>(h)->handlers[(int) u->method] = *u;
  return ESP_OK;
}
int httpd_req_recv(httpd_req_t *, char *buf, size_t len) {
  size_t n = std::min(len, g_body.size() - g_body_off);
  if (g_chunk) n = std::min(n, g_chunk);
  if (n == 0) return 0;
  memcpy(buf, g_body.data() + g_body_off, n);
  g_body_off += n;
  return (int) n;
}
esp_err_t httpd_register_err_handler(httpd_handle_t h, httpd_err_code_t e, httpd_err_handler_func_t f) {
  static_cast<FakeServer *>(h)->err[(int) e] = f;
  return ESP_OK;
}
esp_err_t httpd_resp_set_status(httpd_req_t *, const char *s) {
  g_status = s;
  return ESP_OK;
}
esp_err_t httpd_resp_set_type(httpd_req_t *, const char *t) {
  g_resp_type = t;
  return ESP_OK;
}
esp_err_t httpd_resp_sendstr(httpd_req_t *, const char *s) {
  g_resp = s;
  g_resp_err = 0;
  return ESP_OK;
}
esp_err_t httpd_resp_send_err(httpd_req_t *, httpd_err_code_t e, const char *m) {
  g_send_err_calls++;
  g_resp = m ? m : "";
  g_resp_err = (int) e;
  return ESP_OK;
}

static esp_err_t request(int method, const std::string &uri, const std::string &body, size_t chunk = 0) {
  httpd_req_t r{};
  strncpy((char *) r.uri, uri.c_str(), HTTPD_MAX_URI_LEN);
  r.method = method;
  r.content_len = body.size();
  r.user_ctx = g_srv->handlers[method].user_ctx;
  g_body = body;
  g_body_off = 0;
  g_chunk = chunk;
  g_resp.clear();
  g_status = "200 OK";
  g_resp_err = 0;
  return g_srv->handlers[method].handler(&r);
}

static int failures = 0;
#define CHECK(c, msg)                                    \
  do {                                                   \
    if (!(c)) {                                          \
      printf("  FAIL: %s (line %d)\n", msg, __LINE__);   \
      failures++;                                        \
    }                                                    \
  } while (0)

int main() {
  using namespace tstat;
  auto &h = ecowitt_http();
  const std::string gw =
      "PASSKEY=0123456789ABCDEF&stationtype=GW3000A_V1.2.5&runtime=158730&dateutc=2026-11-22+07%3A30%3A00"
      "&tempinf=74.66&humidityin=52&baromrelin=30.059&baromabsin=27.850&temp1f=45.86&humidity1=69"
      "&temp2f=71.06&humidity2=46&freq=868M&model=GW3000A&interval=60";

  printf("1) payload extraction\n");
  CHECK(ecowitt_http_payload("/data/report/", gw) == gw, "body");
  CHECK(ecowitt_http_payload("/data/report/?tempinf=70.0&baromrelin=30", "") == "tempinf=70.0&baromrelin=30", "query");
  CHECK(ecowitt_http_payload("/data/report/index.php&PASSKEY=1&tempinf=70", "") == "PASSKEY=1&tempinf=70", "appended");
  CHECK(ecowitt_http_payload("/", "").empty() && ecowitt_http_payload("/favicon.ico", "").empty(), "no data");

  printf("2) start / stop\n");
  h.configure(true, 8080);
  h.loop();
  CHECK(!h.running() && h.status() == "Waiting for network", "waits for the network");
  h.set_network_ready(true);
  h.loop();
  CHECK(h.running() && g_starts == 1 && g_srv && g_srv->cfg.server_port == 8080 && g_srv->cfg.ctrl_port != 32768,
        "listening on 8080 with its own control port");
  CHECK(g_srv->handlers.count(HTTP_POST) && g_srv->handlers.count(HTTP_GET), "POST and GET handlers");
  CHECK(h.status().find("Listening on port 8080") == 0, "status listening");

  printf("3) POST upload (fragmented body)\n");
  CHECK(request(HTTP_POST, "/data/report/", gw, 37) == ESP_OK && g_resp == "OK" && g_resp_err == 0, "200 OK");
  std::vector<std::string> got;
  h.drain([&](const std::string &p) { got.push_back(p); });
  CHECK(got.size() == 1 && got[0] == gw, "payload queued intact");
  float t, hu, pr, pa;
  CHECK(got.size() == 1 && parse_ecowitt(got[0], 1, t, hu, pr, pa) && std::fabs(t - 7.70f) < 0.01f &&
            std::fabs(pr - 1017.9f) < 0.1f && std::fabs(pa - 943.1f) < 0.1f,
        "same parser as MQTT: CH1 7.70 C, 1017.9 / 943.1 hPa");
  std::string st;
  CHECK(form_value(gw, "stationtype", st) && st == "GW3000A_V1.2.5", "station type");
  h.note_received(st);
  CHECK(h.status() == "Receiving on port 8080 (GW3000A_V1.2.5)", "status receiving");

  printf("4) bad requests\n");
  CHECK(request(HTTP_POST, "/data/report/", "hello") == ESP_OK && g_status == "400 Bad Request", "no key=value -> 400");
  CHECK(request(HTTP_POST, "/x", std::string(5000, 'a')) == ESP_FAIL && g_status.rfind("413", 0) == 0, "too large -> 413");
  got.clear();
  h.drain([&](const std::string &p) { got.push_back(p); });
  CHECK(got.empty(), "nothing queued");
  for (int i = 0; i < 6; i++) request(HTTP_POST, "/", "tempinf=7" + std::to_string(i));
  h.drain([&](const std::string &p) { got.push_back(p); });
  CHECK(got.size() == 4 && got.back() == "tempinf=75", "queue bounded to the 4 newest uploads");

  printf("5) GET\n");
  CHECK(request(HTTP_GET, "/", "") == ESP_OK && g_resp_type == "application/json" && g_resp.find("\"messages\":7") != std::string::npos,
        "status page");
  CHECK(request(HTTP_GET, "/data/report/?tempinf=68.0", "") == ESP_OK && g_resp == "OK", "GET with data accepted");
  CHECK(request(HTTP_GET, "/favicon.ico", "") == ESP_OK && g_status.rfind("404", 0) == 0, "favicon -> 404");

  printf("5b) httpd errors: no httpd_resp_send_err (setsockopt : 22 on dropped sockets)\n");
  {
    httpd_req_t r{};
    auto &eh = g_srv->err;
    CHECK(eh.count(HTTPD_408_REQ_TIMEOUT) && eh.count(HTTPD_431_REQ_HDR_FIELDS_TOO_LARGE) && eh.count(HTTPD_404_NOT_FOUND),
          "error handlers registered");
    g_resp = "untouched";
    CHECK(eh[HTTPD_408_REQ_TIMEOUT](&r, HTTPD_408_REQ_TIMEOUT) == ESP_FAIL && g_resp == "untouched", "408: socket closed silently");
    CHECK(eh[HTTPD_431_REQ_HDR_FIELDS_TOO_LARGE](&r, HTTPD_431_REQ_HDR_FIELDS_TOO_LARGE) == ESP_FAIL &&
              g_status.rfind("431", 0) == 0, "431: plain status line");
    CHECK(g_send_err_calls == 0, "httpd_resp_send_err never used");
  }

  printf("6) reconfigure\n");
  h.configure(true, 8081);
  h.loop();
  CHECK(h.running() && g_stops == 1 && g_starts == 2 && g_srv->cfg.server_port == 8081, "port change restarts");
  h.configure(false, 8081);
  h.loop();
  CHECK(!h.running() && g_stops == 2 && h.status() == "Disabled", "disabled -> stopped");
  g_fail_start = true;
  h.configure(true, 80);
  h.loop();
  CHECK(!h.running() && h.status().find("used by the web UI") != std::string::npos, "port 80 refused, error shown");
  h.loop();
  CHECK(g_starts == 2, "no retry storm");
  g_fail_start = false;
  g_ms += 61000;
  h.configure(true, 8080);
  h.loop();
  CHECK(h.running(), "another port works");

  printf("\n%s\n", failures ? "FAILURES" : "ALL CHECKS PASSED");
  return failures ? 1 : 0;
}
