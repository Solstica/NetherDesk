# Android Alt+Tab experiment — build record

- Source: [5813a53ad9c82d7423e1c2e19058f677a1bd73f5](https://github.com/Solstica/NetherDesk/tree/5813a53ad9c82d7423e1c2e19058f677a1bd73f5); CrossDesk and MiniRTC remain pinned by `upstream.json`; build materialized via `bootstrap.py source --keyboard-shortcuts`.
- GitHub Actions: [52752197528](https://github.com/Solstica/NetherDesk/actions/runs/52752197528), Android job 163271693090, success on 2026-12-30. First attempt 52750349869 failed at Java compile because of a local variable name collision; the only follow-up source change renamed that variable.
- Artifact: [18242915308](https://github.com/Solstica/NetherDesk/actions/runs/52752197528/artifacts/18242915308) (CI retention 14 days); ZIP 13,973,814 bytes, SHA256 `c4e9b368a96615abb484d7d8b957714571ce6422acb103b8d8d59bcc79ec62ee`.
- `NetherDesk-android-arm64-keyboard-test.apk`, 31,157,456 bytes, SHA256 `8072ce56c208c47f71494f389b459f631efc8993e9d43fdc463f4d9185b012a3`.
- Separate package `cn.crossdesk.mobile.netherdeskkeys`, versionName 1.7.14-1, versionCode 18. This is CI's ephemeral debug key, not an official release or an in-place upgrade.

## Verification

1. CI Java tests used the same AltTabClaim and RemoteAltTabChord code as the client: scope, hardware, modifier refusal, down/up and repeat, device removal, foreground loss, existing modifiers, reverse switching, exception release.
2. Existing C++/Java LAN diagnostics, upstream native video settings/desktop round-trip and native network fields, timing/clock/latest-frame/shutdown checks passed.
3. Full Gradle assembleDebug succeeded; APK validation and aapt2 version/package check succeeded. apksigner verified APK Signature Scheme v2; AArch64 and 16KB ELF/ZIP alignment, embedded privacy policy/license/provenance passed.
4. Independently downloaded the Actions artifact. ZIP SHA matched GitHub, APK SHA matched manifest, CRC passed, embedded source metadata matched the compiled SHA/run/package and all three experiment classes were in DEX. Reran upstream ABI and alignment verification locally.
5. No MatePad hardware test. Android/HarmonyOS may reserve Alt+Tab before the application can filter it. Use the installation/permission instructions and fallback in [KEYBOARD.md](KEYBOARD.md). Retain the original app and its data; only add a new trusted pairing for this separate app.

No Windows package was rebuilt or changed by this feature.
