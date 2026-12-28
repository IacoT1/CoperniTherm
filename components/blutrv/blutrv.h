#pragma once

// CoperniTherm: the ESPHome side of trv_core.h (Bluetooth radio, flash, page, MQTT).
// Loaded by valves.yaml; without it the thermostat has no valves and no Bluetooth.

#include "esphome/core/defines.h"
#ifdef USE_ESP32

#include "trv_core.h"

#include "esphome/components/tstat/tstat_core.h"

#include "esphome/components/esp32_ble/ble.h"
#include "esphome/components/esp32_ble_client/ble_client_base.h"
#include "esphome/components/esp32_ble_tracker/esp32_ble_tracker.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/application.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"

#include <cmath>
#include <cstring>
#include <vector>

namespace blutrv {

static const char *const TAG = "valves";

// Why a pairing or an encryption was refused
inline std::string reason_text(int reason) {
  const char *text = "";
  switch (reason) {
    case ESP_AUTH_SMP_PASSKEY_FAIL: text = " wrong PIN"; break;
    case ESP_AUTH_SMP_PAIR_AUTH_FAIL: text = " authentication requirements"; break;
    case ESP_AUTH_SMP_PAIR_NOT_SUPPORT: text = " pairing not accepted now"; break;
    case ESP_AUTH_SMP_UNKNOWN_ERR: text = " not specified"; break;
    case ESP_AUTH_SMP_REPEATED_ATTEMPT: text = " too many attempts, wait"; break;
    case ESP_AUTH_SMP_ENC_FAIL: text = " key refused"; break;
    case ESP_AUTH_SMP_RSP_TIMEOUT: text = " no answer"; break;
    case ESP_AUTH_SMP_CONN_TOUT: text = " link closed by the valve"; break;
    default: break;
  }
  return fmt("reason 0x%02x%s", reason, text);
}

inline uint64_t parse_mac(const std::string &s) {
  uint64_t a = 0;
  int digits = 0;
  for (char c : s) {
    int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    if (d < 0)
      continue;
    a = a << 4 | (uint64_t) d;
    digits++;
  }
  return digits == 12 ? a : 0;
}

class Hub;
inline Hub *global_hub{nullptr};  // NOLINT: the thermostat reaches the valves through it

class Client final : public esphome::esp32_ble_client::BLEClientBase {
 public:
  void set_hub(Hub *hub) { this->hub_ = hub; }
  uint16_t mtu() const { return this->mtu_; }
  void reset_mtu() { this->mtu_ = 23; }
  bool ready() const { return this->gattc_if_ != ESP_GATT_IF_NONE; }

  bool parse_device(const esphome::esp32_ble_tracker::ESPBTDevice &device) override;
  bool gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                           esp_ble_gattc_cb_param_t *param) override;
  void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) override;

 protected:
  Hub *hub_{nullptr};
};

class Hub final : public esphome::Component, public Port {
 public:
  explicit Hub(Client *client) : engine(*this), client_(client) {
    client->set_hub(this);
    global_hub = this;
  }

  Engine engine;

  void set_output_switch(esphome::switch_::Switch *s) { this->output_ = s; }
  void set_state_sensor(esphome::text_sensor::TextSensor *s) { this->state_ = s; }

  // ---------- from the thermostat ----------

  // The "TRV output" switch
  bool output() const { return this->output_ != nullptr && this->output_->state; }
  void set_output(bool on) {
    if (this->output_ == nullptr || this->output_->state == on)
      return;
    if (on)
      this->output_->turn_on();
    else
      this->output_->turn_off();
  }
  // Every control step: the valves follow `fraction` (0..1) while `on`, a new opening at most once per cycle
  void drive(bool on, float fraction, uint32_t cycle_ms) {
    const int pos = std::isnan(fraction) ? 0 : (int) std::lround(fraction * 100.0f);
    this->engine.drive(on, pos, cycle_ms);
  }

