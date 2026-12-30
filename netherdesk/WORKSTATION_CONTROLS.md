# Android 工作站快捷面板实验

从上一版键盘实验源码继续，完全保留 Windows 主机端、DPI/分辨率、信任列表、MiniRTC、协议和输入实现。仅 Android 调试包。独立包名 `cn.crossdesk.mobile.netherdeskworkstation`，标签 NetherDesk Workstation Test，独立签名/身份，不能覆盖已有版本。不要卸载之前可用的键盘版，首次使用在 Windows 另加本机配对信息。

- 悬浮球默认打开 6 项快捷面板：切屏、模式、画质、键盘、文件、断开。宽屏一行六项，窄屏两行三项，原位置/贴边/闲时缩回机制不变。点击悬浮球、面板关闭按钮、面板外或 Back 收起。点击「更多」打开原完整面板，Alt+Tab 实验、光标、网络、剪贴板、隐私、音频和原游戏设置仍在。模式页只复用原有控制模式选项。断开仍经过原弹窗确认，切屏仍调用原显示器选择。固定显示器/仅观看/游戏模式下禁用相应不可用按钮；质量和文件子页仍显示原有宿主能力与权限限制。
- 新配置默认不自动同步剪贴板：原手动粘贴、发送文本、远端粘贴、复制到本机界面保留。明确保存的 true/false 选择不覆盖；先前没有保存选择的配置采用新默认。手动读写也受 Windows 原剪贴板权限限制；本版不修改主机、不打开主机授权、不模拟发送成功。原文件传输、远端目录和手动重试继续遵守会话授权。
- ID 在线状态仅显示新鲜信令结果：已明确 true 成为在线，明确 false 成为离线。尚未快照/未连接/过期/没有记录为未知。IP 条目只标「IP · 未检测」，不扫描局域网或暴露公网。在线不等于远控已授权或可建立连接。保留原历史排序。
- 尚未实现网络断线恢复、主机 CPU/GPU 温度、独立主机手动/自动剪贴板权限；待独立工程与真实对照。连接安全、Windows 主机应用运行、认证和重连不作本次推断。

## 构建

```sh
git clone -b experiment/workstation-controls https://github.com/Solstica/NetherDesk.git
cd NetherDesk
python netherdesk/bootstrap.py source --workstation-controls
python netherdesk/package_workstation.py prepare --source source
cd source/apps/android
./gradlew --no-daemon -PcrossdeskVersionName=1.7.14-1 :app:assembleDebug
```

工作流仅针对实验分支。纯 JVM 测试覆盖六项动作可用性（正常、固定显示、仅观看、游戏、无会话）、宽/窄列策略、剪贴板缺省和状态新鲜度；保留 LAN、键盘、原生网络/视频与 APK 校验。测试不代替 MatePad 真机验证。

## 真机验收

1. 并排安装 APK，保持旧 APK 和 Windows 既有配对。加入这一个 APP 的信任配对，使用已验证的同网连接。
2. 横屏与竖屏打开悬浮球，核对六项和「更多」，边缘拖拽/关闭/返回；普通输入不应在菜单关闭后被吞掉。切屏打开原列表，画质打开原选项；仅观看、固定显示器、游戏模式中的不可用项应禁用。断开按钮仍要求确认。
3. 新配置剪贴板自动同步关闭，复制任意非敏感测试文本，确认不自动覆盖另一端。显式手动操作仅在主机允许时测试；如果主机拒绝，不绕过权限。显式开启/关闭后重新进会话检查保存状态。手动选择一个无敏感内容的小文件验证原文件流程。
4. ID 已收到新鲜状态才显示在线/离线；关掉网络或令快照过期应显示未知。IP 不声称已在线。保持原键盘 Alt+Tab 实验权限可撤回，旧 Alt+Caps Lock 后备可用。
