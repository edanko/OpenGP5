/* rev.h — the RVB slot: the pedal's ten reverb models, one table entry each.
 *
 * The names and controls are the pedal's. They share a Schroeder
 * network — four damped combs into two all-passes — and differ in how big the room is (the comb lengths),
 * how dark the tail gets (damping), how much pre-delay there is, and whether the tail moves. The spring
 * model is the short, bright, metallic corner of the same network rather than a separate algorithm.
 *
 * The delay lines live in the DSP's large memory block and are handed in by the caller, so this header
 * stays a plain description plus one sample function.
 */
#ifndef GP5FX_REV_H
#define GP5FX_REV_H

#include "util.h"

/* The lines are longer than the longest delay each one uses: a comb's read head is modulated past its
 * nominal length, and a circular buffer that is only as long as the delay would wrap that read into very
 * recent samples - a 1785-sample comb collapsing to an 11-sample one, which is what silenced the tail
 * until the headroom was added. */
#define RV_COMB_MAX 2400u
#define RV_AP_MAX   1024u
#define RV_PRE_MAX  2048u
#define RV_HEADROOM 32u

struct rev_desc {
    const char *name;
    float size;        /* combs and all-passes scale with this (a bigger room)         */
    float damp;        /* how much the tail's highs die per pass                       */
    float bright;      /* the low-pass on the input into the network                   */
    float predly_ms;   /* the gap before the tail starts (model's own)                 */
    float mod;         /* how much the tail moves (the cloud/plate shimmer)            */
    float wet_trim;
};

static const struct rev_desc rev_table[] = {
    /* name           size  damp  bright  predly  mod   trim */
    { "Studio",       1.00f, 0.55f, 0.60f,  8.0f,  0.00f, 1.00f },
    { "Room",         0.85f, 0.50f, 0.55f,  6.0f,  0.00f, 1.00f },
    { "Hall",         1.30f, 0.45f, 0.50f, 20.0f,  0.00f, 1.00f },
    { "Church",       1.60f, 0.42f, 0.45f, 30.0f,  0.00f, 1.00f },
    { "Large Plate",  1.15f, 0.35f, 0.75f,  4.0f,  0.35f, 1.00f },
    { "Small Plate",  0.70f, 0.38f, 0.75f,  3.0f,  0.25f, 1.00f },
    { "Spring",       0.50f, 0.65f, 0.85f,  2.0f,  0.15f, 1.00f },
    { "Northstar",    1.45f, 0.30f, 0.60f, 24.0f,  0.40f, 1.00f },
    { "Oceandeep",    1.70f, 0.25f, 0.40f, 36.0f,  0.30f, 1.00f },
    { "Cloud",        1.40f, 0.35f, 0.55f, 16.0f,  0.60f, 1.00f },
};

#define RVB_MODELS ((int)(sizeof rev_table / sizeof rev_table[0]))

/* the caller-owned delay lines */
struct rev_lines {
    int16_t *comb[4];
    int16_t *ap[2];
    int16_t *pre;
};

struct rev_state {
    unsigned n_c[4], n_a[2], p_c[4], p_a[2], p_pre;
    float store[4];                  /* the combs' damping state                    */
    float fb, damp_k, in_k, pre_smp;
    float lfo_phase, lfo_inc, mod_depth;
    float mix, wet_trim;
    float in_lp;
    float dc_x, dc_y;                /* the network's own DC blocker                    */
};

static void rev_configure(struct rev_state *s, int model, float mix, float decay, float damp,
                          float predly, float mod, float trail)
{
    const struct rev_desc *d = &rev_table[model];
    static const unsigned comb_base[4] = { 1116u, 1188u, 1277u, 1356u };
    static const unsigned ap_base[2] = { 556u, 441u };
    unsigned i;
    (void)trail;

    for (i = 0; i < 4u; i++) {
        unsigned n = (unsigned)((float)comb_base[i] * d->size);
        if (n > RV_COMB_MAX - RV_HEADROOM) n = RV_COMB_MAX - RV_HEADROOM;
        s->n_c[i] = n < 64u ? 64u : n;
        s->p_c[i] = 0u;
        s->store[i] = 0.0f;
    }
    for (i = 0; i < 2u; i++) {
        unsigned n = (unsigned)((float)ap_base[i] * d->size);
        if (n > RV_AP_MAX - RV_HEADROOM) n = RV_AP_MAX - RV_HEADROOM;
        s->n_a[i] = n < 32u ? 32u : n;
        s->p_a[i] = 0u;
    }
    s->p_pre = 0u;
    s->fb = 0.70f + decay * 0.0025f;                       /* 0.70 .. 0.95 */
    if (s->fb > 0.96f) s->fb = 0.96f;
    s->damp_k = pole_k(400.0f + (1.0f - damp * 0.01f) * 5000.0f);   /* damp arrives as 0..100 */
    s->in_k = pole_k(500.0f + d->bright * 8000.0f);
    s->pre_smp = (d->predly_ms + predly * 0.3f) * 0.001f * (float)GP5_SAMPLE_RATE;
    if (s->pre_smp > (float)RV_PRE_MAX - 2.0f) s->pre_smp = (float)RV_PRE_MAX - 2.0f;
    s->lfo_inc = 0.6f / (float)GP5_SAMPLE_RATE;
    s->lfo_phase = 0.0f;
    s->mod_depth = (d->mod + mod * 0.01f) * 0.5f * 0.001f * (float)GP5_SAMPLE_RATE;   /* up to ~1 ms */
    s->mix = mix * 0.01f;
    s->wet_trim = d->wet_trim;
    s->in_lp = 0.0f;
    s->dc_x = s->dc_y = 0.0f;
}

