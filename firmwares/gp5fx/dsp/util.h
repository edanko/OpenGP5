/* util.h — the small helpers the chain's blocks share. */
#ifndef GP5FX_UTIL_H
#define GP5FX_UTIL_H

#include "gp5_math.h"

#ifndef GP5_SAMPLE_RATE
#define GP5_SAMPLE_RATE 44100u
#endif

static float clampi(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* per-sample glide towards a target (mixes, gains and the delay time) */
static float slew(float now, float target, float step)
{
    if (now < target) return now + step < target ? now + step : target;
    if (now > target) return now - step > target ? now - step : target;
    return now;
}

/* One-pole coefficient for a corner frequency: y += k * (x - y). The exact value is 1 - e^(-2*pi*hz/fs);
 * its series 1 - (1 - x + x^2/2 - x^3/6) = x - x^2/2 + x^3/6 is accurate to a fraction of a percent well
 * past 10 kHz and needs no library call, which matters because a retune may land on the sample clock. */
static float pole_k(float hz)
{
    float x = 6.2831853f * hz / (float)GP5_SAMPLE_RATE;
    if (x > 3.0f) return 1.0f;
    return clampi(x - x * x * 0.5f + x * x * x * 0.16666667f, 0.0001f, 1.0f);
}

/* 10^(db/20) from its series: tone and level controls only need a few percent, and this has no library call */
static float db_lin(float db)
{
    float x = db * 0.11512925f;
    return 1.0f + x * (1.0f + x * (0.5f + x * (0.16666667f + x * 0.04166667f)));
}

#endif /* GP5FX_UTIL_H */
