# 无线试闪 / 手机拍照引闪（Android）

一个很小的原生 Java Android 应用，包名 `com.yinshanqi.remote`，minSdk 31 / targetSdk 35。两个功能：

1. **无线试闪**：连接已有的 ESP32-S3 **Yinshanqi BLE** 桥，写 `FIRE`；S3 用 GPIO40 拉低 5 ms，C3 的 GPIO18 按当前组/功率发神牛 2.4G。
2. **手机拍照联动**：App 自带 Camera2 后置相机，固定 1/5 s 曝光；在 `onCaptureStarted` 拿到曝光开始时间后约 40 ms 发 `FIRE`，照片保存到 `Pictures/Yinshanqi`。

预编译包：[`out/Yinshanqi.apk`](out/Yinshanqi.apk)（约 32 KB，debug 签名）

## BLE 桥协议

| 对象 | 值 |
| --- | --- |
| 广播名 | `Yinshanqi BLE` |
| 服务 | `0f0839b4-6c9a-41c8-a880-5999f22c71d0` |
| 试闪特征 | `0f0839b4-6c9a-41c8-a880-5999f22c71d1` |
| 写入 | 加密、带响应，`FIRE`（4 字节 ASCII） |
| 读取 | `READY` / `LINE_LOW` |
| 脉冲 | 5 ms 低脉冲 |
| 冷却 | 300 ms |

- S3 桥在 `../ble_bridge`；App 的服务/特征/字节与它完全一致。
- 第一次写入需要蓝牙加密配对。App 在写入返回 `GATT_INSUFFICIENT_AUTHENTICATION`/`GATT_INSUFFICIENT_ENCRYPTION` 时会发起系统配对，配对完成后自动重试；最长等 30 秒。
- 写入成功后 `verified=true`；进入相机页前必须先成功试闪一次，确保配对和链路都正常。
- C3 上当前启用的组、功率、ID 在 **C3 屏幕** 设置；BLE 桥只接受 `FIRE`，没有分组/功率/ID/提示音命令。
- S3 桥一次只连一个客户端；网页 `ble_bridge/web` 连着时，App 扫不到/连不上，先断开网页。

## 手机相机时序

```text
点“拍照并引闪”
  → Camera2 capture 请求（后置，1/5 s 曝光，ISO 取预览值且 ≤400，关闭手机闪光灯）
  → onCaptureStarted（曝光开始时间戳）
  → +40 ms → BLE FIRE
  → S3 5 ms 脉冲 → C3 GPIO18 → C3 SDR / X5 → 灯阵
  → 200 ms 曝光结束 → JPEG 存入 Pictures/Yinshanqi
```

- 固定曝光 `SENSOR_EXPOSURE_TIME = 200 ms`、`SENSOR_FRAME_DURATION = 200 ms`；选支持 `MANUAL_SENSOR`、后置、曝光范围包含 1/5 s 的镜头。
- 曝光开始后超过 140 ms 的试闪会被跳过（避免照片拍完才闪）；BLE 写入 + S3 5 ms + C3 触发 + 2.4G 必须在剩余时间内完成。
- 手机电子滚动快门：1/5 s 曝光比读出时间长，40 ms 时所有行都在积分；闪光很短，负责冻结运动。环境光在 1/5 s 内会贡献背景，暗环境/低 ISO/ND 镜更好。
- 没有 TTL/HSS：手机没有 Nikon iTTL/FP；灯阵手动功率。不是高速抓拍方案。
- 照片保存用 MediaStore，不需要存储权限；Android 10+ 存入 `Pictures/Yinshanqi`。

### 为什么 App 自带相机，而不是监听系统相机

Android 不允许后台 App 读取其他相机 App 的快门时刻。可靠做法是 App 自己开相机，用 `onCaptureStarted` 拿到真实曝光开始时间，再引闪。系统相机 + 无障碍点快门也可以做，但需要悬浮窗/无障碍/快门坐标校准，系统相机 UI 一变就失效；监听快门声音也有延迟和后台限制。当前 App 采用自带 Camera2 相机，保证时序可控。

## 界面

- **无线试闪**：连接蓝牙、试闪、拍照联动；提示“频道、分组和档位在 C3 上设置”。
- **拍照联动**：相机预览、`拍照并引闪`、返回试闪；状态显示“已连接·同步线就绪”“正在发送·系统询问时请完成配对”等。

## 权限

| 权限 | 用途 |
| --- | --- |
| `BLUETOOTH_SCAN` | 扫描 S3 桥（`neverForLocation`） |
| `BLUETOOTH_CONNECT` | 连接、配对、写入 |
| `CAMERA` | 自带后置相机 |

minSdk 31（Android 12）及以上；不需要位置、存储、悬浮窗、无障碍。

## 构建

`build.sh` 是纯命令行构建，不依赖 Gradle/Android Studio；需要 Android SDK **Platform 35** 和 **Build Tools 35.0.0**。

```sh
cd android_app
./build.sh
```

- 默认使用本目录 `.sdk`（如果存在）；否则用 `ANDROID_SDK_ROOT` / `ANDROID_HOME`。
- 需要 JDK（`javac --release 8` 可用；本机 JDK 17）。
- 输出：`build/Yinshanqi.apk`；调试签名在 `.signing/local-debug.jks`，首次运行自动生成。
- 安装：

```sh
adb install -r android_app/out/Yinshanqi.apk
```

## 代码结构

| 文件 | 内容 |
| --- | --- |
| `src/main/java/com/yinshanqi/remote/FlashBridge.java` | BLE 扫描/连接/服务发现/读状态/加密写 `FIRE`；配对失败自动 `createBond` 并轮询重试；350 ms 限速 |
| `src/main/java/com/yinshanqi/remote/PhotoCamera.java` | Camera2 后置相机；1/5 s 手动曝光；`onCaptureStarted` 时间戳；40 ms 闪光调度；JPEG 保存 |
| `src/main/java/com/yinshanqi/remote/MainActivity.java` | 原生 UI、权限、试闪页/相机页切换、时序编排 |
| `src/main/AndroidManifest.xml` | 权限、Activity、相机 feature |
| `build.sh` | aapt2/javac/d8/apksigner 命令行构建 |

## 已知限制

- BLE 桥只发 `FIRE`；分组/功率/ID/提示音在 C3 屏幕或 PC 串口设置。
- 必须先在试闪页成功试闪一次（配对并验证），才能进相机；配对失败/拒绝后不会自动再连。
- 固定 1/5 s 曝光和 40 ms 闪光延迟，UI 不调曝光/ISO/延时；部分机型若后置相机不支持 `MANUAL_SENSOR` 或 1/5 s，会提示无法使用。
- BLE 写入和配对有时间抖动；若 1/5 s 内来不及，App 会跳过本张引闪。
- BLE 桥与 C3 的 2.4G SDR 不能同时放在同一块 C3 上；手机无线链路是独立的 S3 桥。
- 没有 TTL/HSS；手机场景只能手动功率。
- 形态 1（C3 作为 X5 屏幕）的 X5 磁吸协议还在实测；当前 App 的 BLE 协议保持不变，未来把 BLE 服务搬到 C3/X5 时无需改相机逻辑。

## 相关

- [三种硬件形态](../rf_hotshoe/docs/three-product-forms.md)
- [S3 BLE 桥](../ble_bridge/README.md)
- [X5 固件与 C3 接入](../docs/godox-x5.md)
- [C3 产品固件](../rf_hotshoe/README.md)
