#!/usr/bin/env python3
"""Render 2x mockups of the 240x320 six-group UI with the firmware font."""

import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

S = 4
OUT = 2
W, H = 240, 320
FONT = None

BG = (13, 21, 28)
CARD = (24, 38, 48)
RAISED = (39, 57, 68)
WHITE = (241, 248, 250)
MUTED = (173, 194, 204)
MINT = (126, 242, 201)
AMBER = (255, 198, 130)
RED = (255, 153, 158)
DARK = (13, 21, 28)


def box(x, y, w, h):
    return (x * S, y * S, (x + w) * S, (y + h) * S)


class Canvas:
    def __init__(self, path):
        self.path = path
        self.image = Image.new("RGB", (W * S, H * S), BG)
        self.draw = ImageDraw.Draw(self.image)

    def rounded(self, x, y, w, h, color, radius=4):
        self.draw.rounded_rectangle(box(x, y, w, h), radius=radius * S, fill=color)

    def fill(self, x, y, w, h, color):
        self.draw.rectangle(box(x, y, w, h), fill=color)

    def text(self, x, y, size, text, color, anchor="lt"):
        self.draw.text((x * S, y * S), text, font=ImageFont.truetype(FONT, size * S),
                       fill=color, anchor=anchor)

    def centered(self, x, y, w, h, size, text, color):
        self.draw.text(((x + w / 2) * S, (y + h / 2) * S), text,
                       font=ImageFont.truetype(FONT, size * S), fill=color, anchor="mm")

    def button(self, x, y, w, h, size, text, surface, ink, radius=4):
        self.rounded(x, y, w, h, surface, radius)
        self.centered(x, y, w, h, size, text, ink)

    def save(self):
        small = self.image.resize((W * OUT, H * OUT), Image.LANCZOS)
        Path(self.path).parent.mkdir(parents=True, exist_ok=True)
        small.save(self.path)


def header(c, channel="CH14", home=True):
    if not home:
        c.button(176, 10, 52, 26, 14, "返回", CARD, MUTED)
        return
    c.text(12, 8, 22, "神牛引闪", WHITE)
    c.button(116, 10, 64, 26, 14, channel, CARD, MINT)
    c.button(186, 10, 42, 26, 14, "设置", CARD, MUTED)


def status(c):
    c.rounded(12, 46, 216, 78, CARD)
    c.fill(12, 54, 3, 62, MINT)
    c.text(26, 54, 22, "热靴就绪", MINT)
    c.text(26, 84, 14, "等待相机快门", MUTED)
    c.text(26, 104, 14, "热靴触发 12 次 · 上次 0.4ms", MUTED)


