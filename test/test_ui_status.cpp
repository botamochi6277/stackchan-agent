// Host-side test of StatusSnapshot.hpp. Build and run (from stackchan-agent/):
//   g++ -std=c++17 -Wall -Iinclude test/test_ui_status.cpp -o test_ui_status && ./test_ui_status
#include <stdio.h>
#include <string.h>

#include "StatusSnapshot.hpp"

using namespace stackchan::ui;

int main() {
  int failures = 0;
  char buf[16];
  struct { uint32_t s; const char* text; } cases[] = {
      {0, "0:00:00"}, {59, "0:00:59"}, {61, "0:01:01"},
      {3661, "1:01:01"}, {90000, "25:00:00"}};
  for (auto& c : cases) {
    formatUptime(c.s, buf, sizeof(buf));
    if (strcmp(buf, c.text) != 0) {
      printf("FAIL %u: got %s, want %s\n", c.s, buf, c.text);
      failures++;
    }
  }
  // a small buffer is cut, not overrun
  char small[4];
  formatUptime(3661, small, sizeof(small));
  if (strlen(small) != 3) {
    printf("FAIL small buffer\n");
    failures++;
  }
  if (failures == 0) {
    printf("all tests passed\n");
    return 0;
  }
  return 1;
}
