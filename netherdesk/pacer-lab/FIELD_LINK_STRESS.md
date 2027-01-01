# Native sparse desktop and intermittent-link stress (source only)

This experimental branch extends the real MiniRTC pacer/feedback laboratory at
`9774474b985e13327a02db67b90fa703e4dd64c7`. No production transport, rate,
authentication, queue, recovery, FEC/RTX, deadline, security, or packaging
change is proposed. The Windows/MatePad application and existing opt-in
diagnostic build remain unchanged. This is not a new release.

## Mechanism: ordinary padding is a state, not periodic ALR probing

- `src/qos/congestion_control.cpp`: `GetPacingRates` sets ordinary
  padding to the pushback target **only** when the loss estimator is
  `kIncreaseUsingPadding`; otherwise to zero. Ordinary padding fills a minimum
  aggregate pacing rate, not an unconditional new stream. `PostUpdates` in
  `src/transport/ice_transport_controller.cpp` additionally subtracts the
  existing audio reserve. A zero instantaneous plan does not establish that
  no padding was sent during the preceding measurement interval.
- `src/qos/loss_based_bwe_v2.cc`: state transitions require observation-based
  permitted increase, bound by ACK, delay and the estimated loss ceiling.
  `CanKeepIncreasingState` maintains a 2 s padding episode (config default)
  or a new higher estimate; an unsafe/stalled increase can return to HOLD.
  HOLD depends on observation timestamps and its backoff increases after
  repeated poor observations. Do not force this state or discard past loss.
- `src/qos/congestion_control.cpp` already enables periodic ALR probing.
  `src/qos/probe_controller.cc` schedules an ALR opportunity every 5 s.
  `InitiateProbing` still checks readiness, video/pause/hold, recent settled
  loss (at least 20 packets, at least 10% loss, fresh feedback), loss/decreasing
  or padding-recovery limitation, RTT/delay limitation, allocation limits,
  failed-probe ceilings/cooldowns. Settled feedback and receipt coverage
  also gate adoption/continuation. Default relay backoff starts at 15 s
  and can reach 60 s after failure; recovery uses bounded single steps.
  Skipped ALR opportunities do not mean periodic probing was disabled.
- `UpdatePacketLoss` and `src/qos/packet_loss_tracker.cc`: congestion loss
  observation settles unique transport feedback across media/other traffic
  after a clamped RTT-based 150–500 ms grace. The latest one-second settled
  sample gates probe policy. `send_side_bandwidth_estimation.cc` accumulates
  until at least 20 packets to emit a new Q8 fraction; a printed BWE loss
  fraction can therefore remain unchanged at light demand.
  `LossBasedBweV2` also consumes actual feedback vectors, separately from
  that displayed fraction. A printed loss sample is not the current encoder
  bitrate, physical line rate, or the complete loss-model state.
- Media feedback is narrower: `src/fec/fec_adaptation_controller.cpp`,
  `FecFeedbackTracker::Snapshot`, counts only committed original-media
  feedback in the last 1 s or a bounded 2 s extension, with a different
  grace. A 0% snapshot of one/two packets or no sample is not sustained
  path-health evidence. No-sample (`-1`) is distinct from a measured zero.
  Cumulative generated/submitted/ACK bytes also have different RTP/SRTP
  accounting and in-flight/delayed feedback horizons; their difference
  is not a measured packet-loss ratio.

The relevant field observation motivated this stress test: alternating
loss-free and high-loss intervals, sparse media sample sizes, little ordinary
padding scheduled, no evidence that the native packetization callback
consistently failed. A simultaneous second remote stream is a confounder:
both residual bandwidth and chosen route can differ. The field data does not
establish a fixed physical bottleneck or an estimator defect. No raw real
trace, device identity, IP, packet data, or field timestamp is included here.

## Synthetic experiment (not a fitted user network)

Reuse the production `PacedSender`, `PacingController`, packet queue,
prober, H.265 RTP packetizer, RFC8888 feedback object and native adapter,
GCC and modeled WeakLink guard. Test frame contents are nondecodable
synthetic NALs. Every 10 s, 2 s use 60% of the estimated video demand and
8 s 2.5% (floor 100 bytes/frame), with 5 fps and one starting keyframe.
All times refer to the virtual clock. The independent conditions below
were set to exercise hypotheses, not fit loss rate or reverse-engineer
another remote application. Relay nominal synthetic RTT 75 ms plus
jitter; direct 14 ms. The feedback cadence is 100 ms, real sender task queue
simulated deterministically; 250 ms FIFO expiry.

