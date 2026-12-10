# UI screens: status and settings panels (design draft)

Status: **draft, nothing is implemented yet.** This document fixes the concept, the gestures, the architecture and the order of work so that the implementation can be split into small PRs. Open questions are collected at the end.

## 1. Purpose and non-goals

Today the CoreS3 screen only shows the face. The only controls are flicks (expression / face) and the three touch buttons. There is no way to see the battery or the Wi-Fi state, or to change a setting, without reflashing.

Goal: a swipe-navigated set of screens, like the watch face of a smart watch or the mode screens of an action camera.

- The **face stays the home screen**. The robot is a character first, a gadget second.
- Swiping from a screen edge opens a **panel** (status, settings). Swiping back returns to the face.
- Settings are changed on the device and **kept over power cycles** (NVS, same per-key design as `FaceSettingsStore`).

Non-goals (for now): a general widget toolkit, text input with a keyboard, Wi-Fi provisioning, BLE UI (the BLE service is disabled), localization, a PC / phone companion app.

## 2. Concept

Manual expression changes move out of the face into their own **Expression screen**. The face then no longer interprets flicks, so the whole face area is free for navigation swipes.

```mermaid
flowchart LR
    About["About<br/>(swipe right)"]
    Expr["Expression<br/>(swipe left)"]
    Face(("Face<br/>home"))
    Status["Status<br/>(swipe down)"]
    Settings["Settings<br/>(swipe up)"]
    Face -- "swipe right" --> About
    About -- "swipe left / tap close" --> Face
    Face -- "swipe left" --> Expr
    Expr -- "swipe right / tap close" --> Face
    Face -- "swipe down" --> Status
    Status -- "swipe up / tap close" --> Face
    Face -- "swipe up" --> Settings
    Settings -- "swipe down / tap close" --> Face
    Settings -- "tap item" --> Detail["Setting detail<br/>(slider / choice)"]
    Detail -- "swipe right / tap back" --> Settings
```

Layout: a cross. The face is in the centre; Expression is on the right (swipe left), About on the left (swipe right), Status above, Settings below. About is a temporary screen that shows the firmware version; it holds the left slot until a better use is found. Each screen is one swipe from the face, and one swipe back.

## 3. Screens (320 x 240, landscape)

### 3.1 Face (home)

The face only. `Display::update()` draws it at 30 Hz. Touching the head area still sends `kTouched`; flicks no longer change the expression (see 3.2).

### 3.2 Expression screen

Replaces the left/right flicks of today (`changeExpression`). It lists the expressions of `stackchan::display::Expression` as a grid of buttons with the face as a small live preview, so the effect is seen right away.

```
+--------------------------------------------+
|  Expression                      [ > ]     |
+--------------------------------------------+
|  +------+ +------+ +------+ +------+      |
|  |neutral| |angry | | sad  | |doubt |      |
|  +------+ +------+ +------+ +------+      |
|  |sleepy | |smile | | grin | |surpr.|      |
|  +------+ +------+ +------+ +------+      |
|  |upset  | |relax | |blush | | auto |      |
|  +------+ +------+ +------+ +------+      |
+--------------------------------------------+
```

- Tap a button: set the expression through `setExpression()` (so the voice of `ExpressionVoice` still plays). The selected one is highlighted.
- `kBlush` is a decoration and is a toggle, not a choice (it is not cleared by emotional expressions).
- "auto" hands control back to the behavior controller. While a manual expression is held, the behavior controller must not overwrite it; the hold ends on "auto" or after a timeout (see "Manual expression hold" in section 8).
- Going back to the face keeps the chosen expression, so this screen is also the way to "pose" the robot.

### 3.3 About screen (temporary)

A placeholder for the left slot. It only shows the firmware version and what the build is made of.

```
+--------------------------------------------+
|  [ < ]  About                              |
+--------------------------------------------+
|  Firmware   stackchan-agent  0.1.0-3-gabc123|
|  Built      2026-12-08 12:34               |
|  Board      M5Stack CoreS3                 |
|  Platform   espressif32 8.0.0 (Arduino 3.3.12)|
|  Libraries  display 0.6.0 / voice 0.1.0    |
|             M5Unified 0.2.26               |
+--------------------------------------------+
```

