# ESP32-C3 神牛 X 功率和单次引闪试验

此工程是固定神牛 CH14（2434.5 MHz）、ID OFF 的独立实验，使用立创实战派 ESP32-C3 的内置射频。正式的设置、连拍与热靴页面在 [产品固件](../rf_hotshoe/README.md)。测灯前将灯设为神牛 2.4 GHz 无线从属，匹配频道、无线 ID 和组别，等待回电完成。TEST 触发匹配频道和 ID 的灯具。

## 构建和烧录

备份前退出其他串口监视程序。本机使用 `/dev/cu.wchusbserial57930077641`，串口速度 115200。已有的完整备份存放在 `backups/`，校验文件与备份配套。如需重新备份，请使用装有 esptool 4.5.1 的 Python 执行 `tools/backup_flash.py` 并传入串口。

在本目录启用 ESP-IDF v5.5.5 后执行。本机工程内安装的 IDF 可通过以下命令启用。

```sh
export IDF_TOOLS_PATH="$PWD/.toolchain/tools"
export IDF_COMPONENT_MANAGER=0
source .toolchain/lean/esp-idf-v5.5.5/export.sh
```

```sh
python tools/make_test_iq.py
idf.py set-target esp32c3
idf.py build
idf.py -p /dev/cu.wchusbserial57930077641 -b 460800 app-flash
python tools/single_test.py /dev/cu.wchusbserial57930077641
```

`app-flash` 适用于本机已有的 `0x10000` 工厂应用分区。最后一条只检查启动横幅。实际试闪时运行以下命令。脚本正常重启开发板，看到指定固件的启动横幅后只发送一次指令，灯具是否出光需要现场观察。

```sh
python tools/single_test.py /dev/cu.wchusbserial57930077641 --fire
```

串口 `POWER A 1/128` 先发准备和组别手动模式，再通过 `0xBC` 下发功率。支持 A–E、`1/1 … 1/512` 整档及 `1/128+0.3` 一类小数档。`--hold` 可以安排逐档观察，实际显示范围由灯具决定。实验面板可点选或横滑 A–E，按型号限制档位。发送设置和试闪是两个独立操作。

```sh
python tools/single_test.py /dev/cu.wchusbserial57930077641 --group B --power 1/256 1/512 --hold 5
```

## 协议和波形

- 单次试闪采用 X1T 的短命令顺序，先发一帧准备 `D5 11`，再发两份相同的试闪帧 `D5 09`，最后发两帧解除准备 `D5 21`。同一命令的副本间隔约 2 ms，各阶段间至少留出 20 ms。ID OFF 同步字为 `C3 68 C3 68`，速率 250 kbit/s。帧尾首位重复短命令的最后一位，其余位补零，补足旧接收机的四字节载荷。X1T 的 `0xBC` 功率设置属于单独的命令。 [X1T 空口帧](https://gist.github.com/bitDealer/ff95e33d8c73db18498bf548afc280cc) · [Godox Flash Radio](https://github.com/mildsunrise/godox-flash-radio) · [X1T-S CC2500 帧分析](https://marsik.codeberg.page/godox-olympus-protocol-article/)
- 本地脚本将帧编码成 40 MS/s 的带符号 I/Q，校验逐位解码。本机 `Godox-S3-Trigger` 的独立解码器也离线识别了这三个波形的 CH14 和 ID OFF。固件在 408 µs 的回放缓冲区绕回前关闭 DAC，串口日志记录每帧门控时长。频道频点见手册第 48 页。 [RT-GX 频道表](https://www.sekonic.co.jp/wordpress/wp-content/themes/herab/download/support/RT-GX.pdf)
- 底层组件来自 `espsdrtx` 的 ESP32-C3 端口，固定提交 `7f4301c93f27599087232da1c59338735830c090`。本工程保留该组件的许可证，关闭 Wi-Fi 和射频校准的 NVS 持久化。 [上游源码](https://github.com/EON23/espsdrtx/tree/7f4301c93f27599087232da1c59338735830c090)

## 本机实测

2026-12-13，立创实战派 ESP32-C3 rev0.4 使用 ESP-IDF v5.5.5 编译的本应用。串口下发一次 `FIRE CH14`，五帧门控时长依次为 407、407、400、407、401 µs。用户确认 CH14、ID OFF 下的 V860 II 出光一次。原始串口记录位于 `.toolchain/test.log`。

## 恢复完整备份

从本目录执行下面的命令。使用先前备份时，把文件名改成对应的一对。在写 `0x0` 前先通过校验。以下命令使用 esptool 4.5.1。

```sh
cd backups && \
shasum -a 256 -c esp32c3-original-20261213-161936-8MiB.sha256 && \
"$HOME/.espressif/python_env/idf5.1_py3.10_env/bin/python" -m esptool \
  --chip esp32c3 -p /dev/cu.wchusbserial57930077641 -b 460800 \
  write_flash --flash_mode keep --flash_freq keep --flash_size keep \
  0x0 esp32c3-original-20261213-161936-8MiB.bin
```
