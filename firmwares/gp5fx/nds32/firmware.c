/* GP-5 FX, control half: the screen, the controls and the Valeton app's parameter writes
 * (OpenGP5 1.0: platform/nds32/gp5_firmware.h).
 *
 *   turn PARA      pick a row (gain, tone, VOL, drive on/off, delay mix, reverb mix)
 *   click PARA     adjust the row picked (turn to change, click again when done)
 *   hold PARA      save the sound into the preset shown
 *   foot switch    drive on / off (LED mint / dim red)
 *   volume knob    output level (the platform's default)
 *   MIDI           controller 20 + k sets parameter k of params.h over its whole range
 *   Valeton app    its patch-block parameter writes are mapped in fw_app_param() below
 */
#include "gp5_firmware.h"
#include "gp5_params.h"
#include "gp5_ui.h"
#include "dsp_link.h"
#include "fonts/sans_16.h"
#include "effect_maps.h"

static int apply_app_param(unsigned block, unsigned param, float value);

/* ---- the screen ----
 * Three lines at a time (the panel is four rows of 20 pixels; a 16-pixel face in a 26-pixel row is what fits
 * three of comfortably). A menu of the ten blocks comes first, and each block opens its own page whose order is
 * the one the app uses: whether it is on, which model is in it, then that model's own knobs. A hold on the knob
 * goes back out to the menu; at the menu it saves the preset, as it always did. */
#define MENU_BASE 0x80u
#define BLOCKS    10u

static const uint8_t gate_rows[] = { GP5_P_NR_ON, GP5_P_NR_THRE, GP5_P_NR_DECAY };
static const uint8_t pre_rows[] = {
    GP5_P_PRE_ON, GP5_P_PRE_MODEL, GP5_P_PRE_GAIN, GP5_P_PRE_VOL, GP5_P_PRE_MIX, GP5_P_PRE_BASS,
    GP5_P_PRE_TREBLE, GP5_P_PRE_SUSTAIN, GP5_P_PRE_ATTACK, GP5_P_PRE_CLIP, GP5_P_PRE_BRIGHT, GP5_P_PRE_PLUS3,
    GP5_P_PRE_SENSE, GP5_P_PRE_RANGE, GP5_P_PRE_Q, GP5_P_PRE_MODE, GP5_P_PRE_DEPTH, GP5_P_PRE_RATE,
    GP5_P_PRE_LOW, GP5_P_PRE_HIGH, GP5_P_PRE_UP, GP5_P_PRE_DOWN, GP5_P_PRE_DET, GP5_P_PRE_HVOL,
    GP5_P_PRE_LVOL, GP5_P_PRE_DRY,
};
static const uint8_t drive_rows[] = {
    GP5_P_DST_ON, GP5_P_DST_MODEL, GP5_P_DST_GAIN, GP5_P_DST_TONE, GP5_P_DST_VOL, GP5_P_DST_BLEND,
    GP5_P_DST_BASS, GP5_P_DST_TREBLE,
};
static const uint8_t amp_rows[] = {
    GP5_P_AMP_ON, GP5_P_AMP_MODEL, GP5_P_AMP_GAIN, GP5_P_AMP_BASS, GP5_P_AMP_MID, GP5_P_AMP_TREBLE,
    GP5_P_AMP_PRES, GP5_P_AMP_BRIGHT, GP5_P_AMP_VOL,
};
static const uint8_t cab_rows[] = { GP5_P_CAB_ON, GP5_P_CAB_MODEL, GP5_P_CAB_VOL };
static const uint8_t eq_rows[] = {
    GP5_P_EQ_ON, GP5_P_EQ_MODEL, GP5_P_EQ_B1, GP5_P_EQ_B2, GP5_P_EQ_B3, GP5_P_EQ_B4, GP5_P_EQ_B5, GP5_P_EQ_VOL,
};
static const uint8_t mod_rows[] = {
    GP5_P_MOD_ON, GP5_P_MOD_MODEL, GP5_P_MOD_DEPTH, GP5_P_MOD_RATE, GP5_P_MOD_TONE, GP5_P_MOD_PDELAY,
    GP5_P_MOD_FBACK, GP5_P_MOD_VOL, GP5_P_MOD_BIAS,
};
static const uint8_t dly_rows[] = {
    GP5_P_DLY_ON, GP5_P_DLY_MODEL, GP5_P_DLY_TIME, GP5_P_DLY_FB, GP5_P_DLY_MIX, GP5_P_DLY_TONE,
    GP5_P_DLY_RMIX, GP5_P_DLY_FREQ, GP5_P_DLY_SDEPTH, GP5_P_DLY_SRATE, GP5_P_DLY_TRAIL,
};
static const uint8_t rvb_rows[] = {
    GP5_P_RVB_ON, GP5_P_RVB_MODEL, GP5_P_RVB_MIX, GP5_P_RVB_DECAY, GP5_P_RVB_DAMP, GP5_P_RVB_PREDLY,
    GP5_P_RVB_MOD, GP5_P_RVB_TRAIL,
};
static const uint8_t ns_rows[] = {
    GP5_P_NS_ON, GP5_P_NS_MODEL, GP5_P_NS_GAIN, GP5_P_NS_VOL, GP5_P_NS_BASS, GP5_P_NS_MID, GP5_P_NS_TREBLE,
};

