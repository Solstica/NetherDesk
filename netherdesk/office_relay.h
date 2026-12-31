// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace netherdesk {
// Strict decimal kbps. Zero/unset/invalid means upstream behavior, never an
// accidental zero-rate stream. The user must select a ceiling explicitly.
inline int ParseOfficeCeilingBps(const char* value) {
  if (!value || !*value) return 0;
  int kbps = 0;
  for (const char* c = value; *c; ++c) {
    if (*c < '0' || *c > '9' || kbps > 20000 / 10) return 0;
    kbps = kbps * 10 + (*c - '0');
    if (kbps > 20000) return 0;
  }
  return kbps >= 1000 ? kbps * 1000 : 0;
}
inline int OfficeCeilingBps() {
  static const int bps = ParseOfficeCeilingBps(std::getenv("NETHERDESK_OFFICE_RELAY_KBPS"));
  return bps;
}
inline bool Enabled(const char* name) {
  const char* s = std::getenv(name);
  return s && std::strcmp(s, "1") == 0;
}
inline bool OfficeQueueEnabled() {
  static const bool enabled = Enabled("NETHERDESK_OFFICE_RELAY_QUEUE");
  return enabled;
}
inline bool OfficeTraceEnabled() {
  static const bool enabled = Enabled("NETHERDESK_OFFICE_TRACE");
  return enabled;
}
inline bool OfficeEndpointEnabled() {
  static const bool enabled = Enabled("NETHERDESK_OFFICE_ENDPOINT");
  return enabled;
}
// Use only an already selected TURN path; a local candidate may be direct
// while the peer's candidate is a relay. Unknown/P2P inherit upstream.
inline int EffectiveVideoLimit(int existing_bps, int ceiling_bps,
                               int relay_state, bool screen_content) {
  if (!screen_content || relay_state != 1 || ceiling_bps <= 0) return existing_bps;
  return existing_bps > 0 ? std::min(existing_bps, ceiling_bps) : ceiling_bps;
}
// Pre-encode admission only. Never discard encoded frames, change the older
// packet limit, or enter a prediction chain while recovery is pending.
inline int64_t OfficeQueueBudget(bool enabled, int relay_state,
                                int admission_fps, int64_t capture_gap_ms,
                                bool congested, bool recovering,
                                int64_t upstream_ms) {
  if (!enabled || relay_state != 1 || !congested || recovering ||
      admission_fps < 20 || capture_gap_ms <= 0 || capture_gap_ms > 50)
    return upstream_ms;
  // Approx. two capture intervals at 30 Hz, three at high refresh, with
  // a floor to avoid starving the encoder when feedback is noisy.
  return std::min<int64_t>(upstream_ms,
      std::clamp<int64_t>(2000 / admission_fps, 40, 60));
}
}  // namespace netherdesk
