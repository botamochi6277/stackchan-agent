#pragma once

#include <Preferences.h>
#include <M5Unified.h>

#include "FaceSettings.hpp"  // kNamespace
#include "Settings.hpp"

namespace stackchan::settings {

/// Keeps UiSettings in the NVS flash. Writes only the values that changed.
class SettingsStore {
 public:
  UiSettings load() {
    UiSettings s;
    Preferences prefs;
    if (!prefs.begin(kNamespace, true)) {  // read only: no namespace is created
      return s;
    }
    s.volume = prefs.getUChar(kKeyVolume, s.volume);
    s.brightness = prefs.getUChar(kKeyBrightness, s.brightness);
    s.screen_timeout_idx =
        prefs.getUChar(kKeyScreenTimeout, s.screen_timeout_idx);
    s.silent = prefs.getUChar(kKeySilent, s.silent);
    prefs.end();
    return sanitize(s);
  }

  void save(const UiSettings& s) {
    Preferences prefs;
    if (!prefs.begin(kNamespace, false)) {
      M5_LOGW("settings: NVS is not available");
      return;
    }
    put(prefs, kKeyVolume, s.volume);
    put(prefs, kKeyBrightness, s.brightness);
    put(prefs, kKeyScreenTimeout, s.screen_timeout_idx);
    put(prefs, kKeySilent, s.silent);
    prefs.end();
  }

 private:
  static void put(Preferences& prefs, const char* key, uint8_t value) {
    if (prefs.getUChar(key, 0xFF) != value) {
      if (prefs.putUChar(key, value) == 0) {
        M5_LOGW("settings: %s could not be saved", key);
      }
    }
  }
};

}  // namespace stackchan::settings
