# NetherDesk WAN 办公（实验，Windows 发送端）

> Integrated package: prefer Start-NetherDesk.ps1 or Start-NetherDesk-Menu.cmd. Numeric traces now require explicit -Trace; private endpoint logging is disabled by this package's launchers. This prior experiment description otherwise remains applicable.
    
本实验从保留平板完整键盘接管的分支继续，**不需要换 Android APK**。目标不是给公共 TURN 增加节点，而是给已有 TURN 路径限制可控的媒体负载、可选地缩短原始帧准入等待，同时得到可定位卡顿的真实计数。默认原版行为。没有实网证据前不称提速。

## 用户的截图与实际证据

- 同一设备 UU UDP 高速中转截图为 1080P、H265 硬编硬解、网络 12ms、帧 24ms、0% 丢包、静态桌面 1fps/255Kbps；静态帧率不代表运动流畅度，两个厂商的延时定义也未必相同。
- CrossDesk 画质优先 2560×1600、7fps、20.9Mbps 视频、7.3% 视频丢包、RTT75ms、画面360ms；帧率优先 1152×720、2fps、2.5Mbps、0% 丢包、RTT57ms、画面734ms。都是 TURN/UDP。不能凭两张不同内容截图判定唯一瓶颈。
- 低 RTT 与较长显示延时并存；不能把画面延时全归因于信令或中继。先在同内容下测发送端时序、恢复和接收端呈现，再买节点或改协议。Android 的画面延时是校准的采集到呈现提交，不是键盘到显示的实测时间。

## 两个可单独回退的发送侧变化

锁定源码的 MiniRTC 已有 staged TURN/多候选历史排序、直连升级（支持的会话中 60/180 秒晚检查）、UDP 打洞、GCC 探测、FEC/RTX、码率/分辨率/帧率适配、关键帧恢复与接收期限。保留各项。仅使用已授权信令提供的候选；无法改公共 TURN 的运营商线路、节点位置或对端分配。正常设置保持 ID/IP 双模式、强制中继关闭、TLS/SRTP及可信设备；UDP 自动优先、保留 TCP/TLS 兼容回退。连接 1–3 分钟再观察是否自动升级至 P2P。私网/VPN IP 连接是独立 A/B，若 VPN 自身通过中继不等于物理直连。

1. **显式 TURN 办公预算。** 只有已选中 relay 路径、屏幕内容且进程显式设置整数 1000–20000 kbps 才应用；其它路径、未知状态、非屏幕流沿用上游。既有协商限制更小就取更小者。原 `UpdateFecProtection` 中的现成总视频分配上限同时用于媒体/FEC/RTX 共享预算和 probe 限制；不提升 GCC 估计，原适配始终可以降到更低。不是线速限制：探测、编码短时突发、协议头、音频、控制、文件等仍需额外空间；实际吞吐待测。办公初试 8000kbps 上限，严重压力再 5000/6000，清晰稳定再 10000。先配 Android 1080P、30fps、平衡。高码率拥塞下这一方法有希望减少排队，但容量充足或编码/接收为主因时可能无收益。
2. **独立预编码准入实验。** 已选 TURN、连续快速输入（采集间隔 1–50ms）、准入率至少20fps、拥塞或 CWND 退让>=10%、且不在恢复期时，把预计发送队列准入阈值由80ms收紧为 40–60ms（30fps 为60）。最老包100ms防线不改，低帧率/稀疏更新、启动、关键帧等待、已有关键帧队列、以及健康链路保留原值。只在编码前走已有拒绝逻辑，**没有任意丢弃 H265 参考帧、不禁用 FEC/RTX、不会修改接收解码链**。此项会减少部分中间图像时机，可能反而降低流畅性；单独试后再决定。

## 实际使用

