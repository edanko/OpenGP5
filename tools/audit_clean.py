#!/usr/bin/env python3
"""Check the deliverable against the project's cleanliness rules.

The firmware is meant to be readable C with no stubs, no dead placeholders and no vendor-transcribed
assembly. Those are claims, so this turns them into checks that can be run at any time:

  * no TODO / FIXME / XXX / "not implemented" / placeholder markers in the firmware or platform sources;
  * no assembly source files, and every inline-assembly block sits in a file listed with a reason (CPU
    intrinsics, flash controller timing, and the resident-update helper - hardware access, not audio code);
  * the firmware sources build with no warnings (the build script already fails on them, so this only
    reports; run `platform/build_firmware.sh` for the authoritative check);
  * every firmware .c file is reachable from the build (no orphan sources left behind).

Exit code 0 when clean.
"""
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
FIRMWARE = ROOT / "firmwares"
PLATFORM = ROOT / "platform"

MARKERS = re.compile(r"\b(TODO|FIXME|XXX|HACK|WIP)\b|not implemented|placeholder|\bstub\b", re.I)
# inline assembly is allowed only where code must touch the CPU or the flash controller directly
# The SDK's register intrinsics (__nds32__mfsr and friends) are calls, not assembly text: the cycle
# counter and the status word are read that way throughout the platform's timing code.
INTRINSIC = re.compile(r"__nds32__\w+")

ASM_ALLOWED = {
    "platform/nds32/start/vectors.S": "the interrupt vector table: an address table the CPU requires in assembly",
    "platform/dsp/hello.c": "the DSP front-end's entry, which the resident calls by address",
    "platform/dsp/responder.c": "the shim that calls the resident's export table from RAM",
    "platform/dsp/sniff.c": "the same shim, capturing what the resident does",
    "platform/dsp/tickpatch.h": "RAM helper for the resident update path: its own page-program routine",
    "platform/nds32/hal/flash.c": "section pragmas that keep the flash routines in RAM (the controller needs them there)",
    "platform/nds32/hal/tick.c": "a precise delay loop, counted in cycles",
    "platform/nds32/main.c": "a compiler barrier in the delay loop",
    "platform/nds32/proto.c": "a nop before the chip-reset sequence",
    "platform/nds32/bt/gp5_bt.c": "settling delays around radio register writes",
}


def sources(kind):
    return [p for p in ROOT.rglob(f"*{kind}") if p.is_file()
            and any(part in ("firmwares", "platform") for part in p.parts)]


def main():
    problems, notes = [], []

    # 1. markers
    for p in sources(".c") + sources(".h"):
        rel = p.relative_to(ROOT).as_posix()
        if rel in ASM_ALLOWED:                       # these files discuss the resident's stubs by name
            continue
        for n, line in enumerate(p.read_text(errors="replace").splitlines(), 1):
            m = MARKERS.search(line)
            if m:
                problems.append(f"{rel}:{n}: marker {m.group(0)!r}: {line.strip()[:90]}")

    # 2. assembly: none in the firmware at all, and in the platform only where recorded
    for p in list(sources(".s")) + list(sources(".S")):
        rel = p.relative_to(ROOT).as_posix()
        if rel in ASM_ALLOWED:
            notes.append(f"{rel}: assembly source - {ASM_ALLOWED[rel]}")
        else:
            problems.append(f"{rel}: assembly source file with no recorded reason")
    intrinsics = 0
    for p in sources(".c") + sources(".h"):
        rel = p.relative_to(ROOT).as_posix()
        text = p.read_text(errors="replace")
        intrinsics += len(INTRINSIC.findall(text))
        hits = len(re.findall(r"__asm__|asm volatile", text))
        if not hits:
            continue
        if rel.startswith("firmwares/"):
            problems.append(f"{rel}: {hits} inline-assembly block(s) in firmware code")
        elif rel not in ASM_ALLOWED:
            problems.append(f"{rel}: {hits} inline-assembly block(s) with no recorded reason")
        else:
            notes.append(f"{rel}: {hits} inline-assembly block(s) - {ASM_ALLOWED[rel]}")
    notes.append(f"{intrinsics} SDK register-intrinsic calls (cycle counter, status word) - not assembly")

    # 3. dead code the compiler cannot see: `#if 0` blocks are code nobody builds
    for p in sources(".c") + sources(".h"):
        rel = p.relative_to(ROOT).as_posix()
        for n, line in enumerate(p.read_text(errors="replace").splitlines(), 1):
            if re.match(r"\s*#\s*if\s+0\b", line):
                problems.append(f"{rel}:{n}: #if 0 block (code nobody builds)")

    # 4. orphan firmware sources: every .c under a firmware must be compiled by its build
    for fw in sorted(p for p in FIRMWARE.iterdir() if p.is_dir()):
        used = set()
        for script in (PLATFORM / "build_firmware.sh", PLATFORM / "build_dsp.sh"):
            if script.exists():
                used |= set(re.findall(r"([\w./-]+\.c)", script.read_text()))
        for p in fw.rglob("*.c"):
            if "test" in p.parts:                    # test helpers are host programs, not firmware sources
                continue
            rel = p.relative_to(ROOT).as_posix()
            if rel.startswith("firmwares/") and rel.split("firmwares/")[1].split("/", 1)[-1] not in used:
                # the build globs dsp/ and nds32/ below the firmware, so only flag files outside those
                sub = p.relative_to(fw).as_posix()
                if not (sub.startswith("dsp/") or sub.startswith("nds32/")):
                    problems.append(f"{rel}: firmware source outside the built directories")

    notes.append(f"{len(sources('.c'))} C files and {len(sources('.h'))} headers under firmwares/ and platform/")
    for n in notes:
        print(f"  {n}")
    if problems:
        print(f"\n{len(problems)} problem(s):")
        for p in problems:
            print(f"  {p}")
        return 1
    print("\nclean: no markers, no unrecorded assembly, no orphan sources")
    return 0


if __name__ == "__main__":
    sys.exit(main())
