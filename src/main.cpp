// NOTE: add the following definition in SCSerial.cpp to avoid the error
// "error: 'UART_SCLK_DEFAULT' was not declared in this scope"
// #ifndef UART_SCLK_DEFAULT
// #define UART_SCLK_DEFAULT UART_SCLK_APB
// #endif

#include <ArduinoBLE.h>
#include <new>
#include <M5Unified.h>
#include <TaskManager.h>

// stackchan display
#include <ColorPalette.h>
#include <Display.h>
#include <Expression.h>
#include <SpeechBalloon.h>

//

#include "Animation.hpp"
#include "AnimationClipExamples.hpp"
#include "BatteryMonitor.hpp"
#include "Behavior.hpp"
#include "ExpressionVoice.hpp"
#include "FaceSettingsStore.hpp"
#include "SettingsStore.hpp"
#include "SoundMonitor.hpp"
#include "StatusSnapshot.hpp"
#include "UiGesture.hpp"
#include "UiManager.hpp"
#include "UiState.hpp"
#include "BLEStackchanService.hpp"
#include "PaletteExamples.hpp"

// Only the CoreS3 is supported.
#if defined(STACKCHAN_BODY)
#define RXD 7
#define TXD 6
#elif defined(ARDUINO_M5STACK_CORES3)
#define RXD 1
#define TXD 2
#endif

using stackchan::motion::AnimationName;

// the controller returns motions with the same values as AnimationName
static_assert(static_cast<int>(stackchan::behavior::Motion::kNod) ==
                  static_cast<int>(AnimationName::kNod),
              "Motion and AnimationName must have the same values");
static_assert(static_cast<int>(stackchan::behavior::Motion::kShake) ==
                  static_cast<int>(AnimationName::kShake),
              "Motion and AnimationName must have the same values");

// The canvas of Display keeps the address of M5.Lcd, which is not valid until M5 is constructed.
// A global Display may be constructed before M5, so it is constructed in setup() after M5StackChan.begin().
alignas(Display) static unsigned char display_storage[sizeof(Display)];
Display& display = *reinterpret_cast<Display*>(display_storage);
char balloon_text[20];
// ble::StackchanService stackchan_srv;

#define ANIMATION_FPS 10
stackchan::motion::AnimationController anim_controller(ANIMATION_FPS);
const uint8_t servo_pan_id = 1;
const uint8_t servo_tilt_id = 2;
unsigned short anim_clip_id = 0;

float time_sec = 0.0f;
unsigned long milli_sec = 0U;
unsigned long m5_count = 0;
unsigned long main_count = 0;
stackchan::behavior::HsmBehavior behavior;
stackchan::behavior::BatteryMonitor battery_monitor;

// microphone: loud sounds are detected on chunks of 512 samples (32 ms at 16 kHz)
stackchan::behavior::SoundMonitor sound_monitor;
constexpr size_t MIC_CHUNK_LENGTH = 512;
constexpr uint32_t MIC_SAMPLE_RATE = 16000;
int16_t mic_buffer[MIC_CHUNK_LENGTH];
bool mic_has_chunk = false;
unsigned long last_facial_expression_changed_time = 0;

// plays a voice when the facial expression changes
stackchan::behavior::ExpressionVoice expression_voice;

const Expression expressions[] = {Expression::kNeutral, Expression::kSmile,
                                  Expression::kAngry,   Expression::kSad,
                                  Expression::kSleepy,  Expression::kDoubt};
const uint8_t expressions_size = 6;
Expression current_expression = expressions[0];
uint8_t expression_idx = 0;

const uint8_t NUM_FACES = 5;
Face* faces[NUM_FACES];
uint8_t face_idx = 0;
const uint8_t kDefaultFaceIdx = 2;  // used when no face is saved
stackchan::settings::FaceSettingsStore face_settings;
stackchan::settings::SettingsStore ui_settings_store;

