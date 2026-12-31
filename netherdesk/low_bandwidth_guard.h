// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace netherdesk {
inline bool LowBandwidthOfficeEnabled() {
  static const bool enabled = [] {
    const char* value = std::getenv("NETHERDESK_LOW_BW_OFFICE");
    return value && std::strcmp(value, "1") == 0;
  }();
  return enabled;
}

// Emergency spatial ceiling for a *known relay* desktop only. The transport
// estimate is the controller's estimate, not measured available link capacity.
// The media allocation already excludes other traffic/FEC/RTX. No bitrate
// floor, additional probes, packet discard, retransmission or auth changes.
class LowBandwidthOfficeGuard {
 public:
  struct Sample {
    int64_t now_ms = 0;
    bool enabled = false, screen = false, active = false, feedback_recent = false;
    int relay = -1;
    int64_t transport_bps = 0, media_bps = 0, rtt_ms = 0, queue_ms = 0;
    double loss = -1.0; // fraction; negative/unavailable is not evidence of recovery
  };

  static constexpr int kSmallPixels = 480 * 270;
  static constexpr int kOfficePixels = 640 * 400;
  static constexpr int kModeratePixels = 960 * 600;
  static constexpr int kRecoveryPixels = 1280 * 800;
  static constexpr int64_t kDownHoldMs = 1500, kUpHoldMs = 8000;
  static constexpr int64_t kMaxSampleGapMs = 1500;

  int PixelLimit() const {
    switch (level_) {
      case 1: return kSmallPixels;
      case 2: return kOfficePixels;
      case 3: return kModeratePixels;
      case 4: return kRecoveryPixels;
      default: return 0;
    }
  }
  bool Active() const { return level_ != 0; }
  int LimitPixels(int original) const {
    return Active() ? std::min(original, PixelLimit()) : original;
  }
  int LimitFps(int original) const {
    // This is only an upper bound on existing bandwidth/cadence decisions.
    // Never force additional frames when the regular allocator chose fewer.
    const int limit = level_ <= 2 ? 15 : level_ == 3 ? 24 : 30;
    return Active() ? std::min(original, limit) : original;
  }

  bool Observe(const Sample& s) {
    const int before = level_;
    if (!s.enabled || !s.screen || s.relay != 1) {
      Reset();
      return before != level_;
    }
    if (s.now_ms < 0 || (last_ms_ >= 0 &&
        (s.now_ms < last_ms_ || s.now_ms - last_ms_ > kMaxSampleGapMs))) {
      ClearCandidate(); // idle/discontinuous clocks cannot satisfy a hold
    }
    last_ms_ = s.now_ms;
    if (s.now_ms < 0 || !s.active || !s.feedback_recent ||
        s.transport_bps <= 0 || s.media_bps <= 0) {
      ClearCandidate();
      return false; // hold an existing cap without confirmed fresh evidence
    }

    int proposed = level_;
    // Enter when fresh feedback exists and both aggregate and media budgets
    // are extremely low. Keep a healthy/busy higher-rate relay unchanged.
    const int weak = s.media_bps <= 90000 ? 1 : s.media_bps <= 220000 ? 2 :
                     s.media_bps <= 350000 ? 3 : 0;
    if (weak && (s.transport_bps <= 650000 || level_ != 0)) {
      if (level_ == 0 || weak < level_) proposed = weak;
    }

    const bool clean = std::isfinite(s.loss) && s.loss >= 0.0 && s.loss <= 0.05 &&
                       s.rtt_ms > 0 && s.rtt_ms <= 250 &&
                       s.queue_ms >= 0 && s.queue_ms <= 50;
    if (level_ && proposed == level_ && clean) {
      // Step up once per sustained interval; stronger recovery thresholds
      // avoid keyframe-producing size oscillations at rung boundaries.
      if (level_ == 1 && s.media_bps >= 140000 && s.transport_bps >= 380000)
        proposed = 2;
      else if (level_ == 2 && s.media_bps >= 330000 && s.transport_bps >= 650000)
        proposed = 3;
      else if (level_ == 3 && s.media_bps >= 600000 && s.transport_bps >= 1000000)
        proposed = 4;
      else if (level_ == 4 && s.media_bps >= 1000000 && s.transport_bps >= 1500000)
        proposed = 0;
    }

    if (proposed == level_) {
      ClearCandidate();
      return false;
    }
    if (candidate_ != proposed) {
      candidate_ = proposed;
      since_ms_ = s.now_ms;
      return false;
    }
    const bool down = (level_ == 0) || (proposed != 0 && proposed < level_);
    if (s.now_ms - since_ms_ >= (down ? kDownHoldMs : kUpHoldMs)) {
      level_ = proposed;
      ClearCandidate();
    }
    return before != level_;
  }

  void Reset() {
    level_ = 0;
    last_ms_ = -1;
    ClearCandidate();
  }

 private:
  void ClearCandidate() { candidate_ = -1; since_ms_ = -1; }
  int level_ = 0, candidate_ = -1;
  int64_t last_ms_ = -1, since_ms_ = -1;
};
} // namespace netherdesk
