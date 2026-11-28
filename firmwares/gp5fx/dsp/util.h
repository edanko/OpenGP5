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

/* one-pole coefficient for a corner frequency: y += k * (x - y) */
static float one_pole_k(float hz)
{
    float k = 1.0f - expf(-2.0f * GP5_PI * hz / (float)GP5_SAMPLE_RATE);
    return clampi(k, 0.0001f, 1.0f);
}

#endif /* GP5FX_UTIL_H */