// Swipe-navigated screens (ui.md). A manually chosen expression is held for
// this long before the behavior controller may change it again.
#ifndef AGENT_VERSION
#define AGENT_VERSION "unknown"
#endif
#ifndef DISPLAY_LIB_VERSION
#define DISPLAY_LIB_VERSION "?"
#endif
#ifndef VOICE_LIB_VERSION
#define VOICE_LIB_VERSION "?"
#endif
#ifndef PINNED_M5UNIFIED_VERSION
#define PINNED_M5UNIFIED_VERSION "?"
#endif
const unsigned long kManualExpressionHoldMs = 60000;
unsigned long manual_expression_until_ms = 0;
stackchan::ui::GestureRecognizer gesture_recognizer;
stackchan::ui::UiManager ui_manager;
// No animation is played for this long after the last touch on the screen, so
// the head does not move while the user is operating it.
const unsigned long kAnimationQuietMs = 10000;
unsigned long last_screen_touch_ms = 0;
bool silent_applied = false;  // silent mode as last sent to the servos
bool screen_touched_once = false;
bool motionAllowed() {
  if (ui_manager.settings.silent) return false;  // silent mode
  if (!ui_manager.isFaceVisible()) return false;
  return !screen_touched_once ||
         millis() - last_screen_touch_ms >= kAnimationQuietMs;
}
ColorPalette* color_palettes[NUM_FACES];

void registerFaces();
void changeFace(int8_t delta);
void changeExpression(int8_t delta);
void assignMiaPalette(ColorPalette* palette);
void applyBehaviorAction(const stackchan::behavior::Action& action);
void initUi();
void fillStatus(stackchan::ui::StatusSnapshot& st);
void setExpression(stackchan::display::Expression expression);
void logTransition(stackchan::behavior::State from,
                   stackchan::behavior::State to, const char* cause);

