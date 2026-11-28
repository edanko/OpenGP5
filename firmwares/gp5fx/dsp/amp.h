/* amp.h — the AMP slot: the pedal's 32 amp models, one table entry each.
 *
 * The models and their names are the pedal's (docs/valeton-effect-catalogue.md): Tweed Lux is the Fender
 * 5E3, Marshell 800 the JCM800, Eddie 51 the Peavey 5150, Rector Dual the Dual Rectifier, and so on. Each
 * entry gives the circuit family (which fixes the tone stack's corner frequencies and the mid's Q), the
 * gain range the Gain knob sweeps, how hard the input stage clips, and the model's own output trim.
 *
 * The chain is the usual amp-sim one: input gain -> bright cap -> input-stage clip -> tone stack (bass,
 * mid, treble) -> power-stage clip -> presence -> output.
 */
#ifndef GP5FX_AMP_H
#define GP5FX_AMP_H

#include "eq.h"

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

/* clip: 0 clean (compresses gently), 1 medium (the classic soft clip), 2 high gain (harder) */
struct amp_desc {
    const char *name;
    uint8_t family, clip;
    float gain_lo, gain_hi, out_trim;
};

static const struct amp_desc amp_table[] = {
    /* name                family        clip gain lo  gain hi  trim */
    { "Tweed Lux",         AMP_FENDER,   1,   1.0f,  25.0f, 1.00f },   /* Fender Tweed Deluxe 5E3        */
    { "Baseman Norm",      AMP_FENDER,   1,   1.0f,  30.0f, 1.00f },   /* Fender 5F6-A, normal input      */
    { "Black Twin",        AMP_FENDER,   0,   1.0f,  20.0f, 1.00f },   /* '65 Blackface Twin Reverb       */
    { "Voxy 30HW Norm",    AMP_VOX,      1,   1.0f,  25.0f, 1.00f },   /* VOX AC30                        */
    { "Jazz Clean",        AMP_CLEAN,    0,   1.0f,   8.0f, 1.00f },   /* Roland JC120                    */
    { "Emperor Clean",     AMP_VOX,      0,   1.0f,  25.0f, 1.00f },   /* Matchless Chieftain             */
    { "Superstar Clean",   AMP_MODERN,   0,   1.0f,  25.0f, 1.00f },   /* Mesa Lone Star CH1              */
    { "Marshell 45",       AMP_MARSHALL, 1,   1.0f,  35.0f, 1.00f },   /* Marshall JTM45                  */
    { "Marshell 50 Jump",  AMP_MARSHALL, 1,   1.0f,  45.0f, 1.00f },   /* Marshall JMP50                  */
    { "Marshell 800",      AMP_MARSHALL, 2,   1.0f,  55.0f, 0.95f },   /* Marshall JCM800                 */
    { "Baseman Bright",    AMP_FENDER,   1,   1.0f,  30.0f, 1.00f },   /* 5F6-A bright input              */
    { "Voxy 30HW TB",      AMP_VOX,      1,   1.0f,  35.0f, 1.00f },   /* AC30 top boost                  */
    { "Superb Dual Drive", AMP_FENDER,   1,   1.0f,  40.0f, 0.98f },   /* Supro Dual-Tone 1624T           */
    { "Soloist 100 Crunch",AMP_MODERN,   1,   1.0f,  50.0f, 0.95f },   /* Soldano SLO100                  */
    { "Dr. 38 Drive",      AMP_VOX,      1,   1.0f,  40.0f, 1.00f },   /* Dr. Z Maz 38                    */
    { "Hot Kitty Drive",   AMP_VOX,      1,   1.0f,  45.0f, 0.98f },   /* Badcat Hot Cat                  */
    { "Tangerine R100",    AMP_ORANGE,   2,   1.0f,  55.0f, 0.95f },   /* Orange Rockerverb 100           */
    { "Dizzle VH B",       AMP_MODERN,   2,   1.0f,  70.0f, 0.92f },   /* Diezel VH4 CH3                  */
    { "Dizzle VH+ B",      AMP_MODERN,   2,   1.0f,  75.0f, 0.92f },   /* Diezel VH4 CH4                  */
    { "Engle Saga 1",      AMP_MODERN,   2,   1.0f,  70.0f, 0.93f },   /* ENGL Savage 120 CH4             */
    { "Eddie 51",          AMP_MODERN,   2,   1.0f,  70.0f, 0.93f },   /* Peavey 5150                     */
    { "Soloist 100 Lead",  AMP_MODERN,   2,   1.0f,  65.0f, 0.94f },   /* SLO100 OD channel               */
    { "Rector Dual V",     AMP_MODERN,   2,   1.0f,  72.0f, 0.92f },   /* Dual Rectifier, vintage         */
    { "Rector Dual M",     AMP_MODERN,   2,   1.0f,  78.0f, 0.92f },   /* Dual Rectifier, modern          */
    { "Powerengle Lead",   AMP_MODERN,   2,   1.0f,  75.0f, 0.92f },   /* ENGL Powerball CH4              */
    { "Fryman HB 2",       AMP_MARSHALL, 2,   1.0f,  70.0f, 0.93f },   /* Friedman BE100 HBE              */
    { "Boger XT Red V",    AMP_MODERN,   2,   1.0f,  65.0f, 0.94f },   /* Bogner XTC red channel          */
    { "Ampage Classic",    AMP_BASS,     1,   1.0f,  35.0f, 1.00f },   /* Ampeg SVT                       */
    { "Voxy Bass",         AMP_BASS,     0,   1.0f,  30.0f, 1.00f },   /* VOX AC100                       */
    { "Messe Bass 400",    AMP_BASS,     1,   1.0f,  40.0f, 1.00f },   /* Mesa Bass 400+                  */
    { "Acoustic Preamp 1", AMP_CLEAN,    0,   1.0f,  10.0f, 1.00f },   /* AER Colourizer                  */
    { "Acoustic Preamp 2", AMP_CLEAN,    0,   1.0f,  10.0f, 1.00f },   /* AER Colourizer, second voice    */
};

