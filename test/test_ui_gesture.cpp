// Host-side test of GestureRecognizer and UiState. No hardware is needed.
// Build and run (from stackchan-agent/):
//   g++ -std=c++17 -Wall -Iinclude test/test_ui_gesture.cpp -o test_ui_gesture && ./test_ui_gesture
#include <stdio.h>

#include "UiGesture.hpp"
#include "UiState.hpp"

using namespace stackchan::ui;

static int failures = 0;
#define CHECK(cond)                                          \
  do {                                                       \
    if (!(cond)) {                                           \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                            \
    }                                                        \
  } while (0)

// press at (x0,y0), move to (x1,y1), release after ms; returns the one gesture
// of the touch (a swipe comes while the finger is down, a tap on the release)
static Gesture touch(GestureRecognizer& r, int x0, int y0, int x1, int y1,
                     uint32_t ms) {
  Gesture got = Gesture::kNone;
  int count = 0;
  for (int i = 0; i <= 4; ++i) {
    Gesture g = r.update(true, x0 + (x1 - x0) * i / 4, y0 + (y1 - y0) * i / 4,
                         1000 + ms * i / 4);
    if (g != Gesture::kNone) {
      got = g;
      count++;
    }
  }
  Gesture g = r.update(false, 0, 0, 1000 + ms + 10);
  if (g != Gesture::kNone) {
    got = g;
    count++;
  }
  CHECK(count <= 1);  // never two gestures for one touch
  return got;
}

int main() {
  GestureRecognizer r;

  // four directions
  CHECK(touch(r, 200, 120, 100, 120, 200) == Gesture::kSwipeLeft);
  CHECK(touch(r, 100, 120, 200, 120, 200) == Gesture::kSwipeRight);
  CHECK(touch(r, 160, 200, 160, 100, 200) == Gesture::kSwipeUp);
  CHECK(touch(r, 160, 40, 160, 140, 200) == Gesture::kSwipeDown);

  // the dominant axis wins
  CHECK(touch(r, 100, 100, 180, 130, 200) == Gesture::kSwipeRight);
  CHECK(touch(r, 100, 100, 130, 180, 200) == Gesture::kSwipeDown);

  // too short to be a swipe
  CHECK(touch(r, 100, 100, 130, 100, 200) == Gesture::kNone);
  CHECK(touch(r, 100, 100, 139, 100, 200) == Gesture::kNone);
  CHECK(touch(r, 100, 100, 140, 100, 200) == Gesture::kSwipeRight);

  // tap, and a long press that is not a tap
  CHECK(touch(r, 100, 100, 104, 103, 150) == Gesture::kTap);
  CHECK(touch(r, 100, 100, 100, 100, 1500) == Gesture::kNone);

  // a swipe is reported while the finger is still down, not on the release
  {
    GestureRecognizer q;
    CHECK(q.update(true, 200, 100, 0) == Gesture::kNone);
    CHECK(q.update(true, 170, 100, 10) == Gesture::kNone);
    CHECK(q.update(true, 150, 100, 20) == Gesture::kSwipeLeft);
    CHECK(q.update(true, 80, 100, 30) == Gesture::kNone);   // only once
    CHECK(q.update(false, 0, 0, 40) == Gesture::kNone);     // nothing on release
    CHECK(q.update(true, 100, 100, 50) == Gesture::kNone);  // a new touch
    CHECK(q.update(false, 0, 0, 60) == Gesture::kTap);
  }

  // no release without a press
  CHECK(r.update(false, 0, 0, 5000) == Gesture::kNone);

  // a slow swipe is still a swipe (duration does not matter)
  CHECK(touch(r, 200, 100, 100, 100, 3000) == Gesture::kSwipeLeft);

  // reset forgets a touch in progress
  r.update(true, 10, 10, 0);
  CHECK(r.isActive());
  r.reset();
  CHECK(!r.isActive());
  CHECK(r.update(false, 0, 0, 10) == Gesture::kNone);

  // drag information while the finger is down
  r.update(true, 100, 100, 0);
  r.update(true, 130, 90, 10);
  CHECK(r.startX() == 100 && r.startY() == 100);
  CHECK(r.deltaX() == 30 && r.deltaY() == -10);
  r.update(false, 0, 0, 20);
  CHECK(r.deltaX() == 0);

  // state machine: from the face, one swipe to each screen and one back
  struct Row { Gesture open; UiState to; Gesture back; };
  const Row rows[] = {
      {Gesture::kSwipeLeft, UiState::kExpression, Gesture::kSwipeRight},
      {Gesture::kSwipeRight, UiState::kAbout, Gesture::kSwipeLeft},
      {Gesture::kSwipeDown, UiState::kStatus, Gesture::kSwipeUp},
      {Gesture::kSwipeUp, UiState::kSettings, Gesture::kSwipeDown},
  };
  for (const Row& row : rows) {
    CHECK(nextState(UiState::kFace, row.open) == row.to);
    CHECK(nextState(row.to, row.back) == UiState::kFace);
    // the same direction again does nothing inside the screen
    CHECK(nextState(row.to, row.open) == row.to);
    // taps never change the screen
    CHECK(nextState(row.to, Gesture::kTap) == row.to);
  }
  CHECK(nextState(UiState::kFace, Gesture::kTap) == UiState::kFace);
  CHECK(nextState(UiState::kFace, Gesture::kNone) == UiState::kFace);
  CHECK(nextState(UiState::kDetail, Gesture::kSwipeRight) == UiState::kSettings);

  if (failures == 0) {
    printf("all tests passed\n");
    return 0;
  }
  printf("%d failure(s)\n", failures);
  return 1;
}
