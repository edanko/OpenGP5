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
#include "util.h"
#include "sine.h"
#include "drive.h"
#include "amp.h"
#include "cab.h"
#include "eq.h"
#include "mod.h"
#include "dly.h"
#include "rev.h"
#include "ns.h"
#include "pre.h"

#define SR            ((float)GP5_SAMPLE_RATE)
#define AMP_CLIP      0.9999f                  /* the chain works in -1 .. 1 and clips at the end */
#define AMP_SCALE     2147483008.0f            /* (1.0 * GP5_FULL_SCALE overflows int32, and the wrap is loud) */
#define SLEW_MS       8.0f                     /* settings glide over this long, so changes do not click */

/* ------------------------------------------------------------------------------------ small helpers */

/* ------------------------------------------------------------------------------------ EQ: the graphic equaliser */

static struct eq_state eq;
static unsigned eq_on = 1;
static unsigned eq_retune;

static void eq_setup(void)
{
    float db[EQ_BANDS];
    int m = (int)gp5_param(GP5_P_EQ_MODEL);
    unsigned i;
    if (m < 0) m = 0;
    if (m >= EQ_MODELS) m = EQ_MODELS - 1;
    for (i = 0; i < EQ_BANDS; i++)
        db[i] = ((float)gp5_param(GP5_P_EQ_B1 + i) - 50.0f) * 0.5f;      /* 0..100 reads -25..+25 dB */
    eq_configure(&eq, m, db, (float)gp5_param(GP5_P_EQ_VOL));
}

/* ------------------------------------------------------------------------------------ input: the gate and the PRE slot */

static struct gate_state gate;
static struct pre_state pre;
static float pitch_line[PITCH_WIN * 2u] GP5_LARGE;      /* the harmoniser's delay line */
static unsigned nr_on = 1, pre_on = 1;
static int pre_model = 3;
static unsigned nr_retune, pre_retune;

static void nr_setup(void)
{
    gate_configure(&gate, (float)gp5_param(GP5_P_NR_THRE), (float)gp5_param(GP5_P_NR_DECAY));
}

static void pre_setup(void)
{
    int m = (int)gp5_param(GP5_P_PRE_MODEL);
    if (m < 0) m = 0;
    if (m >= PRE_MODELS) m = PRE_MODELS - 1;
    pre_model = m;
    pre.pitch.buf = pitch_line;
    pre_configure(&pre, pre_model, (float)gp5_param(GP5_P_PRE_GAIN), (float)gp5_param(GP5_P_PRE_VOL),
                  (float)gp5_param(GP5_P_PRE_SUSTAIN), (float)gp5_param(GP5_P_PRE_ATTACK),
                  (float)gp5_param(GP5_P_PRE_CLIP), (float)gp5_param(GP5_P_PRE_BASS),
                  (float)gp5_param(GP5_P_PRE_TREBLE), (float)gp5_param(GP5_P_PRE_BRIGHT),
                  (float)gp5_param(GP5_P_PRE_PLUS3), (float)gp5_param(GP5_P_PRE_SENSE),
                  (float)gp5_param(GP5_P_PRE_RANGE), (float)gp5_param(GP5_P_PRE_Q),
                  (float)gp5_param(GP5_P_PRE_MIX), (unsigned)gp5_param(GP5_P_PRE_MODE),
                  (float)gp5_param(GP5_P_PRE_DEPTH), (float)gp5_param(GP5_P_PRE_RATE),
                  (float)gp5_param(GP5_P_PRE_LOW), (float)gp5_param(GP5_P_PRE_HIGH),
                  (float)gp5_param(GP5_P_PRE_UP), (float)gp5_param(GP5_P_PRE_DOWN),
                  (float)gp5_param(GP5_P_PRE_DET), (float)gp5_param(GP5_P_PRE_HVOL),
                  (float)gp5_param(GP5_P_PRE_LVOL), (float)gp5_param(GP5_P_PRE_DRY));
}

/* ------------------------------------------------------------------------------------ DST: the drive slot */