void setup() {
  // Arduino-ESP32 3.x: with the USB-Serial/JTAG (ARDUINO_USB_MODE=1) Serial is not
  // started automatically, and the ESP-IDF log goes to UART0, which is not
  // connected to the USB port. Start Serial and send the log to it.
  Serial.begin(115200);
  // Never wait for the host to read the log. With the USB cable plugged in but
  // no monitor open, a full TX buffer blocks every write for up to 2 s (20 x
  // 100 ms), which stalls the whole cooperative loop (face, touch, servos).
  Serial.setTxTimeoutMs(0);
  Serial.setDebugOutput(true);
  esp_log_level_set("*", ESP_LOG_INFO);  // the default level of the prebuilt libraries is ERROR
  esp_log_set_vprintf([](const char* format, va_list args) -> int {
    char buf[256];
    int n = vsnprintf(buf, sizeof(buf), format, args);
    if (n > 0) {
      Serial.write(reinterpret_cast<const uint8_t*>(buf),
                   n < static_cast<int>(sizeof(buf)) ? n : sizeof(buf) - 1);
    }
    return n;
  });

  // please uncomment if you supply power from GROVE connector to the CORES3
  // #ifdef ARDUINO_M5STACK_CORES3
  //   cfg.output_power = false;
  // #endif

  M5StackChan.begin();

  // M5_LOGx() writes with printf() (stdout = UART0), which is not the USB port.
  // Send it to Serial through the callback instead.
  M5.Log.setLogLevel(m5::log_target_serial, ESP_LOG_NONE);
  M5.Log.setLogLevel(m5::log_target_callback, ESP_LOG_INFO);
  M5.Log.setCallback([](esp_log_level_t, bool, const char* text) { Serial.print(text); });

  new (display_storage) Display();

  // M5.Log.setLogLevel(m5::log_target_serial, ESP_LOG_VERBOSE);

  // volume, brightness and screen timeout saved by the Settings screen
  ui_manager.settings = ui_settings_store.load();
  M5.Lcd.setBrightness(ui_manager.settings.brightness);
  expression_voice.volume = ui_manager.settings.volume;
  expression_voice.muted = ui_manager.settings.silent != 0;
  M5.Lcd.clear();

  M5.Display.drawString("Smart", 10, 10, &fonts::Font4);
  delay(200);
  M5.Display.drawString("Tech", 10, 50, &fonts::Font4);
  delay(200);
  M5.Display.drawString("Animating", 10, 90, &fonts::Font4);
  delay(200);
  M5.Display.drawString("Creative", 10, 130, &fonts::Font4);
  delay(200);
  M5.Display.drawString("Kit", 10, 170, &fonts::Font4);
  delay(200);
  M5.Display.drawString("CHANt", 10, 210, &fonts::Font4);

  delay(3000);

  // default
  faces[0] = display.getFace();
  color_palettes[0] = new ColorPalette();
  // leona
  faces[1] = new stackchan::display::ToonFace2();
  color_palettes[1] = new ColorPalette();
  assignLeonaPalette(color_palettes[1]);
  // ui
  faces[2] = new stackchan::display::ToonFace2();
  color_palettes[2] = new ColorPalette();
  assignUiPalette(color_palettes[2]);
  // fbk
  faces[3] = new stackchan::display::OmegaFace();
  color_palettes[3] = new ColorPalette();
  // assignFbkPalette(color_palettes[3]);
  // single bullseye eye
  faces[4] = new stackchan::display::MonoEyeFace();
  color_palettes[4] = new ColorPalette();
  // pink demon
  // faces[4] = new PinkDemonFace();
  // color_palettes[4] = new ColorPalette();
  // assignPinkDemonPalette(color_palettes[4]);

  display.getCanvas().setColorDepth(8);  // start drawing w/ 8bit color mode
  // the face that was shown before the power was turned off
  face_idx = face_settings.loadFaceIndex(NUM_FACES, kDefaultFaceIdx);
  M5_LOGI("face: %u", face_idx);
  display.setColorPalette(color_palettes[face_idx]);
  display.setFace(faces[face_idx]);
  // display.getFace()->autoScale();

  // if (!BLE.begin()) {
  //   // "starting BLE failed!"
  //   display.getSpeechBalloon().setText("BLE is unavailable");
  //   display.update();
  //   M5_LOGW("BLE is unavailable");
  // } else {
  //   M5_LOGD("BLE is available");
  // }

  // display.update();

  // // ## beginning Bluetooth setup
  // String ble_address = BLE.address();
  // String local_name = "Stackchan_" + ble_address;
  // BLE.setDeviceName(local_name.c_str());
  // BLE.setLocalName("Stackchan");
  // BLE.setAdvertisedService(stackchan_srv);

  // // add service
  // BLE.addService(stackchan_srv);
  // stackchan_srv.setInitialValues();
  // // start advertising
  // BLE.advertise();

  // display.update();
  // delay(1000);  // wait for servo to move

  // initial move
  if (!ui_manager.settings.silent) {  // silent mode: the head does not move
    M5StackChan.Motion.goHome(500);
  } else {
    M5StackChan.Motion.setTorqueEnabled(false);  // limp from the start
  }
  silent_applied = ui_manager.settings.silent != 0;

  // register animation clips
  anim_controller.setClip((unsigned short)AnimationName::kLookFront,
                          stackchan::motion::look_front_clip);
  anim_controller.setClip((unsigned short)AnimationName::kLookUp,
                          stackchan::motion::look_up_clip);
  anim_controller.setClip((unsigned short)AnimationName::kLookDown,
                          stackchan::motion::look_down_clip);
  anim_controller.setClip((unsigned short)AnimationName::kLookLeft,
                          stackchan::motion::look_left_clip);
  anim_controller.setClip((unsigned short)AnimationName::kLookRight,
                          stackchan::motion::look_right_clip);
  anim_controller.setClip((unsigned short)AnimationName::kNod,
                          stackchan::motion::nod_clip);
  anim_controller.setClip((unsigned short)AnimationName::kShake,
                          stackchan::motion::head_shake_clip);

  // sprintf(balloon_text, "servo 01 pos: %d",
  //         anim_controller.servo_driver.getCurrentPosition(1));  // 14338???
  // display.getSpeechBalloon().setText(balloon_text);

  M5_LOGI("setting tasks...");
  // ## register tasks
  Tasks.setAutoErase(true);
  Tasks
      .add("M5_update",
           [] {
             M5StackChan.update();
             if (M5.BtnA.wasPressed()) {
               changeFace(1);
             }
             if (M5.BtnB.wasPressed()) {
               changeExpression(1);
             }
             if (M5.BtnC.wasPressed() && motionAllowed()) {
               anim_controller.play(anim_clip_id);
               anim_clip_id = (anim_clip_id + 1) % 7;
             }

             if (M5.Touch.isEnabled()) {
               auto t = M5.Touch.getDetail();
               if (t.isPressed()) {
                 last_screen_touch_ms = millis();
                 screen_touched_once = true;
               }
               auto g = gesture_recognizer.update(t.isPressed(), t.x, t.y,
                                                  millis());
               if (g != stackchan::ui::Gesture::kNone) {
                 M5_LOGI("gesture: %s (start %d,%d)",
                         stackchan::ui::gestureName(g),
                         gesture_recognizer.startX(),
                         gesture_recognizer.startY());
                 ui_manager.onGesture(g, gesture_recognizer.startX(),
                                             gesture_recognizer.startY(),
                                             millis());
               }
             }

             auto& head_ts = M5StackChan.TouchSensor;

             if (head_ts.wasClicked()) {
               behavior.pushEvent(stackchan::behavior::Event(
                   stackchan::behavior::EventType::kTouched));
             }

             m5_count += 1;
           })
      ->startFps(100);
  // Tasks
  //     .add("Clock",
  //          [] {
  //            milli_sec = millis();
  //            stackchan_srv.timer_chr.writeValue(milli_sec);
  //          })
  //     ->startFps(60);
  // Tasks
  //     .add("BLE_polling",
  //          [] {
  //            BLE.poll();
  //            stackchan_srv.animationPoll(anim_controller);
  //          })
  //     ->startFps(10);
  Tasks
      .add("Facial_Update",
           [] {
             //  M5.update();
             //  stackchan_srv.facePoll(display, faces, faces_length);
             //  stackchan_srv.facialExpressionPoll(display, expressions,
             //                                     expressions_size);
             //  stackchan_srv.facialColorPoll(display, color_palettes,
             //                                color_palettes_size);
             //  stackchan_srv.mouseOpenPoll(display);
             if (ui_manager.isFaceVisible()) {
               display.update();
             }
             //  M5_LOGI("Face updated");
           })
      ->startFps(30);

  initUi();
  Tasks
      .add("Ui_Update",
           [] {
             ui_manager.update(millis(), gesture_recognizer.isActive());
           })
      ->startFps(20);

  // the behavior controller decides expressions, speech and motions
  behavior.on_transition = logTransition;
  behavior.seed(micros());
  Tasks
      .add("Behavior_Update",
           [] {
             stackchan::behavior::Observation obs;
             obs.now_ms = millis();
             applyBehaviorAction(behavior.update(obs));
           })
      ->startFps(30);

  // the speaker and the microphone share the I2S port of the CoreS3, and the speaker is not used here
  // (the speaker is started by expression_voice only while a voice is played)
  M5.Speaker.end();
  const bool mic_ok = M5.Mic.begin();
  expression_voice.begin(mic_ok);
  if (mic_ok) {
    Tasks
        .add("Sound_Monitor",
             [] {
               // the microphone is stopped while a voice is played
               if (expression_voice.busy()) {
                 mic_has_chunk = false;
                 return;
               }
               // record() fills the buffer asynchronously, so read it when the recording is done
               if (M5.Mic.isRecording() != 0) {
                 return;
               }
               if (mic_has_chunk) {
                 stackchan::behavior::EventType event;
                 if (sound_monitor.update(mic_buffer, MIC_CHUNK_LENGTH, millis(),
                                          event)) {
                   M5_LOGI("microphone: loud sound (noise floor %.0f)",
                           sound_monitor.noiseFloor());
                   behavior.pushEvent(stackchan::behavior::Event(event));
                 }
               }
               mic_has_chunk = M5.Mic.record(mic_buffer, MIC_CHUNK_LENGTH,
                                             MIC_SAMPLE_RATE);
             })
        ->startFps(20);
  } else {
    M5_LOGW("Microphone is not available");
  }

  // gives the I2S port back to the microphone when the voice has finished
  Tasks.add("Voice_Update", [] { expression_voice.update(); })->startFps(20);

  // battery level is sampled once per second and turned into BatteryLow / Charging events
  Tasks
      .add("Battery_Monitor",
           [] {
             int level = M5.Power.getBatteryLevel();
             bool charging = M5.Power.isCharging() == m5::Power_Class::is_charging;
             stackchan::behavior::EventType event;
             if (battery_monitor.update(level, charging, event)) {
               M5_LOGI("battery: %d%% charging=%d -> %s", level, charging,
                       event == stackchan::behavior::EventType::kBatteryLow
                           ? "BatteryLow"
                           : "Charging");
               behavior.pushEvent(stackchan::behavior::Event(event));
             }
           })
      ->startFps(1);

  Tasks
      .add("Animation_Update",
           [] {
             // the head stays still while a screen is open and for 10 s after
             // the last touch (ui.md 5.4)
             anim_controller.paused = !motionAllowed();
             anim_controller.update();
             //  stackchan_srv.servoPoll(anim_controller);
           })
      ->startFps(ANIMATION_FPS);

  display.getSpeechBalloon().setText("");  // hide speech balloon
  if (motionAllowed()) {
    anim_controller.play((unsigned short)AnimationName::kNod);
  }
  if (!M5.Touch.isEnabled()) {
    M5_LOGW("Touch is not enabled");
  }
}

