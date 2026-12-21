#include "otsim.h"

#include "esphome/core/gpio.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace esphome {
namespace otsim {

static const char *const TAG = "otsim";

// Every edge of the thermostat's output: decode in the interrupt, answer from loop().
void IRAM_ATTR OtSimComponent::gpio_isr(OtSimComponent *arg) {
  const uint32_t t = (uint32_t) esp_timer_get_time();
  const bool level = arg->isr_in_.digital_read();  // active = true (the pin is inverted in the YAML)
  if (arg->tx_busy_)
    return;
  if (arg->rx_.edge(level, t)) {
    arg->request_ = arg->rx_.frame();
    arg->have_request_ = true;
  }
}

void OtSimComponent::setup() {
  this->out_pin_->setup();
  this->out_pin_->digital_write(false);  // line at rest
  this->in_pin_->setup();
  this->isr_in_ = this->in_pin_->to_isr();
  this->in_pin_->attach_interrupt(OtSimComponent::gpio_isr, this, gpio::INTERRUPT_ANY_EDGE);
  this->last_step_ms_ = millis();
}

void OtSimComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "OpenTherm boiler simulator:");
  LOG_PIN("  Input (from the thermostat): ", this->in_pin_);
  LOG_PIN("  Output (to the thermostat): ", this->out_pin_);
  ESP_LOGCONFIG(TAG, "  Response delay: %u ms", (unsigned) this->response_delay_ms);
}

void OtSimComponent::loop() {
  const uint32_t now = millis();
  if (this->have_request_) {
    uint32_t req;
    {
      InterruptLock lock;
      req = this->request_;
      this->have_request_ = false;
    }
    char buf[64];
    otcore::describe(req, buf, sizeof(buf));
    this->last_request_ = buf;
    this->last_request_ms_ = now;
    uint32_t resp = 0;
    if (this->boiler.respond(req, resp, now)) {
      this->reply_ = resp;
      this->reply_at_ = now + this->response_delay_ms;
      this->reply_pending_ = true;
      otcore::describe(resp, buf, sizeof(buf));
      this->last_response_ = buf;
    } else {
      this->reply_pending_ = false;
      this->last_response_ = "(no response)";
    }
    ESP_LOGD(TAG, "%s -> %s", this->last_request_.c_str(), this->last_response_.c_str());
  }
  if (this->reply_pending_ && int32_t(now - this->reply_at_) >= 0) {
    this->reply_pending_ = false;
    this->send_(this->reply_);
  }
  if (now - this->last_step_ms_ >= 1000) {
    const uint32_t dt = now - this->last_step_ms_;
    this->last_step_ms_ = now;
    this->boiler.step(dt / 1000.0f, now);
  }
}

// 34 ms of busy waiting on absolute times, with the other tasks of this core
// held back (interrupts keep running): a few microseconds of jitter, far inside
// the tolerance of the thermostat, which samples the line every 200 us (the
// host test accepts up to 100 us).
void OtSimComponent::send_(uint32_t frame) {
  bool half[68];
  otcore::encode(frame, half);
  this->tx_busy_ = true;
  vTaskSuspendAll();
  const uint32_t t0 = (uint32_t) esp_timer_get_time();
  for (int i = 0; i < 68; i++) {
    this->out_pin_->digital_write(half[i]);
    while ((uint32_t) esp_timer_get_time() - t0 < uint32_t(i + 1) * 500) {
    }
  }
  this->out_pin_->digital_write(false);
  xTaskResumeAll();
  this->tx_busy_ = false;
  this->tx_frames_++;
}

}  // namespace otsim
}  // namespace esphome
