#pragma once
// Swipe-navigated screens (see ui.md). Phase 2: the face and the Expression
// screen. The face is drawn by stackchan-display; UiManager only decides when
// the face is visible and draws the other screens.
#include <M5Unified.h>

#include <Expression.h>

#include "Settings.hpp"
#include "StatusSnapshot.hpp"
#include "UiGesture.hpp"
#include "UiState.hpp"

namespace stackchan::ui {

// What the Expression screen can do to the rest of the firmware.
struct ExpressionActions {
  void (*select)(stackchan::display::Expression) = nullptr;
  void (*toggleBlush)() = nullptr;
  bool (*blushOn)() = nullptr;
  void (*autoMode)() = nullptr;  // hand the expression back to the behavior
};

// What the Settings screen can do to the rest of the firmware.
struct SettingsActions {
  uint8_t (*faceIndex)() = nullptr;
  uint8_t face_count = 1;
  void (*changeFace)(int8_t delta) = nullptr;
  void (*apply)(const stackchan::settings::UiSettings&) = nullptr;
  void (*save)(const stackchan::settings::UiSettings&) = nullptr;
};

// Fills the values of the Status screen.
struct StatusActions {
  void (*fill)(StatusSnapshot&) = nullptr;
};

class UiManager {
 public:
  // The values of the Settings screen. Set them before begin() (loaded from
  // the storage); UiManager calls actions.apply() when one changes.
  stackchan::settings::UiSettings settings;

  void begin(const ExpressionActions& actions,
             const SettingsActions& settings_actions,
             const StatusActions& status_actions) {
    actions_ = actions;
    settings_actions_ = settings_actions;
    status_actions_ = status_actions;
  }

  // Lines of the About screen (the pointers must stay valid).
  void setAbout(const char* const* lines, size_t count) {
    about_lines_ = lines;
    about_count_ = count;
  }

  UiState state() const { return state_; }
  bool isFaceVisible() const { return state_ == UiState::kFace; }

  // Call for every gesture (and its start position for a tap).
  // Returns true if the UI used the gesture; false if the caller may handle it.
  bool onGesture(Gesture g, int16_t x, int16_t y, uint32_t now_ms) {
    last_touch_ms_ = now_ms;
    if (g == Gesture::kTap) {
      if (state_ == UiState::kExpression) {
        onExpressionTap(x, y);
        return true;
      }
      if (state_ == UiState::kSettings) {
        onSettingsTap(x, y);
        return true;
      }
      if (state_ == UiState::kAbout || state_ == UiState::kStatus) {
        if (y < kTitleH && x >= 320 - 60) moveTo(UiState::kFace);  // close
        return true;
      }
      return false;
    }
    UiState next = nextState(state_, g);
    if (next == state_) {
      return state_ != UiState::kFace;  // inside a screen the swipe is ours
    }
    if (!isImplemented(next)) {
      return false;  // not built yet (About, Status, Settings)
    }
    moveTo(next);
    return true;
  }

  // Call regularly (about 20 Hz). Draws the active screen when it changed,
  // saves changed settings and closes the screen after the screen timeout.
  void update(uint32_t now_ms, bool touching) {
    // write the flash once the user stopped tapping - / +, not at every tap
    if (settings_dirty_ && now_ms - settings_changed_ms_ >= 1000) {
      flushSettings();
    }
    if (state_ == UiState::kFace) return;
    if (touching) last_touch_ms_ = now_ms;
    uint32_t timeout =
        stackchan::settings::screenTimeoutMs(settings.screen_timeout_idx);
    if (timeout != 0 && now_ms - last_touch_ms_ >= timeout) {
      moveTo(UiState::kFace);
      return;
    }
    // the Status screen shows live values: redraw twice a second
    if (state_ == UiState::kStatus && now_ms - last_status_ms_ >= 500) {
      dirty_ = true;
    }
    if (dirty_) {
      draw();
      dirty_ = false;
    }
  }

  // Ask the active screen to be drawn again (the value shown has changed).
  void invalidate() { dirty_ = true; }

