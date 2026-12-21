#pragma once
// Login of the web UI on ESPHome's web server (the rules are in tstat_login.h).
//
// One handler, added before every other one: the server gives each request to the first handler that takes
// it, so this one sees them all. It takes the requests it must refuse and those of /session, and lets the
// others go on to ESPHome. ESPHome's own login (web_server: auth:) is not used: it always asks for a username.
//   GET  /session           {"login":true,"user":false,"role":"none"}
//   POST /session/login     header X-Password (percent-encoded): sets the cookie of the session
//   POST /session/logout
//   POST /session/password  headers X-Password (current), X-New-Password: a user changes the user password
#include <string>

#include "tstat_login.h"

#ifdef USE_WEBSERVER
#include "esp_random.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/components/web_server_base/web_server_base.h"
#ifdef USE_CAPTIVE_PORTAL
#include "esphome/components/captive_portal/captive_portal.h"
#endif
#endif

namespace tstat {

#ifdef USE_WEBSERVER
static const char *const GATE_TAG = "tstat.login";

class WebGate : public esphome::web_server_idf::AsyncWebHandler {
 public:
  bool canHandle(esphome::web_server_idf::AsyncWebServerRequest *request) const override {
    return verdict_(request) != WebAccess::Verdict::PASS;
  }

  void handleRequest(esphome::web_server_idf::AsyncWebServerRequest *request) override {
    switch (verdict_(request)) {
      case WebAccess::Verdict::PASS:  // cannot happen: canHandle() said no
      case WebAccess::Verdict::SESSION_API:
        session_(request);
        return;
      case WebAccess::Verdict::LOGIN:
        reply_(request, 401, "{\"error\":\"login\"}");
        return;
      case WebAccess::Verdict::FORBIDDEN:
        reply_(request, 403, "{\"error\":\"installer\"}");
        return;
    }
  }
  // the body of a refused upload (a firmware update of a user) is read and dropped
  void handleUpload(esphome::web_server_idf::AsyncWebServerRequest *, const std::string &, size_t, uint8_t *, size_t,
                    bool) override {}
  void handleBody(esphome::web_server_idf::AsyncWebServerRequest *, uint8_t *, size_t, size_t, size_t) override {}

 protected:
  static std::string path_(esphome::web_server_idf::AsyncWebServerRequest *request) {
    char buf[esphome::web_server_idf::AsyncWebServerRequest::URL_BUF_SIZE];
    auto url = request->url_to(buf);
    return std::string(url.c_str(), url.size());
  }
  static std::string header_(esphome::web_server_idf::AsyncWebServerRequest *request, const char *name) {
    auto v = request->get_header(name);
    return v.has_value() ? v.value() : std::string();
  }
  static bool setup_portal_() {
#ifdef USE_CAPTIVE_PORTAL
    return esphome::captive_portal::global_captive_portal != nullptr && esphome::captive_portal::global_captive_portal->is_active();
#else
    return false;
#endif
  }
  WebAccess::Verdict verdict_(esphome::web_server_idf::AsyncWebServerRequest *request) const {
    return web_access().verdict(request->method() != HTTP_GET, path_(request), header_(request, "Cookie"),
                                esphome::millis(), setup_portal_());
  }
  static void reply_(esphome::web_server_idf::AsyncWebServerRequest *request, int code, const std::string &json,
                     const std::string &cookie = "") {
    auto *r = request->beginResponse(code, "application/json", json);
    r->addHeader("Cache-Control", "no-store");
    if (!cookie.empty()) r->addHeader("Set-Cookie", cookie.c_str());
    request->send(r);
  }
  static std::string cookie_(const std::string &value, bool end = false) {
    return std::string(WebAccess::COOKIE) + "=" + value + "; Path=/; HttpOnly; SameSite=Strict" +
           (end ? "; Max-Age=0" : "; Max-Age=2592000");
  }

  void session_(esphome::web_server_idf::AsyncWebServerRequest *request) {
    auto &w = web_access();
    const std::string path = path_(request), cookie = header_(request, "Cookie");
    const uint32_t now = esphome::millis();
    const bool post = request->method() == HTTP_POST;
    if (path == "/session" && !post) {
      const WebRole role = w.role(cookie, now);
      reply_(request, 200, std::string("{\"login\":") + (w.active() ? "true" : "false") +
                               ",\"user\":" + (w.user_active() ? "true" : "false") + ",\"role\":\"" + web_role_name(role) + "\"}");
      return;
    }
    if (!post) {
      reply_(request, 405, "{\"error\":\"method\"}");
      return;
    }
    if (path == "/session/login") {
      uint8_t token[16];
      esp_fill_random(token, sizeof(token));
      WebRole role = WebRole::NONE;
      std::string value;
      switch (w.login(web_percent_decode(header_(request, "X-Password")), token, now, role, value)) {
        case WebAccess::Login::OK:
          ESP_LOGI(GATE_TAG, "Web login: %s", web_role_name(role));
          reply_(request, 200, std::string("{\"role\":\"") + web_role_name(role) + "\"}", cookie_(value));
          return;
        case WebAccess::Login::OFF:
          reply_(request, 200, "{\"role\":\"installer\"}");
          return;
        case WebAccess::Login::LOCKED:
          reply_(request, 429, "{\"error\":\"wait\"}");
          return;
        case WebAccess::Login::WRONG:
          ESP_LOGW(GATE_TAG, "Web login: wrong password");
          reply_(request, 401, "{\"error\":\"wrong\"}");
          return;
      }
    }
    if (path == "/session/logout") {
      w.logout(cookie);
      reply_(request, 200, "{\"role\":\"none\"}", cookie_("", true));
      return;
    }
    if (path == "/session/password") {
      switch (w.change_user_password(cookie, web_percent_decode(header_(request, "X-Password")),
                                     web_percent_decode(header_(request, "X-New-Password")), now)) {
        case WebAccess::Login::OK:
          ESP_LOGI(GATE_TAG, "User password changed from the Home page");
          reply_(request, 200, "{\"ok\":true}");
          return;
        case WebAccess::Login::LOCKED:
          reply_(request, 429, "{\"error\":\"wait\"}");
          return;
        case WebAccess::Login::WRONG:
          reply_(request, 400, "{\"error\":\"wrong\"}");
          return;
        case WebAccess::Login::OFF:
          reply_(request, 403, "{\"error\":\"user\"}");
          return;
      }
    }
    reply_(request, 404, "{\"error\":\"path\"}");
  }
};

// at boot, before the web server and the WiFi setup page add their handlers
inline void web_gate_install() {
  static WebGate gate;
  esphome::web_server_base::global_web_server_base->add_handler_without_auth(&gate);
}
// an entity of the Home or Schedule page, that a user may change
template<typename E> void web_gate_allow(const char *domain, E *e) {
  char buf[esphome::OBJECT_ID_MAX_LEN], nbuf[esphome::ENTITY_NAME_BUF_SIZE];
  auto id = e->get_object_id_to(buf);
  auto name = e->get_name_to(nbuf);
  web_access().allow(domain, std::string(name.c_str(), name.size()), std::string(id.c_str(), id.size()));
}
#else
// tests on the PC
inline void web_gate_install() {}
template<typename E> void web_gate_allow(const char *, E *) {}
#endif

}  // namespace tstat
