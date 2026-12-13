# 固定式神牛 X 引闪器 Rev A

Rev A 采用 **ESP32-C3-MINI-1-H8X**、USB-C 5 V 和 240 × 320 ST7789 触摸屏。神牛 X 发射使用模组内置 2.4 GHz 射频。开发板的 ESP32-C3 是 rev0.4，H8X 的芯片是 rev1.1。定版前先用 H8X 验证内置 PHY 的 40 MS/s 回放、频点和灯具兼容性。 [模组数据手册](https://documentation.espressif.com/esp32-c3-mini-1_datasheet_en.pdf) · [ESP32-C3 硬件指南](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/schematic-checklist.html)

## 电气设计

| 单元 | Rev A 器件与连接 |
| --- | --- |
| 电源 / 接口 | USB-C 2.0 UFP，CC1、CC2 各有一只 5.1 kΩ Rd。USB 数据线用 USBLC6-2SC6，VBUS 经自恢复保险丝送入 AP63203WU-7。外围用 4.7 µH、100 nF 自举、10 µF 输入和两只 22 µF 输出。 |
| 主控 / 下载 | GPIO18 / 19 接原生 USB D− / D+，各预留 22 Ω，靠主控布置。UART0 GPIO20 / 21 与 GND 留测试点。EN 用 10 kΩ / 1 µF，RESET 下拉 EN，BOOT 下拉 GPIO9。GPIO8、GPIO9、GPIO2 有上拉。 |
| 屏幕 / 触摸 | ST7789 SPI 使用 GPIO3 SCK、GPIO5 MOSI、GPIO4 CS、GPIO6 DC，GPIO2 控制带限流的背光子板。FT6336 用 GPIO0 / 1，地址 `0x38`，各有 4.7 kΩ 上拉。屏幕与触摸子板用 `SYS_EN` 复位，连接器按实际料号绑定。 |
| 试闪 / 声音 | GPIO7 接低有效试闪键及 10 kΩ 上拉。GPIO10 经 100 Ω 驱动 AO3400A，栅极有 100 kΩ 下拉，开关 3.3 V 有源压电蜂鸣器。固定板把 GPIO18/19 留给 USB，开发板的热靴 GPIO18 接法需随板级配置迁移。相机同步可通过经过核验的隔离转接板接到 GPIO7 的低有效输入。 |
| 电池版本 | Rev A 使用 USB-C 供电。便携版另开 Rev B，用带电源路径的单节锂电充电器和覆盖完整电池电压的 3.3 V 升降压电源，验证充电、欠压和边充边用。 |

模组全部 GND 焊盘接连续地层。D+ / D− 按 90 Ω 差分布线并缩短保护器件支路。模组天线伸出底板边缘，按手册保留禁布区。屏排线、开关节点、蜂鸣器和外壳金属与天线隔开。建议四层板，装上外壳后复测射频。 [AP63203](https://www.diodes.com/part/view/AP63203) · [USBLC6-2](https://www.st.com/content/st_com/en/technical-documents/DS4260.html) · [Espressif 布局指南](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/pcb-layout-design.html)

## 嘉立创 EDA 专业版

图纸包含 **34 个器件和 28 个网络**。在嘉立创 EDA 专业版选择「导入其他 → 导入 EAGLE」，打开 [导入压缩包](flash-trigger-rev-a-eda.zip)。也可查看 [EAGLE 源原理图](flash-trigger-rev-a.sch) 和 [预览图](flash-trigger-rev-a.svg)。导入后需核对网络，给连接器、模组及无源件绑定封装，再跑 ERC 和 PCB DRC。屏幕接口定义为 3.3 V 子板接口，最终 FPC 针序按所选屏确定。 [嘉立创 EDA 导入指南](https://prodocs.lceda.cn/cn/import-export/import-eagle/)

## 样机验证顺序

1. 在 H8X 上确认 USB 下载、UART 兜底、3.3 V 启动及发射瞬态、屏幕、触摸、物理试闪键和蜂鸣器。
2. 在该模组及外壳上用频谱仪核对载频、长短帧、发射功率和杂散。逐灯记录屏幕档位和实际出光。同一频道和 ID 的 TEST 会触发匹配的各组。
3. 产品固件接入板级配置，保存每组型号、功率和本机设置。默认锁定，试闪键也走回电间隔。内置射频与 Wi-Fi 使用同一 PHY，后续若需要热点，应在独立的配置状态运行并复测切换行为。
4. 样机通过射频、USB ESD 和供电余量测试后再确定 PCB、外壳与生产测试点，并按销售地区的要求验证成品。
