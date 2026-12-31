#!/usr/bin/env python3
"""Pack the S3 splash illustration for the panel's big-endian RGB565 bus."""

from pathlib import Path

from PIL import Image, ImageOps


PROJECT = Path(__file__).resolve().parents[1]
WIDTH, HEIGHT = 196, 226
BACKGROUND = (26, 26, 26)
EDGE_BLEND = 12


def main():
    with Image.open(PROJECT / "assets/boot_splash.png") as source:
        square = ImageOps.fit(source.convert("RGB"), (WIDTH, WIDTH), bleed=0.08)
        # Compensate for the panel's vertical mapping from logical to visible rows.
        artwork = square.resize((WIDTH, HEIGHT), Image.Resampling.LANCZOS)

    packed = bytearray()
    for y in range(HEIGHT):
        for x in range(WIDTH):
            weight = min(x, y, WIDTH - 1 - x, HEIGHT - 1 - y, EDGE_BLEND)
            r, g, b = (
                (value * weight + base * (EDGE_BLEND - weight)) // EDGE_BLEND
                for value, base in zip(artwork.getpixel((x, y)), BACKGROUND)
            )
            packed.extend(((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)).to_bytes(2, "big"))
    (PROJECT / "main/boot_splash.rgb565").write_bytes(packed)


if __name__ == "__main__":
    main()
