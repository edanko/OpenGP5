# The Valeton effect catalogue — the porting worklist

Extracted from the research tree (`work/catalogue/gp5_effects.json`), decoded from the official
app: every effect the pedal offers, the circuit it models, and its own controls with ranges and
defaults. This is the target list for the effect engine — not a design of ours.

Slots are the pedal's chain positions; a preset's patch record stores one block per slot.

| slot | module | effects | what it is |
|---|---|---|---|
| NR | m0 | 1 | AI Gate |
| PRE | m1 | 10 | Comprosso, Comparoma 4, Enhancer, Micro Boost, Beefy Boost, Toucher, Crier, Clean Octa, Harmony, Detune |
| DST | m2 | 10 | Green Drive, Yellow Drive, Super Drive, Smooth Dist, Plustortion, Crunchist, Black Tail, Bend Fuzz, Face Fuzz, Bass Crusher |
| AMP | m3 | 32 | Tweed Lux, Baseman Norm, Black Twin, Voxy 30HW Norm, Jazz Clean, Emperor Clean, Superstar Clean, Marshell 45, Marshell 50 Jump, Marshell 800, Baseman … |
| CAB | m4 | 40 | TWD 1x8, Viblux 1x12, Voks 1x12, Dark Star 1x12, TWD 2x12, Double 2x12, Star 2x12, Jazz 2x12, Voxy 2x12, BritGN 2x12, BritGN 4x12, Boger 4x12, Dizzy 4… |
| EQ | m5 | 5 | Guitar EQ 1, Guitar EQ 2, Bass EQ 1, Bass EQ 2, V-EQ |
| MOD | m6 | 11 | Aozora Chorus, Choruium B, Jetter, Jetter N, Phaser 90, Minivibe, Pulser, Shiver, Helicopter, Sine Trem, Bias Trem |
| DLY | m7 | 10 | Pure Eko, Analog Eko, Slapback, Sweetie, Mag Eko, Tube Eko, Backmask, Ring Eko, Sweep Eko, Ping Pong |
| RVB | m8 | 10 | Studio, Room, Hall, Church, Large Plate, Small Plate, Spring, Northstar, Oceandeep, Cloud |
| N→S | m9 | 80 | Tone Catch 1, Tone Catch 2, Tone Catch 3, Tone Catch 4, Tone Catch 5, Tone Catch 6, Tone Catch 7, Tone Catch 8, Tone Catch 9, Tone Catch 10, Tone Catc… |

## Every effect, its origin circuit, and its controls

### NR (module m0)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| AI Gate | Gate | ISP Decimator | THRE 0–100 (50) |

### PRE (module m1)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| Comprosso | Comp | Ross Compressor | Sustain 0–100 (20), VOL 0–100 (50) |
| Comparoma 4 | Comp | Keeley Compressor | Sustain 0–100 (20), Attack 0–100 (60), VOL 0–100 (50), Clip 0–100 (10) |
| Enhancer | Boost | Xotic EP Booster | Gain 0–100 (20), +3dB 0–1 (1), Bright 0–1 (1) |
| Micro Boost | Boost | MXR M133 Micro Amp | Gain 0–100 (50) |
| Beefy Boost | Boost | Xotic BB Preamp | Gain 0–100 (20), VOL 0–100 (50), Bass 0–100 (50), Treble 0–100 (50) |
| Toucher | Filter | Original: Toucher (Ampero) | Sense 0–100 (50), Range 0–100 (50), Q 0–100 (50), Mix 0–100 (50), Mode 0–1 (0) |
| Crier | Filter | Original: Crier (Ampero) | Depth 0–100 (50), Rate 0.10–10.00 (0.50), VOL 0–100 (50), Low 0–100 (25), Q 0–100 (70), High 0–100 (60) |
| Clean Octa | Pitch | Original: Ampero | Low 0–100 (50), High 0–100 (50), Dry 0–100 (50) |
| Harmony | Pitch | Original: Ampero | High 0–24 (+12), Low -24–0 (-12), Dry 0–100 (50), H-VOL 0–100 (50), L-VOL 0–100 (50) |
| Detune | Pitch | Original | Detune -50–50 (-25), Wet 0–100 (50), Dry 0–100 (50) |

