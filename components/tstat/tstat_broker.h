#pragma once
// =============================================================================
//  Smart Thermostat - built-in MQTT broker ("MQTT server")
//  ---------------------------------------------------------------------------
//  A small MQTT broker for multi-zone installations without a home server:
//  one thermostat runs it, the Ecowitt gateway and the other thermostats
//  connect to it, and the thermostat itself connects to 127.0.0.1.
//
//    * MQTT 3.1, 3.1.1 and 5 clients (v5: properties read and skipped)
//    * delivery at QoS 0; QoS 1 / 2 publications accepted and acknowledged
//    * retained messages (in RAM, limited), wildcards + and #, last will
//    * optional username / password, limited number of clients
//    * keepalive enforced, client takeover by client ID, persistent
//      subscriptions for clean-session = 0 clients (no message queueing)
//    * publish() injects a message from the firmware (Ecowitt HTTP relay)
//
//  Threading: the broker runs in its own FreeRTOS task on non-blocking BSD
//  sockets and select(). The main loop only calls configure() / publish() and
//  reads the status, all through a mutex; nothing in here touches ESPHome
//  entities. Written on plain POSIX sockets, so the host tests run it as is.
// =============================================================================

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#if __has_include(<netinet/tcp.h>)
#include <netinet/tcp.h>
#endif
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#if __has_include("esphome/core/defines.h")
#include "esphome/core/defines.h"
#endif
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#ifndef ESP_PLATFORM
#include <thread>
#endif

#ifndef TSTAT_BROKER_MAX_CLIENTS
#define TSTAT_BROKER_MAX_CLIENTS 16
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

namespace tstat {

static const char *const BROKER_TAG = "tstat.broker";

// ---------------------------------------------------------- topic helpers ---
// topic name of a PUBLISH: not empty, no wildcards, no NUL
inline bool broker_valid_topic(const std::string &t) {
  return !t.empty() && t.size() <= 1024 && t.find_first_of(std::string("+#\0", 3)) == std::string::npos;
}
// topic filter of a SUBSCRIBE: '+' and '#' only as whole levels, '#' last
inline bool broker_valid_filter(const std::string &f) {
  if (f.empty() || f.size() > 1024 || f.find('\0') != std::string::npos) return false;
  size_t start = 0;
  for (;;) {
    size_t end = f.find('/', start);
    const bool last = end == std::string::npos;
    if (last) end = f.size();
    const std::string lvl = f.substr(start, end - start);
    if (lvl.find_first_of("+#") != std::string::npos) {
      if (lvl != "+" && lvl != "#") return false;
      if (lvl == "#" && !last) return false;
    }
    if (last) return true;
    start = end + 1;
  }
}
// MQTT topic matching, level by level. Topics starting with '$' are not
// matched by a filter starting with a wildcard.
inline bool broker_match(const std::string &f, const std::string &t) {
  if (!t.empty() && t[0] == '$' && !f.empty() && (f[0] == '+' || f[0] == '#')) return false;
  size_t fi = 0, ti = 0;
  for (;;) {
    size_t fe = f.find('/', fi);
    if (fe == std::string::npos) fe = f.size();
    if (fe - fi == 1 && f[fi] == '#') return true;
    size_t te = t.find('/', ti);
    if (te == std::string::npos) te = t.size();
    const bool plus = fe - fi == 1 && f[fi] == '+';
    if (!plus && (fe - fi != te - ti || f.compare(fi, fe - fi, t, ti, te - ti) != 0)) return false;
    const bool f_last = fe == f.size(), t_last = te == t.size();
    if (f_last && t_last) return true;
    if (t_last) return f.compare(fe, std::string::npos, "/#") == 0;  // "a/#" matches "a"
    if (f_last) return false;
    fi = fe + 1;
    ti = te + 1;
  }
}
// topic for a filter that may contain wildcards: "ecowitt/#" -> "ecowitt/http"
inline std::string broker_topic_from_filter(const std::string &filter, const char *fill = "http") {
  std::string out;
  size_t start = 0;
  for (;;) {
    size_t end = filter.find('/', start);
    const bool last = end == std::string::npos;
    if (last) end = filter.size();
    const std::string lvl = filter.substr(start, end - start);
    if (!out.empty() || start > 0) out += '/';
    out += (lvl == "+" || lvl == "#") ? std::string(fill) : lvl;
    if (last) break;
    start = end + 1;
  }
  return out;
}

// ---------------------------------------------------------------- settings ---
struct BrokerSettings {
  bool enabled = false;
  uint16_t port = 1883;
  std::string username, password;  // empty username = anonymous access
  bool operator==(const BrokerSettings &o) const {
    return enabled == o.enabled && port == o.port && username == o.username && password == o.password;
  }
  bool operator!=(const BrokerSettings &o) const { return !(*this == o); }
};

// ------------------------------------------------------------------ broker ---
class MqttBroker {
 public:
  static constexpr size_t MAX_PACKET = 10240;           // largest packet accepted from a client
  static constexpr size_t MAX_RETAINED_BYTES = 24576;   // RAM for retained messages
  static constexpr size_t MAX_RETAINED_TOPICS = 128;
  static constexpr size_t MAX_CLIENT_QUEUE = 16384;     // bytes waiting for a slow client (hard limit)
  static constexpr size_t HIGH_WATER = 8192;            // above this, publishers are not read
  static constexpr uint32_t STALL_TIMEOUT_MS = 8000;    // queue not moving: client disconnected
  static constexpr size_t MAX_SUBSCRIPTIONS = 32;       // per client
  static constexpr size_t MAX_SESSIONS = 16;            // kept subscriptions of persistent clients
  static constexpr uint32_t CONNECT_TIMEOUT_MS = 10000;  // TCP open without CONNECT
  static constexpr int MAX_CLIENTS_LIMIT = 16;

