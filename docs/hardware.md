# 引闪方案与元器件

## 信号链

```text
板载触摸屏 / 手机网页
          │
   ESP32-C3 GPIO18
          │
  AQY212EH 光隔离干接点
          │  3.5 mm 同步输入
   Godox X2T  · SYNC = IN
          │  Godox X 2.4 GHz
       ┌──┴──┐
  AD200 Pro  V860 II
```

ESP32-C3 的 Wi-Fi 用于网页控制。神牛射频、频点和发射时序由 X2T 负责，兼容性可以先用 X2T 自身的 TEST 键独立验证。网页上 A/B 组只是配置参考，实物组别和输出功率设在 X2T 及灯体上。

## BOM

| 元件 | 数量 | 用途 |
| --- | ---: | --- |
| 立创实战派 ESP32-C3 | 1 | 主控、ST7789 屏、FT6336 触摸、本地 Wi-Fi |
| 神牛 X2T，型号说明书确认支持同步输入 | 1 | 神牛 X 射频发射。X2T-C 和 X2T-N 的说明书均有 `SYNC IN` |
| Panasonic AQY212EH，DIP-4，常开 PhotoMOS | 1 | 输出两脚为隔离的双向电子干接点 |
| 330 Ω 电阻 | 1 | PhotoMOS 输入 LED 限流，3.3 V 侧约 5–7 mA |
| 47 kΩ 电阻 | 1 | GPIO18 外部下拉 |
| SPST 拨动开关 | 1 | 断开 PhotoMOS 输入，便于刷机、上电和接线 |
| 3.5 mm 单声道 TS 插头或带线插头 | 1 | 接 X2T，同步触点先按下文确认 |
| 与板端匹配的 1.25 mm GH 5P 线束、洞洞板、外壳 | 各 1 | 从多功能扩展口引线。按原理图和丝印确认针序 |

## 接线

```text
ESP32-C3 侧
GPIO18 ── 330 Ω ── SPST ── AQY212EH 输入 1（阳极）
GND    ─────────────────── AQY212EH 输入 2（阴极）
GPIO18 ── 47 kΩ ────────── ESP32-C3 GND

X2T 侧
AQY212EH 输出 3 ────────── 3.5 mm TS Tip（信号）
AQY212EH 输出 4 ────────── 3.5 mm TS Sleeve（回路）
```

GPIO18 从板上的**多功能扩展口**引出。该脚同时具有原生 USB D− 功能，本工程用板载 Type-C 的 WCH 串口下载和输出日志。作为引闪输出时，多功能口只接上述电路。插好或拔掉 X2T 线前断开 SPST，上电后看到 `LOCKED` 再打开开关。PhotoMOS 输出侧只接同步回路，保持与 ESP32-C3 的电源及地隔离。按对应型号手册确认插孔及接点，用万用表确认插头 Tip/Sleeve 与线序；输入模式和干接点验证通过后才连接。闪灯外壳及内部高压部分保持封闭。

| 板载外设 | 本工程使用的管脚 |
| --- | --- |
| ST7789，240 × 320 竖屏 | SCLK 3、MOSI 5、CS 4、DC 6、背光 2（低电平开启） |
| FT6336 | I²C SDA 0、SCL 1，7 位地址 `0x38` |
| 引闪 | GPIO18，低电平打开干接点，高电平闭合 |
| 下载和日志 | 板载 Type-C 的 WCH USB 转串口 |
| 板载试闪提示音 | ES8311 共享 I²C 地址 `0x18`，I²S MCLK 10、BCLK 8、WS 12、数据输出 11、功放使能 13 |

## 联调顺序

1. 不连接自制电路，用 X2T 的 TEST 键验证两灯。X2T 的 `SYNC` 设为 `IN`，频道先用相同的一个空闲频道，`ID` 先设 `OFF`，以兼顾没有 ID 设置的早期 V860 II。AD200 Pro 设 X 无线接收、A 组，V860 II 设 **2.4 GHz 无线接收**、B 组。X2T 两组启用，设手动档先以低功率测试。A 组要用到 1/256 时，将 X2T 的 `STEP` 设为该机型支持的 1/256 档并看灯体是否正确接收。
2. 保持 X2T 插头未接，刷入固件。用示波器或逻辑分析仪检查 GPIO18 待机为低，按一次试闪只输出一个约 25 ms 的高脉冲。确认倒计时中锁定会取消输出。
3. 确认隔离输出待机断开，再接 X2T。先单组测试，再启用 A/B 两组。多次引闪时观察灯具回电及过热保护提示。

## 无 X2T 时用双同步线

使用两只 AQY212EH、两个 330 Ω 电阻、一只支持 2.5 V 栅压驱动的 N 沟道 MOSFET（如 AO3400A）、100 Ω 栅极串联电阻、47 kΩ 栅极下拉电阻和拨动开关。AD200 Pro 侧用 3.5 mm 同步插头，V860 II-F 手册标注 2.5 mm；其它后缀先核对对应机型的插孔。两只灯设为手动并分别调功率。

```text
板上 3.3 V ── SPST ─┬── 330 Ω ── PhotoMOS A 输入 1
                    └── 330 Ω ── PhotoMOS B 输入 1
两只 PhotoMOS 输入 2 ── MOSFET 漏极
GPIO18 ── 100 Ω ── MOSFET 栅极 ── 47 kΩ ── ESP32-C3 GND
MOSFET 源极 ─────────────────────────────── ESP32-C3 GND

PhotoMOS A 的 3/4 脚 ── AD200 Pro 同步插头 Tip/Sleeve
PhotoMOS B 的 3/4 脚 ── V860 II 同步插头 Tip/Sleeve
```

两路输出彼此隔离，分别核对插头线序以及同步端开路电压是否在 PhotoMOS 额定值以内。先断开灯具测空载导通，再逐只接灯验证。两只灯会收到同一个触发脉冲。用 `idf.py menuconfig` 启用 **Yinshanqi flash trigger → Display dual wired sync instead of the X2T radio bridge**，让控制界面显示直连配置。

## 资料

- [立创实战派 ESP32-C3 原理图](https://wiki.lckfb.com/zh-hans/szpi-esp32c3/open-source-hardware/open-source-hardware.html)
- [立创板载显示与触摸例程](https://wiki.lckfb.com/zh-hans/szpi-esp32c3/beginner/peripheral-routines.html)
- [神牛 X2T-N 手册](https://www.godox.com/static/upload/file/20220120/1642657900533194.pdf#page=19)及 [X2T-C 手册](https://www.godox.com/static/upload/file/20230628/1687944794584140.pdf#page=18)
- [神牛 AD200 Pro 同步接口](https://www.godox.com.cn/static/upload/file/20241209/1733723002536115.pdf#page=15)及 [V860 II-F 手册](https://godox.com.cn/static/upload/file/20230301/1677633851630776.pdf)
- [Panasonic AQY212EH 官方规格](https://industry.panasonic.com/ap/en/products/control/relay/photomos/number/aqy212eh)