#define BLOCK(nm, r) { nm, r, (unsigned)(sizeof r / sizeof r[0]) }
static const struct { const char *name; const uint8_t *rows; unsigned n; } blocks[BLOCKS] = {
    BLOCK("Noise Gate", gate_rows), BLOCK("Pre", pre_rows), BLOCK("Drive", drive_rows),
    BLOCK("Amp", amp_rows), BLOCK("Cabinet", cab_rows), BLOCK("EQ", eq_rows),
    BLOCK("Mod", mod_rows), BLOCK("Delay", dly_rows), BLOCK("Reverb", rvb_rows),
    BLOCK("Tone Catch", ns_rows),
};

static const uint8_t menu_rows[] = {
    MENU_BASE + 0u, MENU_BASE + 1u, MENU_BASE + 2u, MENU_BASE + 3u, MENU_BASE + 4u,
    MENU_BASE + 5u, MENU_BASE + 6u, MENU_BASE + 7u, MENU_BASE + 8u, MENU_BASE + 9u,
    GP5_UI_PRESETS,
};
static gp5_ui_page_t page = { .rows = menu_rows, .n = (unsigned)(sizeof menu_rows / sizeof menu_rows[0]),
                              .font = &gp5_font_sans_16, .row_h = 26, .upper = 1 };
static unsigned level;                     /* 0: the block menu; n: inside block n - 1 */

static void page_switch(const uint8_t *rows, unsigned n)
{
    page.rows = rows;
    page.n = n;
    page.cursor = page.top = page.adjusting = 0;
    page.ready = 0;                        /* work the layout out again for the new row list */
}

static void show_menu(void) { level = 0; page_switch(menu_rows, (unsigned)(sizeof menu_rows / sizeof menu_rows[0])); }

/* the block names, for the menu rows the page hands back to us */
unsigned fw_row_text(unsigned row, char *out)
{
    unsigned k = row - MENU_BASE, n = 0;
    if (k >= BLOCKS) return 0;
    while (blocks[k].name[n] && n < 15u) { out[n] = blocks[k].name[n]; n++; }
    out[n] = 0;
    return n;
}

void fw_row_pick(unsigned row)
{
    unsigned k = row - MENU_BASE;
    if (k >= BLOCKS) return;
    level = k + 1u;
    page_switch(blocks[k].rows, blocks[k].n);
}

