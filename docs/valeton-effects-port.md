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

`firmwares/gp5fx` began as a working, clearly-labelled reference chain so the app, the parameters and the
DSP link could be exercised end to end. It has since grown the ten slots described above, each measured on
the pedal; the parts that Valeton's own effect modules program into the float coprocessor (see the top of
this page) are still a modelling job, not a port of their coefficients.

## Where the port stands (2026-11-28)

Every slot the app lists now has an implementation in `firmwares/gp5fx`, and each was measured on the pedal
rather than assumed:

| slot | models | verified on the pedal by |
|---|---|---|
| NR (gate) | 1 | threshold closes and opens on the test signal |
| PRE (input) | 10 | boosts/compressors by level and THD; the harmoniser by measured pitch |
| DST (drive) | 10 | **all ten sound, all distinct** (model sweep) |
| AMP | 32 | model selection reaches the DSP; gain knob spans its range |
| CAB | 20 of 40 | all twenty built-in cabs sound and are distinct; the twenty user-IR slots have no model yet |
| EQ | 5 | **+25.0 dB** at a band with its knob at 100, **-25.0 dB** at 0, measured on white noise; on the pedal +24.2 dB at 125 Hz and +25.1 dB at 4 kHz |
| MOD | 11 | every model distinct; tremolo rate and depth measured |
| DLY | 10 | echo spacing follows the Time knob; every model distinct |
| RVB | 10 | tail length follows Decay; every model distinct |
| N→S (Tone Catch) | 80 | one tone shaper (the captures' curves are not in the research): Bass +10.3 dB at 80 Hz, Treble +10.0 dB at 8 kHz on the pedal |

**The harmoniser** (Clean Octa, Harmony, Detune) is a dual-tap cross-faded shifter: 440 Hz reads **871 Hz**
an octave up, **225 Hz** an octave down and **655 Hz** at +7 semitones, measured on the pedal. Its windows
were four `sinf` calls a sample until they became a 129-point table in flash, which took the pitch models
from 108k to 78k cycles a block with the shift unchanged.

**The model sweep** (`tools/valeton/model_sweep.py`) walks every model with the other slots off, plays a
fixed noise-plus-tone signal and reports silent models and models indistinguishable from another in the
same slot. It found two real defects: *Pure Eko* and *Slapback* were literally the same delay (the slapback
now sits in the warm family), and two amp rows collapse onto the same settings (Dizzle VH B and Eddie 51
differ only in output trim; the two Acoustic Preamps are identical rows because the catalogue gives them the
same controls and no capture exists).

**Preset slots** are sixteen, which is what one ~388-byte record each and the platform's 8 KB store allow.
The app is told that number (`valeton_app_set_slots`) and lists exactly those slots, so it cannot offer one
the firmware cannot keep; saving into slot 15 and loading it back was verified on the pedal.

**The chain now fits the budget - and it did not before.** Measured with the report below, a heavy preset
(every slot on) used to cost **988k cycles a block**, so the DSP ran at 171 blocks a second against the 689
an audio stream needs: a 440 Hz tone came out at **81 Hz**, the sound crawling at a fifth of its speed.
Three changes fixed it, in order of how much they gave:

1. **A stage at a time, not a sample at a time.** The old loop ran all ten stages per sample; the new one
   runs each stage over the whole 64-sample block. Same samples, same order, same sound - but each stage's
   code runs sixty-four times in a row instead of ten stages being interleaved, which is what the DSP's
   instruction cache wants. 988k -> 356k cycles.
2. **Size-optimised DSP code** (`-Os` instead of `-O2`): smaller code, less thrashing. 356k -> 245k.
3. **One shared sine table** (`dsp/sine.h`) for the chorus LFO, the delay's tape sweep, the ring carrier and
   the reverb's LFO, and a reverb that interpolates its four combs once a sample instead of four times, reads
   its whole-sample taps without interpolation and advances its pointers without a division.

The result on the same heavy preset: **263k of the 278k budget**, 661 blocks a second (the audio clock wants
689), and a 440 Hz tone comes out at **440.0 Hz**. What is left is headroom, not correctness: at 95 % of the
budget a heavier model choice (an oversampled drive at model 3 measured 287k on its own) can still push a
block over, so trimming the reverb and the modulation further is the next piece of work.

**The twenty user-IR cabinets work now, end to end.** The app selects a user-IR id in the cabinet block; the
firmware reads that slot's response from the file area ("ir0" .. "ir19", float32 taps, up to 64), hands it to
the DSP three taps at a time and convolves. Verified on the pedal through the app's own change-effect command:
a two-tap difference kernel measures **+32.4 dB from 100 Hz to 4 kHz**, where the maths says +32.

Three things had to line up, and two of them were not obvious:

* the file area had to become writable from the link (see above), because the app's own IR upload format is
  not in the captures;
* the two link paths build a command frame *differently*: a raw frame carries a length field after the
  command, an argument-only frame does not. The DSP reads its fields by the raw layout, so the loader sends
  raw frames - and the DSP's answer for a frame it could not parse is what identified this;
* back-to-back raw frames lose their answer. Two milliseconds between them - or a `gp5_log()` in the loop,
  which is how the first working version accidentally got it - makes every frame arrive.

**The twenty user-IR cabinets: the install path exists.** The platform's file area could only be read from
the firmware's side; it can now be written too (`gp5_file_write`, three link commands, `tools/file_upload.py`),
verified on the pedal by writing 300 bytes and reading them back identical. That was the missing half: a
cabinet impulse response can now be put on the pedal without Launchpad. What remains is joining it to the
cabinet slot - read the file when the app selects a user-IR id, hand the taps to the DSP, convolve - and
working around a channel quirk found while measuring it: a firmware command's *reply* is lost intermittently
(3 of 8 for a 15-byte frame, 1 of 8 for 27 bytes), most likely the reply colliding with the audio link's own
frames, so the loader needs to retry.

**The twenty user-IR cabinets: a plan, not a feature.** These slots hold a short impulse response the player
supplies, so the cabinet has to convolve rather than shape with a fixed network. That was written and measured
this round, and then taken out again, because nothing in this build can install an impulse response:

* the convolution itself is straightforward and was verified: a 64-tap FIR with a doubled history buffer (so
  the read is a plain run of samples and never wraps) gives the response it should - a two-tap difference
  kernel measured **+32 dB from 100 Hz to 4 kHz** offline, exactly as the maths says, and +28.8 dB on the
  pedal when the kernel was loaded by hand.
* what does not work yet is getting the kernel *in*. The app's own upload (the "IR list" transaction exists in
  the captures, its write format does not) is unknown. The platform's file area - the right home for it - is
  now writable from the link (see above), so the remaining work is the firmware-side join (read the file on
  selection, send the taps to the DSP with retries) rather than a missing mechanism.
