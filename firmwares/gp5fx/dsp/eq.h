/* eq.h — the EQ slot: the pedal's five graphic equalisers.
 *
 * Each model is five fixed band centres and one level control, so the table is the whole description: the
 * band frequencies are the catalogue's, and every band is a peaking biquad whose gain comes from its knob
 * (0..100 reads as -25..+25 dB around 50). The coefficients are computed when a knob changes, never on the
 * sample path, and the filters run as direct-form-I biquads in the chain's float format.
 */
#ifndef GP5FX_EQ_H
#define GP5FX_EQ_H

#include "util.h"

struct eq_desc {
    const char *name;
    float hz[5];
};

static const struct eq_desc eq_table[] = {
    { "Guitar EQ 1", { 125.0f,  400.0f,  800.0f, 1600.0f, 4000.0f } },
    { "Guitar EQ 2", { 100.0f,  500.0f, 1000.0f, 3000.0f, 6000.0f } },
    { "Bass EQ 1",   {  33.0f,  150.0f,  600.0f, 2000.0f, 8000.0f } },
    { "Bass EQ 2",   {  50.0f,  120.0f,  400.0f,  800.0f, 4500.0f } },
    { "V-EQ",        {  80.0f,  240.0f,  750.0f, 2200.0f, 6600.0f } },
};

#define EQ_MODELS ((int)(sizeof eq_table / sizeof eq_table[0]))
#define EQ_BANDS  5

struct eq_band {
    float b0, b1, b2, a1, a2;        /* coefficients (a0 normalised out)          */
    float x1, x2, y1, y2;            /* direct form I state                       */
};

struct eq_state {
    struct eq_band band[EQ_BANDS];
    float vol;
    unsigned active;                 /* which bands are not at 0 dB: those are the only ones that do anything */
};

/* one peaking biquad: unity gain away from the centre, `db` at it, bandwidth from q */
static void eq_peak(struct eq_band *b, float hz, float db, float q)
{
    float w = 6.2831853f * hz / (float)GP5_SAMPLE_RATE;
    float cw = cosf(w), sw = sinf(w);
    float alpha = sw / (2.0f * q);
    float a = expf(db * 0.05756463f);                 /* 10^(db/40): the peaking form wants sqrt of the gain */
    float a0 = 1.0f + alpha / a;

    b->b0 = (1.0f + alpha * a) / a0;
    b->b1 = (-2.0f * cw) / a0;
    b->b2 = (1.0f - alpha * a) / a0;
    b->a1 = (-2.0f * cw) / a0;
    b->a2 = (1.0f - alpha / a) / a0;
}

static void eq_configure(struct eq_state *s, int model, const float *band_db, float vol)
{
    unsigned i;
    s->active = 0u;
    for (i = 0; i < EQ_BANDS; i++) {
        struct eq_band *b = &s->band[i];
        eq_peak(b, eq_table[model].hz[i], band_db[i], 0.9f);
        b->x1 = b->x2 = b->y1 = b->y2 = 0.0f;         /* a new tuning starts clean */
        /* A peaking filter whose gain is 0 dB is exactly an identity - b1 equals a1 and b2 equals a2 - so a
         * band the player left alone can be skipped, and the state is reset the moment it is not. */
        if (band_db[i] != 0.0f) s->active |= 1u << i;
    }
    s->vol = vol * 0.01f;
}

static float eq_sample(struct eq_state *s, float x)
{
    unsigned i;
    float y = x;
    for (i = 0; i < EQ_BANDS; i++) {
        struct eq_band *b = &s->band[i];
        float o;
        if (!(s->active & (1u << i))) continue;
        o = b->b0 * y + b->b1 * b->x1 + b->b2 * b->x2 - b->a1 * b->y1 - b->a2 * b->y2;
        b->x2 = b->x1; b->x1 = y;
        b->y2 = b->y1; b->y1 = o;
        y = o;
    }
    return y * s->vol;
}

#endif /* GP5FX_EQ_H */
