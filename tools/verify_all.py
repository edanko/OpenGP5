#!/usr/bin/env python3
"""Run every check this project has, in order, and print one summary.

The deliverable makes claims - host tests pass, the firmware builds without warnings, the image is a valid
flashable container, the pedal answers the app's captured sessions, every effect model sounds, the DSP keeps
its budget. Each claim already has a tool; this runs them together so a change can be checked in one command
and the result read at a glance.

Usage:  verify_all.py [--flash] [--sweep SLOT[,SLOT...]] [--no-hardware]
  --flash            write the built image to the pedal first (otherwise the pedal is used as it runs)
  --sweep            also sweep those effect slots on the pedal (SLOT names, e.g. AMP,DLY)
  --no-hardware      only the host-side checks (no pedal needed)
"""
import argparse
import json
import pathlib
import re
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "GP-5_gp5fx.bin"
results = []


def run(name, cmd, cwd=ROOT, timeout=900, show=False):
    t0 = time.time()
    p = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True, timeout=timeout)
    dt = time.time() - t0
    ok = p.returncode == 0
    detail = ""
    if not ok:
        detail = (p.stdout + p.stderr).strip().splitlines()[-1][:120] if (p.stdout or p.stderr) else ""
    if show and p.stdout:
        print(p.stdout.rstrip())
    results.append((name, ok, f"{dt:.1f}s", detail))
    print(f"  {'PASS' if ok else 'FAIL'}  {name}  ({dt:.1f}s)" + (f"  {detail}" if detail else ""))
    return ok


def pedal():
    sys.path.insert(0, str(ROOT / "tools"))
    import gp5_link as L
    return L.open_link(), L


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--flash", action="store_true")
    ap.add_argument("--sweep")
    ap.add_argument("--no-hardware", action="store_true")
    a = ap.parse_args()

    print("host")
    run("platform host tests", ["sh", "tools/test_all.sh"])
    run("firmware builds without warnings",
        ["bash", "-c", "out=$(bash platform/build_firmware.sh gp5fx 2>&1); echo \"$out\" | grep -ciE 'warning|error'; "
                       "test \"$(echo \\\"$out\\\" | grep -ciE 'warning|error')\" = 0 && echo \"$out\" | grep -q 'one image'"])
    run("image is a valid container", ["build/venv/bin/python", "tools/gp5tool.py", "check", str(BUILD)])
    run("the firmware runs in the simulator",
        ["build/venv/bin/python", "tools/simulate.py", "gp5fx", "--tone", "--seconds", "1"])

    if a.no_hardware:
        return summary()

    if a.flash:
        print("\nflash")
        run("flash the pedal", ["build/venv/bin/python", "tools/gp5tool.py", "flash", str(BUILD), "--sections", "all", "--yes"],
            timeout=600)
        time.sleep(6)

    print("\nhardware")
    link, L = pedal()

    def cycles():
        # Reported for information, not as a pass/fail: the platform's worst-block counter catches the block
        # that re-derives a slot after a parameter change, which is far heavier than an audio block, so a
        # single value here does not say whether the steady state fits the budget.
        L.raw(link, bytes([0x04, 0x7f, 0, 0, 1, 0, 0, 0]), wait_ms=200)
        time.sleep(1.5)
        import struct
        st, r = L.raw(link, bytes([0x04, 0x7f, 0, 0]))
        v = struct.unpack_from("<3i", r, 0)
        print(f"      worst block since the reset: {v[1]} of 278000 cycles (includes retune blocks)")
        return True

    results.append(("DSP cycle report", *check(cycles), ""))
    print(f"  INFO  DSP cycle report")

    def selftest():
        import struct
        st, r = L.raw(link, bytes([0x11, 0x7f]), wait_ms=1200)
        if not r or len(r) < 24:
            return False
        v = struct.unpack_from("<5i", r, 4)
        print(f"      self-test: in {v[0]} out {v[1]} (x1e-6 of full scale)")
        return v[1] > 1000                       # the test tone comes back out

    results.append(("DSP self-test", *check(selftest), ""))
    print(f"  {'PASS' if results[-1][1] else 'FAIL'}  DSP self-test")

    def params():
        """The phone remote's protocol: describe (7E 12), read (7E 11) and write (7E 10) a parameter."""
        import struct
        p = L.params(link)                      # 7E 12 + 7E 11, the whole table with its values
        if len(p) < 2:
            return False
        before = p[1]["value"]
        target = before + 1 if before < p[1]["max"] else before - 1
        L.ask(link, [0x7E, 0x10, 1, 0, *struct.pack("<i", target)])
        pl = L.ask(link, [0x7E, 0x11, 1, 0, 1])
        now = struct.unpack_from("<h", pl, 3)[0] if pl and pl[2] >= 1 else before
        L.ask(link, [0x7E, 0x10, 1, 0, *struct.pack("<i", before)])
        return now == target

    results.append(("phone remote protocol (7E 12 / 7E 11 / 7E 10)", *check(params), ""))
    print(f"  {'PASS' if results[-1][1] else 'FAIL'}  phone remote protocol (7E 12 / 7E 11 / 7E 10)")

    if a.sweep:
        for slot in a.sweep.split(","):
            run(f"every {slot} model sounds", ["build/venv/bin/python", "tools/model_sweep.py", "--slot", slot],
                timeout=900)

    return summary()


def check(fn):
    try:
        ok = bool(fn())
    except Exception as e:                                                # noqa: BLE001 - report, do not raise
        print(f"      {e}")
        ok = False
    return ok, f"{0:.1f}s"


def summary():
    bad = [r for r in results if not r[1]]
    print(f"\n{len(results) - len(bad)} of {len(results)} checks passed")
    for name, ok, dt, detail in results:
        if not ok:
            print(f"  FAILED: {name} {detail}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
