#!/usr/bin/env python3
"""Generate the app-block parameter maps for the effect slots from the pedal's own catalogue.

The app writes a patch as (block, parameter, value). Which knob a parameter index means depends on the
model in that slot, and the catalogue (tools/valeton/catalogue.json, decoded from the official app) is the
authority: it lists each model's controls in order. This script turns that into C tables, so the mapping is
data rather than a hand-typed guess.

Output: firmwares/gp5fx/nds32/effect_maps.h
"""
import json
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
CATALOGUE = HERE / "catalogue.json"
OUT = ROOT / "firmwares" / "gp5fx" / "nds32" / "effect_maps.h"

# catalogue control name -> the firmware parameter that stands in for it
NAME_MAP = {
    "gain": "GP5_P_DST_GAIN", "gain 1": "GP5_P_DST_GAIN", "gain 2": "GP5_P_DST_GAIN",
    "fuzz": "GP5_P_DST_GAIN",
    "tone": "GP5_P_DST_TONE", "filter": "GP5_P_DST_TONE", "tone cut": "GP5_P_DST_TONE",
    "vol": "GP5_P_DST_VOL", "volume": "GP5_P_DST_VOL",
    "blend": "GP5_P_DST_BLEND", "bass": "GP5_P_DST_BASS", "treble": "GP5_P_DST_TREBLE",
}
AMP_MAP = {
    "gain": "GP5_P_AMP_GAIN", "gain 1": "GP5_P_AMP_GAIN", "gain 2": "GP5_P_AMP_GAIN",
    "bass": "GP5_P_AMP_BASS", "middle": "GP5_P_AMP_MID", "mid": "GP5_P_AMP_MID",
    "treble": "GP5_P_AMP_TREBLE", "tone": "GP5_P_AMP_TREBLE", "tone cut": "GP5_P_AMP_TREBLE",
    "pres": "GP5_P_AMP_PRES", "presence": "GP5_P_AMP_PRES",
    "vol": "GP5_P_AMP_VOL", "volume": "GP5_P_AMP_VOL",
    "bright": "GP5_P_AMP_BRIGHT",
}
MOD_MAP = {
    "depth": "GP5_P_MOD_DEPTH", "rate": "GP5_P_MOD_RATE", "tone": "GP5_P_MOD_TONE",
    "vol": "GP5_P_MOD_VOL", "volume": "GP5_P_MOD_VOL", "p.delay": "GP5_P_MOD_PDELAY",
    "f.back": "GP5_P_MOD_FBACK", "bias": "GP5_P_MOD_BIAS",
}
DLY_MAP = {
    "mix": "GP5_P_DLY_MIX", "time": "GP5_P_DLY_TIME", "f.back": "GP5_P_DLY_FB",
    "feedback": "GP5_P_DLY_FB", "trail": "GP5_P_DLY_TRAIL", "tone": "GP5_P_DLY_TONE",
    "r-mix": "GP5_P_DLY_RMIX", "freq": "GP5_P_DLY_FREQ", "s-depth": "GP5_P_DLY_SDEPTH",
    "s-rate": "GP5_P_DLY_SRATE",
}
RVB_MAP = {
    "mix": "GP5_P_RVB_MIX", "decay": "GP5_P_RVB_DECAY", "damp": "GP5_P_RVB_DAMP",
    "trail": "GP5_P_RVB_TRAIL", "mod": "GP5_P_RVB_MOD",
}
PRE_MAP = {
    "sustain": "GP5_P_PRE_SUSTAIN", "vol": "GP5_P_PRE_VOL", "volume": "GP5_P_PRE_VOL",
    "attack": "GP5_P_PRE_ATTACK", "clip": "GP5_P_PRE_CLIP", "gain": "GP5_P_PRE_GAIN",
    "bright": "GP5_P_PRE_BRIGHT", "+3db": "GP5_P_PRE_PLUS3", "bass": "GP5_P_PRE_BASS",
    "treble": "GP5_P_PRE_TREBLE", "sense": "GP5_P_PRE_SENSE", "range": "GP5_P_PRE_RANGE",
    "q": "GP5_P_PRE_Q", "mix": "GP5_P_PRE_MIX", "mode": "GP5_P_PRE_MODE",
    "depth": "GP5_P_PRE_DEPTH", "rate": "GP5_P_PRE_RATE", "low": "GP5_P_PRE_LOW",
    "high": "GP5_P_PRE_HIGH", "detune": "GP5_P_PRE_DET", "dry": "GP5_P_PRE_DRY",
    "h-vol": "GP5_P_PRE_HVOL", "l-vol": "GP5_P_PRE_LVOL", "wet": "GP5_P_PRE_HVOL",
}
NR_MAP = { "thre": "GP5_P_NR_THRE" }
# the slot's own name is not a C identifier ('N->S' with an arrow), so tables are named by hand
SLOT_ID = { "N→S": "ns" }

