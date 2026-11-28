#!/usr/bin/env python3
"""Install a cabinet impulse response on the pedal and select it the way the app does.

The twenty "User IR" cabinet slots hold a short impulse response. It lives in the platform's file area as
"ir0" .. "ir19" (float32 taps) and the firmware hands it to the DSP when the app selects the slot, so both
halves are exercised here: the file goes up over the link, then the app's own change-effect command picks the
slot, and the result is measured.

Usage:  ir_upload.py --check            install a difference filter and measure its slope
        ir_upload.py --file TAPS.bin    install taps from a file (little-endian float32, up to 64)
"""
import argparse
import struct
import subprocess
import sys
import time
import pathlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gp5_link as L                                              # noqa: E402

TAPS = 64
SLOT = 0


def upload_file(link, name, data):
    nm = name.encode("ascii")[:15].ljust(16, b"\0")
    r = L.ask(link, [0x7E, 0x07, *struct.pack("<I", len(data)), *nm], timeout=1.0)
    if r is None or len(r) < 3 or r[2] != 1:
        return "the pedal refused the length and name"
    for off in range(0, len(data), 96):
        chunk = data[off:off + 96]
        r = L.ask(link, [0x7E, 0x08, off & 0xFF, off >> 8, *chunk], timeout=1.0)
        if r is None or len(r) < 3 or r[2] != 1:
            return f"the pedal refused the bytes at {off}"
    r = L.ask(link, [0x7E, 0x0D], timeout=2.0)
    if r is None or len(r) < 3 or r[2] != 1:
        return "the pedal did not write the file"
    return None


def select_slot(link, slot):
    """The app's change-effect command: block u32, block u32, effect id u32."""
    return L.ask(link, [0x11, 0x47, *struct.pack("<III", 4, 4, 0x0A100000 + slot)], timeout=1.0) is not None


def setup(link):
    ids = {q["name"]: q["id"] for q in L.params(link)}
    for name, value in (("Gate Thre", 2), ("Noise Gate", 0), ("Pre On", 0), ("Drive On", 0), ("Amp On", 0),
                        ("Cab On", 1), ("Cab VOL", 100), ("EQ On", 0), ("Mod On", 0), ("Delay On", 0),
                        ("Reverb On", 0), ("Tone On", 0)):
        i = ids[name]
        L.ask(link, [0x7E, 0x10, i & 0xFF, i >> 8, *struct.pack("<i", value)], 0.2)


def level(tone):
    def pactl(kind, match):
        for line in subprocess.run(["pactl", "list", "short", kind], capture_output=True, text=True).stdout.splitlines():
            f = line.split("\t")
            if len(f) > 1 and match in f[1]:
                return f[1]

    sink = pactl("sinks", "E-MU")
    src = pactl("sources", "alsa_input.usb-OpenGP5")
    p = subprocess.Popen(["timeout", "4", "pw-record", "--target", src, "--rate", "44100", "--channels", "2",
                          "--format", "s16", "/tmp/ir.raw"], stderr=subprocess.DEVNULL)
    time.sleep(0.6)
    subprocess.run(["pw-play", "--target", sink, tone], capture_output=True)
    p.wait(timeout=10)
    import numpy as np
    d = np.fromfile("/tmp/ir.raw", dtype="<i2").astype(np.float64).reshape(-1, 2)[:, 0] / 32768.0
    seg = d[int(0.9 * 44100):int(1.7 * 44100)]
    return 20 * np.log10(max(np.sqrt(np.mean(seg ** 2)), 1e-9))


def install(link, taps):
    data = b"".join(struct.pack("<f", t) for t in taps)
    bad = upload_file(link, f"ir{SLOT}", data)
    if bad:
        sys.exit(bad)
    if not select_slot(link, SLOT):
        sys.exit("the app's change-effect command got no answer")
    time.sleep(0.4)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--file")
    a = ap.parse_args()
    link = L.open_link()
    if a.file:
        raw = pathlib.Path(a.file).read_bytes()
        install(link, list(struct.unpack("<%df" % (len(raw) // 4), raw[:4 * TAPS])))
        print(f"installed {a.file} as user IR {SLOT} and selected it")
        return 0
    if not a.check:
        sys.exit(__doc__)
    setup(link)
    taps = [0.70710678, -0.70710678]
    install(link, taps)
    lo = level("/tmp/t100.wav")
    hi = level("/tmp/t4k.wav")
    print(f"user IR {SLOT} (difference filter): 100 Hz {lo:.1f} dBFS, 4 kHz {hi:.1f} dBFS, slope {hi - lo:+.1f} dB (theory +32)")
    return 0 if hi - lo > 20.0 else 1


if __name__ == "__main__":
    sys.exit(main())
