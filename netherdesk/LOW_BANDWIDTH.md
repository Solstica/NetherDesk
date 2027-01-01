# NetherDesk extremely weak relay office experiment

> Integrated package: prefer Start-NetherDesk.ps1 or Start-NetherDesk-Menu.cmd. Numeric traces now require explicit -Trace; private endpoint logging is disabled by this package's launchers. This prior experiment description otherwise remains applicable.

This independent Windows development branch preserves all service hardening,
pairing, input, SRTP, codec choices, drivers, and WAN Office features. No Android
upgrade is needed. Ordinary builds remain unchanged unless the user explicitly
selects the **WeakLink** launch mode. This is an experimental fallback for a
very degraded relay, not a claim to match UU Remote or to repair its provider's
network. No public relay, external service or endpoint scan was used.

## Evidence from the user's diagnostic aggregates

The 12 successive ~5 s windows were all TURN, not the earlier P2P sample.
GCC's estimate was 300000–304416 bit/s. The logged 300 kb/s value is a minimum
of the existing congestion controller, not a throughput measurement. Per-stream
video media allocations were 101227–184304 bit/s; loss estimates 0–51.37%.
There were 121 delta and 61 key frames (a third key frames), admission 5 fps,
encode-queue p95 zero, and transmitted picture target approximately 1820×1138.
The selected preference is likely maintain-resolution: its existing
FrameRateForBudget floor is 5 fps and its GetResolution returns the quality
pixel ceiling even at low bitrate. Balanced has a different cadence floor.
This does not contradict the preceding P2P test; the settings and route of
these separate sessions cannot be assumed identical.

The source's temporary startup keyframe limiter only covers first startup and
early recovery. Routine refresh requests later follow the chosen resolution
policy. Existing recovery, loss feedback, congestion and probe controls
are retained. Large frequent reference refreshes at extremely low allocation
may increase serialization and repair pressure. The logs alone cannot prove
whether every keyframe was prompted by loss, codec recovery or another cause.

## Change and safety boundaries

- Require explicit opt-in, confirmed relay route, active screen stream, fresh
  actual media feedback, and sustained extremely weak aggregate (<=650 kb/s)
  and per-stream media allocation (<=350 kb/s). The existing allocation is after
  accounting for audio, data, FEC and RTX. Neither the rate floor nor the actual
  target bitrate is increased.
- Apply a temporary pixel cap when admitting an **unencoded** screen frame,
  regardless of the current spatial preference. Preserve the source aspect
  ratio, original requested resolution and quality ceiling. Rungs are 480×270
  pixels-equivalent below 90 kb/s media, 640×400 below 220 kb/s, and 960×600
  below 350 kb/s. The active codec's proven compatibility floor may override
  the requested cap. No OS display resolution, DPI or remote input mapping is
  modified. Extremely low bitrate means text can be less clear.
- Lower rungs require 1.5 s of continuous fresh observations. Increase only one
  rung at a time following 8 s of recent feedback with loss <=5%, RTT <=250 ms,
  queue <=50 ms and stronger independently estimated transport/media budgets.
  No promotion on idle, stale or missing feedback. Resume existing policy at
  a healthy confirmed budget (>=1.5 Mb/s aggregate and >=1 Mb/s media). Leaving
  the relay path immediately resets this scoped policy.
- The normal rate controller uses the temporarily fitted picture dimensions.
  It may admit more small updates if its existing budget allows; the emergency
  mode only adds FPS upper bounds (15/24/30), never a forced minimum or a bitrate
  increase. Retain the bounded raw queue, GCC, probes, FEC, RTX, authenticated
  key requests, and existing synchronization/failure handling. Keep in-flight
  reference frames intact. Suppress optional idle-detail repeats while the
  emergency cap is active. Existing codecs reconfigure and emit fresh
  synchronization points; no arbitrary post-encode reference-frame dropping.
- Extend the existing opt-in aggregate trace with temporary/fitted dimensions,
  keyframe bytes, media feedback samples/loss/age, ALR, overuse and congestion.
  These are timing/aggregate metrics only; no text input, key codes, raw
  clipboard, address or credentials.

### Test scope

The actual guard implementation is unit-tested with isolated synthetic clocks,
fresh/stale/missing feedback, high/low loss, route changes, source/media type
and option gates, recovery hysteresis, output dimensions, upper frame-rate
bounds, portrait and existing quality caps. A scenario holds the user's 12
sanitized five-second numerical aggregates constant at synthetic 100 ms
samples. It enters once after 1.5 s, retains the emergency cap throughout
the remaining 58.5 s, and fits 2560×1600 to 640×400 instead of 1820×1138.
That is about 8.09× fewer pixels (87.6% less area), **not** measured encoded
bytes, loss, delivered FPS, latency or subjective quality. A real device may
choose a larger encoder-supported floor. Windows CI builds all regular
components with the security fixture unchanged, but does not run an actual
AMD/Android remote session.

### Use (only while the computer is locally accessible)

Keep work in UU until convenient. Do not interrupt the only working remote
session and do not install a service to conduct this test. The full Windows
portable ZIP remains an unsigned development build; independent Microsoft
Defender status is **NOT_TESTED**. Update and scan the ZIP, extract into a
separate directory and scan all files; stop on any alert, never restore or
exclude flagged binaries. Keep the security-hardening build separate and
back up trusted data. Do not mix binaries or copy unknown files.

With no CrossDesk/NetherDesk instance running, from the extracted directory:

    powershell -NoProfile -File .\Start-WanOffice.ps1 -Mode WeakLink

This starts the ordinary GUI, enabling only the isolated weak-relay guard
and existing aggregate trace. Default ordinary launch remains unaffected.
A baseline launch uses `-Mode Baseline`. If script policy blocks the launcher,
do not change execution policy. No restart is required while using UU.
The path can be P2P or relay; P2P behavior remains the original policy.

If useful later, read only the aggregate diagnostic lines:

    Select-String -LiteralPath .\logs\minirtc.log -Pattern 'NetherDesk office trace:','NetherDesk weak-link transition:' | Select-Object -Last 16 | ForEach-Object Line

Only share those lines, not other logs, private addresses or input. Compare
same active text/scrolling and measured route at local convenience. No claim
of sufficient speed or readability is made before real validation.