void loop() {
  Tasks.update();  // automatically execute tasks

  delay(1);
}

void applyBehaviorAction(const stackchan::behavior::Action& action) {
  using stackchan::behavior::Mood;
  using stackchan::display::Expression;

  // a manually chosen expression is kept for a while
  bool held = millis() < manual_expression_until_ms;
  if (action.set_mood && !held) {
    Expression e = Expression::kNeutral;
    switch (action.mood) {
      case Mood::kNeutral:
        e = Expression::kNeutral;
        break;
      case Mood::kSmile:
        e = Expression::kSmile;
        break;
      case Mood::kAngry:
        e = Expression::kAngry;
        break;
      case Mood::kSad:
        e = Expression::kSad;
        break;
      case Mood::kSleepy:
        e = Expression::kSleepy;
        break;
      case Mood::kDoubt:
        e = Expression::kDoubt;
        break;
      case Mood::kSurprised:
        e = Expression::kSurprised;
        break;
    }
    setExpression(e);
  }

  if (action.set_speech) {
    display.getSpeechBalloon().setText(action.speech);
  }

  if (action.motion != stackchan::behavior::Motion::kNone &&
      motionAllowed()) {
    anim_controller.play(static_cast<unsigned short>(action.motion));
  }
}

void logTransition(stackchan::behavior::State from,
                   stackchan::behavior::State to, const char* cause) {
  M5_LOGI("behavior: %s -> %s (%s)", stackchan::behavior::stateName(from),
          stackchan::behavior::stateName(to), cause);
}

