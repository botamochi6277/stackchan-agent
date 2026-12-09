#pragma once
// Touch gesture recognizer for the swipe-navigated screens (see ui.md).
// No Arduino / M5Unified dependency: it is fed raw samples and is tested on the PC.
#include <stdint.h>
#include <stdlib.h>

namespace stackchan::ui {

enum class Gesture : uint8_t {
  kNone = 0,
  kTap,
  kSwipeLeft,   // the finger moved to the left
  kSwipeRight,  // the finger moved to the right
  kSwipeUp,     // the finger moved up
  kSwipeDown,   // the finger moved down
};

inline const char* gestureName(Gesture g) {
  switch (g) {
    case Gesture::kTap: return "tap";
    case Gesture::kSwipeLeft: return "swipe-left";
    case Gesture::kSwipeRight: return "swipe-right";
    case Gesture::kSwipeUp: return "swipe-up";
    case Gesture::kSwipeDown: return "swipe-down";
    default: return "none";
  }
}

struct GestureConfig {
  int16_t swipe_min_px = 40;      // shorter moves are not swipes
  uint32_t tap_max_ms = 400;      // a longer press without a move is not a tap
  int16_t tap_max_move_px = 12;   // a tap may wobble a little
};

class GestureRecognizer {
 public:
  explicit GestureRecognizer(GestureConfig config = GestureConfig())
      : config_(config) {}

  // Call at every update with the current touch state.
  // A swipe is returned as soon as the finger has moved far enough, while it
  // is still down, so the screen reacts without waiting for the release. A tap
  // is returned on the release. Each touch gives at most one gesture.
  Gesture update(bool down, int16_t x, int16_t y, uint32_t now_ms) {
    if (down) {
      if (!active_) {
        active_ = true;
        start_x_ = x;
        start_y_ = y;
        start_ms_ = now_ms;
        fired_ = false;
      }
      last_x_ = x;
      last_y_ = y;
      if (fired_) return Gesture::kNone;
      Gesture g = swipeOf(x - start_x_, y - start_y_);
      if (g != Gesture::kNone) fired_ = true;
      return g;
    }
    if (!active_) return Gesture::kNone;
    active_ = false;  // released
    if (fired_) return Gesture::kNone;  // the swipe was already reported
    return tapOf(last_x_ - start_x_, last_y_ - start_y_, now_ms - start_ms_);
  }

  // Forget a touch in progress (for example when a screen changes).
  void reset() { active_ = false; }

  bool isActive() const { return active_; }
  // Where the current touch began, and how far it has moved (for dragging).
  int16_t startX() const { return start_x_; }
  int16_t startY() const { return start_y_; }
  int16_t deltaX() const { return active_ ? last_x_ - start_x_ : 0; }
  int16_t deltaY() const { return active_ ? last_y_ - start_y_ : 0; }

 private:
  Gesture swipeOf(int dx, int dy) const {
    int adx = abs(dx);
    int ady = abs(dy);
    if (adx < config_.swipe_min_px && ady < config_.swipe_min_px) {
      return Gesture::kNone;
    }
    if (adx >= ady) return dx < 0 ? Gesture::kSwipeLeft : Gesture::kSwipeRight;
    return dy < 0 ? Gesture::kSwipeUp : Gesture::kSwipeDown;
  }

  Gesture tapOf(int dx, int dy, uint32_t duration_ms) const {
    int adx = abs(dx);
    int ady = abs(dy);
    if (adx <= config_.tap_max_move_px && ady <= config_.tap_max_move_px &&
        duration_ms <= config_.tap_max_ms) {
      return Gesture::kTap;
    }
    return Gesture::kNone;
  }

  GestureConfig config_;
  bool active_ = false;
  bool fired_ = false;  // a swipe was reported for the current touch
  int16_t start_x_ = 0, start_y_ = 0, last_x_ = 0, last_y_ = 0;
  uint32_t start_ms_ = 0;
};

}  // namespace stackchan::ui