static void show_on(void)
{
    gp5_led(gp5_param(GP5_P_DST_ON) ? GP5_LED_ON : GP5_LED_BYPASS);
    page.faded = !gp5_param(GP5_P_DST_ON);
}

void fw_init(void) { show_menu(); show_on(); }
void fw_foot_down(void) { gp5_param_set(GP5_P_DST_ON, !gp5_param(GP5_P_DST_ON)); show_on(); }
void fw_param_changed(unsigned id) { if (id == GP5_P_DST_ON) show_on(); }
void fw_para_turn(int d) { gp5_ui_page_turn(&page, d); }
void fw_para_click(void) { gp5_ui_page_click(&page); }
void fw_para_hold(void)
{
    char m[12] = "Saved P";
    if (level) { show_menu(); return; }               /* inside a block: a hold backs out to the menu */
    unsigned n = gp5_ui_page_preset(&page);
    if (!gp5_preset_save(n)) return;
    m[7] = (char)('1' + n);
    gp5_ui_page_message(&page, m, 1500);
}

/* MIDI, on any channel: controller 20 + k sets parameter k of params.h over its whole range */
void fw_midi(const uint8_t *m, unsigned n)
{
    unsigned st = m[0] & 0xF0u;
    if (st == 0xC0u && n >= 2u) {
        if (m[1] < gp5_preset_count() && gp5_preset_load(m[1])) page.preset_pick = m[1];
    } else if (st == 0xB0u && n >= 3u && m[1] >= 20u && m[1] < 20u + GP5_NPARAMS) {
        unsigned id = m[1] - 20u;
        const gp5_param_desc_t *d = &gp5_param_table[id];
        if (d->flags & GP5_P_READONLY) return;
        gp5_param_set(id, d->min + ((int32_t)m[2] * (d->max - d->min) + 63) / 127);
        if (id == GP5_P_DST_ON) show_on();
    }
}

int fw_draw(int force) { return gp5_ui_page_draw(&page, force); }

/* the model names, from the catalogue (effect_maps.h), so the screen says "Rat", not "6" */
static const char *const *model_names(unsigned id, int *count)
{
    switch (id) {
    case GP5_P_DST_MODEL: *count = DST_MODELS; return dst_names;
    case GP5_P_AMP_MODEL: *count = AMP_MODELS; return amp_names;
    case GP5_P_CAB_MODEL: *count = CAB_MODELS; return cab_names;
    case GP5_P_MOD_MODEL: *count = MOD_MODELS; return mod_names;
    case GP5_P_DLY_MODEL: *count = DLY_MODELS; return dly_names;
    case GP5_P_RVB_MODEL: *count = RVB_MODELS; return rvb_names;
    case GP5_P_PRE_MODEL: *count = PRE_MODELS; return pre_names;
    case GP5_P_EQ_MODEL: *count = EQ_MODELS; return eq_names;
    case GP5_P_NS_MODEL: *count = NS_MODELS; return ns_names;
    default: *count = 0; return 0;
    }
}

int fw_param_text(unsigned id, int32_t v, char *t)
{
    unsigned n = 0;
    int count;
    const char *const *names = model_names(id, &count);

    if (names != 0) {                                         /* a model row: its name */
        const char *s = names[v < 0 ? 0 : v >= count ? count - 1 : v];
        while (*s && n < 15u) t[n++] = *s++;
        t[n] = 0;
        return 1;
    }
    if (id != GP5_P_MOD_RATE && id != GP5_P_PRE_RATE) return 0;   /* "5.00 Hz" for a rate */
    if (v >= 1000) t[n++] = (char)('0' + v / 1000);
    t[n++] = (char)('0' + v / 100 % 10); t[n++] = '.';
    t[n++] = (char)('0' + v / 10 % 10); t[n++] = (char)('0' + v % 10);
    t[n++] = ' '; t[n++] = 'H'; t[n++] = 'z'; t[n] = 0;
    return 1;
}