static struct drive_state drive;
static unsigned dst_on = 1;
static int dst_model = DRIVE_GREEN;

/* call when the model or the Tone knob changes: the model's filters and tone corner are precomputed */
static void drive_setup(void)
{
    int m = (int)gp5_param(GP5_P_DST_MODEL);
    if (m < 0) m = 0;
    if (m >= DRIVE_MODELS) m = DRIVE_MODELS - 1;
    dst_model = m;
    drive_configure(&drive, dst_model, (float)gp5_param(GP5_P_DST_TONE));
}

/* ------------------------------------------------------------------------------------ amp and cabinet */

static struct amp_state amp;
static unsigned amp_on = 1;
static int amp_model = 0;

/* A parameter write arrives from the link's handler, i.e. on top of the audio callback, and the filter
 * design is far more work than one block's deadline allows. The handler only stores the value and raises a
 * flag; the block boundary does the maths once, off the sample clock. The chain reads the stored values
 * instead of calling gp5_param() per sample. */
static unsigned dst_retune, amp_retune, cab_retune;
static float pv[GP5_NPARAMS];

static void params_cache(void)
{
    unsigned i;
    for (i = 0; i < GP5_NPARAMS; i++) pv[i] = (float)gp5_param(i);
}

/* the amp's tone stack and gains are precomputed; call when the model or a knob changes */
static void amp_setup(void)
{
    int m = (int)gp5_param(GP5_P_AMP_MODEL);
    if (m < 0) m = 0;
    if (m >= AMP_MODELS) m = AMP_MODELS - 1;
    amp_model = m;
    amp_configure(&amp, amp_model, (float)gp5_param(GP5_P_AMP_BASS), (float)gp5_param(GP5_P_AMP_MID),
                  (float)gp5_param(GP5_P_AMP_TREBLE), (float)gp5_param(GP5_P_AMP_PRES),
                  (float)gp5_param(GP5_P_AMP_BRIGHT));
}

static struct cab_state cab;
static unsigned cab_on = 1;
static int cab_model = 0;

/* the cabinet's filters are cheap, but a model change still gets designed off the sample clock */
static void cab_setup(void)
{
    int m = (int)gp5_param(GP5_P_CAB_MODEL);
    if (m < 0) m = 0;
    if (m >= CAB_MODELS) m = CAB_MODELS - 1;
    cab_model = m;
    cab_configure(&cab, cab_model, (float)gp5_param(GP5_P_CAB_VOL));
}

/* ------------------------------------------------------------------------------------ chorus */

static struct mod_state mod;
static unsigned mod_on = 1;
static int mod_model = 0;
static unsigned mod_retune;

/* the modulation slot's filters and timing are set from the knobs when one changes */
static void mod_setup(void)
{
    int m = (int)gp5_param(GP5_P_MOD_MODEL);
    if (m < 0) m = 0;
    if (m >= MOD_MODELS) m = MOD_MODELS - 1;
    mod_model = m;
    mod_configure(&mod, mod_model, (float)gp5_param(GP5_P_MOD_DEPTH), (float)gp5_param(GP5_P_MOD_RATE),
                  (float)gp5_param(GP5_P_MOD_TONE), (float)gp5_param(GP5_P_MOD_PDELAY),
                  (float)gp5_param(GP5_P_MOD_FBACK), (float)gp5_param(GP5_P_MOD_VOL),
                  (float)gp5_param(GP5_P_MOD_BIAS));
}

/* ------------------------------------------------------------------------------------ delay */

#define DL_BUF DLY_LINE

static int16_t dl_buf[DL_BUF] GP5_LARGE;
static unsigned dl_pos;
static struct dly_state dly;
static unsigned dly_on = 1;
static int dly_model = 0;
static unsigned dly_retune;