  // -------- any thread
  void set_network_ready(bool ready) {
    std::lock_guard<std::mutex> l(mtx_);
    net_ready_ = ready;
  }
  void configure(const BrokerSettings &s) {
    {
      std::lock_guard<std::mutex> l(mtx_);
      desired_ = s;
    }
    if (s.enabled) start_task_();
  }
  void set_max_clients(int n) { max_clients_ = std::max(1, std::min(n, MAX_CLIENTS_LIMIT)); }
  int max_clients() const { return max_clients_; }
  // inject a message as if a client had published it (queued, max 8 waiting)
  bool publish(const std::string &topic, const std::string &payload, bool retain = false) {
    if (!running_.load() || !broker_valid_topic(topic)) return false;
    std::lock_guard<std::mutex> l(mtx_);
    if (inject_q_.size() >= 8) inject_q_.pop_front();
    inject_q_.push_back(Injected{topic, payload, retain});
    return true;
  }
  bool running() const { return running_.load(); }
  uint16_t port() const { return port_.load(); }
  int clients() const { return n_clients_.load(); }
  size_t retained_count() const { return n_retained_.load(); }
  uint32_t messages() const { return n_messages_.load(); }
  std::string status() const {
    std::lock_guard<std::mutex> l(mtx_);
    return status_;
  }
  // "id (ip), id (local), ..." of the connected clients
  std::string client_list() const {
    std::lock_guard<std::mutex> l(mtx_);
    return client_list_;
  }

 protected:
  struct Sub {
    std::string filter;
    bool no_local = false;  // MQTT 5 option
  };
  struct OutPkt {
    std::shared_ptr<const std::string> data;
    size_t off;
    bool exempt;  // not counted in the queue limit (control packets, retained on subscribe)
  };
  struct Client {
    int fd = -1;
    std::string ip, client_id, close_reason;
    std::string rx;
    std::deque<OutPkt> txq;
    size_t tx_bytes = 0;
    std::vector<Sub> subs;
    std::set<uint16_t> qos2_ids;  // QoS 2 publications received, waiting for PUBREL
    uint32_t since = 0, last_rx = 0, close_req_ms = 0, last_tx = 0;
    uint16_t keepalive = 0;
    uint8_t level = 4;  // protocol level: 3 = 3.1, 4 = 3.1.1, 5 = 5.0
    bool connected = false, persist = false, closing = false, will_on_close = false, close_after_flush = false;
    bool has_will = false, will_retain = false;
    std::string will_topic, will_payload;
    bool v5() const { return level == 5; }
  };
  struct Retained {
    std::shared_ptr<const std::string> pkt;  // MQTT 3.x PUBLISH packet, retain flag set
    size_t payload_off = 0;                  // where the payload starts in pkt
    size_t bytes = 0;
  };
  struct Session {
    std::vector<Sub> subs;
    uint32_t seq = 0;
  };
  struct Injected {
    std::string topic, payload;
    bool retain;
  };
  class Reader {
   public:
    Reader(const uint8_t *p, size_t n) : p_(p), n_(n) {}
    uint8_t u8() {
      if (i_ + 1 > n_) return fail_();
      return p_[i_++];
    }
    uint16_t u16() {
      if (i_ + 2 > n_) return fail_();
      const uint16_t v = (uint16_t) ((p_[i_] << 8) | p_[i_ + 1]);
      i_ += 2;
      return v;
    }
    std::string str() {
      const uint16_t len = u16();
      if (err_ || i_ + len > n_) {
        err_ = true;
        return std::string();
      }
      std::string s((const char *) p_ + i_, len);
      i_ += len;
      return s;
    }
    uint32_t varint() {
      uint32_t v = 0, mult = 1;
      for (int k = 0; k < 4; k++) {
        const uint8_t b = u8();
        if (err_) return 0;
        v += (b & 0x7F) * mult;
        if (!(b & 0x80)) return v;
        mult <<= 7;
      }
      err_ = true;
      return 0;
    }
    void skip(size_t k) {
      if (i_ + k > n_)
        err_ = true;
      else
        i_ += k;
    }
    void skip_properties() { skip(varint()); }  // MQTT 5 property block
    std::string rest() {
      std::string s((const char *) p_ + i_, n_ - i_);
      i_ = n_;
      return s;
    }
    size_t left() const { return n_ - i_; }
    bool err() const { return err_; }

   private:
    uint8_t fail_() {
      err_ = true;
      return 0;
    }
    const uint8_t *p_;
    size_t n_, i_ = 0;
    bool err_ = false;
  };