void changeFace(int8_t delta) {
  if (delta == 0) {
    return;
  }

  if (delta > 0 && face_idx == NUM_FACES - 1) {
    face_idx = 0;
  } else if (delta < 0 && face_idx == 0) {
    face_idx = NUM_FACES - 1;
  } else {
    face_idx += delta;
  }

  display.setFace(faces[face_idx]);
  display.setColorPalette(color_palettes[face_idx]);
  face_settings.saveFaceIndex(face_idx);  // keep it over a power cycle
}

void changeExpression(int8_t delta) {
  if (delta == 0) {
    return;
  }

  if (delta > 0 && expression_idx == expressions_size - 1) {
    expression_idx = 0;
  } else if (delta < 0 && expression_idx == 0) {
    expression_idx = expressions_size - 1;
  } else {
    expression_idx += delta;
  }
  setExpression(static_cast<stackchan::display::Expression>(
      expression_idx %
      (static_cast<int>(stackchan::display::Expression::kRelax) + 1)));
}

// show the expression and play the voice for it
void setExpression(stackchan::display::Expression expression) {
  display.getExpressionWeight().setEmotionalExpression(expression, 255);
  expression_voice.onExpression(expression);
}

void assignMiaPalette(ColorPalette* palette) {
  using stackchan::display::DrawingLocation;
  palette->set(DrawingLocation::kIris1,
               M5.Lcd.color24to16(0x4A99D9));  // iris 1, #4A99D9
  palette->set(DrawingLocation::kEyelash, M5.Lcd.color24to16(0x953346));
  palette->set(DrawingLocation::kEyelid,
               M5.Lcd.color24to16(0x63436F));  // #63436F
  palette->set(DrawingLocation::kIrisBackground, TFT_BLACK);
  palette->set(DrawingLocation::kIris2,
               M5.Lcd.color24to16(0xBFEDE8));  // iris2,#BFEDE8
  palette->set(DrawingLocation::kPupil,
               M5.Lcd.color24to16(0x2D493A));  // #2D493A
  palette->set(DrawingLocation::kEyeHighlight, TFT_WHITE);
  palette->set(DrawingLocation::kSkin,
               M5.Lcd.color24to16(0xfac2a8));  // skin
  palette->set(DrawingLocation::kEyeBrow,
               M5.Lcd.color24to16(0x63434F));  // #63434F
  palette->set(DrawingLocation::kMouthBackground, M5.Lcd.color24to16(0x63434F));
  palette->set(DrawingLocation::kInnerMouth,
               M5.Lcd.color24to16(0x8B0035));  // #8B0035
  palette->set(DrawingLocation::kCheek1,
               M5.Lcd.color24to16(0xd77398));  // cheek #d77398
}

