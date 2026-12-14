# 神牛 X5 固件和 ESP32-C3 接入

神牛官方发布了 iT32 V1.18。官方升级说明要求把 X5 装到已关机的 iT32 上，再开机由 iT32 自动更新 X5。已经下载官方 ZIP 并校验其中的标准版 `iT32_V1.18.bin`。G3 容器内有 921,600 字节的有效载荷，按 Godox Firmware Lab 的布局验证并提取到 7 份 X5 Cortex-M0 子镜像，每份都核对了 Thumb 复位向量和原厂射频同步字函数的字节。 [官方发布与下载](https://www.godox.com/product-e/iT32-X5.html) · [官方升级说明](https://www.godox.com/firmware-flash) · [Godox Firmware Lab 的 X5 布局](https://github.com/shengmojiaogexing/godox-firmware-lab/blob/6b198869b253531af004b0c324728bce143264d4/keypatch/devices/it32.py)

标准版容器 SHA-256 为 `34667d1b2b9dabad7b368cd8c711ad56520b327eddf34e76273cef9985705dc2`。7 个起始偏移为 `0x0A0000`、`0x0A8000`、`0x0B0000`、`0x0B8000`、`0x0C1000`、`0x0CB000`、`0x0D3000`，均从 G3 有效载荷起算，子镜像装载基址为 `0x08002000`。X5 不同卡口型号需要按实物对应到子镜像。

## 实战派 ESP32-C3 的接线预留

| 接入目标 | C3 端 | 所需条件 |
| --- | --- | --- |
| 从 X5 取得一次同步事件 | **IO18 与 GND** | 在实物上确认同步信号后，由光耦或开漏逻辑向 IO18 提供下降沿。S3 并用时两端都应能释放该线。 |
| 双向读取或设置 X5 | **IO18 作 RX、IO19 作 TX** 是可复用方案 | 仅在确认磁吸接口为兼容 UART 后采用，使用 CH343P 下载调试并把这两脚切换到 UART1。现有 GPIO40 同步线需要断开或换口。若实测为单线或带时钟总线，则按实测协议规划引脚和电平转换。 |
| 同时保留 S3 蓝牙和 X5 数字链路 | C3 的 **IO18** 继续接 S3 GPIO40 | 原型优先把 X5 数字接口接到 S3 的独立 GPIO。固定 PCB 可为同步、数据及方向控制预留独立接口。 |

立创实战派 C3 的多功能口引出 IO18/IO19，IO0/IO1 与触摸和音频器件共用，IO20/IO21 连板载串口桥。GPIO18/19 用作 GPIO 或 UART 时，下载应使用 CH343P。X5 磁吸触点的电源、接地、信号方向和电平需要在实际型号上测量。先找 GND 和供电脚，再在原厂 iT32 与 X5 吸合时被动采集开机、试闪和改频道的信号。 [立创接口原理图说明](https://openkits-wiki.easyeda.com/zh-hans/szpi-esp32c3/beginner/preparatory-work.html) · [ESP32-C3 引脚资料](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c3/api-guides/jtag-debugging/configure-builtin-jtag.html)

如果目标是让 C3 **无线接收** X5 发出的神牛 X 指令，接入点是无线接收端。X5 可在分离状态发射 2.4 GHz 神牛 X 信号，当前 C3 工程实现的是内置射频直发，接收与解码需要独立验证。 [神牛 iT32 与 X5 产品说明](https://www.godox.com/product-e/iT32-X5.html)


配套：[三种硬件形态](../rf_hotshoe/docs/three-product-forms.md)、[Android App](../android_app/README.md)、[S3 BLE 桥](../ble_bridge/README.md)。
