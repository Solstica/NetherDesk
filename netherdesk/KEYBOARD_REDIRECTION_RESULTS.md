# Scoped keyboard redirection — verified build 2026-12-30

- [Fixed source 3ccfba088eb071113101bedf383d131c5838ec28](https://github.com/Solstica/NetherDesk/tree/3ccfba088eb071113101bedf383d131c5838ec28), independently developed on `experiment/keyboard-redirection`, inherits workstation code 7b4af07. Main and prior workstation/keyboard APKs remain unchanged.
- [CI run 52763114038](https://github.com/Solstica/NetherDesk/actions/runs/52763114038), job 163308637115, success, Java/resource preflight 49 s and full Gradle assembleDebug 11m13s. [Artifact 18246908359](https://github.com/Solstica/NetherDesk/actions/runs/52763114038/artifacts/18246908359), 14-day retention.
- ZIP 13,978,899 bytes, SHA256 `7286c0e4e53836405f31fa651eb65408ea87849adaa24353e1567377a93125c1`.
- `NetherDesk-android-arm64-keyboard-redirect-test.apk`, 31,157,700 bytes, SHA256 `6f5eb3c9933c95c3c1e3ef63910314f6de601fdeacc5b72a5a11c9a78b4ad495`.
- Package `cn.crossdesk.mobile.netherdeskredirect`, label NetherDesk Keyboard Redirect Test, versionName 1.7.14-1/versionCode 18. Ephemeral CI debug signature. Separate install/pairing identity; no host changes, no production release. Keep older APKs and data.

## Tests and actual verification

- Pure JVM same production policy and ownership classes passed locally and on CI: 13 context predicates, 5 old-system filter gates, 720 standard modifier/key-family cases, reserved/IME refusal, Meta hold, synthetic modifier overlap, multiple input devices, repeats and matching up, lost up, bounded active claims, exception and disarm cleanup.
- Prior LAN, Android keyboard Alt+Tab helper, workstation policy (96 gates and 9 presence cases), native video settings/network fields and latency/clock/latest-frame/shutdown tests passed.
- SDK 36.1 real Java/resource compilation and full APK build succeeded. aapt2 verified package/version; apksigner APK Signature Scheme v2 verified; ARM64 and 16KB ZIP/ELF alignment, license/privacy/source metadata passed.
- Independently downloaded CI artifact and verified GitHub ZIP SHA, APK SHA, CRC, embedded fixed source/run/package, DEX RemoteShortcutPolicy, RemoteShortcutLease, RemoteShortcutCaptureService, RemotePhysicalKeyboard, capture context, screen-off and redirection integration; reran ABI/alignment verifier.
- No HUAWEI MatePad, Android or HarmonyOS hardware in this environment. The 720 cases are policy inputs, not 720 OEM-delivered shortcuts or real-device measurements. Neither Android's official native capture nor Accessibility can promise receipt of all reserved keys. The indicator explicitly means a request, not guaranteed OS capture. Use touch exit or Ctrl+Alt+Esc to clear the app's requested state; Android modern native capture can also be escaped by holding Escape. The exact local OS callback for that native escape remains device-dependent.

## Ctrl+Alt boundary and next possible improvement

The entire Ctrl+Alt family is **not intercepted by the experimental older-system Accessibility filter**. This does **not** mean it is universally blocked from the remote computer: if Android delivers a regular chord (e.g. Ctrl+Alt+L/F-key for an IDE) to the original Activity, the normal CrossDesk physical keyboard path still handles it. If the OEM consumes it before the Activity, this experiment cannot claim it. Explicit local escape Ctrl+Alt+Esc, existing mouse-capture Ctrl+Alt+Enter (where original toggle succeeds), and Ctrl+Alt+Del/SAS are intentionally never remapped by the experiment. Ctrl+Space is left to local IME; right-Alt layout characters stay on normal input dispatch.

A possible separate extension is verified per-device left/right modifier ownership plus Android META side flags: a true physically held left Ctrl + left Alt could be routed only for standard non-security key families, excluding Escape/Delete/Enter, platform-reserved accessibility shortcuts, and preserving physical right Alt/AltGr (some keyboards report RightAlt as synthetic Ctrl+Alt). If OEM omits key-side information or the chord conflicts with another device, leave it untouched. That requires targeted layout/device tests; this build deliberately does not implement that inference.

[Installation, manual scope/exit and fallback instructions](KEYBOARD_REDIRECTION.md). No additional build was triggered for this results note.