### DST (module m2)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| Green Drive | OD | Ibanez TS808 | Gain 0–100 (40), Tone 0–100 (70), VOL 0–100 (50) |
| Yellow Drive | OD | Boss OD-1 | Gain 0–100 (40), VOL 0–100 (50) |
| Super Drive | OD | Boss SD-1 (MIJ) | Gain 0–100 (50), Tone 0–100 (50), VOL 0–100 (50) |
| Smooth Dist | Distortion | Boss DS-1 (MIJ) | Gain 0–100 (50), Tone 0–100 (50), VOL 0–100 (50) |
| Plustortion | Distortion | MXR M104 Distortion+ | Gain 0–100 (50), VOL 0–100 (50) |
| Crunchist | Distortion | MI Audio Crunch Box | Gain 0–100 (50), Tone 0–100 (50), VOL 0–100 (50) |
| Black Tail | Distortion | ProCo The Rat (LM308 Ver. ) | Gain 0–100 (50), Filter 0–100 (50), VOL 0–100 (50) |
| Bend Fuzz | Fuzz | Sola Sound Tone Bender Mk II | Fuzz 0–100 (50), VOL 0–100 (50) |
| Face Fuzz | Fuzz | Dallas-Arbiter Fuzz Face (Germanium) | Fuzz 0–100 (50), VOL 0–100 (50) |
| Bass Crusher | Bass Drive | Boss ODB-3 | Gain 0–100 (50), Blend 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Treble 0–100 (50) |