  // From the page, through the "Valve command" text: pair, pair:PIN, forget:MAC, calibrate:MAC, name:MAC:text
  bool command(const std::string &cmd) {
    const size_t c = cmd.find(':');
    const std::string verb = cmd.substr(0, c);
    const std::string rest = c == std::string::npos ? std::string() : cmd.substr(c + 1);
    if (verb == "pair") {
      long pin = -1;
      if (!rest.empty()) {
        char *end = nullptr;
        pin = std::strtol(rest.c_str(), &end, 10);
        if (end == rest.c_str() || *end != '\0' || pin < 0 || pin > 999999)
          return false;
      }
      ESP_LOGI(TAG, "Pairing%s", pin >= 0 ? " with a PIN" : "");
      this->engine.request_pairing(pin);
      return true;
    }
    // the address has colons too: AA:BB:CC:DD:EE:FF, then ":" and the name
    const int slot = this->slot_(parse_mac(rest.substr(0, 17)));
    if (slot < 0)
      return false;
    if (verb == "forget") {
      ESP_LOGI(TAG, "Forget %s", this->engine.valves[slot].name.c_str());
      this->engine.forget(slot);
    } else if (verb == "calibrate") {
      ESP_LOGI(TAG, "Calibrate %s", this->engine.valves[slot].name.c_str());
      this->engine.calibrate(slot);
    } else if (verb == "name" && rest.size() > 18 && rest[17] == ':') {
      this->engine.rename(slot, rest.substr(18));
    } else {
      return false;
    }
    this->publish_(true);
    return true;
  }

  // For the MQTT "state" message
  std::string mqtt_json() const {
    std::string r = "[";
    for (const auto &v : this->engine.valves) {
      if (!v.used)
        continue;
      if (r.size() > 1)
        r += ",";
      const int slot = (int) (&v - this->engine.valves);
      r += "{\"name\":" + json_text(v.name) + ",\"address\":\"" + mac_text(v.address) + "\"";
      r += ",\"position\":" + (v.position < 0 ? std::string("null") : std::to_string(v.position));
      r += ",\"battery\":" + (v.battery < 0 ? std::string("null") : std::to_string(v.battery));
      r += ",\"temperature\":" + (std::isnan(v.temperature) ? std::string("null") : fmt("%.1f", v.temperature));
      r += ",\"rssi\":" + (v.last_adv ? std::to_string(v.rssi) : std::string("null"));
      r += std::string(",\"state\":\"") + this->engine.state_key(slot) + "\"}";
    }
    return r + "]";
  }

  // ---------- ESPHome ----------

  float get_setup_priority() const override { return esphome::setup_priority::AFTER_BLUETOOTH; }

  void setup() override {
    auto &link = tstat::valves_link();  // the thermostat reaches the valves through it
    link.output = [this]() { return this->output(); };
    link.set_output = [this](bool on) { this->set_output(on); };
    link.drive = [this](bool on, float fraction, uint32_t cycle_ms) { this->drive(on, fraction, cycle_ms); };
    link.mqtt = [this]() { return this->mqtt_json(); };
    this->pref_ = esphome::global_preferences->make_preference<Saved>(0x434F5456UL, true);  // "COTV"
    Saved s{};
    if (this->pref_.load(&s)) {
      for (int i = 0; i < MAX_VALVES; i++) {
        const auto &e = s.v[i];
        if ((e.flags & 1) && e.address != 0)
          this->engine.restore(i, e.address, e.address_type, std::string(e.name, strnlen(e.name, VALVE_NAME_MAX)), e.flags & 2);
      }
    }
  }

  void loop() override {
    const uint32_t now = esphome::millis();
    this->watch_link_();
    this->engine.tick(now);
    if (this->output() && this->engine.count() == 0) {  // no valve: the output would only force the PID
      ESP_LOGI(TAG, "No valve paired: radiator valves output off");
      this->set_output(false);
    }
    this->power_(now);
    this->publish_(false);
  }

  void dump_config() override {
    ESP_LOGCONFIG(TAG, "Radiator valves (Shelly BLU TRV): %d paired", this->engine.count());
    for (const auto &v : this->engine.valves)
      if (v.used)
        ESP_LOGCONFIG(TAG, "  %s: %s", v.name.c_str(), mac_text(v.address).c_str());
  }

  // ---------- Port ----------