1. 保存当前 Windows 便携版及 `data` 目录备份（配对身份、可信列表、设置等，不上传）。完全退出旧进程及确认未运行旧后台服务。把实验 ZIP 解压到新的独立目录，复制旧版完整 `data` 到新目录，保持原数据/旧程序；不要两个实例同时在线。如新目录因文件 ACL 无法读取可信身份，立即回旧版，不删除或重新初始化已有密钥。环境变量只给新的进程；若系统服务接管启动而不继承变量，不能视为实验已开启。旧 Android 键盘接管包继续连接同一受信任 PC。
2. 在实验目录 PowerShell：
   - A：`powershell -NoProfile -File .\Start-WanOffice.ps1 -Mode Baseline`
   - B：退出后 `powershell -NoProfile -File .\Start-WanOffice.ps1 -Mode Office -CapKbps 8000`
   - C（仅 B 仍有排队时）：退出后同 B 加 `-TightQueue`。也可 `-Mode Queue` 独立比较阈值。
   - 每次固定 Android 1080P、30fps、平衡、H265/硬解；实际输出可自适应，不承诺固定30FPS。先等接通/直连升级，再 2–5分钟同一文档滚动、窗口拖动、输入、停止屏幕变化。记录已选路径、帧率、接收码率、文字清晰度、RTT、丢包、画面延时、最长冻结；相同设置给 UU 做黑盒对照。一次截图不足。B/C 更差就回 A 或旧版；保留旧数据。
   - 如策略脚本被 PowerShell 拒绝，不修改长期执行策略；用 `$env:NETHERDESK_OFFICE_RELAY_KBPS='8000'; $env:NETHERDESK_OFFICE_TRACE='1'; .\crossdesk.exe`，结束后删除这两个当前 PowerShell 环境变量（或直接关闭窗口）。
3. 发送端本地日志在实验目录 `logs/minirtc.log`（旧版已确认 logs 目录；若为空，检查是否正在由其它服务实例提供会话）。A/B 结束后本地只读筛选：
   
```powershell
Select-String -LiteralPath .\logs\minirtc.log -Pattern 'Selected ICE path:','Selected local TURN transport:','Traversal using','NetherDesk office trace:','Video recovery degraded','Video recovery activity' | Select-Object -Last 60 | ForEach-Object Line
```

新的 trace 每5s 有活动时记录 route=relay状态(1为TURN、0为P2P、-1未知)、总视频 cap、GCC 估计、媒体/FEC/RTX 分配、编码 1s 输出、BWE RTT/丢包估计、源/目标大小、准入率、编码任务排队 p95（未就绪=-1）、编码/本地完整发送计数（非对端收到）、编码完成到末包本地发送的数量/总耗时/最大值、队列快照、准入拒绝/跳过和本地丢弃计数。没有新的遥测服务、内容、身份、凭证或原始输入。记录非客户端解码、显示额外等待，也不是端到端延时分位数。上游的丢包/FIR 恢复日志可能仅在接收端出现；Android 默认关闭 MiniRTC 日志，本轮没有改变其隐私设置，也不伪造接收端数据。

若需要核对实际**本机 TURN 服务器**，启动参数加 `-TraceEndpoint`，使本机日志多记录 `NetherDesk local TURN endpoint (private)`，由 [libnice 的本地中继候选 API](https://libnice.freedesktop.org/libnice/NiceCandidate.html) 取得。不要把它当成远端 TURN、实际分配出口或完整物理路径；无本机分配时无此行。只在本机看，分享前删去地址和所有非白名单日志。不要扫描服务、凭据或 UU 节点。

## 构建/验证

```sh
python netherdesk/bootstrap.py ../NetherDesk-office-source --keyboard-redirection --wan-office
c++ -std=c++17 -O2 -Wall -Wextra -Werror netherdesk/tests/office_relay.cpp -o office-test
./office-test
```

两种独立 MiniRTC 补丁 `--wan-experiment` 与 `--wan-office` 不混用。补丁只随本分支构建，默认关闭。原 Windows portable 构建仍使用上游固定版本 x64、AMD AMF/WMF/NVIDIA 硬编；第一启动修复照旧。复用上次 APK 不打新包，键盘功能不受影响。单元测试只验证实际代码的解析、限制合并、路径门控、准入保护及边界；没有 WAN、AMD AMF/MediaCodec、UU 动态实网和真实帧延时测试，不能从这些单测声称 RTT 或显示延时下降。