/* the echo model's own settings are all taken from the knobs when one changes */
static void dly_setup(void)
{
    int m = (int)gp5_param(GP5_P_DLY_MODEL);
    if (m < 0) m = 0;
    if (m >= DLY_MODELS) m = DLY_MODELS - 1;
    dly_model = m;
    dly_configure(&dly, dly_model, (float)gp5_param(GP5_P_DLY_MIX), (float)gp5_param(GP5_P_DLY_TIME),
                  (float)gp5_param(GP5_P_DLY_FB), (float)gp5_param(GP5_P_DLY_TONE),
                  (float)gp5_param(GP5_P_DLY_RMIX), (float)gp5_param(GP5_P_DLY_FREQ),
                  (float)gp5_param(GP5_P_DLY_SDEPTH), (float)gp5_param(GP5_P_DLY_SRATE),
                  (float)gp5_param(GP5_P_DLY_TRAIL));
}

/* ------------------------------------------------------------------------------------ RVB: the reverb slot */

#define RV_COMB_LINE RV_COMB_MAX
#define RV_AP_LINE   RV_AP_MAX
#define RV_PRE_LINE  RV_PRE_MAX

static int16_t rv_comb_buf[4][RV_COMB_LINE] GP5_LARGE;
static int16_t rv_ap_buf[2][RV_AP_LINE] GP5_LARGE;
static int16_t rv_pre_buf[RV_PRE_LINE] GP5_LARGE;
static struct rev_lines rv_lines = {
    { rv_comb_buf[0], rv_comb_buf[1], rv_comb_buf[2], rv_comb_buf[3] },
    { rv_ap_buf[0], rv_ap_buf[1] },
    rv_pre_buf,
};

static struct rev_state rv;
static struct ns_state ns;
static unsigned ns_on, ns_retune;

static void ns_setup(void)
{
    ns_configure(&ns, (float)gp5_param(GP5_P_NS_GAIN), (float)gp5_param(GP5_P_NS_VOL),
                 (float)gp5_param(GP5_P_NS_BASS), (float)gp5_param(GP5_P_NS_MID),
                 (float)gp5_param(GP5_P_NS_TREBLE));
}
static unsigned rvb_on = 1;
static int rvb_model = 0;
static unsigned rvb_retune;

static void rev_setup(void)
{
    int m = (int)gp5_param(GP5_P_RVB_MODEL);
    if (m < 0) m = 0;
    if (m >= RVB_MODELS) m = RVB_MODELS - 1;
    rvb_model = m;
    rev_configure(&rv, rvb_model, (float)gp5_param(GP5_P_RVB_MIX), (float)gp5_param(GP5_P_RVB_DECAY),
                  (float)gp5_param(GP5_P_RVB_DAMP), (float)gp5_param(GP5_P_RVB_PREDLY),
                  (float)gp5_param(GP5_P_RVB_MOD), (float)gp5_param(GP5_P_RVB_TRAIL));
}

/* ------------------------------------------------------------------------------------ settings */
static void set_rates(void)
{
    float sms = SLEW_MS * 0.001f * SR;                         /* samples in the glide */

    (void)sms;                                                 /* the slots keep their own settings */
}

/* ------------------------------------------------------------------------------------ platform entry points */

static void chain_reset(void)                                   /* clear every filter state and buffer */
{
    unsigned i;
    mod = (struct mod_state){ 0 };
    eq = (struct eq_state){ 0 };
    ns = (struct ns_state){ 0 };
    gate = (struct gate_state){ 0 };
    pre = (struct pre_state){ 0 };
    for (i = 0; i < PITCH_WIN * 2u; i++) pitch_line[i] = 0.0f;
    for (i = 0; i < DL_BUF; i++) dl_buf[i] = 0;
    dly = (struct dly_state){ 0 };
    for (i = 0; i < RV_COMB_LINE; i++) { rv_comb_buf[0][i] = rv_comb_buf[1][i] = 0; rv_comb_buf[2][i] = rv_comb_buf[3][i] = 0; }
    for (i = 0; i < RV_AP_LINE; i++) { rv_ap_buf[0][i] = rv_ap_buf[1][i] = 0; }
    for (i = 0; i < RV_PRE_LINE; i++) rv_pre_buf[i] = 0;
    rv = (struct rev_state){ 0 };
    drive = (struct drive_state){ 0 };
    amp = (struct amp_state){ 0 };
    cab = (struct cab_state){ 0 };
    dl_pos = 0;
}

