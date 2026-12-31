// See patches/rexglue/README.md for build instructions.
// Exercise the patched input system without a window, real devices or game files.
#include <rex/cvar.h>
#include <rex/input/device_assignment.h>
#include <rex/input/input_system.h>
#include <rex/input/mnk/mnk_input_driver.h>
#include <rex/ui/ui_event.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>

using namespace std::chrono_literals;
using namespace rex::input;
using rex::ui::MouseEvent;
using rex::ui::VirtualKey;

static void Check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL %s\n", message);
    std::exit(1);
  }
}

static void CheckTiming() {
  mnk::AfroInput buffer;
  const auto start = mnk::AfroInput::Time{} + 1s;
  for (auto period : {8ms, 17ms, 33ms, 43ms}) {
    // Sweep each phase of a poll. A brief event must reach precisely one read.
    for (auto phase = 0ms; phase < period; phase += 1ms) {
      buffer.Reset(start);
      buffer.Move(0.25f, -0.5f, start + phase);
      buffer.Press(X_INPUT_GAMEPAD_Y, start + phase);
      const auto first = buffer.Read(start + period, 5ms);
      Check(first.x > 0 && first.y < 0 && first.pressed == X_INPUT_GAMEPAD_Y, "missed event");
      const auto second = buffer.Read(start + 2 * period, 5ms);
      Check(!second.x && !second.y && !second.pressed, "repeated event");
    }
    buffer.Reset(start);
    for (auto phase = 0ms; phase < period; phase += 1ms)
      buffer.Move(0.25f, 0, start + phase);
    Check(std::abs(buffer.Read(start + period, 5ms).x - 250.0) < 0.001, "speed depends on FPS");
  }
  buffer.Reset(start);
  buffer.Move(1, 0, start + 1ms);
  buffer.Press(X_INPUT_GAMEPAD_A, start + 1ms);
  const auto first = buffer.Read(start + 8ms, 20ms);
  const auto second = buffer.Read(start + 16ms, 20ms);
  Check(first.x == 50 && second.x == 50 && !second.pressed, "custom smoothing");
  Check(!buffer.Read(start + 24ms, 20ms).x, "smoothing tail");
  buffer.Move(1, 0, start + 25ms);
  buffer.Press(X_INPUT_GAMEPAD_X, start + 25ms);
  buffer.Press(X_INPUT_GAMEPAD_Y, start + 299ms);
  const auto resumed = buffer.Read(start + 300ms, 5ms);
  Check(!resumed.x && resumed.pressed == X_INPUT_GAMEPAD_Y, "stale input after stall");
}

int main() {
  CheckTiming();
  rex::cvar::SetFlagByName("mnk_mode", "true");
  rex::cvar::SetFlagByName("mnk_mouse", "true");
  rex::cvar::SetFlagByName("keybind_x", "LMB");
  rex::cvar::SetFlagByName("keybind_b", "E");
  InputSystem input(nullptr);
  auto driver = std::make_unique<mnk::MnkInputDriver>(nullptr, 0);
  auto* keyboard = driver.get();
  input.AddDriver(std::move(driver));
  input.SetDeviceAssignment(std::make_unique<SlotAssignment>());
  auto read = [&] {
    X_INPUT_STATE s{};
    Check(input.GetState(0, &s) == 0, "guest read");
    return s.gamepad;
  };
  auto peek = [&] {
    X_INPUT_STATE s{};
    Check(input.GetStateForUI(0, &s) == 0, "UI read");
    return s.gamepad;
  };
  auto neutral = [&] {
    const auto pad = read();
    Check(!pad.buttons && !pad.thumb_rx && !pad.thumb_ry, "unexpected input");
  };
  MouseEvent click(nullptr, MouseEvent::Button::kLeft, 0, 0);
  rex::ui::KeyEvent key(nullptr, VirtualKey::kE, 1, false, false, false, false, false);
  int x = 0;
  auto burst = [&] {
    MouseEvent motion(nullptr, MouseEvent::Button::kNone, x += 4, 0);
    keyboard->OnMouseMove(motion);
    keyboard->OnMouseDown(click);
    keyboard->OnMouseUp(click);
    keyboard->OnKeyDown(key);
    keyboard->OnKeyUp(key);
  };
  neutral();
  for (auto delay : {8ms, 17ms, 33ms, 43ms}) {
    burst();
    std::this_thread::sleep_for(delay);
    Check(!peek().buttons, "UI saw a released button");
    Check(input.GetState(0, nullptr) == 0, "connection query");
    const auto pad = read();
    Check(pad.thumb_rx > 0 && !pad.thumb_ry, "dropped mouse motion");
    Check(pad.buttons == (X_INPUT_GAMEPAD_X | X_INPUT_GAMEPAD_B), "dropped click or key");
    neutral();
  }
  keyboard->OnMouseDown(click);
  Check(read().buttons == X_INPUT_GAMEPAD_X, "first held frame");
  Check(read().buttons == X_INPUT_GAMEPAD_X, "second held frame");
  keyboard->OnMouseUp(click);
  neutral();

  input.AddUIInputBlocker();
  burst();
  neutral();
  input.RemoveUIInputBlocker();
  neutral();

  input.AddUIInputBlocker();
  keyboard->OnMouseDown(click);
  Check(peek().buttons == X_INPUT_GAMEPAD_X, "menu button");
  input.RemoveUIInputBlocker();
  neutral();
  keyboard->OnMouseUp(click);
  neutral();

  burst();
  rex::ui::UISetupEvent focus;
  keyboard->OnLostFocus(focus);
  keyboard->OnGotFocus(focus);
  neutral();
  std::puts("ok: game polls, UI, clicks, keys, holds and focus");
}