- Read-only; no state, no NVS.
- The version comes from build flags without `extra_scripts` (the user wants to avoid them): `AGENT_VERSION` is a plain string in `platformio.ini` (`-DAGENT_VERSION=\"0.1.0\"`) and is bumped by hand with the release tag. Build date / time are `__DATE__` / `__TIME__`. A git-describe string would need a script, so it is not used (this settles "Version flag" in section 8).
- Library versions are the pinned tags of `platformio.ini`, repeated as flags in the same file so that there is a single place to edit.
- Platform and Arduino versions: `ESP.getSdkVersion()` and `ESP_ARDUINO_VERSION_*` macros.
- The status dashboard (3.4) therefore does not need to show versions.

### 3.4 Status dashboard

Read-only. Updated at 2 Hz while visible.

```
+--------------------------------------------+
|  Status                          [ v ] 12:34|   <- title bar, close handle
+--------------------------------------------+
|  Battery   [#######---]  72 %   charging   |
|  Mood      relax            Behavior: Idle |
|  Sound     [##--------]  noise floor 410   |
|  Wi-Fi     off                             |
|  Uptime    01:23:45      Heap  182 kB free |
|  Version   agent 0.x / display 0.6.0       |
+--------------------------------------------+
```

| item | source | available now |
| --- | --- | --- |
| battery level / charging | `M5.Power.getBatteryLevel()`, `isCharging()` (already read by `BatteryMonitor`) | yes |
| battery voltage / current | `M5.Power.getBatteryVoltage()`, `getBatteryCurrent()` | yes |
| behavior state, mood | `Behavior` (current state name, current expression) | needs a getter |
| sound level | `SoundMonitor` (RMS, noise floor) | needs a getter |
| uptime, free heap, PSRAM | `millis()`, `ESP.getFreeHeap()`, `ESP.getFreePsram()` | yes |
| Wi-Fi / BLE | not used in the firmware yet | later |
| servo state (angle, temperature) | servo bus | later, needs the servo driver |

A page of the dashboard must not need hardware access that disturbs other tasks: it reads a `StatusSnapshot` (section 5.3) filled by the normal tasks.

### 3.5 Settings list

A vertical list, one row per setting, scrolled by dragging (up/down). Tap a row to open its detail; tap again or swipe right to go back.

```
+--------------------------------------------+
|  Settings                        [ ^ ]     |
+--------------------------------------------+
|  Face type          Toon 1             >   |
|  Speaker volume     [######----]           |
|  Screen brightness  [########--]           |
|  Voice character    robot              >   |
|  Servo motion       on  [ON ]              |
|  Sleep timeout      5 min              >   |
+--------------------------------------------+
```

Rows have three kinds: **toggle** (tap), **slider** (tap the "-" / "+" buttons, 16 steps; no dragging, because a horizontal drag would be taken as a swipe), **choice** (tap cycles through the values). As built in phase 3 there are four rows without scrolling: face type (choice), volume and brightness (sliders), screen timeout (choice).

| setting | type | NVS key (uint8 unless noted) | needs |
| --- | --- | --- | --- |
| face type | choice | `face` (exists) | nothing, `changeFace()` |
| speaker volume | slider 0-255 | `vol` | `M5.Speaker.setVolume()` |
| screen brightness | slider 0-255 | `bright` | `M5.Display.setBrightness()` |
| voice character | choice (6) | `voice` | `ExpressionVoice` setter |
| voice on/off | toggle | `voice_on` | `ExpressionVoice` setter |
| servo motion on/off | toggle | `servo_on` | animation gate |
| screen timeout | choice (15 / 30 / 60 / 120 s / never), default **60 s** | `ui_timeout` | `UiManager` |
| sleep timeout | choice (off / 1 / 5 / 15 min) | `sleep_min` | `Behavior` config |
| hair / eye colors, part types | choice / color | later | IDs in stackchan-display (open task) |

Rules (carried over from the face persistence design):

- one NVS key per value, so adding a key never breaks stored data;
- sanitize on load (out of range -> default);
- write only when the value changes; while a slider is dragged, write once on release, not per frame (flash wear).

## 4. Gestures

Gestures on the face today (`M5_update` in `main.cpp`) and what happens to them:

| gesture | now | after this change |
| --- | --- | --- |
| flick left / right | change expression | **moves to the Expression screen**; on the face, swipe left opens it (swipe right opens About) |
| flick up / down | change face | **moves to Settings ("face type")**; on the face, swipe up / down opens a panel |
| BtnA / B / C (touch emulation) | button actions | unchanged |
| click on the head area | `kTouched` event | unchanged |

Because the face no longer owns any flick, a swipe that starts **anywhere on the face** can be a navigation swipe. No edge band is needed, which also removes the bottom-band overlap with the touch-emulated buttons (see "Bottom band" in section 8).