* it would also be the most expensive stage in the chain: one tap costs about a thousand cycles a block once
  the rest of the chain is running (the history read is memory-bound), so sixty-four taps is roughly a third
  of the budget and would only fit in a preset that leaves other slots off.

So the slot list stays as it is: twenty ids the app offers and this firmware answers with the model cabinet,
until the upload format is known.

**The stage dispatch was the biggest cost of all.** With the chain already running as one loop per stage,
an EQ whose every band sat at 0 dB still measured 24k cycles a block - more than the same EQ with its bands
moved. The cause was dispatching *per sample*: a switch on the stage number plus a call, sixty-four times a
block, for every stage. Moving the switch outside the sample loop (one switch per stage per block, the loop
inside it) took the whole chain from **296k to 217k cycles** - from 107 % of the budget down to 78 %, and
from hundreds of over-budget blocks to none. Two smaller things came with it: an EQ band at 0 dB is exactly
an identity filter (b1 equals a1, b2 equals a2), so those bands are skipped outright, and a half-rate reverb
tail was written and then removed again - it saved 18k but made the tail darker and the dispatch fix had
already bought more headroom than it needed, so the full-rate tail stayed.

**Denormals cost more than any algorithm here.** Two drive models measured 156k and 417k cycles a block
against 34k for their neighbours - the same code, the same knob positions, only a different table row. The
cause is that a filter whose coefficient decays slowly (a tone control at 500 Hz, for instance) leaves its
state in the denormal range, and a denormal operation traps on this core: a hundred cycles instead of one.
Two fixes, both in the platform's DSP start-up and the chain's input:

