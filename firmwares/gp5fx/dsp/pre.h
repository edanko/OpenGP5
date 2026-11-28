/* pre.h — the input stage: the pedal's NR gate and its PRE models.
 *
 * The names and controls are the pedal's (docs/valeton-effect-catalogue.md). The PRE family is four
 * kinds of thing wearing one name, and each entry says which it is: a boost (a gain with the model's own
 * tone shaping), a compressor (a detector driving a gain with a soft clipper after it), an enhancer (a
 * gain with a fixed high lift), or a wah (a band-pass state-variable filter whose centre comes either from
 * the player's own envelope or from an LFO).
 *
 * The pitch models of the same family (Clean Octa, Harmony, Detune) are not in this table yet - a pitch
 * shifter is its own piece of work - and the app's model pick refuses them instead of pretending.
 */
#ifndef GP5FX_PRE_H
#define GP5FX_PRE_H

#include "util.h"

enum pre_type {
    PRE_BOOST = 0,
    PRE_COMP,
    PRE_ENHANCER,
    PRE_WAH_ENV,             /* the filter follows the playing (Toucher)          */
    PRE_WAH_LFO,             /* the filter sweeps on its own (Crier)              */
};

struct pre_desc {
    const char *name;
    uint8_t type;
    float gain_db;           /* the model's own starting gain                     */
    float bass_db, treble_db;/* its tone shaping at the knobs' default            */
    float clip;              /* how hard the compressor model clips its output     */
};

static const struct pre_desc pre_table[] = {
    /* name            type          gain  bass  treble  clip */
    { "Comprosso",    PRE_COMP,     6.0f, 0.0f,  0.0f,   0.0f },
    { "Comparoma 4",  PRE_COMP,     9.0f, 0.0f,  0.0f,   0.5f },
    { "Enhancer",     PRE_ENHANCER, 3.0f, 0.0f,  3.0f,   0.0f },
    { "Micro Boost",  PRE_BOOST,    9.0f, 0.0f,  0.0f,   0.0f },
    { "Beefy Boost",  PRE_BOOST,    6.0f, 3.0f,  2.0f,   0.0f },
    { "Toucher",      PRE_WAH_ENV,  0.0f, 0.0f,  0.0f,   0.0f },
    { "Crier",        PRE_WAH_LFO,  0.0f, 0.0f,  0.0f,   0.0f },
};

#define PRE_MODELS ((int)(sizeof pre_table / sizeof pre_table[0]))

struct pre_state {
    float gain, vol;                  /* the model's gain and the VOL knob          */
    float bass_db, treble_db;         /* the shelves' gains at the current knobs    */
    float bass_k, treble_k, bass_lp, treble_lp;   /* the two shelves                */
    float bright_k, bright_lp;
    /* the compressor's detector and gain */
    float env, comp_gain, attack_k, release_k, threshold, ratio, clip;
    /* the wah's filter */
    float bp_low, bp_band, lfo_phase, lfo_inc, wah_q;
    float wah_min, wah_max, wah_centre, wah_mid, wah_span;
    unsigned wah_up;
};

static void pre_configure(struct pre_state *s, int model, float gain, float vol, float sustain,
                          float attack, float clip, float bass, float treble, float bright,
                          float plus3, float sense, float range, float q, float mix, unsigned mode,
                          float depth, float rate, float low, float high)
{
    const struct pre_desc *d = &pre_table[model];
    float g = d->gain_db + gain * 0.18f;                        /* the Gain knob adds up to 18 dB        */

    if (plus3 > 0.5f) g += 3.0f;
    s->gain = db_lin(g);
    s->vol = vol * 0.01f;
    s->bass_k = pole_k(250.0f);
    s->treble_k = pole_k(3000.0f);
    s->bass_lp = s->treble_lp = 0.0f;
    s->bass_db = d->bass_db + (bass - 50.0f) * 0.16f;        /* +/-8 dB around the model's own curve */
    s->treble_db = d->treble_db + (treble - 50.0f) * 0.16f;
    if (bright > 0.5f) s->treble_db += 4.0f;
    s->bright_k = pole_k(4000.0f);
    s->bright_lp = 0.0f;
    s->comp_gain = 1.0f;
    s->env = 0.0f;
    s->threshold = 0.90f * (1.0f - sustain * 0.008f);           /* 0.90 .. 0.10 */
    s->ratio = 2.0f + sustain * 0.06f;                          /* 2 .. 8 */
    s->attack_k = pole_k(2.0f + attack * 0.9f);                 /* 2 .. 92 Hz envelope follower */
    s->release_k = pole_k(1.5f);
    s->clip = clampi(d->clip + clip * 0.01f, 0.0f, 1.0f);

    /* the wah's filter range: Low/High place the sweep inside 300 Hz .. 3 kHz, Depth its width */
    s->wah_min = 300.0f;
    s->wah_max = 300.0f + high * 27.0f;                      /* 300 Hz .. 3 kHz at the High knob */
    if (s->wah_max < 800.0f) s->wah_max = 800.0f;
    s->wah_mid = 0.5f * (s->wah_min + s->wah_max);
    s->wah_span = (s->wah_max - s->wah_min) * (0.25f + depth * 0.0075f);
    s->wah_centre = s->wah_min + (s->wah_max - s->wah_min) * clampi(low * 0.01f, 0.0f, 1.0f);
    s->wah_q = 0.6f + q * 0.05f;
    s->bp_low = s->bp_band = 0.0f;
    s->lfo_phase = 0.0f;
    s->lfo_inc = (0.1f + rate * 0.01f * 9.9f) / (float)GP5_SAMPLE_RATE;   /* 0.1 .. 10 Hz */
    s->wah_up = mode ? 0u : 1u;
    (void)mix; (void)sense; (void)range;
}