  bool ready() override {
    auto *ble = esphome::esp32_ble::global_ble;
    return ble != nullptr && ble->is_active() && this->client_->ready() &&
           this->client_->state() == ClientState::IDLE;
  }
  bool connect(uint64_t address, uint8_t address_type) override {
    if (!this->ready())
      return false;
    this->client_->reset_mtu();
    this->client_->set_address(address);
    this->client_->set_remote_addr_type((esp_ble_addr_type_t) address_type);
    this->handles_[0] = this->handles_[1] = this->handles_[2] = 0;
    this->down_reason_ = "no answer";
    this->watched_ = ClientState::DISCOVERED;
    this->client_->set_state(ClientState::DISCOVERED);  // the tracker stops the scan and connects
    return true;
  }
  void disconnect() override { this->client_->disconnect(); }
  bool secure() override { return this->client_->pair() == ESP_OK; }
  void forget_bond(uint64_t address) override {
    auto *ble = esphome::esp32_ble::global_ble;
    if (ble == nullptr || !ble->is_active()) {  // with the radio off the key goes at the next start
      this->stale_bonds_.push_back(address);
      return;
    }
    esp_bd_addr_t a;
    for (int i = 0; i < 6; i++)
      a[i] = address >> (40 - 8 * i);
    int n = esp_ble_get_bond_device_num();  // only a key that exists: nothing to remove, nothing in the log
    if (n <= 0)
      return;
    std::vector<esp_ble_bond_dev_t> list(n);
    if (esp_ble_get_bond_device_list(&n, list.data()) == ESP_OK) {
      bool found = false;
      for (int i = 0; i < n && !found; i++)
        found = std::memcmp(list[i].bd_addr, a, sizeof(a)) == 0;
      if (!found)
        return;
    }
    ESP_LOGI(TAG, "%s: old Bluetooth key removed (ESPHome then logs \"GAP event type: 23\", expected)",
             mac_text(address).c_str());
    esp_ble_remove_bond_device(a);
  }
  void security(int profile) override {
    // In the order of the names in trv_core.h: what Bluedroid asks for when nobody sets it; secure
    // connections and bonding; the same, as a device with a keyboard (the valve can ask for its PIN);
    // without secure connections
    static const esp_ble_auth_req_t AUTH[PROFILES] = {ESP_LE_AUTH_REQ_SC_MITM_BOND, ESP_LE_AUTH_REQ_SC_BOND,
                                                      ESP_LE_AUTH_REQ_SC_MITM_BOND, ESP_LE_AUTH_BOND};
    esp_ble_auth_req_t auth = AUTH[profile];
    esp_ble_io_cap_t io = profile == PROFILE_KEYBOARD ? ESP_IO_CAP_IN : ESP_IO_CAP_NONE;
    if (esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth, sizeof(auth)) != ESP_OK ||
        esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &io, sizeof(io)) != ESP_OK)
      this->log('E', "Security parameters not set");
  }
  void scan_active(bool on) override {
    auto *tracker = esphome::esp32_ble_tracker::global_esp32_ble_tracker;
    if (tracker == nullptr || tracker->get_scan_active() == on)
      return;
    tracker->set_scan_active(on);
    auto *ble = esphome::esp32_ble::global_ble;
    if (ble == nullptr || !ble->is_active())
      return;  // used when the scan starts
    tracker->stop_scan();
    tracker->set_scan_continuous(true);  // starts again by itself, in the new mode
  }
  bool write(Chr c, const uint8_t *data, size_t len) override {
    const uint16_t handle = this->handles_[(int) c];
    return handle != 0 && esp_ble_gattc_write_char(this->client_->get_gattc_if(), this->client_->get_conn_id(), handle,
                                                   len, const_cast<uint8_t *>(data), ESP_GATT_WRITE_TYPE_RSP,
                                                   ESP_GATT_AUTH_REQ_NONE) == ESP_OK;
  }
  bool read(Chr c) override {
    const uint16_t handle = this->handles_[(int) c];
    return handle != 0 && esp_ble_gattc_read_char(this->client_->get_gattc_if(), this->client_->get_conn_id(), handle,
                                                  ESP_GATT_AUTH_REQ_NONE) == ESP_OK;
  }
  size_t chunk() override { return this->client_->mtu() - 3; }
  void log(char level, const std::string &text) override {
    if (level == 'E')
      ESP_LOGE(TAG, "%s", text.c_str());
    else if (level == 'W')
      ESP_LOGW(TAG, "%s", text.c_str());
    else if (level == 'I')
      ESP_LOGI(TAG, "%s", text.c_str());
    else
      ESP_LOGD(TAG, "%s", text.c_str());
  }
  void save() override {
    Saved s{};
    for (int i = 0; i < MAX_VALVES; i++) {
      const Valve &v = this->engine.valves[i];
      if (!v.used)
        continue;
      s.v[i].address = v.address;
      s.v[i].address_type = v.address_type;
      s.v[i].flags = 1 | (v.driven ? 2 : 0);
      std::strncpy(s.v[i].name, v.name.c_str(), VALVE_NAME_MAX);
    }
    this->pref_.save(&s);
    esphome::global_preferences->sync();
    this->publish_(true);
  }

  // ---------- from the client ----------

  void on_device(const esphome::esp32_ble_tracker::ESPBTDevice &device) {
    const auto &r = device.get_scan_result();
    const size_t len = (size_t) r.adv_data_len + r.scan_rsp_len;
    if (len > sizeof(r.ble_adv))
      return;
    const Adv a = decode_adv(r.ble_adv, len);
    if (a.trv)
      this->engine.on_adv(device.address_uint64(), (uint8_t) device.get_address_type(), device.get_rssi(), a);
  }
  void on_link_reason(const std::string &reason) { this->down_reason_ = reason; }

 protected:
  using ClientState = esphome::esp32_ble_tracker::ClientState;
  struct Saved {
    struct Entry {
      uint64_t address;
      uint8_t address_type;
      uint8_t flags;  // 1 = used, 2 = driven
      char name[VALVE_NAME_MAX + 1];
    } __attribute__((packed)) v[MAX_VALVES];
  } __attribute__((packed));

  int slot_(uint64_t address) const {
    if (address == 0)
      return -1;
    for (int i = 0; i < MAX_VALVES; i++)
      if (this->engine.valves[i].used && this->engine.valves[i].address == address)
        return i;
    return -1;
  }

  // Bluetooth only while there is something to do: without valves it costs nothing at run time
  void power_(uint32_t now) {
    auto *ble = esphome::esp32_ble::global_ble;
    if (ble == nullptr)
      return;
    if (this->engine.radio_needed()) {
      this->idle_since_ = 0;
      if (!ble->is_active() && !this->asked_on_) {
        ESP_LOGI(TAG, "Bluetooth on");
        this->asked_on_ = true;
        ble->enable();
      }
    } else if (ble->is_active()) {
      if (this->idle_since_ == 0) {
        this->idle_since_ = now | 1;
      } else if (now - this->idle_since_ > 30000 && this->client_->state() == ClientState::IDLE) {
        ESP_LOGI(TAG, "Bluetooth off: nothing to do");
        this->idle_since_ = 0;
        ble->disable();
      }
    }
    if (ble->is_active()) {
      this->asked_on_ = false;
      for (uint64_t address : this->stale_bonds_)
        this->forget_bond(address);
      this->stale_bonds_.clear();
    }
  }

  void publish_(bool now_please) {
    if (this->state_ == nullptr)
      return;
    const uint32_t now = esphome::millis();
    if (!now_please && now - this->published_at_ < 2000)
      return;
    this->published_at_ = now;
    const std::string s = this->page_json_(now);
    if (!this->state_->has_state() || this->state_->state != s)
      this->state_->publish_state(s);
  }

  // For the page: what each valve is doing, and the pairing
  std::string page_json_(uint32_t now) const {
    const Engine &e = this->engine;
    std::string r = std::string("{\"out\":") + (this->output() ? "1" : "0") + ",\"want\":" + std::to_string(e.wanted());
    r += std::string(",\"pair\":\"") + pair_key(e.pairing) + "\"";
    if (e.pair_address != 0)
      r += ",\"pa\":\"" + mac_text(e.pair_address) + "\"";
    r += ",\"v\":[";
    bool first = true;
    for (int i = 0; i < MAX_VALVES; i++) {
      const Valve &v = e.valves[i];
      if (!v.used)
        continue;
      r += first ? "{" : ",{";
      first = false;
      r += "\"a\":\"" + mac_text(v.address) + "\",\"n\":" + json_text(v.name);
      r += ",\"p\":" + std::to_string(v.position) + ",\"b\":" + std::to_string(v.battery);
      r += ",\"t\":" + (std::isnan(v.temperature) ? std::string("null") : fmt("%.1f", v.temperature));
      r += ",\"s\":" + std::to_string(v.rssi);
      r += ",\"h\":" + (v.last_adv ? std::to_string((now - v.last_adv) / 1000) : std::string("-1"));
      r += ",\"c\":" + (v.contact ? std::to_string((now - v.contact) / 1000) : std::string("-1"));
      r += ",\"m\":" + json_text(v.model) + ",\"f\":" + json_text(v.firmware) + ",\"e\":" + json_text(v.errors);
      r += std::string(",\"st\":\"") + e.state_key(i) + "\",\"x\":" + json_text(v.problem) + "}";
    }
    return r + "]}";
  }

  void watch_link_() {
    const ClientState s = this->client_->state();
    if (s == this->watched_)
      return;
    const ClientState before = this->watched_;
    this->watched_ = s;
    if (s == ClientState::ESTABLISHED) {
      this->find_handles_();
      this->engine.link_up();
      if (this->client_->is_paired())
        this->engine.secured(true, "");
    } else if (s == ClientState::DISCONNECTING) {
      this->engine.link_lost(this->down_reason_);  // ignored when the engine asked for it
    } else if (s == ClientState::IDLE && before != ClientState::INIT) {
      this->engine.link_down(this->down_reason_);
    }
  }

  void find_handles_() {
    using UUID = esphome::esp32_ble_tracker::ESPBTUUID;
    static const char *const SERVICE = "5f6d4f53-5f52-5043-5f53-56435f49445f";
    static const char *const CHARACTERISTICS[3] = {
        "5f6d4f53-5f52-5043-5f74-785f63746c5f",  // tx_ctl: length of the request
        "5f6d4f53-5f52-5043-5f64-6174615f5f5f",  // data
        "5f6d4f53-5f52-5043-5f72-785f63746c5f",  // rx_ctl: length of the answer
    };
    for (int i = 0; i < 3; i++) {
      auto *c = this->client_->get_characteristic(UUID::from_raw(SERVICE), UUID::from_raw(CHARACTERISTICS[i]));
      this->handles_[i] = c == nullptr ? 0 : c->handle;
      if (c == nullptr)
        this->log('E', std::string("Characteristic not found: ") + CHARACTERISTICS[i]);
    }
  }

  Client *client_;
  esphome::switch_::Switch *output_{nullptr};
  esphome::text_sensor::TextSensor *state_{nullptr};
  esphome::ESPPreferenceObject pref_;
  ClientState watched_{ClientState::INIT};
  uint16_t handles_[3]{};
  std::string down_reason_;
  std::vector<uint64_t> stale_bonds_;
  uint32_t idle_since_{0}, published_at_{0};
  bool asked_on_{false};
};

