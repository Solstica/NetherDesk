# NetherDesk 独立只读旧档案迁移工具（本次工作站开发版）
基于经过实际普通用户验证的 V2 私有档案复制原语（源提交 b0795826e7789ed38af0ca3a21ae661580d01474）。本工具只支持：
- 旧 Windows 集成版 7dfebd4f2d5858b5855be2b49f6c8905a7438f5d，CrossDesk.exe SHA256 f0022aba4cfb5e987ad5d708458ca496610f25e5eabcf8e22fdb9223944abfa9。
- 新工作站版 54df09ba1c475e9a6c9e5727cce8eff84e0f27a2，CrossDesk.exe SHA256 41722ad9a2aa6ad2f0a8f2edb0e5f79488dbd1e8e7af35c864d967668e804c1e。

只有确认可以本机恢复或有可靠备用远程连接时再正常关闭旧 NetherDesk。扫描下载的 ZIP、解压后的文件和迁移工具；如 Defender/应用控制阻止，停止，不关闭保护、不添加排除项、不更改执行策略，不提升管理员权限。

1. 保留旧目录 `C:\Users\admin\Downloads\NetherDesk-win-x64-integrated-dev` 及完整 data，**不要再用资源管理器复制或剪切 data**。
2. 将新 Windows ZIP 解压至同一普通用户本地 NTFS 目录 `C:\Users\admin\Downloads\NetherDesk-workstation`，确保其中有新的 CrossDesk.exe 且**从未启动、没有 data 目录**。不要解压覆盖旧目录。若新目录已初始化 data，请保留并换另一个全新目录，不要删除或覆盖。
3. 双击 Copy-NetherDeskProfile.exe，确认显示的旧/新路径无误，输入 Y 后回车。不同路径可用普通命令提示符：
```
Copy-NetherDeskProfile.exe --source "C:\path\to\old" --destination "C:\path\to\new" --apply
```
4. 仅在显示 SUCCESS 后启动新目录里的 NetherDesk-Modes.exe，默认选 1 Baseline、Trace N；确认有备用连接且旧进程已关闭。保留旧目录和完整 data 作为回退，核对可信设备列表。Android 新 APK 是独立应用，须为它新增可信设备；不移除旧设备。

只读取旧版当前用户保护的 data 和两份固定 EXE，不向网络发送任何数据；新目录先作同长度独占私有暂存，逐文件比较 SHA256，再无覆盖地激活新 data。只接受当前用户所有、无额外授权、无重解析点/硬链接/备用流的源目录；继承自私有根且严格当前用户访问的普通条目可读。源 EXE、数据、ACL 无修改、无重命名，不伪造身份或重建信任。已有 data、路径冲突、运行进程、已有服务或校验失败均停止。未验证的真实设备数据不强行恢复；REFUSED/STOP 时保留原目录和暂存，只报告状态，不公开数据/凭据。
