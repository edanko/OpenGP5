/* drive.h — the DST slot: the pedal's ten drive models, one table entry each.
 *
 * The models, their controls and their circuits are the pedal's own (,
 * decoded from the app): Green Drive is the Ibanez TS-808, Black Tail the ProCo Rat, Face Fuzz the
 * Fuzz Face, and so on. Each entry is the *model of that circuit*, not a copy of Valeton's DSP: the
 * gain range, the clip's shape and symmetry, the coupling high-pass and the tone network are the
 * documented behaviour of the box being modelled, written as ordinary C.
 *
 * The chain is the classic one: input coupling -> gain stage -> clipper -> tone network -> output.
 * Fuzz models bias the clipper (that is where a Fuzz Face's gated, asymmetric decay comes from), and
 * the bass drive (ODB-3) blends the clean signal back in and adds its bass/treble shelves.
 */
#ifndef GP5FX_DRIVE_H
#define GP5FX_DRIVE_H

#include "util.h"

enum drive_model {
    DRIVE_GREEN = 0,     /* Ibanez TS-808              : soft symmetric clip, mid-focused tone cut */
    DRIVE_YELLOW,        /* Boss OD-1                  : soft clip, fixed brightness            */
    DRIVE_SUPER,         /* Boss SD-1 (MIJ)            : asymmetric soft clip                   */
    DRIVE_SMOOTH,        /* Boss DS-1 (MIJ)            : harder clip, wide tone                  */
    DRIVE_PLUS,          /* MXR Distortion+            : hard symmetric clip, no tone           */
    DRIVE_CRUNCH,        /* MI Audio Crunch Box        : hard clip, amp-like tone               */
    DRIVE_RAT,           /* ProCo Rat (LM308)          : hard clip, filter from dark to bright  */
    DRIVE_BENDER,        /* Tone Bender Mk II          : very asymmetric fuzz                   */
    DRIVE_FACE,          /* Fuzz Face (germanium)      : biased fuzz, cleans up on the volume   */
    DRIVE_BASS,          /* Boss ODB-3                 : bass drive with clean blend            */
    DRIVE_MODELS
};

/* one entry per model: what its circuit does, as numbers */
struct drive_desc {
    const char *name;
    float gain_lo, gain_hi;    /* the gain stage's range as the Gain knob goes 0..100        */
    float knee;                /* clipper's input scale: 1 = the classic box's operating point */
    float asym;                /* 1 = symmetric; < 1 clips the negative half earlier          */
    float bias;                /* fuzz models sit the clipper off centre (0 = no offset)      */
    float in_hp_hz;            /* input coupling high-pass                                     */
    float tone_lo_hz, tone_hi_hz;  /* the tone network's low-pass corner across Tone 0..100   */
    int   tone_invert;         /* 1: Tone 0 is bright, 100 dark (the Rat's Filter)            */
    float out_trim;            /* the model's own output level, before VOL                    */
    int   shape;               /* 0 soft, 1 hard, 2 fuzz (bias-shifted, gated)                */
};

static const struct drive_desc drive_table[DRIVE_MODELS] = {
    /*             name            lo   hi   knee  asym  bias  hp    tone lo  tone hi inv trim shape */
    { "Green Drive",  1.0f, 40.0f, 1.00f, 0.98f, 0.00f, 62.0f,  700.0f, 4200.0f, 0, 0.92f, 0 },
    { "Yellow Drive", 1.0f, 50.0f, 1.05f, 1.00f, 0.00f, 55.0f, 4800.0f, 4800.0f, 0, 0.92f, 0 },
    { "Super Drive",  1.0f, 45.0f, 0.95f, 0.80f, 0.00f, 58.0f,  700.0f, 5000.0f, 0, 0.94f, 0 },
    { "Smooth Dist",  1.0f, 60.0f, 0.80f, 0.92f, 0.00f, 48.0f,  500.0f, 6000.0f, 0, 0.90f, 1 },
    { "Plustortion",  1.0f, 80.0f, 0.60f, 1.00f, 0.00f, 40.0f, 8000.0f, 8000.0f, 0, 0.86f, 1 },
    { "Crunchist",    1.0f, 75.0f, 0.65f, 0.90f, 0.00f, 45.0f,  800.0f, 6000.0f, 0, 0.88f, 1 },
    { "Black Tail",   1.0f, 90.0f, 0.55f, 0.95f, 0.00f, 35.0f,  350.0f, 9000.0f, 1, 0.85f, 1 },
    { "Bend Fuzz",    1.0f, 70.0f, 0.70f, 0.55f, 0.10f, 30.0f, 4000.0f, 4000.0f, 0, 0.80f, 2 },
    { "Face Fuzz",    1.0f, 85.0f, 0.75f, 0.50f, 0.16f, 25.0f, 5000.0f, 5000.0f, 0, 0.78f, 2 },
    { "Bass Crusher", 1.0f, 50.0f, 0.90f, 0.95f, 0.00f, 28.0f, 6000.0f, 6000.0f, 0, 0.95f, 0 },
};

