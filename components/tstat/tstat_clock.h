#pragma once
// ---------------------------------------------------------------------------
// Smart Thermostat - clock for the weekly schedule
//
//  * SNTP (ESP-IDF lwIP client) with the server chosen at runtime in the UI
//  * local time from a POSIX TZ string (default Europe/Rome:
//    "CET-1CEST,M3.5.0,M10.5.0/3"), daylight saving time included
//  * fallback: while NTP has not synchronised, the "dateutc" field sent by an
//    Ecowitt gateway at every upload sets the clock
//
// Everything runs in the main loop, except the SNTP callback (lwIP task) that
// only sets an atomic flag.
// ---------------------------------------------------------------------------

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <sys/time.h>

#include "esphome/core/log.h"
#include "esp_sntp.h"

namespace tstat {

static const char *const CLOCK_TAG = "tstat.clock";
static const char *const DEFAULT_TZ = "CET-1CEST,M3.5.0,M10.5.0/3";
static constexpr time_t MIN_VALID_EPOCH = 1704067200;  // 2024-01-01

// days since 1970-01-01 of a civil date (proleptic Gregorian, H. Hinnant)
inline int64_t days_from_civil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned) (y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (int64_t) era * 146097 + (int64_t) doe - 719468;
}
// "2026-11-22 03:36:28" (UTC, as in the Ecowitt dateutc field) -> epoch; false if not a date
inline bool parse_utc_datetime(const std::string &s, int64_t &epoch) {
  int y, mo, d, h, mi, se;
  char sep;
  if (std::sscanf(s.c_str(), "%d-%d-%d%c%d:%d:%d", &y, &mo, &d, &sep, &h, &mi, &se) != 7) return false;
  if (y < 2020 || y > 2100 || mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 ||
      se < 0 || se > 60)
    return false;
  epoch = days_from_civil(y, (unsigned) mo, (unsigned) d) * 86400 + h * 3600 + mi * 60 + se;
  return true;
}

class Clock {
 public:
  void set_network_ready(bool r) { net_ready_ = r; }
  // desired settings, applied by loop()
  void configure(const std::string &server, const std::string &tz) {
    want_server_ = trim_(server);
    want_tz_ = trim_(tz);
    if (want_tz_.empty()) want_tz_ = DEFAULT_TZ;
  }

  void loop() {
    if (want_tz_ != tz_) {
      tz_ = want_tz_;
      setenv("TZ", tz_.c_str(), 1);
      tzset();
      ESP_LOGI(CLOCK_TAG, "Time zone: %s", tz_.c_str());
    }
    if (net_ready_ && (!started_ || want_server_ != server_)) restart_sntp_();
  }

  bool valid() const { return (ntp_ok_.load() || eco_set_) && std::time(nullptr) >= MIN_VALID_EPOCH; }
  bool ntp_synced() const { return ntp_ok_.load(); }
  // local time; false if the clock is not set
  bool local(struct tm &out) const {
    if (!valid()) return false;
    const time_t now = std::time(nullptr);
    localtime_r(&now, &out);
    return true;
  }

  // Ecowitt "dateutc": used only while NTP is not synchronised
  void ecowitt_time(int64_t utc) {
    if (ntp_ok_.load() || utc < MIN_VALID_EPOCH) return;
    const int64_t now = (int64_t) std::time(nullptr);
    if (!eco_set_ || now - utc > 30 || utc - now > 30) {
      struct timeval tv;
      tv.tv_sec = (time_t) utc;
      tv.tv_usec = 0;
      settimeofday(&tv, nullptr);
      if (!eco_set_) ESP_LOGI(CLOCK_TAG, "Clock set from the Ecowitt gateway (no NTP yet)");
      eco_set_ = true;
    }
  }

  std::string status() const {
    if (ntp_ok_.load()) return "NTP synchronized (" + server_ + ")";
    if (eco_set_) return server_.empty() ? std::string("Set from the Ecowitt gateway") :
                                           "Set from the Ecowitt gateway (waiting for NTP " + server_ + ")";
    if (!net_ready_) return "Waiting for network";
    if (server_.empty()) return "No NTP server set";
    return "Waiting for NTP (" + server_ + ")";
  }

 protected:
  static std::string trim_(const std::string &s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return std::string();
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
  }
  static void sync_cb_(struct timeval *) { flag_().store(true); }
  static std::atomic<bool> &flag_() {
    static std::atomic<bool> f{false};
    return f;
  }

  void restart_sntp_() {
    if (started_ && esp_sntp_enabled()) esp_sntp_stop();
    server_ = want_server_;
    started_ = true;
    flag_().store(false);
    if (server_.empty()) {
      ESP_LOGW(CLOCK_TAG, "No NTP server set: the weekly schedule needs the time (NTP or Ecowitt gateway)");
      return;
    }
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, server_.c_str());  // server_ stays unchanged until the next restart
    sntp_set_time_sync_notification_cb(&Clock::sync_cb_);
    esp_sntp_init();
    ESP_LOGI(CLOCK_TAG, "SNTP started, server %s", server_.c_str());
  }

  bool net_ready_ = false, started_ = false, eco_set_ = false;
  std::string want_server_ = "pool.ntp.org", server_, want_tz_ = DEFAULT_TZ, tz_;
  std::atomic<bool> &ntp_ok_ = flag_();
};

inline Clock &rtc() {
  static Clock c;
  return c;
}

}  // namespace tstat
