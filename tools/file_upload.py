#!/usr/bin/env python3
"""Put a file into the pedal's firmware file area, and check it landed.

The platform's file area is normally written by OpenGP5 Launchpad. This does the same job over the USB link so
that a firmware can be given its data (a cabinet impulse response, for instance) without the desktop app:
7E 07 announces the length and name, 7E 08 carries the bytes, 7E 0D writes the whole thing to flash. Only blank
sectors are used, so a file that is already there is never destroyed.

Usage:  file_upload.py NAME FILE [--verify]
Needs:  the pedal on USB running the open firmware.
"""
import argparse
import struct
import sys
import pathlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gp5_link as L                                              # noqa: E402

FILES_A = 0x13F000


def ask(link, frame):
    r = L.ask(link, frame, timeout=1.0)
    return r is not None and len(r) > 2 and r[2] == 1


def upload(link, name, data):
    nm = name.encode("ascii")[:15].ljust(16, b"\0")
    if not ask(link, [0x7E, 0x07, *struct.pack("<I", len(data)), *nm]):
        return "the pedal refused the length and name"
    for off in range(0, len(data), 96):
        chunk = data[off:off + 96]
        if not ask(link, [0x7E, 0x08, off & 0xFF, off >> 8, *chunk]):
            return f"the pedal refused the bytes at {off}"
    if not ask(link, [0x7E, 0x0D]):
        return "the pedal did not write the file"
    return None


def read_flash(link, addr, count):
    out = bytearray()
    while count:
        n = min(count, 64)
        r = L.ask(link, [0x7E, 0x05, *struct.pack("<I", addr), n], timeout=1.0)
        if r is None or len(r) < 3 + n or r[2] != 1:
            return None
        out += bytes(r[3:3 + n])
        addr += n
        count -= n
    return bytes(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("name")
    ap.add_argument("file")
    ap.add_argument("--verify", action="store_true")
    a = ap.parse_args()
    data = pathlib.Path(a.file).read_bytes()
    link = L.open_link()
    bad = upload(link, a.name, data)
    if bad:
        sys.exit(bad)
    print(f"wrote {a.name}: {len(data)} bytes")
    if a.verify:
        found = None
        for sector in range(0, 0x21000 // 0x1000):
            hdr = read_flash(link, FILES_A + sector * 0x1000, 64)
            if not hdr or hdr[:4] != b"GP5F":
                continue
            name = hdr[24:56].split(b"\0")[0].decode("ascii", "replace")
            if name == a.name and struct.unpack_from("<I", hdr, 12)[0] == len(data):
                found = read_flash(link, FILES_A + sector * 0x1000 + 64, len(data))
                break
        if not found:
            sys.exit("the file is not in the area after writing")
        print("read back:", "identical" if found == data else "DIFFERENT")
        return 0 if found == data else 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