  // ------------------------------------------------------------- encoding --
  static void put_varint_(std::string &s, size_t v) {
    do {
      uint8_t b = v & 0x7F;
      v >>= 7;
      if (v) b |= 0x80;
      s.push_back((char) b);
    } while (v);
  }
  static void put_u16_(std::string &s, size_t v) {
    s.push_back((char) ((v >> 8) & 0xFF));
    s.push_back((char) (v & 0xFF));
  }
  static size_t varint_len_(size_t v) {
    size_t n = 1;
    while (v >= 128) {
      v >>= 7;
      n++;
    }
    return n;
  }
  static std::shared_ptr<const std::string> make_publish_(const std::string &topic, const char *payload, size_t plen,
                                                          bool retain, bool v5, size_t *payload_off = nullptr) {
    const size_t rem = 2 + topic.size() + (v5 ? 1 : 0) + plen;
    auto s = std::make_shared<std::string>();
    s->reserve(1 + varint_len_(rem) + rem);
    s->push_back((char) (0x30 | (retain ? 1 : 0)));
    put_varint_(*s, rem);
    put_u16_(*s, topic.size());
    *s += topic;
    if (v5) s->push_back(0);  // no properties
    if (payload_off) *payload_off = s->size();
    s->append(payload, plen);
    return s;
  }
  static std::shared_ptr<const std::string> make_packet_(uint8_t header, const std::string &body) {
    auto s = std::make_shared<std::string>();
    s->push_back((char) header);
    put_varint_(*s, body.size());
    *s += body;
    return s;
  }

  // ------------------------------------------------------------- task ------
  void start_task_() {
    bool expected = false;
    if (!task_started_.compare_exchange_strong(expected, true)) return;
    if (xTaskCreate(&MqttBroker::task_, "tstat_mqtt_srv", 6144, this, 5, nullptr) != pdPASS) {
      ESP_LOGE(BROKER_TAG, "Could not create the MQTT server task");
      set_status_("Error: could not start the server task");
      task_started_.store(false);
    }
  }
  static void task_(void *arg) { static_cast<MqttBroker *>(arg)->run_(); }
  static void sleep_ms_(uint32_t ms) {
#ifdef ESP_PLATFORM
    vTaskDelay(pdMS_TO_TICKS(ms));
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
  }

  void run_() {
    for (;;) {
      BrokerSettings want;
      bool net;
      {
        std::lock_guard<std::mutex> l(mtx_);
        want = desired_;
        net = net_ready_;
      }
      const bool should = want.enabled && net && want.port > 0;
      if (listen_fd_ >= 0 && (!should || want != active_)) stop_(should ? "settings changed" : "disabled");
      if (should && listen_fd_ < 0 && (want.port != failed_port_ || esphome::millis() - failed_ms_ > 30000)) start_(want);
      if (listen_fd_ < 0) {
        if (!want.enabled)
          set_status_("Disabled");
        else if (!net)
          set_status_("Waiting for network");
        {
          std::lock_guard<std::mutex> l(mtx_);
          inject_q_.clear();
        }
        sleep_ms_(250);
        continue;
      }
      poll_(200);
    }
  }

  void start_(const BrokerSettings &s) {
    int fd = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) {
      fail_(s.port, "no free socket");
      return;
    }
    int one = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(s.port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(fd, (sockaddr *) &a, sizeof(a)) != 0 || ::listen(fd, 4) != 0) {
      ::close(fd);
      fail_(s.port, s.port == 80 ? "used by the web UI" : "port in use");
      return;
    }
    set_nonblocking_(fd);
    listen_fd_ = fd;
    active_ = s;
    failed_port_ = 0;
    port_.store(s.port);
    running_.store(true);
    ESP_LOGI(BROKER_TAG, "MQTT server listening on port %u (%s, max %d clients)", (unsigned) s.port,
             s.username.empty() ? "anonymous access" : "username and password required", max_clients_);
    update_status_();
  }

  void fail_(uint16_t port, const char *why) {
    char buf[96];
    snprintf(buf, sizeof(buf), "Error: cannot listen on port %u (%s)", (unsigned) port, why);
    set_status_(buf);
    ESP_LOGE(BROKER_TAG, "%s", buf);
    failed_port_ = port;
    failed_ms_ = esphome::millis();
  }

  void stop_(const char *why) {
    for (auto &c : clients_) ::close(c->fd);
    clients_.clear();
    ::close(listen_fd_);
    listen_fd_ = -1;
    retained_.clear();
    retained_bytes_ = 0;
    sessions_.clear();
    running_.store(false);
    port_.store(0);
    n_retained_.store(0);
    ESP_LOGI(BROKER_TAG, "MQTT server stopped (%s)", why);
    update_status_();
  }

  static void set_nonblocking_(int fd) {
    const int fl = ::fcntl(fd, F_GETFL, 0);
    ::fcntl(fd, F_SETFL, (fl < 0 ? 0 : fl) | O_NONBLOCK);
  }

