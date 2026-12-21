#pragma once
// ---------------------------------------------------------------------------
// Smart Thermostat - Ecowitt HTTP receiver
//
// A small ESP-IDF HTTP server on its own port (default 8080) that accepts the
// "Customized" upload of an Ecowitt gateway / console (protocol "Ecowitt"):
//   POST <any path>   body: PASSKEY=...&stationtype=...&tempinf=74.66&...
// The payload is the same key=value string the gateways publish on MQTT, so it
// is parsed by the same code (parse_ecowitt). Any path is accepted, so the
// default "/data/report/" of the gateway works unchanged.
//   GET  <any path>   -> small JSON status page (useful to test from a browser)
//
// Error responses never use httpd_resp_send_err(): on a connection the client
// has already dropped (typical with browsers) it logs "error calling
// setsockopt : 22". Our own error handlers answer with a plain status line, or
// just close the socket on a receive timeout (408).
//
// Threading: the handlers run in the httpd task and only queue the payload;
// everything else happens in the main loop (loop() / drain()).
// ---------------------------------------------------------------------------

#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esp_http_server.h"

namespace tstat {

static const char *const HTTP_TAG = "tstat.http";

// payload of an Ecowitt upload: the body, or the query string of the URL
// (some consoles append the data to the path)
inline std::string ecowitt_http_payload(const std::string &uri, const std::string &body) {
  if (body.find('=') != std::string::npos) return body;
  size_t q = uri.find('?');
  if (q == std::string::npos) q = uri.find('&');
  if (q != std::string::npos && uri.find('=', q) != std::string::npos) return uri.substr(q + 1);
  return std::string();
}

class EcowittHttp {
 public:
  static constexpr size_t MAX_BODY = 4096;

  void set_network_ready(bool ready) { net_ready_ = ready; }
  // desired state; applied by loop()
  void configure(bool enabled, uint16_t port) {
    enabled_ = enabled;
    port_ = port;
  }

  void loop() {
    const bool want = enabled_ && net_ready_ && port_ > 0;
    if (server_ != nullptr && (!want || port_ != running_port_)) stop_();
    if (server_ == nullptr && want && (port_ != failed_port_ || esphome::millis() - failed_ms_ > 60000)) start_();
    if (!enabled_)
      set_status_("Disabled");
    else if (!net_ready_)
      set_status_("Waiting for network");
  }

  // f(payload) for every received upload, in the main thread
  template<typename F> void drain(F &&f) {
    std::deque<std::string> q;
    {
      std::lock_guard<std::mutex> l(mtx_);
      q.swap(inbox_);
    }
    for (auto &p : q) f(p);
  }

  bool running() const { return server_ != nullptr; }
  uint16_t port() const { return running_port_; }
  uint32_t count() const { return count_.load(); }
  std::string status() const {
    std::lock_guard<std::mutex> l(mtx_);
    return status_;
  }
  // called by the main loop after a payload has been accepted
  void note_received(const std::string &station) {
    char buf[96];
    snprintf(buf, sizeof(buf), "Receiving on port %u%s%s%s", (unsigned) running_port_, station.empty() ? "" : " (",
             station.c_str(), station.empty() ? "" : ")");
    set_status_(buf);
  }

 protected:
  void start_() {
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port = port_;
    cfg.ctrl_port = 32769;           // ESPHome's web server uses the default 32768
    cfg.max_open_sockets = 2;
    cfg.max_uri_handlers = 2;
    cfg.stack_size = 4096;
    cfg.lru_purge_enable = true;
    cfg.recv_wait_timeout = 5;
    cfg.send_wait_timeout = 5;
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    httpd_handle_t h = nullptr;
    const esp_err_t err = httpd_start(&h, &cfg);
    if (err != ESP_OK || h == nullptr) {
      char buf[96];
      snprintf(buf, sizeof(buf), "Error: cannot listen on port %u (%s)", (unsigned) port_,
               port_ == 80 ? "used by the web UI" : "port in use or no free socket");
      set_status_(buf);
      ESP_LOGE(HTTP_TAG, "%s", buf);
      failed_port_ = port_;
      failed_ms_ = esphome::millis();
      return;
    }
    httpd_uri_t post = {};
    post.uri = "/*";
    post.method = HTTP_POST;
    post.handler = &EcowittHttp::post_handler_;
    post.user_ctx = this;
    httpd_register_uri_handler(h, &post);
    httpd_uri_t get = {};
    get.uri = "/*";
    get.method = HTTP_GET;
    get.handler = &EcowittHttp::get_handler_;
    get.user_ctx = this;
    httpd_register_uri_handler(h, &get);
    for (httpd_err_code_t e : {HTTPD_400_BAD_REQUEST, HTTPD_404_NOT_FOUND, HTTPD_405_METHOD_NOT_ALLOWED,
                               HTTPD_408_REQ_TIMEOUT, HTTPD_411_LENGTH_REQUIRED, HTTPD_414_URI_TOO_LONG,
                               HTTPD_431_REQ_HDR_FIELDS_TOO_LARGE, HTTPD_500_INTERNAL_SERVER_ERROR})
      httpd_register_err_handler(h, e, &EcowittHttp::error_handler_);
    server_ = h;
    running_port_ = port_;
    failed_port_ = 0;
    char buf[64];
    snprintf(buf, sizeof(buf), "Listening on port %u (no data yet)", (unsigned) port_);
    set_status_(buf);
    ESP_LOGI(HTTP_TAG, "Ecowitt HTTP receiver listening on port %u", (unsigned) port_);
  }

