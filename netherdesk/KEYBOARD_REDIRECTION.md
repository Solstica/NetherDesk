# 实体键盘接管（独立实验版）

**来源：** 继承工作站测试版 7b4af07（六项面板、原有“更多”、已有原始键鼠/DPI、信任、文件、剪贴板和在线状态）。只更改 Android 实体键盘接管，Windows 主机和协议不变。独立包名 `cn.crossdesk.mobile.netherdeskredirect`、名称 NetherDesk Keyboard Redirect Test；不要卸载原来两个可用 APK，不共享身份/签名，Windows 主机另加本机配对信息。

## 操作

1. 安装独立 APK，另加入受信任设备配对，连接 Windows 已授权的普通桌面。打开悬浮球 → **更多 → 键盘接管（实验）**。
2. Android 16 QPR2/API 36.1 且系统授予 CAPTURE_KEYBOARD 时，使用 Android 官方焦点窗口键盘捕获，无需另开无障碍。旧 Android 兼容系统必须先读提示，在系统设置**手动**授权 NetherDesk 键盘接管服务。返回远程桌面后再次点击接管。系统拒绝、限制、触摸探索开启或其他服务优先时不尝试绕过。
3. 顶部「键盘接管已请求 · 点此退出」表示已请求系统能力，并非声称 OEM 已允许所有键。用真实外接键盘测试左/右 Win、Win+D/E/R/L/Tab、Ctrl+Esc/Ctrl+Shift+Esc、Alt+Tab/Alt+Shift+Tab/Alt+F4，以及更多 Ctrl/Alt/Win 加字母、数字、标点、方向、导航和功能键。Win+L 会锁定自己的远端 Windows；恢复连接仍走原来安全路径。
4. **退出：** 点顶部提示，或实体 Ctrl+Alt+Esc，或按返回/离开前台。原 Ctrl+Alt+Enter 鼠标接管开关继续有效。Android 官方现代捕获还允许长按 Escape 脱离；如长按 Escape 事件送达旧端，也执行解除。锁屏、远端报告锁屏/安全桌面、切后台、画中画、多窗口、断开、关闭会话、授权撤回、服务中断等均解除请求、释放远程已持有键。打开菜单暂时暂停过滤；返回同一仍有效会话才恢复。离开应用或锁屏后不能自动恢复接管，需手动重开。
5. 如果 HarmonyOS 截留组合或某按键不工作：用原虚拟键盘的**管理快捷键**（可创建并固定自定义组合），新版增补了 Win+E/R/L、Win+Tab、Ctrl+Esc、反向 Alt+Tab 等预设。原实体按键替代 Right Ctrl→Win、Alt+Caps Lock→Alt+Tab 也在。如果已有自定义实体物理键映射，先关闭接管再使用映射，不擅自覆盖；可用本地 IME/原虚拟面板。打开本地编辑器或接受输入的虚拟键盘时解除接管。

## 实现范围、安全和关键边界

- API 36.1 原生窗口捕获由用户主动请求，保留系统保留键和退出路径；应用正常键盘/IME处理不改成无障碍型全局键盘。旧系统使用明确可见的非辅助工具试验服务（debug-only，系统绑定权限，XML 不访问窗口内容/不申请无障碍事件类型，初始不申请按键过滤）。每次回调实时复查前台、焦点、已连接/可控、授权、Windows 普通桌面、锁屏/交互状态，以及菜单和本地编辑器、自定义映射等。触摸探索优先，不自动授权、不禁用其他服务、不请求全局后台拦截。
- 旧版过滤规则按标准 Windows VK **键族**判断，不是逐个列出 Win+D 等白名单。仅实体非虚拟键盘：Ctrl/Alt/Win + 标准字母、数字、标点、数字键盘、F1–F12、导航/方向、Tab、Enter、Space 等；Win 单键，以及无修饰 F 键、导航键、Tab、Insert/Delete。只含 Shift 的普通文字、无修饰文字、普通 Enter/Backspace/Escape 保留原 Activity/IME 路径。Ctrl+Alt 家族、Ctrl+Space、AltGr、Sym/Fn、锁定键/媒体/音量/电源/Android Home/Back/App Switch、未知键不会由旧端无障碍服务过滤。SAS Ctrl+Alt+Del 和局部 Ctrl+Alt+Esc 退出不作为远端捕获组合；系统安全选项继续使用原独立明确授权操作。厂商保留键可能根本不给 App；没有绕过 OS 的实现。
- 对已拦截 key-down 按物理 device/key 维护有限所有权，匹配 key-up；重复事件仅在安全的同一组合上允许导航/Tab 等重复，不重复翻转 Win+D 等状态；不匹配重复不抢占。已有物理修饰键优先，系统没交付修饰键时合成最少缺失键，多个组合/设备共享所有权，释放最后一个所有者后才松键。异常/设备拔出/失焦/退出清空所有权并释放远端键。不为安全/退出而延长后台过滤；如果切出时 OS 只交付剩余 key-up，立即释放远端状态优先。无文本/按键日志，不读屏幕，不保存任意键序列，不加额外网络或协议。
- Android 官方明确系统捕获也有不能阻止的系统保留按键；Accessibility 请求不保证设备一定交付。MatePad/HarmonyOS 真机必须验收。官方公开 API 的边界与用户授权不等于所有厂商系统快捷键可被 App 截获。此 debug 实验非商店发布，不声称满足商店无障碍政策或为所有设备提供独占。

官方 API 与 Windows 快捷键：
- [Android WindowManager.LayoutParams#setKeyboardCaptureEnabled](https://developer.android.com/reference/android/view/WindowManager.LayoutParams#setKeyboardCaptureEnabled(boolean))
- [Android CAPTURE_KEYBOARD](https://developer.android.com/reference/android/Manifest.permission#CAPTURE_KEYBOARD)
- [Android AccessibilityService.onKeyEvent](https://developer.android.com/reference/android/accessibilityservice/AccessibilityService#onKeyEvent(android.view.KeyEvent))
- [Android FLAG_REQUEST_FILTER_KEY_EVENTS](https://developer.android.com/reference/android/accessibilityservice/AccessibilityServiceInfo#FLAG_REQUEST_FILTER_KEY_EVENTS)
- [Windows 快捷键](https://support.microsoft.com/en-us/accessibility/windows/keyboard-shortcuts-in-windows)

## 复现与验收

```sh
git clone -b experiment/keyboard-redirection https://github.com/Solstica/NetherDesk.git
cd NetherDesk
python netherdesk/bootstrap.py source --keyboard-redirection
python netherdesk/package_redirection.py prepare --source source
cd source/apps/android
./gradlew --no-daemon -PcrossdeskVersionName=1.7.14-1 :app:assembleDebug
```

纯 JVM 测试覆盖每个作用域条件、旧系统选择条件、通用键族组合、保留键与 IME 拒绝、Meta 与合成修饰键、重复/松开/丢失松开/多设备/异常/退出清理。继续执行既有工作站、原 Alt+Tab、LAN 和原生回归，以及真正 APK 构建签名与 ABI 检查。不等同于实体设备试验。

建议真机：一键开/关；按住 Win 连续按不同键；按住 Alt 连续 Tab、先松 Alt 再松 Tab；两把键盘重叠；普通中文/英文输入、虚拟键盘及右 Ctrl 替代；测试 Ctrl+Alt+Esc、触摸退出、Android Back、锁屏/断开后不再接管。不要故意制造安全操作或用远端数据测试密码。保留旧客户端直到验收成功。
