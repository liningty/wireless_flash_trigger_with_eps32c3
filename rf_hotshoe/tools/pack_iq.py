#!/usr/bin/env python3
"""Pack the int16 I/Q frames into the RF bank's 32-bit word format."""
from array import array
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "main/ch14_sequence_iq.bin"
DST = ROOT / "main/ch14_packed.bin"
SAMPLES = 16_320
FRAMES = 3

samples = array("h")
samples.frombytes(SRC.read_bytes())
if sys.byteorder != "little":
    samples.byteswap()
if len(samples) != FRAMES * SAMPLES * 2:
    raise SystemExit(f"unexpected sample count {len(samples)}")

words = array("I", (((i & 0x3FF) | ((q & 0x3FF) << 10))
              for i, q in zip(samples[0::2], samples[1::2])))
if words.itemsize != 4 or len(words) != FRAMES * SAMPLES:
    raise SystemExit("unexpected word size")
DST.write_bytes(words.tobytes())
print(f"wrote {DST} ({len(words)} words, {DST.stat().st_size} bytes)")
