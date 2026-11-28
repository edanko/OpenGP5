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
#include "fonts/sans_16.h"

static const uint8_t rows[] = { GP5_P_DST_GAIN, GP5_P_DST_TONE, GP5_P_DST_VOL, GP5_P_DST_ON, GP5_P_DLY_MIX, GP5_P_RV_MIX };
static const int16_t steps[] = { 5, 5, 5, 0, 5, 5 };
static gp5_ui_page_t page = { .rows = rows, .n = 6, .steps = steps, .font = &gp5_font_sans_16, .row_h = 18, .upper = 1 };

static void show_on(void)
{
    gp5_led(gp5_param(GP5_P_DST_ON) ? GP5_LED_ON : GP5_LED_BYPASS);
    page.faded = !gp5_param(GP5_P_DST_ON);
}

void fw_init(void) { show_on(); }
void fw_foot_down(void) { gp5_param_set(GP5_P_DST_ON, !gp5_param(GP5_P_DST_ON)); show_on(); }
void fw_param_changed(unsigned id) { if (id == GP5_P_DST_ON) show_on(); }
void fw_para_turn(int d) { gp5_ui_page_turn(&page, d); }
void fw_para_click(void) { gp5_ui_page_click(&page); }
void fw_para_hold(void)
{
    char m[12] = "Saved P";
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

int fw_param_text(unsigned id, int32_t v, char *t)
{
    unsigned n = 0;
    if (id == GP5_P_DST_MODEL) {                              /* the drive model's name */
        static const char *const names[] = { "Green", "Yellow", "Super", "Smooth", "Plus",
                                             "Crunch", "Rat", "Bender", "Face", "Bass" };
        const char *s = names[v < 0 ? 0 : v > 9 ? 9 : v];
        while (*s) t[n++] = *s++;
        t[n] = 0;
        return 1;
    }
    if (id != GP5_P_CH_RATE) return 0;                        /* "5.00 Hz" for the chorus rate */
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

/* app parameter index -> our parameter, per drive model (the catalogue's order) */
static const int8_t dst_app_map[10][6] = {
    { GP5_P_DST_GAIN, GP5_P_DST_TONE, GP5_P_DST_VOL, -1, -1, -1 },                       /* Green   Gain Tone VOL */
    { GP5_P_DST_GAIN, GP5_P_DST_VOL,  -1, -1, -1, -1 },                                  /* Yellow  Gain VOL */
    { GP5_P_DST_GAIN, GP5_P_DST_TONE, GP5_P_DST_VOL, -1, -1, -1 },                       /* Super   Gain Tone VOL */
    { GP5_P_DST_GAIN, GP5_P_DST_TONE, GP5_P_DST_VOL, -1, -1, -1 },                       /* Smooth  Gain Tone VOL */
    { GP5_P_DST_GAIN, GP5_P_DST_VOL,  -1, -1, -1, -1 },                                  /* Plus    Gain VOL */
    { GP5_P_DST_GAIN, GP5_P_DST_TONE, GP5_P_DST_VOL, -1, -1, -1 },                       /* Crunch  Gain Tone VOL */
    { GP5_P_DST_GAIN, GP5_P_DST_TONE, GP5_P_DST_VOL, -1, -1, -1 },                       /* Rat     Gain Filter VOL */
    { GP5_P_DST_GAIN, GP5_P_DST_VOL,  -1, -1, -1, -1 },                                  /* Bender  Fuzz VOL */
    { GP5_P_DST_GAIN, GP5_P_DST_VOL,  -1, -1, -1, -1 },                                  /* Face    Fuzz VOL */
    { GP5_P_DST_GAIN, GP5_P_DST_BLEND, GP5_P_DST_VOL, GP5_P_DST_BASS, GP5_P_DST_TREBLE, -1 }, /* Bass: Gain Blend VOL Bass Treble */
};

int fw_app_param(unsigned block, unsigned param, float value)
{
    switch (block) {
    case 2: {                                                 /* DST: the drive slot */
        int model = (int)gp5_param(GP5_P_DST_MODEL);
        int id;
        if (model < 0 || model >= 10 || param >= 6u) return 0;
        id = dst_app_map[model][param];
        if (id < 0) return 0;
        gp5_param_set((unsigned)id, scaled(value, 0, 100));
        return 1;
    }
    case 3:                                                   /* AMP: the tone stack's three bands */
        if (param == 3u) { gp5_param_set(GP5_P_AMP_BASS, scaled(value, 0, 100)); return 1; }
        if (param == 4u) { gp5_param_set(GP5_P_AMP_MID, scaled(value, 0, 100)); return 1; }
        if (param == 5u) { gp5_param_set(GP5_P_AMP_TREBLE, scaled(value, 0, 100)); return 1; }
        return 0;
    case 6:                                                   /* MOD: chorus rate (Hz), depth, mix */
        if (param == 0u) { gp5_param_set(GP5_P_CH_RATE, scaled(value * 100.0f, 10, 800)); return 1; }
        if (param == 1u) { gp5_param_set(GP5_P_CH_DEPTH, scaled(value, 0, 100)); return 1; }
        if (param == 7u) { gp5_param_set(GP5_P_CH_MIX, scaled(value, 0, 100)); return 1; }
        return 0;
    case 7:                                                   /* DLY: time (ms), feedback, mix */
        if (param == 0u) { gp5_param_set(GP5_P_DLY_TIME, scaled(value, 20, 1000)); return 1; }
        if (param == 1u) { gp5_param_set(GP5_P_DLY_FB, scaled(value, 0, 95)); return 1; }
        if (param == 7u) { gp5_param_set(GP5_P_DLY_MIX, scaled(value, 0, 100)); return 1; }
        return 0;
    case 8:                                                   /* RVB: mix */
        if (param == 0u) { gp5_param_set(GP5_P_RV_MIX, scaled(value, 0, 100)); return 1; }
        return 0;
    default:
        return 0;
    }
}
