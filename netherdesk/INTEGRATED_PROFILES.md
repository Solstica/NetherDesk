# NetherDesk 可选加速实验集成版（Windows 便携开发包）

本分支从已修复键鼠队列的提交 `5cd2150cf6aac3da356aaa65aa2895f37023610d` 继续，
保留固定 CrossDesk/MiniRTC、原始协议、可信设备、TLS/DTLS/SRTP、服务安全加固与输入修复。
没有购买/部署第三方网络服务，没有安装驱动、后台服务、VPN，也没有绕过 Windows 安全。
这是可回退的开发测试包，不是所有路径均已实测的正式版本。

## 怎么单独测试

先保留旧程序与其完整本机 data 备份。仅在有本地或可靠备用入口时换包，别关闭唯一可用远程连接。
核对 SHA256，使用 Defender 扫描 ZIP 和完整解压目录；报警就停止，不排除、还原或关闭保护。
解压进新的独立目录；需要沿用配对时本机复制原 data，不上传、不同时运行两个 host。
不用管理员权限，不安装服务。启动菜单发现已有 CrossDesk 进程或 CrossDeskService 会拒绝启动，
不会结束任何进程或配置服务。原生进程单实例保护保留。

双击 `Start-NetherDesk-Menu.cmd`，先选一个媒体模式，再选一个连接路线；最后可按需开启数值诊断。
默认选 1/1/N，即原媒体策略、原 Auto 连接策略、不开新增诊断。正常双击 CrossDesk.exe
也没有新增实验环境变量。菜单未通过系统执行策略时，请勿修改系统安全策略，正常 GUI 仍可使用。

| Media profile | 实际实现 | 作用范围/限制 |
|---|---|---|
| 1 Baseline | 不启用实验媒体限制 | 建议 P2P、平时办公，以及 A/B 基线 |
| 2 Office | 限定现有视频/FEC/RTX预算和探测上限；默认 8000 kbps，可调 1000–20000 | 仅已确认 TURN 屏幕流；抗过高码率导致的拥塞，不提高带宽估计 |
| 3 TightQueue | 连续高帧率且拥塞时收紧预编码原始帧准入 | 仅已确认 TURN，非启动/关键帧恢复，实际画面流畅度待测 |
| 4 WeakLink | 极弱网时按真实反馈暂时降低像素/帧率上限，有滞回的逐级恢复 | 仅 TURN 且极低码率；牺牲清晰度避免过载，不突破物理容量，不改变 P2P |

CLI：在解压目录 PowerShell 中：
```powershell
powershell -NoProfile -File .\Start-NetherDesk.ps1 -Mode Baseline
powershell -NoProfile -File .\Start-NetherDesk.ps1 -Mode Office -CapKbps 8000
powershell -NoProfile -File .\Start-NetherDesk.ps1 -Mode TightQueue
powershell -NoProfile -File .\Start-NetherDesk.ps1 -Mode WeakLink
```
添加 `-Trace` 才会开启既有 aggregate Office/Padding Trace。此包启动器不启用 IP/endpoint 日志。
`Start-WanOffice.ps1` 和 `Start-PrivateTurn.ps1` 是兼容入口，也需要显式 `-Trace`。
旧的 Office+TightQueue 组合仍可明确用 `-Mode Office -WithTightQueue`，但不要作为第一个 A/B。
启动器只清除本项目已有实验环境变量并把本次明确选项写入新进程环境；不改全局环境、不改 data。
既有外部 MiniRTC 环境变量、配置、代理、系统路由和路径历史不由启动器重设，应在A/B中保持一致。

## 路线单独比较（不把媒体模式当作网络路由）

