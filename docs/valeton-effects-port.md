# Porting Valeton's real effects — what they are and what it takes

Status: research notes, written after the generic `gp5fx` chain was questioned. **The `gp5fx` chain is
NOT Valeton's**: its overdrive, tone stack, chorus, delay and reverb are ordinary textbook designs, written
to have a working, app-controllable sound. This page records what the real effects turned out to be.

## Where Valeton's effects actually live

From `~/Desktop/gp-5-research` (byte-exact reconstructions of the stock V1.0.6 image):

| part | what it is | state of knowledge |
|---|---|---|
| p1 (0x63) | the DSP board's MCU firmware: model loader, spectral engine (FFT plan, ring buffers, two 5-biquad stacks, raised-cosine window, frame combine), I/O | ported function by function to C in `src/p1/app/`, host-tested |
| p2 (0x67) | 348,200 B: the effect library — 92 modules, one per named effect (`m10` Green Drive, `m20` Tweed Lux, `m22` Black Twin, `m18` Face Fuzz, …) | reconstructed byte-exactly in `src/p2/app/`; the modules are **coefficient programmers**, not sample loops |
| p3 (0x66) | model library: 119 cab records, 50 amp records, 50 opaque 4 KB blocks ("IR" records) | byte-exact copies in `src/p3/data/`; the record *semantics* are not decoded |

Three facts decide the porting plan:

1. **The named effects program an undocumented float coprocessor.** `m10`'s own analysis says it
   "zero-fills and then programs a 660-byte structure at `GP5_CELL_2800064C` from three floats plus one
   160-byte block copied out of CCM", writing "raw constant sextets" and polynomials of the parameters.
   `0x28000000` is the MV-Silicon programmable float unit. The research's own notes say the names of the
   coefficients "claim identity only: nothing here establishes which coefficient role each slot plays".
   So the *writes* are known, the *signal processing they configure* is not.
2. **The DSP MCU loads a program into RAM and jumps into it.** `p1_model_load` relocates a blob from flash
   0x14000 (the first byte of p2) — header at +0x13 with an entry table of offsets, sub-tables of offsets —
   and `model_engine` tail-calls RAM `0x200001EC`. The real per-sample work is in loaded code, not in p1.
3. **The model data is opaque.** The 4 KB "IR" blocks start with `VTSI`, a sample count (2696) and an id,
   but their payload is not a float32 impulse response (a float32 reading produces denormals and NaNs).
   The research re-emits the bytes byte-exactly without decoding them; the reader is the loaded engine.

Consequence: a faithful port is a *decoding* (or measuring) project, not a transcription. Copying
`src/p2/app/*.c` would give us decompiler-shaped code that still does not produce sound, because the
coprocessor it programs is not emulated anywhere.

## Two viable routes

**A. Decode the coprocessor program.** Take several effect modules (m10, m11, m14, m18, m20, m22), map the
660-byte block: which offsets are biquad sextets (b0,b1,b2,a1,a2 + one more word), which are gains, which
is the 160-byte ramp (a nonlinear shaper table is the natural reading), and how the enable word gates it.
Then implement that layout as a clean C voice engine (`biquad cascade -> shaper -> gain`) and check it
against recorded stock audio. Tractable but slow, and its output is only as good as the calibration.

**B. Measure the stock pedal.** The stock SoC is a USB audio interface ("GP-5 MIDI", MV-Silicon B1):
play a known signal, record the processed result, and extract each effect's transfer characteristic
(frequency response, drive curve, compressor behaviour, delay/reverb geometry). Then fit a clean,
documented implementation to those measurements. This needs the guitar input (a cable from an audio
interface, or played notes) because the USB playback is mixed at the output, and it needs the stock
firmware flashed back for the measurements.

The honest recommendation is B for the *character* (it is the only route that can be verified by ear and
by numbers) and A for the *structure* (biquad counts, shaper tables), with B's measurements deciding
whether an A-based implementation is right.

## What is in the repository meanwhile

`firmwares/gp5fx` stays as a working, clearly-labelled reference chain so the app, the parameters and the
DSP link can be exercised end to end. Any future Valeton-derived voice will replace its blocks, not hide
inside them.
