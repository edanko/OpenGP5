/* ircab.h — a user impulse response, convolved with the signal in the CAB slot.

   The app offers twenty "User IR" cabinet slots and their content is a short impulse response the player
   supplies, so the slot convolves rather than shaping with a fixed network. The response comes from a file in
   the platform's storage area, which the computer or the firmware itself can write; the control processor
   hands the taps over in a few at a time (firmware command 0x7F30) and command 0x7F31 selects the slot.

   Length: up to IRCAB_TAPS taps at 44.1 kHz (1.45 ms). That is the part of a cabinet's response that carries
   its character; the rest is room, which the reverb adds anyway. A tap costs about a thousand cycles a block
   once the rest of the chain is running (the history read is memory-bound), so the length is also what the
   block budget can spare. */
#ifndef GP5FX_IRCAB_H
#define GP5FX_IRCAB_H

#ifndef IRCAB_TAPS
#define IRCAB_TAPS 64u
#endif

struct ircab_state {
    float taps[IRCAB_TAPS];
    float hist[IRCAB_TAPS * 2u];        /* the last IRCAB_TAPS samples, stored twice so a read never wraps */
    unsigned pos;
    unsigned taps_set;                  /* how many have arrived: 0 means nothing to convolve with */
};

static void ircab_reset(struct ircab_state *s)
{
    unsigned i;
    for (i = 0; i < IRCAB_TAPS * 2u; i++) s->hist[i] = 0.0f;
    for (i = 0; i < IRCAB_TAPS; i++) s->taps[i] = 0.0f;
    s->pos = 0u;
    s->taps_set = 0u;
}

/* Load taps from a chunk: offset is in taps, count is how many this chunk carries. A chunk at offset 0 starts
 * a new response, so what was there is replaced rather than left behind. */
static void ircab_load(struct ircab_state *s, unsigned offset, unsigned count, const float *v)
{
    unsigned i;
    if (offset >= IRCAB_TAPS) return;
    if (offset == 0u) {
        for (i = 0; i < IRCAB_TAPS; i++) s->taps[i] = 0.0f;
        s->taps_set = 0u;
    }
    if (offset + count > IRCAB_TAPS) count = IRCAB_TAPS - offset;
    for (i = 0; i < count; i++) s->taps[offset + i] = v[i];
    if (offset + count > s->taps_set) s->taps_set = offset + count;
}

static float ircab_sample(struct ircab_state *s, float x)
{
    const float *h;
    float y = 0.0f;
    unsigned i;
    s->hist[s->pos] = x;
    s->hist[s->pos + IRCAB_TAPS] = x;         /* the copy lets the read run backwards without wrapping */
    h = s->hist + s->pos + IRCAB_TAPS;        /* h[0] is the newest sample, h[-i] the one i samples back */
    s->pos = s->pos + 1u == IRCAB_TAPS ? 0u : s->pos + 1u;
    for (i = 0; i < s->taps_set; i++) y += s->taps[i] * h[-(int)i];
    return y;
}

#endif /* GP5FX_IRCAB_H */
