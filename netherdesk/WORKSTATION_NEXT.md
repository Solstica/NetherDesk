# Unattended-workstation follow-up (scope and acceptance, not a release)

The Windows host is a personal workstation; the tablet is used away from home. Keep CrossDesk's actual displays/resolution/DPI, input and protocol. Avoid premium servers or weakening trust rules.

## Priorities from the inspected pinned source

| Requested feature | Already implemented | Actual gap / planned work |
| --- | --- | --- |
| 3: compact hideable controls | Android SessionControls has a draggable/idle-fading orb, adaptive grid, monitor selection, mode, quality, keyboard, files, clipboard, network, disconnect confirmation | A compact top-level quick panel for frequent actions with More -> unchanged full original grid. Close with orb/tap away/Back; keep original touch and view-only guards; preserve Alt+Tab test exit. |
| 4: network recovery | MiniRTC handles ICE changes; ControllerSession exposes terminal loss. Desktop GUI has narrowly limited automatic ICE-consent recovery. Android MainActivity.ended ends and returns home. | Use typed recoverable failure reasons, not translated strings. Initially one foreground retry only for a previously authenticated same target, exact prior trust/pin, saved credential, same signal server and unchanged consent. Cancel on explicit disconnect, auth rejection, identity change, permission revocation, background, target change or bounded deadline. New transport still performs normal authentication; no password logs or manual re-entry where previously saved. Host OS lock remains policy. Do not force login or restore active file transfers. |
| 5: host presence | RecentConnectionPresence has signal-based ID online cache and periodic expiry; IP entries shown as IP. | Display Known online/offline/unknown distinctly (missing or stale snapshot is not offline; no unauthenticated IP probes). Specific temperatures would be a later authenticated optional host capability; don't infer CPU/GPU telemetry from signaling or camera. |
| 7: manual files and clipboard | Existing opt-in file picker, remote file browser, transfer listing/retry, text clipboard panel with explicit send/paste/copy; foreground-only automatic clipboard sync | Android default auto-sync currently true while new Windows host defaults off. Preserve explicit preferences; use manual default for new config. Windows ClipboardController::ReceiveWeb also gates explicit reads/writes on host permission generation. Do not imply Android-only change enables manual clipboard when host refuses it. Separate manual/automatic host permission would need its own review and compatibility tests. |

## Suggested increments

1. Compact quick panel and manual-default new Android profile only; no transport, host, DPI or protocol changes. UI and logic regressions: full menu remains accessible, fixed-display and view-only controls omitted or disabled as before, remote input not stolen after collapse, existing disconnect confirmation retained, permission state unchanged, previous profile preferences respected.
2. Tri-state presence and bounded network recovery individually. Test Wi-Fi/cellular drop/rejoin, same vs changed device identity, rejected and temporary credentials, explicit disconnect cancellation, background/consent/server change cancellation, and host application work remains running when a client disconnects. Never treat a signaling online flag as ready-to-control or a stale image as an active connection.

## Package continuity

Current keyboard test APK is separate and debug-signed; future CI jobs might use a different ephemeral debug certificate. Do not direct a user to uninstall it to upgrade. A sustained daily-use release needs private, user-controlled stable signing before promising in-place updates. Never commit signing keys or move old device identity files. The prior working Windows installation remains unchanged.
