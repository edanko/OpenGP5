/* amp.h — the AMP slot: the pedal's 32 amp models, one table entry each.
 *
 * The models and their names are the pedal's: Tweed Lux is the Fender
 * 5E3, Marshell 800 the JCM800, Eddie 51 the Peavey 5150, Rector Dual the Dual Rectifier, and so on. Each
 * entry gives the circuit family (which fixes the tone stack's corner frequencies and the mid's Q), the
 * gain range the Gain knob sweeps, how hard the input stage clips, and the model's own output trim.
 *
 * The chain is the usual amp-sim one: input gain -> bright cap -> input-stage clip -> tone stack (bass,
 * mid, treble) -> power-stage clip -> presence -> output.
 */
#ifndef GP5FX_AMP_H
#define GP5FX_AMP_H

#include "util.h"

enum amp_family { AMP_FENDER = 0, AMP_MARSHALL, AMP_VOX, AMP_MODERN, AMP_ORANGE, AMP_BASS, AMP_CLEAN, AMP_FAMILIES };

/* each family's tone stack: shelf corners, the mid's centre and Q */
struct amp_stack {
    float bass_hz, mid_hz, treble_hz, mid_q;
};

static const struct amp_stack amp_stacks[AMP_FAMILIES] = {
    [AMP_FENDER]   = { 100.0f, 500.0f, 3000.0f, 0.55f },
    [AMP_MARSHALL] = { 110.0f, 700.0f, 3200.0f, 0.60f },
    [AMP_VOX]      = {  90.0f, 900.0f, 2500.0f, 0.50f },
    [AMP_MODERN]   = {  80.0f, 600.0f, 3500.0f, 0.70f },
    [AMP_ORANGE]   = { 100.0f, 500.0f, 3000.0f, 0.55f },
    [AMP_BASS]     = {  70.0f, 800.0f, 2500.0f, 0.60f },
    [AMP_CLEAN]    = { 120.0f, 800.0f, 4000.0f, 0.45f },
};

/* stages: how many preamp gain stages the model has - one for a clean amp, three for a high-gain one.
 * A high-gain amp is not one clipper driven harder: it is several stages that each saturate and then
 * hand a bounded signal to the next, which is where the sustain and the compression come from. */
struct amp_desc {
    const char *name;
    uint8_t family, stages;          /* how many preamp gain stages the model has */
    float gain_lo, gain_hi, out_trim;
};

static const struct amp_desc amp_table[] = {
    /* name                family        stages gain lo  gain hi   trim */
    { "Tweed Lux",         AMP_FENDER,   2,   1.0f,    60.0f, 1.00f },   /* Fender Tweed Deluxe 5E3        */
    { "Baseman Norm",      AMP_FENDER,   2,   1.0f,    90.0f, 1.00f },   /* Fender 5F6-A, normal input      */
    { "Black Twin",        AMP_FENDER,   1,   1.0f,    12.0f, 1.00f },   /* '65 Blackface Twin Reverb       */
    { "Voxy 30HW Norm",    AMP_VOX,      2,   1.0f,    70.0f, 1.00f },   /* VOX AC30                        */
    { "Jazz Clean",        AMP_CLEAN,    1,   1.0f,     6.0f, 1.00f },   /* Roland JC120                    */
    { "Emperor Clean",     AMP_VOX,      1,   1.0f,    18.0f, 1.00f },   /* Matchless Chieftain             */
    { "Superstar Clean",   AMP_MODERN,   1,   1.0f,    16.0f, 1.00f },   /* Mesa Lone Star CH1              */
    { "Marshell 45",       AMP_MARSHALL, 2,   1.0f,   110.0f, 1.00f },   /* Marshall JTM45                  */
    { "Marshell 50 Jump",  AMP_MARSHALL, 2,   1.0f,   160.0f, 1.00f },   /* Marshall JMP50                  */
    { "Marshell 800",      AMP_MARSHALL, 3,   1.0f,   90.0f, 0.95f },   /* Marshall JCM800                 */
    { "Baseman Bright",    AMP_FENDER,   2,   1.0f,    95.0f, 0.97f },   /* 5F6-A bright input              */
    { "Voxy 30HW TB",      AMP_VOX,      2,   1.0f,   120.0f, 1.00f },   /* AC30 top boost                  */
    { "Superb Dual Drive", AMP_FENDER,   2,   1.0f,   150.0f, 0.98f },   /* Supro Dual-Tone 1624T           */
    { "Soloist 100 Crunch",AMP_MODERN,   2,   1.0f,   220.0f, 0.95f },   /* Soldano SLO100                  */
    { "Dr. 38 Drive",      AMP_VOX,      2,   1.0f,   140.0f, 1.00f },   /* Dr. Z Maz 38                    */
    { "Hot Kitty Drive",   AMP_VOX,      2,   1.0f,   180.0f, 0.98f },   /* Badcat Hot Cat                  */
    { "Tangerine R100",    AMP_ORANGE,   3,   1.0f,   110.0f, 0.95f },   /* Orange Rockerverb 100           */
    { "Dizzle VH B",       AMP_MODERN,   3,   1.0f,   200.0f, 0.92f },   /* Diezel VH4 CH3                  */
    { "Dizzle VH+ B",      AMP_MODERN,   3,   1.0f,  260.0f, 0.89f },   /* Diezel VH4 CH4                  */
    { "Engle Saga 1",      AMP_MODERN,   3,   1.0f,  230.0f, 0.92f },   /* ENGL Savage 120 CH4             */
    { "Eddie 51",          AMP_MODERN,   3,   1.0f,  300.0f, 0.90f },   /* Peavey 5150                     */
    { "Soloist 100 Lead",  AMP_MODERN,   3,   1.0f,   170.0f, 0.94f },   /* SLO100 OD channel               */
    { "Rector Dual V",     AMP_MODERN,   3,   1.0f,   190.0f, 0.93f },   /* Dual Rectifier, vintage         */
    { "Rector Dual M",     AMP_MODERN,   3,   1.0f,  250.0f, 0.91f },   /* Dual Rectifier, modern          */
    { "Powerengle Lead",   AMP_MODERN,   3,   1.0f,  280.0f, 0.88f },   /* ENGL Powerball CH4              */
    { "Fryman HB 2",       AMP_MARSHALL, 3,   1.0f,   200.0f, 0.95f },   /* Friedman BE100 HBE              */
    { "Boger XT Red V",    AMP_MODERN,   3,   1.0f,   180.0f, 0.96f },   /* Bogner XTC red channel          */
    { "Ampage Classic",    AMP_BASS,     2,   1.0f,   110.0f, 1.00f },   /* Ampeg SVT                       */
    { "Voxy Bass",         AMP_BASS,     2,   1.0f,    80.0f, 1.00f },   /* VOX AC100                       */
    { "Messe Bass 400",    AMP_BASS,     2,   1.0f,   130.0f, 1.00f },   /* Mesa Bass 400+                  */
    { "Acoustic Preamp 1", AMP_CLEAN,    1,   1.0f,     7.0f, 1.00f },   /* AER Colourizer                  */
    { "Acoustic Preamp 2", AMP_CLEAN,    1,   1.0f,     9.0f, 0.97f },   /* AER Colourizer, second voice    */
};