static void fw_init(void)
{
    params_cache();
    chain_reset();
    dst_on = (unsigned)gp5_param(GP5_P_DST_ON);
    drive_setup();
    amp_setup();
    cab_setup();
    mod_setup();
    dly_setup();
    rev_setup();
    nr_setup();
    pre_setup();
    eq_setup();
    set_rates();
    dst_retune = amp_retune = cab_retune = mod_retune = dly_retune = rvb_retune = 0;
    nr_retune = pre_retune = eq_retune = ns_retune = 0;

}

static void fw_param(uint32_t id, int32_t value)
{
    if (id < GP5_NPARAMS) pv[id] = (float)value;
    if (id == GP5_P_AMP_ON) amp_on = (unsigned)gp5_param(GP5_P_AMP_ON);
    else if (id == GP5_P_AMP_MODEL || id == GP5_P_AMP_BASS || id == GP5_P_AMP_MID ||
             id == GP5_P_AMP_TREBLE || id == GP5_P_AMP_PRES || id == GP5_P_AMP_BRIGHT) amp_retune = 1;
    else set_rates();
    if (id == GP5_P_DST_ON) dst_on = (unsigned)gp5_param(GP5_P_DST_ON);
    else if (id == GP5_P_DST_MODEL || id == GP5_P_DST_TONE) dst_retune = 1;
    if (id == GP5_P_CAB_ON) cab_on = (unsigned)gp5_param(GP5_P_CAB_ON);
    else if (id == GP5_P_CAB_MODEL || id == GP5_P_CAB_VOL) cab_retune = 1;
    if (id == GP5_P_NR_ON) nr_on = (unsigned)gp5_param(GP5_P_NR_ON);
    else if (id == GP5_P_NR_THRE || id == GP5_P_NR_DECAY) nr_retune = 1;
    if (id == GP5_P_PRE_ON) pre_on = (unsigned)gp5_param(GP5_P_PRE_ON);
    else if (id >= GP5_P_PRE_MODEL && id <= GP5_P_PRE_DRY) pre_retune = 1;   /* every PRE knob re-derives its slot */
    if (id == GP5_P_RVB_ON) rvb_on = (unsigned)gp5_param(GP5_P_RVB_ON);
    else if (id == GP5_P_RVB_MODEL || id == GP5_P_RVB_MIX || id == GP5_P_RVB_DECAY ||
             id == GP5_P_RVB_DAMP || id == GP5_P_RVB_PREDLY || id == GP5_P_RVB_MOD ||
             id == GP5_P_RVB_TRAIL) rvb_retune = 1;
    if (id == GP5_P_NS_ON) ns_on = (unsigned)gp5_param(GP5_P_NS_ON);
    else if (id >= GP5_P_NS_MODEL && id <= GP5_P_NS_TREBLE) ns_retune = 1;
    if (id == GP5_P_EQ_ON) eq_on = (unsigned)gp5_param(GP5_P_EQ_ON);
    else if (id >= GP5_P_EQ_MODEL && id <= GP5_P_EQ_VOL) eq_retune = 1;
    if (id == GP5_P_DLY_ON) dly_on = (unsigned)gp5_param(GP5_P_DLY_ON);
    else if (id == GP5_P_DLY_MODEL || id == GP5_P_DLY_MIX || id == GP5_P_DLY_TIME ||
             id == GP5_P_DLY_FB || id == GP5_P_DLY_TONE || id == GP5_P_DLY_RMIX ||
             id == GP5_P_DLY_FREQ || id == GP5_P_DLY_SDEPTH || id == GP5_P_DLY_SRATE ||
             id == GP5_P_DLY_TRAIL) dly_retune = 1;
    if (id == GP5_P_MOD_ON) mod_on = (unsigned)gp5_param(GP5_P_MOD_ON);
    else if (id == GP5_P_MOD_MODEL || id == GP5_P_MOD_DEPTH || id == GP5_P_MOD_RATE ||
             id == GP5_P_MOD_TONE || id == GP5_P_MOD_PDELAY || id == GP5_P_MOD_FBACK ||
             id == GP5_P_MOD_VOL || id == GP5_P_MOD_BIAS) mod_retune = 1;
}

