#!/usr/bin/env python3
"""Pack the int16 I/Q frames into the RF bank's 32-bit word format."""
from array import array
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "main/ch14_sequence_iq.bin"
DST = ROOT / "main/ch14_packed.bin"
SAMPLES = 16_320
LEGACY_FRAMES = 3

sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT.parent / "rf_ch14_lab" / "tools"))
from make_test_iq import PREFIX, generate, verify

samples = array("h")
samples.frombytes(SRC.read_bytes())
if sys.byteorder != "little":
    samples.byteswap()
if len(samples) != LEGACY_FRAMES * SAMPLES * 2:
    raise SystemExit(f"unexpected sample count {len(samples)}")

shutter_frame = PREFIX + b"\x19\x80\x00"
shutter, extent = generate(shutter_frame)
verify(shutter_frame, shutter, extent)
samples.extend(shutter)

words = array("I", (((i & 0x3FF) | ((q & 0x3FF) << 10))
              for i, q in zip(samples[0::2], samples[1::2])))
if words.itemsize != 4 or len(words) != (LEGACY_FRAMES + 1) * SAMPLES:
    raise SystemExit("unexpected word size")
if sys.byteorder != "little":
    words.byteswap()
DST.write_bytes(words.tobytes())
print(f"wrote {DST} ({len(words)} words, {DST.stat().st_size} bytes)")