/* --------------------------------------------------------------------------------- the Valeton app
 *
 * The app writes its patch one block at a time: a block index, a parameter index inside that block, and
 * a float. The pedal's preset record has one block per chain slot, in the catalogue's order
 * (docs/valeton-effect-catalogue.md): 0 gate, 1 pre, 2 drive, 3 amp, 4 cab, 5 eq, 6 mod, 7 delay, 8 reverb.
 * Which of the slot's knobs each index means depends on the model, so the drive slot is mapped per model
 * from the catalogue's own parameter order.
 */
static int32_t scaled(float value, int32_t lo, int32_t hi)
{
    int32_t v = (int32_t)(value + (value < 0.0f ? -0.5f : 0.5f));
    return v < lo ? lo : v > hi ? hi : v;
}

/* the effect id the app sent for a block -> our model index, or -1 when the id is not in that slot */
static int model_of(const uint32_t *ids, int count, uint32_t id)
{
    int i;
    for (i = 0; i < count; i++)
        if (ids[i] == id) return i;
    return -1;
}

/* The app picked an effect for a block (command 0x47). Blocks 2, 3 and 4 are the drive, amp and cab
 * slots; their effect ids are the catalogue's, so the model index is a table lookup. */
/* The User IR slots: the response is a file ("ir0" .. "ir19") whose contents are float32 taps, and it goes to
 * the DSP a few taps at a time because a link command carries sixteen bytes of arguments. */
#define GP5_FX_FILES 0x58355047u                    /* "GP5X", the tag this firmware's files carry */
static const uint8_t cab_ir_none[1] = { 0xFFu };

static int cab_user_ir_load(unsigned slot)
{
    char name[8];
    const uint8_t *file;
    uint32_t len, taps, i;
    uint8_t frame[2 + 2 + 3 + 12];                  /* cmd, length, slot, offset, count, taps */
    uint8_t reply[4];
    unsigned k, n = 0;
    uint8_t status;

    name[n++] = 'i'; name[n++] = 'r';
    if (slot >= 10u) name[n++] = (char)('0' + slot / 10u);
    name[n++] = (char)('0' + slot % 10u);
    name[n] = 0;
    file = gp5_file(GP5_FX_FILES, name, &len);
    if (!file || len < 4u) return 0;
    taps = len / 4u;
    if (taps > 64u) taps = 64u;                     /* what the cabinet slot convolves */
    /* The taps go over in chunks of three: a link frame carries a few bytes, and this path can carry a
     * little more than the argument-only one. The DSP answers each command, so a lost frame is retried. */
    for (i = 0; i < taps; i += 3u) {
        unsigned cnt = taps - i < 3u ? taps - i : 3u;
        unsigned tries;
        frame[0] = 0x30u; frame[1] = 0x7Fu;
        frame[2] = (uint8_t)(3u + 4u * cnt); frame[3] = 0u;
        frame[4] = (uint8_t)slot; frame[5] = (uint8_t)i; frame[6] = (uint8_t)cnt;
        for (k = 0; k < 4u * cnt; k++) frame[7 + k] = file[4u * i + k];
        for (tries = 0; tries < 4u; tries++) {
            unsigned got = dsp_link_raw(frame, 7u + 4u * cnt, reply, sizeof reply, 20u, &status);
            if (got || status) break;                                  /* the DSP acked it */
        }
        {   /* the link needs a moment between frames: back-to-back raw frames lose their answer */
            uint32_t until = gp5_ms() + 2u;
            while ((int32_t)(gp5_ms() - until) < 0) {}
        }
    }
    frame[0] = 0x31u; frame[1] = 0x7Fu; frame[2] = 1u; frame[3] = 0u; frame[4] = (uint8_t)slot;
    for (k = 0; k < 4u; k++) {
        unsigned got = dsp_link_raw(frame, 5u, reply, sizeof reply, 20u, &status);
        if (got || status) break;
    }
    return 1;
}

