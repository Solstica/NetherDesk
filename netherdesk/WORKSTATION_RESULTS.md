# Android workstation experiment — verified build 2026-12-30

- [Fixed source commit 7b4af07d9b04295a357173585357818a329eadab](https://github.com/Solstica/NetherDesk/tree/7b4af07d9b04295a357173585357818a329eadab) on `experiment/workstation-controls`; main and prior Android/Windows builds unchanged. Rebuild via `python netherdesk/bootstrap.py source --workstation-controls`.
- [CI run 52755320312](https://github.com/Solstica/NetherDesk/actions/runs/52755320312), job 163282247565, success. [Artifact 18243148386](https://github.com/Solstica/NetherDesk/actions/runs/52755320312/artifacts/18243148386), 14-day retention.
- ZIP 13,975,626 bytes SHA256 `552c7da61ad907c8c10962a2b6d0fbc012c623303268eabddc77e7d9c0db99d6`.
- `NetherDesk-android-arm64-workstation-test.apk` 31,157,488 bytes SHA256 `9eea204e7cb34d004e318b6ecfdb32e5d9bde773cb225023a6871a55f80421d5`.
- Package `cn.crossdesk.mobile.netherdeskworkstation` (NetherDesk Workstation Test), versionName 1.7.14-1 / versionCode 18, CI ephemeral debug signing. Separate installation and trusted pairing; do not uninstall any working APK or reuse identity keys.

## Evidence

- WorkstationPolicy JVM test: 96 action/capability gates, 3/6 column choices, new-config manual clipboard default, nine presence freshness/unknown/offline cases. Ran this same code on local JDK21 and CI JDK17.
- CI retained keyboard capture, LAN diagnostic, native Android video settings/network fields and latency/clock/frame/shutdown tests. Gradle assembled debug in 13m47s. aapt2 confirmed version and package. apksigner verified APK Signature Scheme v2. Upstream verifier passed ARM64, 16KB ZIP/ELF alignment, privacy policy and source metadata.
- Independent artifact download: ZIP and APK SHA matched; APK CRC passed; embedded revision, run, package matched; DEX included WorkstationPolicy, its Quick/Presence enums, previous RemoteShortcutCaptureService and the actual quickPage/disconnectFromMenu integration; reran native architecture/alignment verification locally.
- No Android/HarmonyOS hardware UI execution. Local machine lacks Android device/emulator; actual physical keyboard, file transfer/clipboard behavior and network changes require device validation. See [instructions and device checklist](WORKSTATION_CONTROLS.md).

## Scope boundary

Compact UI and truthful signal-presence labels do not improve network latency by themselves. Automatic recovery, CPU/GPU temperatures and separate host permissions for manual vs automatic clipboard are deferred. Host trust, Windows lock, and existing clipboard authorization remain unchanged.
