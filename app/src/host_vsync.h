#pragma once

#include <chrono>
#include <string_view>

namespace afro {

// Stored in afro_language.cfg. Keep the two legacy indices unchanged.
enum VsyncMode { kGuestVsync = 0, kVsyncOff = 1, kHostVsync = 2 };

constexpr VsyncMode ReadVsync(std::string_view value) {
  return value == "2" ? kHostVsync : value == "1" ? kVsyncOff : kGuestVsync;
}

constexpr VsyncMode VsyncForFrameRate(int previous, bool unlocked) {
  if (previous == kHostVsync) return kHostVsync;
  return unlocked ? kVsyncOff : kGuestVsync;
}

// A successful DXGI call can still return without waiting (e.g. sleeping
// output). Bound the retries and require a plausible interval. The first
// blank establishes the phase and may arrive immediately.
template <typename Clock, typename Wait>
bool WaitForRefreshes(typename Clock::time_point last, double period, int refreshes, Wait wait) {
  const bool first = last == typename Clock::time_point{};
  const auto start = Clock::now();
  for (int i = 0; i <= refreshes; ++i) {
    if (!wait()) return false;
    if (first) return true;
    const auto now = Clock::now();
    const double elapsed = std::chrono::duration<double>(now - last).count();
    // Allow half a refresh of wake-up jitter, except when the waits
    // themselves took virtually no time. Otherwise 9 ms of frame work
    // could look like a 60 Hz refresh on an inactive display.
    const double tolerance = now - start < std::chrono::microseconds(100) ? 0.05 : 0.5;
    if (elapsed >= (refreshes - tolerance) * period) return true;
  }
  return false;
}

}  // namespace afro
