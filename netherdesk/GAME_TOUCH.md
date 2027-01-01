# NetherDesk 游戏触控（统一工作站开发版）

本版复用 CrossDesk 已有原生 GamePadView、编辑器、布局序列化、GameInput 以及现有认证远控键鼠协议。保留 Android 实体键盘接管、工作站控制和既有文件传输；不修改 Windows 主机、网路路由、配对限制、管理员输入权限或服务。本次统一 debug 包名 `cn.crossdesk.mobile.netherdeskworkgame`（独立游戏验证包名原为 `cn.crossdesk.mobile.netherdeskgametouch`），原已安装版本不卸载，不共享身份/签名，新包首次配对。

## 使用

1. 安装独立测试 APK，Windows 可信列表新增该 APK 自己的设备；以同一已认证正常桌面连接。
2. 会话悬浮球 → 更多/控制 → 游戏模式。默认首次进入 Minecraft (Java) 可用布局；已保存布局和选择不覆盖。
3. 游戏按键/编辑控件：打开布局名称，选 Minecraft(Java) 或 蔚蓝 Celeste，已有同名布局只切换、不覆盖。需要对布局重做时先复制为自定义名称，再手动删除预设并重新选择。
4. 点击 + 添加一个普通键或鼠标键；点控件选中、再次点击编辑键位或大小；拖动位置、双指缩放；编辑栏 ✓ 退出。摇杆有四个方向绑定、4/8 向设置和 10–50% 死区。支持多指持有与取消/退出清理；没有宏、连发、自动游戏、设备模拟驱动。初始布局位置为归一化单位，屏幕旋转时保留已保存布局。
5. Minecraft(Java) 建议键位：WASD、左右鼠标、Space 跳、Shift 潜行、Ctrl 疾跑、E 背包、F 副手、Esc 菜单；额外快捷键可自行绑定。Celeste 建议常见键盘布局：方向箭头、C 跳、X 冲刺、Z 攀附、Esc 菜单。以自己的游戏实际键盘设置为准，不是游戏控制器驱动；镜头仍由既有远端相对鼠标支持决定。
6. 退出游戏模式/切普通界面时清理游戏键，保留原普通触控、虚拟键盘和实体键鼠。连接断开、失焦、取消、隐私暂停/远端安全桌面会清理或隐藏游戏输入；没有权限绕过，不发送 SAS 组合或安全桌面控制请求。

视觉是半透明白玻璃风格（无真实模糊、无视频截取、无独立渲染线程、无常驻动画）；使用现有 Android Canvas 圆形和局部触摸刷新，不承诺真机耗电或帧率提升。横竖屏留边并避让已知控制区，浮球/系统退出路径在游戏层之上。小屏或自定义拥挤位置可以编辑移动或缩小。已存在的应用权限与安全认证机制保持不变。

## 设计出处（未复制第三方代码或游戏素材）

- [Android 多触点生命周期和 pointer ID](https://developer.android.com/develop/ui/views/touch-and-input/gestures/multi)：保留每一指的首次目标，取消/丢失指针立即释放。
- [Android 硬件加速 Canvas](https://developer.android.com/topic/performance/views/hardware-accel-views)：复用圆形、描边和事件刷新。
- [RetroArch overlay 文档](https://github.com/libretro/docs/blob/master/docs/guides/libretro-overlays.md)：仅借鉴透明布局、任意键绑定的交互思路，不引入其代码、图片、配置文件或许可证新增依赖。
- [Minecraft 官方键盘快捷键](https://help.minecraft.net/hc/en-us/articles/360059148111)：Java 版普通键鼠；预设不声明兼容所有重映射和版本。

## 复现

```sh
python netherdesk/materialize_workstation.py source --platform android
python netherdesk/package_dev.py android-source --source source
cd source/apps/android
./gradlew --no-daemon -PcrossdeskVersionName=1.7.14-1 :app:assembleDebug
```

固定源码和仓库 CI 测试包括实际 native GameInput +普通键共享持有/释放，以及 native 布局预设、旧 JSON、编辑、旋转与不覆盖；纯 JVM 割据方向与 context gate；继续执行键盘、LAN、工作站、原生传输协议与 Android 正式 Java/资源、APK ABI/16KB 对齐/签名核验。调试签名不同会不能覆盖，请使用独立应用、保留旧版本。MatePad/HarmonyOS 真机游戏多指、布局可读性、运动与点击到画面时延仍必须实际体验，本测试不是硬件或游戏性能保证。

**不包含海量输入事件收集、按键日志、自动重复点击、第三方素材、额外联网或服务。** 仍使用现有认证远控的输入边沿。无后台键捕获新增权限；Android 原先的键盘接管实验只有用户明确授权才可用。
