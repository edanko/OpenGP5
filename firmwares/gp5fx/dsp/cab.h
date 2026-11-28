/* cab.h — the CAB slot: the pedal's 20 cabinet models, one table entry each.
 *
 * The names are the pedal's: TWD 1x8 is the tweed-era small combo,
 * BritGN 4x12 the British big-box stack, Ampage 4x10 the bass cab, and so on. (The catalogue's other 20
 * slots are "User IR 1..20" — user impulse responses; those need real convolution and are not modelled
 * here yet.)
 *
 * A speaker cabinet is, for our purposes, three things: a low resonance where the cone and box meet, a
 * steep top-end rolloff where the cone stops following the coil, and a presence region the microphone
 * hears. Each model gives those three as numbers, and the cabinet runs as three cheap filters — no
 * library calls, a handful of multiplies per sample.
 */
#ifndef GP5FX_CAB_H
#define GP5FX_CAB_H

#include "util.h"

struct cab_desc {
    const char *name;
    float res_hz, res_q;        /* cone/box resonance                          */
    float rolloff_hz;           /* the 12 dB/octave top-end rolloff            */
    float pres_hz, pres_q;      /* the presence region                         */
    float pres_db, out_trim;
};

static const struct cab_desc cab_table[] = {
    /* the twelve-inch family */
    { "TWD 1x8",        120.0f, 1.6f, 4300.0f, 2600.0f, 1.2f,  2.5f, 1.00f },
    { "Viblux 1x12",    100.0f, 1.5f, 4900.0f, 2500.0f, 1.1f,  2.0f, 1.00f },
    { "Voks 1x12",       95.0f, 1.4f, 4700.0f, 2900.0f, 1.2f,  2.5f, 1.00f },
    { "Dark Star 1x12",  90.0f, 1.3f, 4000.0f, 2200.0f, 1.0f,  1.5f, 1.00f },
    { "TWD 2x12",       100.0f, 1.5f, 4700.0f, 2500.0f, 1.1f,  2.0f, 1.00f },
    { "Double 2x12",     95.0f, 1.4f, 4600.0f, 2700.0f, 1.2f,  2.0f, 1.00f },
    { "Star 2x12",       92.0f, 1.4f, 5000.0f, 2800.0f, 1.2f,  2.0f, 1.00f },
    { "Jazz 2x12",       98.0f, 1.3f, 5600.0f, 3000.0f, 1.1f,  1.5f, 1.00f },
    { "Voxy 2x12",       95.0f, 1.5f, 4500.0f, 3000.0f, 1.3f,  3.0f, 1.00f },
    /* the four-by-twelve family */
    { "BritGN 2x12",     93.0f, 1.4f, 4700.0f, 2700.0f, 1.2f,  2.5f, 1.00f },
    { "BritGN 4x12",     88.0f, 1.5f, 4300.0f, 2400.0f, 1.2f,  3.0f, 1.00f },
    { "Boger 4x12",      85.0f, 1.5f, 4200.0f, 2500.0f, 1.2f,  3.0f, 1.00f },
    { "Dizzy 4x12",      86.0f, 1.5f, 4400.0f, 2600.0f, 1.2f,  3.0f, 1.00f },
    { "Halen 4x12",      87.0f, 1.5f, 4100.0f, 2300.0f, 1.1f,  2.5f, 1.00f },
    { "Sol 4x12",        86.0f, 1.5f, 4300.0f, 2500.0f, 1.2f,  3.0f, 1.00f },
    { "Dual 4x12",       84.0f, 1.4f, 4200.0f, 2400.0f, 1.2f,  3.0f, 1.00f },
    { "Engle 4x12",      85.0f, 1.5f, 4400.0f, 2600.0f, 1.2f,  3.5f, 1.00f },
    { "Tang 4x12",       88.0f, 1.5f, 4200.0f, 2300.0f, 1.1f,  3.0f, 1.00f },
    /* the ten-inch family */
    { "B-man 2x10",     108.0f, 1.6f, 5100.0f, 3000.0f, 1.2f,  2.0f, 1.00f },
    { "Ampage 4x10",    100.0f, 1.6f, 4800.0f, 2800.0f, 1.2f,  2.0f, 1.00f },
};

#define CAB_MODELS ((int)(sizeof cab_table / sizeof cab_table[0]))

/* the four-pole rolloff takes about 5 dB out of a guitar signal; a cabinet is not meant to be a level drop */
#define CAB_MAKEUP 1.75f

struct cab_state {
    float res_f, res_damp, res_g, res_low, res_band;      /* cone/box resonance   */
    float roll_k, lp1, lp2, lp3, lp4;                     /* 24 dB/octave rolloff */
    float pres_f, pres_damp, pres_g, pres_low, pres_band; /* microphone presence  */
    float vol;
};

static void cab_configure(struct cab_state *s, int model, float vol)
{
    const struct cab_desc *d = &cab_table[model];

    s->res_f = clampi(6.2831853f * d->res_hz / (float)GP5_SAMPLE_RATE, 0.0005f, 1.0f);
    s->res_damp = clampi(1.0f / d->res_q, 0.2f, 2.0f);
    s->res_g = db_lin(6.0f);                      /* the resonance rings up to about twice */
    s->roll_k = pole_k(d->rolloff_hz);
    s->pres_f = clampi(6.2831853f * d->pres_hz / (float)GP5_SAMPLE_RATE, 0.0005f, 1.0f);
    s->pres_damp = clampi(1.0f / d->pres_q, 0.2f, 2.0f);
    s->pres_g = d->pres_db * 0.11512925f;                 /* dB as a linear band gain */
    s->vol = vol * 0.01f * d->out_trim;
    s->res_low = s->res_band = 0.0f;
    s->pres_low = s->pres_band = 0.0f;
    s->lp1 = s->lp2 = 0.0f;
}

static float cab_sample(struct cab_state *s, float x)
{
    float hp;

    hp = x - s->res_low - s->res_damp * s->res_band;      /* cone/box resonance */
    s->res_band += s->res_f * hp;
    s->res_low += s->res_f * s->res_band;
    x += s->res_g * s->res_band;

    /* Four poles, not two: a speaker's cone stops following the coil faster than one RC does, and a gentle
     * slope leaves the top octave audible as fizz under distortion. The makeup puts back the level the
     * steeper rolloff takes out, so a cabinet is not a 5 dB drop in the chain. */
    s->lp1 += s->roll_k * (x - s->lp1);
    s->lp2 += s->roll_k * (s->lp1 - s->lp2);
    s->lp3 += s->roll_k * (s->lp2 - s->lp3);
    s->lp4 += s->roll_k * (s->lp3 - s->lp4);
    x = s->lp4 * CAB_MAKEUP;

    hp = x - s->pres_low - s->pres_damp * s->pres_band;   /* what the microphone hears */
    s->pres_band += s->pres_f * hp;
    s->pres_low += s->pres_f * s->pres_band;
    x += s->pres_g * s->pres_band;

    return x * s->vol;
}

#endif /* GP5FX_CAB_H */
