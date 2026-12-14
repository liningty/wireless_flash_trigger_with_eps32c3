# 神牛 CH14 热靴引闪器（ESP32-C3）

把相机热靴的同步触点接到开发板，由 ESP32-C3 直接发神牛 X 系列 2.4 GHz 射频，控制 **A–F 六组**，每组可设：

- **手动**：各组按所选灯型提供 1/1 至该灯型的最低功率
- **TTL**：灯体显示 TTL + 固定曝光档位（无相机测光，见下文）
- **Multi**：设为 AD200 Pro II 的组可设置频闪功率、次数和频率
- **关闭**：该组待机，不参与触发

当前两只灯的建议分配：**A 组 V860 II，B 组 AD200 Pro II，CH14**。无线 ID 默认 **OFF**，可设 **01–99**；C–F 默认为关闭，可随时启用。

屏幕是板载 2.0 寸 240×320 触摸屏。相机快门 → 光耦 → GPIO18 → 射频触发。触发帧常驻射频 SRAM，实测热靴边沿到触发帧起点约 0.2–0.4 ms；兼容模式（准备/触发/释放）约 10 ms。

> 这是实验性项目，不是经过认证的无线发射机。仅在本地法规允许的条件下使用。

## 安卓 App

[`../android_app/`](../android_app/README.md) 是小巧的原生 Android 应用，两个用途：

- **无线试闪**：连接 [`../ble_bridge`](../ble_bridge/README.md) 的 `Yinshanqi BLE` 桥，BLE 发 `FIRE`；S3 拉低 GPIO40，C3 按当前组/功率出光。
- **手机相机联动**：App 自带 Camera2 后置相机，固定 1/5 s 曝光；曝光开始后约 40 ms 发 `FIRE`，照片存入相册。首次使用先试闪一次完成 BLE 配对/验证。

预编译包：[`../android_app/out/Yinshanqi.apk`](../android_app/out/Yinshanqi.apk) · [App 说明](../android_app/README.md)

> BLE 桥只接受 `FIRE`，分组/功率/ID 在 C3 屏幕设置；C3 跑 SDR 时不能同时跑 BLE，所以手机无线链路用独立的 S3 桥。

## 三种硬件形态

[X5 屏幕 / 独立尼康热靴 / 手机相机联动](docs/three-product-forms.md)。核心结论：C3 独立形态已有固件；手机 App 走 S3 BLE 桥；要真 Nikon TTL/HSS 就让 X5 做热靴/射频，C3 做屏幕，而不是让 C3 去读 iTTL。

## 和上一版的关系

| 工程 | 作用 |
| --- | --- |
| `../yinshanqi` | 旧版：GPIO18 干接点 → X2T → 灯，带 Wi-Fi 网页面板 |
| `../rf_ch14_lab` | 固定 CH14 的射频实验，提供串口和简化触摸调光 |
| **本工程** | 产品版：屏幕 UI + 直接射频 + 热靴同步 + 功率控制 + NVS |

上一版 `rf_ch14_lab` 刷完后屏幕不亮，是因为它完全没有 ST7789 初始化代码。本工程在 `app_main()` 里先初始化屏幕、背光和启动页，再初始化射频。

## 硬件

| 部件 | 说明 |
| --- | --- |
| 立创实战派 ESP32-C3 | 2.0 寸 240×320 ST7789 + FT6336 触摸，8 MB Flash |
| PC817 光耦 + 330Ω + 1N4148 + 10k | 热靴同步输入，见 [接线文档](docs/wiring-nikon-hotshoe.md) |
| 热靴转 PC 同步口适配器 | 例如尼康 AS-15，避免直接做热靴插脚 |
| 神牛 V860 II / AD200 Pro II 等 | CH14；按需要设 A–F 组、手动/TTL、无线 ID |
| USB 电源 | 充电宝或 USB 电源，不要从热靴取电 |

接线、引脚选择和注意事项见 **[尼康热靴接线](docs/wiring-nikon-hotshoe.md)**。

