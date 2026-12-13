#!/usr/bin/env python3
"""Read and verify a complete stock 8 MiB ESP32-C3 flash image with esptool 4.x."""
import argparse
import hashlib
import os
from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

import esptool

FLASH_SIZE = 8 * 1024 * 1024
CHUNK = 512 * 1024


def connect(port, rate):
    rom = esptool.detect_chip(port, 115200, connect_attempts=3)
    if rom.CHIP_NAME != "ESP32-C3":
        rom._port.close()
        raise RuntimeError(f"Expected ESP32-C3, received {rom.CHIP_NAME}")
    stub = rom.run_stub()
    stub.change_baud(rate)
    return stub


def disconnect(device):
    if device is not None:
        try:
            device.hard_reset()
        finally:
            device._port.close()


def capture(port):
    device = None
    baud = 460800
    image = bytearray()
    try:
        device = connect(port, baud)
        while len(image) < FLASH_SIZE:
            try:
                block = device.read_flash(len(image), CHUNK)
            except esptool.FatalError as error:
                if baud == 230400:
                    raise
                print(f"UART transfer retry at 230400: {error}", flush=True)
                disconnect(device)
                device = None
                baud = 230400
                device = connect(port, baud)
                continue
            if len(block) != CHUNK:
                raise RuntimeError("Unexpected flash block length")
            image.extend(block)
            print(f"Read {len(image) // 1024}/{FLASH_SIZE // 1024} KiB", flush=True)
        reference = device.flash_md5sum(0, FLASH_SIZE)
        if isinstance(reference, bytes):
            reference = reference.hex() if len(reference) == 16 else reference.decode("ascii")
        if hashlib.md5(image).hexdigest() != reference.lower():
            raise RuntimeError("Device MD5 does not match the backup")
    finally:
        disconnect(device)

    if image[0] != 0xE9 or image[0x8000:0x8002] != bytes.fromhex("aa50") or image[0x10000] != 0xE9:
        raise RuntimeError("Unexpected bootloader, partition table or app header")
    return image


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("port")
    cli.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "backups")
    args = cli.parse_args()

    os.umask(0o077)
    args.output.mkdir(mode=0o700, parents=True, exist_ok=True)
    image = capture(args.port)
    label = datetime.now(ZoneInfo("Asia/Shanghai")).strftime("%Y%m%d-%H%M%S")
    path = args.output / f"esp32c3-original-{label}-8MiB.bin"
    with path.open("xb") as stream:
        stream.write(image)
        stream.flush()
        os.fsync(stream.fileno())
    sha = hashlib.sha256(path.read_bytes()).hexdigest()
    if sha != hashlib.sha256(image).hexdigest():
        raise RuntimeError("On-disk SHA-256 does not match the verified capture")
    path.with_suffix(".sha256").write_text(f"{sha}  {path.name}\n")
    print(f"Verified full-flash backup: {path} ({len(image)} bytes)", flush=True)
    print(f"SHA-256: {sha}", flush=True)


if __name__ == "__main__":
    main()
