/* dly.h — the DLY slot: the pedal's ten echo models, one table entry each.
 *
 * The names and controls are the pedal's. They share one delay line
 * and differ in how the repeat is coloured and moved: the digital echoes are clean, the analog and
 * magnetic ones darken with each pass, the tube one saturates, the reverse one plays its segment
 * backwards, the ring one multiplies the repeat by a sine, and the sweep one moves the read head.
 *
 * The line is one second long, which is what the DSP's spare memory allows; the catalogue's longer
 * settings (Analog Eko reaches 4000 ms) are clamped here and the clamp is visible on the Time knob's range.
 */
#ifndef GP5FX_DLY_H
#define GP5FX_DLY_H

#include "util.h"

/* How far past the left tap the right channel reads: about 11 ms, enough to be heard as width and not
 * as a second echo. */
#define DLY_SPREAD ((float)GP5_SAMPLE_RATE * 0.011f)

enum dly_family {
    DLY_CLEAN = 0,           /* digital: the repeat is the input, delayed            */
    DLY_ANALOG,              /* darkens with each pass                              */
    DLY_TAPE,                /* darkens and wows slightly                           */
    DLY_TUBE,                /* soft saturation in the feedback path                */
    DLY_WARM,                /* a gentle low lift, like a warm echo                 */
    DLY_REVERSE,             /* the repeat runs backwards                           */
    DLY_RING,                /* the repeat is multiplied by a sine                  */
    DLY_SWEEP,               /* the read head is swept                              */
    DLY_PINGPONG,            /* alternate taps, the mono reading of ping-pong       */
};

struct dly_desc {
    const char *name;
    uint8_t family;
};

static const struct dly_desc dly_table[] = {
    { "Pure Eko",   DLY_CLEAN },
    { "Analog Eko", DLY_ANALOG },
    { "Slapback",   DLY_WARM },    /* one short dark repeat: the warm family, not a clean copy */
    { "Sweetie",    DLY_WARM },
    { "Mag Eko",    DLY_TAPE },
    { "Tube Eko",   DLY_TUBE },
    { "Backmask",   DLY_REVERSE },
    { "Ring Eko",   DLY_RING },
    { "Sweep Eko",  DLY_SWEEP },
    { "Ping Pong",  DLY_PINGPONG },
};

#define DLY_MODELS ((int)(sizeof dly_table / sizeof dly_table[0]))
/* The line is a power of two so the wrap is a mask; one second would not be, and a mask on 44100
 * silently corrupts every tap. 32768 samples is 743 ms at 44.1 kHz, which is the longest echo this
 * firmware can hold in the DSP's spare memory; the catalogue's longer settings are clamped to it. */
#define DLY_LINE   32768u

struct dly_state {
    float time_smp, fb, mix, tone_k;               /* the shared controls                    */
    float tone_lp;                                 /* the repeat's own low-pass              */
    float ring_inc, ring_phase, r_mix;             /* the ring model                         */
    float sweep_phase, sweep_inc, sweep_depth;     /* the sweep/tape movement                */
    float rev_at;                                  /* where the reverse model reads          */
    unsigned pp_toggle;                            /* the ping-pong tap counter              */
};

static void dly_configure(struct dly_state *s, int model, float mix, float time_ms, float fb,
                          float tone, float r_mix, float freq, float sdepth, float srate, float trail)
{
    const struct dly_desc *d = &dly_table[model];
    (void)trail;
    s->time_smp = clampi(time_ms * 0.001f * (float)GP5_SAMPLE_RATE, 32.0f, (float)DLY_LINE - 4.0f);
    s->fb = fb * 0.0095f;
    s->mix = mix * 0.01f;
    s->r_mix = r_mix * 0.01f;
    s->tone_k = pole_k(d->family == DLY_ANALOG ? 900.0f + tone * 20.0f
                     : d->family == DLY_TAPE ? 1200.0f + tone * 20.0f
                     : 1500.0f + tone * 40.0f);
    s->ring_inc = (0.5f + freq * 0.35f) * 6.2831853f / (float)GP5_SAMPLE_RATE;
    s->ring_phase = 0.0f;
    s->sweep_inc = (sdepth > 0.0f ? (0.1f + srate * 0.05f) : 0.0f) / (float)GP5_SAMPLE_RATE;
    s->sweep_phase = 0.0f;
    s->sweep_depth = sdepth * 0.01f * 3.0f * 0.001f * (float)GP5_SAMPLE_RATE;   /* up to 3 ms */
    s->rev_at = s->time_smp;
    s->tone_lp = 0.0f;
    s->pp_toggle = 0u;
}

