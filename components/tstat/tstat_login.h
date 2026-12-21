#pragma once
// Login of the web UI: two passwords, no username.
//  - installer password: the whole page. Empty = no login at all.
//  - user password (optional, only with an installer password): Home and Schedule. The thermostat itself
//    refuses every other command of a user, so the restriction does not depend on the page.
// The page sends the password once and gets a random session in a cookie; the sessions live in RAM, so a
// restart asks for the password again. After MAX_FAILS wrong passwords in a row, logins wait LOCK_MS.
//
// This part has no ESPHome in it (tested on the PC): tstat_webgate.h connects it to the web server.
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace tstat {

// Printable ASCII only: the same characters on every browser and keyboard
inline bool web_login_text_ok(const std::string &s) {
  for (const char ch : s) {
    const unsigned char c = (unsigned char) ch;
    if (c < 0x20 || c > 0x7E) return false;
  }
  return true;
}

// %XX of a header value (the page encodes the password, so spaces at the ends survive)
inline std::string web_percent_decode(const std::string &s) {
  auto hex = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '%' && i + 2 < s.size()) {
      const int a = hex(s[i + 1]), b = hex(s[i + 2]);
      if (a >= 0 && b >= 0) {
        out += (char) (a * 16 + b);
        i += 2;
        continue;
      }
    }
    out += s[i];
  }
  return out;
}

enum class WebRole : uint8_t { NONE, USER, INSTALLER };

inline const char *web_role_name(WebRole r) {
  return r == WebRole::INSTALLER ? "installer" : r == WebRole::USER ? "user" : "none";
}

class WebAccess {
 public:
  static constexpr size_t MAX_LEN = 64;
  static constexpr int SESSIONS = 8;
  static constexpr uint32_t IDLE_MS = 30UL * 24 * 3600 * 1000;  // a session unused for 30 days ends
  static constexpr int MAX_FAILS = 5;
  static constexpr uint32_t LOCK_MS = 30000;
  static constexpr const char *COOKIE = "ct_session";

  enum class Verdict : uint8_t { PASS, SESSION_API, LOGIN, FORBIDDEN };
  enum class Login : uint8_t { OK, WRONG, LOCKED, OFF };

