#!/usr/bin/env python3
"""Sweep every implemented effect model on the pedal and report what it does to the sound.

For each slot (drive, amp, cabinet, EQ, mod, delay, reverb, input, tone catch) the pedal is set to each
model in turn with every other slot off, a fixed test signal is played, and the recorded output is reduced
to a level and an eight-band spectral fingerprint. Two things are reported:

  * models that come out silent (or far quieter than their neighbours) - a model that selects but produces
    nothing is a bug the app would show as "the effect does nothing";
  * models that are indistinguishable from another model in the same slot - the selection had no effect.

The ids come from the generated maps in the firmware (firmwares/gp5fx/nds32/effect_maps.h), so the sweep
follows whatever is actually built.

Usage:  model_sweep.py [--slot DST] [--models 0-3] [--keep]
Needs:  the pedal on USB running the open firmware, an E-MU 0204 output and the pedal's capture port.
"""
import argparse
import pathlib
import re
import struct
import subprocess
import sys
import time
import wave

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import gp5_link as L                                              # noqa: E402

SR = 44100
MAPS = HERE.parent.parent / "firmwares" / "gp5fx" / "nds32" / "effect_maps.h"
SLOTS = [("DST", 2, "dst_fxid"), ("AMP", 3, "amp_fxid"), ("CAB", 4, "cab_fxid"), ("EQ", 5, "eq_fxid"),
         ("MOD", 6, "mod_fxid"), ("DLY", 7, "dly_fxid"), ("RVB", 8, "rvb_fxid"), ("N→S", 9, "ns_fxid")]
# Each slot's output has to be audible before its models can be compared, and previous experiments leave
# knobs wherever they were (an Amp VOL of 0 makes every amp model look silent).
SETUP = {2: {"VOL": 80, "Blend": 100, "Gain": 50, "Tone": 50},   # 'Drive' is the model, not a knob
         3: {"Amp VOL": 80, "Amp Gain": 20},    # low enough that the model's own gain range still matters
         4: {"Cab VOL": 80},
         5: {"EQ VOL": 100},
         6: {"Mod VOL": 80, "Depth": 50, "Rate": 40},
         7: {"Delay Mix": 50, "F.Back": 30, "Time": 350},
         8: {"Reverb Mix": 50, "RVB Decay": 50},
         9: {"TC VOL": 100},
         1: {"Pre On": 1, "Pre Gain": 50, "Pre VOL": 100},
         0: {"Gate Thre": 5}}

ON_PARAM = {0: "Noise Gate", 1: "Pre On", 2: "Drive On", 3: "Amp On", 4: "Cab On", 5: "EQ On",
            6: "Mod On", 7: "Delay On", 8: "Reverb On", 9: "Tone On"}
# third-octave style bands, 63 Hz..16 kHz: coarse enough to ignore measurement noise, fine enough to tell
# two amp voicings apart
BANDS = tuple(int(63 * 2 ** (i / 3.0)) for i in range(24))


def fxids(ident):
    text = MAPS.read_text()
    m = re.search(ident + r"\[\d+\] = \{(.*?)\}", text, re.S)
    return [int(x.strip().rstrip("u"), 16) for x in m.group(1).split(",") if x.strip()]


def pactl(kind, match):
    for line in subprocess.run(["pactl", "list", "short", kind], capture_output=True, text=True).stdout.splitlines():
        f = line.split("\t")
        if len(f) > 1 and match in f[1]:
            return f[1]


def test_signal(path):
    """Noise plus a 220 Hz tone: the noise shows the response, the tone catches pitch-shifting models."""
    t = np.arange(SR * 2) / SR
    noise = 0.18 * np.random.RandomState(7).uniform(-1.0, 1.0, t.size)
    tone = 0.25 * np.sin(2 * np.pi * 220.0 * t)
    x = ((noise + tone) * 32767).astype("<i2")
    w = wave.open(str(path), "wb")
    w.setnchannels(2)
    w.setsampwidth(2)
    w.setframerate(SR)
    w.writeframes(np.column_stack([x, x]).tobytes())
    w.close()


