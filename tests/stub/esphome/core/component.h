#pragma once
#include "../../esphome_api.h"
namespace esphome {
namespace setup_priority { extern const float HARDWARE; }
class Component {
 public:
  virtual ~Component() = default;
  virtual void setup() {}
  virtual void loop() {}
  virtual void dump_config() {}
  virtual float get_setup_priority() const { return 0.0f; }
};
}  // namespace esphome