// Values for the Status screen.
void fillStatus(stackchan::ui::StatusSnapshot& st) {
  using stackchan::display::Expression;
  st.battery_percent = M5.Power.getBatteryLevel();
  st.charging = M5.Power.isCharging() == m5::Power_Class::is_charging;
  st.battery_mv = M5.Power.getBatteryVoltage();
  st.behavior_state = stackchan::behavior::stateName(behavior.state());
  // the expression with the largest weight
  static const struct { Expression e; const char* name; } names[] = {
      {Expression::kNeutral, "neutral"}, {Expression::kSmile, "smile"},
      {Expression::kGrin, "grin"},       {Expression::kRelax, "relax"},
      {Expression::kAngry, "angry"},     {Expression::kSad, "sad"},
      {Expression::kDoubt, "doubt"},     {Expression::kSleepy, "sleepy"},
      {Expression::kSurprised, "surprised"}, {Expression::kUpset, "upset"}};
  unsigned char best = 0;
  st.expression = "neutral";
  for (auto& n : names) {
    unsigned char w = display.getExpressionWeight().get(n.e);
    if (w > best) {
      best = w;
      st.expression = n.name;
    }
  }
  st.noise_floor = sound_monitor.noiseFloor();
  st.uptime_s = millis() / 1000;
  st.free_heap = ESP.getFreeHeap();
  st.free_psram = ESP.getFreePsram();
}

// Actions of the Expression screen.
void initUi() {
  using stackchan::display::Expression;
  stackchan::ui::ExpressionActions actions;
  actions.select = [](Expression e) {
    manual_expression_until_ms = millis() + kManualExpressionHoldMs;
    setExpression(e);
  };
  actions.toggleBlush = [] {
    auto& w = display.getExpressionWeight();
    w.set(Expression::kBlush, w.get(Expression::kBlush) > 128 ? 0 : 255);
  };
  actions.blushOn = [] {
    return display.getExpressionWeight().get(Expression::kBlush) > 128;
  };
  actions.autoMode = [] { manual_expression_until_ms = 0; };
  stackchan::ui::SettingsActions settings_actions;
  settings_actions.faceIndex = [] { return face_idx; };
  settings_actions.face_count = NUM_FACES;
  settings_actions.changeFace = [](int8_t delta) { changeFace(delta); };
  settings_actions.apply = [](const stackchan::settings::UiSettings& s) {
    M5.Lcd.setBrightness(s.brightness);
    expression_voice.volume = s.volume;
    expression_voice.muted = s.silent != 0;
    // silent mode releases the servos (the head can be moved by hand); turning
    // it off gives the torque back so the next motion works
    if ((s.silent != 0) != silent_applied) {
      silent_applied = s.silent != 0;
      M5StackChan.Motion.setTorqueEnabled(!silent_applied);
    }
  };
  settings_actions.save = [](const stackchan::settings::UiSettings& s) {
    ui_settings_store.save(s);
  };
  stackchan::ui::StatusActions status_actions;
  status_actions.fill = fillStatus;

  // About screen: the text is built once
  static char about_firmware[48], about_built[48], about_arduino[48],
      about_idf[48], about_libs[48], about_m5[48];
  static const char* about_lines[] = {about_firmware, about_built,
                                      "Board  M5Stack CoreS3", about_arduino,
                                      about_idf,      about_libs,
                                      about_m5};
  snprintf(about_firmware, sizeof(about_firmware), "Firmware  stackchan-agent %s",
           AGENT_VERSION);
  snprintf(about_built, sizeof(about_built), "Built  %s %s", __DATE__, __TIME__);
  snprintf(about_arduino, sizeof(about_arduino), "Arduino-ESP32  %d.%d.%d",
           ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR,
           ESP_ARDUINO_VERSION_PATCH);
  snprintf(about_idf, sizeof(about_idf), "ESP-IDF  %s", ESP.getSdkVersion());
  snprintf(about_libs, sizeof(about_libs), "display %s / voice %s",
           DISPLAY_LIB_VERSION, VOICE_LIB_VERSION);
  snprintf(about_m5, sizeof(about_m5), "M5Unified %s", PINNED_M5UNIFIED_VERSION);
  ui_manager.setAbout(about_lines, sizeof(about_lines) / sizeof(about_lines[0]));
  ui_manager.begin(actions, settings_actions, status_actions);
}