| gesture on the face | result |
| --- | --- |
| swipe left (>= 40 px) | open Expression |
| swipe right | open About |
| swipe down | open Status |
| swipe up | open Settings |
| tap on the head | `kTouched` (unchanged) |
| inside a panel: drag along its scroll axis | scroll the panel |
| inside a panel: swipe back toward the face, or tap the close handle | return to the face |

Notes:

- Direction is decided by the dominant axis of the drag (`distanceX()` vs `distanceY()`); below 40 px, or when the touch ends in place, it is a tap.
- Use `m5::touch_detail_t` (`base_x`, `base_y`, `distanceX()`, `distanceY()`, `isDragging()`, `wasFlicked()`).
- Inside a scrolling panel (Settings, Status) a vertical drag scrolls; to avoid fighting with "swipe back", leaving is done from the title bar (swipe from the bar) or with the close handle.
- A panel follows the finger during the drag and snaps open or closed on release. If the frame rate suffers, fall back to a plain transition without following.
- Screen timeout: a screen other than the face returns to the face after **60 s** without touch (default). It is a setting (`ui_timeout`, choice 15 / 30 / 60 / 120 s / never, default 60 s). Setting changes are already saved.
- If the old face-type flick should be kept on the face, the edge-band rule is needed again (a swipe starting in a 28 px top / bottom band opens a panel, other flicks keep their old meaning). The flick was removed in the end (see "Face-type flick" in section 8).

## 5. Architecture

### 5.1 Overview

```mermaid
flowchart TD
    Touch["M5.Touch<br/>(M5_update task)"] --> GR["GestureRecognizer<br/>(pure C++)"]
    GR --> UM["UiManager<br/>(state: Face / Status / Settings / Detail)"]
    UM -- "draw()" --> Screens["Screen implementations<br/>StatusScreen, SettingsScreen"]
    UM -- "show/hide face" --> Disp["stackchan-display Display"]
    Tasks["Battery / Sound / Behavior tasks"] --> Snap["StatusSnapshot"]
    Snap --> Screens
    Screens -- "set" --> Settings["Settings + SettingsStore (NVS)"]
    Settings --> Apply["apply to speaker, backlight,<br/>ExpressionVoice, Behavior"]
```

New files in `include/` (header style of the existing code), `src/` stays thin:

| file | content | Arduino dependency |
| --- | --- | --- |
| `UiGesture.hpp` | `GestureRecognizer`: turns raw touch samples (x, y, phase, time) into `Gesture` values (`kSwipeLeft`, `kSwipeRight`, `kSwipeUp`, `kSwipeDown`, `kDrag`, `kTap`) | none (host-testable) |
| `UiState.hpp` | `UiState` enum (`kFace`, `kAbout`, `kExpression`, `kStatus`, `kSettings`, `kDetail`) and the transition table `next(state, gesture)` | none (host-testable) |
| `StatusSnapshot.hpp` | plain struct with the values of 3.4, filled by the tasks | none |
| `Settings.hpp` | `Settings` struct (all values, defaults, `sanitize()`) generalizing `FaceSettings` | none (host-testable) |
| `SettingsStore.hpp` | NVS load/save per key (generalizes `FaceSettingsStore`) | `Preferences` |
| `UiManager.hpp` | owns the state, the panel sprite, calls `draw()` of the active `Screen`, pauses the face | M5Unified |
| `Screen.hpp`, `ExpressionScreen.hpp`, `AboutScreen.hpp`, `StatusScreen.hpp`, `SettingsScreen.hpp` | `Screen` interface (`draw(canvas)`, `onGesture(g)`) and the four screens | M5Unified |

`FaceSettings` / `FaceSettingsStore` are kept (only the face key exists today); they either become a part of `Settings` or stay as they are and are wrapped. The decision is made in phase 3.

### 5.2 Drawing and the face task

- `Facial_Update` (30 Hz) calls `display.update()`, which draws into a sprite that is created and deleted every frame and pushed to the LCD. While a panel covers the screen the face must not be drawn over it: `UiManager` gates the task (`if (ui.isFaceVisible()) display.update();`).
- During a drag both are visible. `UiManager` draws the panel sprite at an offset on top of the face frame; for this `Display` would need a hook or a way to get the finished frame (`getCanvas()` exists, but the sprite is deleted right after the push). Phase 2 decides between: (a) an optional "overlay callback" in stackchan-display called before `pushSprite`, (b) a plain transition without following the finger. (b) needs no library change and is the first implementation.
- The panel sprite (320x240, 16 bit = 150 kB) is created in PSRAM when a panel opens and deleted when it closes, so the face path keeps its memory.
- Drawing a panel is cheap (text and rectangles) and runs at 10 to 30 Hz only while open; the cooperative `TaskManager` means a slow draw delays the other tasks, so avoid full-screen redraws when nothing changed (dirty flag).

