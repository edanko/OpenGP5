# GP-5 FX

A firmware for the Valeton GP-5 that gives the pedal the ten effect slots the Valeton app shows, the app's
patch and preset protocol, and the DSP work to make them sound. It is an application on top of the OpenGP5
platform: plain C on both processors, no vendor code, no assembly.

## What it does

| slot | what is in it |
|---|---|
| NR | a noise gate |
| PRE | ten input models: boosts, compressors, a wah and a pitch shifter (octave, harmony, detune) |
| DST | ten drives, from a clean boost to fuzz |
| AMP | 32 amp voicings across the Fender, Vox, Marshall, Orange, modern and bass families, plus two acoustic preamps |
| CAB | twenty built-in cabinets, plus **twenty user slots** that convolve an impulse response you supply |
| EQ | five 5-band equalisers |
| MOD | eleven modulation models: choruses, flangers, phaser, vibe, tremolo, rotary |
| DLY | ten delays, including tape and analog voicings |
| RVB | ten reverbs, from a small room to a plate |
| N→S | a tone shaper for the last position in the chain |

The chain runs in a 278,000-cycle budget per block with every slot on and the heaviest model in each, at about
four fifths of the budget - measured on the pedal, not estimated.

## Building and flashing

```sh
bash platform/build_firmware.sh gp5fx            # -> build/GP-5_gp5fx.bin
python3 tools/gp5tool.py flash build/GP-5_gp5fx.bin --sections all
```

The image is an ordinary OpenGP5 image: the factory loader takes it, and the pedal's own screen and controls
work as any OpenGP5 firmware's do.

## The app

The app's own protocol is implemented and was verified against captures of a real session: the device
handshake, the per-block effect list, reading and writing a patch record, changing a patch, changing an effect
or a parameter, switching a block, reading the preset list, and saving and loading presets.

Over Bluetooth the pedal advertises, is found by the app and accepts connections: the phone's own Bluetooth
settings completed one (the pedal logged `connected (interval 12 x 1.25 ms)` and held it until the phone closed
it). The scan response carries the BLE-MIDI service identifier and must stay in the advertising descriptor
chain - without it nothing finds the pedal at all, which is what the earlier rounds were chasing.

## Presets and impulse responses

Sixteen presets, which is what the platform's 8 KB store holds one record each. The app lists exactly that many
and refuses any other, so it never offers a slot the firmware cannot keep.

To install a cabinet impulse response (up to 64 taps, 1.45 ms, which is the part of a cabinet that carries its
character):

```sh
python3 tools/ir_upload.py --file my-response.f32    # little-endian float32, installed as "ir0"
```

or put the taps in a file called `ir0` .. `ir19` in the platform's file area and select the slot in the app.
`tools/ir_upload.py --check` installs a two-tap difference filter and measures the result: it should come out at
+32 dB from 100 Hz to 4 kHz.

## Checking it

```sh
python3 tools/verify_all.py            # host tests, build, image, simulator, self-test, app sessions
python3 tools/verify_all.py --sweep DST,RVB   # plus a model sweep per slot on the pedal
python3 tools/dsp_bench.py slots       # what each slot costs, from a known state
```

## Limits

* **Bluetooth connection**: see above. This is the one thing standing between the firmware and the app over
  the air.
* **The amp models and the two flangers**: the catalogue carries no captures for them, so they are voiced from
  gain range, output trim and family. Two rows that agree on all three sound the same, and the sweep checks for
  that; telling these apart properly needs the captures.
* **N→S**: one tone shaper, because the captures carry its control curves but not its response.
