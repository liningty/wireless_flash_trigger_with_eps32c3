# 牛牛引闪

<img src="s3_trigger/assets/boot_splash.png" alt="牛牛引闪项目 Logo" width="240">

[ESP32-S3 显示与操控固件](s3_trigger/README.md)通过串口控制 ESP32-C3 射频模块。

CH14、ID OFF 的 `0xBC` 调光和波形试验见 [直发实验](rf_ch14_lab/README.md)，各型号规格、固件来源和实测记录见 [灯具兼容性](docs/godox-compatibility.md)。可导入嘉立创 EDA 的原理图和固定板方案见 [Rev A 集成设计](hardware/INTEGRATION.md)。

## 当前方案：直接射频 + 尼康热靴同步

[`rf_hotshoe/`](rf_hotshoe/README.md) 是 2026-12 的新产品版固件，替代下面的 X2T 干接点方案：

- **屏幕开机即亮**：先初始化 ST7789 和背光，再初始化射频；修复上一版 `rf_ch14_lab` 刷完后屏幕默认不亮的问题。
- **直接发神牛射频**：ESP32-C3 的私有 PHY 在 CH14 发射，支持 A–F 六组；每组可设手动、TTL（仅 A–C）、关闭。当前 A=V860 II、B=AD200 Pro II，ID OFF；不再需要 X2T。
- **尼康热靴同步**：热靴中央触点经 PC817 光耦接 GPIO18；触发帧常驻射频 SRAM，相机快门到射频触发约 0.2–0.4 ms。
- **单屏触摸 UI**：A–F 滑动分组、分组灯型、AD200 Pro II Multi、单组与全部试闪、连拍、频道、热靴开关和亮度。控制配置保存在开发板 Flash。 [操作说明](rf_hotshoe/README.md) · [UI 规划与截图](rf_hotshoe/docs/ui-design.md)
- **热靴接线与安全事项**：[尼康热靴接线](rf_hotshoe/docs/wiring-nikon-hotshoe.md)。
- **安卓 App**：[`android_app`](android_app/README.md) —— BLE 无线试闪 + 自带 Camera2 相机的手机快门联动。
- **三种硬件形态**：[X5 屏幕 / 独立尼康热靴 / 手机相机联动](rf_hotshoe/docs/three-product-forms.md)。

```sh
cd rf_hotshoe
# 首次刷入同时写 2 MB 分区表；之后只改应用可只用 app-flash
idf.py -p /dev/cu.wchusbserial57930077641 -b 460800 partition-table-flash app-flash
```

下面保留旧版 X2T 干接点 + Wi-Fi 网页面板的说明，供对照和回退。

## ESP32-S3 蓝牙试闪

ESP32-S3 接收手机或电脑的 BLE 命令，通过 GPIO40 向 ESP32-C3 的 GPIO18 送出低电平同步脉冲。两块板共地，C3 根据当前分组配置用神牛 X 射频引闪。 [接线、烧录与操作](ble_bridge/README.md) · [X5 固件与接入方案](docs/godox-x5.md)

## 旧版：X2T 干接点 + Wi-Fi 网页面板

在立创实战派 ESP32-C3 的板载触摸屏或手机网页上操作。默认方案由隔离干接点驱动神牛 X2T 的同步输入，再无线引闪神牛 AD200 Pro 和 V860 II。两盏灯可使用同一频道、分配给 A/B 两组，由 X2T 设置组别开关和手动功率。也可按硬件说明搭建双路隔离同步线，直接连接两盏灯。

- [硬件方案、BOM 和接线](docs/hardware.md)
- [中文网页面板](main/panel.html)可用浏览器直接打开，`file://` 下是交互预览。
- `main/trigger.c` 实现输出、倒计时、回电等待和自动锁定。
- `main/board_ui.c` 和 `main/board_view.c` 提供 240×320 中文触摸界面，驱动 ST7789 和 FT6336。
- `main/speaker.c` 在试闪脉冲发出时，通过板载 ES8311 和扬声器播放约 80 毫秒的提示音。
- `main/web_ui.c` 运行本地 Wi-Fi 热点和网页接口。

## 本机 ESP-IDF

在此 Mac 上可用的 SDK 是 `~/esp/esp-idf`，激活后显示 `ESP-IDF v5.1-dev-4726-gdf9310ada2`。它使用本机的 `idf5.1_py3.10_env` 和 RISC-V GCC 12.2。另有同版本副本 `~/home/logcode/esp_code/esp-idf`，以及较新的开发版目录 `~/home/logcode/esp-idf`，本工程使用前述已验证的 SDK。

`idf.py` 平时不在 PATH。项目只使用 IDF 自带组件，关闭组件管理器可离线编译，也省去在用户缓存目录创建索引。