  void poll_(uint32_t timeout_ms) {
    fd_set rd, wr;
    FD_ZERO(&rd);
    FD_ZERO(&wr);
    int maxfd = listen_fd_;
    FD_SET(listen_fd_, &rd);
    // back-pressure: while a subscriber has much data waiting, nobody is read
    // (TCP holds the publishers back) until it drains or is dropped as stalled
    const bool congested = congested_();
    for (auto &c : clients_) {
      if (!congested) FD_SET(c->fd, &rd);
      if (!c->txq.empty()) FD_SET(c->fd, &wr);
      maxfd = std::max(maxfd, c->fd);
    }
    timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = (long) timeout_ms * 1000;
    const int n = ::select(maxfd + 1, &rd, &wr, nullptr, &tv);
    if (n < 0) {
      if (errno != EINTR) {
        ESP_LOGW(BROKER_TAG, "select() failed: %s", strerror(errno));
        sleep_ms_(100);
      }
      return;
    }
    const uint32_t now = esphome::millis();
    const size_t known = clients_.size();  // clients accepted below are not in the fd sets
    if (n > 0) {
      for (size_t i = 0; i < known && !congested; i++) {
        Client &c = *clients_[i];
        if (c.closing || !FD_ISSET(c.fd, &rd)) continue;
        read_(c, now);
        // send at once what this client published (a publisher is read a few
        // KB at a time), then stop reading the others if a queue is too long
        for (auto &o : clients_)
          if (!o->closing && !o->txq.empty()) flush_(*o);
        if (congested_()) break;
      }
      if (FD_ISSET(listen_fd_, &rd)) accept_(now);
    }
    // messages injected by the firmware
    std::deque<Injected> inj;
    {
      std::lock_guard<std::mutex> l(mtx_);
      inj.swap(inject_q_);
    }
    for (auto &m : inj) deliver_(m.topic, m.payload.data(), m.payload.size(), m.retain, nullptr);
    // timeouts, then send what is waiting
    for (auto &cp : clients_) {
      Client &c = *cp;
      if (c.closing) continue;
      if (!c.connected && !c.close_after_flush && age_(now, c.since) > CONNECT_TIMEOUT_MS) {
        mark_close_(c, "no CONNECT received", false);
      } else if (!c.txq.empty() && age_(now, c.last_tx) > STALL_TIMEOUT_MS) {
#ifdef TSTAT_BROKER_DEBUG
        ESP_LOGW(BROKER_TAG, "stall %s: q=%u bytes=%u first=%u off=%u age=%u congested=%d", c.client_id.c_str(),
                 (unsigned) c.txq.size(), (unsigned) c.tx_bytes, (unsigned) c.txq.front().data->size(),
                 (unsigned) c.txq.front().off, (unsigned) age_(now, c.last_tx), (int) congested);
#endif
        mark_close_(c, "too slow (not reading its messages)", true);
      } else if (!congested && c.connected && c.keepalive > 0 && age_(now, c.last_rx) > (uint32_t) c.keepalive * 1500u) {
        mark_close_(c, "keepalive timeout", true);
      } else if (c.close_after_flush && age_(now, c.close_req_ms) > 2000) {
        mark_close_(c, c.close_reason.c_str(), false);
      }
    }
    for (auto &cp : clients_)
      if (!cp->closing) flush_(*cp);
    sweep_();
  }

  void accept_(uint32_t now) {
    for (int k = 0; k < 4; k++) {
      sockaddr_in a = {};
      socklen_t al = sizeof(a);
      const int fd = ::accept(listen_fd_, (sockaddr *) &a, &al);
      if (fd < 0) return;
      // one connection more than the limit, so that it gets a proper refusal (CONNACK)
      if ((int) clients_.size() >= max_clients_ + 1) {
        ::close(fd);
        ESP_LOGW(BROKER_TAG, "Connection refused: too many open connections");
        continue;
      }
      set_nonblocking_(fd);
      int one = 1;
#ifdef TCP_NODELAY
      ::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
#endif
      ::setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof(one));  // clients with keepalive 0
#if defined(TCP_KEEPIDLE) && defined(TCP_KEEPINTVL) && defined(TCP_KEEPCNT)
      int idle = 120, intvl = 15, cnt = 4;
      ::setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle));
      ::setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &intvl, sizeof(intvl));
      ::setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &cnt, sizeof(cnt));
#endif
#ifdef TSTAT_BROKER_TEST_SNDBUF  // host tests: emulate the small lwIP send buffer
      int sb = TSTAT_BROKER_TEST_SNDBUF;
      ::setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sb, sizeof(sb));