 private:
  struct Cell {
    const char* label;
    stackchan::display::Expression expression;
    bool is_blush;
    bool is_auto;
  };
  using E = stackchan::display::Expression;
  static constexpr int kCols = 4;
  static constexpr int kRows = 3;
  static constexpr int kTitleH = 36;
  static constexpr int kCount = kCols * kRows;
  static constexpr Cell kCells[kCount] = {
      {"neutral", E::kNeutral, false, false},
      {"smile", E::kSmile, false, false},
      {"grin", E::kGrin, false, false},
      {"relax", E::kRelax, false, false},
      {"angry", E::kAngry, false, false},
      {"sad", E::kSad, false, false},
      {"doubt", E::kDoubt, false, false},
      {"sleepy", E::kSleepy, false, false},
      {"surprised", E::kSurprised, false, false},
      {"upset", E::kUpset, false, false},
      {"blush", E::kBlush, true, false},
      {"auto", E::kNeutral, false, true},
  };

  static bool isImplemented(UiState s) {
    return s != UiState::kDetail;
  }

  void moveTo(UiState next) {
    M5_LOGI("ui: %s -> %s", stateName(state_), stateName(next));
    if (state_ == UiState::kSettings) flushSettings();  // leaving: save now
    state_ = next;
    dirty_ = true;
    if (next == UiState::kFace) {
      canvas_.deleteSprite();  // give the memory back to the face
    } else {
      draw();  // right now, not at the next Ui_Update
      dirty_ = false;
    }
  }

  static int cellAt(int16_t x, int16_t y) {
    if (y < kTitleH) return -1;
    int col = x * kCols / 320;
    int row = (y - kTitleH) * kRows / (240 - kTitleH);
    if (col < 0 || col >= kCols || row < 0 || row >= kRows) return -1;
    return row * kCols + col;
  }

  void onExpressionTap(int16_t x, int16_t y) {
    if (y < kTitleH && x >= 320 - 60) {  // the close handle
      moveTo(UiState::kFace);
      return;
    }
    int i = cellAt(x, y);
    if (i < 0) return;
    const Cell& c = kCells[i];
    if (c.is_auto) {
      selected_ = -1;
      if (actions_.autoMode) actions_.autoMode();
    } else if (c.is_blush) {
      if (actions_.toggleBlush) actions_.toggleBlush();
    } else {
      selected_ = i;
      if (actions_.select) actions_.select(c.expression);
    }
    draw();
  }

  void draw() {
    if (canvas_.getBuffer() == nullptr) {
      canvas_.setPsram(true);
      canvas_.setColorDepth(16);
      if (canvas_.createSprite(320, 240) == nullptr) {
        M5_LOGE("ui: no memory for the screen");
        moveTo(UiState::kFace);
        return;
      }
    }
    canvas_.fillScreen(TFT_BLACK);
    switch (state_) {
      case UiState::kSettings: drawSettings(); break;
      case UiState::kAbout: drawAbout(); break;
      case UiState::kStatus: drawStatus(); break;
      default: drawExpression(); break;
    }
    canvas_.pushSprite(&M5.Display, 0, 0);
  }

  void drawTitle(const char* title, const char* close_label) {
    canvas_.setTextDatum(textdatum_t::middle_left);
    canvas_.setTextColor(TFT_WHITE, TFT_BLACK);
    canvas_.drawString(title, 10, kTitleH / 2, &fonts::Font4);
    canvas_.setTextDatum(textdatum_t::middle_right);
    canvas_.drawString(close_label, 312, kTitleH / 2, &fonts::Font2);
    canvas_.drawFastHLine(0, kTitleH - 1, 320, TFT_DARKGREY);
  }

  void drawAbout() {
    drawTitle("About", "< close");
    canvas_.setTextColor(TFT_WHITE, TFT_BLACK);
    canvas_.setTextDatum(textdatum_t::middle_left);
    for (size_t i = 0; i < about_count_; ++i) {
      canvas_.drawString(about_lines_[i], 10, kTitleH + 16 + i * 26,
                         &fonts::Font2);
    }
  }

