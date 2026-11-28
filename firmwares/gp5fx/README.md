# GP-5 FX

**This is a reference chain, not Valeton's effects.** The overdrive, tone stack, cabinet, chorus, delay
and reverb here are ordinary textbook designs, kept so the app, the parameters and the DSP link can be
exercised end to end. Porting the real Valeton voice models is a separate, documented effort
([docs/valeton-effects-port.md](../../docs/valeton-effects-port.md)).

A guitar chain for the pedal, controlled from the Valeton app (or the screen, the knobs and MIDI):

    overdrive -> amp tone stack -> cabinet -> chorus -> delay -> reverb

| control | does |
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
