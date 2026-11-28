/* model_names.h - the model names the screen shows, one array per block, in the same order as the DSP's own
 * model tables (firmwares/gp5fx/dsp headers). Names only: the screen turns a model's number into its name. */
#ifndef GP5FX_MODEL_NAMES_H
#define GP5FX_MODEL_NAMES_H

static const char *const dst_names[] = { "Green Drive", "Yellow Drive", "Super Drive", "Smooth Dist", "Plustortion", "Crunchist", "Black Tail", "Bend Fuzz", "Face Fuzz", "Bass Crusher", };

static const char *const amp_names[] = { "Tweed Lux", "Baseman Norm", "Black Twin", "Voxy 30HW Norm", "Jazz Clean", "Emperor Clean", "Superstar Clean", "Marshell 45", "Marshell 50 Jump", "Marshell 800", "Baseman Bright", "Voxy 30HW TB", "Superb Dual Drive", "Soloist 100 Crunch", "Dr. 38 Drive", "Hot Kitty Drive", "Tangerine R100", "Dizzle VH B", "Dizzle VH+ B", "Engle Saga 1", "Eddie 51", "Soloist 100 Lead", "Rector Dual V", "Rector Dual M", "Powerengle Lead", "Fryman HB 2", "Boger XT Red V", "Ampage Classic", "Voxy Bass", "Messe Bass 400", "Acoustic Preamp 1", "Acoustic Preamp 2", };

static const char *const cab_names[] = { "TWD 1x8", "Viblux 1x12", "Voks 1x12", "Dark Star 1x12", "TWD 2x12", "Double 2x12", "Star 2x12", "Jazz 2x12", "Voxy 2x12", "BritGN 2x12", "BritGN 4x12", "Boger 4x12", "Dizzy 4x12", "Halen 4x12", "Sol 4x12", "Dual 4x12", "Engle 4x12", "Tang 4x12", "B-man 2x10", "Ampage 4x10", };

static const char *const mod_names[] = { "Aozora Chorus", "Choruium B", "Jetter", "Jetter N", "Phaser 90", "Minivibe", "Pulser", "Shiver", "Helicopter", "Sine Trem", "Bias Trem", };

static const char *const dly_names[] = { "Pure Eko", "Analog Eko", "Slapback", "Sweetie", "Mag Eko", "Tube Eko", "Backmask", "Ring Eko", "Sweep Eko", "Ping Pong", };

static const char *const rvb_names[] = { "Studio", "Room", "Hall", "Church", "Large Plate", "Small Plate", "Spring", "Northstar", "Oceandeep", "Cloud", };

static const char *const pre_names[] = { "Comprosso", "Comparoma 4", "Enhancer", "Micro Boost", "Beefy Boost", "Toucher", "Crier", "Clean Octa", "Harmony", "Detune", };

static const char *const nr_names[] = { "AI Gate", };

static const char *const eq_names[] = { "Guitar EQ 1", "Guitar EQ 2", "Bass EQ 1", "Bass EQ 2", "V-EQ", };

static const char *const ns_names[] = { "Tone Catch 1", "Tone Catch 2", "Tone Catch 3", "Tone Catch 4", "Tone Catch 5", "Tone Catch 6", "Tone Catch 7", "Tone Catch 8", "Tone Catch 9", "Tone Catch 10", "Tone Catch 11", "Tone Catch 12", "Tone Catch 13", "Tone Catch 14", "Tone Catch 15", "Tone Catch 16", "Tone Catch 17", "Tone Catch 18", "Tone Catch 19", "Tone Catch 20", "Tone Catch 21", "Tone Catch 22", "Tone Catch 23", "Tone Catch 24", "Tone Catch 25", "Tone Catch 26", "Tone Catch 27", "Tone Catch 28", "Tone Catch 29", "Tone Catch 30", "Tone Catch 31", "Tone Catch 32", "Tone Catch 33", "Tone Catch 34", "Tone Catch 35", "Tone Catch 36", "Tone Catch 37", "Tone Catch 38", "Tone Catch 39", "Tone Catch 40", "Tone Catch 41", "Tone Catch 42", "Tone Catch 43", "Tone Catch 44", "Tone Catch 45", "Tone Catch 46", "Tone Catch 47", "Tone Catch 48", "Tone Catch 49", "Tone Catch 50", "Tone Catch 51", "Tone Catch 52", "Tone Catch 53", "Tone Catch 54", "Tone Catch 55", "Tone Catch 56", "Tone Catch 57", "Tone Catch 58", "Tone Catch 59", "Tone Catch 60", "Tone Catch 61", "Tone Catch 62", "Tone Catch 63", "Tone Catch 64", "Tone Catch 65", "Tone Catch 66", "Tone Catch 67", "Tone Catch 68", "Tone Catch 69", "Tone Catch 70", "Tone Catch 71", "Tone Catch 72", "Tone Catch 73", "Tone Catch 74", "Tone Catch 75", "Tone Catch 76", "Tone Catch 77", "Tone Catch 78", "Tone Catch 79", "Tone Catch 80", };

#define DST_MODELS 10

#define AMP_MODELS 32

#define CAB_MODELS 20

#define MOD_MODELS 11

#define DLY_MODELS 10

#define RVB_MODELS 10

#define PRE_MODELS 10

#define NR_MODELS 1

#define EQ_MODELS 5

#define NS_MODELS 80

#endif