  void drawStatus() {
    drawTitle("Status", "close ^");
    StatusSnapshot st;
    if (status_actions_.fill) status_actions_.fill(st);
    last_status_ms_ = millis();
    char value[32];
    const int row_h = 25;
    auto row = [&](int i, const char* label, const char* text) {
      int y = kTitleH + 14 + i * row_h;
      canvas_.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      canvas_.setTextDatum(textdatum_t::middle_left);
      canvas_.drawString(label, 10, y, &fonts::Font2);
      canvas_.setTextColor(TFT_WHITE, TFT_BLACK);
      canvas_.setTextDatum(textdatum_t::middle_right);
      canvas_.drawString(text, 312, y, &fonts::Font2);
    };
    if (st.battery_percent >= 0) {
      snprintf(value, sizeof(value), "%d %% %s %d.%02d V", st.battery_percent,
               st.charging ? "charging" : "", st.battery_mv / 1000,
               (st.battery_mv % 1000) / 10);
    } else {
      snprintf(value, sizeof(value), "unknown");
    }
    row(0, "Battery", value);
    row(1, "Mood", st.expression);
    row(2, "Behavior", st.behavior_state);
    snprintf(value, sizeof(value), "%d", static_cast<int>(st.noise_floor));
    row(3, "Noise floor", value);
    formatUptime(st.uptime_s, value, sizeof(value));
    row(4, "Uptime", value);
    snprintf(value, sizeof(value), "%u kB", static_cast<unsigned>(st.free_heap / 1024));
    row(5, "Free heap", value);
    snprintf(value, sizeof(value), "%u kB", static_cast<unsigned>(st.free_psram / 1024));
    row(6, "Free PSRAM", value);
  }

  void drawExpression() {
    drawTitle("Expression", "close >");

    const int cw = 320 / kCols;
    const int ch = (240 - kTitleH) / kRows;
    canvas_.setTextDatum(textdatum_t::middle_center);
    for (int i = 0; i < kCount; ++i) {
      int cx = (i % kCols) * cw;
      int cy = kTitleH + (i / kCols) * ch;
      const Cell& c = kCells[i];
      bool on = c.is_blush ? (actions_.blushOn && actions_.blushOn())
                           : (i == selected_);
      if (c.is_auto) on = (selected_ < 0);
      uint16_t fill = on ? TFT_DARKGREEN : 0x2104;  // dark grey
      canvas_.fillRoundRect(cx + 3, cy + 3, cw - 6, ch - 6, 8, fill);
      canvas_.drawRoundRect(cx + 3, cy + 3, cw - 6, ch - 6, 8,
                            on ? TFT_GREEN : TFT_DARKGREY);
      canvas_.setTextColor(TFT_WHITE, fill);
      canvas_.drawString(c.label, cx + cw / 2, cy + ch / 2, &fonts::Font2);
    }
  }

  // ---- Settings screen: four rows under the title ----
  static constexpr int kSettingRows = 5;
  static constexpr int kRowH = (240 - kTitleH) / kSettingRows;  // 40
  enum SettingRow { kRowFace = 0, kRowVolume, kRowBrightness, kRowTimeout,
                    kRowSilent };
  static constexpr int kMinusX0 = 124, kMinusX1 = 176;  // tap area of "-"
  static constexpr int kPlusX0 = 256;                   // tap area of "+"
  static constexpr int kBarX0 = 180, kBarX1 = 252;

  void onSettingsTap(int16_t x, int16_t y) {
    using namespace stackchan::settings;
    if (y < kTitleH) {
      if (x >= 320 - 60) moveTo(UiState::kFace);  // the close handle
      return;
    }
    int row = (y - kTitleH) / kRowH;
    int delta = (x >= kPlusX0) ? kStep : (x >= kMinusX0 && x < kMinusX1) ? -kStep : 0;
    switch (row) {
      case kRowFace:
        if (settings_actions_.changeFace) settings_actions_.changeFace(1);
        break;
      case kRowVolume:
        if (delta == 0) return;
        settings.volume = stepValue(settings.volume, delta, 0, 255);
        changed();
        break;
      case kRowBrightness:
        if (delta == 0) return;
        settings.brightness =
            stepValue(settings.brightness, delta, kBrightnessMin, 255);
        changed();
        break;
      case kRowSilent:
        settings.silent = settings.silent ? 0 : 1;
        changed();
        break;
      case kRowTimeout:
        settings.screen_timeout_idx = nextScreenTimeout(settings.screen_timeout_idx);
        changed();
        break;
      default:
        return;
    }
    draw();
  }

