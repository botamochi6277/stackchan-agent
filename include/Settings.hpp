#pragma once
// User settings of the Settings screen (see ui.md). The face index is kept by
// FaceSettings.hpp. No Arduino dependency: tested on the PC
// (test/test_ui_settings.cpp). The storage is in SettingsStore.hpp.
//
// NVS keys (namespace kNamespace of FaceSettings.hpp), one per value so that a
// key added later does not break stored data (a missing key = the default):
//   "vol"      uint8  speaker volume, 0 to 255
//   "bright"   uint8  screen brightness, kBrightnessMin to 255
//   "ui_to"    uint8  index into kScreenTimeoutsSec
//   "silent"   uint8  1 = silent mode: no voice, no servo motion
#include <stdint.h>

namespace stackchan::settings {

constexpr const char* kKeyVolume = "vol";
constexpr const char* kKeyBrightness = "bright";
constexpr const char* kKeyScreenTimeout = "ui_to";
constexpr const char* kKeySilent = "silent";

constexpr uint8_t kBrightnessMin = 16;  // lower values make the UI unreadable
constexpr uint8_t kStep = 16;           // one tap of - / + on a slider

// seconds without touch before a screen returns to the face; 0 = never
constexpr uint16_t kScreenTimeoutsSec[] = {15, 30, 60, 120, 0};
constexpr uint8_t kNumScreenTimeouts = 5;

struct UiSettings {
  uint8_t volume = 128;
  uint8_t brightness = 150;
  uint8_t screen_timeout_idx = 2;  // 60 s
  uint8_t silent = 0;              // 1 = no voice and no servo motion
};

inline bool operator==(const UiSettings& a, const UiSettings& b) {
  return a.volume == b.volume && a.brightness == b.brightness &&
         a.screen_timeout_idx == b.screen_timeout_idx && a.silent == b.silent;
}

/// Bring every value into its valid range (after reading the storage).
inline UiSettings sanitize(UiSettings s) {
  UiSettings d;
  if (s.brightness < kBrightnessMin) s.brightness = kBrightnessMin;
  if (s.silent > 1) s.silent = d.silent;
  if (s.screen_timeout_idx >= kNumScreenTimeouts) {
    s.screen_timeout_idx = d.screen_timeout_idx;
  }
  return s;
}

/// value + delta steps, kept in [lo, hi]
inline uint8_t stepValue(uint8_t value, int delta, uint8_t lo, uint8_t hi) {
  int v = static_cast<int>(value) + delta;
  if (v < lo) v = lo;
  if (v > hi) v = hi;
  return static_cast<uint8_t>(v);
}

/// next entry of kScreenTimeoutsSec, wrapping around
inline uint8_t nextScreenTimeout(uint8_t idx) {
  return static_cast<uint8_t>((idx + 1) % kNumScreenTimeouts);
}

/// milliseconds for the index; 0 = never
inline uint32_t screenTimeoutMs(uint8_t idx) {
  if (idx >= kNumScreenTimeouts) idx = UiSettings().screen_timeout_idx;
  return static_cast<uint32_t>(kScreenTimeoutsSec[idx]) * 1000u;
}

}  // namespace stackchan::settings
