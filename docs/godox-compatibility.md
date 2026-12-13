# 神牛 X 无线命令和灯具兼容性

## 发射实现

当前测试固定 CH14（2434.5 MHz）、ID OFF，同步字为 `C3 68 C3 68`。短命令 `D5 11` 准备、`D5 09` 试闪、`D5 21` 解除准备。手动调光的长帧是 `A9 组号 B1 01` 和 `A9 组号 BC 功率值`。A–E 分别为 `0x0A` 至 `0x0E`。产品界面允许设置 F 组，该机型兼容性有待实测。`0xBC` 每衰减整档增加 10，`1/128 = 0x46`、`1/256 = 0x50`、`1/512 = 0x5A`，`0xFF` 用作待机指令。备选灯体在产品测试中应单独复核待机行为。 [神牛 X 空口参考](https://github.com/mildsunrise/godox-flash-radio) · [X1T 实现](https://github.com/liningty/shenniu_x1t/blob/main/build_x1tn_512.py)

离线测试逐位确认了 65 种固定频道下的长帧波形和尾位，对应 A–E 的手动模式、十个整档和两个小数档。灯端是否应用设置仍以现场显示为准；光量比较需用固定曝光或闪光测光表。

## 官方固件样本

| 系列 | 官网版本 | 本地静态核对 | 手动档位 |
| --- | --- | --- | --- |
| V860 II-C / N / S / F / O | 1.8 / 1.9 / 1.7 / 1.2 / 1.4 | 五份 G1 `.fri` 均通过 X1T 同类格式反旋转、包内 MD5 和 Intel HEX 记录校验。机型头与对应后缀吻合，解包镜像是 AVR 向量格式。 | 1/1–1/128，1/3 EV。 |
| AD200 Pro / Version A | 1.6 / 1.6 | 两份 G3 `.bin` 体积、向量和 SHA-256 各异，复核时按机身版本分别使用。 | 1/1–1/256，1/10 EV。 |
| AD200 Pro II | 1.05 | G3 包二进制 SHA-256 为 `30783860ede87b4bd30678cf820a8f2f6e0d8bc505344d42de1d3561c69f400b`，与本地 X1T 分析所用的官方镜像吻合。静态 Thumb 镜像可见 `0x50` 和 `0x5A` 等比较，但仅凭常量无法定位无线接收路径。 | 1/1–1/512，1/10 EV。 |

官方发布来源和档位规格。 [V860 II C/N](https://www.godox.com/firmware-flash_11/) · [V860 II S/F/O](https://www.godox.com/firmware-flash_12/) · [V860 II 手册](https://www.manualslib.com/manual/1169853/Godox-V860-Ii.html) · [AD200 Pro 固件](https://www.godox.com/product-d/AD200Pro.html) · [AD200 Pro 手册](https://www.godox.com/static/upload/file/20241203/1733194849281630.pdf#page=18) · [AD200 Pro II](https://www.godox.com/product-b/Flash/AD200ProII.html)

## 本机记录

- 开发板 CH14、ID OFF。V860 II 在 A 组，用户确认闪灯屏幕显示 `M 1/64`。八个整档已从串口发送，其他档位的逐档显示尚未核对。
- AD200 Pro II 在 B 组。改向 B 组发送 `1/256` 后，灯端仍显示 `1/128`；加入准备帧、单独发送手动 `0x5A`，以及 `0x5A` 后运行完整试闪流程，均未取得 B 组灯端 `1/512` 的显示证据。测试后将控制器的 B 组恢复到试验前的手动 `1/128`。
- 恢复产品界面后，用户从屏幕进入设置并返回，在首页点「试闪」，确认 V860 II 和 AD200 Pro II 均出光。记录包含 `FIRE src=0 ch=14 sequence=full`。
- Multi 增加了 B 组 `0xB1=2`、`0xBD` 调光与 `0xBE/0xBF` 频闪次数和频率。主机解码核对了长帧组址、广播址和尾位。开发板实测确认 NVS 能在重启后读回 Multi 数据与试闪范围，并能恢复测试前设置。灯端 Multi 出光和单组待机行为仍需观察确认。 [Multi 空口捕获](https://marsik.codeberg.page/godox-olympus-protocol-article/)

G1/G3 的官方下载包及解包数据留在本地实验目录。仓库中记录公开协议、结果与更新来源。