int fw_app_effect(unsigned block, uint32_t effect_id)
{
    int m;
    switch (block) {
    case 0:
        if (model_of(nr_fxid, NR_MODELS, effect_id) != 0) return 0;
        gp5_param_set(GP5_P_NR_ON, 1);
        gp5_app_patch_effect(0u, effect_id);
        return 1;
    case 1: {
        int m1 = model_of(pre_fxid, PRE_MODELS, effect_id);
        if (m1 < 0) return 0;
        gp5_param_set(GP5_P_PRE_MODEL, m1);
        gp5_app_patch_effect(1u, effect_id);
        return 1;
    }
    case 2:
        m = model_of(dst_fxid, DST_MODELS, effect_id);
        if (m < 0) return 0;
        gp5_param_set(GP5_P_DST_MODEL, m);
        gp5_app_patch_effect(0u, effect_id);
        return 1;
    case 3:
        m = model_of(amp_fxid, AMP_MODELS, effect_id);
        if (m < 0) return 0;
        gp5_param_set(GP5_P_AMP_MODEL, m);
        gp5_app_patch_effect(1u, effect_id);
        return 1;
    case 4:
        if ((effect_id >> 20) == 0xA1u) {           /* one of the twenty User IR slots */
            if (!cab_user_ir_load(effect_id & 0xFFu)) return 0;   /* no response on the pedal: keep what plays */
            gp5_app_patch_effect(2u, effect_id);
            return 1;
        }
        m = model_of(cab_fxid, CAB_MODELS, effect_id);
        if (m < 0 || m >= CAB_MODELS) return 0;
        gp5_param_set(GP5_P_CAB_MODEL, m);
        dsp_link_send(0x7F31u, cab_ir_none, 1);     /* back to the models: drop the user response */
        gp5_app_patch_effect(2u, effect_id);
        return 1;
    case 5:
        m = model_of(eq_fxid, EQ_MODELS, effect_id);
        if (m < 0) return 0;
        gp5_param_set(GP5_P_EQ_MODEL, m);
        gp5_app_patch_effect(3u, effect_id);
        return 1;
    case 6:
        m = model_of(mod_fxid, MOD_MODELS, effect_id);
        if (m < 0) return 0;
        gp5_param_set(GP5_P_MOD_MODEL, m);
        gp5_app_patch_effect(4u, effect_id);
        return 1;
    case 7:
        m = model_of(dly_fxid, DLY_MODELS, effect_id);
        if (m < 0) return 0;
        gp5_param_set(GP5_P_DLY_MODEL, m);
        gp5_app_patch_effect(5u, effect_id);
        return 1;
    case 9:
        m = model_of(ns_fxid, NS_MODELS, effect_id);
        if (m < 0) return 0;
        gp5_param_set(GP5_P_NS_MODEL, m);
        gp5_app_patch_effect(7u, effect_id);
        return 1;
    case 8:
        m = model_of(rvb_fxid, RVB_MODELS, effect_id);
        if (m < 0) return 0;
        gp5_param_set(GP5_P_RVB_MODEL, m);
        gp5_app_patch_effect(6u, effect_id);
        return 1;
    default:
        return 0;
    }
}

int fw_app_param(unsigned block, unsigned param, float value)
{
    return apply_app_param(block, param, value);
}

/* ---- the app's whole-patch write (command 0x41) ----------------------------------------------------------
 * The record is 458 bytes: eight effect ids as little-endian u32 from offset 96, then ten blocks of eight
 * float32 parameters from offset 132 (32 bytes per block, four per parameter). The slot order of the ids is
 * the chain's - drive, amp, cabinet, eq, mod, delay, reverb, tone catch - and the parameter blocks are the
 * app's own block numbers, the same ones its single-parameter writes use. */
static uint32_t rec_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static float rec_f32(const uint8_t *p)
{
    union { uint32_t u; float f; } v;
    v.u = rec_u32(p);
    return v.f;
}