  // from the main loop; a changed password ends the sessions that used it
  void set_passwords(const std::string &installer, const std::string &user) {
    std::lock_guard<std::mutex> lock(mutex_);
    const bool inst_ok = !installer.empty() && valid_(installer);
    if (installer != installer_) drop_(WebRole::INSTALLER);
    if (user != user_) drop_(WebRole::USER);
    if (!inst_ok) drop_(WebRole::USER);
    installer_ = installer;
    user_ = user;
    on_ = inst_ok;
    user_on_ = inst_ok && !user.empty() && valid_(user) && user != installer;
    status_ = !installer.empty() && !inst_ok ? "Off: use only letters, digits and common symbols"
              : !on_                         ? "Off"
              : !user.empty() && user == installer ? "On, installer only: the user password is the same as the installer one"
              : !user.empty() && !user_on_   ? "On, installer only: the user password has characters that are not allowed"
              : user_on_                     ? "On, installer and user"
                                             : "On, installer only";
  }
  bool active() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return on_;
  }
  bool user_active() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return user_on_;
  }
  std::string status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
  }

  // entities a user may change (the Home and Schedule pages): domain, name and object id as in the URL
  void allow(const std::string &domain, const std::string &name, const std::string &object_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    allowed_.push_back({domain, name, object_id});
  }

  // what to do with a request; path without the query, cookie = value of the Cookie header
  Verdict verdict(bool post, const std::string &path, const std::string &cookie, uint32_t now, bool setup_portal) {
    if (path == "/session" || path.compare(0, 9, "/session/") == 0) return Verdict::SESSION_API;
    std::lock_guard<std::mutex> lock(mutex_);
    if (!on_) return Verdict::PASS;
    if (setup_portal && !post) return Verdict::PASS;  // WiFi setup page of ESPHome, only while it is open
    if (!post && (path == "/" || path == "/0.js" || path == "/0.css" || path == "/favicon.ico")) return Verdict::PASS;
    const WebRole role = role_(cookie, now);
    if (role == WebRole::INSTALLER) return Verdict::PASS;
    if (role == WebRole::NONE) return Verdict::LOGIN;
    if (!post) return Verdict::PASS;  // a user may read every state
    return user_may_(path) ? Verdict::PASS : Verdict::FORBIDDEN;
  }

  WebRole role(const std::string &cookie, uint32_t now) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!on_) return WebRole::INSTALLER;
    return role_(cookie, now);
  }

  // password typed in the page; token = random 16 bytes of the new session (from the caller)
  Login login(const std::string &password, const uint8_t token[16], uint32_t now, WebRole &role, std::string &cookie) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!on_) return Login::OFF;
    if (fails_ >= MAX_FAILS) {
      if ((uint32_t) (now - fail_ms_) < LOCK_MS) return Login::LOCKED;
      fails_ = 0;
    }
    const bool inst = same_(password, installer_);
    const bool user = user_on_ && same_(password, user_);
    if (!inst && !user) {
      fails_++;
      fail_ms_ = now;
      return Login::WRONG;
    }
    fails_ = 0;
    role = inst ? WebRole::INSTALLER : WebRole::USER;
    Session *slot = &sessions_[0];
    for (auto &s : sessions_) {
      if (!s.used) {
        slot = &s;
        break;
      }
      if ((uint32_t) (now - s.last) > (uint32_t) (now - slot->last)) slot = &s;  // the least recently used
    }
    slot->used = true;
    slot->role = role;
    slot->last = now;
    memcpy(slot->token, token, 16);
    cookie = hex_(token);
    return Login::OK;
  }

  void logout(const std::string &cookie) {
    std::lock_guard<std::mutex> lock(mutex_);
    Session *s = find_(cookie);
    if (s != nullptr) s->used = false;
  }

  // a user changes the user password from the Home page: the current one first.
  // Applied by the main loop (take_user_password), which saves it in the flash.
  Login change_user_password(const std::string &cookie, const std::string &current, const std::string &next, uint32_t now) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!user_on_) return Login::OFF;
    Session *s = find_(cookie);
    if (s == nullptr || s->role != WebRole::USER || (uint32_t) (now - s->last) > IDLE_MS) return Login::OFF;
    if (fails_ >= MAX_FAILS && (uint32_t) (now - fail_ms_) < LOCK_MS) return Login::LOCKED;
    if (!same_(current, user_)) {
      fails_++;
      fail_ms_ = now;
      return Login::WRONG;
    }
    fails_ = 0;
    if (next.empty() || next.size() > MAX_LEN || !valid_(next) || same_(next, installer_)) return Login::WRONG;
    pending_ = next;
    has_pending_ = true;
    keep_ = *s;  // the session that changed it stays open
    return Login::OK;
  }
  bool take_user_password(std::string &out) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!has_pending_) return false;
    out = pending_;
    pending_.clear();
    has_pending_ = false;
    return true;
  }
  // after set_passwords() with the new user password
  void restore_kept_session() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!keep_.used) return;
    for (auto &s : sessions_) {
      if (!s.used) {
        s = keep_;
        break;
      }
    }
    keep_.used = false;
  }

 protected:
  struct Session {
    bool used = false;
    WebRole role = WebRole::NONE;
    uint32_t last = 0;
    uint8_t token[16] = {};
  };
  struct Allowed {
    std::string domain, name, object_id;
  };

  static bool valid_(const std::string &p) { return p.size() <= MAX_LEN && web_login_text_ok(p); }
  // same length and bytes, in a time that does not depend on where they differ
  static bool same_(const std::string &a, const std::string &b) {
    if (b.empty()) return false;
    volatile uint8_t diff = a.size() == b.size() ? 0 : 1;
    for (size_t i = 0; i < a.size(); i++) diff |= (uint8_t) (a[i] ^ b[i % b.size()]);
    return diff == 0;
  }
  static std::string hex_(const uint8_t t[16]) {
    static const char *const H = "0123456789abcdef";
    std::string s;
    for (int i = 0; i < 16; i++) {
      s += H[t[i] >> 4];
      s += H[t[i] & 15];
    }
    return s;
  }
  // the session of the cookie "ct_session=<32 hex>", or nullptr
  Session *find_(const std::string &cookie) {
    const std::string key = std::string(COOKIE) + "=";
    size_t p = 0;
    while ((p = cookie.find(key, p)) != std::string::npos) {
      if (p == 0 || cookie[p - 1] == ' ' || cookie[p - 1] == ';') break;
      p += key.size();
    }
    if (p == std::string::npos || cookie.size() < p + key.size() + 32) return nullptr;
    const std::string value = cookie.substr(p + key.size(), 32);
    for (auto &s : sessions_)
      if (s.used && hex_(s.token) == value) return &s;
    return nullptr;
  }
  WebRole role_(const std::string &cookie, uint32_t now) {
    Session *s = find_(cookie);
    if (s == nullptr) return WebRole::NONE;
    if ((uint32_t) (now - s->last) > IDLE_MS) {
      s->used = false;
      return WebRole::NONE;
    }
    if (s->role == WebRole::USER && !user_on_) {
      s->used = false;
      return WebRole::NONE;
    }
    s->last = now;
    return s->role;
  }
  void drop_(WebRole r) {
    for (auto &s : sessions_)
      if (s.role == r) s.used = false;
  }
  // POST /<domain>/<name or object id>/<action> of an allowed entity
  bool user_may_(const std::string &path) const {
    if (path.size() < 2 || path[0] != '/') return false;
    const size_t a = path.find('/', 1);
    if (a == std::string::npos) return false;
    const size_t b = path.find('/', a + 1);
    if (b == std::string::npos || b == a + 1 || path.find('/', b + 1) != std::string::npos || b + 1 >= path.size()) return false;
    const std::string domain = path.substr(1, a - 1), id = path.substr(a + 1, b - a - 1);
    for (const auto &e : allowed_)
      if (e.domain == domain && (id == e.name || (!e.object_id.empty() && id == e.object_id))) return true;
    return false;
  }

  mutable std::mutex mutex_;
  std::string installer_, user_, status_ = "Off", pending_;
  bool on_ = false, user_on_ = false, has_pending_ = false;
  int fails_ = 0;
  uint32_t fail_ms_ = 0;
  Session sessions_[SESSIONS];
  Session keep_;
  std::vector<Allowed> allowed_;
};

inline WebAccess &web_access() {
  static WebAccess w;
  return w;
}

}  // namespace tstat
