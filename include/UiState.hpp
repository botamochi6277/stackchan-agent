#pragma once
// Screen state machine of the swipe-navigated UI (see ui.md).
// The face is the home screen; the other screens are one swipe away.
#include "UiGesture.hpp"

namespace stackchan::ui {

enum class UiState : uint8_t {
  kFace = 0,
  kExpression,  // right of the face: swipe left to open
  kAbout,       // left of the face: swipe right to open
  kStatus,      // above the face: swipe down to open
  kSettings,    // below the face: swipe up to open
  kDetail,      // a setting opened from kSettings
};

inline const char* stateName(UiState s) {
  switch (s) {
    case UiState::kFace: return "face";
    case UiState::kExpression: return "expression";
    case UiState::kAbout: return "about";
    case UiState::kStatus: return "status";
    case UiState::kSettings: return "settings";
    case UiState::kDetail: return "detail";
  }
  return "?";
}

// The state after `g` in state `s`. A gesture without meaning keeps the state.
inline UiState nextState(UiState s, Gesture g) {
  switch (s) {
    case UiState::kFace:
      switch (g) {
        case Gesture::kSwipeLeft: return UiState::kExpression;
        case Gesture::kSwipeRight: return UiState::kAbout;
        case Gesture::kSwipeDown: return UiState::kStatus;
        case Gesture::kSwipeUp: return UiState::kSettings;
        default: return s;
      }
    case UiState::kExpression:
      return g == Gesture::kSwipeRight ? UiState::kFace : s;
    case UiState::kAbout:
      return g == Gesture::kSwipeLeft ? UiState::kFace : s;
    case UiState::kStatus:
      return g == Gesture::kSwipeUp ? UiState::kFace : s;
    case UiState::kSettings:
      return g == Gesture::kSwipeDown ? UiState::kFace : s;
    case UiState::kDetail:
      return g == Gesture::kSwipeRight ? UiState::kSettings : s;
  }
  return s;
}

}  // namespace stackchan::ui