int fw_app_patch_record(const uint8_t *rec, unsigned len)
{
    static const uint8_t block_of_slot[8] = { 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u };   /* dst, amp, cab, eq, mod, dly, rvb, tone catch */
    unsigned k, p;

    if (rec == 0 || len < 132u + 320u) return 0;
    for (k = 0; k < 8u; k++) {
        uint32_t id = rec_u32(rec + 96u + 4u * k);
        if (id != 0u) (void)fw_app_effect(block_of_slot[k], id);   /* the tone-catch slot has no model here */
    }
    for (k = 0; k < 10u; k++)                                      /* the models are set first: the maps depend on them */
        for (p = 0; p < 8u; p++)
            (void)apply_app_param(k, p, rec_f32(rec + 132u + 32u * k + 4u * p));
    return 1;
}

/* The app switched a block on or off (command 0x49): the drive, amp and cabinet blocks have that switch. */
int fw_app_block_on(unsigned block, unsigned on)
{
    switch (block) {
    case 0: gp5_param_set(GP5_P_NR_ON, on ? 1 : 0); return 1;
    case 1: gp5_param_set(GP5_P_PRE_ON, on ? 1 : 0); return 1;
    case 2: gp5_param_set(GP5_P_DST_ON, on ? 1 : 0); return 1;
    case 3: gp5_param_set(GP5_P_AMP_ON, on ? 1 : 0); return 1;
    case 4: gp5_param_set(GP5_P_CAB_ON, on ? 1 : 0); return 1;
    case 9: gp5_param_set(GP5_P_NS_ON, on ? 1 : 0); return 1;
    case 5: gp5_param_set(GP5_P_EQ_ON, on ? 1 : 0); return 1;
    case 6: gp5_param_set(GP5_P_MOD_ON, on ? 1 : 0); return 1;
    case 7: gp5_param_set(GP5_P_DLY_ON, on ? 1 : 0); return 1;
    case 8: gp5_param_set(GP5_P_RVB_ON, on ? 1 : 0); return 1;
    default: return 0;
    }
}

/* The app picked a preset (command 0x43): load it, so the sound changes the way the app's grid shows. */
int fw_app_patch(unsigned number)
{
    return gp5_preset_load(number) ? 1 : 0;
}

/* The app asked for a save (command 0x46): store the current sound in that patch slot, the same way the
 * pedal's own hold-PARA save does. */
int fw_app_store(unsigned slot)
{
    return gp5_preset_save(slot) ? 1 : 0;
}