NS_MAP = { "gain": "GP5_P_NS_GAIN", "vol": "GP5_P_NS_VOL", "bass": "GP5_P_NS_BASS",
           "middle": "GP5_P_NS_MID", "mid": "GP5_P_NS_MID", "treble": "GP5_P_NS_TREBLE" }
# the harmoniser models reuse the catalogue's names with different meanings: Clean Octa's High/Low are
# levels, Harmony's are semitones, Detune's Wet drives both voices and its Dry is the dry level.
PITCH_OVERRIDES = {
    "Clean Octa": {"high": "GP5_P_PRE_HVOL", "low": "GP5_P_PRE_LVOL"},
    "Harmony":    {"high": "GP5_P_PRE_UP",   "low": "GP5_P_PRE_DOWN",
                   "h-vol": "GP5_P_PRE_HVOL", "l-vol": "GP5_P_PRE_LVOL"},
    "Detune":     {"detune": "GP5_P_PRE_DET", "wet": "GP5_P_PRE_HVOL"},
}
# the EQ's controls are named after their frequency, and the same frequency can be a different band in a
# different model (800 Hz is band 3 of Guitar EQ 1 and band 4 of Bass EQ 2), so EQ maps by position: the
# catalogue lists the bands in ascending order, then VOL where the model has one.
EQ_BANDS = ["GP5_P_EQ_B1", "GP5_P_EQ_B2", "GP5_P_EQ_B3", "GP5_P_EQ_B4", "GP5_P_EQ_B5"]
SLOTS = {"NR": (0, 1, NR_MAP), "PRE": (1, 8, PRE_MAP), "DST": (2, 6, NAME_MAP), "AMP": (3, 8, AMP_MAP),
         "EQ": (5, 8, {}), "MOD": (6, 8, MOD_MAP), "DLY": (7, 8, DLY_MAP), "RVB": (8, 8, RVB_MAP),
         "N→S": (9, 8, NS_MAP)}


def slot_effects(cat, slot):
    return next(s for s in cat if s["slot"] == slot)["effects"]


def emit_table(name, rows, width):
    lines = [f"static const int8_t {name}[{len(rows)}][{width}] = {{"]
    for title, ids in rows:
        cells = ", ".join(f"{i:>26}" if isinstance(i, str) else f"{i:>26}" for i in ids)
        lines.append(f"    /* {title:<16} */ {{ {cells} }},")
    lines.append("};")
    return "\n".join(lines)