def tile(c, index, mode, value):
    x = 10 + (index % 3) * 76
    y = 130 + (index // 3) * 60
    if mode == "手动":
        accent = MINT
    elif mode == "TTL":
        accent = AMBER
    else:
        accent = MUTED
    c.rounded(x, y, 68, 54, CARD)
    c.text(x + 7, y + 4, 22, chr(ord("A") + index), accent)
    c.text(x + 30, y + 9, 14, mode, accent)
    c.text(x + 7, y + 32, 14, value, WHITE if mode != "关闭" else MUTED)


def home(path):
    c = Canvas(path)
    header(c)
    status(c)
    tile(c, 0, "手动", "1/128")
    tile(c, 1, "TTL", "1/64")
    tile(c, 2, "关闭", "不参与")
    tile(c, 3, "关闭", "不参与")
    tile(c, 4, "关闭", "不参与")
    tile(c, 5, "关闭", "不参与")
    c.button(10, 252, 148, 48, 22, "试闪", MINT, DARK)
    c.button(168, 252, 62, 48, 18, "连拍", CARD, MUTED)
    c.save()


def group(path, letter, mode, level_index, count=10):
    c = Canvas(path)
    header(c, home=False)
    c.text(12, 8, 22, f"{letter} 组", WHITE)
    modes = ["手动", "TTL", "关闭"]
    for index, name in enumerate(modes):
        selected = name == mode
        blocked = index == 1 and letter in "DEF"
        surface = (MINT if mode == "手动" else AMBER if mode == "TTL" else MUTED) if selected else CARD
        ink = DARK if selected else MUTED if blocked else WHITE
        c.button(10 + index * 76, 52, 68, 40, 18, name, surface, ink)
    hint = "手动功率 · 点选立即下发" if mode == "手动" else "TTL 固定档位 · 无相机测光"
    c.text(12, 100, 14, hint, MUTED)
    table = ["1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/128", "1/256", "1/512"]
    for index in range(count):
        x = 12 if index % 2 == 0 else 126
        y = 124 + (index // 2) * 37
        current = index == level_index
        c.button(x, y, 102, 34, 18, table[index], MINT if current else CARD,
                 DARK if current else WHITE)
    c.save()


def settings(path):
    c = Canvas(path)
    header(c, home=False)
    c.text(12, 8, 22, "设置", WHITE)
    rows = [
        ("频道", "CH14", MINT),
        ("触发序列", "快速", MINT),
        ("热靴触发", "开", MINT),
        ("同步间隔", "1 ms", MUTED),
        ("屏幕亮度", "高", MUTED),
        ("开机下发", "开", MINT),
        ("恢复默认", ">", RED),
    ]
    for index, (label, value, ink) in enumerate(rows):
        y = 50 + index * 38
        c.rounded(12, y, 216, 34, CARD)
        c.text(22, y + 8, 14, label, WHITE)
        c.text(216, y + 8, 14, value, ink, anchor="rt")
    c.save()


def burst(path):
    c = Canvas(path)
    header(c, home=False)
    c.text(12, 8, 22, "连拍设置", WHITE)
    c.text(12, 40, 14, "按固定间隔触发多次试闪", MUTED)
    c.rounded(12, 60, 216, 56, CARD)
    c.text(24, 74, 14, "次数", MUTED)
    c.centered(84, 68, 56, 36, 22, "3", MINT)
    c.button(150, 72, 34, 32, 18, "-", RAISED, WHITE)
    c.button(188, 72, 34, 32, 18, "+", RAISED, WHITE)
    c.rounded(12, 128, 216, 56, CARD)
    c.text(24, 142, 14, "间隔", MUTED)
    c.centered(78, 136, 68, 36, 22, "0.5s", MINT)
    c.button(150, 140, 34, 32, 18, "-", RAISED, WHITE)
    c.button(188, 140, 34, 32, 18, "+", RAISED, WHITE)
    c.text(12, 198, 14, "共 3 次，间隔 500 ms", MUTED)
    c.button(12, 232, 216, 44, 22, "开始连拍", MINT, DARK)
    c.text(12, 292, 14, "连拍期间热靴仍可触发", MUTED)
    c.save()


def channel(path):
    c = Canvas(path)
    header(c, home=False)
    c.text(12, 8, 22, "频道", WHITE)
    c.text(12, 40, 14, "灯体也要设为同一频道", MUTED)
    c.rounded(60, 76, 120, 82, CARD)
    c.text(78, 86, 14, "CH", MUTED)
    c.centered(60, 104, 120, 46, 22, "14", MINT)
    c.button(30, 180, 70, 60, 22, "-", RAISED, WHITE)
    c.button(140, 180, 70, 60, 22, "+", RAISED, WHITE)
    for index, value in enumerate((8, 14, 22, 30)):
        x = 12 + index * 54
        current = value == 14
        c.button(x, 256, 48, 36, 18, str(value), MINT if current else CARD,
                 DARK if current else WHITE)
    c.save()


def reset(path):
    c = Canvas(path)
    header(c, home=False)
    c.text(12, 8, 22, "恢复默认", WHITE)
    c.text(12, 76, 22, "恢复出厂设置？", WHITE)
    c.text(12, 120, 14, "频道 CH14，A/B 手动 1/128", MUTED)
    c.text(12, 140, 14, "C-F 关闭，热靴开启，亮度高", MUTED)
    c.button(12, 200, 100, 44, 18, "取消", CARD, WHITE)
    c.button(128, 200, 100, 44, 18, "恢复", RED, DARK)
    c.save()


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("font")
    cli.add_argument("--out", default=str(Path(__file__).resolve().parent.parent / "docs/ui"))
    args = cli.parse_args()
    FONT = args.font
    out = Path(args.out)
    home(out / "home.png")
    group(out / "group_a.png", "A", "手动", 7, 8)
    group(out / "group_b_ttl.png", "B", "TTL", 6)
    settings(out / "settings.png")
    burst(out / "burst.png")
    channel(out / "channel.png")
    reset(out / "reset.png")
    print("done")
