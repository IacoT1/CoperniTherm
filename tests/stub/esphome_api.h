// Minimal stand-in for the ESPHome C++ API used by the thermostat lambdas.
// Signatures follow ESPHome 2025.x/2026.x public headers.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include <initializer_list>
#include <utility>
#include <algorithm>

#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
namespace esphome {
uint32_t millis();
uint32_t micros();
template<typename T> class optional {
 public:
  optional() = default;
  optional(T v) : v_(v), has_(true) {}
  bool has_value() const { return has_; }
  T value() const { return v_; }
  T value_or(T d) const { return has_ ? v_ : d; }
  T operator*() const { return v_; }
 private:
  T v_{}; bool has_ = false;
};
class Application { public: const std::string &get_name() const; };
extern Application App;
struct Color { Color(); Color(uint8_t r, uint8_t g, uint8_t b); uint8_t r, g, b; };

namespace sensor { class Sensor { public: float state; void publish_state(float); bool has_state() const; }; }
namespace binary_sensor { class BinarySensor { public: bool state; void publish_state(bool); bool has_state() const; void invalidate_state(); }; }
namespace text_sensor { class TextSensor { public: std::string state; void publish_state(const std::string &); bool has_state() const; }; }
namespace switch_ { class Switch { public: bool state; void turn_on(); void turn_off(); void toggle(); }; }
namespace number {
struct NumberTraits { float get_min_value() const; float get_max_value() const; float get_step() const; };
class NumberCall { public: NumberCall &set_value(float v); void perform(); };
class Number { public: float state; NumberTraits traits; NumberCall make_call(); };
}
namespace select {
class SelectCall { public: SelectCall &set_index(size_t i); SelectCall &set_option(const std::string &o); void perform(); };
class Select { public: optional<size_t> active_index() const; size_t size() const; SelectCall make_call(); };
}
namespace text {
struct TextTraits { int get_max_length() const; int get_min_length() const; };
class TextCall { public: TextCall &set_value(const std::string &v); void perform(); };
class Text { public: std::string state; TextTraits traits; TextCall make_call(); void publish_state(const std::string &state); };
}
namespace button { class Button { public: void press(); }; }
namespace output { class BinaryOutput { public: void turn_on(); void turn_off(); void set_inverted(bool inverted); bool is_inverted() const; }; }
namespace light {
class ESPColorView { public: ESPColorView &operator=(const Color &c); };
class AddressableLight { public: ESPColorView operator[](int32_t index); int32_t size() const; };
class LightState {};
}
namespace script {
template<typename... Ts> class Script { public: void execute(Ts... x); void stop(); bool is_running(); };
}
namespace globals {
template<typename T> class GlobalsComponent { public: T &value(); };
}
namespace captive_portal {
class CaptivePortal { public: bool is_active() const; };
extern CaptivePortal *global_captive_portal;
}
namespace wifi {
class WiFiComponent { public: bool is_connected(); };
extern WiFiComponent *global_wifi_component;
}
namespace web_server_base {
class WebServerBase { public: void set_auth_username(const char *u); void set_auth_password(const char *p); };
extern WebServerBase *global_web_server_base;
}
namespace sht3xd { class SHT3XDComponent {}; }
namespace opentherm {
struct OpenthermData { uint8_t type; uint8_t id; uint8_t valueHB; uint8_t valueLB; };
class OpenthermHub { public: bool is_failed() const; };
}
}  // namespace esphome
