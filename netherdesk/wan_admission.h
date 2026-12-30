// SPDX-License-Identifier: GPL-3.0-only OR LGPL-3.0-only
// NetherDesk experiment for MiniRTC. One decision before encoding; no packet dropping.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string_view>
namespace netherdesk {
inline bool WanQueueEnabled() {
  static const bool enabled=[] {
    const char* value = std::getenv("NETHERDESK_WAN_QUEUE");
    return value && std::string_view(value)=="interactive";
  }();
  return enabled;
}
struct WanCapture {
  int relay;           // -1 unknown, 0 direct, 1 relay (transport classification)
  int direct_host;     // -1 unknown, 0 not classified direct LAN, 1 direct LAN
  int fps;             // current admitted cadence, not nominal capture rate
  int64_t gap_ms;      // interval from preceding capture on this stream
  bool pressure;       // existing pacer/cwnd feedback, not an RTT threshold
  bool protect;        // keyframe, startup, recovery, no real-time desktop CC
};
inline int64_t ExpectedQueueBudget(bool enabled, const WanCapture& a, int64_t baseline) {
  if (!enabled || baseline<=0 || (a.relay!=0 && a.relay!=1) || a.direct_host!=0 ||
      !a.pressure || a.protect || a.fps<=30 || a.fps>240 || a.gap_ms<=0 ||
      a.gap_ms>(2000+a.fps-1)/a.fps) return baseline;
  // Give rapid updates a budget of three admitted frame intervals, floored at 40 ms.
  // Do not make a slow path transmit faster; skip a prospective raw capture instead.
  return std::min<int64_t>(baseline, std::max(40,(3000+a.fps-1)/a.fps));
}
}
