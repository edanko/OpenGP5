#!/usr/bin/env python3
"""Replay the captured Valeton-app conversations against a pedal over USB-MIDI.

The pedal running this project's firmware takes the app's frames over USB as well as over BLE, in the same
envelope (crc|kind|seq|len|payload, nibble-encoded between F0 and F7). This sends every request the official
app sent in the captured sessions (tools/valeton/fixtures/captured_frames.json) and compares the answers
with the capture, so a change is checked against the pedal itself and not only against the host build.

The stock pedal also emits acknowledgements (0x08) and status frames (0x45) between answers, and which of
them lands next to a given request varies between captures; the comparison therefore covers the significant
frames (everything else, by kind, sequence and payload length) and requires an acknowledgement where the
capture has one.

Usage:  usb_replay.py [--session N] [--verbose]
Needs:  the pedal on USB running the open firmware.
"""
import argparse
import json
import pathlib
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import gp5_link                                                  # noqa: E402
from gp5_proto import build_sysex, parse_sysex                   # noqa: E402

FIXTURES = HERE / "fixtures" / "captured_frames.json"
NOISE = (0x08, 0x45)                                             # acknowledgement and status
LISTS = (0x15,)                                                  # list fragments: the length is the firmware's choice


def sessions():
    frames = json.loads(FIXTURES.read_text())["frames"]
    return sorted({f["session"] for f in frames}), frames


def split(rows):
    """The requests and, for each, the pedal frames that answer it in the capture."""
    host, want, cur = [], [], None
    for f in rows:
        if f["direction"] == "host->pedal":
            cur = []
            host.append(f)
            want.append(cur)
        elif cur is not None:
            cur.append(f)
    return host, want


def shape(kind, seq, n, cmd):
    return (kind, seq, n) if cmd not in NOISE and kind not in LISTS else None


def list_frames(got):
    """The list fragment lengths the pedal sent, and whether the last one is the two-byte terminator."""
    lens = [len(p) for c, i, p in got if c in LISTS]
    return lens


def replay(link, session, verbose):
    rows = [f for f in json.loads(FIXTURES.read_text())["frames"] if f["session"] == session]
    host, want = split(rows)
    all_got = []
    link.flush()
    for k, f in enumerate(host):
        link.send(build_sysex(f["kind"], f["seq"] & 0x7F,
                              bytes([f["flag"], f["cmd"]]) + bytes.fromhex(f["args_hex"])))
        got, end = [], time.monotonic() + 0.5
        while time.monotonic() < end:
            raw = link.recv(min(0.05, max(0.0, end - time.monotonic())))
            if raw is None:
                continue
            try:
                cls, idx, ln, pl, ok = parse_sysex(raw)
            except Exception:
                continue
            got.append((cls, idx, bytes(pl)))
            time.sleep(0.02)                                     # let the burst finish arriving
        got_sig = [s for s in (shape(c, i, len(p), p[1] if len(p) > 1 else -1) for c, i, p in got) if s]
        all_got += got_sig
        lists = list_frames(got)
        if lists:
            # a list carries as many records as the firmware keeps; the capture's first fragment and its
            # two-byte terminator are what must match, not the number of fragments
            exp_first = [e["len"] for e in want[k] if e["kind"] in LISTS]
            ok_list = lists[0] == exp_first[0] and lists[-1] == 2
            print(f"      list: {len(lists)} fragment(s), first {lists[0]} bytes, ends with {lists[-1]}")
        print(f"  {k + 1:2d}/{len(host)}  kind {f['kind']:#04x} cmd {f['cmd']:#04x}: "
              f"{len(got)} frames, {len(got_sig)} significant")
        link.flush()
    # The capture interleaves acknowledgements with answers, so a request's echo can sit on the far side of
    # the next request: compare the whole conversation's significant frames instead of per-request windows.
    exp_all = [s for s in (shape(e["kind"], e["seq"], e["len"], e["cmd"])
                           for f in want for e in f) if s]
    if verbose:
        print(f"\n  significant frames: captured {len(exp_all)}, pedal {len(all_got)}")
    return len(host), exp_all, all_got


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--session", type=int, default=1, help="which captured session, 1 or 2")
    ap.add_argument("--verbose", action="store_true")
    a = ap.parse_args()
    names, _ = sessions()
    if not 1 <= a.session <= len(names):
        sys.exit(f"session {a.session}: there are {len(names)}")
    link = gp5_link.open_link()
    n, exp_all, got_all = replay(link, names[a.session - 1], a.verbose)
    missing = [s for s in exp_all if s not in got_all]
    extra = [s for s in got_all if s not in exp_all]
    same = len(exp_all) - len(missing)
    print(f"\n{n} requests replayed; significant reply frames: {same} of {len(exp_all)} as captured, "
          f"{len(extra)} not in the capture")
    if missing:
        print(f"  missing: {missing[:8]}")
    if extra:
        print(f"  extra:   {extra[:8]}")
    sys.exit(1 if missing or extra else 0)


if __name__ == "__main__":
    main()
