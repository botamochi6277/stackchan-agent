// Host-side test of FaceSettings. No hardware is needed.
// Build and run (from stackchan-agent/):
//   g++ -std=c++17 -Wall -Iinclude test/test_face_settings.cpp -o test_face_settings && ./test_face_settings
#include <stdio.h>

#include "FaceSettings.hpp"

using namespace stackchan::settings;

static int failures = 0;
#define CHECK(cond)                                          \
  do {                                                       \
    if (!(cond)) {                                           \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                            \
    }                                                        \
  } while (0)

int main() {
  // a valid index is kept
  CHECK(sanitizeFaceIndex(0, 5, 2) == 0);
  CHECK(sanitizeFaceIndex(4, 5, 2) == 4);

  // out of range (for example after the number of faces was reduced)
  CHECK(sanitizeFaceIndex(5, 5, 2) == 2);
  CHECK(sanitizeFaceIndex(200, 5, 2) == 2);

  // nothing stored
  CHECK(sanitizeFaceIndex(kInvalidFace, 5, 2) == 2);

  // the fallback is not valid either
  CHECK(sanitizeFaceIndex(kInvalidFace, 5, 9) == 0);
  CHECK(sanitizeFaceIndex(7, 5, 9) == 0);

  // a single face
  CHECK(sanitizeFaceIndex(0, 1, 0) == 0);
  CHECK(sanitizeFaceIndex(1, 1, 0) == 0);

  if (failures == 0) {
    printf("all tests passed\n");
    return 0;
  }
  printf("%d failure(s)\n", failures);
  return 1;
}
