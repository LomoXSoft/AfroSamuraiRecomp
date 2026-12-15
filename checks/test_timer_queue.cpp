// Windows. Link with the patched rexruntime.lib and run beside rexruntime.dll.
// See patches/rexglue/README.md. No player files or GPU are needed.
#include <windows.h>
#include <timeapi.h>
#include <rex/thread/timer_queue.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <thread>
#include <vector>

using namespace std::chrono_literals;
using rex::thread::QueueTimerOnce;
using rex::thread::QueueTimerRecurring;
using Clock = rex::thread::TimerQueueWaitItem::clock;

static void Check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL %s\n", message);
    std::abort();
  }
}

int main() {
  // Wake an empty queue, then interrupt an armed wait with an earlier deadline.
  auto later = QueueTimerOnce([](void*) { Check(false, "cancelled timer fired"); },
                              nullptr, Clock::now() + 10s).lock();
  Check(bool(later), "long timer queued");
  std::this_thread::sleep_for(20ms);
  std::promise<Clock::time_point> first;
  auto deadline = Clock::now() + 5ms;
  QueueTimerOnce([&](void*) { first.set_value(Clock::now()); }, nullptr, deadline);
  auto future = first.get_future();
  Check(future.wait_for(2s) == std::future_status::ready, "missed earlier deadline");
  Check(future.get() >= deadline, "early callback");
  later->Disarm();

  // Exercise coalesced notifications and wrap the 512-slot queue several times.
  constexpr int producers = 4, each = 512;
  std::atomic<int> fired{0};
  std::atomic<bool> seen[producers * each]{};
  std::vector<std::thread> threads;
  for (int i = 0; i < producers; ++i) {
    threads.emplace_back([&, i] {
      for (int j = 0; j < each; ++j) {
        QueueTimerOnce([&, id = i * each + j](void*) {
          Check(!seen[id].exchange(true), "duplicate callback");
          ++fired;
        }, nullptr, Clock::now());
      }
    });
  }
  for (auto& thread : threads) thread.join();
  auto limit = Clock::now() + 3s;
  while (fired != producers * each && Clock::now() < limit) std::this_thread::sleep_for(1ms);
  Check(fired == producers * each, "lost notification");

  // Same cadence as KeTimeStampBundle. Report CPU cost and deadline error.
  // Scheduling varies by host, so only check correctness here.
  const bool precise = timeBeginPeriod(1) == TIMERR_NOERROR;
  std::vector<double> lag;
  lag.reserve(5000);
  ULONG64 first_cycle = 0, last_cycle = 0;
  auto due = Clock::now() + 10ms;
  const auto start = due;
  auto timer = QueueTimerRecurring([&](void*) {
    const auto now = Clock::now();
    if (lag.empty()) QueryThreadCycleTime(GetCurrentThread(), &first_cycle);
    lag.push_back(std::chrono::duration<double, std::micro>(now - due).count());
    due += 1ms;
    QueryThreadCycleTime(GetCurrentThread(), &last_cycle);
  }, nullptr, start, 1ms).lock();
  Check(bool(timer), "recurring timer queued");
  std::this_thread::sleep_until(start + 4s);
  timer->Disarm();
  if (precise) timeEndPeriod(1);
  Check(lag.size() >= 2, "recurring timer stalled");
  std::sort(lag.begin(), lag.end());
  Check(lag.front() >= 0, "recurring timer fired early");
  std::printf("%zu callbacks, %.0f cycles/tick, lateness (us) p50 %.1f p95 %.1f p99 %.1f\n",
              lag.size(), double(last_cycle - first_cycle) / (lag.size() - 1),
              lag[lag.size() / 2], lag[lag.size() * 95 / 100], lag[lag.size() * 99 / 100]);
}
