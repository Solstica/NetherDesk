# 首次配对失败修复记录

故障根因：首版新 profile 先启用了可信设备限制，随后上游存储加载要求已有 devices.json，因此在从未创建身份/名单的便携首次启动中失败。Windows 实际使用者确认三份文件均不存在且日志精确命中 `Trusted device list is missing while restrictions are enabled`。通过独立修复小工具初始化后，用户确认同一手机热点已真实连接；这不是异网或超低延迟验证。

## 构建与下载校验

| 文件 | 来源 | Bytes | SHA-256 |
|---|---|---:|---|
| Windows x64 首次信任修复辅助 EXE | [CI 52731442959](https://github.com/Solstica/NetherDesk/actions/runs/52731442959), 74db0f26009dd54a25ddb358d3ebf983f9434377 | 4149760 | `6b158baf6c2543224333bea6b7cddb84c95e5c509c65bde6acf0eb98a4c298d7` |
| Windows x64 正式开发修正版便携 ZIP（解开 CI 外层后） | 同上，74db0f26009dd54a25ddb358d3ebf983f9434377 | 31990672 | `cc58d9c3c2b05cd0e18e3864b70c3777135f3efc149d68a2105509ce79b1db5e` |
| Android arm64 独立诊断 Debug APK | [CI 52730728184](https://github.com/Solstica/NetherDesk/actions/runs/52730728184), 0354fe747170829343e8374819c55a394a0a5b6d | 31137139 | `8f55062fb81a306e8dc57437ff0589a23b8cc0b43b82626f0db082e14557eb8f` |

两个运行中的三个 job 均 success。上述 ZIP 内所有程序文件完整、无已有用户资料；工件仅用于开发测试，不代表 CrossDesk 官方发行。CI 归档 SHA-256 另为辅助工具 ZIP `54352e90842c22f22e48c3290577cb41985932a81c843145ae18b7eed6a29f18`、Windows 修正版外层 ZIP `734802c69634476f000ec02ce722282e7db03e309783a6627acc4ca52279ad6f`、Android 外层 ZIP `3f4ae3573c89317d24f1a9d1584f5350f95c5e0381987c39256169f11ce05f6c`。

## 验证边界

- Linux 真正的上游 ConfigCenter、TrustedDevices、OpenSSL、private_file 连接回归：全新受限配置→持久一次性标记→正常首次创建→清除标记→重启仍同一签名身份；复现旧版失败；只在第一次明确恢复空存储时成功；第二次拒绝；已有身份而名单丢失继续拒绝。先前配置默认回归也通过。
- Windows helper：实际 Windows 托管 runner 使用私有 ACL fixture 运行程序，成功创建与受限模式重开；可信列表为空、配置 hash 不变，第二次执行拒绝，原 identity/list hash 不变。真实用户同热点连接成功。
- Windows 正式修正版：CI x64 CUDA/AMF/WMF 编译及打包完成；独立检查内外 SHA、7 个顶层 x64 PE、6 个上游驱动组成文件固定 SHA、源码元信息。实际二进制含新 `netherdesk_trust_setup_pending` 与此前的 `NETHERDESK_WAN_QUEUE` 开关。正式修正版尚未由用户重新安装；原版经小工具恢复已可用。
- Android 诊断：CI 完成19条 C++ 错误分类、Java 白名单/地址脱敏/提示测试、APK 原生控制/视频测试、arm64 和 16 KB ABI对齐、`cn.crossdesk.mobile.netherdeskdiag` 包名与签名验证。独立 APK SHA、DEX 中的新报告与本地 native 可信拒绝分支、源码 metadata 一致；独立 APK 并未在用户手机上测试剪贴板和远程连接。

## 保留现有用户身份的升级方式

旧版已恢复工作的设备暂不必升级。确需将 Windows 便携版升级为修正版，先完全退出旧 CrossDesk，再把新 ZIP 的**全部程序与依赖文件**解压覆盖原便携目录；保留原有 `data/`、`logs/` ，不要清空信任库、重新初始化身份或删除 LAN 证书/密码。解出的程序包本身不含用户 data/logs；不要把已成功配对的旧目录直接删除。旧修复助手不再重复运行。Android 诊断版为独立包名，不覆盖原应用的存储，需要单独配对；如果旧版正常可继续使用。

跨网验证见 [CROSS_NETWORK.md](CROSS_NETWORK.md)。已验证同热点，未声称异网 P2P/TURN 速度或 UU 性能优势。