static float pre_sample(struct pre_state *s, int model, float x)
{
    const struct pre_desc *d = &pre_table[model];
    float y = x * s->gain;

    switch (d->type) {
    case PRE_COMP: {
        float a = fabsf(y);
        s->env += (a > s->env ? s->attack_k : s->release_k) * (a - s->env);
        if (s->env > s->threshold) {                             /* linear-domain compression */
            float wanted = (s->threshold + (s->env - s->threshold) / s->ratio) / s->env;
            s->comp_gain += 0.002f * (wanted - s->comp_gain);
        } else {
            s->comp_gain += 0.002f * (1.0f - s->comp_gain);
        }
        y *= s->comp_gain;
        if (s->clip > 0.001f) {                                  /* the model's soft clipper */
            float k = 1.0f + 3.0f * s->clip;
            float v = y * k, v2 = v * v;
            y = v * (27.0f + v2) / (27.0f + 9.0f * v2);
        }
        break;
    }
    case PRE_BOOST:
    case PRE_ENHANCER: {
        s->bass_lp += s->bass_k * (y - s->bass_lp);
        s->treble_lp += s->treble_k * (y - s->treble_lp);
        y = s->bass_lp * db_lin(s->bass_db) + (s->treble_lp - s->bass_lp) * db_lin(s->treble_db);
        break;
    }
    case PRE_WAH_ENV:
    case PRE_WAH_LFO: {
        float centre;
        if (d->type == PRE_WAH_LFO) {
            float lfo = sinf(2.0f * GP5_PI * s->lfo_phase);
            s->lfo_phase += s->lfo_inc;
            if (s->lfo_phase >= 1.0f) s->lfo_phase -= 1.0f;
            centre = s->wah_mid + s->wah_span * lfo;
        } else {
            float a = fabsf(x);
            s->env += s->attack_k * (a - s->env);
            centre = s->wah_mid + s->wah_span * (clampi(s->env * 6.0f, 0.0f, 1.0f) - 0.5f);
            if (!s->wah_up) centre = 2.0f * s->wah_mid - centre;
        }
        if (centre < 120.0f) centre = 120.0f;
        if (centre > 6000.0f) centre = 6000.0f;
        {
            float k = pole_k(centre);                            /* state-variable band-pass */
            float hp = x - s->bp_low - s->bp_band / s->wah_q;
            s->bp_band += k * hp;
            s->bp_low += k * s->bp_band;
            y = s->bp_band * 0.35f;                              /* the filter's own resonance, tamed */
        }
        break;
    }
    default:
        break;
    }

    return y * s->vol;
}

/* ------------------------------------------------------------------------------------ the noise gate */

struct gate_state {
    float env, threshold, attack_k, release_k, gain;
    unsigned open;
};

static void gate_configure(struct gate_state *g, float thre, float decay)
{
    g->threshold = 0.0005f + thre * 0.01f * 0.05f;      /* -66 .. -26 dBFS */
    g->attack_k = pole_k(200.0f);
    g->release_k = pole_k(2.0f + decay * 0.4f);
    g->env = 0.0f;
    g->gain = 0.0f;
    g->open = 0u;
}

static float gate_sample(struct gate_state *g, float x)
{
    float a = fabsf(x);
    g->env += (a > g->env ? g->attack_k : g->release_k) * (a - g->env);
    if (g->env > g->threshold) g->open = 1u;
    else if (g->env < g->threshold * 0.6f) g->open = 0u;
    g->gain += 0.002f * ((g->open ? 1.0f : 0.0f) - g->gain);
    return x * g->gain;
}

#endif /* GP5FX_PRE_H */
