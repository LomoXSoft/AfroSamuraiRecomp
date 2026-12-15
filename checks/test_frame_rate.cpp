#include "../app/src/frame_rate.h"
#include "../app/src/host_vsync.h"

#include <cmath>
#include <cstdio>

namespace {
int failures = 0;
void Check(double value, double expected, const char* message) {
  if (!std::isfinite(value) || std::abs(value - expected) > 0.00001) {
    std::fprintf(stderr, "%s: got %.8f, expected %.8f\n", message, value, expected);
    ++failures;
  }
}
}  // namespace

int main() {
  using namespace afro;
  for (int fps : kFrameRates)
    Check(kFrameRates[FrameRateIndex(fps)], fps, "saved rate round trip");
  static_assert(FrameRateIndex(-1) == 0 && FrameRateIndex(144) == 0);
  static_assert(RefreshesPerFrame(0, 120) == 0);
  static_assert(RefreshesPerFrame(1, 120) == 1);
  static_assert(RefreshesPerFrame(2, 120) == 1);
  static_assert(RefreshesPerFrame(3, 120) == 3);
  static_assert(RefreshesPerFrame(4, 120) == 2);
  for (int multiple : {1, 2, 3, 4}) {
    Check(RefreshesPerFrame(multiple, 60), multiple, "60 FPS refresh count");
    Check(RefreshesPerFrame(multiple, 30), multiple * 2, "30 FPS refresh count");
  }

  FrameStep step;
  for (int fps : {30, 60, 120, 30, 120, 60}) {
    double seconds = 0;
    for (int i = 0; i < fps; ++i)
      seconds += step.Next(fps, i == 0 ? 2.0 : 1.0 / fps, 0);
    Check(seconds, 1, "one second of play, excluding time in the menu");
  }
  for (int fps : {120, 90, 60, 45, 30}) {
    for (int i = 0; i < 4; ++i) step.Next(120, 1.0 / fps, 0);
    Check(step.Next(120, 1.0 / fps, 0), 1.0 / fps, "variable 120 FPS mode");
  }
  for (int i = 0; i < 4; ++i) step.Next(120, 1.0 / 120, 0);
  for (int i = 0; i < 8; ++i)
    step.Next(120, 1.0 / 120 + (i % 2 ? 0.001 : -0.001), 0);
  Check(step.Next(120, 1.0 / 120 - 0.001, 0), 1.0 / 120, "early/late timer jitter");
  Check(step.Next(120, 0, 1.0 / 120), 1.0 / 120, "one 120 Hz refresh");
  Check(step.Next(120, 0, 2.0 / 120), 1.0 / 60, "one missed refresh");
  Check(step.Next(120, 0, 1.0 / 119.88), 1.0 / 119.88, "fractional refresh");
  Check(step.Next(120, 0, 2.0), 1.0 / 30, "bounded step after a long pause");
  Check(step.Next(120, 0.5, 0), 1.0 / 120, "fallback drops stale display timing");
  if (!failures) std::puts("30/60/120 FPS settings, clocks and transitions passed");
  return failures ? 1 : 0;
}
