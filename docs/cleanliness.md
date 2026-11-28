# Cleanliness

The firmware is meant to be readable C: no stubs, no dead placeholders, no vendor-transcribed assembly.
`tools/audit_clean.py` turns those claims into checks (`tools/valeton/run_tests.sh` runs it as a gate):

| check | what it rejects |
|---|---|
| markers | `TODO`, `FIXME`, `XXX`, `HACK`, `WIP`, "not implemented", "placeholder", "stub" in `firmwares/` and `platform/` |
| dead code | `#if 0` blocks - code nobody builds |
| assembly | assembly source files and inline assembly, except in platform files that carry a recorded hardware reason |
| orphan sources | firmware `.c` files outside the directories the build compiles |

## What it reports today

- **No assembly in the firmware.** `firmwares/gp5fx` is entirely C, and builds with `-Wall -Wextra
  -Wdouble-promotion` without a warning.
- **The platform's assembly is hardware access**, ten inline blocks plus the interrupt vector table:

| where | why |
|---|---|
| `platform/nds32/start/vectors.S` | the interrupt vector table: an address table the CPU requires |
| `platform/nds32/main.c` | a compiler barrier in the delay loop |
| `platform/nds32/hal/tick.c` | a delay loop counted in cycles |
| `platform/nds32/hal/flash.c` | section pragmas keeping the flash routines in RAM (the controller needs them there) |
| `platform/nds32/proto.c` | a `nop` before the chip-reset sequence |
| `platform/nds32/bt/gp5_bt.c` | settling delays around radio register writes |
| `platform/dsp/hello.c` | the DSP front-end's entry, which the resident calls by address |
| `platform/dsp/responder.c`, `sniff.c` | the shims that call the resident's export table from RAM |
| `platform/dsp/tickpatch.h` | RAM helper for the resident update path: its own page-program routine |

- **135 SDK register-intrinsic calls** (`__nds32__mfsr` and friends) read the cycle counter and the status
  word. They are calls, not assembly text, and the timing code is built on them.
- 56 C files and 68 headers under `firmwares/` and `platform/`.

The BLE and DSP layers are C reimplementations of what the stock firmware does, written against the
vendor SDK's structures and register meanings; no disassembly is transcribed into the sources.
