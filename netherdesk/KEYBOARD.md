# Android：系统 Alt+Tab 接管试验 / Keyboard experiment

这是 GPL-3.0 下游调试版的单项试验，不是稳定发布。Windows 主机仍使用已有修复版，不修改主机、服务器、传输协议、安全配对或鼠标控制。试验 APK 的独立包名为 `cn.crossdesk.mobile.netherdeskkeys`。它不会覆盖原来的 CrossDesk 或 NetherDesk Diagnostics 安装，也不会覆盖之前的配对数据。因为独立应用身份，首次使用需要重新配对。

## MatePad 等 Android 兼容设备的测试步骤

1. 并排安装 `NetherDesk-android-arm64-keyboard-test.apk`，保留原 APP。不要先卸载能用的版本。
2. 在新 APP 打开本机配对信息（设置 / 可信设备）。在已经可用的 Windows 主机端添加新 APP 的可信设备；保持原配对与可信限制，使用之前验证成功的 IP/ID 连接方式。
3. 与 Windows 建立可控制的正常全屏会话。打开悬浮球 → 控制 → **Alt+Tab 接管（实验）**。如果是首次使用，阅读提示，在 Android 系统无障碍页面（已安装服务/已下载服务）手动开启 NetherDesk Alt+Tab 接管；本应用不会替你授权。
4. 返回远程画面后再次打开菜单并点击 **Alt+Tab 接管（实验）**。出现顶部「Alt+Tab 接管试验 · 点此退出」提示，表示应用已经请求该过滤能力（不代表 OEM 已确认拦截）。
5. 在实体键盘上按住 Alt，再按 Tab；重复按 Tab 观察 Windows 窗口选择。Alt+Shift+Tab 测试反向切换。验证普通 Tab、Ctrl+Tab、实体鼠标和键盘仍正常。点击顶部提示退出，或按返回键退出试验；离开、切到后台、画中画、多窗口、关闭会话、切到仅观看时均自动解除。重新进入必须再次主动请求；系统设置也可以撤回权限。
6. 若华为系统仍先切换自己的应用、系统无障碍权限不给过滤、或者有其他过滤服务占用：不尝试绕过系统限制。保留原有 **实体按键替代 → Alt+Caps Lock → 远端 Alt+Tab** 作为后备（按住实体 Alt 再按 Caps Lock）。该替代方案旧版已具备。若系统接受普通 Tab 与 Alt+Tab，请使用相应原生行为，不必打开无障碍服务。

Android 16 QPR2/API 36.1 及以后保留 CrossDesk 现有原生键盘捕获，不显示旧系统试验入口。在旧 Android 兼容版 HarmonyOS，按键路径由系统决定。没有在 MatePad 2023 真机上验证，不能承诺系统保留快捷键必然可被拦截。HarmonyOS NEXT 原生 ArkTS API 不等于 Android APK。

## Permission and scope

- Debug manifest only; Android's protected `BIND_ACCESSIBILITY_SERVICE` service is opt-in through system Settings. Granting the permission alone does not arm it. The XML requests no window content or accessibility event types and no initial key filter flag.
- Explicit session action dynamically requests Android's `FLAG_REQUEST_FILTER_KEY_EVENTS`; every Tab callback independently checks foreground/focus/resume/readiness, Windows session, view-only, menu/editor, PiP, multi-window and custom keyboard mapping. All other keys pass to Android; no screen/text collection, key logs or secondary network path.
- Only physical hardware Tab while Alt is active (optional Shift, no Ctrl/Meta/Sym/Fn) can trigger the existing remote keyboard transport. The code stores only one captured Tab's device ID for pairing key-up; a repeated hardware down is suppressed. It sends a bounded Windows VK chord, preserving held physical modifiers, and releases any synthetic modifiers in a finally block. No custom server messages.
- When app focus/session is lost or user stops, claims clear and key filtering is withdrawn. Use Alt+Caps Lock fallback if Android policy consumes this shortcut before the service.

Official Android references:
- [AccessibilityService.onKeyEvent](https://developer.android.com/reference/android/accessibilityservice/AccessibilityService#onKeyEvent(android.view.KeyEvent))
- [FLAG_REQUEST_FILTER_KEY_EVENTS](https://developer.android.com/reference/android/accessibilityservice/AccessibilityServiceInfo#FLAG_REQUEST_FILTER_KEY_EVENTS)
- [WindowManager.LayoutParams#setKeyboardCaptureEnabled](https://developer.android.com/reference/android/view/WindowManager.LayoutParams#setKeyboardCaptureEnabled(boolean))

## Rebuild and verification

```sh
python netherdesk/bootstrap.py source --keyboard-shortcuts
python netherdesk/package_keyboard.py prepare --source source
cd source/apps/android
./gradlew --no-daemon -PcrossdeskVersionName=1.7.14-1 :app:assembleDebug
```

The bootstrap applies LAN diagnostics, keyboard experiment and existing first-run fix to the pinned GPLv3 CrossDesk source (with pinned MiniRTC gitlink). GitHub workflow `.github/workflows/build-keyboard-test.yml` installs the exact upstream SDK/JDK/NDK and runs pure JVM keyboard policy/chord tests, previous LAN tests, native tests and APK ABI/signature/alignment/package checks. The APK embeds corresponding source commit and license notice. It is debug signed; signing certificates may differ across CI runs, so keep earlier builds and pairings. These checks are not a hardware test of Android or HarmonyOS system key dispatch.