/* read one delay line at a fractional distance behind the write pointer */
/* A tap whose delay is a whole number of samples: no interpolation, no float wrap loop. */
static float rv_read_i(const int16_t *buf, unsigned n, unsigned p, unsigned d)
{
    unsigned i = p >= d ? p - d : p + n - d;
    return (float)buf[i] * (1.0f / 32768.0f);
}

/* The four combs share one fractional offset (their own lengths are whole samples), so the interpolation
 * weight is computed once a sample instead of four times. */
static float rv_read_fr(const int16_t *buf, unsigned n, unsigned p, unsigned d, float fr)
{
    unsigned i = p >= d ? p - d : p + n - d;
    unsigned j = i + 1u >= n ? 0u : i + 1u;
    return ((float)buf[i] + fr * ((float)buf[j] - (float)buf[i])) * (1.0f / 32768.0f);
}



static void rv_write(int16_t *buf, unsigned n, unsigned p, float v)
{
    buf[p] = (int16_t)(clampi(v, -1.0f, 1.0f) * 32767.0f);
    (void)n;
}

static void rev_sample(struct rev_state *s, int model, float inl, float inr, const struct rev_lines *l,
                       float *ol, float *or)
{
    (void)model;
    float pre, lfo, ap_in, fr;
    float x = 0.5f * (inl + inr);
    float cout[4];
    unsigned i;

    /* pre-delay: write now, read the model's gap back (a whole number of samples) */
    float pd = rv_read_i(l->pre, RV_PRE_MAX, s->p_pre, (unsigned)s->pre_smp);
    rv_write(l->pre, RV_PRE_MAX, s->p_pre, x);
    s->p_pre = (s->p_pre + 1u) & (RV_PRE_MAX - 1u);

    /* The combs' feedback has a DC gain of 1/(1-fb), about 20 dB at the longest decays: without this
     * blocker, the input's own small DC offset comes out as a loud constant, which is exactly what the
     * pedal did until the offset was measured. */
    {
        float dc = pd - s->dc_x + 0.995f * s->dc_y;
        s->dc_x = pd;
        s->dc_y = dc;
        pd = dc;
    }
    s->in_lp += s->in_k * (pd - s->in_lp);                /* the network's input low-pass */
    pre = s->in_lp;

    lfo = sine_of(s->lfo_phase);                    /* from the shared table: a sinf a sample cost 15k a block */
    s->lfo_phase += s->lfo_inc;
    if (s->lfo_phase >= 1.0f) s->lfo_phase -= 1.0f;

    {
        float off = s->mod_depth * lfo;
        float idx = (float)s->n_c[0] + off;
        if (idx < 2.0f) idx = 2.0f;
        if (idx > (float)(RV_COMB_MAX - RV_HEADROOM)) idx = (float)(RV_COMB_MAX - RV_HEADROOM);
        fr = idx - (float)(unsigned)idx;
    }
    for (i = 0; i < 4u; i++) {                            /* four damped combs */
        float delay = (float)s->n_c[i] + s->mod_depth * lfo;
        if (delay > (float)RV_COMB_MAX - 2.0f) delay = (float)RV_COMB_MAX - 2.0f;
        if (delay < 2.0f) delay = 2.0f;
        float out = s->mod_depth > 0.0f ? rv_read_fr(l->comb[i], RV_COMB_MAX, s->p_c[i], (unsigned)delay, fr)
                                        : rv_read_i(l->comb[i], RV_COMB_MAX, s->p_c[i], (unsigned)delay);
        s->store[i] = out * (1.0f - s->damp_k) + s->store[i] * s->damp_k;
        rv_write(l->comb[i], RV_COMB_MAX, s->p_c[i], pre + s->store[i] * s->fb);
        s->p_c[i] = s->p_c[i] + 1u >= RV_COMB_MAX ? 0u : s->p_c[i] + 1u;   /* not a division */
        cout[i] = out;
    }

    /* The four combs are split into two pairs and each pair gets one all-pass: left from combs 0 and 1,
     * right from combs 2 and 3. The combs have different prime lengths, so the two pairs are
     * decorrelated - genuine width out of the network that was already there, for one all-pass read
     * instead of two in series. A mono reverb is one blob in the middle of the image; this is why. */
    {
        float wl = 0.5f * (cout[0] + cout[1]);
        float wr = 0.5f * (cout[2] + cout[3]);
        float a0 = rv_read_i(l->ap[0], RV_AP_MAX, s->p_a[0], s->n_a[0]);
        float a1 = rv_read_i(l->ap[1], RV_AP_MAX, s->p_a[1], s->n_a[1]);
        rv_write(l->ap[0], RV_AP_MAX, s->p_a[0], wl + a0 * 0.5f);
        rv_write(l->ap[1], RV_AP_MAX, s->p_a[1], wr + a1 * 0.5f);
        s->p_a[0] = s->p_a[0] + 1u >= RV_AP_MAX ? 0u : s->p_a[0] + 1u;
        s->p_a[1] = s->p_a[1] + 1u >= RV_AP_MAX ? 0u : s->p_a[1] + 1u;
        /* Fully independent left and right is too wide: it sounds impressive alone and collapses to a
         * phasey ghost in mono. Keeping a quarter of the other side in each channel gives the width
         * without the mono penalty. */
        {
            float gl = (a0 - 0.5f * wl) * s->wet_trim * 2.0f;
            float gr = (a1 - 0.5f * wr) * s->wet_trim * 2.0f;
            float wl2 = 0.75f * gl + 0.25f * gr;
            float wr2 = 0.75f * gr + 0.25f * gl;
            *ol = inl * (1.0f - s->mix) + wl2 * s->mix;
            *or = inr * (1.0f - s->mix) + wr2 * s->mix;
        }
    }
    (void)ap_in;
}

#endif /* GP5FX_REV_H */
