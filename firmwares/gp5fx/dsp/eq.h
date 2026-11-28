/* eq.h — the biquad and the cookbook designs the chain's tone controls share. */
#ifndef GP5FX_EQ_H
#define GP5FX_EQ_H

#include "util.h"

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } biquad;   /* transposed direct form II, a0 = 1 */

static float bq(biquad *f, float x)
{
    float y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}

static void eq_low_shelf(biquad *f, float db, float f0)
{
    float A = expf(db * 0.057564627f), sq = powf(A, 0.5f);
    float w = 2.0f * GP5_PI * f0 / (float)GP5_SAMPLE_RATE, c = cosf(w), alpha = sinf(w) * 0.70710678f;
    float a0 = (A + 1.0f) + (A - 1.0f) * c + 2.0f * sq * alpha;
    f->b0 = A * ((A + 1.0f) - (A - 1.0f) * c + 2.0f * sq * alpha) / a0;
    f->b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * c) / a0;
    f->b2 = A * ((A + 1.0f) - (A - 1.0f) * c - 2.0f * sq * alpha) / a0;
    f->a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * c) / a0;
    f->a2 = ((A + 1.0f) + (A - 1.0f) * c - 2.0f * sq * alpha) / a0;
}

static void eq_high_shelf(biquad *f, float db, float f0)
{
    float A = expf(db * 0.057564627f), sq = powf(A, 0.5f);
    float w = 2.0f * GP5_PI * f0 / (float)GP5_SAMPLE_RATE, c = cosf(w), alpha = sinf(w) * 0.70710678f;
    float a0 = (A + 1.0f) - (A - 1.0f) * c + 2.0f * sq * alpha;
    f->b0 = A * ((A + 1.0f) + (A - 1.0f) * c + 2.0f * sq * alpha) / a0;
    f->b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * c) / a0;
    f->b2 = A * ((A + 1.0f) + (A - 1.0f) * c - 2.0f * sq * alpha) / a0;
    f->a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * c) / a0;
    f->a2 = ((A + 1.0f) - (A - 1.0f) * c - 2.0f * sq * alpha) / a0;
}

static void eq_peak(biquad *f, float db, float f0, float q)
{
    float A = expf(db * 0.057564627f);
    float w = 2.0f * GP5_PI * f0 / (float)GP5_SAMPLE_RATE, c = cosf(w), alpha = sinf(w) / (2.0f * q);
    float a0 = 1.0f + alpha / A;
    f->b0 = (1.0f + alpha * A) / a0;
    f->b1 = -2.0f * c / a0;
    f->b2 = (1.0f - alpha * A) / a0;
    f->a1 = -2.0f * c / a0;
    f->a2 = (1.0f - alpha / A) / a0;
}

#endif /* GP5FX_EQ_H */
