#!/usr/bin/env python3
"""What the chain costs, measured on the pedal from a known state.

Every measurement starts from the same place - all slots off, every model at 0, the level knobs at 100 - so
two runs are comparable. The pedal keeps its state between connections, and an earlier session's settings
silently change what the next measurement says; that is why this tool exists rather than a handful of ad hoc
commands.

The numbers come from the firmware's own report (command 0x7F1C): each block is timed with the core cycle
counter, audio blocks and blocks that re-derive a slot are counted apart.

Usage:  dsp_bench.py slots            what each slot costs, and the whole chain
        dsp_bench.py models SLOT      what each model of one slot costs (DST, AMP, CAB, EQ, MOD, DLY, RVB, N->S)
"""
import sys
import struct
import time
import pathlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gp5_link as L                                              # noqa: E402

BUDGET = 278000
SLOTS = [("Noise Gate", "NR"), ("Pre On", "PRE"), ("Drive On", "DST"), ("Amp On", "AMP"), ("Cab On", "CAB"),
         ("EQ On", "EQ"), ("Mod On", "MOD"), ("Delay On", "DLY"), ("Reverb On", "RVB"), ("Tone On", "N->S")]
MODELS = {"DST": "Drive", "AMP": "Amp", "CAB": "Cab", "EQ": "EQ", "MOD": "Mod", "DLY": "Delay", "RVB": "Reverb",
          "N->S": "Tone Catch"}


def load(link, reset=False):
    st, r = L.raw(link, bytes([0x1C, 0x7f, 0, 0]) + (bytes([1, 0, 0, 0]) if reset else b""))
    return struct.unpack_from("<6I", r, 4) if r and len(r) >= 28 else None


def measure(link, settle=1.2):
    load(link, reset=True)
    time.sleep(settle)
    a, rt, over, blocks, total, retune_n = load(link)
    return (total // blocks if blocks else 0), blocks, over


def quiet(link):
    """A known state: every slot off, every model at 0, the level knobs up."""
    for name, _ in SLOTS:
        L.ask(link, [0x7E, 0x10, *ids_of(link, name), *struct.pack("<i", 0)], 0.15)
    for name in MODELS.values():
        if name in ids_all(link):
            L.ask(link, [0x7E, 0x10, *ids_of(link, name), *struct.pack("<i", 0)], 0.15)
    for name in ("Amp VOL", "EQ VOL", "Cab VOL", "Pre VOL", "Mod VOL"):
        if name in ids_all(link):
            L.ask(link, [0x7E, 0x10, *ids_of(link, name), *struct.pack("<i", 100)], 0.15)
    time.sleep(0.4)


def ids_all(link):
    return {q["name"]: q["id"] for q in L.params(link)}


def ids_of(link, name):
    i = ids_all(link)[name]
    return i & 0xFF, i >> 8


def setp(link, name, value):
    L.ask(link, [0x7E, 0x10, *ids_of(link, name), *struct.pack("<i", value)], 0.2)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    link = L.open_link()
    quiet(link)
    if sys.argv[1] == "slots":
        base, _, _ = measure(link)
        print(f"base (every slot off)      {base:7d} cycles")
        for name, label in SLOTS:
            setp(link, name, 1)
            time.sleep(0.2)
            c, blocks, over = measure(link)
            print(f"  {label:<4} {name:<11} {c:7d} cycles  (+{c - base:6d})  {100.0 * c / BUDGET:5.1f}%  over {over}/{blocks}")
            setp(link, name, 0)
        for name, _ in SLOTS:
            setp(link, name, 1)
        time.sleep(0.3)
        c, blocks, over = measure(link, 2.0)
        print(f"whole chain                {c:7d} cycles  {100.0 * c / BUDGET:5.1f}% of budget, "
              f"{over}/{blocks} blocks over")
    elif sys.argv[1] == "models" and len(sys.argv) > 2:
        label = sys.argv[2].upper()
        on = [n for n, l in SLOTS if l == label][0]
        model = MODELS[label]
        names = [q["name"] for q in L.params(link)]
        setp(link, on, 1)
        count = len([q for q in L.params(link) if q["group"] == next(x["group"] for x in L.params(link) if x["name"] == model)])
        for k in range(count):
            setp(link, model, k)
            time.sleep(0.2)
            c, blocks, over = measure(link, 0.9)
            print(f"  {label} model {k:2d}  {c:7d} cycles  {100.0 * c / BUDGET:5.1f}%")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