  void stop_() {
    httpd_stop(server_);
    server_ = nullptr;
    running_port_ = 0;
    ESP_LOGI(HTTP_TAG, "Ecowitt HTTP receiver stopped");
  }

  void push_(std::string payload) {
    std::lock_guard<std::mutex> l(mtx_);
    if (inbox_.size() >= 4) inbox_.pop_front();
    inbox_.push_back(std::move(payload));
    count_++;
  }

  void set_status_(const std::string &s) {
    std::lock_guard<std::mutex> l(mtx_);
    status_ = s;
  }

  // plain response with a status line; the status string must be a literal
  static void send_status_(httpd_req_t *req, const char *status, const char *msg) {
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, msg);
  }

  // errors detected by httpd itself (runs in the httpd task); ESP_FAIL closes the socket
  static esp_err_t error_handler_(httpd_req_t *req, httpd_err_code_t err) {
    switch (err) {
      case HTTPD_408_REQ_TIMEOUT:  // client went quiet or away: close without answering
        return ESP_FAIL;
      case HTTPD_404_NOT_FOUND:
        send_status_(req, "404 Not Found", "not found");
        break;
      case HTTPD_405_METHOD_NOT_ALLOWED:
        send_status_(req, "405 Method Not Allowed", "use GET or POST");
        break;
      case HTTPD_414_URI_TOO_LONG:
        send_status_(req, "414 URI Too Long", "URI too long");
        break;
      case HTTPD_431_REQ_HDR_FIELDS_TOO_LARGE:
        send_status_(req, "431 Request Header Fields Too Large", "headers too large");
        break;
      case HTTPD_500_INTERNAL_SERVER_ERROR:
        send_status_(req, "500 Internal Server Error", "error");
        break;
      default:
        send_status_(req, "400 Bad Request", "bad request");
        break;
    }
    return ESP_FAIL;
  }

  // runs in the httpd task
  static esp_err_t post_handler_(httpd_req_t *req) {
    auto *self = static_cast<EcowittHttp *>(req->user_ctx);
    const size_t len = req->content_len;
    if (len > MAX_BODY) {
      send_status_(req, "413 Payload Too Large", "payload too large");
      return ESP_FAIL;
    }
    std::string body(len, '\0');
    size_t got = 0;
    int timeouts = 0;
    while (got < len) {
      const int r = httpd_req_recv(req, &body[got], len - got);
      if (r == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 3) continue;
      if (r <= 0) return ESP_FAIL;  // connection closed / error: httpd closes the socket
      got += (size_t) r;
    }
    const std::string p = ecowitt_http_payload(req->uri, body);
    if (p.empty()) {
      send_status_(req, "400 Bad Request", "no Ecowitt data");
      return ESP_OK;
    }
    self->push_(p);
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, "OK");
    return ESP_OK;
  }

  static esp_err_t get_handler_(httpd_req_t *req) {
    auto *self = static_cast<EcowittHttp *>(req->user_ctx);
    const std::string p = ecowitt_http_payload(req->uri, std::string());
    if (!p.empty()) {  // data sent with GET in the query string
      self->push_(p);
      httpd_resp_set_type(req, "text/plain");
      httpd_resp_sendstr(req, "OK");
      return ESP_OK;
    }
    if (strncmp(req->uri, "/favicon", 8) == 0) {  // browsers ask for it after the page
      send_status_(req, "404 Not Found", "");
      return ESP_OK;
    }
    char buf[160];
    snprintf(buf, sizeof(buf), "{\"service\":\"thermostat ecowitt receiver\",\"messages\":%u,\"status\":\"%s\"}",
             (unsigned) self->count_.load(), self->status().c_str());
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, buf);
    return ESP_OK;
  }

  bool enabled_ = false, net_ready_ = false;
  uint16_t port_ = 8080, running_port_ = 0, failed_port_ = 0;
  uint32_t failed_ms_ = 0;
  httpd_handle_t server_ = nullptr;
  mutable std::mutex mtx_;
  std::deque<std::string> inbox_;
  std::string status_ = "Disabled";
  std::atomic<uint32_t> count_{0};
};

inline EcowittHttp &ecowitt_http() {
  static EcowittHttp h;
  return h;
}

}  // namespace tstat
