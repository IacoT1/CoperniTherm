#pragma once
// ESPHome component of the OpenTherm boiler simulator (opentherm-boiler-sim.yaml).
// The protocol and the boiler model are in otsim_core.h; this file only connects
// them to the two GPIOs:
//   in_pin  <- OpenTherm output of the thermostat (configured inverted: the
//              thermostat drives it LOW for "active", HIGH at rest)
//   out_pin -> OpenTherm input of the thermostat (HIGH = active, LOW at rest)
// which is what the OpenTherm adapter would present to the thermostat.

#include "esphome/core/component.h"
#include "esphome/core/hal.h"

#ifndef OTCORE_IRAM
#define OTCORE_IRAM IRAM_ATTR
#endif
#include "otsim_core.h"

#include <string>

namespace esphome {
namespace otsim {

class OtSimComponent : public Component {
 public:
  void set_in_pin(InternalGPIOPin *pin) { this->in_pin_ = pin; }
  void set_out_pin(InternalGPIOPin *pin) { this->out_pin_ = pin; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }

  otcore::Boiler boiler;
  uint32_t response_delay_ms = 100;  // OpenTherm allows 20..800 ms

  // link and statistics, for the YAML entities
  uint32_t rx_frames() const { return this->rx_.frames(); }
  uint32_t rx_errors() const { return this->rx_.errors(); }
  uint32_t tx_frames() const { return this->tx_frames_; }
  uint32_t ms_since_request() const { return this->last_request_ms_ ? millis() - this->last_request_ms_ : UINT32_MAX; }
  const std::string &last_request() const { return this->last_request_; }
  const std::string &last_response() const { return this->last_response_; }
  void reset_stats() {
    this->boiler.reset_stats();
    this->rx_.reset_stats();
    this->tx_frames_ = 0;
  }

 protected:
  static void gpio_isr(OtSimComponent *arg);
  void send_(uint32_t frame);

  InternalGPIOPin *in_pin_{nullptr};
  InternalGPIOPin *out_pin_{nullptr};
  ISRInternalGPIOPin isr_in_;
  otcore::ManchesterRx rx_;
  volatile bool tx_busy_{false};
  volatile bool have_request_{false};
  volatile uint32_t request_{0};

  bool reply_pending_{false};
  uint32_t reply_{0};
  uint32_t reply_at_{0};
  uint32_t last_request_ms_{0};
  uint32_t last_step_ms_{0};
  uint32_t tx_frames_{0};
  std::string last_request_;
  std::string last_response_;
};

}  // namespace otsim
}  // namespace esphome
