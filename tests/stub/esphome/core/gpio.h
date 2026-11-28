#pragma once
#include "../../esphome_api.h"
#include "log.h"
namespace esphome {
namespace gpio {
enum InterruptType : uint8_t { INTERRUPT_RISING_EDGE = 1, INTERRUPT_FALLING_EDGE = 2, INTERRUPT_ANY_EDGE = 3 };
}
class ISRInternalGPIOPin {
 public:
  bool digital_read();
  void digital_write(bool value);
};
class InternalGPIOPin {
 public:
  void setup();
  bool digital_read();
  void digital_write(bool value);
  ISRInternalGPIOPin to_isr() const;
  std::string dump_summary() const;
  template<typename T> void attach_interrupt(void (*func)(T *), T *arg, gpio::InterruptType type) const;
};
}  // namespace esphome
#define LOG_PIN(prefix, pin) ESP_LOGCONFIG(TAG, prefix "%s", (pin)->dump_summary().c_str())