#endif
      auto c = std::unique_ptr<Client>(new Client());
      c->fd = fd;
      // dotted address by hand: in lwIP inet_ntop() is an expression macro
      const uint32_t ip = ntohl(a.sin_addr.s_addr);
      char ips[16];
      snprintf(ips, sizeof(ips), "%u.%u.%u.%u", (unsigned) (ip >> 24) & 255, (unsigned) (ip >> 16) & 255,
               (unsigned) (ip >> 8) & 255, (unsigned) ip & 255);
      c->ip = ips;
      c->since = now;
      c->last_rx = now;
      clients_.push_back(std::move(c));
    }
  }

  void read_(Client &c, uint32_t now) {
    uint8_t buf[1024];
    for (int k = 0; k < 4; k++) {  // at most 4 KB per client and poll
      const ssize_t r = ::recv(c.fd, buf, sizeof(buf), MSG_DONTWAIT);
      if (r > 0) {
        c.rx.append((const char *) buf, (size_t) r);
        c.last_rx = now;
        if ((size_t) r < sizeof(buf)) break;
        continue;
      }
      if (r == 0) {
        mark_close_(c, "connection closed by the client", true);
        break;
      }
      if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) break;
      mark_close_(c, "connection lost", true);
      break;
    }
    parse_(c, now);
  }

  void parse_(Client &c, uint32_t now) {
    size_t off = 0;
    while (!c.closing && !c.close_after_flush) {
      const size_t avail = c.rx.size() - off;
      if (avail < 2) break;
      const uint8_t *p = (const uint8_t *) c.rx.data() + off;
      uint32_t rem = 0, mult = 1;
      size_t hdr = 0;
      for (size_t k = 1; k <= 4 && k < avail; k++) {
        rem += (p[k] & 0x7F) * mult;
        mult <<= 7;
        if (!(p[k] & 0x80)) {
          hdr = k + 1;
          break;
        }
        if (k == 4) {
          mark_close_(c, "malformed packet", true);
          return;
        }
      }
      if (hdr == 0) break;  // length not complete yet
      if (rem > MAX_PACKET) {
        mark_close_(c, "packet too large", true);
        return;
      }
      if (avail < hdr + rem) break;
      handle_(c, p[0], p + hdr, rem, now);
      off += hdr + rem;
    }
    if (off > 0) c.rx.erase(0, off);
  }

  void handle_(Client &c, uint8_t h, const uint8_t *d, size_t n, uint32_t now) {
    const uint8_t type = h >> 4, flags = h & 0x0F;
    if (!c.connected && type != 1) {
      mark_close_(c, "first packet is not CONNECT", false);
      return;
    }
    Reader r(d, n);
    switch (type) {
      case 1:  // CONNECT
        if (c.connected)
          mark_close_(c, "second CONNECT", true);
        else
          on_connect_(c, r, now);
        break;
      case 3:  // PUBLISH
        on_publish_(c, flags, r);
        break;
      case 4:  // PUBACK, PUBREC, PUBCOMP: we never send QoS > 0
      case 5:
      case 7:
        break;
      case 6: {  // PUBREL
        const uint16_t pid = r.u16();
        if (r.err() || flags != 2) {
          mark_close_(c, "malformed PUBREL", true);
          break;
        }
        c.qos2_ids.erase(pid);
        std::string b;
        put_u16_(b, pid);
        send_(c, make_packet_(0x70, b));
        break;
      }
      case 8:  // SUBSCRIBE
        if (flags != 2)
          mark_close_(c, "malformed SUBSCRIBE", true);
        else
          on_subscribe_(c, r);
        break;
      case 10:  // UNSUBSCRIBE
        if (flags != 2)
          mark_close_(c, "malformed UNSUBSCRIBE", true);
        else
          on_unsubscribe_(c, r);
        break;
      case 12:  // PINGREQ
        send_(c, make_packet_(0xD0, std::string()));
        break;
      case 14: {  // DISCONNECT (MQTT 5: reason 0x04 = send the will anyway)
        bool will = false;
        if (c.v5() && n >= 1) will = d[0] == 0x04;
        mark_close_(c, "disconnected", will);
        break;
      }
      default:
        mark_close_(c, "unexpected packet", true);
        break;
    }
  }

  void connack_(Client &c, bool session_present, uint8_t rc_v4, uint8_t rc_v5, const std::string &assigned_id = "") {
    std::string b;
    b.push_back(session_present ? 1 : 0);
    if (c.v5()) {
      b.push_back((char) rc_v5);
      std::string props;
      if (rc_v5 == 0) {
        props.push_back(0x29);  // subscription identifiers: not available
        props.push_back(0);
        props.push_back(0x2A);  // shared subscriptions: not available
        props.push_back(0);
        if (!assigned_id.empty()) {
          props.push_back(0x12);  // assigned client identifier
          put_u16_(props, assigned_id.size());
          props += assigned_id;
        }
      }
      put_varint_(b, props.size());
      b += props;
    } else {
      b.push_back((char) rc_v4);
    }
    send_(c, make_packet_(0x20, b));
  }

  void refuse_(Client &c, uint8_t rc_v4, uint8_t rc_v5, const char *why) {
    connack_(c, false, rc_v4, rc_v5);
    c.close_after_flush = true;
    c.close_req_ms = esphome::millis();
    c.close_reason = why;  // literal
    ESP_LOGW(BROKER_TAG, "Connection from %s refused: %s", c.ip.c_str(), why);
  }

  void on_connect_(Client &c, Reader &r, uint32_t now) {
    const std::string proto = r.str();
    const uint8_t level = r.u8();
    const uint8_t cf = r.u8();
    const uint16_t ka = r.u16();
    if (r.err()) {
      mark_close_(c, "malformed CONNECT", false);
      return;
    }
    if (!((proto == "MQTT" && (level == 4 || level == 5)) || (proto == "MQIsdp" && level == 3))) {
      c.level = 4;  // answer in 3.1.1 format: "unacceptable protocol version"
      refuse_(c, 1, 0x84, "unsupported protocol version");
      return;
    }
    c.level = level;
    if (cf & 0x01) {
      mark_close_(c, "malformed CONNECT", false);
      return;
    }
    if (c.v5()) r.skip_properties();
    std::string cid = r.str();
    const bool will = cf & 0x04;
    const uint8_t wqos = (cf >> 3) & 3;
    std::string wtopic, wpayload;
    if (will) {
      if (c.v5()) r.skip_properties();
      wtopic = r.str();
      wpayload = r.str();
      if (wqos == 3 || (!r.err() && !broker_valid_topic(wtopic))) {
        mark_close_(c, "invalid last will", false);
        return;
      }
    } else if (wqos != 0 || (cf & 0x20)) {
      mark_close_(c, "malformed CONNECT", false);
      return;
    }
    std::string user, pass;
    const bool has_user = cf & 0x80, has_pass = cf & 0x40;
    if (has_user) user = r.str();
    if (has_pass) pass = r.str();
    if (r.err()) {
      mark_close_(c, "malformed CONNECT", false);
      return;
    }
    const bool clean = cf & 0x02;
    if (!active_.username.empty() && (!has_user || user != active_.username || pass != active_.password)) {
      refuse_(c, 4, 0x86, has_user ? "bad username or password" : "username and password required");
      return;
    }
    std::string assigned;
    if (cid.empty()) {
      if (!clean && !c.v5()) {
        refuse_(c, 2, 0x85, "empty client ID with persistent session");
        return;
      }
      char b[24];
      snprintf(b, sizeof(b), "auto-%08x", (unsigned) (++auto_id_ * 2654435761u));
      cid = b;
      if (c.v5()) assigned = cid;
    }
    // takeover: a client with the same ID is disconnected (its subscriptions
    // move to the new connection if the session is persistent; no will)
    Client *old = nullptr;
    int count = 0;
    for (auto &o : clients_) {
      if (o.get() == &c || !o->connected || o->closing) continue;
      if (o->client_id == cid)
        old = o.get();
      else
        count++;
    }
    if (old == nullptr && count >= max_clients_) {
      refuse_(c, 3, 0x89, "too many clients");
      return;
    }
    bool sp = false;
    if (old != nullptr) {
      if (!clean) {
        c.subs = old->subs;
        sp = true;
      }
      old->persist = false;
      mark_close_(*old, "replaced by a new connection with the same client ID", false);
    }
    if (clean) {
      sessions_.erase(cid);
    } else if (!sp) {
      auto it = sessions_.find(cid);
      if (it != sessions_.end()) {
        c.subs = it->second.subs;
        sessions_.erase(it);
        sp = true;
      }
    }
    c.connected = true;
    c.client_id = cid;
    c.persist = !clean;
    c.keepalive = ka;
    c.last_rx = now;
    c.has_will = will;
    c.will_retain = cf & 0x20;
    c.will_topic = wtopic;
    c.will_payload = wpayload;
    connack_(c, sp, 0, 0, assigned);
    ESP_LOGI(BROKER_TAG, "Client '%s' connected from %s (MQTT %s, keepalive %u s%s)", cid.c_str(), c.ip.c_str(),
             level == 5 ? "5" : (level == 4 ? "3.1.1" : "3.1"), (unsigned) ka, sp ? ", session resumed" : "");
    update_status_();
  }

  void on_publish_(Client &c, uint8_t flags, Reader &r) {
    const uint8_t qos = (flags >> 1) & 3;
    const bool retain = flags & 1;
    if (qos == 3) {
      mark_close_(c, "invalid QoS", true);
      return;
    }
    const std::string topic = r.str();
    uint16_t pid = 0;
    if (qos > 0) pid = r.u16();
    if (c.v5()) r.skip_properties();  // topic aliases are not offered (maximum 0)
    if (r.err() || !broker_valid_topic(topic)) {
      mark_close_(c, "invalid PUBLISH", true);
      return;
    }
    const std::string payload = r.rest();
    bool route = true;
    if (qos == 2) {
      if (c.qos2_ids.count(pid)) {
        route = false;  // duplicate of a message already delivered
      } else {
        if (c.qos2_ids.size() >= 32) c.qos2_ids.erase(c.qos2_ids.begin());
        c.qos2_ids.insert(pid);
      }
    }
    if (route) deliver_(topic, payload.data(), payload.size(), retain, &c);
    if (qos > 0) {
      std::string b;
      put_u16_(b, pid);
      send_(c, make_packet_(qos == 1 ? 0x40 : 0x50, b));
    }
  }

  void on_subscribe_(Client &c, Reader &r) {
    const uint16_t pid = r.u16();
    if (c.v5()) r.skip_properties();
    std::string codes;
    std::vector<std::string> added;
    while (!r.err() && r.left() > 0) {
      const std::string f = r.str();
      const uint8_t opt = r.u8();
      if (r.err()) break;
      const bool bad_opt = (opt & 3) == 3 || (opt & (c.v5() ? 0xC0 : 0xFC));
      if (!broker_valid_filter(f) || bad_opt || f.compare(0, 7, "$share/") == 0) {
        codes.push_back((char) (c.v5() ? (f.compare(0, 7, "$share/") == 0 ? 0x9E : 0x8F) : 0x80));
        continue;
      }
      auto it = std::find_if(c.subs.begin(), c.subs.end(), [&](const Sub &s) { return s.filter == f; });
      if (it == c.subs.end()) {
        if (c.subs.size() >= MAX_SUBSCRIPTIONS) {
          codes.push_back((char) (c.v5() ? 0x97 : 0x80));
          continue;
        }
        c.subs.push_back(Sub{f, false});
        it = c.subs.end() - 1;
      }
      it->no_local = c.v5() && (opt & 0x04);
      codes.push_back(0);  // granted QoS 0
      added.push_back(f);
    }
    if (r.err() || codes.empty()) {
      mark_close_(c, "malformed SUBSCRIBE", true);
      return;
    }
    std::string b;
    put_u16_(b, pid);
    if (c.v5()) b.push_back(0);
    b += codes;
    send_(c, make_packet_(0x90, b));
    // retained messages of the new subscriptions
    for (const auto &f : added) {
      for (const auto &e : retained_) {
        if (!broker_match(f, e.first)) continue;
        if (c.v5()) {
          const std::string &pk = *e.second.pkt;
          send_(c, make_publish_(e.first, pk.data() + e.second.payload_off, pk.size() - e.second.payload_off, true, true));
        } else {
          send_(c, e.second.pkt);
        }
      }
    }
  }

  void on_unsubscribe_(Client &c, Reader &r) {
    const uint16_t pid = r.u16();
    if (c.v5()) r.skip_properties();
    std::string codes;
    while (!r.err() && r.left() > 0) {
      const std::string f = r.str();
      if (r.err()) break;
      auto it = std::find_if(c.subs.begin(), c.subs.end(), [&](const Sub &s) { return s.filter == f; });
      codes.push_back((char) (it != c.subs.end() ? 0x00 : 0x11));
      if (it != c.subs.end()) c.subs.erase(it);
    }
    if (r.err() || codes.empty()) {
      mark_close_(c, "malformed UNSUBSCRIBE", true);
      return;
    }
    std::string b;
    put_u16_(b, pid);
    if (c.v5()) {
      b.push_back(0);
      b += codes;
    }
    send_(c, make_packet_(0xB0, b));
  }

  // route a message to every matching subscription (once per client) and keep it if retained
  void deliver_(const std::string &topic, const char *payload, size_t plen, bool retain, Client *origin) {
    n_messages_++;
    if (retain) store_retained_(topic, payload, plen);
    std::shared_ptr<const std::string> p4, p5;
    for (auto &cp : clients_) {
      Client &c = *cp;
      if (!c.connected || c.closing || c.close_after_flush) continue;
      bool match = false;
      for (const auto &s : c.subs) {
        if (s.no_local && &c == origin) continue;
        if (broker_match(s.filter, topic)) {
          match = true;
          break;
        }
      }
      if (!match) continue;
      auto &pk = c.v5() ? p5 : p4;
      if (!pk) pk = make_publish_(topic, payload, plen, false, c.v5());
      send_(c, pk, false);
    }
  }

  void store_retained_(const std::string &topic, const char *payload, size_t plen) {
    auto it = retained_.find(topic);
    if (plen == 0) {  // empty retained payload: delete
      if (it != retained_.end()) {
        retained_bytes_ -= it->second.bytes;
        retained_.erase(it);
      }
      n_retained_.store(retained_.size());
      return;
    }
    const size_t bytes = topic.size() * 2 + plen + 32;
    const size_t old = it != retained_.end() ? it->second.bytes : 0;
    if ((it == retained_.end() && retained_.size() >= MAX_RETAINED_TOPICS) ||
        retained_bytes_ - old + bytes > MAX_RETAINED_BYTES) {
      const uint32_t now = esphome::millis();
      if (retained_warn_ms_ == 0 || now - retained_warn_ms_ > 60000) {
        retained_warn_ms_ = now | 1;
        ESP_LOGW(BROKER_TAG, "Retained message on '%s' not kept: retained memory full (%u topics, %u bytes)",
                 topic.c_str(), (unsigned) retained_.size(), (unsigned) retained_bytes_);
      }
      return;
    }
    Retained e;
    e.pkt = make_publish_(topic, payload, plen, true, false, &e.payload_off);
    e.bytes = bytes;
    retained_bytes_ = retained_bytes_ - old + bytes;
    retained_[topic] = std::move(e);
    n_retained_.store(retained_.size());
  }

  // exempt: control packets and retained deliveries on subscribe are not
  // counted in the queue limit of a slow client
  void send_(Client &c, std::shared_ptr<const std::string> pkt, bool exempt = true) {
    if (c.closing) return;
    if (c.txq.empty()) c.last_tx = esphome::millis();  // the stall timer starts now
    if (!exempt) {
      if (c.tx_bytes + pkt->size() > MAX_CLIENT_QUEUE) {
        mark_close_(c, "too slow (send queue full)", true);
        return;
      }
      c.tx_bytes += pkt->size();
    }
    c.txq.push_back(OutPkt{std::move(pkt), 0, exempt});
  }

  void flush_(Client &c) {
    while (!c.txq.empty()) {
      OutPkt &e = c.txq.front();
      const std::string &s = *e.data;
      const ssize_t w = ::send(c.fd, s.data() + e.off, s.size() - e.off, MSG_DONTWAIT | MSG_NOSIGNAL);
      if (w > 0) {
        c.last_tx = esphome::millis();
        e.off += (size_t) w;
        if (e.off < s.size()) break;  // socket buffer full
        if (!e.exempt) c.tx_bytes -= s.size();
        c.txq.pop_front();
        continue;
      }
      if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) break;
      mark_close_(c, "connection lost", true);
      return;
    }
    if (c.close_after_flush && c.txq.empty()) mark_close_(c, c.close_reason.c_str(), false);
  }

  // time since t; 0 if t was taken after now (stamps set later in the same poll)
  static uint32_t age_(uint32_t now, uint32_t t) { return (int32_t) (now - t) > 0 ? now - t : 0; }

  bool congested_() const {
    for (auto &c : clients_)
      if (!c->closing && c->tx_bytes > HIGH_WATER) return true;
    return false;
  }

  void mark_close_(Client &c, const char *why, bool will) {
    if (c.closing) return;
    c.closing = true;
    if (why != c.close_reason.c_str()) c.close_reason = why;
    c.will_on_close = will && c.connected && c.has_will;
  }

  void sweep_() {
    bool changed = false;
    for (int pass = 0; pass < 4; pass++) {  // a will may close a slow client: sweep again
      bool any = false;
      for (size_t i = 0; i < clients_.size();) {
        if (!clients_[i]->closing) {
          i++;
          continue;
        }
        any = true;
        std::unique_ptr<Client> c = std::move(clients_[i]);
        clients_.erase(clients_.begin() + i);
        ::close(c->fd);
        if (c->connected) {
          ESP_LOGI(BROKER_TAG, "Client '%s' (%s) disconnected: %s", c->client_id.c_str(), c->ip.c_str(),
                   c->close_reason.c_str());
          changed = true;
          if (c->persist && !c->client_id.empty()) save_session_(c->client_id, c->subs);
        } else {
          ESP_LOGD(BROKER_TAG, "Connection from %s closed: %s", c->ip.c_str(), c->close_reason.c_str());
        }
        if (c->will_on_close) deliver_(c->will_topic, c->will_payload.data(), c->will_payload.size(), c->will_retain, nullptr);
      }
      if (!any) break;
    }
    if (changed) update_status_();
  }

  void save_session_(const std::string &cid, const std::vector<Sub> &subs) {
    if (sessions_.size() >= MAX_SESSIONS && sessions_.find(cid) == sessions_.end()) {
      auto oldest = sessions_.begin();
      for (auto it = sessions_.begin(); it != sessions_.end(); ++it)
        if (it->second.seq < oldest->second.seq) oldest = it;
      sessions_.erase(oldest);
    }
    sessions_[cid] = Session{subs, ++session_seq_};
  }

  void update_status_() {
    int n = 0;
    std::string list;
    for (auto &c : clients_) {
      if (!c->connected || c->closing) continue;
      n++;
      if (!list.empty()) list += ", ";
      list += c->client_id + (c->ip == "127.0.0.1" ? " (local)" : " (" + c->ip + ")");
    }
    if (list.size() > 250) list = list.substr(0, 247) + "...";
    n_clients_.store(n);
    char buf[96];
    if (listen_fd_ >= 0)
      snprintf(buf, sizeof(buf), "Running on port %u - %d of %d clients", (unsigned) active_.port, n, max_clients_);
    else
      snprintf(buf, sizeof(buf), "Stopped");
    std::lock_guard<std::mutex> l(mtx_);
    if (listen_fd_ >= 0 || status_.rfind("Error", 0) != 0) status_ = buf;
    client_list_ = list;
  }
  void set_status_(const std::string &s) {
    std::lock_guard<std::mutex> l(mtx_);
    status_ = s;
  }

  // shared with the main thread (mtx_)
  mutable std::mutex mtx_;
  BrokerSettings desired_;
  bool net_ready_ = false;
  std::deque<Injected> inject_q_;
  std::string status_ = "Disabled", client_list_;
  std::atomic<bool> running_{false}, task_started_{false};
  std::atomic<uint16_t> port_{0};
  std::atomic<int> n_clients_{0};
  std::atomic<size_t> n_retained_{0};
  std::atomic<uint32_t> n_messages_{0};
  int max_clients_ = TSTAT_BROKER_MAX_CLIENTS;

  // broker task only
  BrokerSettings active_;
  int listen_fd_ = -1;
  uint16_t failed_port_ = 0;
  uint32_t failed_ms_ = 0, retained_warn_ms_ = 0, auto_id_ = 0, session_seq_ = 0;
  std::vector<std::unique_ptr<Client>> clients_;
  std::map<std::string, Retained> retained_;
  size_t retained_bytes_ = 0;
  std::map<std::string, Session> sessions_;
};

inline MqttBroker &broker() {
  static MqttBroker instance;
  return instance;
}

}  // namespace tstat
