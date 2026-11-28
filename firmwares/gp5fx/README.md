# GP-5 FX

A firmware for the GP-5 pedal: ten effect blocks, the DSP work to make them sound, and the pedal's own screen
and controls. It is an application on top of the OpenGP5 platform - plain C on both processors, no vendor code,
no assembly - and it is driven from [OpenGP5's phone remote](https://opengp5.github.io/remote/) over Bluetooth
or from the computer over USB.

## What it does

| slot | what is in it |
|---|---|
| NR | a noise gate |
| PRE | ten input models: boosts, compressors, a wah and a pitch shifter (octave, harmony, detune) |
| DST | ten drives, from a clean boost to fuzz |
| AMP | 32 amp voicings across the Fender, Vox, Marshall, Orange, modern and bass families, plus two acoustic preamps |
| CAB | twenty cabinets |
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

## The phone remote

The pedal is controlled from [OpenGP5's phone remote](https://opengp5.github.io/remote/) - a web page, nothing to
install: it connects over Bluetooth and shows this firmware's settings by block and its presets, and writes them
back live. The pedal advertises as **OpenGP5** with the Bluetooth MIDI service, so the page finds it directly.
The same commands work over USB (`tools/gp5_link.py`, Launchpad).

Turning the pedal's own knob shows up on the phone a moment later, and the remote's changes are heard at once.

## Amp models and gain

Each amp model runs as one, two or three preamp stages, each of which clips and hands a bounded signal to
the next - which is where a high-gain model's sustain comes from. The Gain knob sweeps the model's whole
range on the squared taper a real pot has, from a clean Fender's 12x to a 5150's 300x.

## Stereo

The delay and the reverb are the two blocks that make a stereo image. The delay reads a second tap 11 ms past
the left one (the ping-pong models use their other tap); the reverb splits its four combs into two pairs, one
per channel, and keeps a quarter of the other side in each so it stays coherent when summed to mono.
Everything else in the chain is mono, as it was.

## Presets

Sixteen slots, which is what the platform's store declares; about ten of them can be filled before the 4 KB
store sector runs out (a preset record is roughly 350 bytes), so the ten that come with the pedal are the start
of Valeton's own factory bank, imported by `tools/import_presets.py`:

| # | name | amp | cabinet |
|---|---|---|---|
| 1 | GreatPedal | Rector Dual V | Dual 4x12 |
| 2 | Neo Soul | Black Twin | Star 2x12 |
| 3 | Star Night | Jazz Clean | Jazz 2x12 |
| 4 | Power Lead | Powerengle Lead | Dizzy 4x12 |
| 5 | Heavy Dist | Engle Saga 1 | Halen 4x12 |
| 6 | Pure Clean | Voxy 30HW Norm | Jazz 2x12 |
| 7 | Smooth LD | Soloist 100 Lead | Sol 4x12 |
| 8 | Blues Man | Voxy 30HW TB | Voks 1x12 |
| 9 | Big Jazz | Jazz Clean | Jazz 2x12 |
| 10 | Solo Wah | Baseman Bright | BritGN 2x12 |

`tools/import_presets.py` reads the vendor bank, maps each preset's effects onto the models here by name and its
knob positions through the catalogue's ranges, and writes them into the pedal's slots over the link. Turn PARA to
a preset row, click, pick one, click again; hold PARA at the menu to save the current sound into the slot shown.

## Checking it

```sh
python3 tools/verify_all.py            # host tests, build, image, simulator, self-test, app sessions
python3 tools/verify_all.py --sweep DST,RVB   # plus a model sweep per slot on the pedal
python3 tools/dsp_bench.py slots       # what each slot costs, from a known state
```

## Limits

* **The amp models and the two flangers**: the catalogue carries no captures for them, so they are voiced from
  gain range, output trim and family. Two rows that agree on all three sound the same, and the sweep checks for
  that; telling these apart properly needs the captures.
* **N→S**: one tone shaper, because the captures carry its control curves but not its response.