#define AMP_MODELS ((int)(sizeof amp_table / sizeof amp_table[0]))

struct amp_state {
    biquad bass, mid, treble, pres;
    float bright_lp, bright_k;
    float dc_in, dc_out;
    int   bright_on;
};

static void amp_configure(struct amp_state *s, int model, float bass, float mid, float treble,
                          float pres, float bright)
{
    const struct amp_desc *d = &amp_table[model];
    const struct amp_stack *st = &amp_stacks[d->family];

    eq_low_shelf(&s->bass, (bass - 50.0f) * 0.24f, st->bass_hz);
    eq_peak(&s->mid, (mid - 50.0f) * 0.24f, st->mid_hz, st->mid_q);
    eq_high_shelf(&s->treble, (treble - 50.0f) * 0.24f, st->treble_hz);
    eq_high_shelf(&s->pres, (pres - 50.0f) * 0.18f, 5000.0f);
    s->bright_on = bright > 0.5f;
    s->bright_k = one_pole_k(1200.0f);
    /* A coefficient change under a running signal must not inherit the old settings' state: a biquad
     * whose coefficients no longer match its z1/z2 rings, and that ringing is what turned the amp's
     * live output into broadband noise. Clearing here makes every retune start from rest. */
    s->bass.z1 = s->bass.z2 = 0.0f;
    s->mid.z1 = s->mid.z2 = 0.0f;
    s->treble.z1 = s->treble.z2 = 0.0f;
    s->pres.z1 = s->pres.z2 = 0.0f;
    s->bright_lp = 0.0f;
    s->dc_in = s->dc_out = 0.0f;
}

/* the input stage's clip, by the model's own character */
static float amp_clip(float x, int clip)
{
    if (clip == 0) {                                          /* clean: gentle compression only */
        return x / (1.0f + 0.25f * fabsf(x));
    }
    if (clip == 2) {                                          /* high gain: hard shoulders */
        return clampi(x, -1.0f, 1.0f) * (1.0f - 0.15f * (1.0f - fabsf(clampi(x, -1.0f, 1.0f))));
    }
    {
        float x2 = x * x;                                     /* medium: the classic soft clip */
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
}

static float amp_sample(struct amp_state *s, int model, float x, float gain, float vol)
{
    const struct amp_desc *d = &amp_table[model];
    float g = d->gain_lo + (d->gain_hi - d->gain_lo) * (gain * gain * 0.0001f);
    float y;

    x *= g;
    s->bright_lp += s->bright_k * (x - s->bright_lp);
    if (s->bright_on) x += (x - s->bright_lp) * 0.6f;         /* the bright cap's treble lift */

    y = amp_clip(x * 0.5f, d->clip);
    s->dc_out = y - s->dc_in + 0.995f * s->dc_out;
    s->dc_in = y;

    y = bq(&s->bass, y);
    y = bq(&s->mid, y);
    y = bq(&s->treble, y);
    y = bq(&s->pres, y);

    y = amp_clip(y * 1.2f, d->clip == 0 ? 0 : 1) * 0.85f;     /* the power stage's own squashing */
    return y * d->out_trim * (vol * 0.01f);
}

#endif /* GP5FX_AMP_H */
