# GP-5 FX

**Status: the DST slot is the pedal's real drive set; the rest is still a reference chain.** The ten
drives below are the models the pedal offers, with their own controls and circuits
([catalogue](../../docs/valeton-effect-catalogue.md)); the amp tone stack, cabinet, chorus, delay and
reverb are still ordinary designs standing in until their slots are ported
([plan](../../docs/valeton-effects-port.md)).

A guitar chain for the pedal, controlled from the Valeton app (or the screen, the knobs and MIDI):

    overdrive -> amp tone stack -> cabinet -> chorus -> delay -> reverb

## The DST slot: ten real drive models

| model | circuit modelled | knobs |
|---|---|---|
| Green Drive | Ibanez TS-808 | Gain, Tone, VOL |
| Yellow Drive | Boss OD-1 | Gain, VOL |
| Super Drive | Boss SD-1 (MIJ) | Gain, Tone, VOL |
| Smooth Dist | Boss DS-1 (MIJ) | Gain, Tone, VOL |
| Plustortion | MXR Distortion+ | Gain, VOL |
| Crunchist | MI Audio Crunch Box | Gain, Tone, VOL |
| Black Tail | ProCo Rat (LM308) | Gain, Filter, VOL |
| Bend Fuzz | Tone Bender Mk II | Fuzz, VOL |
| Face Fuzz | Fuzz Face (germanium) | Fuzz, VOL |
| Bass Crusher | Boss ODB-3 | Gain, Blend, VOL, Bass, Treble |

`Drive Model` picks one (0–9); each model's gain range, clipper shape and symmetry, coupling high-pass
and tone network are its own (`dsp/drive.h`), so the ten sound and respond differently — measured on the
pedal: TS-808 19.6 % THD at full gain, Distortion+ 15.0 %, Rat 26.5 %, Fuzz Face 26.2 %, ODB-3 26.4 %
with its clean blend, and the TS-808's tone control moves harmonics from 9.9 % (dark) to 15.0 % (bright).

## How the app's blocks map

The preset record has one block per chain slot (catalogue order: gate, pre, **drive**, **amp**, cab, eq,
**mod**, **delay**, **reverb**). `fw_app_param()` in `nds32/firmware.c` maps them, per model where the knob
order differs:

| app block | parameters | our parameters |
|---|---|---|
| 2 (drive) | per model, catalogue order | Gain/Tone or Filter/Fuzz, VOL, Blend, Bass, Treble |
| 3 (amp) | 3, 4, 5 | Bass, Mid, Treble |
| 6 (mod) | 0, 1, 7 | chorus rate (Hz), depth, mix |
| 7 (delay) | 0, 1, 7 | time (ms), feedback, mix |
| 8 (reverb) | 0 | reverb mix |

## Controls
|---|---|
| turn PARA | pick a row: drive, tone, level, overdrive on/off, delay mix, reverb mix |
| click PARA | adjust the row picked (turn to change, click again when done) |
| hold PARA | save the sound into the preset shown |
| foot switch | overdrive on / off (LED mint / dim red) |
| volume knob | output level (the platform's default) |
| MIDI | controller 20 + k sets parameter k over its whole range; Program Change 0–3 loads presets |
| Valeton app | its parameter writes are mapped onto this chain (`fw_app_param()` in `nds32/firmware.c`) |

## The sound (`dsp/firmware.h`)

Ordinary float C, about 400 lines: a smooth asymmetric overdrive, a three-band RBJ tone stack,
a one-pole cabinet, a modulated-delay chorus, a one-second delay and a Freeverb-style reverb.
Big buffers live in the 122 KB block (106 KB used), the rest in 19.5 KB of variables (4.5 KB used).

## The Valeton app's mapping

The app edits its patch record by block index and parameter index. The stock preset's blocks are
what this chain answers to, so the app's own screens drive the effects here:

| app block | parameters | chain |
|---|---|---|
| 0 | 0 | level |
| 1 | 0, 1, 2, 3 | drive, bass, mid, treble |
| 6 | 0, 1, 7 | chorus rate (Hz), depth, mix |
| 7 | 0, 1, 7 | delay time (ms), feedback, mix |
| 8 | 0 | reverb mix |

## Checking it

```
python3 tools/run_effect.py gp5fx in.wav out.wav --set Drive=100 --set Delay_Mix=50   # on the computer
gp5_link.py set Drive 100 && gp5_link.py raw 117f1100     # the DSP's own measurement, on the pedal
```

`0x7F11` runs a settling test tone through the real chain on the DSP and replies with the input and
output levels and the first two harmonics, so the pedal can be checked without a guitar or a cable.

## Building and flashing

```
platform/build_firmware.sh gp5fx
python3 tools/gp5tool.py flash build/GP-5_gp5fx.bin --sections all
```
