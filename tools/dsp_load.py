#!/usr/bin/env python3
"""What the effect chain costs per audio block, measured by the firmware itself.

The platform's worst-block counter cannot answer this: it mixes the block that re-derives a slot after a
parameter change with the audio blocks, so one number says little. The firmware times each block with the core
cycle counter, keeps the two maxima apart, and counts the audio blocks over the budget (command 0x7F1C).

Usage:  dsp_load.py [--reset] [--settle S]
Needs:  the pedal on USB running the open firmware.
"""
import argparse
import struct
import sys
import time
import pathlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gp5_link as L                                              # noqa: E402

BUDGET = 278000


def load(link, reset=False):
    st, r = L.raw(link, bytes([0x1C, 0x7f, 0, 0]) + (bytes([1, 0, 0, 0]) if reset else b""))
    if not r or len(r) < 4 + 20:
        return None
    return struct.unpack_from("<5I", r, 4)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--reset", action="store_true")
    ap.add_argument("--settle", type=float, default=2.0)
    a = ap.parse_args()
    link = L.open_link()
    if a.reset:
        load(link, reset=True)
    time.sleep(a.settle)
    v = load(link)
    if v is None:
        sys.exit("no answer to 0x7F1C")
    audio, retune, over, blocks, total = v
    mean = total // blocks if blocks else 0
    print(f"blocks {blocks}: average audio {mean} ({100.0 * mean / BUDGET:.1f}% of budget), "
          f"worst {audio} ({100.0 * audio / BUDGET:.1f}%), {over} over budget; "
          f"worst retune {retune} ({100.0 * retune / BUDGET:.1f}%)")
    return 0 if mean <= BUDGET else 1


if __name__ == "__main__":
    sys.exit(main())
