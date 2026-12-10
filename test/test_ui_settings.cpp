// Host-side test of Settings.hpp. No hardware is needed.
// Build and run (from stackchan-agent/):
//   g++ -std=c++17 -Wall -Iinclude test/test_ui_settings.cpp -o test_ui_settings && ./test_ui_settings
#include <stdio.h>

#include "Settings.hpp"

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
  // defaults
  UiSettings d;
  CHECK(d.volume == 128 && d.brightness == 150);
  CHECK(screenTimeoutMs(d.screen_timeout_idx) == 60000);  // 60 s by default

  // sanitize: valid values are kept
  UiSettings ok;
  ok.volume = 0;
  ok.brightness = 255;
  ok.screen_timeout_idx = 4;
  CHECK(sanitize(ok) == ok);

  // sanitize: too dark, bad index
  UiSettings bad;
  bad.brightness = 0;
  bad.screen_timeout_idx = 200;
  UiSettings fixed = sanitize(bad);
  CHECK(fixed.brightness == kBrightnessMin);
  CHECK(fixed.screen_timeout_idx == d.screen_timeout_idx);

  // silent mode: off by default, any value above 1 falls back to off
  CHECK(d.silent == 0);
  UiSettings sil;
  sil.silent = 1;
  CHECK(sanitize(sil).silent == 1);
  sil.silent = 7;
  CHECK(sanitize(sil).silent == 0);
  CHECK(!(sil == d));

  // stepValue clamps
  CHECK(stepValue(128, kStep, 0, 255) == 144);
  CHECK(stepValue(250, kStep, 0, 255) == 255);
  CHECK(stepValue(5, -kStep, 0, 255) == 0);
  CHECK(stepValue(20, -kStep, kBrightnessMin, 255) == kBrightnessMin);

  // timeout choices wrap around, 0 means never
  uint8_t i = 0;
  for (int n = 0; n < kNumScreenTimeouts; ++n) i = nextScreenTimeout(i);
  CHECK(i == 0);
  CHECK(screenTimeoutMs(0) == 15000);
  CHECK(screenTimeoutMs(4) == 0);
  CHECK(screenTimeoutMs(99) == 60000);  // invalid index: the default

  if (failures == 0) {
    printf("all tests passed\n");
    return 0;
  }
  printf("%d failure(s)\n", failures);
  return 1;
}
