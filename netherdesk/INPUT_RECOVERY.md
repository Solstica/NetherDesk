# Input recovery after an explicitly refused privileged mouse-down

Developer test build based on pinned `9774474b985e13327a02db67b90fa703e4dd64c7`.
This does not grant control of elevated Windows apps, lock screen, UAC or
secure desktop and does not add or install any privileged service. Preserve
all existing service authorization, protected installation and input
release/queue safeguards. All transport and WeakLink policies are retained.

## Defect

The hardened `QueryDesktopInput` explicitly returns `service_input_denied`
before any IPC when the process or installation path does not meet policy.
The old GUI mouse service bookkeeping recorded a pending service button
before calling IPC, then recognized only earlier pre-injection failure codes.
A newly rejected service down could therefore leave a false pending button.
When a subsequent up was rejected, the real input dispatcher entered its
existing button-release safety repair. It requested another service release,
which could be rejected forever even after focus returned to an ordinary
window, blocking further input for that session. This mechanism is consistent
with but does not establish the sole cause of any particular real device report.

The change is limited to the **new attempt**: restore the previous service
button mask on this proven pre-injection denial (as already done for pipe
unavailability, pre-connect failure, unknown command and invalid mouse flag).
Previously held or uncertain buttons remain tracked. No timeout, ambiguous
reply, denied release, prior local button, or arbitrary service error is
treated as evidence of release. No change to queue cleanup, reconnect,
authorization, Windows service security policy, messaging, capture or
injection methods.

Microsoft: [SendInput restrictions and ambiguous UIPI error](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-sendinput).
An elevated window can correctly reject ordinary-user input; the fix permits
subsequent ordinary-window input only when the existing safety accounting
can complete its required cleanup. It does not bypass UIPI.

## Validation and use

Actual production RemoteInputDispatcher and RemoteMouseButtons plus new
pure mask policy are compiled against locked wire types. Fixture callbacks
provide benign synthetic service responses and releases, with no native
mouse/keyboard injection, privilege changes or IPC. The pre-fix
counterfactual reproduces the persistent blocked latch. Tests cover every
previous five-button mask and attempted button, five kinds of initial
denied click, rejection of input while target remains higher integrity,
successful ordinary-window input after cleanup, ambiguous/real service
state, real local press, ordered input, disconnect/reconnect and overflow
clearing stale queue. Existing production sender/feedback and security
fixtures also run in CI. This is not proof of a real Windows desktop /
MatePad session, independently clean AV scan, or all input behavior.

Use the full new portable package only when direct local access or a safe
working backup exists. Never shut down the only working remote session
to update it. Verify the hash, scan ZIP and extracted files with Defender,
and stop on any alert: do not disable, exclude or restore detections.
Retain the old program and the complete local `data` backup; extract in
a new directory, copy local data only if needed, and do not run duplicate
hosts. Do not install a service/driver or elevate the portable executable.
Ordinary GUI launch keeps all transport experiments disabled. To keep the
previous chosen WeakLink/padding trace profile, use the existing script:

```powershell
powershell -NoProfile -File .\Start-WanOffice.ps1 -Mode WeakLink -Trace
```

Use existing Android package unchanged. The separately reviewed elevation
notice is not included in this Windows-only build. Do not run this new
build merely to collect more logs.

Optionally, from the extracted directory, if Python is already installed:

```powershell
python .\summarize_input_log.py --log .\logs\crossdesk.log
```

It reads only the last 4 MiB of the chosen local file and emits a fixed JSON
summary of logged route, failure, repair, overflow and queue timing records.
It never exports raw lines, input keys, coordinates, content, credentials,
titles, IP addresses, timestamps, process/session IDs or paths.
Absent/unreadable files and no matching records are distinct statuses.
The app logs are rate-limited: these counts are logged records, not
actual input event totals. The script does not collect new events, change
anything, probe apps, scan other files, or upload data. Do not share
the complete log or `data` directory.

## Rebuild

```sh
python netherdesk/bootstrap.py source --keyboard-redirection --wan-office --service-hardening --low-bandwidth-office --padding-trace --input-recovery
c++ -std=c++20 -O2 -pthread -Isource/libs/wire/include -Isource/apps/desktop/src/gui/features/input -Isource/apps/desktop/src/platform/windows/service netherdesk/tests/input_recovery_test.cpp source/apps/desktop/src/gui/features/input/remote_input_dispatcher.cpp -o input-recovery-test
./input-recovery-test
PYTHONPATH=netherdesk python netherdesk/tests/summarize_input_log_test.py
```
