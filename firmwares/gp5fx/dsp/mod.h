/* mod.h — the MOD slot: the pedal's 11 modulation models, one table entry each.
 *
 * The names and controls are the pedal's (docs/valeton-effect-catalogue.md). They fall into the usual
 * families, and each entry says which one it is plus its own numbers: a chorus sweeps a short delay, a
 * flanger sweeps a much shorter one inside a feedback loop, a phaser sweeps all-pass stages instead of a
 * delay, and the tremolos modulate level — with the bias tremolo's asymmetric shape and the rotary's
 * phase-plus-level pair. No library calls on the sample path beyond the LFO's own sine.
 */
#ifndef GP5FX_MOD_H
#define GP5FX_MOD_H

#include "util.h"

enum mod_type {
    MOD_CHORUS = 0,          /* a swept delay, mixed with the dry signal          */
    MOD_FLANGER,             /* a very short swept delay inside a feedback loop   */
    MOD_PHASER,              /* swept all-pass stages                             */
    MOD_VIBE,                /* phaser with the sweep's shape pushed             */
    MOD_TREM,                /* level modulation                                  */
    MOD_BIAS_TREM,           /* level modulation with an asymmetric bias          */
    MOD_ROTARY,              /* level and phase together, like a rotating speaker */
};

struct mod_desc {
    const char *name;
    uint8_t type;
    float base_ms, sweep_ms;     /* the delay the sweep moves around, and how far   */
    float fb_max;                /* feedback at F.Back 100                          */
    float dry, wet;              /* the family's own mix at Depth 50                */
    uint8_t has_vol;             /* the model has its own VOL knob                  */
    float out_trim;
};

static const struct mod_desc mod_table[] = {
    /* name              type            base  sweep  fb     dry   wet   vol  trim */
    { "Aozora Chorus",   MOD_CHORUS,     12.0f, 8.0f, 0.00f, 0.60f, 0.60f, 0u, 1.00f },
    { "Choruium B",      MOD_CHORUS,     18.0f, 6.0f, 0.00f, 0.70f, 0.55f, 1u, 1.00f },
    { "Jetter",          MOD_FLANGER,     2.6f, 2.2f, 0.80f, 0.65f, 0.55f, 0u, 1.00f },
    { "Jetter N",        MOD_FLANGER,     1.8f, 1.6f, 0.75f, 0.65f, 0.55f, 0u, 1.00f },
    { "Phaser 90",       MOD_PHASER,      0.0f, 0.0f, 0.00f, 0.60f, 0.60f, 0u, 1.00f },
    { "Minivibe",        MOD_VIBE,        0.0f, 0.0f, 0.00f, 0.55f, 0.65f, 0u, 1.00f },
    { "Pulser",          MOD_TREM,        0.0f, 0.0f, 0.00f, 1.00f, 0.00f, 0u, 1.00f },
    { "Shiver",          MOD_VIBE,       10.0f, 5.0f, 0.00f, 0.60f, 0.60f, 1u, 1.00f },
    { "Helicopter",      MOD_ROTARY,      3.0f, 2.0f, 0.30f, 0.60f, 0.60f, 0u, 1.00f },
    { "Sine Trem",       MOD_TREM,        0.0f, 0.0f, 0.00f, 1.00f, 0.00f, 1u, 1.00f },
    { "Bias Trem",       MOD_BIAS_TREM,   0.0f, 0.0f, 0.00f, 1.00f, 0.00f, 1u, 1.00f },
};

#define MOD_MODELS ((int)(sizeof mod_table / sizeof mod_table[0]))

#define MOD_BUF 2048                                  /* 46 ms: enough for the chorus's longest sweep */

struct mod_state {
    float buf[MOD_BUF];
    unsigned pos;
    float phase;                                       /* LFO, 0..1                          */
    float rate_hz, depth, tone_k, fb, bias;            /* from the knobs                      */
    float base_smp, sweep_smp;                         /* the delay the sweep moves around    */
    float tone_lp;                                     /* the tone control's one-pole          */
    float ap[6];                                       /* the phaser's all-pass states         */
    float ap_k;                                        /* its coefficient, from the LFO        */
    float vol;
};