## 构建

本机使用工程内自带的 ESP-IDF v5.5.5 精简工具链。注意 `export.sh` 会按 `PATH` 里的 `python3` 找虚拟环境，本机需要先把 Python 3.10 放到最前面。

```sh
cd /Users/wangziyu/home/logcode/yinshanqi/rf_hotshoe
export PATH="/opt/homebrew/opt/python@3.10/bin:$PATH"
export IDF_TOOLS_PATH="$PWD/.toolchain/tools"
export IDF_COMPONENT_MANAGER=0
source .toolchain/lean/esp-idf-v5.5.5/export.sh

idf.py set-target esp32c3   # 只需一次
idf.py build
```

`.toolchain` 是指向 `../rf_ch14_lab/.toolchain` 的软链接，避免复制 3 GB 工具链。也可以用自己的 ESP-IDF v5.5.5，但 `espsdrtx` 的私有 PHY 代码对版本敏感，建议固定 5.5.5。

## 烧录

开发板通过 CH343P 串口下载，端口通常是 `/dev/cu.wchusbserial57930077641`。本工程使用 **2 MB app 分区**（`partitions.csv`，8 MB Flash），第一次刷入需要同时写分区表：

```sh
idf.py -p /dev/cu.wchusbserial57930077641 -b 460800 partition-table-flash app-flash
idf.py -p /dev/cu.wchusbserial57930077641 monitor
```

之后只改应用时：

```sh
idf.py -p /dev/cu.wchusbserial57930077641 -b 460800 app-flash
```

如果换了新板、或想恢复完整出厂布局，用完整 `flash`（会写 bootloader + 新分区表 + 应用）：

```sh
idf.py -p /dev/cu.wchusbserial57930077641 -b 460800 flash
```

分区表只改了 app 大小（`0x10000` 起 2 MB），NVS 仍在 `0x9000`、phy 仍在 `0xf000`，旧设置不会丢。

自动下载失败时，按住 BOOT、短按 RESET、松开 BOOT 再试。监视器用 `Ctrl+]` 退出。

## 上手

1. 灯体设 **CH14**、**ID OFF**；按灯的实际分配设 A–F 组（V860 II 设 A，AD200 Pro II 设 B）。
2. 开发板上电，屏幕先显示启动页，约 1 秒后显示首页。
3. 首页六格显示 A–F 的模式和档位，右上角保留设置和频道入口。
4. 点组卡片打开详情，也可以从卡片横滑打开相邻组。点顶部灯型标签选择本组灯型。组内左右滑动可切换 A–F，点档位会保存并下发功率。
5. 在首页左下角选择试闪范围，再点“试闪”。可选全部已启用组或一个组。组选择只影响屏幕试闪，热靴快门和连拍仍按各自设置工作。
6. 接上热靴光耦，按相机快门，状态变“已引闪”，计数加一。

### 灯型、Multi 和下电保存