### AMP (module m3)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| Tweed Lux | Clean | Fender Tweed Deluxe 5E3 | Gain 0–100 (30), Tone 0–100 (50), VOL 0–100 (50) |
| Baseman Norm | Clean | Fender 5F6-A Tweed bassman Norm input | Gain 0–100 (30), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Black Twin | Clean | Fender '65 Blackface Twin Reverb | Gain 0–100 (35), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (40), Treble 0–100 (60), Bright 0–1 (1) |
| Voxy 30HW Norm | Clean | VOX AC30 | Gain 0–100 (30), Tone Cut 0–100 (50), VOL 0–100 (50), Bright 0–1 (0) |
| Jazz Clean | Clean | Roland JC120 | VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50), Bright 0–1 (0) |
| Emperor Clean | Clean | Matchless Chieftain | Gain 0–100 (25), PRES 0–100 (65), VOL 0–100 (50), Bass 0–100 (45), Middle 0–100 (50), Treble 0–100 (65) |
| Superstar Clean | Clean | Mesa/Boogie Lone Star CH1 | Gain 0–100 (25), PRES 0–100 (65), VOL 0–100 (50), Bass 0–100 (45), Middle 0–100 (50), Treble 0–100 (65) |
| Marshell 45 | Drive | Marshall JTM45 Norm | Gain 0–100 (25), PRES 0–100 (65), VOL 0–100 (50), Bass 0–100 (45), Middle 0–100 (50), Treble 0–100 (65) |
| Marshell 50 Jump | Drive | Marshall JMP50 Jump | Gain 1 0–100 (40), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50), Gain 2 0–100 (50) |
| Marshell 800 | Drive | Marshall JCM800 | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Baseman Bright | Drive | Fender 5F6-A Tweed bassman Bright input | Gain 0–100 (35), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Voxy 30HW TB | Drive | VOX AC30 | Gain 0–100 (30), Tone Cut 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Treble 0–100 (50), Char 0–1 (0) |
| Superb Dual Drive | Drive | Supro Dual-Tone 1624T (1+2) | Gain 1 0–100 (30), Tone 1 0–100 (50), Gain 2 0–100 (50), Tone 2 0–100 (50), VOL 0–100 (50) |
| Soloist 100 Crunch | Drive | Soldano SLO100 | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Dr. 38 Drive | Drive | Dr. Z Maz 38 (hi input) | Gain 0–100 (50), Tone Cut 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Hot Kitty Drive | Drive | Badcat Hot Cat | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Edge 0–100 (50), Treble 0–100 (50) |
| Tangerine R100 | Hi Gain | Orange Rockerverb 100 | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Dizzle VH B | Hi Gain | Diezel VH4 CH3 (blue panel) | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Dizzle VH+ B | Hi Gain | Diezel VH4 CH4 (blue panel) | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Engle Saga 1 | Hi Gain | ENGL Savage 120 CH4 | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Eddie 51 | Hi Gain | Peavey 5150 | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50), PRES 0–100 (50) |
| Soloist 100 Lead | Hi Gain | Soldano SLO100 OD ch | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Rector Dual V | Hi Gain | Mesa/Boogie Dual Rectifier (CH3, vintage) | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Rector Dual M | Hi Gain | Mesa/Boogie Dual Rectifier (CH3, modern) | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Powerengle Lead | Hi Gain | ENGL Powerball CH4 | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Fryman HB 2 | Hi Gain | Friedman BE100 (HBE ch) | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Boger XT Red V | Hi Gain | Bogner XTC red CH (vintage) | Gain 0–100 (50), PRES 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Ampage Classic | Bass | Ampeg SVT | Gain 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), MidFreq 0–4 (1), Treble 0–100 (50), VOL 0–100 (50) |
| Voxy Bass | Bass | VOX AC100 | VOL 0–100 (50), Bass 0–100 (50), Treble 0–100 (50) |
| Messe Bass 400 | Bass | Mesa/Boogie Bass 400+ | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Acoustic Preamp 1 | Acoustic | AER Colourizer (EQ f1) | Volume 0–100 (50), Tone 0–100 (50), Balance 0–100 (50), EQ Freq 0–100 (50), EQ Q 0–100 (50), EQ Gain 0–100 (50) |
| Acoustic Preamp 2 | Acoustic | AER Colourizer (EQ f2) | Volume 0–100 (50), Tone 0–100 (50), Balance 0–100 (50), EQ Freq 0–100 (50), EQ Q 0–100 (50), EQ Gain 0–100 (50) |

### CAB (module m4)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| TWD 1x8 | Small Cab |  | VOL 0–100 (50) |
| Viblux 1x12 | Small Cab |  | VOL 0–100 (50) |
| Voks 1x12 | Small Cab |  | VOL 0–100 (50) |
| Dark Star 1x12 | Small Cab |  | VOL 0–100 (50) |
| TWD 2x12 | Small Cab |  | VOL 0–100 (50) |
| Double 2x12 | Small Cab |  | VOL 0–100 (50) |
| Star 2x12 | Small Cab |  | VOL 0–100 (50) |
| Jazz 2x12 | Small Cab |  | VOL 0–100 (50) |
| Voxy 2x12 | Small Cab |  | VOL 0–100 (50) |
| BritGN 2x12 | Small Cab |  | VOL 0–100 (50) |
| BritGN 4x12 | Large Cab |  | VOL 0–100 (50) |
| Boger 4x12 | Large Cab |  | VOL 0–100 (50) |
| Dizzy 4x12 | Large Cab |  | VOL 0–100 (50) |
| Halen 4x12 | Large Cab |  | VOL 0–100 (50) |
| Sol 4x12 | Large Cab |  | VOL 0–100 (50) |
| Dual 4x12 | Large Cab |  | VOL 0–100 (50) |
| Engle 4x12 | Large Cab |  | VOL 0–100 (50) |
| Tang 4x12 | Large Cab |  | VOL 0–100 (50) |
| B-man 2x10 | Bass Cab |  | VOL 0–100 (50) |
| Ampage 4x10 | Bass Cab |  | VOL 0–100 (50) |
| User IR 1 | User IR |  | VOL 0–100 (50) |
| User IR 2 | User IR |  | VOL 0–100 (50) |
| User IR 3 | User IR |  | VOL 0–100 (50) |
| User IR 4 | User IR |  | VOL 0–100 (50) |
| User IR 5 | User IR |  | VOL 0–100 (50) |
| User IR 6 | User IR |  | VOL 0–100 (50) |
| User IR 7 | User IR |  | VOL 0–100 (50) |
| User IR 8 | User IR |  | VOL 0–100 (50) |
| User IR 9 | User IR |  | VOL 0–100 (50) |
| User IR 10 | User IR |  | VOL 0–100 (50) |
| User IR 11 | User IR |  | VOL 0–100 (50) |
| User IR 12 | User IR |  | VOL 0–100 (50) |
| User IR 13 | User IR |  | VOL 0–100 (50) |
| User IR 14 | User IR |  | VOL 0–100 (50) |
| User IR 15 | User IR |  | VOL 0–100 (50) |
| User IR 16 | User IR |  | VOL 0–100 (50) |
| User IR 17 | User IR |  | VOL 0–100 (50) |
| User IR 18 | User IR |  | VOL 0–100 (50) |
| User IR 19 | User IR |  | VOL 0–100 (50) |
| User IR 20 | User IR |  | VOL 0–100 (50) |

