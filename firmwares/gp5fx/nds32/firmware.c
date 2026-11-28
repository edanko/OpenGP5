/* GP-5 FX, control half: the screen, the controls and the phone remote's parameter writes
 * (OpenGP5 1.0: platform/nds32/gp5_firmware.h).
 *
 *   turn PARA      pick a row (or pick a block in the menu, then a row inside it)
 *   click PARA     adjust the row picked (turn to change, click again when done), or open a block
 *   hold PARA      go back out to the menu; at the menu it saves the sound into the preset shown
 *   foot switch    drive on / off (LED mint / dim red)
 *   volume knob    output level (the platform's default)
 *   MIDI           controller 20 + k sets parameter k of params.h over its whole range
 *   phone remote   the platform's own commands (7E 10 / 7E 11 / 7E 12 / 7E 17) over USB or Bluetooth
 */
#include "gp5_firmware.h"
#include "gp5_params.h"
#include "gp5_ui.h"
#include "dsp_link.h"
#include "fonts/sans_16.h"
#include "model_names.h"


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

/* the model names, from the model tables, so the screen says "Rat", not "6" */
static const char *const *model_names(unsigned id, int *count)
{
#define NAMES(nm) { *count = (int)(sizeof nm / sizeof nm[0]); return nm; }
    switch (id) {
    case GP5_P_DST_MODEL: NAMES(dst_names)
    case GP5_P_AMP_MODEL: NAMES(amp_names)
    case GP5_P_CAB_MODEL: NAMES(cab_names)
    case GP5_P_MOD_MODEL: NAMES(mod_names)
    case GP5_P_DLY_MODEL: NAMES(dly_names)
    case GP5_P_RVB_MODEL: NAMES(rvb_names)
    case GP5_P_PRE_MODEL: NAMES(pre_names)
    case GP5_P_EQ_MODEL: NAMES(eq_names)
    case GP5_P_NS_MODEL: NAMES(ns_names)
    default: *count = 0; return 0;
    }
#undef NAMES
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
