# NetherDesk 开发测试包使用方法

目前这是 CrossDesk 派生的实验代码，不是官方已签名产品，也不是宣称速度已经提高的正式发布。源码：[Solstica/NetherDesk](https://github.com/Solstica/NetherDesk)。如果 [GitHub Actions](https://github.com/Solstica/NetherDesk/actions/workflows/build-dev.yml) 的工作流尚未成功完成，就没有本项目的可安装包。

## 先安全安装测试包

- Windows x64：将 `NetherDesk-win-x64-dev.zip` 解压到新的独立可写目录，保留所有文件，原 CrossDesk 配置不迁移。此为便携版，使用 EXE 旁的 `data`、`logs`；不装后台服务，不启用无人值守或虚拟驱动。程序可执行文件沿用 `CrossDesk.exe` 名称，未使用 CrossDesk 官方签名；不要绕过组织的安全策略。
- Android arm64（Android 8+）：测试 APK 用构建机的临时 Debug 签名，仍使用 `cn.crossdesk.mobile` 包名。不要覆盖原版或为了试用卸载已有 CrossDesk；优先使用无原版的测试设备。不同构建的调试证书可能不同，不能当作正式更新。保留原包和历史数据。
- 核对 artifact 中的 `SHA256SUMS.txt` 及 `NETHERDESK-SOURCE.json`。Windows ZIP 和 Android APK 中亦保存对应源码地址。仅在自己的设备/明确授权设备使用，绝不直接把 Windows 的监听端口转发到公网。只有真实构建校验通过的 artifact 方可作为本次测试输入。

## 同一局域网，先验证输入和画面

1. Windows 启动便携程序，检查设置中的「仅 IP 直连」「仅允许可信设备」。将电脑和平板接入同一可信网络，通过设置中的可信设备管理交换平板配对信息、人工核对指纹。若 Windows 防火墙提示，仅选择可信私网且限制来源；勿开公网。
2. Android 打开客户端，输入主机确认的私网 IP 和端口、直连密码。使用 [P0 验收清单](ACCEPTANCE.md)，打开宿主机本地 `host-check.html`，分别验证实体 USB/蓝牙鼠标、`Ctrl+Alt+Enter` 捕获、左中右键、拖动、实体键盘与远端 IME、虚拟键鼠、DPI。
3. 打开会话画面设置，统一为双方支持的分辨率和帧率，从 1920×1080、60 fps 起步。记录实际编码与解码器、实际帧率、码率、延迟、丢包及路线。不要先把码率/帧率全部拉满。

## 在同一台电脑做跨网 A/B，不用先买服务器

若现有可信自托管信令或 VPN 可用，就先按 [SELF_HOSTING.md](https://github.com/kunkundi/crossdesk/blob/dce3da1202d1b7a7cd68019a5dc8374b789489c8/docs/SELF_HOSTING.md) 配置（显式同意切换 ID 模式、校验证书，不开放主机 IP 端口）。平板切换另一个网络后确认会话的连接方式。无法核实底层 VPN 路径时，记录为 vpn/unknown，不计入 P2P 结论。无可用跨网服务时记录“未测”，同网仍能完成。

实验只改 Windows 端。A 与 B 运行的是同一个开发 EXE：

```powershell
# A：普通版准入规则。先结束该测试程序的上一轮进程。
Remove-Item Env:NETHERDESK_WAN_QUEUE -ErrorAction SilentlyContinue
.\CrossDesk.exe
```

退出并确认该测试程序已结束，再启动 B：

```powershell
$env:NETHERDESK_WAN_QUEUE = 'interactive'
.\CrossDesk.exe
```

此开关只在已识别非 LAN、高帧率连续画面且有拥塞时启用，普通同网可能没有差别。保持账号、设备、分辨率、流场景、码率/适配策略、网络和视频编码一致。执行 A-B-B-A 每组至少 60 秒，然后以同条件测 UU。打开 `host-check.html` 测点击到变色并用同一个高速相机拍摄手指操作与远端屏幕；不要用 ping 冒充端到端。记录 P95 帧间隔和长停顿及可读性。具体 CSV 和统计见 [验收清单](https://github.com/Solstica/NetherDesk/blob/main/netherdesk/ACCEPTANCE.md)，原理见 [网络实验](https://github.com/Solstica/NetherDesk/blob/main/netherdesk/TRANSPORT.md)。

Windows 退出后删除该次会话用的临时环境变量。Android Debug 签名不属于长期发行密钥；原厂安装包、工作资料和证书保持原样。禁止将密码、配对信息或真实 IP 提交到公开仓库。