// ---------------------------------------------------------------- client

inline bool Client::parse_device(const esphome::esp32_ble_tracker::ESPBTDevice &device) {
  if (this->hub_ != nullptr)
    this->hub_->on_device(device);
  return false;  // the engine decides when to connect
}

inline bool Client::gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                                        esp_ble_gattc_cb_param_t *param) {
  if (!BLEClientBase::gattc_event_handler(event, gattc_if, param))
    return false;
  if (this->hub_ == nullptr)
    return true;
  switch (event) {
    case ESP_GATTC_OPEN_EVT:
      if (param->open.status != ESP_GATT_OK)
        this->hub_->on_link_reason(fmt("status %d", param->open.status));
      break;
    case ESP_GATTC_DISCONNECT_EVT:
      this->hub_->on_link_reason(fmt("reason 0x%02x", param->disconnect.reason));
      break;
    case ESP_GATTC_WRITE_CHAR_EVT:
      this->hub_->engine.written(param->write.status == ESP_GATT_OK, param->write.status);
      break;
    case ESP_GATTC_READ_CHAR_EVT:
      this->hub_->engine.received(param->read.status == ESP_GATT_OK, param->read.status, param->read.value,
                                  param->read.value_len);
      break;
    default:
      break;
  }
  return true;
}

inline void Client::gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
  BLEClientBase::gap_event_handler(event, param);
  if (this->hub_ == nullptr)
    return;
  if (event == ESP_GAP_BLE_AUTH_CMPL_EVT && this->check_addr(param->ble_security.auth_cmpl.bd_addr)) {
    const auto &a = param->ble_security.auth_cmpl;
    this->hub_->engine.secured(a.success, a.success ? "" : reason_text(a.fail_reason));
  } else if (event == ESP_GAP_BLE_NC_REQ_EVT && this->check_addr(param->ble_security.key_notif.bd_addr)) {
    esp_ble_confirm_reply(param->ble_security.key_notif.bd_addr, true);
  } else if (event == ESP_GAP_BLE_PASSKEY_REQ_EVT && this->check_addr(param->ble_security.ble_req.bd_addr)) {
    const long pin = this->hub_->engine.passkey();
    esp_ble_passkey_reply(param->ble_security.ble_req.bd_addr, pin >= 0, pin >= 0 ? (uint32_t) pin : 0);
  }
}

}  // namespace blutrv

#endif  // USE_ESP32
