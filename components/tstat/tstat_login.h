#pragma once
// Login of the web UI, set at runtime from the settings.
//
// ESPHome's web_server keeps pointers to the credentials given in the YAML
// ("auth:") and checks them at every request: setting the pointers again
// changes the login without a restart, and an empty username switches it off.
// The pointers must stay valid while the web server task reads them, so the new
// texts go in the other of two fixed buffers.
#include <cstring>
#include <string>

namespace tstat {

// Printable ASCII only (browsers do not agree on how to encode the rest); the
// username also without the characters that the Digest header would escape.
inline bool web_login_text_ok(const std::string &s, bool username) {
  for (const char ch : s) {
    const unsigned char c = (unsigned char) ch;
    if (c < 0x20 || c > 0x7E) return false;
    if (username && (c == '"' || c == '\\' || c == ':' || c == ',')) return false;
  }
  return true;
}

class WebLogin {
 public:
  static constexpr size_t MAX_LEN = 64;

  // password empty = login off; username empty = "admin"
  void set(const std::string &username, const std::string &password) {
    const std::string u = username.empty() ? "admin" : username;
    on_ = !password.empty();
    valid_ = web_login_text_ok(u, true) && web_login_text_ok(password, false) && u.size() <= MAX_LEN && password.size() <= MAX_LEN;
    Slot &s = slot_[cur_ ^= 1];
    memset(&s, 0, sizeof(s));
    if (!active()) return;
    memcpy(s.user, u.data(), u.size());
    memcpy(s.pass, password.data(), password.size());
  }
  bool active() const { return on_ && valid_; }
  // for WebServerBase::set_auth_username() / set_auth_password(): empty = no login
  const char *username() const { return slot_[cur_].user; }
  const char *password() const { return slot_[cur_].pass; }
  // text of the "Web login" entity
  std::string status() const {
    if (!on_) return "Off";
    if (!valid_) return "Off: use only letters, digits and common symbols";
    return std::string("On, username ") + username();
  }

 protected:
  struct Slot {
    char user[MAX_LEN + 1];
    char pass[MAX_LEN + 1];
  };
  Slot slot_[2] = {};
  int cur_ = 0;
  bool on_ = false, valid_ = true;
};
inline WebLogin &web_login() {
  static WebLogin w;
  return w;
}

}  // namespace tstat
