# 开发构建记录：2026-12-30

[首次 CI 运行 #1](https://github.com/Solstica/NetherDesk/actions/runs/52719823937) 已完成，两个 job 都是 Success。构建对应 [9c8bd0ae9fe5dfbb038b034157d92661c523c2af](https://github.com/Solstica/NetherDesk/tree/9c8bd0ae9fe5dfbb038b034157d92661c523c2af)，CrossDesk dce3da1202d1b7a7cd68019a5dc8374b789489c8、MiniRTC 6b7ea04c2f2de679970b514b7fea739253d271d6。标准 Windows/Ubuntu 托管 runner；没有生产签名、发布 Release、部署中继或开放公网端口。

## 实际工件

|平台|文件|字节|SHA-256|
|---|---|---:|---|
|Windows x64 便携|NetherDesk-win-x64-dev.zip|31990076|`afc2c687e394c04cb875b23e318e2cf33e50eaecdf043601939f8d48a7867f82`|
|Android arm64|NetherDesk-android-arm64-dev.apk|31124463|`831ca00f48c83a0d7116f49398187662080f5e7c89be92e8212c2437bf574532`|

从对应运行页的 Artifacts 下载。GitHub 的 artifact 外层还有 ZIP（Windows 31,892,293 bytes、SHA256 `43faba98a18dc222b610e3d69eb2039ecc0604ff0165a30e3fd3029f289a8514`；Android 13,959,136 bytes、SHA256 `637fb98ffeac47ef472d4f548c117f2f01ea46b5dffe65b00f03d95d55889c63`）。工件有效期到 2027-01-13 附近，之后通过同一工作流重新编译；这不是长期官方签名发行。APK 调试证书可能变化，不用于覆盖原版。

## 已验证的内容

- Windows：CI 正常完成带 NVCodec（CUDA 12.6.3 SDK）、AMF（固定 v1.4.35）与 WMF 路径的 x64 Release 便携构建；上游打包器通过架构、必需 DLL、签名驱动文件的 hash 核验。下载后独立核对外层和内层 SHA、22 个内包条目、全部 7 个顶层 EXE/DLL 的 x64 PE、6 个虚拟显示驱动组成文件固定 SHA、源码信息与许可证。主程序/运行库二进制包含 `NETHERDESK_WAN_QUEUE` 开关字面量，证明实验源码确已编进工件。未启动程序或安装驱动。
- Android：固定 Android SDK Platform 36.1、Build Tools 36.0.0、NDK 28.2.13676358、JDK 17、Xmake 3.1.1。CI 成功执行 Debug APK 编译、APK 架构/对齐/包版本、`apksigner verify` 以及原生控制协议和视频管线测试。下载后另验 ZIP/APK SHA、唯一 ARM64 ELF 库、ELF/ZIP 16 KB 对齐、隐私声明、源码 metadata，以及 APK 内外的固定 NetherDesk 源码地址一致。
- C++ 发送准入合成回放及统计脚本仍通过。详见 [TRANSPORT.md](TRANSPORT.md)。

**尚未实测**：Windows/Android 真机安装后连接，GPU 实际编码选择，实体键鼠/DPI 系统级验收，LAN/P2P/TURN 的端到端延迟、画质和 UU 对比。构建成功不代表传输实验已改善真实设备性能。使用方法见 [TRY_DEV.md](TRY_DEV.md)，先同网、再已有跨网路线，不必先租服务器。