static int apply_app_param(unsigned block, unsigned param, float value)
{
    switch (block) {
    case 0:                                                   /* NR: the gate's own threshold */
        if (param == 0u) { gp5_param_set(GP5_P_NR_THRE, scaled(value, 0, 100)); return 1; }
        return 0;
    case 1: {                                                 /* PRE: the input slot, per model */
        int model = (int)gp5_param(GP5_P_PRE_MODEL);
        int id;
        if (model < 0 || model >= PRE_MODELS || param >= 8u) return 0;
        id = pre_app_map[model][param];
        if (id < 0) return 0;
        if (id == GP5_P_PRE_RATE) gp5_param_set((unsigned)id, scaled(value * 100.0f, 10, 1000));
        else if (id == GP5_P_PRE_BRIGHT || id == GP5_P_PRE_PLUS3 || id == GP5_P_PRE_MODE)
            gp5_param_set((unsigned)id, scaled(value, 0, 1));
        else if (id == GP5_P_PRE_UP) gp5_param_set((unsigned)id, scaled(value, 0, 24));
        else if (id == GP5_P_PRE_DOWN) gp5_param_set((unsigned)id, scaled(-value, 0, 24));   /* the app sends 0..-24 */
        else if (id == GP5_P_PRE_DET) gp5_param_set((unsigned)id, scaled(value < 0.0f ? -value : value, 0, 50));
        else gp5_param_set((unsigned)id, scaled(value, 0, 100));
        return 1;
    }
    case 2: {                                                 /* DST: the drive slot, per model */
        int model = (int)gp5_param(GP5_P_DST_MODEL);
        int id;
        if (model < 0 || model >= DST_MODELS || param >= 6u) return 0;
        id = dst_app_map[model][param];
        if (id < 0) return 0;
        gp5_param_set((unsigned)id, scaled(value, 0, 100));
        return 1;
    }
    case 3: {                                                 /* AMP: the amp slot, per model */
        int model = (int)gp5_param(GP5_P_AMP_MODEL);
        int id;
        if (model < 0 || model >= AMP_MODELS || param >= 8u) return 0;
        id = amp_app_map[model][param];
        if (id < 0) return 0;
        gp5_param_set((unsigned)id, scaled(value, 0, 100));
        return 1;
    }
    case 4:                                                   /* CAB: the cabinet's volume */
        if (param == 0u) { gp5_param_set(GP5_P_CAB_VOL, scaled(value, 0, 100)); return 1; }
        return 0;
    case 5: {                                                 /* EQ: the graphic equaliser, per model */
        int model = (int)gp5_param(GP5_P_EQ_MODEL);
        int id;
        if (model < 0 || model >= EQ_MODELS || param >= 8u) return 0;
        id = eq_app_map[model][param];
        if (id < 0) return 0;
        if (id == GP5_P_EQ_VOL) gp5_param_set((unsigned)id, scaled(value, 0, 100));
        else gp5_param_set((unsigned)id, scaled(value + 50.0f, 0, 100));   /* the app sends -50..+50 dB */
        return 1;
    }
    case 6: {                                                 /* MOD: the modulation slot, per model */
        int model = (int)gp5_param(GP5_P_MOD_MODEL);
        int id;
        if (model < 0 || model >= MOD_MODELS || param >= 8u) return 0;
        id = mod_app_map[model][param];
        if (id < 0) return 0;
        /* the Rate knob travels in Hz on the wire (0.10..10.00); the firmware keeps it as Hz x 100 */
        if (id == GP5_P_MOD_RATE) gp5_param_set((unsigned)id, scaled(value * 100.0f, 10, 1000));
        else gp5_param_set((unsigned)id, scaled(value, 0, 100));
        return 1;
    }
    case 7: {                                                 /* DLY: the echo slot, per model */
        int model = (int)gp5_param(GP5_P_DLY_MODEL);
        int id;
        if (model < 0 || model >= DLY_MODELS || param >= 8u) return 0;
        id = dly_app_map[model][param];
        if (id < 0) return 0;
        if (id == GP5_P_DLY_TIME) gp5_param_set((unsigned)id, scaled(value, 20, 700));
        else if (id == GP5_P_DLY_TRAIL) gp5_param_set((unsigned)id, scaled(value, 0, 1));
        else gp5_param_set((unsigned)id, scaled(value, 0, 100));
        return 1;
    }
    case 8: {                                                 /* RVB: the reverb slot, per model */
        int model = (int)gp5_param(GP5_P_RVB_MODEL);
        int id;
        if (model < 0 || model >= RVB_MODELS || param >= 8u) return 0;
        id = rvb_app_map[model][param];
        if (id < 0) return 0;
        if (id == GP5_P_RVB_TRAIL) gp5_param_set((unsigned)id, scaled(value, 0, 1));
        else gp5_param_set((unsigned)id, scaled(value, 0, 100));
        return 1;
    }
    case 9: {                                                 /* N->S: the Tone Catch shaper */
        int id;
        if (param >= 8u) return 0;
        id = ns_app_map[0][param];
        if (id < 0) return 0;
        gp5_param_set((unsigned)id, scaled(value, 0, 100));
        return 1;
    }
    default:
        return 0;
    }
}