灯型跟随组设置。V860 II 最低 1/128，AD200 Pro 最低 1/256，AD200 Pro II 和通用灯型最低 1/512。A 组默认为 V860 II，B 组默认为 AD200 Pro II。换灯型时，如果原功率低于新灯型范围，或者原来的 Multi 失去支持，该组会进入关闭状态。 [V860 II 手册](https://godox.com.cn/static/upload/file/20230301/1677633851630776.pdf) · [AD200 Pro 手册](https://www.godox.com/static/upload/file/20241203/1733194849281630.pdf#page=18) · [AD200 Pro II 规格](https://www.godox.com/product-b/Flash/AD200ProII.html)

在设为 AD200 Pro II 的任一组点 **Multi**，设置功率、次数和频率，再点“保存并启用”。功率为整档 `1/4 … 1/512`，频率为 `1 … 99 Hz`。屏幕显示当前功率和频率组合的次数上限。次数与频率通过广播下发，因此固件同时启用一组 Multi。切换 Multi 分组前，先把原组设为手动、TTL 或关闭。启用 Multi 时，控制器的“连拍”入口暂不能启动。 [AD200 Pro II 说明书](https://www.godox.com/static/upload/file/20240928/1727492626664516.pdf#page=45) · [Multi 空口捕获](https://marsik.codeberg.page/godox-olympus-protocol-article/)

频道、无线 ID、各组灯型、模式和档位、热靴、亮度、连拍设置、Multi 参数及上次试闪范围都保存到开发板 Flash 的 NVS。升级会读取旧版配置，首次修改时写入新版配置记录。设置里的“开机下发”开启后，控制器会在下次启动向灯具重发组配置。串口 `STATUS` 的 `persistent=1` 表示当前可保存至 Flash。

Godox X 的触发帧是广播。单组试闪会先向其余 A–F 组发送待机设置，随后发送触发帧并恢复其他组。普通试闪使用 `D5 09`。试闪范围包含 Multi 组时，控制器使用 `D5 19`，等到预计的最后一闪后才发 `D5 21` 释放。 [Godox X 空口协议](https://github.com/mildsunrise/godox-flash-radio)

界面说明和全部页面截图见 **[UI 重新规划](docs/ui-design.md)**。

### 首页

![首页](docs/ui/home.png)

### 组设置

![A 组手动](docs/ui/group_a.png)

![B 组 TTL](docs/ui/group_b_ttl.png)

## 无线 ID（识别号）

AD200 Pro II 的菜单里有 **ID / 识别号**（OFF、01–99）。本固件现在支持：

- 设置首页 → **识别号** → 数字键盘输入 00–99（0 = OFF）→ 确定。
- 串口 `ID 1` / `ID 0`。
- 设置保存在 NVS；改 ID 后会自动重新生成触发帧，并把 A–F 组配置用新 ID 重发一遍。

协议上 ID 不是“型号识别”，而是 16 位空口 ID：`encoded = 50024 / (id + 1)`。ID OFF 为 `0xC368`，ID 1 为 `0x61B4`。短帧和长帧都带这个字段，所以：

- 触发器和灯必须设**同一个 ID**；AD200 Pro II 在灯体菜单里设。
- V860 II 若没有 ID 菜单，保持 ID OFF；V860 II 不一定能响应带 ID 的帧。
- ID 只用于区分现场多套神牛系统，不改变功率/组别逻辑。

快速模式的热靴延迟不受 ID 影响：触发帧会在改 ID 后预生成并常驻射频 SRAM，实测 ID=1 时热靴边沿到发帧约 0.28 ms。

## 无线同步能力

| 场景 | 状态 | 说明 |
| --- | --- | --- |
| 相机快门 → 开发板 → 2.4G → 灯 | **已实现** | 热靴到开发板是一根光耦线，开发板到灯是无线；手动功率/组别/ID 均可用 |
| 多组同时触发 | **已实现** | 短帧是 CH/ID 广播；关闭的组用 `0xBC=0xFF` 待机 |
| 单组试闪 | **已实现** | 试闪范围 A–F 或全部；单组时临时把其他组待机再恢复 |
| AD200 Pro II Multi 频闪 | **已实现** | `0xB1=2` + `0xBD/0xBE/0xBF`，次数受功率/Hz 表限制 |
| TTL（灯体模式 + 固定档位） | **部分** | 能设 `0xB1=0` + `0xB9` 固定曝光；**不是相机测光** |
| 真 TTL / HSS（FP 高速同步） | **不可行（当前硬件）** | 热靴只引出了中央 X 同步干接点，读不到尼康 iTTL/FP 数据；HSS 需要相机与触发器之间的 FP 时序和 iTTL 通信 |
| 无线 TTL 让相机自动测光 | **不可行** | 需要 iTTL 数据或测光传感器；本板没有 |

如果一定要 HSS/真 TTL，可选路线：

1. 相机热靴上放 X2T/X3（它们负责 iTTL/FP），本板只做辅助——但这样本板就不是主触发器了。
2. 另做尼康 iTTL 触点解码（数据协议复杂、机型相关），把测光/FP 时序喂给本板。
3. 只用 PC 同步口 + 手动功率，放弃 TTL/HSS。

## 提示音

板载 ES8311 + NS4158B 扬声器现在会在引闪后发声，用来在不看屏幕时确认触发和组别：

| 触发 | 声音 |
| --- | --- |
| A 组单组试闪 | 1 声短鸣 |
| B 组单组试闪 | 2 声短鸣 |
| C 组单组试闪 | 3 声短鸣 |
| D/E/F 组 | 4/5/6 声短鸣 |
| 全部组 / 相机热靴 / 连拍 | 1 声 200 ms 长鸣 |

短鸣 60 ms，间隔 80 ms；提示音在射频触发之后播放，不改变触发时序。ES8311 使用板载 I2C 0/1 和 I2S GPIO10/8/12/11，功放使能 GPIO13；`VDD_SPI_AS_GPIO` eFuse 已置位，GPIO11 可用。

试听（不触发灯）：

```text
BEEP 1
BEEP 2
BEEP 3
BEEP LONG
```

如果听不到声音，先看串口启动日志里有没有 `speaker: ES8311 ready`；没有则说明编解码器/I2S 初始化失败。

## 串口命令

串口 115200，命令用于没有触摸屏或现场排查：

```text
STATUS              查看频道、A-F 模式/档位、热靴电平、触发计数
FIRE / FIRE ALL     向全部已启用组试闪一次
FIRE B              B 组单组试闪
TESTGROUP B         保存屏幕试闪范围为 B 组；TESTGROUP ALL 恢复全部
SYNC                模拟一次热靴下降沿
POWER A 1/128       设置 A 组档位；若该组关闭则同时切到手动
POWER F 1/512       设置 F 组档位（F 需灯体支持）
MODEL A V860II      为 A 组指定灯型
MODEL C AD200PRO    为 C 组指定灯型，可选 GENERIC、V860II、AD200PRO、AD200PROII
MODE B TTL          把 B 组设为 TTL（仅 A-C 允许）
MODE B MULTI        为设为 AD200PROII 的 B 组启用已保存的频闪参数
MULTI B 1/128 3 5   B 组启用 1/128、3 次、5 Hz 的频闪，支持 A-F
MODE C OFF          关闭 C 组（发 0xB1=1 + 0xBC=0xFF）
CH 14               切换频道并重新调谐
ID 1                无线 ID 设为 01；ID 0 恢复 OFF
GAP 1               准备帧与触发帧间隔 1/5/20 ms
SEQ FAST / SEQ FULL 热靴快门使用快速序列 / 完整序列
HS ON / HS OFF      开/关热靴输入
BEEP 1              试听：1 声短鸣；BEEP 2/3/4/5/6 对应组；BEEP LONG 长鸣
BURST 3 500         3 次，间隔 500 ms
STOP                停止连拍
HELP                命令列表
```

## 协议与实现

- 频道：CH1–CH32 频点表来自 XPro II FCC 表；CH14 = 2434.5 MHz。基带 I/Q 与载波无关，改频道只需 `espsdrtx_tune()`。
- 短帧：`AA AA AA AA ID ID ID ID D5 <cmd>`；ID = `50024/(id+1)`，ID OFF = `C3 68`，ID 1 = `61 B4`。`0x11` 准备、`0x09` 触发、`0x21` 释放、`0x19` 快门/Multi 触发。
- 长帧：`... A9 <group> <key> <value>`；A–F 对应 `0x0A`–`0x0F`，ALL 为 `0x50`。
- 手动：`0xB1=1` + `0xBC=<档位>`；关闭：`0xB1=1` + `0xBC=0xFF`；TTL：`0xB1=0` + `0xB9=<档位>`。档位单位 0.1 EV（0=1/1，70=1/128，90=1/512）。
- 触发序列（默认快速模式）：触发帧 ×2，间隔 2 ms；触发帧在开机/下发功率后常驻射频 SRAM，热靴边沿到发帧约 0.2–0.4 ms。
- 兼容模式：准备帧 → 1 ms → 触发帧 ×2 → 5 ms → 释放帧 ×2，约 10 ms。串口 `SEQ FULL` 切换，`SEQ FAST` 切回。
- 模式/档位在修改时或开机时下发，不在每次快门时下发，避免增加同步延迟。
- **TTL 不是相机测光**：本板只读热靴中央同步触点，读不到尼康 iTTL 数据。`0xB1=0` 让灯显示 TTL，`0xB9` 是固定曝光档位；真实 TTL 需要 X2T/X3 或额外的 iTTL 读取。
- **D–F 仅手动**：神牛规范里 TTL/M 只到 A–C；F 组本身需要 X3 时代灯体支持，V860 II 通常只到 A–E。
- 无线 ID：0 = OFF，1–99；短帧和长帧都带 ID。改 ID 后重新生成触发帧并重发组配置；灯体要设同一 ID。
- 本工程不再运行 Wi-Fi：`espsdrtx_begin()` 会接管 PHY，SoftAP 网页面板无法同时工作。

## 代码结构

| 文件 | 内容 |
| --- | --- |
| `main/main.c` | 启动顺序：设置 → 屏幕 → 射频 → 热靴 → 串口 |
| `main/settings.c` | NVS 设置、功率档位解析 |
| `main/rf_link.c` | 射频任务、触发序列、功率下发、连拍 |
| `main/hotshoe.c` | GPIO18 下降沿、20 ms 消抖、热靴计数 |
| `main/board_ui.c` | ST7789/FT6336 初始化、页面分发、背光 |
| `main/ui_view.c` | 240×320 条带渲染和触摸命中 |
| `main/godox_property.c` | 功率长帧 I/Q 生成 |
| `main/speaker.c` | ES8311/I2S 提示音，按组数短鸣 |
| `main/ch14_packed.bin` | 准备、普通试闪、释放和快门同步帧，已按射频 bank 格式打包 |
| `partitions.csv` | 2 MB app 分区表 |
| `components/espsdrtx` | ESP32-C3 私有 PHY 发射（GPL-3.0） |

## 已知限制

- 无线 ID 需要灯体和触发器一致；V860 II 可能没有 ID 菜单，保持 OFF。
- 只做发射，不做接收/扫描；参考项目 `Godox-S3-Trigger` 的现场 CH/ID 扫描需要 RX PHY，本工程未移植。
- 没有灯端确认；屏幕计数是“已下发”的次数。
- 2 MB app 分区当前约 51% 空闲；继续加功能仍建议压缩字体/波形。
- 热靴输入是相机干接点，不读取 iTTL；相机闪光模式要设为填充式/手动，使用机械快门。
- TTL 只是“灯体模式 + 固定 0xB9 档位”，没有相机测光；D–F 只能手动；F 组需要灯体支持。
- 默认快速模式只发触发帧；如果某只灯对单发触发帧不响应，用串口 `SEQ FULL` 切到完整 TEST 序列。

## 资料与许可

- [神牛 X1T 空口协议](https://gist.github.com/bitDealer/ff95e33d8c73db18498bf548afc280cc)
- [Godox Flash Radio 协议整理](https://github.com/mildsunrise/godox-flash-radio)
- [Godox-S3-Trigger](https://github.com/gqetugts-boop/Godox-S3-Trigger)（GPL-3.0-or-later，本工程参考其功率/组别编码和 5 帧时序）
- [X1T-S CC2500 帧分析](https://marsik.codeberg.page/godox-olympus-protocol-article/)
- [立创实战派 ESP32-C3 文档](https://wiki.lckfb.com/zh-hans/szpi-esp32c3/)
- `espsdrtx` 为 GPL-3.0；`components/espsdrtx/LICENSE` 保留原许可证。
