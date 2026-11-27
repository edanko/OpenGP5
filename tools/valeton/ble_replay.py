#!/usr/bin/env python3
"""Replay the captured Valeton-app conversation against a pedal over BLE.

Connects to the pedal's BLE-MIDI service, enables notifications, and sends every request the
official app sent in the captured sessions (tools/valeton/fixtures/captured_frames.json),
printing the replies as logical frames. This is the protocol-level equivalent of opening the
Android app: if the shapes match the capture, the app should accept the pedal.

Usage:  ble_replay.py [--session N] [--delay 0.15] [--name GP-5]
Needs:  pip install bleak   (and a powered Bluetooth adapter)
"""
import argparse
import asyncio
import json
import pathlib
import sys

from bleak import BleakClient, BleakScanner

MIDI_CHR = "7772e5db-3868-4112-a1a9-f2669d106bf3"
FIXTURES = pathlib.Path(__file__).resolve().parent / "fixtures" / "captured_frames.json"


def expand(body: bytes) -> bytes:
    out = bytearray()
    for b in body:
        out += bytes((b >> 4, b & 0x0F))
    return bytes(out)


def collapse(wire: bytes) -> bytes:
    return bytes(((wire[2 * i] & 0x0F) << 4) | (wire[2 * i + 1] & 0x0F) for i in range(len(wire) // 2))


def wire_of(body_hex: str) -> bytes:
    return b"\x80\x80\xf0" + expand(bytes.fromhex(body_hex)) + b"\xf7"


class MidiCollector:
    """Accumulates BLE-MIDI notifications and yields complete SysEx logical bodies."""

    def __init__(self):
        self.buf = bytearray()

    def feed(self, data: bytes):
        for b in data:
            # BLE-MIDI: 0x80-set bytes are headers/timestamps, except the SysEx delimiters.
            if b >= 0x80 and b not in (0xF0, 0xF7):
                continue
            self.buf.append(b)

    def frames(self):
        out = []
        while True:
            i = self.buf.find(0xF0)
            if i < 0:
                self.buf.clear()
                return out
            j = self.buf.find(0xF7, i + 1)
            if j < 0:
                del self.buf[:i]
                return out
            chunk = bytes(self.buf[i + 1:j])
            del self.buf[:j + 1]
            if chunk and len(chunk) % 2 == 0:
                out.append(collapse(chunk))


def describe(body: bytes) -> str:
    if len(body) < 6:
        return body.hex()
    kind, seq, ln, flag, cmd = body[1], body[2], body[3], body[4], body[5]
    return f"kind={kind:02x} seq={seq:3d} len={ln:3d} flag={flag:02x} cmd={cmd:02x} nargs={max(0, ln - 2)}"


async def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--session", type=int, default=1, choices=(1, 2))
    ap.add_argument("--delay", type=float, default=0.15)
    ap.add_argument("--name", default="GP-5")
    ap.add_argument("--timeout", type=float, default=10.0)
    args = ap.parse_args()

    data = json.loads(FIXTURES.read_text())
    session = f"gp5_app_session{'' if args.session == 1 else '2'}_2026-11-22.log"
    requests = [f for f in data["frames"] if f["session"] == session and f["direction"] == "host->pedal"]

    device = await BleakScanner.find_device_by_filter(
        lambda d, adv: (adv.local_name or d.name or "").startswith(args.name), timeout=args.timeout)
    if device is None:
        print(f"no BLE device named {args.name!r} found")
        return 2
    print(f"connecting to {device.name} ({device.address})")

    received = MidiCollector()
    transcript = []

    async with BleakClient(device, timeout=args.timeout) as client:
        await client.start_notify(MIDI_CHR, lambda _c, d: received.feed(d))
        print(f"connected; MTU seen by the client: {getattr(client, 'mtu_size', 'n/a')}")
        for f in requests:
            w = wire_of(f["body_hex"])
            before = len(transcript)
            ledger = []
            try:
                await client.write_gatt_char(MIDI_CHR, w, response=False)
                ok = True
            except Exception as e:                      # noqa: BLE001 - report, keep going
                ok = False
                print(f"  write failed ({len(w)} bytes): {e}")
            await asyncio.sleep(args.delay)
            for body in received.frames():
                ledger.append(describe(body))
            transcript.append((f["body_hex"], ok, ledger))

        await client.stop_notify(MIDI_CHR)

    print("\n--- transcript ---")
    for sent, ok, replies in transcript:
        print(f"sent  {describe(bytes.fromhex(sent))}  {'ok' if ok else 'FAILED'}")
        for r in replies:
            print(f"  ->  {r}")
    return 0


if __name__ == "__main__":
    sys.exit(asyncio.run(main()))