* `FPSCR.FZ` is now set (`platform/dsp/audio.h`), so results are flushed to zero. That alone took one model
  from 156k to 29k.
* The chain adds an alternating dither at -240 dBFS to each input sample, which keeps the states out of the
  denormal range even where a result is not a denormal. That took the other model from 417k to 34k.
* `drive_shape` also bounds its input at +-64: past that the curves are flat, and the polynomials would
  square the value into an infinity and produce a NaN.

**`tools/dsp_bench.py` makes the numbers repeatable.** The pedal keeps its settings between connections, and
half a dozen ad hoc measurements this round were wrong because a previous experiment had left a slot on or a
model selected. The tool turns every slot off, sets every model to 0 and the level knobs to 100, then
measures. From that state: base 5k; gate 4k, input 39k, drive 9k, amp 23k, cabinet 14k, EQ 25k, mod 17k, delay 11k,
reverb 28k, tone catch 3k; **whole chain 217k, 78 % of the budget, no over-budget block in 1381**. A
preset with every slot on and the heaviest model in each measured 206k (74 %).

**Every slot swept (round 48).** `tools/valeton/model_sweep.py` over all ten slots on the pedal, after the
performance work and the amp-table fix:

| slot | result |
|---|---|
| DST | all ten models distinct and sounding |
| AMP | every model distinct at the tested points; no duplicate rows in the table |
| CAB | all twenty built-in cabinets distinct |
| EQ | all five models distinct |
| MOD | every model distinct (the two flangers differ in delay range, which a spectrum at one setting cannot see) |
| DLY | all ten distinct |
| RVB | all ten distinct |
| PRE | all ten distinct |
| N->S | one tone shaper, as designed |
| NR | one gate, as designed |

**A regression sweep found rows that were literally the same model.** Re-running the model sweep over every slot
after the performance work, three amp rows turned out to be identical in every field that reaches the DSP:
Baseman Norm and Baseman Bright, Soloist 100 Lead and Boger XT Red V, and the two Acoustic Preamps. Two models
that agree on family, clip, gain range and trim sound the same, so those were three silent duplicates in the
app's list. Each now has its own gain range and output trim, which is what this model has to distinguish real
amps whose captures the research does not carry - and the table is checked for duplicate rows directly, not
only through the sweep.

The sweep still reports the *saturated* high-gain models as sounding alike at its fixed gain - the Diezel, ENGL
and 5150 rows all clip to the same shape there - which is expected: telling them apart would need the
catalogue's own captures. The same goes for the two flanger models, which differ in delay range rather than in
the spectrum the sweep measures.

**Cost per block** - and how it is measured, with a caveat. `tools/dsp_load.py` reads a report the firmware
keeps itself (command `0x7F1C`): each block is timed with the core cycle counter, the audio blocks and the
blocks that re-derive a slot are counted apart, and the average and worst are returned. Its *relative*
readings are useful - one slot at a time it reports gate 28k, input 43k, drive 43k, cabinet 27k, EQ 36k,
mod 59k, delay 37k, reverb 122k, tone 39k cycles, and a full chain around 356k on average. But the absolute
number does not reconcile with the audio: 356k of a nominal 278 000-cycle budget would mean the DSP runs at
four thirds of real time, and the same pedal plays a 440 Hz tone back at exactly 440.0 Hz. So either the core
clock or the block size assumed by the budget is not what this build runs at, and no load claim should be
made until that is settled - the report is a diagnostic, not a gate.

**Cost per block** measured one slot at a time (platform report, see the caveat above): drive 48k, amp 47k, cabinet 37k, EQ 43k, mod 43k, delay 48k,
reverb 106k, input 36k, harmoniser 78k of the 278k budget. Their sum is close to the budget, so a full chain
is the case to watch - and it was verified by its outcome rather than by the counters: a heavy preset with
nine blocks on plays a steady noise signal at -24 dBFS with every half-second window within 2.4 dB and no
silent gap, while eight parameter changes arrive during playback. The platform's own worst-block counter is
not usable for this: its "last block" field is frozen, its maximum is dominated by whichever heavy block
happens first, and the late-block counter never moves because this build processes blocks on demand.
