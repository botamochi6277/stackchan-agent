#pragma once
// Values shown by the Status screen (see ui.md). Plain data, filled by main.cpp.
#include <stdint.h>
#include <stdio.h>

namespace stackchan::ui {

struct StatusSnapshot {
  int battery_percent = -1;  // -1 = unknown
  bool charging = false;
  int battery_mv = 0;
  const char* behavior_state = "?";
  const char* expression = "?";
  float noise_floor = 0.0f;  // room noise level of the microphone (int16 RMS)
  uint32_t uptime_s = 0;
  uint32_t free_heap = 0;
  uint32_t free_psram = 0;
};

/// "h:mm:ss" (hours are not limited to 24)
inline void formatUptime(uint32_t seconds, char* out, unsigned size) {
  unsigned long h = seconds / 3600;
  unsigned m = (seconds / 60) % 60;
  unsigned s = seconds % 60;
  snprintf(out, size, "%lu:%02u:%02u", h, m, s);
}

}  // namespace stackchan::ui