### 5.3 Data flow

- Tasks write to `StatusSnapshot` (battery task at 1 Hz, sound task at 20 Hz, behavior task 30 Hz); `StatusScreen` only reads. All tasks run in the same cooperative loop, so no lock is needed (revisit if a task moves to its own FreeRTOS task).
- A setting change goes `SettingsScreen` -> `Settings` (in memory) -> `apply()` (immediate effect) -> `SettingsStore` (NVS, on release / on change).
- `Settings::apply()` is the one place that knows how a value reaches the hardware; screens do not call M5 APIs directly.

### 5.4 Interaction with the rest of the firmware

- **Behavior**: opening a panel is an interaction; send `kTouched` once so the robot does not fall asleep while the user is in the menu, and do not play idle motions or voices while a panel is open. Add an event `kUiOpened` / `kUiClosed` only if the plain `kTouched` is not enough.
- **Microphone / speaker share the I2S port**: a volume slider that previews the sound plays a voice, which stops the microphone for a moment (as `ExpressionVoice` already does). Preview on release only.
- **Servo motion**: while a screen is open, and for **10 s after the last touch of the screen** (also on the face), no animation is played, so the head does not move while the user operates the robot. Behavior motion requests in that time are dropped, not delayed. Touching the head sensor does not count.
- **Low battery / loud sound events** keep working in the background; a `kBatteryLow` while a panel is open closes it so the warning face is visible.
- **Serial log**: log the state transitions with `M5_LOGI` (see the serial notes in `CLAUDE.md`).

## 6. Implementation plan

Each phase is one PR and must build for `m5stack-cores3-stackchan-body` and pass the host tests. Phases 1 and 2 are the minimum to see something on the device.

| phase | content | acceptance |
| --- | --- | --- |
| 1 | `UiGesture.hpp`, `UiState.hpp` + host tests (`test/test_ui_gesture.cpp`, `test_ui_state.cpp`). Wire the recognizer into `M5_update`, log the gestures only (the old flick handling stays for now). | Swipes in four directions appear in the serial log; the old flicks still work; host tests pass. |
| 2 | `UiManager`, `Screen`, `ExpressionScreen`: swipe left opens Expression, swipe right (or the close handle) returns; face paused while a screen is open; 60 s screen timeout (fixed value for now). Remove the expression flick from `M5_update` and add the manual-expression hold. Until Settings exists (phase 3), swipe up / down on the face still changes the face as a stopgap; the manual hold is a fixed 60 s ("Manual expression hold" in section 8 stays open). **This is the first release scope.** | Expression is chosen on its screen and kept on the face; the flick no longer changes it; the screen returns to the face after 60 s without touch; the face resumes with no flicker; no leak after 100 open/close cycles (free heap logged). |
| 3 (built) | `Settings`, `SettingsStore`, `SettingsScreen` with **volume, brightness and face type**. Move `face` into the same store; the face-type flick is removed. `ui_timeout` becomes a setting here. Swipe up opens Settings. | Values survive a power cycle; stored data of the previous firmware (only `face`) still loads. |
| 3b (built) | `AboutScreen` (build flags `AGENT_VERSION` etc. in `platformio.ini`) and `StatusScreen` (real battery / uptime / heap); swipe right opens About, swipe down opens Status. | About shows the version; Status opens and closes; both return after the screen timeout. |
| 4 | More settings (voice character, voice on/off, servo on/off, sleep timeout) with `apply()` into `ExpressionVoice`, animation, `Behavior`. | Each setting takes effect immediately and after a reboot. |
| 5 | Polish: drag-following transition, idle timeout, scroll inertia, Behavior integration. | Panels feel smooth (>= 20 fps while dragging); the robot does not sleep inside a panel. |
| later | Wi-Fi / BLE status, servo status, color and part pickers (after stackchan-display can build parts from IDs). | tracked in the workspace README "Open tasks". |

## 7. Test plan

- **Host tests (PC, no hardware)**: gesture classification (start band, distance, velocity thresholds, cancel), state transitions (every state x gesture), `Settings::sanitize()` and defaults. They follow `test_behavior.cpp` / `test_face_settings.cpp`: `g++ -std=c++17 -Wall -Iinclude test/<name>.cpp -o <name> && ./<name>`.
- **On the device (manual checklist, in each PR description)**: edge swipe from all four screen sides; a flick that starts 20 px from the edge; fast and slow swipes; opening a panel during a voice; during a loud sound; at low battery; power cycle after each setting; touch screen after the 60 s screen timeout.
- Memory: log free heap and PSRAM on every open/close.

