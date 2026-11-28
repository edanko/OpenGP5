/* GP-5 FX, DSP half: overdrive -> amp tone stack -> cabinet -> chorus -> delay -> reverb.
 *
 * The chain a guitar wants in front of an amp, in about 300 lines of ordinary float C
 * (OpenGP5 1.0: platform/dsp/gp5_dsp.h). Every setting is a parameter (../params.h): the
 * platform passes changes to fw_param() before the next block.
 *
 * Memory: the delay line and the reverb's combs live in the 122 KB block (GP5_LARGE), the
 * rest in ordinary variables. The DSP has about 278,000 cycles per 64-sample block; this
 * chain uses a small part of that.
 */
#include "gp5_math.h"

#define SR            ((float)GP5_SAMPLE_RATE)
#define AMP_CLIP      0.9999f                  /* the chain works in -1 .. 1 and clips at the end */
#define AMP_SCALE     2147483008.0f            /* (1.0 * GP5_FULL_SCALE overflows int32, and the wrap is loud) */
#define SLEW_MS       8.0f                     /* settings glide over this long, so changes do not click */

/* ------------------------------------------------------------------------------------ small helpers */

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } biquad;   /* transposed direct form II, a0 = 1 */

static float bq(biquad *f, float x)
{
    float y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}

static float clampi(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* per-sample glide towards a target (mixes, gains and the delay time) */
static float slew(float now, float target, float step)
{
    if (now < target) return now + step < target ? now + step : target;
    if (now > target) return now - step > target ? now - step : target;
    return now;
}

/* RBJ cookbook shelves and peak, with the band gains in dB */
static void eq_low_shelf(biquad *f, float db, float f0)
{
    float A = expf(db * 0.057564627f), sq = powf(A, 0.5f);
    float w = 2.0f * GP5_PI * f0 / SR, c = cosf(w), alpha = sinf(w) * 0.70710678f;   /* slope S = 1 */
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
    float w = 2.0f * GP5_PI * f0 / SR, c = cosf(w), alpha = sinf(w) * 0.70710678f;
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
    float w = 2.0f * GP5_PI * f0 / SR, c = cosf(w), alpha = sinf(w) / (2.0f * q);
    float a0 = 1.0f + alpha / A;
    f->b0 = (1.0f + alpha * A) / a0;
    f->b1 = -2.0f * c / a0;
    f->b2 = (1.0f - alpha * A) / a0;
    f->a1 = -2.0f * c / a0;
    f->a2 = (1.0f - alpha / A) / a0;
}

/* ------------------------------------------------------------------------------------ overdrive */

#define OD_CLIP 0.5f                            /* the clip's output scale: keeps the sum inside +-1 later */

static float od_gain_now = 1.0f, od_gain_target = 1.0f;
static float od_level_now = 0.6f, od_level_target = 0.6f;
static float tone_k = 0.5f;                     /* one-pole low-pass coefficient for Tone */
static float od_dc_in, od_dc_out;               /* DC blocker after the asymmetric clip */
static float od_lp;

/* a smooth soft clip without a library call: tanh's Pade approximant, monotonic and odd */
static float soft_clip(float x)
{
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static float od_process(float x)
{
    float y = soft_clip(od_gain_now * x) - soft_clip(-od_gain_now * x * 0.6f) * 0.5f;   /* asymmetric */
    od_dc_out = y - od_dc_in + 0.995f * od_dc_out;                                        /* no DC offset */
    od_dc_in = y;
    od_lp += tone_k * (od_dc_out - od_lp);
    return (od_dc_out * 0.65f + od_lp * 0.35f) * od_level_now;
}

/* ------------------------------------------------------------------------------------ amp and cabinet */

static biquad eq_bass, eq_mid, eq_treble;
static float cab_lp1, cab_lp2, cab_hp, cab_lp_k, cab_hp_k;

static float cab_process(float x)
{
    cab_lp1 += cab_lp_k * (x - cab_lp1);
    cab_lp2 += cab_lp_k * (cab_lp1 - cab_lp2);
    cab_hp += cab_hp_k * (cab_lp2 - cab_hp);
    return cab_lp2 - cab_hp;                                                              /* two poles low, one high */
}

/* ------------------------------------------------------------------------------------ chorus */

#define CH_BUF 2048                             /* 46 ms at 44.1 kHz: enough for 20 ms of sweep */
#define CH_BASE_MS 12.0f
#define CH_SWEEP_MS 7.0f

static int16_t ch_buf[CH_BUF] GP5_LARGE;
static unsigned ch_pos;
static float ch_phase, ch_inc, ch_depth = 0.0f, ch_mix_now;

static float chorus_process(float x)
{
    float d = CH_BASE_MS * 0.001f * SR
            + ch_depth * (0.5f + 0.5f * sinf(2.0f * GP5_PI * ch_phase)) * CH_SWEEP_MS * 0.001f * SR;
    float r = (float)ch_pos - d;
    float wet;
    ch_phase += ch_inc;
    if (ch_phase >= 1.0f) ch_phase -= 1.0f;
    while (r < 0.0f) r += CH_BUF;
    {
        unsigned i = (unsigned)r, j = i + 1u < CH_BUF ? i + 1u : 0u;
        float frac = r - (float)i;
        wet = (float)ch_buf[i] + frac * ((float)ch_buf[j] - (float)ch_buf[i]);
        wet *= 1.0f / 32768.0f;
    }
    ch_buf[ch_pos] = (int16_t)(clampi(x, -1.0f, 1.0f) * 32767.0f);
    if (++ch_pos >= CH_BUF) ch_pos = 0;
    return wet;
}

/* ------------------------------------------------------------------------------------ delay */

#define DL_BUF 44100                            /* one second at 44.1 kHz (1.088 s at 48 kHz) */

static int16_t dl_buf[DL_BUF] GP5_LARGE;
static unsigned dl_pos;
static float dl_len_now, dl_len_target, dl_fb_now, dl_fb_target;

static float delay_process(float x)
{
    float r = (float)dl_pos - dl_len_now;
    float wet;
    while (r < 0.0f) r += (float)DL_BUF;
    {
        unsigned i = (unsigned)r, j = i + 1u < DL_BUF ? i + 1u : 0u;
        float frac = r - (float)i;
        wet = ((float)dl_buf[i] + frac * ((float)dl_buf[j] - (float)dl_buf[i])) * (1.0f / 32768.0f);
    }
    dl_buf[dl_pos] = (int16_t)(clampi(x + wet * dl_fb_now, -1.0f, 1.0f) * 32767.0f);
    if (++dl_pos >= DL_BUF) dl_pos = 0;
    return wet;
}

/* ------------------------------------------------------------------------------------ reverb (Freeverb) */

#define RV_C1 1116
#define RV_C2 1188
#define RV_C3 1277
#define RV_C4 1356
#define RV_A1 556
#define RV_A2 441

static int16_t rv_c1[RV_C1] GP5_LARGE, rv_c2[RV_C2] GP5_LARGE, rv_c3[RV_C3] GP5_LARGE, rv_c4[RV_C4] GP5_LARGE;
static int16_t rv_a1[RV_A1] GP5_LARGE, rv_a2[RV_A2] GP5_LARGE;
static unsigned rv_p1, rv_p2, rv_p3, rv_p4, rv_pa, rv_pb;
static float rv_fb1, rv_fb2, rv_fb3, rv_fb4, rv_store1, rv_store2, rv_store3, rv_store4;

static float rv_comb(int16_t *buf, unsigned n, unsigned *p, float in, float fb, float *store)
{
    float out = (float)buf[*p] * (1.0f / 32768.0f);
    *store = out * 0.75f + *store * 0.25f;                      /* damping: the tail loses highs */
    buf[*p] = (int16_t)(clampi(in + *store * fb, -1.0f, 1.0f) * 32767.0f);
    if (++(*p) >= n) *p = 0;
    return out;
}

static float rv_allpass(int16_t *buf, unsigned n, unsigned *p, float in, float g)
{
    float out = (float)buf[*p] * (1.0f / 32768.0f);
    buf[*p] = (int16_t)(clampi(in + out * g, -1.0f, 1.0f) * 32767.0f);
    if (++(*p) >= n) *p = 0;
    return out - in;
}

static float reverb_process(float x)
{
    float y = rv_comb(rv_c1, RV_C1, &rv_p1, x, rv_fb1, &rv_store1)
            + rv_comb(rv_c2, RV_C2, &rv_p2, x, rv_fb2, &rv_store2)
            + rv_comb(rv_c3, RV_C3, &rv_p3, x, rv_fb3, &rv_store3)
            + rv_comb(rv_c4, RV_C4, &rv_p4, x, rv_fb4, &rv_store4);
    y *= 0.25f;
    y = rv_allpass(rv_a1, RV_A1, &rv_pa, y, 0.5f);
    y = rv_allpass(rv_a2, RV_A2, &rv_pb, y, 0.5f);
    return y;
}

/* ------------------------------------------------------------------------------------ settings */

static float ch_mix_target, ch_mix_step, dl_mix_now, dl_mix_target, dl_mix_step;
static float rv_mix_now, rv_mix_target, rv_mix_step;
static float od_gain_step, od_level_step;
static float dl_len_step, dl_fb_step;
static unsigned od_on_now;

static void set_eq(void)
{
    eq_low_shelf(&eq_bass, ((float)gp5_param(GP5_P_BASS) - 50.0f) * 0.24f, 120.0f);
    eq_peak(&eq_mid, ((float)gp5_param(GP5_P_MID) - 50.0f) * 0.24f, 800.0f, 0.9f);
    eq_high_shelf(&eq_treble, ((float)gp5_param(GP5_P_TREBLE) - 50.0f) * 0.24f, 3000.0f);
}

static void set_rates(void)
{
    float sms = SLEW_MS * 0.001f * SR;                         /* samples in the glide */

    od_gain_target = expf((float)gp5_param(GP5_P_DRIVE) * 0.0369f);             /* 1 .. 40 */
    od_level_target = (float)gp5_param(GP5_P_LEVEL) * 0.01f;
    od_gain_step = fabsf(od_gain_target - od_gain_now) / sms;
    if (od_gain_step < 0.00001f) od_gain_step = 0.00001f;
    od_level_step = fabsf(od_level_target - od_level_now) / sms;
    if (od_level_step < 0.00001f) od_level_step = 0.00001f;

    {
        float f = 700.0f * powf(10.0f, (float)gp5_param(GP5_P_TONE) * 0.0116f);  /* 0.7 .. 7 kHz */
        tone_k = 1.0f - expf(-2.0f * GP5_PI * f / SR);
    }
    cab_lp_k = 1.0f - expf(-2.0f * GP5_PI * 4200.0f / SR);
    cab_hp_k = 1.0f - expf(-2.0f * GP5_PI * 70.0f / SR);

    ch_inc = (float)gp5_param(GP5_P_CH_RATE) * 0.01f / SR;
    ch_depth = (float)gp5_param(GP5_P_CH_DEPTH) * 0.01f;
    ch_mix_target = (float)gp5_param(GP5_P_CH_MIX) * 0.01f;
    ch_mix_step = ch_mix_target > ch_mix_now ? (ch_mix_target - ch_mix_now) / sms : 0.0f;

    dl_len_target = (float)gp5_param(GP5_P_DLY_TIME) * 0.001f * SR;
    dl_fb_target = (float)gp5_param(GP5_P_DLY_FB) * 0.0095f;
    dl_mix_target = (float)gp5_param(GP5_P_DLY_MIX) * 0.01f;
    dl_len_step = fabsf(dl_len_target - dl_len_now) / sms;
    if (dl_len_step < 0.0005f) dl_len_step = 0.0005f;
    dl_fb_step = fabsf(dl_fb_target - dl_fb_now) / sms;
    if (dl_fb_step < 0.00001f) dl_fb_step = 0.00001f;
    dl_mix_step = fabsf(dl_mix_target - dl_mix_now) / sms;
    if (dl_mix_step < 0.00001f) dl_mix_step = 0.00001f;

    {
        float s = 0.70f + (float)gp5_param(GP5_P_RV_SIZE) * 0.0025f;             /* 0.70 .. 0.95 */
        rv_fb1 = s; rv_fb2 = s + 0.015f; rv_fb3 = s + 0.031f; rv_fb4 = s + 0.047f;
        if (rv_fb4 > 0.97f) rv_fb4 = 0.97f;
    }
    rv_mix_target = (float)gp5_param(GP5_P_RV_MIX) * 0.01f;
    rv_mix_step = fabsf(rv_mix_target - rv_mix_now) / sms;
    if (rv_mix_step < 0.00001f) rv_mix_step = 0.00001f;
}

/* ------------------------------------------------------------------------------------ platform entry points */

static void chain_reset(void)                                   /* clear every filter state and buffer */
{
    unsigned i;
    for (i = 0; i < CH_BUF; i++) ch_buf[i] = 0;
    for (i = 0; i < DL_BUF; i++) dl_buf[i] = 0;
    for (i = 0; i < RV_C1; i++) rv_c1[i] = 0;
    for (i = 0; i < RV_C2; i++) rv_c2[i] = 0;
    for (i = 0; i < RV_C3; i++) rv_c3[i] = 0;
    for (i = 0; i < RV_C4; i++) rv_c4[i] = 0;
    for (i = 0; i < RV_A1; i++) rv_a1[i] = 0;
    for (i = 0; i < RV_A2; i++) rv_a2[i] = 0;
    od_dc_in = od_dc_out = od_lp = 0.0f;
    eq_bass.z1 = eq_bass.z2 = eq_mid.z1 = eq_mid.z2 = eq_treble.z1 = eq_treble.z2 = 0.0f;
    cab_lp1 = cab_lp2 = cab_hp = 0.0f;
    rv_store1 = rv_store2 = rv_store3 = rv_store4 = 0.0f;
    ch_pos = dl_pos = rv_p1 = rv_p2 = rv_p3 = rv_p4 = rv_pa = rv_pb = 0;
    ch_phase = 0.0f;
}

static void fw_init(void)
{
    chain_reset();
    od_on_now = (unsigned)gp5_param(GP5_P_OD_ON);
    set_eq();
    set_rates();
    od_gain_now = od_gain_target; od_level_now = od_level_target;
    dl_len_now = dl_len_target; dl_fb_now = dl_fb_target;
    dl_mix_now = dl_mix_target; rv_mix_now = rv_mix_target; ch_mix_now = ch_mix_target;
}

static void fw_param(uint32_t id, int32_t value)
{
    (void)value;
    if (id == GP5_P_BASS || id == GP5_P_MID || id == GP5_P_TREBLE) set_eq();
    else set_rates();
    if (id == GP5_P_OD_ON) od_on_now = (unsigned)gp5_param(GP5_P_OD_ON);
}

/* one sample through the whole chain (fw_process and the self-test below share it) */
static float chain_sample(float x)
{
    float wet, y;

    od_gain_now = slew(od_gain_now, od_gain_target, od_gain_step);
    od_level_now = slew(od_level_now, od_level_target, od_level_step);
    x = od_on_now ? od_process(x) : x;

    x = bq(&eq_bass, x);
    x = bq(&eq_mid, x);
    x = bq(&eq_treble, x);
    if (gp5_param(GP5_P_CAB_ON)) x = cab_process(x);

    ch_mix_now = slew(ch_mix_now, ch_mix_target, ch_mix_step);
    wet = chorus_process(x);
    x += wet * ch_mix_now;

    dl_len_now = slew(dl_len_now, dl_len_target, dl_len_step);
    dl_fb_now = slew(dl_fb_now, dl_fb_target, dl_fb_step);
    dl_mix_now = slew(dl_mix_now, dl_mix_target, dl_mix_step);
    wet = delay_process(x);
    x += wet * dl_mix_now;

    rv_mix_now = slew(rv_mix_now, rv_mix_target, rv_mix_step);
    wet = reverb_process(x);
    x += wet * rv_mix_now;

    y = clampi(x, -AMP_CLIP, AMP_CLIP);
    return y;
}

static void fw_process(const int32_t *in, int32_t *out_left, int32_t *out_right)
{
    unsigned i;
    for (i = 0; i < GP5_BLOCK; i++) {
        int32_t y = (int32_t)(chain_sample((float)in[i] / GP5_FULL_SCALE) * AMP_SCALE);
        out_left[i] = y;
        out_right[i] = y;
    }
}

/* ---- self-test (link command 0x7F11): the DSP's own measurement of the chain, no audio hardware needed ----
 * A 1 ksample tone goes through chain_sample() with the current settings; the reply carries the input and
 * output levels and the fundamental and first two harmonics (all x 1e6), so "set DRIVE 100; raw 117f1100"
 * says what the pedal actually computes. */
#define TEST_N 1024u
static float test_buf[TEST_N];

static float goertzel(unsigned k)                                /* magnitude of bin k over test_buf */
{
    float w = 2.0f * GP5_PI * (float)k / (float)TEST_N;
    float c = 2.0f * cosf(w), cw = cosf(w), s = sinf(w), s1 = 0.0f, s2 = 0.0f, re, im;
    unsigned i;
    for (i = 0; i < TEST_N; i++) {
        float s0 = test_buf[i] + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    re = s1 - s2 * cw;
    im = s2 * s;
    return powf(re * re + im * im, 0.5f) * (2.0f / (float)TEST_N);
}

static void put32(uint8_t *p, int32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static int self_test(void)
{
    uint8_t reply[4 + 20];
    unsigned i;
    const unsigned k0 = 5u;                                      /* 5 * 44100 / 1024 = 215.3 Hz */
    float in2 = 0.0f, out2 = 0.0f;

    chain_reset();                                               /* no reverb tail or delay from the audio path */
    /* run two windows' worth and measure the second: filters and the glides have settled by then */
    for (i = 0; i < 2u * TEST_N; i++) {
        float x = 0.25f * sinf(2.0f * GP5_PI * (float)k0 * (float)i / (float)TEST_N);
        float y = chain_sample(x);
        if (i >= TEST_N) {
            in2 += x * x;
            test_buf[i - TEST_N] = y;
            out2 += y * y;
        }
    }
    reply[0] = 0x11; reply[1] = 0x7F; reply[2] = 20; reply[3] = 0;
    put32(reply + 4, (int32_t)(powf(in2 / (float)TEST_N, 0.5f) * 1000000.0f));
    put32(reply + 8, (int32_t)(powf(out2 / (float)TEST_N, 0.5f) * 1000000.0f));
    put32(reply + 12, (int32_t)(goertzel(k0) * 1000000.0f));
    put32(reply + 16, (int32_t)(goertzel(2u * k0) * 1000000.0f));
    put32(reply + 20, (int32_t)(goertzel(3u * k0) * 1000000.0f));
    gp5_reply(reply, sizeof reply);
    return 1;
}

static int fw_command(uint32_t cmd, const uint8_t *payload, uint32_t n)
{
    (void)payload; (void)n;
    if (cmd == 0x7F11u) return self_test();                       /* the DSP's own measurement of the chain */
    return 0;                                                    /* the platform acknowledges unknown commands */
}