```bash
cd /Users/wangziyu/home/logcode/yinshanqi
export IDF_COMPONENT_MANAGER=0
source "$HOME/esp/esp-idf/export.sh"
idf.py --version
idf.py set-target esp32c3
idf.py build
```

`set-target` 只需设一次。它会重建项目配置，先设目标再改 `menuconfig`。板卡 Flash 配置为 8 MB。需要纯界面联调时，可用 `idf.py menuconfig` 启用 **Yinshanqi flash trigger → Simulate triggering without driving GPIO18** 后重新编译。

## 下载、使用与核对

Mac 当前枚举到 `/dev/cu.wchusbserial57930077641` 和 `/dev/cu.usbmodem57930077641`。已通过 WCH 口读到 ESP32-C3 rev 0.4 和 8 MB Flash。若拔插后设备名改变，用 `ls /dev/cu.*` 核对。

首次刷写时保持外部拨动开关断开。以下命令会替换板上的固件。串口已被终端占用时，先关闭该终端。自动进下载模式失败时，按住板上 BOOT，短按 RESET 后放开 BOOT 再试。

```bash
idf.py -p /dev/cu.wchusbserial57930077641 flash monitor
```

监视器用 `Ctrl+]` 退出。板载屏幕和串口日志会显示热点名和密码。手机连入对应的 Wi-Fi 后，用浏览器打开 `http://192.168.4.1/`。热点仅提供局域网访问，手机提示无互联网时保留连接。

## 页面层级

| 页面 | 功能 |
| --- | --- |
| 引闪 | 网页可从 CH 01–32 保存频道，板载屏幕点击当前 CH 进入频道设置。支持解锁、延时单次试闪和锁定取消 |
| 配对 | 记录频道和无线 ID，分别标记 A、B 灯的单灯验证结果。频道或 ID 改动会清除旧的验证标记 |
| 设置 | 为每只灯记录手动功率，并保存默认延时 |

配对记录和功率参考值存入开发板 NVS。用 X2T 的菜单在实物上设置同一频道、ID、组别及功率，再分别开启 A 或 B 单灯试闪。双路有线方案在灯体上调手动功率。界面上的确认标记由操作者填写，干接点只承担触发。

| 灯具型号 | 可选档位 | 其余档位在网页上的行为 |
| --- | --- | --- |
| AD200 Pro 原版 | 1/1、1/2、1/4、1/8、1/16、1/32、1/64、1/128、1/256 | 1/512 显示为不可用 |
| V860 II | 1/1、1/2、1/4、1/8、1/16、1/32、1/64、1/128 | 1/256 和 1/512 显示为不可用 |

1/512 是 AD200 Pro II 等支持该档位的灯具能力。用当前两只灯实拍时，以实际灯体能力为准。参见 [AD200 Pro 规格](https://www.godox.com/static/upload/file/20241203/1733194849281630.pdf#page=22)、[V860 II 手册](https://godox.com.cn/static/upload/file/20230301/1677633851630776.pdf)和 [AD200 Pro II 规格](https://godox.com/product-b/Flash/AD200ProII.html)。

解锁 60 秒后自动锁定。每次试闪输出一个标称约 25 ms 的 GPIO 高脉冲，随后预留 3.5 秒让灯具回电。锁定可取消尚未开始的触发。页面计数反映本机输出请求，灯具的接收和回电状态请在灯上核对。

页面和触摸屏共用一份状态机。一台设备发起倒计时后，可在另一台设备取消。这套界面适合布光试闪或手动定时触发；拍摄时由相机快门同步的场景，使用 X2T 自带的相机热靴同步链路。

提示音由同一个试闪状态机触发，网页和触摸屏操作都有效。锁定取消、回电期间被拒绝的试闪请求保持静音。模拟模式也会为已接受的模拟试闪播放提示音。固件在启动时只读检查 GPIO11 的 eFuse 配置；此配置未启用时，扬声器功能会跳过初始化，引闪界面仍可使用。

板载字体位图已随工程提供。改动中文文案时，用 `python tools/generate_board_font.py /path/to/NotoSansSC-Medium.otf` 重新生成，生成工具依赖 Pillow 和 fontTools。可直接编译已生成的位图。字体许可见 [SIL OFL](docs/OFL-board-font.txt)，ES8311 驱动使用 [Apache-2.0 许可](components/es8311/LICENSE)。

## 致谢

感谢 Godox Firmware Lab 提供神牛机型兼容性、固件容器和 X5 子镜像布局的研究资料。 [Godox Firmware Lab](https://github.com/shengmojiaogexing/godox-firmware-lab)
