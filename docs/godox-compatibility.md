# 神牛 X 无线命令和灯具兼容性

## 发射实现

当前测试固定 CH14（2434.5 MHz）、ID OFF，同步字为 `C3 68 C3 68`。短命令 `D5 11` 准备、`D5 09` 试闪、`D5 21` 解除准备。手动调光的长帧是 `A9 组号 B1 01` 和 `A9 组号 BC 功率值`。A–E 分别为 `0x0A` 至 `0x0E`。产品界面允许设置 F 组，该机型兼容性有待实测。`0xBC` 每衰减整档增加 10，`1/128 = 0x46`、`1/256 = 0x50`、`1/512 = 0x5A`，`0xFF` 用作待机指令。备选灯体在产品测试中应单独复核待机行为。 [神牛 X 空口参考](https://github.com/mildsunrise/godox-flash-radio) · [X1T 实现](https://github.com/liningty/shenniu_x1t/blob/main/build_x1tn_512.py)

离线测试逐位确认了 65 种固定频道下的长帧波形和尾位，对应 A–E 的手动模式、十个整档和两个小数档。灯端是否应用设置仍以现场显示为准；光量比较需用固定曝光或闪光测光表。

## 官方固件样本

| 系列 | 官网版本 | 本地静态核对 | 手动档位 |
| --- | --- | --- | --- |
| V860 II-C / N / S / F / O | 1.8 / 1.9 / 1.7 / 1.2 / 1.4 | 五份 G1 `.fri` 均通过 X1T 同类格式反旋转、包内 MD5 和 Intel HEX 记录校验。机型头与对应后缀吻合，解包镜像是 AVR 向量格式。 | 1/1–1/128，1/3 EV。 |
| AD200 Pro / Version A | 1.6 / 1.6 | 两份 G3 `.bin` 体积、向量和 SHA-256 各异，复核时按机身版本分别使用。 | 1/1–1/256，1/10 EV。 |
| AD200 Pro II | 1.05 | 官方 G3 镜像 SHA-256 为 `30783860ede87b4bd30678cf820a8f2f6e0d8bc505344d42de1d3561c69f400b`。从 `0x0800AF26` 可跟踪短帧分派。长帧接收例程 `0x0800A930` 按组号或广播地址过滤，手动功率与 Multi 功率分别进 `0xBC` 和 `0xBD` 分支。 | 1/1–1/512，1/10 EV。 |

官方发布来源和档位规格。 [V860 II C/N](https://www.godox.com/firmware-flash_11/) · [V860 II S/F/O](https://www.godox.com/firmware-flash_12/) · [V860 II 手册](https://www.manualslib.com/manual/1169853/Godox-V860-Ii.html) · [AD200 Pro 固件](https://www.godox.com/product-d/AD200Pro.html) · [AD200 Pro 手册](https://www.godox.com/static/upload/file/20241203/1733194849281630.pdf#page=18) · [AD200 Pro II](https://www.godox.com/product-b/Flash/AD200ProII.html)

## Godox Firmware Lab 对照

| 核对项 | 对本工程的应用 |
| --- | --- |
| V860 II-N G1 标定档案记录 1/128 至 1/1。AD200 Pro 与 AD200 Pro II 的原厂最低功率分别为 1/256 和 1/512。 | 触摸界面、串口和射频层使用同一组灯型限制。原 A/B 默认分配随旧配置迁移。 [V860 II-N G1 审计](https://github.com/shengmojiaogexing/godox-firmware-lab/blob/6b198869b253531af004b0c324728bce143264d4/devices/v860iin/README.md) · [AD200 Pro 手册](https://www.godox.com/static/upload/file/20241203/1733194849281630.pdf#page=18) · [AD200 Pro II 规格](https://www.godox.com/product-b/Flash/AD200ProII.html) |
| AD200 Pro II 的原厂同步字采用 `50024 / (ID + 1)`。AD100 Pro 的记录也采用按组过滤的 `A9` 属性帧。 | 灯型配置沿用现有 CH/ID 和 A–F 地址。AD200 Pro II 的 Multi 可随灯型配置移动到 A–F 任一组，沿用已实测的快门触发与延时释放序列。 [AD200 Pro II 同步字分析](https://github.com/shengmojiaogexing/godox-firmware-lab/blob/6b198869b253531af004b0c324728bce143264d4/devices/ad200proii/README.md) · [AD100 Pro 射频协议](https://github.com/shengmojiaogexing/godox-firmware-lab/blob/6b198869b253531af004b0c324728bce143264d4/devices/ad100pro/docs/03_rf_protocol.md) |
| AD200 Pro II 原厂规格列出 `0–9` 和 `A–F`。参考项目扩展了部分旧机的分组、功率档位、私有同步字和自定义 TTL。 | 数字分组需要验证各机型的原厂组地址及广播试闪行为。参考项目的扩展功能依赖相应灯体或发射器固件，适合按设备独立验证。 [AD200 Pro II 规格](https://www.godox.com/product-b/Flash/AD200ProII.html) · [Firmware Lab 设备清单](https://github.com/shengmojiaogexing/godox-firmware-lab/blob/6b198869b253531af004b0c324728bce143264d4/docs/%E8%AE%BE%E5%A4%87%E6%B8%85%E5%8D%95.md) |

## 本机记录

- 开发板 CH14、ID OFF。V860 II 在 A 组，用户确认闪灯屏幕显示 `M 1/64`。八个整档已从串口发送，其他档位的逐档显示尚未核对。
- AD200 Pro II 在 B 组。改向 B 组发送 `1/256` 后，灯端仍显示 `1/128`；加入准备帧、单独发送手动 `0x5A`，以及 `0x5A` 后运行完整试闪流程，均未取得 B 组灯端 `1/512` 的显示证据。测试后将控制器的 B 组恢复到试验前的手动 `1/128`。
- 恢复产品界面后，用户从屏幕进入设置并返回，在首页点「试闪」，确认 V860 II 和 AD200 Pro II 均出光。记录包含 `FIRE src=0 ch=14 sequence=full`。
- Multi 使用 B 组 `0xB1=2`、`0xBD` 调光与广播 `0xBE/0xBF` 设置次数和频率。旧版在 B 组单独和全部试闪中均只触发 AD200 Pro II 一次，灯体收到的参数正确。 [Multi 空口捕获](https://marsik.codeberg.page/godox-olympus-protocol-article/)
- 官方 X1T-N V25 解包镜像中，试闪走 `0x733E` 的 `D5 09`，快门触发走 `0xB700` 的 `D5 19`。AD200 Pro II V1.05 的 `D5 21` 接收分支调用 `0x08008F58`，清除 `0x20000043`。正常 Multi 路径在配置大于一次时由 `0x0800DECA` 设置同一状态，后续脉冲例程 `0x0800D074` 检查它。旧版在触发后约 20 ms 发送释放帧，早于 5 Hz 的第二闪。新版 Multi 试闪走快门帧，将释放及其他组恢复延迟至预计最后一闪之后。 [神牛 X 空口参考](https://github.com/mildsunrise/godox-flash-radio)
- 修正版在 CH14、ID OFF 用 ESP32-C3 内置射频试闪 B 组，AD200 Pro II 配置为 `1/128 × 3 / 5 Hz`。现场确认 B 组连续出光三次，A 组 V860 II 没有跟闪。串口记录 `FIRE src=2 ch=14 sequence=multi scope=B`。5 Hz 是下发设定，未独立测量灯端闪光间隔。

G1/G3 的官方下载包及解包数据留在本地实验目录。仓库中记录公开协议、结果与更新来源。