| Mode | Independent synthetic conditions |
|---|---|
| field_clean_sparse | 45s 40% random loss then 105s clean, 5 Mbps FIFO |
| field_intermittent_sparse | 45s 40% loss then repeating 15s clean / 20s 32% loss, 210s total, 5 Mbps FIFO |
| field_residual_capacity | No injected random loss; FIFO service rate 180 kbps initially; after 45s 15s at 5 Mbps / 20s at 180 kbps until 150s, then 5 Mbps to 210s |
| field_persistent_sparse | 150s 51% random loss, 5 Mbps FIFO |
| field_low_capacity_sparse | 150s 250 kbps FIFO, no injected random loss |
| field_p2p_sparse | 150s 8 Mbps FIFO and healthy direct feedback |

The residual-capacity model represents only available service to a single
FIFO, not a real competing stream, actual UU behavior, route switching,
ICE/UDP/TURN, RTCP wire transport, SRTP, packet retransmission/repair,
Windows capture/codec timing or Android presentation. All feedback is
synthetic arrival-derived, not an injected target rate. Keep this limitation
when interpreting the results below. The allocation and feedback wrapper
does not emulate every higher-layer IceTransportController behavior.

## Results (five seeds, median)

The evaluation starts at 45 s for every scenario, giving 105 or 165 s
depending on duration. Time to 1M is measured after 45 s and is the first
crossing, not sustained throughput. Target is GCC estimate, not actual
throughput or displayed picture quality.

| Mode | Crossed 1 Mbps | Median first crossing | Median final estimate | Median time at estimate <=300 kbps after 45s |
|---|---:|---:|---:|---:|
| Clean after loss | 5/5 | 9.0 s | 4.603 Mbps | 2.7 s |
| Intermittent random loss | 5/5 | 9.0 s | 0.300 Mbps | 65.2 s |
| Intermittent residual capacity | 5/5 | 133.7 s | 4.185 Mbps | 98.4 s |
| Persistent loss | 0/5 | not reached | 0.300 Mbps | 105 s |
| Low FIFO capacity | 0/5 | not reached | 0.300 Mbps | 105 s |
| Healthy direct | 5/5 | already above | 7.600 Mbps | 0 s |

Intermittent loss can produce a temporary recovery and subsequent collapse
without any dysfunctional native padding generator. The residual-capacity
scenario spends a median 98.4 seconds at the floor in the 165 s observation
window. Its ordinary padding submission and positive-plan snapshots are zero
in every post-45s run of that scenario but actual periodic probes still allow eventual recovery
after sustained capacity returns; forcing ordinary padding is not justified.
In contrast the pure-loss recovered scenario returns to useful estimate
quickly, despite sparse source demand. The persistent/low-capacity negative
controls do not ramp above 1 Mbps, and the healthy direct control does not
activate the modeled weak guard. No algorithm bypass was tested or warranted
on the observed mixed path. Real capture, receive, display and route
performance are unverified.

A DEBUG observation is a one-second state snapshot, not elapsed time of
an uninterrupted state: the CSV reports counts of one-second samples.
It also distinguishes the native transport-level settled sample count
from FEC media feedback. These are not inferred from the field trace.

## Reproduce

```sh
python netherdesk/bootstrap.py source --keyboard-redirection --wan-office --service-hardening --low-bandwidth-office --padding-trace
python netherdesk/pacer-lab/build_loop.py source/deps/submodules/minirtc --trace --field-debug
python netherdesk/pacer-lab/run_loop.py
python netherdesk/pacer-lab/run_field_matrix.py
```

The `--field-debug` macro enables existing native controller DEBUG
output only in three C++ fixture translation units using the pre-existing
test logger shim. It never reaches a desktop build. Each field seed
runs with telemetry on/off; the per-second state/summary and DEBUG output
must match exactly and the actual adapter must match every synthetic
reported sequence. Reference CSV:
[`FIELD_SYNTHETIC_SUMMARY.csv`](FIELD_SYNTHETIC_SUMMARY.csv).
The experimental configuration and tests are source-only.

Local Linux C++ rebuild and regressions passed: 30 paired field cases (60 runs)
plus all 40 existing paired cases (80 runs); the three pre-existing reference
CSVs are byte-for-byte unchanged. No Windows artifact is generated.
