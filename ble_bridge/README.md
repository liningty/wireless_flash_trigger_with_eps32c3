# ESP32-S3 蓝牙引闪桥

手机或电脑通过 BLE 向 ESP32-S3 发出一次试闪命令。S3 用 GPIO40 输出约 5 ms 的低脉冲，实战派 ESP32-C3 的 GPIO18 按热靴同步输入处理。C3 上启用的组和档位决定实际出光。单线只传同步事件，分组、功率和频道在 C3 上设置。

## 双板接线

| ESP32-S3 | 实战派 ESP32-C3 | 用途 |
| --- | --- | --- |
| GPIO40 | 多功能口 IO18 | S3 开漏拉低，C3 上拉并检测下降沿 |
| GND | GND | 共地 |

两块板各自用 USB 供电。C3 通过板载 CH343P 下载和调试，原生 USB 数据线由 IO18/19 复用。短跳线使用 C3 现有内部上拉即可。GPIO40 在 ESP32-S3 上也可用于外接 JTAG，桥接时使用原生 USB 串口下载。C3 的「热靴输入」需要开启。 [立创实战派接口文档](https://openkits-wiki.easyeda.com/zh-hans/szpi-esp32c3/beginner/preparatory-work.html) · [ESP32-S3 数据手册](https://documentation.espressif.com/esp32_s3_datasheet_en.pdf)

## 烧录和使用

载入 ESP-IDF v5.5.5 环境后，在仓库根目录执行以下命令。把串口替换为对应 ESP32-S3 的端口。

```sh
idf.py -C ble_bridge build
idf.py -C ble_bridge -p /dev/cu.usbmodem11201 flash
idf.py -C ble_bridge -p /dev/cu.usbmodem11201 monitor
```

本机复用 C3 的 ESP-IDF 环境。如果 `export.sh` 只启用了 RISC-V 工具链，可以把 S3 的编译器加入当前 shell。

```sh
export PATH="$IDF_TOOLS_PATH/tools/xtensa-esp-elf/esp-14.2.0_20260121/xtensa-esp-elf/bin:$PATH"
```

在支持 Web Bluetooth 的 Chrome 所在电脑运行 `python3 -m http.server 8765 --bind 127.0.0.1 --directory ble_bridge/web`，然后打开 `http://localhost:8765/`。点「连接蓝牙」选择 **Yinshanqi BLE**，在系统询问时完成配对，再点「试闪」。手机上的通用 BLE GATT 工具也可以按下面的 UUID 操作。页面的「已发送」表示 S3 已接受命令。C3 串口的 `FIRE src=1` 表示 C3 收到了下降沿并发出射频。

| GATT 对象 | UUID |
| --- | --- |
| 服务 | `0f0839b4-6c9a-41c8-a880-5999f22c71d0` |
| 试闪特征 | `0f0839b4-6c9a-41c8-a880-5999f22c71d1` |

读取特征返回 `READY` 或 `LINE_LOW`，表示读到的同步线电平。试闪使用带响应的加密写入，数据是四个 ASCII 字节 `FIRE`（`46 49 52 45`）。同步线为低或距离上次试闪不足 300 ms 时会拒绝写入。 [Web Bluetooth 文档](https://developer.mozilla.org/en-US/docs/Web/API/Web_Bluetooth_API)

本机实测使用 Chrome 完成配对后试闪一次。S3 收到 `FIRE`，C3 收到 GPIO18 下降沿并在 CH14、ID OFF 发出射频，现场确认灯具出光。C3 记录的下降沿至起发延迟为 267 µs。
