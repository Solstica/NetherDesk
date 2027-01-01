# Android elevated-window input notice (source-only, no APK)
This isolated experiment keeps the existing keyboard-redirection Android
baseline and does not change physical/virtual keyboard or pointer routing,
permissions, service installation, Windows authorization, protocol or keys.

The locked Windows desktop already computes the existing
`service_status.elevated_input_blocked` boolean in
`windows_service_runtime.cpp` when no service is available, the unlocked
ordinary desktop is verified and the foreground window's integrity exceeds
the host's. The normal portable incoming controller sets `is_server_mode_`
in `peer_event_handler.cpp`; periodic status reporting therefore runs even
when service IPC is unavailable. The status is sent to connected controllers
on the existing control stream; the Android native controller already parses
and relays it to the per-session Java listener. The old Android UI ignored
this property, although desktop controlling UI already used it.

The patch stores one transient main-thread notice state per `NativeSession`.
A connected controller receives an explicit Boolean true only with service
unavailable and `user-desktop` stage, then a non-modal, one-time notice
is allowed only in the eligible, foreground, focused Windows session UI,
with existing network consent and control mode. View-only, background, old
peers, malformed/absent fields and closed sessions do not display it.
The status expires after 3 seconds without fresh information; on exit/reset
or a later real episode a new notice is possible. No local app name, text,
keys, title, identity, address or telemetry are added. No dialog
intercepts input and no service, UAC or permission changes are suggested.

This notice explains a Windows security restriction; it does not bypass
or resolve higher-integrity input restriction. The separate Windows input
bookkeeping fix is independent and is not included here. Real MatePad
UI and APK compilation are not tested in this source-only experiment.

Reproduce with locked upstream source:
```sh
python netherdesk/bootstrap.py source --keyboard-redirection
git -C source apply --check ../netherdesk/android-elevated-input-notice.patch
git -C source apply --index ../netherdesk/android-elevated-input-notice.patch
javac -encoding UTF-8 -d notice-java source/apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteElevatedInputNotice.java netherdesk/tests/ElevatedInputNoticeTest.java
java -cp notice-java cn.crossdesk.mobile.ElevatedInputNoticeTest
```