#define AMP_MODELS ((int)(sizeof amp_table / sizeof amp_table[0]))

/* What a saturated +-1 stage signal is worth at the pedal's output, so that a patch at VOL 70 lands
 * near -12 dBFS RMS rather than pinned to the ceiling. */
#define AMP_OUT_SCALE 0.35f

/* The tone stack as three one-pole shelves and a state-variable mid band: a handful of multiplies per
 * sample and no library calls at all, so a retune costs almost nothing and the audio clock never sees a
 * coefficient design. The family fixes the corners; the knobs are plain gains around unity. */
struct amp_state {
    float bass_lp, treble_lp, pres_lp;               /* the shelves' low-pass states          */
    float bass_k, treble_k, pres_k;                  /* their corner coefficients             */
    float bass_g, treble_g, pres_g, mid_g;           /* the knobs as gains                    */
    float mid_f, mid_damp, mid_low, mid_band;        /* the mid band's state-variable filter  */
    float bright_lp, bright_k;                       /* the bright cap's high-pass            */
    int   bright_on;
    float dc_in, dc_out;                             /* DC blocker after the last clipper     */
    float is1_hp, is1_lp;                            /* interstage high-pass (stage 1 -> 2)   */
    float is2_hp, is2_lp;                            /* interstage high-pass (stage 2 -> 3)   */
    float cold_dc;                                   /* the cold clipper's DC blocker         */
};

static void amp_configure(struct amp_state *s, int model, float bass, float mid, float treble,
                          float pres, float bright)
{
    const struct amp_desc *d = &amp_table[model];
    const struct amp_stack *st = &amp_stacks[d->family];

    s->bass_k = pole_k(st->bass_hz);
    s->treble_k = pole_k(st->treble_hz);
    s->pres_k = pole_k(5000.0f);
    s->bass_g = db_lin((bass - 50.0f) * 0.24f);
    s->treble_g = db_lin((treble - 50.0f) * 0.24f);
    s->pres_g = db_lin((pres - 50.0f) * 0.18f);
    s->mid_g = db_lin((mid - 50.0f) * 0.24f) - 1.0f;
    s->mid_f = clampi(6.2831853f * st->mid_hz / (float)GP5_SAMPLE_RATE, 0.001f, 1.0f);
    s->mid_damp = clampi(1.0f / st->mid_q, 0.2f, 2.0f);
    s->bright_on = bright > 0.5f;
    s->bright_k = pole_k(1200.0f);

    /* a retune starts from rest: new coefficients must not inherit the previous tune's state */
    s->bass_lp = s->treble_lp = s->pres_lp = 0.0f;
    s->mid_low = s->mid_band = 0.0f;
    s->bright_lp = 0.0f;
    s->dc_in = s->dc_out = 0.0f;
}

