#pragma once

#include <algorithm>
#include <array>

namespace afro {

// Config value 0 keeps the retail present interval and its 30 FPS clock.
inline constexpr std::array<int, 3> kFrameRates{0, 60, 120};
constexpr int FrameRateIndex(int fps) {
  return fps == 120 ? 2 : fps == 60 ? 1 : 0;
}

// The presenter reports refreshes per 60 Hz frame. At 120 FPS the
// duration must still be a whole number of refreshes. When Host VSync
// is requested on a 60/180 Hz display, keep an even 60 FPS cadence.
constexpr int RefreshesPerFrame(int multiple, int cap) {
  if (multiple < 1 || multiple > 4) return 0;
  if (cap == 30) return multiple * 2;
  if (cap == 60) return multiple;
  if (cap == 120) return multiple % 2 == 0 ? multiple / 2 : multiple;
  return 0;
}

// Smooth the timer only. With Host VSync, a missed refresh has a known
// duration. Never carry a previous rate's samples across a mode change.
class FrameStep {
 public:
  float Next(int target, double elapsed, double synced) {
    const double minimum = 1.0 / target;
    if (target != target_ || (synced > 0) != synced_) {
      target_ = target;
      synced_ = synced > 0;
      samples_.fill(minimum);
      return float(synced_ ? std::clamp(synced, minimum, 1.0 / 30) : minimum);
    }
    if (synced_) return float(std::clamp(synced, minimum, 1.0 / 30));
    // At 120, average jitter before applying the lower bound. Clipping
    // every early frame while counting every late one speeds up play.
    samples_[index_] = std::clamp(elapsed, target == 120 ? 0.0 : minimum, 1.0 / 30);
    index_ = (index_ + 1) % samples_.size();
    const double mean = (samples_[0] + samples_[1] + samples_[2] + samples_[3]) / 4;
    return float(std::max(minimum, mean));
  }

 private:
  std::array<double, 4> samples_{};
  unsigned index_ = 0;
  int target_ = 0;
  bool synced_ = false;
};

}  // namespace afro
