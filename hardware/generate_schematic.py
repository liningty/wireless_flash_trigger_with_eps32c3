#!/usr/bin/env python3
"""Generate the Rev A schematic and preview from one pin-to-net description."""

from collections import defaultdict
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile, ZIP_DEFLATED


ROOT = Path(__file__).resolve().parent
STEP = 2.54
NS = "http://www.w3.org/2000/svg"

# Coordinates are in Eagle's 0.1 inch units. Pin strings give symbol name,
# pad number, and connected electrical net. Multi-pad names need library binding.
SECTIONS = [
    (3, 63, "USB-C · POWER INPUT"), (39, 63, "3.3 V BUCK"),
    (72, 63, "ESP32-C3 MODULE"), (103, 63, "LCD / TOUCH"),
    (3, 27, "BOOT · RESET · UART"), (39, 27, "STRAPS / I2C"),
    (72, 27, "SOUND / SHUTTER"), (103, 27, "MODULE DECOUPLING"),
]
PARTS = [
    (20, 56, "J1", "USB-C 2.0 UFP", "VBUS:A4/A9/B4/B9:VBUS CC1:A5:CC1 CC2:B5:CC2 D+:A6/B6:USB_P_CONN D-:A7/B7:USB_N_CONN GND:A1/A12/B1/B12:GND SHIELD:SH:GND"),
    (20, 45, "D1", "USBLC6-2SC6", "IO1A:1:USB_P_CONN GND:2:GND IO2A:3:USB_N_CONN IO2B:4:USB_N_CONN VBUS:5:VBUS IO1B:6:USB_P_CONN"),
    (20, 35, "F1", "PTC 0.75 A", "IN:1:VBUS OUT:2:VBUS_F"),
    (20, 30, "R1", "5.1k 1%", "A:1:CC1 B:2:GND"),
    (52, 55, "U1", "AP63203WU-7", "FB:1:3V3 EN:2:VBUS_F VIN:3:VBUS_F GND:4:GND SW:5:BUCK_SW BST:6:BUCK_BST"),
    (52, 45, "L1", "4.7 uH >= 2.5 A", "A:1:BUCK_SW B:2:3V3"),
    (52, 40, "C1", "10 uF X7R", "A:1:VBUS_F B:2:GND"),
    (52, 35, "C2", "100 nF X7R", "A:1:BUCK_BST B:2:BUCK_SW"),
    (52, 30, "C3", "22 uF X7R", "A:1:3V3 B:2:GND"),
    (87, 55, "U2", "ESP32-C3-MINI-1-H8X", "3V3:3:3V3 EN:8:SYS_EN IO0:12:TOUCH_SDA IO1:13:TOUCH_SCL IO2:5:BL_EN_N IO3:6:LCD_SCK IO4:18:LCD_CS IO5:19:LCD_MOSI IO6:20:LCD_DC IO7:21:SHUTTER_N IO8:22:STRAP8 IO9:23:BOOT_N IO10:16:BEEP_EN IO18:26:USB_N_MCU IO19:27:USB_P_MCU RXD0:30:UART_RX TXD0:31:UART_TX GND:1/2/11/14/36-53:GND"),
    (117, 55, "J2", "ST7789 daughterboard", "VDD:1:3V3 GND:2:GND SCK:3:LCD_SCK SDA:4:LCD_MOSI CS:5:LCD_CS DC:6:LCD_DC RST_N:7:SYS_EN BL_EN_N:8:BL_EN_N"),
    (117, 44, "J3", "FT6336 daughterboard", "VDD:1:3V3 GND:2:GND SDA:3:TOUCH_SDA SCL:4:TOUCH_SCL RST_N:5:SYS_EN"),
    (117, 35, "R2", "5.1k 1%", "A:1:CC2 B:2:GND"),
    (117, 30, "C4", "22 uF X7R", "A:1:3V3 B:2:GND"),
    (20, 20, "R3", "10k EN pull-up", "A:1:3V3 B:2:SYS_EN"),
    (20, 15, "C5", "1 uF EN", "A:1:SYS_EN B:2:GND"),
    (20, 10, "SW1", "RESET NO", "A:1:SYS_EN B:2:GND"),
    (20, 5, "SW2", "BOOT NO", "A:1:BOOT_N B:2:GND"),
    (35, 4, "J4", "UART0 test pads", "RX:1:UART_RX TX:2:UART_TX GND:3:GND"),
    (52, 20, "R4", "10k BOOT", "A:1:3V3 B:2:BOOT_N"),
    (52, 15, "R5", "10k GPIO8", "A:1:3V3 B:2:STRAP8"),
    (52, 10, "R6", "10k GPIO2", "A:1:3V3 B:2:BL_EN_N"),
    (52, 5, "R7", "4.7k SDA", "A:1:3V3 B:2:TOUCH_SDA"),
    (68, 5, "R8", "4.7k SCL", "A:1:3V3 B:2:TOUCH_SCL"),
    (87, 20, "Q1", "AO3400A", "G:1:BEEP_GATE S:2:GND D:3:BUZZ_LOW"),
    (87, 15, "BZ1", "3.3 V active piezo", "P:1:3V3 N:2:BUZZ_LOW"),
    (87, 10, "R9", "100R gate", "A:1:BEEP_EN B:2:BEEP_GATE"),
    (87, 5, "R10", "100k gate", "A:1:BEEP_GATE B:2:GND"),
    (117, 22, "C6", "10 uF near U2", "A:1:3V3 B:2:GND"),
    (117, 17, "C7", "100 nF near U2", "A:1:3V3 B:2:GND"),
    (117, 12, "R11", "22R USB D+", "A:1:USB_P_CONN B:2:USB_P_MCU"),
    (117, 7, "R12", "22R USB D-", "A:1:USB_N_CONN B:2:USB_N_MCU"),
    (103, 5, "R13", "10k SHUTTER", "A:1:3V3 B:2:SHUTTER_N"),
    (103, 10, "SW3", "SHUTTER NO", "A:1:SHUTTER_N B:2:GND"),
]