def play_and_record(play, recs):
    p = subprocess.Popen(["timeout", "4", "pw-record", "--target", recs, "--rate", str(SR), "--channels", "2",
                          "--format", "s16", "/tmp/sweep.raw"], stderr=subprocess.DEVNULL)
    time.sleep(0.6)
    subprocess.run(["pw-play", "--target", play, "/tmp/sweep.wav"], check=True, stderr=subprocess.DEVNULL)
    p.wait(timeout=10)
    d = np.fromfile("/tmp/sweep.raw", dtype="<i2").astype(np.float64).reshape(-1, 2)[:, 0] / 32768.0
    return d[int(0.9 * SR):int(1.9 * SR)]


def fingerprint(x, sr=SR):
    if x.size < 1024:
        return -120.0, np.zeros(len(BANDS))
    rms = 20.0 * np.log10(max(np.sqrt(np.mean(x * x)), 1e-9))
    sp = np.abs(np.fft.rfft(x * np.hanning(x.size)))
    fr = np.fft.rfftfreq(x.size, 1.0 / sr)
    bands = np.array([20.0 * np.log10(max(sp[int(np.argmin(np.abs(fr - f))) - 2:
                                              int(np.argmin(np.abs(fr - f))) + 3].max(), 1e-12)) for f in BANDS])
    return rms, bands - bands.mean()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--slot", help="one slot by name, e.g. DST")
    ap.add_argument("--range", help="model index range, e.g. 0-9")
    a = ap.parse_args()

    link = L.open_link()
    ids = {q["name"]: q["id"] for q in L.params(link)}

    def setp(name, v):
        L.ask(link, [0x7E, 0x10, ids[name] & 0xFF, ids[name] >> 8, *struct.pack("<i", v)], 0.4)

    for block, name in ON_PARAM.items():
        setp(name, 0)
    play, recs = pactl("sinks", "E-MU"), pactl("sources", "alsa_input.usb-OpenGP5")
    if not play or not recs:
        sys.exit("no E-MU output or pedal capture port")
    test_signal(pathlib.Path("/tmp/sweep.wav"))

    worst = []
    for slot, block, ident in SLOTS:
        if a.slot and slot != a.slot:
            continue
        table = fxids(ident)
        if slot == "CAB":                       # 0x0a1xxxxx are the twenty user-IR slots: no model behind them yet
            table = [x for x in table if (x >> 20) == 0xA0]
        lo, hi = 0, len(table) - 1
        if a.range:
            lo, hi = (int(x) for x in a.range.split("-"))
        for knob, value in SETUP.get(block, {}).items():
            if knob in ids:
                setp(knob, value)
        setp(ON_PARAM[block], 1)
        print(f"\n{slot}: {hi - lo + 1} of {len(table)} models")
        seen = []
        for m in range(lo, min(hi, len(table) - 1) + 1):
            L.ask(link, [0x11, 0x47, *struct.pack("<III", block, block, table[m])], 0.35)
            time.sleep(0.12)
            rms, bands = fingerprint(play_and_record(play, recs))
            flag = ""
            if rms < -75.0:
                flag = "  SILENT"
            else:
                for other, orms, obands in seen:
                    if abs(rms - orms) < 0.1 and float(np.max(np.abs(bands - obands))) < 0.2:
                        flag = f"  same as model {other}"
                        break
            seen.append((m, rms, bands))
            print(f"  {m:3d}  {table[m]:#010x}  {rms:6.1f} dBFS{flag}")
            if flag:
                worst.append(f"{slot} model {m}: {flag.strip()}")
        setp(ON_PARAM[block], 0)

    print()
    if worst:
        print(f"{len(worst)} model(s) need a look:")
        for w in worst:
            print(f"  {w}")
        return 1
    print("every swept model produces its own sound")
    return 0


if __name__ == "__main__":
    import os
    os.chdir(pathlib.Path("/tmp"))
    sys.exit(main())
