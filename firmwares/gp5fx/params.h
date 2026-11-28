/* GP-5 FX parameters (OpenGP5 1.0: platform/dsp/gp5_params.h). The platform sends each change to the DSP,
 * keeps them across power-off, puts the preset-marked ones in the four presets, and lets the computer and the
 * Valeton app read and set them. The Valeton app's parameter writes are mapped onto these in nds32/firmware.c. */
#define GP5_PARAMS(P, C)                                                                                       \
    P(DRIVE,    "Drive",       "Overdrive",   0,  100,  35, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    P(TONE,     "Tone",        "Overdrive",   0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    P(LEVEL,    "Level",       "Overdrive",   0,  100,  60, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    C(OD_ON,    "Overdrive",   "Overdrive",   2,  "Off|On", 1, GP5_P_DSP | GP5_P_PRESET)                        \
    P(BASS,     "Bass",        "Amp",         0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    P(MID,      "Mid",         "Amp",         0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    P(TREBLE,   "Treble",      "Amp",         0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    C(CAB_ON,   "Cabinet",     "Amp",         2,  "Off|On", 1, GP5_P_DSP)                                       \
    P(CH_RATE,  "Rate",        "Chorus",     10,  800,  50, GP5_U_CUSTOM,  GP5_P_DSP | GP5_P_PRESET)            \
    P(CH_DEPTH, "Depth",       "Chorus",      0,  100,  40, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    P(CH_MIX,   "Chorus Mix",  "Chorus",      0,  100,   0, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    P(DLY_TIME, "Time",        "Delay",      20, 1000, 400, GP5_U_MS,      GP5_P_DSP | GP5_P_PRESET)            \
    P(DLY_FB,   "Feedback",    "Delay",       0,   95,  30, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    P(DLY_MIX,  "Delay Mix",   "Delay",       0,  100,   0, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    P(RV_SIZE,  "Size",        "Reverb",      0,  100,  50, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)            \
    P(RV_MIX,   "Reverb Mix",  "Reverb",      0,  100,   0, GP5_U_PERCENT, GP5_P_DSP | GP5_P_PRESET)
