#!/usr/bin/env python3
"""Check that each model in a block produces its own sound, through the platform's own commands.

For every value of a block's model parameter it sets the model (7E 10), waits a moment, and reads the DSP's
self-test report (0x7F11: the chain's output level and fundamental with the test tone in). Two models that
measure the same are reported: either they are the same model twice, or one of them does nothing.

Usage: model_sweep.py [--slot DST] [--tol 0.002]
Slots: NR PRE DST AMP CAB EQ MOD DLY RVB NS
"""
import argparse
import struct
import sys
import time
import pathlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gp5_link as L                                              # noqa: E402

SLOTS = ("NR", "PRE", "DST", "AMP", "CAB", "EQ", "MOD", "DLY", "RVB", "NS")


def self_test(link):
    """out_rms and the fundamental, x1e-6 of full scale (the DSP's own measurement)."""
    st, r = L.raw(link, bytes([0x11, 0x7f]), wait_ms=1200)
    if not r or len(r) < 24:
        return None
    in_rms, out_rms, fund = struct.unpack_from("<3i", r, 4)
    return out_rms, fund


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--slot", default="DST", choices=SLOTS)
    ap.add_argument("--tol", type=float, default=0.002, help="relative difference that counts as different")
    a = ap.parse_args()

    link = L.open_link()
    ps = L.params(link)
    want = {"NR": "Noise Gate", "PRE": "Pre", "DST": "Drive", "AMP": "Amp", "CAB": "Cab",
            "EQ": "EQ", "MOD": "Mod", "DLY": "Delay", "RVB": "Reverb", "NS": "Tone Catch"}[a.slot]
    model = next((p for p in ps if p["name"] == want), None)
    if model is None:
        sys.exit(f"this firmware has no {want!r} parameter")
    others = [p for p in ps if p["group"] == model["group"] and p["id"] != model["id"]]
    for p in others:                                    # the model is the only thing that changes
        if p["name"].endswith(" On"):
            L.ask(link, [0x7E, 0x10, p["id"] & 0xFF, p["id"] >> 8, *struct.pack("<i", 1)])
    seen, rows = {}, []
    for v in range(model["min"], model["max"] + 1):
        L.ask(link, [0x7E, 0x10, model["id"] & 0xFF, model["id"] >> 8, *struct.pack("<i", v)])
        time.sleep(0.35)
        got = self_test(link)
        if got is None:
            sys.exit("no self-test report: is the pedal running this firmware?")
        rows.append((v, got))
        key = (round(got[0] / max(got[0], 1) * 1.0, 3), got[0])
        seen.setdefault(got, []).append(v)
    print(f"{a.slot}: {len(rows)} models")
    for v, (rms, fund) in rows:
        print(f"  {v:3d}  out {rms:8d}  fund {fund:8d}")
    same = [vs for vs in seen.values() if len(vs) > 1]
    if same:
        print(f"{len(same)} group(s) of models measure the same:")
        for vs in same:
            print("  models", vs)
        return 1
    print("every model measures differently")
    return 0


if __name__ == "__main__":
    sys.exit(main())
