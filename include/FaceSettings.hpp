#pragma once

#include <stdint.h>

// Settings of the face that are kept over a power cycle.
//
// This header does not depend on Arduino / M5Unified, so it can be tested on the
// PC (see test/test_face_settings.cpp). The storage is in FaceSettingsStore.hpp.
//
// Format of the stored data (NVS, namespace kNamespace). Each value has its own key,
// so a key that is added later does not break the data that is already stored: a
// missing key means "use the default".
//
//   key      type    meaning
//   "face"   uint8   index of the face (the index in faces[] of main.cpp)
//
// Planned (not implemented yet, they need the parts to be created from IDs in
// stackchan-display):
//   - types of the parts (eyes, mouth) as fixed IDs, not as the enum ordinals,
//   - colors as a list of (location ID, color) that differ from the defaults, so a
//     change of the default colors in the code still reaches the saved settings.
namespace stackchan::settings {

constexpr const char* kNamespace = "stackchan";
constexpr const char* kKeyFace = "face";

/// value stored when nothing is saved or the stored value is not valid
constexpr uint8_t kInvalidFace = 0xFF;

/**
 * @brief Check an index of a face read from the storage.
 * @param stored value read from the storage (kInvalidFace if the key is missing)
 * @param num_faces number of faces that can be selected
 * @param fallback face used when the stored value is missing or out of range
 * @return `stored` if it is a valid index, otherwise `fallback`
 *         (or 0 if `fallback` is not valid either)
 */
inline uint8_t sanitizeFaceIndex(uint8_t stored, uint8_t num_faces,
                                 uint8_t fallback) {
  if (stored < num_faces) {
    return stored;
  }
  if (fallback < num_faces) {
    return fallback;
  }
  return 0;
}

}  // namespace stackchan::settings
