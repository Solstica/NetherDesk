# Reproducing relay recovery with actual MiniRTC source (not a live session)

The fixed baseline is NetherDesk 86e1c2c06efb7ed30dec38178b3530148760e4f1, CrossDesk dce3da1202d1b7a7cd68019a5dc8374b789489c8 and MiniRTC 6b7ea04c2f2de679970b514b7fea739253d271d6. No production code changes in this branch. No servers, device access, credentials or raw logs are included.

## Experimental method

`gcc-lab/gcc_feedback_lab.cpp` drives the actual native MiniRTC `CongestionControl`, `LossBasedBweV2`, `DelayBasedBwe`, `SendSideBandwidthEstimation`, `ProbeController`, `ProbeBitrateEstimator`, `BitrateProber`, `PacketLossTracker`, `FecFeedbackTracker`, `FecAdaptationController`, `AllocateFecBudget`, and NetherDesk `LowBandwidthOfficeGuard`. The compiler links the real locked source translation units. Only logging is replaced by a test sink.

The synthetic driver fabricates timestamped `PacketResult`/feedback reports based on a single FIFO serialization clock, seeded Bernoulli losses, rounded hypothetical impairment epochs, bounded jitter, feedback every 100 ms and adaptive media demand. Actual controller probe configurations are scheduled and completed by real BitrateProber. Ordinary padding follows the requested `PacerConfig.pad_rate()` in the driver, modeled as an amount of synthetic padding between regular media packets: zero, half, or all of the requested excess over synthetic media demand. This is a sensitivity on **padding generation availability**, not additional loss and not a suggestion to force a higher bitrate. The driver approximates pacing, not all PacingController behavior, wire headers, packetization, repair, audio reserve, os scheduling, encoder/decoder, real TURN, or the authenticated session. It evaluates estimated target/rate protection decisions, not end-to-end FPS, picture quality, throughput, or click-to-visible latency. No actual device trace packet timestamps were available. The 5 Mbps recovery path is an explicit hypothesis, not an estimate of any real ISP or service.

The six scenarios are:
* Clean P2P with synthetic 14 ms RTT and 8 Mbps path.
* Trace-inspired relay, a rounded 45 s sequence of heavy fluctuating loss (up to approximately 51%) and jitter, then 60 s loss-free, nominal 5 Mbps link, media demand 60% of current estimate.
* Persistent 51% relay loss.
* 40% loss until 30 s and 70 s loss-free, busy and low-demand relay (98% and 40% demand respectively).
* Relay with a real **simulated** 250 kbps link (below the current 300 kbps estimator floor).

The default conservative relay profile and upstream alternative both come from the actual `RelayQosConfig` (direct routes use the same defaults). Five common seeds `20261231, 20270101, 20270102, 20270103, 20270104`, six scenarios, two profiles, three padding fractions = 180 runs. WeakLink guard enabled as a monitor of the resulting budget and feedback; the synthetic budget does not claim to reproduce a user's real codec size, frame scheduling or real FEC/RTX traffic. The guard has no causal effect on this synthetic demand generator.

## Results (default production profile)

| Synthetic scenario | Available ordinary requested padding | Reached 1 Mbps after recovery | Median first 650k / 1M target | Median last target | Median cap duration after recovery |
|---|---:|---:|---:|---:|---:|
| Trace-like relay | 0% | 0/5 | not reached | 0.300 Mbps | 60.0 s (full remaining run) |
| Trace-like relay | 50% | 0/5 | not reached | 0.300 Mbps | 60.0 s |
| Trace-like relay | 100% | 5/5 | 7 / 10 s | 4.678 Mbps | 25.5 s |
| Low-demand recovery | 0% | 0/5 | not reached | 0.300 Mbps | 70.0 s |
| Low-demand recovery | 50% | 0/5 | not reached | 0.300 Mbps | 70.0 s |
| Low-demand recovery | 100% | 5/5 | 7 / 9 s | 4.610 Mbps | 24.75 s |
| Busy recovery | 0/50/100% | 5/5 each | 6 / 8 s | 5.06–5.07 Mbps | 24.0–24.25 s |

The same direct-route results were identical across profiles and all padding fractions within each common seed, no weak-relay cap. Persistent 51% loss stayed near the 300k floor, simulated 250k capacity did not recover above 350k at the end. This is not a guaranteed safe actual send rate: the floor is an estimate constraint, even below-floor path capacity is possible. The full ordinary-padding driver is still a hypothetical availability condition on the real code.

The initial probe-only driver, without ordinary padding, remained near 300k even on a clean hypothetical recovery. Actual core debug fields showed the stale loss-limited state, low ACK rate, expired failed-probe hold and no settled loss; `RecoverProbing` could not pass `InitiateProbing`. A deliberately narrow experimental bypass after sustained clean feedback produced valid small probes but no useful target increase. After correcting the driver to reflect the production padding request, the original controller itself recovered. A proposed measured-probe candidate-bound variant did not beat the original on this model. **Neither change is shipped here**; no real evidence justifies weakening the existing loss policy.

## Implications for the next experiment

The public TURN route could truly be slow, or native feedback/control/queue and repair stalls could interact with that path; aggregate BWE/loss cannot localize bottlenecks. In the locked source, `congestion_control.cpp` sets the estimator minimum to 300000 bps and produces ordinary pad_rate only in the increasing-with-padding state. `PacingController::PaddingToAdd` withholds padding while congested or ordinary data remains queued. `PacedSender::GeneratePadding` also gates generation on video/padding readiness, pause/IDR probe hold, local video existence; `IceTransportController::PostUpdates` subtracts audio reserve. Frequent recovery keyframes may contend for pacing bandwidth or extend startup guards, but sparse queue samples do not establish that this happened. A 5-second aggregate snapshot cannot reveal these transitions.

Prefer an aggregate, privacy-preserving diagnostic separating requested pad bps, actual pad bytes submitted and acknowledged, queue/congestion suppression, probe abort/reject/adoption, FIR/NACK/RTX/FEC bytes, keyframe bytes and timing, and report age. Do not bypass backlog/congestion/crypto, force more probes, or set a high bitrate floor. Avoid storing key contents, credentials, full SDP or raw endpoint addresses. Verify with actual local socket-replay under the same impaired path before a physical device or public/private TURN A/B.

## Reproduce

```sh
python netherdesk/bootstrap.py source --keyboard-redirection --wan-office --service-hardening --low-bandwidth-office
python netherdesk/gcc-lab/build_lab.py source/deps/submodules/minirtc
python netherdesk/gcc-lab/run_lab.py
```

Linux GCC C++17, no external media or network required after the pinned source is materialized. The [reference CSV](gcc-lab/REFERENCE_SYNTHETIC_SUMMARY.csv) contains only synthetic estimates and counts. Regenerated per-second curves stay in the local output directory; reference data may vary with compiler/standard-library random distributions, but the test asserts the qualitative reproduction under the tested toolchain. `--quick` uses one seed. A CI smoke test builds the production source units and runs the same entry point. No Windows or Android release is created.
