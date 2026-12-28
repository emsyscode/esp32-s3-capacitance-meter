#pragma once
#include <driver/pulse_cnt.h>
#include <esp_timer.h>
#include "Meter.h"

namespace counter {
constexpr int pulsePin = 7, limit = 30000;
inline pcnt_unit_handle_t unit = nullptr;
inline pcnt_channel_handle_t channel = nullptr;
inline volatile uint32_t first = 0, second = 0;
inline uint32_t startUs = 0;
inline bool running = false;
inline int edges = 0;

// Only two thresholds per hardware rollover, even with an empty socket.
// The driver's accumulator handles the limit event.
static bool IRAM_ATTR reached(pcnt_unit_handle_t, const pcnt_watch_event_data_t *event, void *) {
  if (event->watch_point_value == 1) first = uint32_t(esp_timer_get_time());
  if (event->watch_point_value == 2) second = uint32_t(esp_timer_get_time());
  return false;
}

inline bool begin() {
  pcnt_unit_config_t config = {};
  config.low_limit = -limit;
  config.high_limit = limit;
  config.flags.accum_count = 1;
  if (pcnt_new_unit(&config, &unit) != ESP_OK) return false;
  pcnt_chan_config_t input = {};
  input.edge_gpio_num = pulsePin;
  input.level_gpio_num = -1;
  pcnt_event_callbacks_t callbacks = {};
  callbacks.on_reach = reached;
  return pcnt_new_channel(unit, &input, &channel) == ESP_OK &&
         pcnt_channel_set_edge_action(channel, PCNT_CHANNEL_EDGE_ACTION_INCREASE,
                                     PCNT_CHANNEL_EDGE_ACTION_HOLD) == ESP_OK &&
         pcnt_unit_add_watch_point(unit, limit) == ESP_OK &&
         pcnt_unit_add_watch_point(unit, 1) == ESP_OK &&
         pcnt_unit_add_watch_point(unit, 2) == ESP_OK &&
         pcnt_unit_register_event_callbacks(unit, &callbacks, nullptr) == ESP_OK &&
         pcnt_unit_enable(unit) == ESP_OK;
}
inline void cancel() {
  if (running) pcnt_unit_stop(unit);
  running = false;
}
inline bool start() {
  first = 0;
  second = 0;
  edges = 0;
  if (pcnt_unit_clear_count(unit) != ESP_OK) return false;
  startUs = uint32_t(esp_timer_get_time());
  running = pcnt_unit_start(unit) == ESP_OK;
  return running;
}
inline bool poll(double &period) {
  uint32_t elapsed = uint32_t(esp_timer_get_time()) - startUs;
  if (elapsed < meter::gateUs) return false;
  pcnt_unit_get_count(unit, &edges);
  if (!meter::done(elapsed, edges)) return false;
  cancel();
  elapsed = uint32_t(esp_timer_get_time()) - startUs;
  pcnt_unit_get_count(unit, &edges);
  period = meter::periodUs(elapsed, edges, first, second);
  return true;
}
} // namespace counter
