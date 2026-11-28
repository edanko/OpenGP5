/* GP-5 FX parameters (OpenGP5 1.0: platform/dsp/gp5_params.h). The platform sends each change to the DSP,
 * keeps them across power-off, puts the preset-marked ones in the four presets, and lets the computer and the
 * Valeton app read and set them. The Valeton app's parameter writes are mapped onto these in nds32/firmware.c.
 *
 * The DST slot is the pedal's own ten drive models (docs/valeton-effect-catalogue.md): DST_MODEL picks one,
 * and the knobs that model has are the ones the app edits (Gain / Tone / VOL, plus Blend, Bass and Treble on
 * the bass drive). A model without a Tone knob simply ignores it. */
#define GP5_PARAMS(P, C)                                                                                       \
    P(DST_MODEL,  "Drive", "DST",   0,    9,   0, GP5_U_CUSTOM,    GP5_P_DSP | GP5_P_PRESET)                \
    C(DST_ON,    "Drive On",       "DST",   2, "Off|On", 1,              GP5_P_DSP)                               \
    P(DST_GAIN,   "Gain",        "DST",   0,  100,  40, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DST_TONE,   "Tone",        "DST",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DST_VOL,    "VOL",         "DST",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DST_BLEND,  "Blend",       "DST",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DST_BASS,   "Drive Bass",  "DST",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DST_TREBLE, "Drive Trbl",  "DST",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(AMP_MODEL,  "Amp",   "Amp",   0,   31,   0, GP5_U_CUSTOM,    GP5_P_DSP | GP5_P_PRESET)                \
    C(AMP_ON,    "Amp On",         "Amp",   2, "Off|On", 1,              GP5_P_DSP)                               \
    P(AMP_GAIN,   "Amp Gain",    "Amp",   0,  100,  40, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(AMP_BASS,   "Bass",        "Amp",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(AMP_MID,    "Mid",         "Amp",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(AMP_TREBLE, "Treble",      "Amp",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(AMP_PRES,   "Presence",    "Amp",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    C(AMP_BRIGHT, "Bright",      "Amp",   2, "Off|On", 0,              GP5_P_DSP | GP5_P_PRESET)                \
    P(AMP_VOL,    "Amp VOL",     "Amp",   0,  100,  60, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(CAB_MODEL,  "Cab",   "Cab",   0,   19,   0, GP5_U_CUSTOM,    GP5_P_DSP | GP5_P_PRESET)                \
    C(CAB_ON,     "Cab On",         "Cab",   2, "Off|On", 1,              GP5_P_DSP)                               \
    P(CAB_VOL,    "Cab VOL",     "Cab",   0,  100,  80, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(EQ_MODEL,   "EQ",          "EQ",      0,   4,   0, GP5_U_CUSTOM,  GP5_P_DSP | GP5_P_PRESET)                 \
    P(EQ_ON,      "EQ On",       "EQ",      0,   1,   1, GP5_U_NONE,    GP5_P_DSP)                               \
    P(EQ_B1,      "EQ 1",        "EQ",      0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                 \
    P(EQ_B2,      "EQ 2",        "EQ",      0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                 \
    P(EQ_B3,      "EQ 3",        "EQ",      0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                 \
    P(EQ_B4,      "EQ 4",        "EQ",      0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                 \
    P(EQ_B5,      "EQ 5",        "EQ",      0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                 \
    P(EQ_VOL,     "EQ VOL",      "EQ",      0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(MOD_MODEL,  "Mod",   "Mod",    0,  10,   0, GP5_U_CUSTOM,    GP5_P_DSP | GP5_P_PRESET)                \
    C(MOD_ON,    "Mod On",         "Mod",    2, "Off|On", 1,             GP5_P_DSP)                               \
    P(MOD_DEPTH,  "Depth",       "Mod",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(MOD_RATE,   "Rate",        "Mod",   10, 1000, 50, GP5_U_CUSTOM,  GP5_P_DSP | GP5_P_PRESET)                \
    P(MOD_TONE,   "Mod Tone",    "Mod",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(MOD_PDELAY, "P.Delay",     "Mod",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(MOD_FBACK,  "F.Back",      "Mod",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(MOD_VOL,    "Mod VOL",     "Mod",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(MOD_BIAS,   "Bias",        "Mod",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DLY_MODEL,  "Delay", "Delay",   0,   9,   0, GP5_U_CUSTOM,    GP5_P_DSP | GP5_P_PRESET)                \
    C(DLY_ON,    "Delay On",       "Delay",   2, "Off|On", 1,             GP5_P_DSP)                               \
    P(DLY_MIX,    "Delay Mix",   "Delay",   0, 100,  20, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DLY_TIME,   "Time",        "Delay",  20,  700, 300, GP5_U_MS,     GP5_P_DSP | GP5_P_PRESET)                \
    P(DLY_FB,     "Feedback",    "Delay",   0, 100,  30, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DLY_TONE,   "Delay Tone",  "Delay",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DLY_RMIX,   "R-Mix",       "Delay",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DLY_FREQ,   "Ring Freq",   "Delay",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DLY_SDEPTH, "S-Depth",     "Delay",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DLY_SRATE,  "S-Rate",      "Delay",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(DLY_TRAIL,  "Trail",       "Delay",   0,   1,   0, GP5_U_NONE,    GP5_P_DSP | GP5_P_PRESET)                \
    P(RVB_MODEL,  "Reverb",   "Reverb",  0,   9,   0, GP5_U_CUSTOM,    GP5_P_DSP | GP5_P_PRESET)                \
    C(RVB_ON,    "Reverb On",      "Reverb",  2, "Off|On", 1,             GP5_P_DSP)                               \
    P(RVB_MIX,    "Reverb Mix",  "Reverb",  0, 100,  20, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(RVB_DECAY,  "Decay",       "Reverb",  0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(RVB_DAMP,   "Damp",        "Reverb",  0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(RVB_PREDLY, "Pre-Delay",   "Reverb",  0, 200,   0, GP5_U_MS,      GP5_P_DSP | GP5_P_PRESET)                \
    P(RVB_MOD,    "Rev Mod",     "Reverb",  0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(RVB_TRAIL,  "Rev Trail",   "Reverb",  0,   1,   0, GP5_U_NONE,    GP5_P_DSP | GP5_P_PRESET)                \
    P(NR_ON,      "Noise Gate",  "Input",   0,   1,   1, GP5_U_NONE,    GP5_P_DSP)                               \
    P(NR_THRE,    "Gate Thre",   "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(NR_DECAY,   "Gate Decay",  "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_MODEL,  "Pre",   "Input",    0,    9,   3, GP5_U_CUSTOM,    GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_ON,     "Pre On",         "Input",   0,   1,   1, GP5_U_NONE,    GP5_P_DSP)                               \
    P(PRE_GAIN,   "Pre Gain",    "Input",   0, 100,  20, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_VOL,    "Pre VOL",     "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_SUSTAIN,"Sustain",     "Input",   0, 100,  20, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_ATTACK, "Comp Attack", "Input",   0, 100,  60, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_CLIP,   "Comp Clip",   "Input",   0, 100,  10, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_BASS,   "Pre Bass",    "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_TREBLE, "Pre Treble",  "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_BRIGHT, "Bright",      "Input",   0,   1,   1, GP5_U_NONE,    GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_PLUS3,  "+3 dB",       "Input",   0,   1,   1, GP5_U_NONE,    GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_SENSE,  "Sense",       "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_RANGE,  "Range",       "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_Q,      "Q",           "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_MIX,    "Pre Mix",     "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    C(PRE_MODE,   "Wah Mode",    "Input",   2, "Down|Up", 0,            GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_DEPTH,  "Wah Depth",   "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_RATE,   "Wah Rate",    "Input",  10, 1000, 50, GP5_U_CUSTOM,  GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_LOW,    "Wah Low",     "Input",   0, 100,  25, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_HIGH,   "Wah High",    "Input",   0, 100,  60, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_UP,     "Harm Up",     "Input",   0,  24,  12, GP5_U_NONE,    GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_DOWN,   "Harm Down",   "Input",   0,  24,  12, GP5_U_NONE,    GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_DET,    "Detune",      "Input",   0,  50,  25, GP5_U_NONE,    GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_HVOL,   "High VOL",    "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_LVOL,   "Low VOL",     "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(PRE_DRY,    "Pitch Dry",   "Input",   0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                \
    P(NS_MODEL,   "Tone Catch",  "N->S",    0,  79,   0, GP5_U_CUSTOM,  GP5_P_DSP | GP5_P_PRESET)                 \
    P(NS_ON,      "Tone On",     "N->S",    0,   1,   0, GP5_U_NONE,    GP5_P_DSP)                               \
    P(NS_GAIN,    "TC Gain",     "N->S",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                 \
    P(NS_VOL,     "TC VOL",      "N->S",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                 \
    P(NS_BASS,    "TC Bass",     "N->S",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                 \
    P(NS_MID,     "TC Mid",      "N->S",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)                 \
    P(NS_TREBLE,  "TC Treble",   "N->S",    0, 100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)