def sub(parent, tag, **attributes):
    return ET.SubElement(parent, tag, {key: str(value) for key, value in attributes.items()})


def mm(value):
    return f"{value * STEP:.4f}".rstrip("0").rstrip(".") or "0"


def create():
    eagle = ET.Element("eagle", {"version": "9.6.2"})
    drawing = sub(eagle, "drawing")
    sub(sub(drawing, "settings"), "setting", alwaysvectorfont="no")
    sub(drawing, "grid", distance="0.1", unitdist="inch", unit="inch", style="lines",
        multiple=1, display="yes", altdistance="0.01", altunitdist="inch", altunit="inch")
    layers = sub(drawing, "layers")
    for number, name, color in [(91,"Nets",2),(92,"Busses",1),(93,"Pins",2),
                                (94,"Symbols",4),(95,"Names",7),(96,"Values",7),
                                (97,"Info",7),(98,"Guide",6)]:
        sub(layers, "layer", number=number, name=name, color=color, fill=1, visible="yes", active="yes")
    schematic = sub(drawing, "schematic")
    library = sub(sub(schematic, "libraries"), "library", name="trigger-reva")
    symbols = sub(library, "symbols")
    devicesets = sub(library, "devicesets")
    classes = sub(schematic, "classes")
    sub(classes, "class", number=0, name="default", width=0, drill=0)
    parts = sub(schematic, "parts")
    sheet = sub(sub(schematic, "sheets"), "sheet")
    plain = sub(sheet, "plain")
    instances = sub(sheet, "instances")
    sub(sheet, "busses")
    nets = sub(sheet, "nets")
    connections = defaultdict(list)

    svg = ET.Element("svg", {"xmlns": NS, "viewBox": "0 0 2300 1190", "role": "img",
                             "aria-label": "ESP32-C3 flash trigger Rev A schematic"})
    sub(svg, "rect", width="100%", height="100%", fill="#f4f7fa")
    sub(svg, "text", x=35, y=42, fill="#142330", **{"font-size": 26, "font-family": "sans-serif"}).text = "ESP32-C3 flash trigger · Rev A circuit schematic"
    for x, y, heading in SECTIONS:
        sub(plain, "text", x=mm(x), y=mm(y), size="2.25", layer=97).text = heading
        sub(svg, "text", x=35+(x-3)*16, y=65+(63-y)*16, fill="#153957",
            **{"font-size": 16, "font-family": "monospace"}).text = heading

    for x, y, ref, value, pin_text in PARTS:
        pin_list = [item.split(":") for item in pin_text.split()]
        symbol = sub(symbols, "symbol", name=ref)
        bottom = -(len(pin_list)-1) - 0.5
        for x1, y1, x2, y2 in [(-3,0.5,3,0.5),(3,0.5,3,bottom),(3,bottom,-3,bottom),(-3,bottom,-3,0.5)]:
            sub(symbol, "wire", x1=mm(x1), y1=mm(y1), x2=mm(x2), y2=mm(y2), width="0.254", layer=94)
        sub(symbol, "text", x=mm(-3), y=mm(0.8), size="1.42", layer=95).text = ">NAME"
        sub(symbol, "text", x=mm(-0.5), y=mm(0.8), size="1.42", layer=96).text = ">VALUE"
        device_set = sub(devicesets, "deviceset", name=ref, prefix=ref.rstrip("0123456789"), uservalue="yes")
        sub(sub(device_set, "gates"), "gate", name="G$1", symbol=ref, x=0, y=0)
        device = sub(sub(device_set, "devices"), "device", name="")
        sub(sub(device, "technologies"), "technology", name="")
        sub(parts, "part", name=ref, library="trigger-reva", deviceset=ref, device="", value=value)
        sub(instances, "instance", part=ref, gate="G$1", x=mm(x), y=mm(y))

        px, py = 35+(x-3)*16, 65+(63-y)*16
        sub(svg, "rect", x=px-49, y=py-7, width=100, height=16*len(pin_list), rx=3, fill="#fff", stroke="#273a4b")
        sub(svg, "text", x=px-46, y=py-11, fill="#142330", **{"font-size": 12, "font-family": "sans-serif"}).text = ref + "  " + value
        for index, (pin, pad, net) in enumerate(pin_list):
            sub(symbol, "pin", name=pin, x=mm(-5), y=mm(-index), visible="pin", length="middle",
                direction="pas")
            connections[net].append((ref, pin, x - 5, y - index))
            sub(svg, "line", x1=px-60, y1=py+index*16+3, x2=px-49, y2=py+index*16+3, stroke="#217457")
            sub(svg, "text", x=px-63, y=py+index*16+7, fill="#217457", **{"font-size": 11,
                "font-family": "monospace", "text-anchor": "end"}).text = net
            sub(svg, "text", x=px-44, y=py+index*16+7, fill="#142330", **{"font-size": 10,
                "font-family": "monospace"}).text = f"{pad}  {pin}"

    for name, endpoints in sorted(connections.items()):
        net = sub(nets, "net", name=name, **{"class": "0"})
        for part, pin, x, y in endpoints:
            segment = sub(net, "segment")
            sub(segment, "pinref", part=part, gate="G$1", pin=pin)
            sub(segment, "wire", x1=mm(x), y1=mm(y), x2=mm(x-4), y2=mm(y), width="0.1524", layer=91)
            sub(segment, "label", x=mm(x-4), y=mm(y), size="1.37", layer=95)

    path = ROOT / "flash-trigger-rev-a.sch"
    ET.indent(eagle, space="  ")
    path.write_text('<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE eagle SYSTEM "eagle.dtd">\n' +
                    ET.tostring(eagle, encoding="unicode") + "\n")
    with ZipFile(ROOT / "flash-trigger-rev-a-eda.zip", "w", ZIP_DEFLATED) as archive:
        archive.write(path, path.name)
    ET.ElementTree(svg).write(ROOT / "flash-trigger-rev-a.svg", encoding="utf-8", xml_declaration=True)
    print(f"{len(PARTS)} components; {len(connections)} electrical nets")


if __name__ == "__main__":
    create()