/* one sample through the whole chain (fw_process and the self-test below share it) */
/* One stage over the whole block, then the next stage: the same samples, in the same order, but each
 * stage's code runs 64 times in a row instead of ten different stages being interleaved per sample. That is
 * what the DSP's instruction cache wants - interleaved, ten stages do not fit and the chain costs three times
 * what the same work costs stage by stage (measured: 0.9 M cycles a block interleaved against 0.35 M this
 * way, on the same settings). */
static float blk[GP5_BLOCK];                  /* one block, processed a stage at a time */
static float blk_r[GP5_BLOCK];                /* the right channel: the delay and reverb fill it */
static int chain_stereo;                      /* 1 when something in the chain wrote blk_r */

/* One stage over the whole block. The switch is here, outside the sample loop: dispatching per sample cost
 * more than the small stages do (an EQ with every band at 0 dB still measured 24k cycles a block, most of it
 * the call and the branch). */
static void chain_block(unsigned stage, unsigned n)
{
    unsigned i;
    switch (stage) {
    case 0: if (nr_on) for (i = 0; i < n; i++) blk[i] = gate_sample(&gate, blk[i]); break;
    case 1: if (pre_on) for (i = 0; i < n; i++) blk[i] = pre_sample(&pre, pre_model, blk[i]); break;
    case 2: if (dst_on) for (i = 0; i < n; i++)
                blk[i] = drive_sample(&drive, dst_model, blk[i], pv[GP5_P_DST_GAIN], pv[GP5_P_DST_TONE],
                                      pv[GP5_P_DST_VOL], pv[GP5_P_DST_BLEND], pv[GP5_P_DST_BASS],
                                      pv[GP5_P_DST_TREBLE]);
            break;
    case 3: if (amp_on) for (i = 0; i < n; i++) blk[i] = amp_sample(&amp, amp_model, blk[i], pv[GP5_P_AMP_GAIN], pv[GP5_P_AMP_VOL]); break;
    case 4: if (cab_on) for (i = 0; i < n; i++) blk[i] = cab_sample(&cab, blk[i]); break;
    case 5: if (eq_on) for (i = 0; i < n; i++) blk[i] = eq_sample(&eq, blk[i]); break;
    case 6: if (mod_on) for (i = 0; i < n; i++) blk[i] = mod_sample(&mod, mod_model, blk[i]); break;
    /* These two are the ones that make a stereo image, so they write both channels. */
    case 7: if (dly_on) for (i = 0; i < n; i++) dly_sample(&dly, dly_model, blk[i], blk_r[i], dl_buf, &dl_pos, &blk[i], &blk_r[i]);
            if (dly_on) chain_stereo = 1;
            break;
    case 8: if (rvb_on) for (i = 0; i < n; i++) rev_sample(&rv, rvb_model, blk[i], blk_r[i], &rv_lines, &blk[i], &blk_r[i]);
            if (rvb_on) chain_stereo = 1;
            break;
    default: if (ns_on) for (i = 0; i < n; i++) blk[i] = ns_sample(&ns, blk[i]); break;
    }
}

static float live_in_pk, live_out_pk;         /* the live path's peak levels, for the self-test report */
static unsigned live_blocks;
static float in_dc_x, in_dc_y;
/* The drive and amp stages must not see sub-bass: distorted low end is what makes a patch
 * sound muddy and eats headroom. Two one-poles at about 95 Hz, ahead of both. */
static float in_hp1, in_hp2;
#define IN_HP_K 0.01345f                  /* 1 - exp(-2*pi*95/44100) */                /* the converter offset blocker's state */

/* The chain times itself: the audio blocks and the blocks that re-derive a slot are counted apart, because
 * the platform's worst-block counter mixes the two. */
#define GP5_LOAD_BUDGET 278000u
static uint32_t load_audio_max, load_retune_max, load_over, load_blocks, load_sum, load_retune_n;