/* read the line at a fractional distance behind the write head */
static float dly_tap(const int16_t *buf, unsigned pos, float delay)
{
    float r = (float)pos - delay;
    unsigned i, j;
    float fr;
    while (r < 0.0f) r += (float)DLY_LINE;
    i = (unsigned)r;
    fr = r - (float)i;
    j = (i + 1u) & (DLY_LINE - 1u);
    return ((float)buf[i & (DLY_LINE - 1u)] + fr * ((float)buf[j] - (float)buf[i & (DLY_LINE - 1u)]))
         * (1.0f / 32768.0f);
}

/* The same bounded cubic soft clip the amp and drive use: this replaced x*(27+x^2)/(27+9x^2), which is
 * only a tanh approximation below |x| about 3 and grows without bound past it. */
static float dly_soft(float x)
{
    if (x > 1.0f) x = 1.0f;
    else if (x < -1.0f) x = -1.0f;
    return x * (1.0f - x * x * (1.0f / 3.0f)) * 1.5f;
}

static void dly_sample(struct dly_state *s, int model, float inl, float inr, int16_t *buf, unsigned *pos,
                      float *ol, float *or)
{
    const struct dly_desc *d = &dly_table[model];
    float delay = s->time_smp, wet, wet_r, fb;
    float x = 0.5f * (inl + inr);                    /* one line, both channels feed it */
    float lfo = 0.0f;

    if (d->family == DLY_SWEEP || d->family == DLY_TAPE) {
        lfo = sine_of(s->sweep_phase);
        s->sweep_phase += s->sweep_inc;
        if (s->sweep_phase >= 1.0f) s->sweep_phase -= 1.0f;
        delay += s->sweep_depth * lfo;
    }

    if (d->family == DLY_REVERSE) {                       /* walk backwards through the segment */
        if (s->rev_at <= 32.0f) s->rev_at = s->time_smp;
        wet = dly_tap(buf, *pos, s->rev_at);
        s->rev_at -= 1.0f;
    } else if (d->family == DLY_PINGPONG) {                /* alternate the two taps */
        float scale = (s->pp_toggle++ & 0x400u) ? 1.5f : 1.0f;
        wet = dly_tap(buf, *pos, clampi(delay * scale, 32.0f, (float)DLY_LINE - 4.0f));
    } else {
        wet = dly_tap(buf, *pos, delay);
    }
    /* The right channel reads a second tap: the ping-pong's other side, or a small spread past the left
     * one. Two different tap points out of the same delay line is what makes a delay wide without
     * processing the signal twice. */
    {
        float rd = d->family == DLY_PINGPONG ? clampi(delay * 1.5f, 32.0f, (float)DLY_LINE - 4.0f)
                                             : clampi(delay + DLY_SPREAD, 32.0f, (float)DLY_LINE - 4.0f);
        wet_r = dly_tap(buf, *pos, rd);
    }

    s->tone_lp += s->tone_k * (wet - s->tone_lp);
    switch (d->family) {
    case DLY_ANALOG:
    case DLY_TAPE:
    case DLY_WARM:
        wet = s->tone_lp;
        break;
    case DLY_TUBE: {                                     /* the feedback path's own saturation */
        wet = dly_soft(wet);
        wet_r = dly_soft(wet_r);
        break;
    }
    case DLY_RING:
        wet *= (1.0f - s->r_mix) + s->r_mix * sine_of(s->ring_phase);
        s->ring_phase += s->ring_inc;
        if (s->ring_phase >= 100.0f) s->ring_phase -= 100.0f;
        break;
    default:
        break;
    }

    fb = s->fb * wet;
    buf[*pos] = (int16_t)(clampi(x + fb, -1.0f, 1.0f) * 32767.0f);
    *pos = (*pos + 1u) & (DLY_LINE - 1u);

    *ol = inl * (1.0f - s->mix) + wet * s->mix;      /* each channel keeps its own dry signal */
    *or = inr * (1.0f - s->mix) + wet_r * s->mix;
}

#endif /* GP5FX_DLY_H */