1. Auto（默认 ID 模式）：原来的已授权 ID 信令/ICE，优先现有 P2P 路径、必要时 TURN。保持 SRTP、可信设备、证书校验；不勾强制中继。不强制直连。
2. Overlay：只提供外部私网路线入口，不包含或配置任何 VPN，也不设置系统路由。只有电脑和平板已在用户自己授权的 Tailscale 或类似私网里，且 NetherDesk 当前允许已信任设备的 IP 连接时，才能在 Android 手动连接电脑私网 IP 和端口。它可能底层直连，也可能经 DERP/peer relay；UI的IP直连不能证明底层物理直连。用 [Tailscale官方连接说明](https://tailscale.com/docs/reference/connection-types) 和本地 `tailscale status` 区分；没有已配置组网就跳过，不改防火墙或暴露端口。启动示例：
   `powershell -NoProfile -File .\Start-NetherDesk.ps1 -Route Overlay -Mode Baseline`。
3. Private TURN：只对本机的 native ID 会话应用短期本地 TURN override，仍需公共授权 ticket/完整 SRTP/可信设备；未配置或不兼容时不秘密回退。必须先从自己的授权 provider 获取真实短期分配凭据，使用 Windows Credential Manager 中匹配 URI 的 generic credential，依 [PRIVATE_TURN.md](PRIVATE_TURN.md)。不要将用户名等秘密输入启动菜单、CLI、环境、日志或 chat。启动菜单只收 URI 和有效期，不收凭据。示例（不是可用服务或有效期限）：
   `powershell -NoProfile -File .\Start-NetherDesk.ps1 -Route PrivateTurn -Mode Baseline -Url 'turn:relay.example:3478?transport=udp' -ExpiresUnix <实际Unix到期秒>`。
   单端 Windows override 可能 P2P、混合公/私中继或私有本地分配，并不保证两端都在私有中继；第二端独立配置才能证明双方。当前没有 provider credential、没有购买或部署服务，因此真实路径/性能未验证。不要在唯一连接上尝试。

## 为什么同时用 UU 时可能一直 TURN，之后重连 P2P？

实际场景中第二个远控正在串流，不是仅后台在线。共享上行、无线 airtime、CPU/GPU 编码、
采集队列及竞争导致的丢包/时延都是候选因素。UU 也有自己的候选/信令和中继策略，
但是 [网易官方开发者商店说明](https://apps.apple.com/cn/app/id1642306791) 并未公开调度/打洞机制。
没有证据认为其占用特定端口、主动阻止 NetherDesk，或唯一瓶颈已查明。

固定源码 `src/ice/ice_agent.cpp:313–335,903–941,2064–2148`：
- regular nomination + consent freshness，双方必须协商兼容扩展；未启用强制中继、代理条件、
  UDP punch/平台/后端能力、DTLS 指纹验证、相关模式等都会决定是否允许晚检查；
- 首个早期 relay upgrade 窗口约30秒；第一次选定 relay 为锚点，若支持晚检查则 60/180 秒两次
  并有0–5秒确定性 jitter，不是永久每分钟重试。进程预算忙或计时延后会跳过。
  `thirdparty/libnice/patches/direct_recheck_0.1.24.patch` 的晚检查只尝试已有候选，
  每轮最多2对、6秒/12请求，第二轮需要此前直接检查进展；既有中继媒体保留。
- 即使网络变好也不等于已选候选立即变化。标准 [RFC8445 ICE](https://www.rfc-editor.org/rfc/rfc8445.html)
  的 regular nomination 在同一会话选择验证过的候选；该项目的换路依双方明确协商的扩展，不能盲目扩大探测范围或强制换路。
- 实测持续一段 TURN、其后新计数的 P2P 连接，是重连重新做 ICE 的证据，不是已证实热迁移。
  不同会话期间存在实际第二串流以及连接/路由变化，无法比较唯一因果。

因此不要关掉唯一可靠 UU 备用。若可安全测试，保留备用但暂停实际重复画面串流，仅在控制端
断开/重新连接 NetherDesk，同参数对比路线状态、RTT、实际码率与长卡顿；不重启远端主机、
不更改防火墙/UAC、不强行关闭其他软件。普通 P2P 好时无需开启 TURN 专用媒体模式。

## 实际验证边界

集成代码复用前几轮真正存在的政策和私有 TURN adapter，不包含研究性质的混合tile、全新拥塞控制、
自动服务器选择或虚构 provider。合成原生模式/guard/凭据、生产队列、安全/输入修复、Pacer 与脚本
配置矩阵通过各自测试后，才运行全 Windows developer build。没有真实 MatePad/P2P/TURN provider、
独立 Defender/桌面交互验收或实测加速保证。现有 Android 无需更新；本分支不引入另一个提醒 APK。

源码固定构建：
```sh
python netherdesk/bootstrap.py source --keyboard-redirection --wan-office --service-hardening --low-bandwidth-office --padding-trace --input-recovery --private-turn
```
