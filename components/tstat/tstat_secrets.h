#pragma once
// Passwords of the thermostat (MQTT, built-in MQTT server, web login of the installer and of the user).
//
// They are stored in the flash by their text entities, but the state of an entity is readable by every client
// of the ESPHome API (port 6053), in clear text. So the state of these entities is always empty: the value is
// kept here, out of reach of every interface, and it can only be written.
//  - at boot the entity loads the value from the flash and publishes it once: take() keeps it and the entity
//    is emptied at once, before the network starts
//  - later writes go through set(): the entity saves the value in the flash without publishing it

#include <cstdint>
#include <string>

namespace tstat {

enum class Secret : uint8_t { MQTT, MQTT_SERVER, WEB, WEB_USER };

class SecretValue {
 public:
  // value published by the entity; false = nothing to do (it is the empty state that follows take())
  bool take(const std::string &v) {
    if (v.empty()) return false;
    value_ = v;
    return true;
  }
  void set(const std::string &v) { value_ = v; }
  const std::string &value() const { return value_; }

 protected:
  std::string value_;
};

inline SecretValue &secret(Secret which) {
  static SecretValue values[4];
  return values[static_cast<uint8_t>(which)];
}

}  // namespace tstat