/* One sample through the whole chain, for the self-test and the test tools. The audio path does not use it:
 * it runs each stage over the block (see fw_process). The result is the same - same functions, same order. */
static float chain_sample(float x)
{
    blk[0] = x;
    chain_block(0u, 1u); chain_block(1u, 1u); chain_block(2u, 1u); chain_block(3u, 1u); chain_block(4u, 1u);
    chain_block(5u, 1u); chain_block(6u, 1u); chain_block(7u, 1u); chain_block(8u, 1u); chain_block(9u, 1u);
    return blk[0];
}

static void fw_process(const int32_t *in, int32_t *out_left, int32_t *out_right)
{
    unsigned i;
    const uint32_t load_t0 = GP5_CYCLE_COUNT();
    const unsigned load_retune = dst_retune || amp_retune || cab_retune || mod_retune || dly_retune ||
                                 rvb_retune || nr_retune || pre_retune || eq_retune || ns_retune;

    if (dst_retune) { drive_setup(); dst_retune = 0; }            /* off the sample clock, once per change */
    if (amp_retune) { amp_setup(); amp_retune = 0; }
    if (cab_retune) { cab_setup(); cab_retune = 0; }
    if (mod_retune) { mod_setup(); mod_retune = 0; }
    if (eq_retune) { eq_setup(); eq_retune = 0; }
    if (ns_retune) { ns_setup(); ns_retune = 0; }
    if (dly_retune) { dly_setup(); dly_retune = 0; }
    if (rvb_retune) { rev_setup(); rvb_retune = 0; }
    if (nr_retune) { nr_setup(); nr_retune = 0; }
    if (pre_retune) { pre_setup(); pre_retune = 0; }
    for (i = 0; i < GP5_BLOCK; i++) {
        float x = (float)in[i] / GP5_FULL_SCALE;
        float dc = x - in_dc_x + 0.995f * in_dc_y;
        in_dc_x = x;
        in_dc_y = dc;
        /* An inaudible alternating dither at -240 dB keeps the filters' states out of the denormal range:
         * a denormal operation traps on this core and costs a hundred cycles, and one drive model whose
         * tone control sits at 500 Hz (so its low-pass state decays slowly) measured 417k cycles a block
         * against 34k for the same code with a wide-open tone. */
        if (dst_on || amp_on) {                            /* only when something distorts */
            in_hp1 += IN_HP_K * (dc - in_hp1);
            dc -= in_hp1;
            in_hp2 += IN_HP_K * (dc - in_hp2);
            dc -= in_hp2;
        }
        blk[i] = dc + ((i & 1u) ? -1.0e-12f : 1.0e-12f);
    }
    {   /* the stages this block actually runs, so a bypassed slot costs nothing and no stage is tested per sample */
        unsigned act[10], n = 0, k;
        chain_stereo = 0;
        for (k = 0; k < GP5_BLOCK; k++) blk_r[k] = blk[k];   /* until something makes it different */
        if (nr_on) act[n++] = 0u;
        if (pre_on) act[n++] = 1u;
        if (dst_on) act[n++] = 2u;
        if (amp_on) act[n++] = 3u;
        if (cab_on) act[n++] = 4u;
        if (eq_on) act[n++] = 5u;
        if (mod_on) act[n++] = 6u;
        if (dly_on) act[n++] = 7u;
        if (rvb_on) act[n++] = 8u;
        if (ns_on) act[n++] = 9u;
        for (k = 0; k < n; k++) chain_block(act[k], GP5_BLOCK);
    }
    for (i = 0; i < GP5_BLOCK; i++) {
        float x = blk[i];
        float y = clampi(x, -AMP_CLIP, AMP_CLIP);
        float a = fabsf(x);
        live_in_pk = a > live_in_pk ? a : live_in_pk * 0.9995f;
        a = fabsf(y);
        live_out_pk = a > live_out_pk ? a : live_out_pk * 0.9995f;
        out_left[i] = (int32_t)(y * AMP_SCALE);
        /* Only a block that actually produced a second channel makes the output stereo; everything else
         * stays dual mono, as it was. */
        {
            float r = chain_stereo ? clampi(blk_r[i], -AMP_CLIP, AMP_CLIP) : y;
            out_right[i] = (int32_t)(r * AMP_SCALE);
        }
    }
    live_blocks++;
    {
        const uint32_t dt = GP5_CYCLE_COUNT() - load_t0;
        if (load_retune) { if (dt > load_retune_max) load_retune_max = dt; load_retune_n++; }
        else { if (dt > load_audio_max) load_audio_max = dt; if (dt > GP5_LOAD_BUDGET) load_over++; load_sum += dt; }
        load_blocks++;
    }
}

