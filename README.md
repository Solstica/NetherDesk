# NetherDesk

为「Android 手机 / 平板＋实体键鼠 → 自己的 Windows 电脑」做的开源远控工程。主攻低延迟串流和网络传输。鼠标、键盘、DPI 沿用 CrossDesk 并做回归，不重写已有功能。**第一批 Windows x64 便携与 Android arm64 调试测试包已构建并校验；尚无真机异网延迟或画质胜出的实测结论。**

## 首版连接问题修复（2026-12-30）

首版在新 profile 中先开启可信限制、随后按上游要求读取一个尚未创建的信任库，导致电脑端可信设备管理灰色、连接被关闭。已修正初始化顺序并保持认证开启。[空库修复方法与检查条件](netherdesk/TRUST_REPAIR.md)；[Windows 小修复工具及正式修正版 CI](https://github.com/Solstica/NetherDesk/actions/runs/52731442959)。小工具实际通过 Windows 隔离 fixture 的首次初始化、受限重开及既有存储拒绝覆盖测试，用户已确认同热点连接成功；Windows 正式修正版和 Android 诊断版均构建完成。[三项交付精确 SHA、验证结果及保留原 data 的升级方式](netherdesk/TRUST_REPAIR_RESULTS.md)。不要通过删除密钥、关闭可信限制或关闭防火墙修复。

[Android IP 直连错误诊断和剪贴板修复](netherdesk/HOTSPOT.md) 使用独立 Side-by-side APK，保留上次 APK 与官方应用，仍需添加该次应用的配对信息。[Android 构建](https://github.com/Solstica/NetherDesk/actions/runs/52730728184)。

[Android 实体键盘 Alt+Tab 接管试验](netherdesk/KEYBOARD.md)：独立调试 APK，仅在用户授权并主动开启的前台 Windows 会话中尝试接管 Alt+Tab（含反向切换），保留旧版 Alt+Caps Lock 后备。华为 MatePad 真机快捷键行为待验。

## 当前主线：网络与跟手性

**先不用买服务器。** 同网直连不需要；异网信令不等于媒体中继。仅当 P2P 不通或实测线路较差，才比较靠近两端运营商的中继，另算带宽和流量成本。

已接入 [MiniRTC 发送队列实验](netherdesk/TRANSPORT.md)：在高帧率连续运动、非 LAN 且已拥塞时，更早停止接收新画面，避免为已经积压的画面继续排队。默认关闭；同程序 A/B，单独保护关键帧及启动恢复。可复现的 60 fps 拥塞中继**合成回放**中，获准帧的预计排队 P95 从 78.1 降至 48.3 ms，代价是 720 帧中少接纳 1 帧。**不是实际网络或点击到画面的延迟提升。** [实验源码、开关与限制](netherdesk/TRANSPORT.md) · [由同网切换异网的最小操作](netherdesk/CROSS_NETWORK.md)

## 开发测试包

开发版由 [GitHub Actions](https://github.com/Solstica/NetherDesk/actions/workflows/build-dev.yml) 从固定源码构建 Windows x64 便携 ZIP 和 Android arm64 Debug APK。两个平台首次构建已成功；不是官方签名发布。查看 [独立校验及 SHA-256](netherdesk/BUILD_RESULTS.md)、[首次构建](https://github.com/Solstica/NetherDesk/actions/runs/52719823937) 与 [同网、异网 A/B、UU 对照使用指南](netherdesk/TRY_DEV.md)。

## 从 Git 开始

```sh
git clone https://github.com/Solstica/NetherDesk.git
cd NetherDesk
python netherdesk/bootstrap.py ../NetherDesk-source
```

需要 Git 和 Python 3.9+（Windows 也可用 `py -3`）。第三行下载锁定的 CrossDesk **完整 Git 历史**及对应 MiniRTC，生成新的 `netherdesk-dev` 开发目录；只接受不存在的目标目录，不改已有项目，不启动远控、不开端口、不推送。用 `git -C ../NetherDesk-source diff --cached --stat` 审查暂存改动。父仓的 `main` 存下游源码、测试、补丁，并以真正的 [Git 子模块](vendor/crossdesk) 指向完整上游源树；上游历史不混入父仓提交列表。也可用 `git clone --recurse-submodules` 取得全部依赖，脚本会复用完整的上游检出。更新后在**新的**目录重跑；不要覆盖原有的本地修改。

**无需编译即可试验收工具：** 在被控 Windows 本地双击 [netherdesk/host-check.html](netherdesk/host-check.html)（打开硬盘里的文件，不是 GitHub 预览）。用手机上的远控会话操作页面，可逐项看到左右中键、拖动、双轴滚轮、组合键松开、输入法事件和远端 DPR。页面离线工作，只手动导出计数，不保存按键内容。这是宿主侧观察器，不是远控客户端。

## 这次工程改了什么

* **桌面新配置**：启用仅 IP 直连、仅允许配对设备；默认不自动同步剪贴板、不保存远端预览、不自动下载或安装上游更新。既有配置保留选择。实际修改在 [first-run.patch](netherdesk/first-run.patch)。仅 IP 并非仅监听私网：不要转发远控端口；将 Windows 防火墙入站限定为可信网段/VPN。这个策略不代表移动端停止所有上游请求，旧配置与服务托管配置也不可当成新配置。
* **基于现有远控实现而非重写协议**：保留 CrossDesk 名称、包 ID、协议、许可证、作者和原签名归属；不使用上游签名为本项目背书。未创建新服务器。原 README 和全部 14 个工作流在生成目录中保存为 `README_CROSSDESK.md`、`upstream/workflows/`，不会自动发布、关 issue、上传版本或签名。
* **可测的改进目标**：工具分别记录实体/虚拟输入是否完整，网络路由由会话状态确认；[离线统计](netherdesk/bench.py)不将空样本当零，不把中继和直连混算。不能用 ping 或视频延迟代替按键到画面的时延。

## 配对并验收

1. 用后述源码构建；只在自己或获授权的设备上试。若已有 CrossDesk，**不要卸载或覆盖现有配置/Android 数据**；优先独立测试机、Windows 新用户或便携独立目录、Android 测试机/工作资料。相同包名不同签名不能直接覆盖，身份密钥不可混用。
2. **先同网**：手机设置中复制「本机配对信息」；通过可信通道在 Windows 的「设置 → 常规 → 隐私 → 管理可信设备」添加并核对指纹。用手机连接 Windows 显示的内网 IP:端口，输入 IP 直连密码。只知道密码的未配对设备应被拒绝。无需公网映射。
3. Android 全屏用实体鼠标移入画面，按 **Ctrl+Alt+Enter** 捕获/释放；无需将触屏位置映射成鼠标。测试左右中键、跨区拖动、滚动和松键，然后切换虚拟鼠标/键盘。先切到 **Windows 自己的输入法**再用物理键盘打拼音；和手机软键盘本地组词分开测。系统保留的快捷键视 Android 版本而异。iPadOS 另测，不能拿 Android 的捕获/按键支持替它背书。
4. 手机会话「画面设置 → DPI」只在远端屏幕有多个支持档位时显示。调整后检查 Windows 系统缩放、分辨率和断开后恢复；两指放大手机画面不算。
5. **再异网**：已有可信私网/VPN，可用 IP 模式先测（VPN 底层可能中继）。若已有自己的兼容信令/TURN，先核验证书和两端配置，再显式开启 ID 模式；不强制中继时才可比较直连与自然回退。没有已配置的服务则把这一项标为未测。服务端独立于本仓；不要关闭证书校验，也不要在路由器上直接公开 Windows 的监听端口。详见生成源码的 `docs/SELF_HOSTING.md`。
6. 打开 [P0 验收清单](netherdesk/ACCEPTANCE.md)，在相同设备、画质、动作、网络下对照原方案。没有通过设备实验的项目保持「未测」，不凭功能在代码中存在判定成功。

## 构建入口

在生成的 `../NetherDesk-source` 中操作；首编需要联网下载构建依赖。完整历史与 MiniRTC 已固定，但 Xmake 依赖仓库并非完全固定，不能保证二进制逐字节重现。

* **Windows x64 便携开发版**：开发者 PowerShell；VS 2022 C++ 桌面开发、Windows SDK、clang-cl、Xmake ≥3.1.1。依次执行 `xmake f -c -p windows -a x64 -m release --CROSSDESK_PORTABLE=true --USE_CUDA=false -y`、`xmake b crossdesk`。从 `build/windows/x64/release/` 使用完整输出目录，不只拷贝 EXE。系统安装/服务/签名不在第一阶段范围。
* **Android arm64 调试版**：Linux/macOS；JDK ≥17、SDK Platform 36.1、Build Tools 36.0.0、NDK 28.2.13676358、Xmake ≥3.1.1、Python ≥3.9、CMake。进入 `apps/android`，执行 `./gradlew :app:assembleDebug`；产物 `app/build/outputs/apk/debug/app-debug.apk`。使用本机调试签名，不是商店包。
* [上游固定版 Windows 构建说明](https://github.com/kunkundi/crossdesk/blob/dce3da1202d1b7a7cd68019a5dc8374b789489c8/docs/BUILD.md) · [Android 构建说明](https://github.com/kunkundi/crossdesk/blob/dce3da1202d1b7a7cd68019a5dc8374b789489c8/apps/android/README.md)。请从**本项目生成目录**起步；上游示例中的克隆/发布命令不是本项目的发布流程。

## 下一步与许可证

先完成 Windows/Android 原生构建和配对真机 P0；再取得至少一组同网和异网原方案/本方案配对记录，区分 P2P 与 TURN；根据慢在捕获/编码、网络还是解码/显示选改动。只有独立实测支持后才发布数值或打包。仓库第一阶段不提供无人值守部署、端口映射或自动发布。

NetherDesk 改动适用 [GPL-3.0-only](LICENSE)；可独立复用的 `wan_admission.h` 也可按 LGPL-3.0-only 使用。上游 [CrossDesk](https://github.com/kunkundi/crossdesk)（DI JUNKUN 及其他贡献者），固定于 [v1.7.14-1-20261228](https://github.com/kunkundi/crossdesk/tree/dce3da1202d1b7a7cd68019a5dc8374b789489c8)；MiniRTC 使用其独立许可证及第三方声明，见[来源锁](netherdesk/upstream.json)和生成目录的 `deps/submodules/minirtc/LICENSE`、`THIRD_PARTY_NOTICES.md`。保留上游作者、隐私说明和第三方许可；本项目不是 CrossDesk 官方发行版。

## WAN 办公发送端实验

见 [WAN_OFFICE.md](netherdesk/WAN_OFFICE.md)；默认原行为，原 Android 键盘接管 APK 可继续使用。

### Windows service security development experiment

See [service security, deployment restrictions and test boundaries](netherdesk/SERVICE_SECURITY.md).
Source materialization: `python netherdesk/bootstrap.py source --keyboard-redirection --wan-office --service-hardening`.
This separate branch is not a signed or independently antivirus-cleared release.

### Extremely weak relay office experiment

See [low-bandwidth office notes](netherdesk/LOW_BANDWIDTH.md) for the independent,
opt-in spatial fallback, recovery guards and test limitations. Build source with
`python netherdesk/bootstrap.py source --keyboard-redirection --wan-office --service-hardening --low-bandwidth-office`.

### Production GCC feedback replay laboratory

This independent source-only branch isolates estimator/padding/weak-link behavior with a [synthetic feedback laboratory](netherdesk/GCC_FEEDBACK_LAB.md). It does not modify the shipping bitrate policy or claim live network performance.

### Native sender/feedback loop and padding trace

[Real sender replay and aggregate diagnostics](netherdesk/PACER_FEEDBACK_LOOP.md) exercise production pacer/RTP/feedback/GCC with synthetic inputs; keep the existing transmission and security policies.