/* The clipper's three shapes: soft (tanh-like), hard (with a knee), and the fuzz shape, which
 * squares up harder and is what gives a Fuzz Face its gated, spitting decay. */
static float drive_shape(float x, int shape)
{
    /* Past this the curves are flat, and the polynomials below would square it into an infinity and come out
     * as a NaN: a NaN then poisons the filters after it and every operation on it traps, which cost one model
     * 416k cycles a block against 27k for its neighbours. */
    if (x > 64.0f) x = 64.0f;
    else if (x < -64.0f) x = -64.0f;
    if (shape == 2) {
        float x2 = x * x;
        float y = x * (27.0f + x2) / (27.0f + 4.0f * x2);
        float a = clampi(fabsf(y), 0.0f, 1.0f);
        return clampi(y * a * a * (3.0f - 2.0f * a), -1.0f, 1.0f);   /* a fuzz stage saturates flat */
    }
    if (shape == 1) return clampi(x, -1.0f, 1.0f);
    {   /* bounded cubic soft clip: unity slope at zero, flat past +-1, +-1 out.
         * This replaced the same tanh approximation the amp had, x*(27+x^2)/(27+9x^2), which stops being
         * tanh above |x| about 3 and grows without bound again - 7x full scale at this function's 64
         * clamp - so a drive pedal driven hard came out as a truncated square wave instead of a clipped
         * signal. */
        if (x > 1.0f) x = 1.0f;
        else if (x < -1.0f) x = -1.0f;
        return x * (1.0f - x * x * (1.0f / 3.0f)) * 1.5f;
    }
}

/* both halves shaped separately (the bias sits the stage off centre), then the negative half scaled
 * by the model's asymmetry: under 1 it gives up sooner, which is what an asymmetric clipper does */
static float drive_clip(float x, const struct drive_desc *d)
{
    float y = x >= 0.0f ? drive_shape(x + d->bias, d->shape) : drive_shape(x - d->bias, d->shape);
    return x >= 0.0f ? y : y * d->asym;
}

struct drive_state {
    float in_lp;                       /* input coupling high-pass state                       */
    float tone_lp;                     /* tone network state                                  */
    float dc_in, dc_out;               /* DC blocker after the (possibly biased) clipper      */
    float bass_lp, treble_lp;          /* the bass drive's shelves                            */
    float in_hp_k, tone_k, bass_k, treble_k;   /* coefficients, set when the model or tone changes */
};

/* recompute the coefficients that depend on the model and on the Tone knob */
static void drive_configure(struct drive_state *s, int model, float tone)
{
    const struct drive_desc *d = &drive_table[model];
    float t = d->tone_invert ? 1.0f - tone * 0.01f : tone * 0.01f;
    t = t * t * (3.0f - 2.0f * t);                               /* a gentle taper, so the knob has feel */
    s->in_hp_k = pole_k(d->in_hp_hz);
    s->tone_k = pole_k(d->tone_lo_hz + (d->tone_hi_hz - d->tone_lo_hz) * t);
    s->bass_k = pole_k(120.0f);
    s->treble_k = pole_k(3200.0f);
    /* the same rule as the amp: new coefficients start from rest, never from the old tune's state */
    s->in_lp = s->tone_lp = s->dc_in = s->dc_out = 0.0f;
    s->bass_lp = s->treble_lp = 0.0f;
    (void)d;
}

/* one sample through the selected model; gain, tone, vol, blend, bass and treble are the knobs (0..100) */
static float drive_sample(struct drive_state *s, int model, float x,
                          float gain, float tone, float vol, float blend, float bass, float treble)
{
    const struct drive_desc *d = &drive_table[model];
    float g = d->gain_lo + (d->gain_hi - d->gain_lo) * (gain * gain * 0.0001f);
    float y, clean = x;

    s->in_lp += s->in_hp_k * (x - s->in_lp);
    x -= s->in_lp;                                                  /* input coupling */

    y = drive_clip(x * g / d->knee, d);
    s->dc_out = y - s->dc_in + 0.995f * s->dc_out;                   /* the bias would leave DC */
    s->dc_in = y;

    s->tone_lp += s->tone_k * (s->dc_out - s->tone_lp);
    y = s->tone_lp;

    if (model == DRIVE_BASS) {                                      /* the ODB-3's extra controls */
        s->bass_lp += s->bass_k * (y - s->bass_lp);
        s->treble_lp += s->treble_k * (y - s->treble_lp);
        y += s->bass_lp * ((bass - 50.0f) * 0.02f);
        y += (y - s->treble_lp) * ((treble - 50.0f) * 0.02f);
        y = y * (1.0f - blend * 0.01f) + clean * (blend * 0.01f);
    }
    (void)tone;
    return y * d->out_trim * (vol * 0.01f);
}

#endif /* GP5FX_DRIVE_H */
