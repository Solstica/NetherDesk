# 首版 Windows 空信任库修复

**已定位到首版自身故障。** 首次启动默认开启可信设备限制，但上游 TrustedDevices 要求限制开启时已有可信库，导致新安装无法创建初始身份及名单。日志出现 `Trusted device list is missing while restrictions are enabled`。这不是需要关闭防火墙或者降低安全性的理由。

## 确认适用

在 PowerShell 查询实际便携目录（以当前正在运行的 CrossDesk 为准，或直接使用已知目录）：

```powershell
$root = Split-Path (Get-Process CrossDesk | Select-Object -First 1).Path
$d = Join-Path $root 'data'
@('trusted-devices\devices.json','trusted-devices\identity.json','identity.json') | ForEach-Object {
  [pscustomobject]@{ File=$_; Exists=Test-Path (Join-Path $d $_) }
}
Select-String -Path (Join-Path $root 'logs\crossdesk.log') -Pattern 'Trusted device list is missing|Cannot load trusted devices'
```

只有上述三个文件全部不存在、日志确实报告首版空库故障、且 `data/trusted-devices` 是空目录时，才适用此工具。任何现有密钥、可信设备列表、未完成迁移、非空目录或链接路径都停止处理。勿尝试删除文件让它满足条件！

## 运行微型修复工具

1. 记住 `$root`；在任务栏/托盘退出 CrossDesk。不要结束其他用户进程或修改原配置。
2. 下载 [独立 Windows 修复工具的 Actions 工件](https://github.com/Solstica/NetherDesk/actions/workflows/build-trust-fix.yml)（成功后才有 EXE），把工具放到例如下载目录。不要下载未核验来源的同名文件。
3. 在 PowerShell 使用实际工具路径、实际旧便携目录，例如：

```powershell
& "$env:USERPROFILE\Downloads\NetherDesk-FirstRun-Repair.exe" --initialize-empty-trust $root
```

工具必须在旧主机完全退出后运行；并且应使用平常运行 CrossDesk 的同一 Windows 用户，不提升管理员权限。它直接使用 CrossDesk 原本的 C++ 私有存储、CSPRNG/Ed25519 身份初始化与 ACL 代码，生成一套从未存在过的本机配对身份和**空列表（拒绝全部控制端）**，然后用旧版要求已存在身份/名单的模式立即重新打开验证。它不修改 `config.ini`、不触碰 LAN 证书或密码、不授权任何设备、不打开端口。若停止/报错，不要删除或覆盖生成/已有文件；反馈错误文本即可。

4. 出现 SUCCESS 后重新启动旧 `CrossDesk.exe`，再打开可信设备管理；应不再是红字、按钮灰色。保持“仅允许可信设备”启用，把 Android 设置→本机配对信息复制并添加到电脑，核对指纹，再输入电脑实际 Wi-Fi IPv4:端口和 IP 直连密码。
5. 旧版将持续使用这套本机身份。正式首启修复版也会读它，不会因为升级重新生成已有身份。未安装新 Android 仍可先试旧 Android 配对；新 Android 诊断版并非必需。

新版源码的首次初始化由持久一次性标记保护：只有新 profile 初始化或上游能安全继续的首次创建阶段才允许空库创建，保持认证策略开启；完成后原子清除标记，旧的缺失/异常信任库仍然拒绝自动放宽。实际 Windows 设备的启动/配对结果须以用户复测为准。