### EQ (module m5)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| Guitar EQ 1 | EQ | Original | 125Hz -50–50 (0), 400Hz -50–50 (0), 800Hz -50–50 (0), 1.6kHz -50–50 (0), 4kHz -50–50 (0), VOL 0–100 (50) |
| Guitar EQ 2 | EQ | Original | 100Hz -50–50 (0), 500Hz -50–50 (0), 1kHz -50–50 (0), 3kHz -50–50 (0), 6kHz -50–50 (0), VOL 0–100 (50) |
| Bass EQ 1 | EQ | Original | 33Hz -50–50 (0), 150Hz -50–50 (0), 600Hz -50–50 (0), 2kHz -50–50 (0), 8kHz -50–50 (0), VOL 0–100 (50) |
| Bass EQ 2 | EQ | Original | 50Hz -50–50 (0), 120Hz -50–50 (0), 400Hz -50–50 (0), 800Hz -50–50 (0), 4.5kHz -50–50 (0), VOL 0–100 (50) |
| V-EQ | EQ | Mesa Boogie 5-band EQ | 80Hz -50–50 (0), 240Hz -50–50 (0), 750Hz -50–50 (0), 2.2kHz -50–50 (0), 6.6kHz -50–50 (0) |

### MOD (module m6)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| Aozora Chorus | Chorus | Arion SCH-1 | Depth 0–100 (50), Rate 0.10–10.00 (0.5), Tone 0–100 (50) |
| Choruium B | Chorus | Boss CE-2B | Depth 0–100 (50), Rate 0.10–10.00 (0.5), VOL 0–100 (50) |
| Jetter | Flanger | Original | Depth 0–100 (50), Rate 0.10–10.00 (0.5), P.Delay 0–100 (50), F.Back 0–100 (50) |
| Jetter N | Flanger | Original | Depth 0–100 (50), Rate 0.10–10.00 (0.5), P.Delay 0–100 (50), F.Back 0–100 (50) |
| Phaser 90 | Phaser | MXR Phase 90 | Rate 0.10–10.00 (0.5) |
| Minivibe | Phaser | Voodoo Lab Micro Vibe | Depth 0–100 (50), Rate 0.10–10.00 (0.5) |
| Pulser | Vibrato | Boss VB-2 | Depth 0–100 (50), Rate 0.10–10.00 (0.5) |
| Shiver | Vibrato | Original | Depth 0–100 (50), Rate 0.10–10.00 (0.5), VOL 0–100 (50) |
| Helicopter | Tremolo | Demeter Tremulator | Depth 0–100 (50), Rate 0.10–10.00 (0.5) |
| Sine Trem | Tremolo | Original: GP-100 | Depth 0–100 (50), Rate 0.10–10.00 (0.5), VOL 0–100 (50) |
| Bias Trem | Tremolo | Original: GP-100 | Depth 0–100 (50), Rate 0.10–10.00 (0.5), VOL 0–100 (50), Bias 0–100 (50) |

