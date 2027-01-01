# NetherDesk standalone Auto-route media menu

This separate inspectable **unsigned developer utility** is for the exact
integrated Windows x64 application from 7dfebd4f2d5858b5855be2b49f6c8905a7438f5d.
It is a compiled .NET Framework 4.x asInvoker console launcher, not a script
wrapper. It neither invokes PowerShell nor changes execution policy, security
settings, credentials, profile files, services, drivers, proxy/VPN or routes.
Scan it with Defender; stop at any application-control restriction or alert.
Use only ordinary permissions.

When safe local/UU backup access is available, exit the existing NetherDesk
normally, not by forcibly terminating it. Double-click NetherDesk-Modes.exe
from Downloads or the exact integrated package folder. Or use
`NetherDesk-Modes.exe --portable-root "C:\path\to\NetherDesk-win-x64-integrated-dev"`.
Choose exactly one mode and confirm the safety prompt. Default is Baseline,
Auto route, diagnostics off.

1. Baseline: no experimental media flags; best comparison baseline, normally
   recommended when native P2P is healthy.
2. Office: optional TURN video/FEC/RTX/related probe ceiling, default 8000
   kbps, configurable 1000-20000. A ceiling is not a guaranteed minimum;
   it cannot increase physical relay capacity.
3. TightQueue: TURN-specific congestion-aware pre-encode admission, notably
   continuous high frame-rate scenes, not an unconditional frame drop.
4. WeakLink: TURN extreme-low-bitrate spatial guard with recovery hysteresis,
   may sacrifice detail to reduce overload. It does not force more bitrate.

This initial native menu supports only Auto: the application's existing
direct/P2P/TURN selection. It does not implement the previous private TURN
credential workflow or external overlay guide, and does not alter any
existing trusted connection configuration. On each launch exactly the eight
known project experiment variables are cleared from the child environment;
only the selected profile and opt-in numeric trace are added. No endpoint
trace and no mixed modes. Unrelated parent/global settings remain unchanged.

The launcher verifies the pinned EXE SHA and refuses elevation, another
CrossDesk process, or existing CrossDeskService registration. It shares the
original named mutex with other launchers, with the original native single
instance protection still intact. It never stops anything. A PID or a
process surviving 3 seconds is not a main-window readiness assertion.

Actual test: compare all four modes and trace on/off against pinned production
PowerShell profile functions in CI, then run a **benign** ordinary-user child
that confirms real environment/working directory, stale flag clearing,
unchanged parent/unrelated environment, selection bounds and cancellation,
mutex contention, process/service query and wrong-package refusal. No
real remote host tested. Real Defender, WAN performance, and physical device
startup remain unverified.
