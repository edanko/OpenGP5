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

## What the research does give us: the real model list

`docs/valeton-effect-catalogue.md` (generated from the research's `work/catalogue/gp5_effects.json`)
is the pedal's own effect list, decoded from the app: **209 effects in ten chain slots**, each with the
circuit it models and its exact controls. Examples:

- DST: Green Drive (Ibanez TS-808), Black Tail (ProCo Rat), Face Fuzz (Fuzz Face), Bend Fuzz (Tone
  Bender Mk II), Smooth Dist (Boss DS-1), Bass Crusher (Boss ODB-3) — Gain/Tone/VOL, 0–100.
- AMP: 32 amps — Tweed Lux (Fender 5E3), Black Twin ('65 Twin), Marshell 800 (JCM800), Eddie 51
  (Peavey 5150), Rector Dual (Dual Rectifier), Voxy 30HW (AC30), Ampage Classic (SVT) — with per-amp
  controls (Gain, PRES, VOL, Bass, Middle, Treble, Bright…).
- CAB: 40 cabinets; EQ: 5 graphic/parametric EQs; MOD: 11 (chorus, Phaser 90, Minivibe, tremolos);
  DLY: 10 echoes; RVB: 10 reverbs; plus a gate, 10 pre-effects, and 80 "Tone Catch" captures.

That list is the porting worklist. The model *identities* are the documented origin circuits, which is
what makes a faithful implementation possible: a TS-808, a Rat, a JCM800 and a 4x12 are well-described
circuits, and Valeton's own models are emulations of exactly those. What is not recoverable from the
research is Valeton's *bit-level* DSP (see above); a port built from the origin circuits is the same
class of model, implemented independently.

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

## The measurement rig (session 7)

The pedal is wired to an E-MU 0204: interface line out -> pedal input, pedal out -> interface input.
The pedal's own USB audio capture is the measurement point (it carries the DSP's output before the
volume knob), so `tools/measure_pedal.py` plays a stimulus through the interface and records the pedal:

    tools/measure_pedal.py response            # stepped tones 50 Hz .. 6.4 kHz -> dBFS per band
    tools/measure_pedal.py thd --freq 220      # one tone and the harmonic content the chain adds

Measured with the chain bypassed, the rig is flat from 100 Hz to 6.4 kHz within 0.5 dB, and a 0.5
input gives about -42 dBFS at the capture with 0.0 % THD: the path is linear and has headroom, which is
what makes it usable as a reference for the stock pedal's own measurements.

**What the rig proved.** With the drive slot at gain 100 the capture shows **22.2 % THD**, matching the
DSP's own self-test (about 25 %): the capture really is the firmware's output, so the rig measures the
chain and not the input path. Two measurement bugs were found and fixed in the tool (the analysis window
wandered off the tone, and the THD subcommand still used the old window maths).

**The amp slot: found and fixed.** The blame was the tone stack's *biquad design*, not the amp's concept:
each retune called `expf`/`powf`/`sinf`/`cosf` four times per filter, and that work sat on the audio clock.
The DSP's own block report showed it (worst block 85 k cycles in bypass, 363-514 k with the amp on, and
676-809 k late blocks), which is what killed the stream while the self-test - which runs outside the sample
clock - looked perfect.

The fix is a cheaper, more readable tone stack (`dsp/amp.h`): three one-pole shelves and a state-variable
mid band, gains from a short series instead of `expf`, corner coefficients from a series instead of
`expf`, and no library call anywhere on the retune path (`dsp/util.h: pole_k`). Parameters are also cached
on change (`pv[]`) so the chain no longer calls `gp5_param()` nine times per sample. Measured after the fix:

| measurement | value |
|---|---|
| worst DSP block | **97,474 cycles** (was 363-514 k), late blocks halved |
| amp on, flat EQ, 100/400/1600 Hz | -43.7 / -43.2 / -43.2 dBFS (bypass is -42.1: the amp is ~1.5 dB down and flat) |
| bass knob 0 -> 100 at 100 Hz | -46.7 -> -34.6 dBFS (**12 dB range**, control works) |
| Jazz Clean g10 / Green Drive g100 THD | 0.1 % clean, 22.5 % drive (as designed) |

Still open from this: a high-gain amp (JCM800 at 85) leaves the output at full scale, because the gain
knob has no output compensation the way a real amp's volume does; that belongs with the next amp pass.

## What is in the repository meanwhile

`firmwares/gp5fx` stays as a working, clearly-labelled reference chain so the app, the parameters and the
DSP link can be exercised end to end. Any future Valeton-derived voice will replace its blocks, not hide
inside them.
