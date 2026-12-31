# ESP32-S3 引闪器界面

运行在 TK018F3716 的 ESP32-S3 版本，沿用 RF Hotshoe 的界面、字库、灯型和档位规则。240 × 320 的逻辑界面映射到 240 × 284 的可视区，显示和触摸共用坐标映射。启动时初始化面板，随后按参考例程的 18 行窗口顺序，通过 2 MHz QSPI 刷新全部 320 行显存，空闲时定期重送当前帧。

开机先显示「牛牛引闪」插画约 1.2 秒，再进入首页。替换 [插画源图](assets/boot_splash.png) 后，在本目录用安装了 Pillow 的 Python 执行 `python tools/pack_splash.py`，然后重新编译。固件直接从 Flash 读取生成的 RGB565 像素。

| 操作 | 入口 |
| --- | --- |
| A–F、功率、灯型、手动/关闭 | 首页分组卡片。旋钮在首页选组，按下进入，调档后按下确认 |
| 无线频道与 ID | 首页 CH 和 ID。旋钮调整草稿，按下确认 |
| 试闪 | 首页选择全部或指定组，再点「试闪」。独立试闪按键走同一逻辑 |
| TTL 和 Multi | 使用现有射频后端能力。TTL 是固定档位，Multi 只对支持的灯型和组放行 |
| 连拍 | 设定次数与间隔，点击开始或停止 |
| 设置 | 触发序列、热靴开关、同步间隔、系统电压、按键防误触锁、刷新射频状态 |
| 快速切组 | 分组详情点左上角组名，按 A 到 F 循环；旋钮调当前组，按下确认 |
| 布光预设 | 设置 → 布光。选 P1–P6，连续点两次「保存」存入当前 A–F 模式、功率、灯型及 Multi 参数。点「载入」会恢复并下发 |
| M 档光比锁 | 设置 → 布光，点 ±1 EV。各手动组同幅度变化；任一手动组超限时整次拒绝 |
| 造型灯和变焦 | 设置 → 布光 → 灯光。点组名选择 A–F，可发送造型灯开关、1–10 亮度和 20–200 mm 变焦。不同灯型的接收能力不同，远程变焦需灯端开启自动变焦。界面回执表示命令已排队 |
| 防误触 | 首页长按旋钮切换操控锁。锁定只限制本机操作，热靴是否工作由独立的热靴设置决定 |

S3 以 C3 回读状态为准。串口未连接时可操作界面和浏览分组，写设置与试闪需要 C3 在线。试闪状态显示本次所选组，以及「C3 已接收」「C3 已发射」或失败状态。发射结果来自 C3 当前次试闪的专用计数，不包含相机热靴或连拍计数。灯端是否实际闪光仍需观察。布光预设、光比联调及试闪结果需要同步升级 C3 射频固件。

## 构建和接线

本机使用 ESP-IDF 6.0.1，在此目录运行：

```powershell
idf.py -D S3_UART_FIXTURE=OFF build
idf.py -D S3_UART_FIXTURE=OFF -p COM20 app-flash
```

新板首次写入需要 `flash` 同时写入引导程序和分区表。已经写有兼容 factory 分区的台架板可只写应用。调试走 S3 原生 USB Serial/JTAG。

显示 CS/SCK/D1/D0/D2/D3 分别用 GPIO11/12/13/14/15/16。触摸 SDA/SCL 用 GPIO1/2。旋钮 A/B/按压用 GPIO4/5/6，试闪键用 GPIO7。

## 外接 ESP32-C3 射频模块

S3 通过 UART 发送分组、功率和试闪命令，C3 运行 [rf_hotshoe](../rf_hotshoe/README.md) 并通过自己的 2.4 GHz 射频发出 Godox X 信号。通用 C3 开发板使用下方的射频模块构建，编程口与通信串口分开。

| S3 UART1 | 通用 C3 UART1 | 作用 |
| --- | --- | --- |
| GPIO17（TX） | GPIO4（RX） | S3 发命令 |
| GPIO18（RX） | GPIO5（TX） | C3 回传状态 |
| GND | GND | 两板共地 |

UART 使用 3.3 V 电平、115200 8N1。两块开发板各自 USB 供电时，只接表里的三根线。已使用默认 UART0 固件的专用 C3 子板仍可使用 GPIO20（RX）和 GPIO21（TX）；先确认 RX 没有并接板载 USB 转串口桥的输出。

在 `rf_hotshoe` 目录构建通用 C3 版本，配置为 4 MB Flash。烧录前核对所用板子的容量与串口，首次刷入请用完整 `flash`。

```powershell
idf.py -B build/rf-module -D SDKCONFIG=build/rf-module/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.defaults.rf-module" build
$c3Port = 'COMx'  # 改成 C3 的串口
idf.py -B build/rf-module -p $c3Port flash
```

射频模块构建会跳过实战派的屏幕、扬声器和热靴 GPIO 初始化。试闪从 S3 发起。

接好后，S3 首页应从 `C3 OFFLINE` 切换到射频状态并显示 A–F 组。灯设为和 S3 一致的频道与无线 ID，选择启用的组，再点「试闪」。

现有射频移植支持 ESP32-C3。ESP32-C2（ESP8684）需要独立的射频后端移植，不能刷入本项目的 C3 固件；CC2500 使用另一套 SPI 硬件接口。

## 功能回归

`-D S3_UART_FIXTURE=ON` 临时构建板内串口回环。在 S3 上用 UART2 模拟 C3 的文本应答。UART1 和 UART2 使用 GPIO38/39，正式 TX/RX 引脚保持空闲。检查全部六组状态、组关闭、功率调整、超限拒绝、频道、ID、单组选择与试闪排队。出现 `UART FIXTURE PASS` 后用 `-D S3_UART_FIXTURE=OFF` 重新烧录正式版。

[单主控 CC2500 方案和 PCB](../hardware/s3-trigger/P1-CC2500.md)