  void changed() {
    if (settings_actions_.apply) settings_actions_.apply(settings);
    settings_dirty_ = true;
    settings_changed_ms_ = millis();
  }

  void flushSettings() {
    if (settings_dirty_ && settings_actions_.save) {
      settings_actions_.save(settings);
    }
    settings_dirty_ = false;
  }

  void drawSettings() {
    using namespace stackchan::settings;
    drawTitle("Settings", "close v");
    char buf[16];
    for (int r = 0; r < kSettingRows; ++r) {
      int y = kTitleH + r * kRowH;
      canvas_.drawFastHLine(0, y + kRowH - 1, 320, 0x2104);
      canvas_.setTextColor(TFT_WHITE, TFT_BLACK);
      canvas_.setTextDatum(textdatum_t::middle_left);
      const char* label = r == kRowFace ? "Face type"
                          : r == kRowVolume ? "Volume"
                          : r == kRowBrightness ? "Brightness"
                          : r == kRowTimeout ? "Screen timeout"
                                             : "Silent mode";
      canvas_.drawString(label, 10, y + kRowH / 2, &fonts::Font2);
      canvas_.setTextDatum(textdatum_t::middle_right);
      if (r == kRowFace || r == kRowTimeout || r == kRowSilent) {
        if (r == kRowFace) {
          snprintf(buf, sizeof(buf), "%u / %u (tap)",
                   (settings_actions_.faceIndex ? settings_actions_.faceIndex() : 0) + 1,
                   settings_actions_.face_count);
        } else if (r == kRowSilent) {
          snprintf(buf, sizeof(buf), "%s (tap)", settings.silent ? "ON" : "off");
        } else if (screenTimeoutMs(settings.screen_timeout_idx) == 0) {
          snprintf(buf, sizeof(buf), "never (tap)");
        } else {
          snprintf(buf, sizeof(buf), "%u s (tap)",
                   kScreenTimeoutsSec[settings.screen_timeout_idx]);
        }
        canvas_.drawString(buf, 312, y + kRowH / 2, &fonts::Font2);
      } else {
        uint8_t v = r == kRowVolume ? settings.volume : settings.brightness;
        uint8_t lo = r == kRowVolume ? 0 : kBrightnessMin;
        drawButton(kMinusX0 + 4, y + 4, kMinusX1 - kMinusX0 - 8, kRowH - 9, "-");
        drawButton(kPlusX0 + 4, y + 4, 320 - kPlusX0 - 8, kRowH - 9, "+");
        int w = (kBarX1 - kBarX0) * (v - lo) / (255 - lo);
        canvas_.drawRect(kBarX0, y + kRowH / 2 - 6, kBarX1 - kBarX0, 12, TFT_DARKGREY);
        canvas_.fillRect(kBarX0, y + kRowH / 2 - 6, w, 12, TFT_GREEN);
      }
    }
  }

  void drawButton(int x, int y, int w, int h, const char* text) {
    canvas_.fillRoundRect(x, y, w, h, 8, 0x2104);
    canvas_.drawRoundRect(x, y, w, h, 8, TFT_DARKGREY);
    canvas_.setTextColor(TFT_WHITE, 0x2104);
    canvas_.setTextDatum(textdatum_t::middle_center);
    canvas_.drawString(text, x + w / 2, y + h / 2, &fonts::Font4);
  }

  ExpressionActions actions_;
  SettingsActions settings_actions_;
  StatusActions status_actions_;
  const char* const* about_lines_ = nullptr;
  size_t about_count_ = 0;
  uint32_t last_status_ms_ = 0;
  bool settings_dirty_ = false;
  uint32_t settings_changed_ms_ = 0;
  UiState state_ = UiState::kFace;
  M5Canvas canvas_{&M5.Display};
  bool dirty_ = false;
  int selected_ = -1;  // -1 = auto (the behavior controller decides)
  uint32_t last_touch_ms_ = 0;
};

}  // namespace stackchan::ui