/* ---- self-test (link command 0x7F11): the DSP's own measurement of the chain, no audio hardware needed ----
 * A 1 ksample tone goes through chain_sample() with the current settings; the reply carries input and output
 * rms, the fundamental, and the live audio path's input and output peaks (all x 1e6): the last two are what
 * tell the pedal's real audio apart from a synthetic tone when they disagree. */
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

    /* the self-test runs the chain as it is configured now: take every slot's settings from the
     * parameters first, so a measurement never reports a slot that was set up before the last change */
    dst_retune = amp_retune = cab_retune = mod_retune = dly_retune = rvb_retune = nr_retune = pre_retune = 1;
    drive_setup(); amp_setup(); cab_setup(); mod_setup(); dly_setup(); rev_setup(); nr_setup(); pre_setup();
    dst_retune = amp_retune = cab_retune = mod_retune = dly_retune = rvb_retune = nr_retune = pre_retune = 0;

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
    put32(reply + 16, (int32_t)(live_in_pk * 1000000.0f));      /* what the live audio path is carrying */
    put32(reply + 20, (int32_t)(live_out_pk * 1000000.0f));
    gp5_reply(reply, sizeof reply);
    return 1;
}

/* ---- the hardware probe -------------------------------------------------------------------------
 * The coprocessor at 0x28000000 is not documented anywhere: the vendor's modules write coefficient
 * blocks into it and the audio maths happens there, but what it computes and where its samples come
 * from are unknown. Probing it from the processor that shares its bus is how those answers are found,
 * so these two commands exist: 0x7F41 writes a word, 0x7F40 reads words back. They are a diagnostic,
 * not part of the signal path.
 *   0x7F40  [cmd][len][addr u32][count u8]        -> [cmd][len][ok u8][count words]
 *   0x7F41  [cmd][len][addr u32][value u32]       -> ack
 */
static uint32_t probe_u32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

static int fw_command(uint32_t cmd, const uint8_t *payload, uint32_t n)
{
    (void)payload; (void)n;
    if (cmd == 0x7F11u) return self_test();                       /* the DSP's own measurement of the chain */
    if (cmd == 0x7F41u && n >= 12u) {                             /* write one word of the bus */
        volatile uint32_t *a = (volatile uint32_t *)(uintptr_t)probe_u32(payload + 4);
        *a = probe_u32(payload + 8);
        return 1;
    }
    if (cmd == 0x7F40u && n >= 9u) {                              /* read words back */
        uint8_t r[4 + 1 + 16 * 4];
        uint32_t addr = probe_u32(payload + 4);
        unsigned cnt = payload[8], i;
        if (cnt > 16u) cnt = 16u;
        r[0] = (uint8_t)cmd; r[1] = (uint8_t)(cmd >> 8);
        r[2] = (uint8_t)(1u + cnt * 4u); r[3] = 0u;
        r[4] = 1u;
        for (i = 0; i < cnt; i++) {
            uint32_t v = *(volatile uint32_t *)(uintptr_t)(addr + 4u * i);
            r[5u + 4u * i] = (uint8_t)v; r[6u + 4u * i] = (uint8_t)(v >> 8);
            r[7u + 4u * i] = (uint8_t)(v >> 16); r[8u + 4u * i] = (uint8_t)(v >> 24);
        }
        gp5_reply(r, 5u + cnt * 4u);
        return 1;
    }
    return 0;                                                    /* the platform acknowledges unknown commands */
}