static void mod_configure(struct mod_state *s, int model, float depth, float rate, float tone,
                          float pdelay, float fback, float vol, float bias)
{
    const struct mod_desc *d = &mod_table[model];
    s->rate_hz = rate * 0.01f;                         /* the knob is Hz x 100 */
    s->depth = depth * 0.01f;
    s->tone_k = pole_k(800.0f + tone * 40.0f);         /* 0.8 .. 4.8 kHz */
    s->fb = d->fb_max * (fback * 0.01f) * 0.95f;
    s->bias = bias * 0.01f;
    s->base_smp = d->base_ms * 0.001f * (float)GP5_SAMPLE_RATE;
    s->sweep_smp = (d->base_ms * 0.5f + d->sweep_ms * (pdelay * 0.01f)) * 0.001f * (float)GP5_SAMPLE_RATE;
    s->vol = (d->has_vol ? vol * 0.01f : 1.0f) * d->out_trim;
    s->tone_lp = 0.0f;
    s->ap[0] = s->ap[1] = s->ap[2] = s->ap[3] = s->ap[4] = s->ap[5] = 0.0f;
}

static float mod_lfo(struct mod_state *s)
{
    float v = sinf(2.0f * GP5_PI * s->phase);
    s->phase += s->rate_hz / (float)GP5_SAMPLE_RATE;
    if (s->phase >= 1.0f) s->phase -= 1.0f;
    return v;
}

/* read the delay line at a fractional distance */
static float mod_tap(const struct mod_state *s, float delay_smp)
{
    float r = (float)s->pos - delay_smp;
    unsigned i, f;
    float fr;
    while (r < 0.0f) r += (float)MOD_BUF;
    i = (unsigned)r;
    fr = r - (float)i;
    f = (i + 1u) & (MOD_BUF - 1u);
    return (1.0f - fr) * s->buf[i & (MOD_BUF - 1u)] + fr * s->buf[f];
}

static float mod_sample(struct mod_state *s, int model, float x)
{
    const struct mod_desc *d = &mod_table[model];
    float lfo = mod_lfo(s);
    float y = x, out;

    switch (d->type) {
    case MOD_CHORUS:
    case MOD_FLANGER:
    case MOD_ROTARY: {
        float tap = mod_tap(s, s->base_smp + s->sweep_smp * (0.5f + 0.5f * lfo));
        float wet = tap + (d->type == MOD_FLANGER ? s->fb * s->tone_lp : 0.0f);
        s->tone_lp += s->tone_k * (wet - s->tone_lp);
        s->buf[s->pos] = clampi(wet, -8.0f, 8.0f);
        out = d->dry * x + d->wet * s->tone_lp;
        if (d->type == MOD_ROTARY) out *= 1.0f - 0.3f * s->depth * (0.5f + 0.5f * lfo);
        break;
    }
    case MOD_PHASER:
    case MOD_VIBE: {
        unsigned stages = d->type == MOD_VIBE ? 6u : 4u;
        unsigned i;
        s->ap_k = 0.15f + 0.75f * s->depth * (0.5f + 0.5f * lfo);
        float stage = x;
        for (i = 0; i < stages; i++) {
            float y = -s->ap_k * stage + s->ap[i];  /* y = -k*x + (x[n-1] + k*y[n-1]) */
            s->ap[i] = stage + s->ap_k * y;
            stage = y;
        }
        out = d->dry * x + d->wet * stage;
        break;
    }
    case MOD_TREM:
    case MOD_BIAS_TREM: {
        float g = 0.5f + 0.5f * lfo;
        if (d->type == MOD_BIAS_TREM) g = g * g;        /* the bias tremolo's asymmetric shape */
        out = x * (1.0f - s->depth * (1.0f - g));
        break;
    }
    default:
        out = y;
        break;
    }

    s->pos = (s->pos + 1u) & (MOD_BUF - 1u);
    return out * s->vol;
}

#endif /* GP5FX_MOD_H */
