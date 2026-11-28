#!/usr/bin/env python3
"""Import Valeton's factory presets into this firmware's preset slots.

The vendor's preset bank (the 0x65 section of the stock image: 180 records of 1024 bytes, fifty of them named)
holds, for each preset, the effect in every chain slot and that effect's knob positions. The effect ids are the
same catalogue ids the pedal's models were built from, so a preset maps onto our parameters by name: the
catalogue entry says which knobs the effect has and over what range, and this firmware's block parameter table
says which of ours they are.

Measured record layout (corroborated against all fifty live presets):
    0x00  magic a5 5a, version, length
    0x0a  name, 16 bytes, NUL padded
    0x1d  nine chain slot ids - the order the parameter blocks follow
    0x26  u32 0x1b
    0x2a  nine effect ids, little-endian u32, one per catalogue slot
    0x4e  ten blocks of eight float32: block 0 is the noise gate, block i is chain slot ids[i-1]

What is faithful: which effect is in each block, and where its knobs sat. What is not: the sound - our models
are rebuilt from the catalogue's descriptions, not from the vendor's DSP - and knobs with no counterpart here.

Usage:
  import_presets.py --list                      the named presets in the bank
  import_presets.py --dry-run [--count 16]      what each preset would set, without touching the pedal
  import_presets.py --write [--count 16]        write them into the pedal's preset slots
"""
import argparse
import json
import pathlib
import struct
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gp5_link as L                                              # noqa: E402

RESEARCH = pathlib.Path("/home/egor/Desktop/gp-5-research")
BANK = RESEARCH / "work" / "parts" / "p5_65.bin"
CATALOGUE = RESEARCH / "work" / "catalogue" / "gp5_effects.json"
NAMES_H = pathlib.Path(__file__).resolve().parent.parent / "firmwares" / "gp5fx" / "nds32" / "model_names.h"
PARAMS_H = pathlib.Path(__file__).resolve().parent.parent / "firmwares" / "gp5fx" / "params.h"

RECORD, NAME_AT, SLOTS_AT, IDS_AT, BLOCKS_AT = 1024, 0x0A, 0x1D, 0x2A, 0x4E
BLOCKS = 10

# our parameter per catalogue knob name, by the catalogue's slot name. A knob not here has no counterpart.
KNOBS = {
    "NR": {"THRE": "NR_THRE"},
    "PRE": {"Gain": "PRE_GAIN", "VOL": "PRE_VOL", "Sustain": "PRE_SUSTAIN", "Attack": "PRE_ATTACK",
            "Clip": "PRE_CLIP", "Bright": "PRE_BRIGHT", "+3dB": "PRE_PLUS3", "Bass": "PRE_BASS",
            "Treble": "PRE_TREBLE", "Sense": "PRE_SENSE", "Range": "PRE_RANGE", "Q": "PRE_Q",
            "Mode": "PRE_MODE", "Depth": "PRE_DEPTH", "Rate": "PRE_RATE", "Low": "PRE_LOW",
            "High": "PRE_HIGH", "Up": "PRE_UP", "Down": "PRE_DOWN", "Detune": "PRE_DET",
            "Mix": "PRE_MIX", "Dry": "PRE_DRY"},
    "DST": {"Gain": "DST_GAIN", "Tone": "DST_TONE", "VOL": "DST_VOL", "Blend": "DST_BLEND",
            "Bass": "DST_BASS", "Treble": "DST_TREBLE"},
    "AMP": {"Gain": "AMP_GAIN", "VOL": "AMP_VOL", "PRES": "AMP_PRES", "Bass": "AMP_BASS",
            "Middle": "AMP_MID", "Treble": "AMP_TREBLE", "Bright": "AMP_BRIGHT"},
    "CAB": {"VOL": "CAB_VOL"},
    "EQ": {"125Hz": "EQ_B1", "400Hz": "EQ_B2", "800Hz": "EQ_B3", "1.6kHz": "EQ_B4", "4kHz": "EQ_B5",
           "100Hz": "EQ_B1", "500Hz": "EQ_B2", "1kHz": "EQ_B3", "3kHz": "EQ_B4", "VOL": "EQ_VOL"},
    "MOD": {"Depth": "MOD_DEPTH", "Rate": "MOD_RATE", "Tone": "MOD_TONE", "VOL": "MOD_VOL",
            "P.Delay": "MOD_PDELAY", "F.Back": "MOD_FBACK", "Bias": "MOD_BIAS"},
    "DLY": {"Mix": "DLY_MIX", "Time": "DLY_TIME", "F.Back": "DLY_FB", "Feedback": "DLY_FB",
            "Trail": "DLY_TRAIL", "R-Mix": "DLY_RMIX", "Freq": "DLY_FREQ", "Tone": "DLY_TONE",
            "S-Depth": "DLY_SDEPTH", "S-Rate": "DLY_SRATE"},
    "RVB": {"Mix": "RVB_MIX", "Decay": "RVB_DECAY", "Damp": "RVB_DAMP", "Trail": "RVB_TRAIL",
            "Mod": "RVB_MOD"},
    "N→S": {"Gain": "NS_GAIN", "VOL": "NS_VOL", "Bass": "NS_BASS", "Middle": "NS_MID", "Treble": "NS_TREBLE"},
}
MODEL_PARAM = {"PRE": "PRE", "DST": "DST", "AMP": "AMP", "CAB": "CAB", "EQ": "EQ", "MOD": "MOD",
               "DLY": "DLY", "RVB": "RVB", "N→S": "NS"}
