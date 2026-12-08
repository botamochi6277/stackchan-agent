#pragma once

#include <Preferences.h>
#include <M5Unified.h>

#include "FaceSettings.hpp"

namespace stackchan::settings {

/**
 * @brief Keeps the face settings in the NVS flash (Preferences).
 *
 * Write only when a value changes (for example when the face is switched by a
 * flick), never every frame, to save the flash. See FaceSettings.hpp for the
 * format.
 */
class FaceSettingsStore {
 public:
  /**
   * @param num_faces number of faces that can be selected
   * @param fallback face to use when nothing is saved or the data is not valid
   * @return the saved face index, or `fallback`
   */
  uint8_t loadFaceIndex(uint8_t num_faces, uint8_t fallback) {
    Preferences prefs;
    // read only mode: it does not create the namespace
    if (!prefs.begin(kNamespace, true)) {
      return sanitizeFaceIndex(kInvalidFace, num_faces, fallback);
    }
    uint8_t stored = prefs.getUChar(kKeyFace, kInvalidFace);
    prefs.end();
    return sanitizeFaceIndex(stored, num_faces, fallback);
  }

  /// Save the face index, if it differs from the saved one.
  void saveFaceIndex(uint8_t face_index) {
    Preferences prefs;
    if (!prefs.begin(kNamespace, false)) {
      M5_LOGW("settings: NVS is not available");
      return;
    }
    if (prefs.getUChar(kKeyFace, kInvalidFace) != face_index) {
      if (prefs.putUChar(kKeyFace, face_index) == 0) {
        M5_LOGW("settings: the face index could not be saved");
      }
    }
    prefs.end();
  }
};

}  // namespace stackchan::settings