def main():
    cat = json.loads(CATALOGUE.read_text())
    out = ["/* effect_maps.h — the app's (block, parameter) -> firmware parameter tables, generated by",
           " * tools/valeton/gen_effect_maps.py from the pedal's catalogue (tools/valeton/catalogue.json).",
           " * One row per model, in the catalogue's order; a parameter that has no knock-on here is -1. */",
           "#ifndef GP5FX_EFFECT_MAPS_H", "#define GP5FX_EFFECT_MAPS_H", ""]
    counts = {}
    for slot, (block, width, names) in SLOTS.items():
        rows = []
        overrides = PITCH_OVERRIDES if slot == "PRE" else {}
        for e in slot_effects(cat, slot):
            ids = []
            if slot == "EQ":
                ids = list(EQ_BANDS)
                if len(e["params"]) > len(EQ_BANDS):
                    ids.append("GP5_P_EQ_VOL")
                ids = ids[:width]
                while len(ids) < width:
                    ids.append(-1)
                rows.append((e["title"], ids))
                continue
            special = overrides.get(e["title"], {})
            for p in e["params"][:width]:
                ctl = p["name"].strip().lower()
                ids.append(special.get(ctl, names.get(ctl, -1)))
            while len(ids) < width:
                ids.append(-1)
            rows.append((e["title"], ids))
        counts[slot] = len(rows)
        out.append(f"/* block {block}: {slot}, {len(rows)} models */")
        out.append(emit_table(f"{SLOT_ID.get(slot, slot.lower())}_app_map", rows, width))
        out.append("")
    out.append(f"#define DST_MODELS {counts['DST']}")
    out.append(f"#define AMP_MODELS {counts['AMP']}")
    out.append(f"#define MOD_MODELS {counts['MOD']}")
    out.append(f"#define DLY_MODELS {counts['DLY']}")
    out.append(f"#define RVB_MODELS {counts['RVB']}")
    # the model names, for the pedal's own screen
    for slot, ident, limit in (("DST", "dst_names", None), ("AMP", "amp_names", None),
                               ("CAB", "cab_names", "cab"), ("MOD", "mod_names", None),
                               ("DLY", "dly_names", None), ("RVB", "rvb_names", None),
                               ("PRE", "pre_names", None), ("NR", "nr_names", None),
                               ("EQ", "eq_names", None), ("N→S", "ns_names", None)):
        titles = [e["title"] for e in slot_effects(cat, slot)]
        if limit == "cab":
            titles = titles[:20]                       # the catalogue's 20 modelled cabinets
        out.append(f"static const char *const {ident}[] = {{")
        out.append("    " + ", ".join(f'"{x}"' for x in titles) + ",")
        out.append("};")
    out.append(f"#define PRE_MODELS {counts['PRE']}")
    out.append(f"#define EQ_MODELS {counts['EQ']}")
    out.append(f"#define NS_MODELS {counts['N→S']}")
    out.append(f"#define NR_MODELS {counts['NR']}")
    out.append("")
    # the effect ids the app sends with "change effect in block" (0x47), one per model in the same order
    for slot, ident in (("DST", "dst_fxid"), ("AMP", "amp_fxid"), ("CAB", "cab_fxid"), ("MOD", "mod_fxid"), ("DLY", "dly_fxid"), ("RVB", "rvb_fxid"), ("PRE", "pre_fxid"), ("NR", "nr_fxid"), ("EQ", "eq_fxid"), ("N→S", "ns_fxid")):
        ids = [e["fxid"] for e in slot_effects(cat, slot)]
        out.append(f"static const uint32_t {ident}[{len(ids)}] = {{")
        out.append("    " + ", ".join(f"0x{i:08X}u" for i in ids))
        out.append("};")
        out.append("")
        if slot == "CAB":
            # the catalogue has 20 modelled cabinets plus 20 "User IR" slots; only the modelled ones
            # exist in the firmware's cab table, so both counts are named here
            out.append(f"#define CAB_FXIDS {len(ids)}")
            out.append("#define CAB_MODELS 20")
            out.append("")
    out.append("")
    out.append("#endif /* GP5FX_EFFECT_MAPS_H */")
    OUT.write_text("\n".join(out) + "\n")
    print(f"{OUT}: {counts['DST']} drive map rows, {counts['AMP']} amp map rows")


if __name__ == "__main__":
    main()
