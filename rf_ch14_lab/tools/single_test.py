#!/usr/bin/env python3
"""Check the CH14 firmware, set manual power, and optionally send one TEST."""

import argparse
import re
import time

import serial

READY = b"READY CH14 ID=OFF carrier=2434500 kHz; UART commands: POWER and FIRE CH14"
OLD_READY = b"READY CH14 ID=OFF carrier=2434500 kHz; UART command: FIRE CH14"
FIRE_COMPLETE = re.compile(rb"TX COMPLETE CH14 ID=OFF: one logical TEST; gates=(\d+(?:/\d+){4}) us")
POWER_COMPLETE = re.compile(rb"POWER TX COMPLETE CH14 ID=OFF group=([A-E]) power=(\S+) "
                            rb"value=0x([0-9A-F]{2}); gates=(\d+(?:/\d+){3}) us")
LEVELS = {f"1/{1 << stop}": stop * 10 for stop in range(10)}


def power_value(label):
    stop, separator, trim = label.partition("+")
    if stop not in LEVELS or (separator and (stop == "1/1" or not re.fullmatch(r"0\.[1-9]", trim))):
        raise argparse.ArgumentTypeError("use a whole stop from 1/1 to 1/512, optionally with +0.1 to +0.9")
    return LEVELS[stop] - (int(trim[-1]) if separator else 0)


def console_lines(port, duration):
    deadline = time.monotonic() + duration
    while time.monotonic() < deadline:
        line = port.readline().strip()
        if line:
            print(line.decode("utf-8", errors="replace"), flush=True)
            yield line


def send_and_read(port, command, pattern):
    print(f"Sending {command}", flush=True)
    port.write(command.encode("ascii") + b"\n")
    port.flush()
    for line in console_lines(port, 10):
        if b"FAILED" in line:
            raise SystemExit("Transmission command failed. No retry was sent.")
        report = pattern.fullmatch(line)
        if report:
            return report
    raise SystemExit(f"No TX completion received for {command}. No retry was sent.")


def check_gates(gates, minimum):
    if not all(minimum <= int(gate) < 408 for gate in gates.split(b"/")):
        raise SystemExit("RF playback timing was outside the expected range. No retry was sent.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="USB-UART device")
    parser.add_argument("--fire", action="store_true", help="send a single TEST after checking the boot banner")
    parser.add_argument("--group", choices=list("ABCDE"), default="A")
    parser.add_argument("--power", nargs="+", metavar="LEVEL", help="send one or more manual settings in order")
    parser.add_argument("--hold", type=int, default=0, metavar="SECONDS", help="pause after each power setting")
    args = parser.parse_args()
    if args.hold < 0:
        parser.error("--hold cannot be negative")
    try:
        settings = [(label, power_value(label)) for label in args.power or []]
    except argparse.ArgumentTypeError as exc:
        parser.error(str(exc))

    with serial.Serial(baudrate=115200, timeout=0.2, write_timeout=2, exclusive=True) as port:
        port.port = args.port
        port.dtr = False
        port.rts = False
        port.open()
        # WCH auto-reset circuit: DTR deasserted keeps BOOT high, RTS pulses EN.
        port.rts = True
        time.sleep(0.1)
        port.reset_input_buffer()
        port.rts = False
        banners = (READY,) if settings else (READY, OLD_READY)
        if not any(line in banners for line in console_lines(port, 8)):
            raise SystemExit("Expected boot banner missing. No RF command sent.")

        for label, value in settings:
            report = send_and_read(port, f"POWER {args.group} {label}", POWER_COMPLETE)
            if (report[1].decode(), report[2].decode(), int(report[3], 16)) != (args.group, label, value):
                raise SystemExit("The firmware reported a different power setting.")
            check_gates(report[4], minimum=397)
            time.sleep(args.hold)
        if args.fire:
            report = send_and_read(port, "FIRE CH14", FIRE_COMPLETE)
            check_gates(report[1], minimum=393)


if __name__ == "__main__":
    main()
