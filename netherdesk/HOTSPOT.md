# 手机热点连不上：NetherDesk 诊断版

原版 Windows x64 便携主机可继续使用，**不必换电脑端、不买服务器**。新 Android 诊断版的应用 ID 为 `cn.crossdesk.mobile.netherdeskdiag`，图标标题 NetherDesk Diagnostics。可与上次 Debug APK 和官方 CrossDesk 并存，不删除原版资料。新的应用存储代表新的配对身份，必须将这次手机的配对信息添加到电脑。所有真正的设备密码、证书和可信设备限制保持原来检查。

## 先区分三个阶段

1. **连接地址与监听**：在 Windows 的 Wi-Fi 网卡上找实际 IPv4，把电脑 IP 和界面显示的实际直连端口输入手机；不要输入手机热点网关、Radmin/Meta 等虚拟网卡地址。主机设置→常规→网络连接选择仅 IP 或双模式。默认 `52888`，被占用可能自动变化。
2. **可信身份**：即使手机输入电脑 IP 或密码，也没有把手机授权给电脑。手机设置→本机配对信息→复制配对信息；电脑设置→常规→隐私保护→管理可信设备→添加，将该手机配对信息粘贴到电脑并核对指纹。通过可信私下渠道转发，不分享任何密码/私钥。
3. **媒体 UDP**：TCP 协商完成不代表 UDP 远控媒体一定可达。新诊断码 `udp_negotiation_timeout` 说明 UDP 协商超时；`remote_closed` 只是远端关闭，并不独立证明是哪一项。

## Windows 检查（无需管理员，不改系统）

在程序开着时打开 PowerShell，执行：

```powershell
$p = Get-Process CrossDesk | Select-Object -ExpandProperty Id
Get-NetIPConfiguration | Where-Object IPv4DefaultGateway | Select-Object InterfaceAlias,@{N='IPv4';E={$_.IPv4Address.IPAddress}},@{N='Gateway';E={$_.IPv4DefaultGateway.NextHop}}
Get-NetConnectionProfile | Select-Object InterfaceAlias,NetworkCategory
Get-NetTCPConnection -State Listen | Where-Object {$_.OwningProcess -in $p} | Select-Object LocalAddress,LocalPort
```

对于默认监听所有接口，`::` 由该版本的监听器明确设置为双栈：代码在 IPv6 通配模式使用 `v6_only(false)`；不能直接将它判定为只监听 IPv6。

可以在电脑本机检查实际 WLAN 地址的 TCP 端口（换成自己地址与实际端口）：

```powershell
Test-NetConnection 10.0.0.10 -Port 52888 | Select-Object RemoteAddress,RemotePort,TcpTestSucceeded
```

本机成功只证明本机可连接，**不能证明手机到电脑的路径**。Ping 亦不能证明 TCP/TLS/UDP。

若连接仍超时，查看 Windows 防火墙是否允许**实际便携 EXE** 在当前可信热点的入站。网络 Profile 为 Public 不等于一定被阻挡，但默认规则可能限制入站。不要关闭防火墙，不要将远控端口映射到公网。若谨慎为自己的手机测试临时放行，规则应限制 EXE、WLAN、实际本地/远端 IP 和端口；UDP 端口动态，仅在明确 UDP 协商超时时按应用和两端地址限定 UDP 规则。结束后删除临时规则。手机自己作为热点宿主连客户端的局域网路径不同于两台终端连接同一普通 Wi-Fi；部分厂商限制访问。可换普通路由器或第三台热点做对照。

## 新 APK 的本地错误报告

连接错误对话框会显示只包含白名单码、指定端口、地址类型、耗时、传输是否曾 ready、系统默认网络类型的报告，不包含 IP、域名、密码、配对 JSON、指纹、SSID、原始日志或服务器 ID。系统默认网络（例如 cellular）不代表热点 TCP 的实际接口。点击复制后对话框不关闭；若系统剪贴板不允许写入，仍可长按报告选择文字。

- `trust_required`：电脑传回已验证身份不在可信列表的明确通知。
- `tcp_unreachable` / `tcp_or_tls_failed`：TCP 或 TLS 握手未完成，不能仅凭此认定防火墙。
- `udp_negotiation_timeout`：UDP 协商超时。
- `remote_closed`：远端关闭，仍需看可信设备及主机状态。
- `unknown`：当前证据不能分类；不会为了看起来有结论而猜测。

上旧版复制最近故障时查询的是信令故障文件，纯 IP 无该文件便返回空，误报成剪贴板复制失败。新版本独立生成直连报告，只有实际剪贴板操作异常才提示手动选择。设备级 PIN/指纹变化提醒仍保留，协议没有放宽任何鉴权。

## 纯本机回归

```sh
python netherdesk/bootstrap.py ../NetherDesk-diag --lan-diagnostics
c++ -std=c++17 -Wall -Wextra -Werror -I../NetherDesk-diag/libs/controller/include netherdesk/tests/lan_failure.cpp -o lan-failure
./lan-failure
javac -d /tmp/nd_lan_test ../NetherDesk-diag/apps/android/app/src/main/java/cn/crossdesk/mobile/LanFailureDiagnostics.java netherdesk/tests/LanFailureDiagnosticsTest.java
java -cp /tmp/nd_lan_test cn.crossdesk.mobile.LanFailureDiagnosticsTest
```

新 APK 通过独立 [Android 诊断构建工作流](https://github.com/Solstica/NetherDesk/actions/workflows/build-lan-diagnostics.yml) 生成人工测试工件，保持原 Windows 构建不动。真实热点设备上的 TCP/UDP 连通、系统剪贴板和远程输入仍需用户测试，CI 不冒充实机。