## 8. Open questions and decisions

Each item has a name; the references in the other sections use that name.

Decided:

- ~~Layout~~: the cross (Expression right, About left, Status above, Settings below).
- ~~First scope~~: **Expression only** (with the gesture / `UiManager` infrastructure). About, Status and Settings followed in later phases.
- ~~Bottom band~~: checked on the device in phase 1 (log only); no collision with the touch-emulated BtnA/B/C was found.
- ~~Setting list~~: the first settings are **volume, brightness and face type**; the others in 3.5 follow later.
- ~~Language~~: **English labels only** (keep the strings in one place so a translation can be added later).
- ~~Version flag~~: a hand-edited `AGENT_VERSION` flag in `platformio.ini` plus `__DATE__` / `__TIME__` (no `extra_scripts`).
- ~~Face-type flick~~: moved to Settings and the up / down flick on the face is removed (BtnA still switches the face).

Open:

- **Manual expression hold**: how long does a manually chosen expression stay before the behavior controller takes over again? It is a fixed 60 s now; alternatives are "until the user presses auto" or "until the next behavior event".
- **About screen later**: it is temporary; what should the left slot become (for example logs, servo calibration, Wi-Fi)?

## 9. References

- [policy.md](policy.md): overall design (sensors, policy, action).
- [behavior.md](behavior.md): the behavior controller whose events a UI interaction must feed.
- [hardware.md](hardware.md): touch interrupt, internal I2C, I2S sharing.
- `src/main.cpp`: `M5_update` (touch handling), `Facial_Update`, `changeFace()`.
- `include/FaceSettings.hpp`, `include/FaceSettingsStore.hpp`: the persistence pattern to generalize.
- M5Unified `m5::touch_detail_t`: `base_x`, `base_y`, `distanceX()`, `distanceY()`, `isDragging()`, `wasFlicked()`.

## 10. Implementation notes (phase 3)

- Brightness has a lower limit (`kBrightnessMin` = 16) so the UI cannot be made unreadable.
- Changed values are applied at once and written to the flash one second after the last tap (or when the screen is left), not at every tap.
- The volume has no sound preview yet (it would stop the microphone, see 5.4); it takes effect with the next voice.
- Face type: a tap switches to the next face (the face is not visible behind the screen; the number shows which one). The up / down flick on the face is gone.
- Not yet: swipe down (Status) and swipe right (About) do nothing.
- Checked on the device: saving, brightness and the up / down swipes work. Deferred: the "-" / "+" icons are small (the tap area is larger than the icon); make the icons bigger later.

## 11. Implementation notes (phase 3b)

- About: the lines come from build flags in `platformio.ini` (`AGENT_VERSION`, `DISPLAY_LIB_VERSION`, `VOICE_LIB_VERSION`, `PINNED_M5UNIFIED_VERSION`), `__DATE__` / `__TIME__`, `ESP_ARDUINO_VERSION_*` and `ESP.getSdkVersion()`. `M5UNIFIED_VERSION` could not be used as a name: M5Unified defines it itself. Edit the flags by hand with the tags of `lib_deps_external`.
- Status: battery (level, charging, voltage), mood (the expression with the largest weight), behavior state, microphone noise floor, uptime, free heap and PSRAM. It is redrawn twice a second while open (`StatusSnapshot`, filled by `fillStatus()` in `main.cpp`).
- Swipe right opens About, swipe down opens Status; both return with the opposite swipe, the close handle, or the screen timeout.

## 12. Silent mode

A toggle at the bottom of the Settings screen (NVS key `silent`, off by default, kept over a power cycle). While it is on:

- **no voice**: `ExpressionVoice::muted` stops the sounds of the expressions (the speech balloon text is still shown);
- **no servo motion, and the servos are released (limp)**: `motionAllowed()` is false, so the animation controller is paused, Behavior motion requests and the BtnC demo motion are dropped, and the head does not go home or nod at start-up. The torque is turned off with `M5StackChan.Motion.setTorqueEnabled(false)` (at start-up and when the mode is turned on), so the head can be moved by hand; turning the mode off gives the torque back. The StackChan-BSP also releases the torque by itself when the head is at rest (`setAutoTorqueReleaseEnabled`, on by default), so the difference is mainly while a motion is running.

The face, the touch screen and the screens work as usual.