SLOT_ON = {"NR": "NR_ON", "PRE": "PRE_ON", "DST": "DST_ON", "AMP": "AMP_ON", "CAB": "CAB_ON",
           "EQ": "EQ_ON", "MOD": "MOD_ON", "DLY": "DLY_ON", "RVB": "RVB_ON", "N→S": "NS_ON"}
# chain slot id (the record's own numbering) -> catalogue slot
SLOT_NAME = {0: "NR", 1: "PRE", 2: "DST", 3: "AMP", 4: "CAB", 5: "EQ", 6: "MOD", 7: "DLY", 8: "RVB", 9: "N→S"}


def model_names():
    import re
    text = NAMES_H.read_text()
    out = {}
    for slot, key in MODEL_PARAM.items():
        m = re.search(r'static const char \*const ' + key.lower() + r'_names\[\] = \{(.*?)\};', text, re.S)
        if m:
            out[slot] = re.findall(r'"([^"]*)"', m.group(1))
    return out


def param_ids():
    """{params.h macro name: parameter id}: the ids are the order the P()/C() entries are declared in."""
    import re
    text = PARAMS_H.read_text()
    body = text[text.index("GP5_PARAMS"):]
    names = re.findall(r'[PC]\(\s*([A-Z0-9_]+)\s*,', body)
    return {n: i for i, n in enumerate(names)}


def catalogue():
    cat = json.loads(CATALOGUE.read_text())
    effects, knobs = {}, {}
    for s in cat:
        for e in s["effects"]:
            effects[e["fxid"]] = (s["slot"], e["title"])
            knobs[(s["slot"], e["title"])] = e["params"]
    return effects, knobs


