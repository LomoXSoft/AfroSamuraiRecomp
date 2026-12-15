// Standalone C++17 test. No DXGI device or game files needed.
#include "../app/src/host_vsync.h"

#include <chrono>
#include <cstdio>
#include <initializer_list>

namespace {
using namespace std::chrono;
struct Clock {
  using time_point = steady_clock::time_point;
  static inline time_point tick{seconds(1)};
  static time_point now() { return tick; }
};

int failures = 0;
void Check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    ++failures;
  }
}
}  // namespace

int main() {
  using namespace afro;
  static_assert(ReadVsync("0") == kGuestVsync && ReadVsync("1") == kVsyncOff);
  static_assert(ReadVsync("2") == kHostVsync && ReadVsync("20") == kGuestVsync);
  static_assert(VsyncForFrameRate(kHostVsync, false) == kHostVsync);
  static_assert(VsyncForFrameRate(kHostVsync, true) == kHostVsync);
  static_assert(VsyncForFrameRate(kGuestVsync, true) == kVsyncOff);
  static_assert(VsyncForFrameRate(kVsyncOff, false) == kGuestVsync);
  Check(!WaitForRefreshes<Clock>({}, 1.0 / 60, 1, [] { return false; }), "failed first wait");
  Check(WaitForRefreshes<Clock>({}, 1.0 / 60, 1, [] { return true; }), "first blank can be immediate");

  for (int multiple : {1, 2, 3, 4}) {
    for (double hz : {60.0 * multiple, 59.94 * multiple}) {
      const auto refresh = duration_cast<steady_clock::duration>(duration<double>(1 / hz));
      const double period = 1.0 / (60 * multiple);
      for (int frames : {1, 2, 1}) {
        const int expected = multiple * frames;
        auto last = Clock::now();
        int waits = 0;
        Check(WaitForRefreshes<Clock>(last, period, expected, [&] {
          ++waits;
          Clock::tick += refresh;
          return true;
        }), "working display rejected");
        Check(waits == expected, "wrong refresh count at 60/30 transition");

        // If a display goes to sleep, successful calls may stop blocking.
        // Even a frame that took more than half its budget must fall back.
        for (int work_ms : {2, 10}) {
          last = Clock::now();
          Clock::tick += milliseconds(work_ms * frames);
          waits = 0;
          Check(!WaitForRefreshes<Clock>(last, period, expected, [&] {
            ++waits;
            return true;
          }), "instant waits must not bypass the ordinary frame cap");
          Check(waits == expected + 1, "retry count must be bounded");
        }
        last = Clock::now();
        Clock::tick += refresh * expected;
        Check(WaitForRefreshes<Clock>(last, period, expected, [] { return true; }),
              "frame work already consumed the interval");
        Check(!WaitForRefreshes<Clock>(last, period, expected, [] { return false; }),
              "failed DXGI call after a valid frame");
      }
    }
  }
  if (!failures) std::puts("Host VSync settings and display waits passed");
  return failures ? 1 : 0;
}