/* the input stage's clip, by the model's own character */
/* A preamp stage's own clip: the cubic soft clip, bounded to +-2/3 and scaled to reach +-1.
 *
 * This replaced a rational approximation of tanh, x*(27+x^2)/(27+9x^2), which is only a tanh
 * approximation for |x| below about 3: above that it grows again, reaching 11x full scale at an input
 * of 100. A high-gain model drove straight through that, so instead of a saturated amp the chain
 * produced a signal 20 dB over full scale that the output stage then truncated into a square wave -
 * the "no high gain, just harsh" the pedal was reported to have. */
static float clip_stage(float x)
{
    if (x > 1.0f) x = 1.0f;
    else if (x < -1.0f) x = -1.0f;
    return x * (1.0f - x * x * (1.0f / 3.0f)) * 1.5f;         /* +-2/3 -> +-1 */
}

/* The cold clipper: a stage biased so one half saturates before the other, which is where the even
 * harmonics of a high-gain amp come from. The bias is removed again so nothing downstream sees DC. */
static float clip_cold(struct amp_state *s, float x)
{
    float y = clip_stage(x - 0.10f) - clip_stage(-0.10f);
    float dc = y - s->cold_dc;                       /* one-pole DC blocker at about 20 Hz */
    s->cold_dc = y;
    return y - 0.97f * dc;
}

/* One preamp stage: gain, clip, and the coupling high-pass that keeps the next stage from being fed
 * sub-bass. Without that high-pass each stage amplifies the previous one's distortion products down
 * where the guitar has most of its energy, which is exactly the mud a real amp's small coupling caps
 * exist to remove. */
static float stage_run(float x, float g, float *hp, float *lp, int cold, struct amp_state *s)
{
    float y = cold ? clip_cold(s, x * g) : clip_stage(x * g);
    /* what sits around a real preamp stage: a coupling cap that keeps the next stage from being fed
     * sub-bass (the high-pass), and the valve's own Miller capacitance taking the fizz off (the
     * low-pass). Doing it the other way round - subtracting the low-pass, which is a second high-pass
     * at 2 kHz - strips the fundamental and every low harmonic, which is why a three-stage model came
     * out thin and dark at once. */
    *hp += 0.014f * (y - *hp);                       /* about 100 Hz */
    y -= *hp;
    *lp += 0.55f * (y - *lp);                        /* about 7 kHz */
    return *lp;
}

static float amp_sample(struct amp_state *s, int model, float x, float gain, float vol)
{
    const struct amp_desc *d = &amp_table[model];
    /* The knob is the amp's gain control, not a linear multiplier: 0..100 sweeps the model's whole
     * range on the squared taper a real pot has. */
    float k = gain * gain * 0.0001f;
    float g_total = d->gain_lo + (d->gain_hi - d->gain_lo) * k;
    float y;

    /* Split the total gain over the model's stages (their product is g_total). */
    if (d->stages >= 3) {
        float g = g_total;
        float g1 = 1.0f + (g - 1.0f) * 0.55f;        /* the first stage takes most of it */
        float g2 = 1.0f + (g / g1 - 1.0f) * 0.75f;
        float g3 = g / (g1 * g2);
        x = stage_run(x, g1, &s->is1_hp, &s->is1_lp, 0, s);
        x = stage_run(x, g2, &s->is2_hp, &s->is2_lp, 0, s);
        x = stage_run(x, g3, &s->is1_hp, &s->is1_lp, 1, s);
    } else if (d->stages == 2) {
        float g1 = 1.0f + (g_total - 1.0f) * 0.6f;
        float g2 = g_total / g1;
        x = stage_run(x, g1, &s->is1_hp, &s->is1_lp, 0, s);
        x = stage_run(x, g2, &s->is2_hp, &s->is2_lp, 0, s);
    } else {
        x = stage_run(x, g_total, &s->is1_hp, &s->is1_lp, 0, s);
    }
    y = x;

    s->bright_lp += s->bright_k * (y - s->bright_lp);
    if (s->bright_on) y += (y - s->bright_lp) * 0.6f;          /* the bright cap's treble lift */

    s->bass_lp += s->bass_k * (y - s->bass_lp);                /* bass shelf   */
    y += (s->bass_g - 1.0f) * s->bass_lp;

    {   /* mid band */
        float hp = y - s->mid_low - s->mid_damp * s->mid_band;
        s->mid_band += s->mid_f * hp;
        s->mid_low += s->mid_f * s->mid_band;
        y += s->mid_g * s->mid_band;
    }

    s->treble_lp += s->treble_k * (y - s->treble_lp);          /* treble shelf */
    y += (s->treble_g - 1.0f) * (y - s->treble_lp);

    s->pres_lp += s->pres_k * (y - s->pres_lp);                /* presence     */
    y += (s->pres_g - 1.0f) * (y - s->pres_lp);

    /* The power stage compresses rather than clips square: it is what gives a cranked amp its
     * sustain without the buzz of a hard truncation. */
    y = clip_stage(y * 0.9f) * 0.95f;
    /* The stages hand on a signal that has already been limited to +-1; a preamp output is a line
     * level, not full scale, so this is where the level a patch actually has is set. */
    return y * AMP_OUT_SCALE * d->out_trim * (vol * 0.01f);
}

#endif /* GP5FX_AMP_H */