def presets():
    data = BANK.read_bytes()
    out = []
    for n in range(len(data) // RECORD):
        rec = data[n * RECORD:(n + 1) * RECORD]
        if rec[:2] != b"\xa5\x5a":
            continue
        name = rec[NAME_AT:NAME_AT + 16].split(b"\0")[0].decode("ascii", "replace").strip()
        if not name or not name.isprintable():
            continue
        ids = [struct.unpack_from("<I", rec, IDS_AT + 4 * k)[0] for k in range(9)]
        chain = list(rec[SLOTS_AT:SLOTS_AT + 9])
        vals = [struct.unpack_from("<f", rec, BLOCKS_AT + 4 * k)[0] for k in range(BLOCKS * 8)]
        out.append((name, ids, chain, vals))
    return out


def scale(value, lo, hi, plo, phi):
    if hi <= lo:
        return plo
    v = plo + (value - lo) * (phi - plo) / (hi - lo)
    return int(round(max(plo, min(phi, v))))


def plan(ids, chain, vals, effects, knobs, names, table):
    """[(our parameter name, value)], plus the effects that have no model here"""
    sets, unknown = [], []
    for b in range(BLOCKS):
        block = vals[8 * b:8 * b + 8]
        if b == 0:
            slot, title = "NR", "AI Gate"
        else:
            fx = ids[b - 1]
            if fx not in effects:
                unknown.append(f"block {b}: effect 0x{fx:08X} not in the catalogue")
                continue
            slot, title = effects[fx]
        kn = knobs.get((slot, title), [])
        if b == 0 and not kn:
            continue
        want_model = title
        if slot in MODEL_PARAM:
            models = names.get(slot, [])
            if want_model not in models:
                unknown.append(f"{slot}: {want_model!r} has no model here")
                continue
            sets.append((f"{MODEL_PARAM[slot]}_MODEL", models.index(want_model)))
        if slot in SLOT_ON:
            sets.append((SLOT_ON[slot], 1))
        for i, p in enumerate(kn):
            if i >= 8:
                break
            ours = KNOBS.get(slot, {}).get(p["name"])
            if ours is None or ours not in table:
                continue
            v = scale(block[i], float(p["min"]), float(p["max"]), table[ours]["min"], table[ours]["max"])
            sets.append((ours, v))
    return sets, unknown


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--write", action="store_true")
    ap.add_argument("--count", type=int, default=10,
                    help="how many to import (the store holds about ten: one 4 KB sector, ~350 bytes a record)")
    ap.add_argument("--from", dest="first", type=int, default=0, help="first preset to import")
    a = ap.parse_args()

    bank = presets()
    if a.list:
        for n, (name, *_rest) in enumerate(bank):
            print(f"{n:3d}  {name}")
        return 0

    effects, knobs = catalogue()
    names = model_names()
    chosen = bank[a.first:a.first + a.count]
    if not chosen:
        sys.exit("no presets in the bank: is the research directory present?")

    if a.dry_run:
        table = {k: {"min": -100000, "max": 100000} for k in ("x",)}      # only for the structural check
        print(f"{len(bank)} named presets; the {len(chosen)} from #{a.first}:")
        for name, ids, chain, vals in chosen:
            fx = [(effects.get(i, ('??', f'0x{i:08X}'))[0], effects.get(i, ('??', f'0x{i:08X}'))[1]) for i in ids]
            print(f"  {name:<12} " + " | ".join(f"{s}:{t}" for s, t in fx))
        return 0

    link = L.open_link()
    ids = param_ids()
    table = {name: {"id": i, "min": 0, "max": 100} for name, i in ids.items()}
    for p in L.params(link):                        # the ranges come from the pedal itself
        if p["id"] in ids.values():
            for name, i in ids.items():
                if i == p["id"]:
                    table[name].update(min=p["min"], max=p["max"])
                    break
    written = 0
    for n, (name, ids, chain, vals) in enumerate(chosen):
        sets, unknown = plan(ids, chain, vals, effects, knobs, names, table)
        applied = 0
        for key, value in sets:
            p = table.get(key)
            if p is None:
                continue
            value = max(p["min"], min(p["max"], value))
            L.ask(link, [0x7E, 0x10, p["id"] & 0xFF, p["id"] >> 8, *struct.pack("<i", value)])
            applied += 1
        # The pedal saves the live sound to flash on its own a moment after a change; a preset save that lands
        # while that is in progress does not survive. Let it settle, then save, then check the slot loads.
        time.sleep(2.5)
        ok = L.ask(link, [0x7E, 0x17, 2, n])                # save the sound into preset slot n
        if not ok or ok[2] != 1:
            time.sleep(1.0)
            ok = L.ask(link, [0x7E, 0x17, 2, n])
        nm = name[:12].encode("ascii", "replace")           # the pedal's slots carry names: give it the vendor's
        L.ask(link, [0x7E, 0x17, 4, n, *nm])
        check = L.ask(link, [0x7E, 0x17, 1, n])
        if not check or check[2] != 1:
            print(f"      slot {n} did not read back; saving it again")
            time.sleep(1.0)
            L.ask(link, [0x7E, 0x17, 2, n])
            L.ask(link, [0x7E, 0x17, 4, n, *nm])
        written += 1
        note = f", {len(unknown)} without a model here" if unknown else ""
        print(f"  preset {n:2d}: {name:<12} {applied} settings{note}")
        for u in unknown:
            print(f"      {u}")
    print(f"wrote {written} presets")
    return 0


if __name__ == "__main__":
    sys.exit(main())