### DLY (module m7)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| Pure Eko | Delay |  | Mix 0–100 (20), Time 20–1000 (500), F.Back 0–100 (30), Trail 0–1 (0) |
| Analog Eko | Delay |  | Mix 0–100 (20), Time 20–4000 (500), Feedback 0–100 (50), Trail 0–1 (0) |
| Slapback | Delay |  | Mix 0–100 (20), Time 20–300 (150), F.Back 0–100 (30), Trail 0–1 (0) |
| Sweetie | Delay | Boss DM-2 | Mix 0–100 (20), Time 20–1000 (500), F.Back 0–100 (30), Trail 0–1 (0) |
| Mag Eko | Delay |  | Mix 0–100 (20), Time 20–1000 (500), F.Back 0–100 (30), Trail 0–1 (0) |
| Tube Eko | Delay |  | Mix 0–100 (20), Time 20–1000 (500), F.Back 0–100 (30), Trail 0–1 (0) |
| Backmask | Delay |  | Mix 0–100 (20), Time 20–780 (500), F.Back 0–100 (30), Trail 0–1 (0) |
| Ring Eko | Delay |  | Mix 0–100 (20), Time 20–1000 (500), F.Back 0–100 (30), R-Mix 0–100 (50), Freq 0–100 (50), Tone 0–100 (50), Trail 0–1 (0) |
| Sweep Eko | Delay |  | Mix 0–100 (20), Time 20–1000 (500), F.Back 0–100 (30), S-Depth 0–100 (50), S-Rate 0–100 (50), Trail 0–1 (0) |
| Ping Pong | Delay |  | Mix 0–100 (20), Time 20–500 (500), F.Back 0–100 (30), Trail 0–1 (0) |

### RVB (module m8)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| Studio | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Damp 0–100 (0), Trail 0–1 (0) |
| Room | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Trail 0–1 (0) |
| Hall | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Trail 0–1 (0) |
| Church | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Trail 0–1 (0) |
| Large Plate | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Trail 0–1 (0) |
| Small Plate | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Damp 0–100 (50), Trail 0–1 (0) |
| Spring | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Trail 0–1 (0) |
| Northstar | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Trail 0–1 (0) |
| Oceandeep | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Trail 0–1 (0) |
| Cloud | Reverb |  | Mix 0–100 (30), Decay 0–100 (50), Damp 0–100 (0), Mod 0–100 (50), Trail 0–1 (0) |

### N→S (module m9)

| effect | type | models | controls (range, default) |
|---|---|---|---|
| Tone Catch 1 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 2 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 3 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 4 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 5 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 6 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 7 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 8 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 9 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 10 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 11 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 12 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 13 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 14 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 15 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 16 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 17 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 18 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 19 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 20 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 21 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 22 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 23 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 24 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 25 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 26 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 27 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 28 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 29 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 30 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 31 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 32 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 33 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 34 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 35 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 36 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 37 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 38 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 39 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 40 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 41 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 42 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 43 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 44 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 45 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 46 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 47 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 48 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 49 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 50 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 51 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 52 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 53 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 54 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 55 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 56 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 57 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 58 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 59 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 60 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 61 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 62 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 63 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 64 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 65 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 66 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 67 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 68 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 69 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 70 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 71 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 72 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 73 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 74 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 75 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 76 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 77 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 78 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 79 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |
| Tone Catch 80 | SnapTone |  | Gain 0–100 (50), VOL 0–100 (50), Bass 0–100 (50), Middle 0–100 (50), Treble 0–100 (50) |

