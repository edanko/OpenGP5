/* ns.h — the N→S slot: the pedal's "Tone Catch".
 *
 * The catalogue gives this slot one family of eighty models, all with the same five controls: Gain, VOL,
 * Bass, Middle and Treble, and its type is a captured tone ("SnapTone") - each model is a tone curve taken
 * from a reference. The captures themselves are not in the research, so this implements the part that is
 * documented: a real tone shaper. Gain drives the stage, then a bass shelf, a mid band and a treble shelf
 * shape it, and VOL sets the level. The eighty model numbers select the same shaper; a capture file would
 * replace that table, and the slot's own knobs already behave as the app expects.
 */
#ifndef GP5FX_NS_H
#define GP5FX_NS_H

#include "util.h"

#define NS_MODELS 80

struct ns_state {
    float bass_lp, treble_lp;                        /* shelf states                          */
    float bass_k, treble_k;                          /* their corner coefficients             */
    float bass_g, mid_g, treble_g;                   /* the knobs as gains                    */
    float mid_f, mid_damp, mid_low, mid_band;        /* the mid band's state-variable filter  */
    float gain, vol;
};

static void ns_configure(struct ns_state *s, float gain, float vol, float bass, float mid, float treble)
{
    s->bass_k = pole_k(120.0f);
    s->treble_k = pole_k(3000.0f);
    s->mid_f = clampi(6.2831853f * 750.0f / (float)GP5_SAMPLE_RATE, 0.001f, 1.0f);
    s->mid_damp = 1.0f / 0.9f;
    s->bass_g = db_lin((bass - 50.0f) * 0.24f);       /* knobs read as +-12 dB around 50 */
    s->treble_g = db_lin((treble - 50.0f) * 0.24f);
    s->mid_g = db_lin((mid - 50.0f) * 0.24f) - 1.0f;
    s->gain = db_lin((gain - 50.0f) * 0.36f);         /* +-18 dB of drive */
    s->vol = vol * 0.01f;
    /* a retune starts from rest: new coefficients must not inherit the previous tune's state */
    s->bass_lp = s->treble_lp = 0.0f;
    s->mid_low = s->mid_band = 0.0f;
}

static float ns_sample(struct ns_state *s, float x)
{
    float y = x * s->gain;
    float hp;

    s->bass_lp += s->bass_k * (y - s->bass_lp);                /* bass shelf   */
    y += (s->bass_g - 1.0f) * s->bass_lp;

    hp = y - s->mid_low - s->mid_damp * s->mid_band;           /* mid band     */
    s->mid_band += s->mid_f * hp;
    s->mid_low += s->mid_f * s->mid_band;
    y += s->mid_g * s->mid_band;

    s->treble_lp += s->treble_k * (y - s->treble_lp);          /* treble shelf */
    y += (s->treble_g - 1.0f) * (y - s->treble_lp);

    return y * s->vol;
}

#endif /* GP5FX_NS_H */
