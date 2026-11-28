/* GP-5 FX, control half: the screen, the controls and the Valeton app's parameter writes
 * (OpenGP5 1.0: platform/nds32/gp5_firmware.h).
 *
 *   turn PARA      pick a row (drive, tone, level, overdrive on/off, delay mix, reverb mix)
 *   click PARA     adjust the row picked (turn to change, click again when done)
 *   hold PARA      save the sound into the preset shown
 *   foot switch    overdrive on / off (LED mint / dim red)
 *   volume knob    output level (the platform's default)
 *   MIDI           controllers 20 + k set parameter k of params.h over the parameter's whole range
 *   Valeton app    its parameter writes are mapped onto this chain (fw_app_param below)
 */
#include "gp5_firmware.h"
#include "gp5_params.h"
#include "gp5_ui.h"
#include "fonts/sans_16.h"

static const uint8_t rows[] = { GP5_P_DRIVE, GP5_P_TONE, GP5_P_LEVEL, GP5_P_OD_ON, GP5_P_DLY_MIX, GP5_P_RV_MIX };
static const int16_t steps[] = { 5, 5, 5, 0, 5, 5 };
static gp5_ui_page_t page = { .rows = rows, .n = 6, .steps = steps, .font = &gp5_font_sans_16, .row_h = 18, .upper = 1 };

static void show_on(void)
{
    gp5_led(gp5_param(GP5_P_OD_ON) ? GP5_LED_ON : GP5_LED_BYPASS);
    page.faded = !gp5_param(GP5_P_OD_ON);
}

void fw_init(void) { show_on(); }
void fw_foot_down(void) { gp5_param_set(GP5_P_OD_ON, !gp5_param(GP5_P_OD_ON)); show_on(); }
void fw_param_changed(unsigned id) { if (id == GP5_P_OD_ON) show_on(); }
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
        if (id == GP5_P_OD_ON) show_on();
    }
}

int fw_draw(int force) { return gp5_ui_page_draw(&page, force); }

int fw_param_text(unsigned id, int32_t v, char *t)
{
    unsigned n = 0;
    if (id != GP5_P_CH_RATE) return 0;                        /* "5.00 Hz" for the chorus rate */
    if (v >= 1000) t[n++] = (char)('0' + v / 1000);
    t[n++] = (char)('0' + v / 100 % 10); t[n++] = '.';
    t[n++] = (char)('0' + v / 10 % 10); t[n++] = (char)('0' + v % 10);
    t[n++] = ' '; t[n++] = 'H'; t[n++] = 'z'; t[n] = 0;
    return 1;
}

/* The Valeton app writes patch parameters as (block, parameter, float value) -- see the patch record
 * layout in docs/valeton-compat.md. The stock preset's blocks are the ones this chain answers to, so
 * the app's own screens (amp tone stack, chorus, delay, reverb) drive the effects here. */
static int32_t scale(float value, int32_t lo, int32_t hi)
{
    int32_t v = (int32_t)(value + (value < 0.0f ? -0.5f : 0.5f));
    return v < lo ? lo : v > hi ? hi : v;
}

int fw_app_param(unsigned block, unsigned param, float value)
{
    switch (block) {
    case 0:                                                     /* master / level */
        if (param != 0) break;
        gp5_param_set(GP5_P_LEVEL, scale(value, 0, 100));
        return 1;
    case 1:                                                     /* amp: gain, bass, mid, treble */
        if (param == 0) gp5_param_set(GP5_P_DRIVE, scale(value, 0, 100));
        else if (param == 1) gp5_param_set(GP5_P_BASS, scale(value, 0, 100));
        else if (param == 2) gp5_param_set(GP5_P_MID, scale(value, 0, 100));
        else if (param == 3) gp5_param_set(GP5_P_TREBLE, scale(value, 0, 100));
        else return 0;
        return 1;
    case 6:                                                     /* chorus: rate (Hz), depth, mix */
        if (param == 0) gp5_param_set(GP5_P_CH_RATE, scale(value * 100.0f, 10, 800));
        else if (param == 1) gp5_param_set(GP5_P_CH_DEPTH, scale(value, 0, 100));
        else if (param == 7) gp5_param_set(GP5_P_CH_MIX, scale(value, 0, 100));
        else return 0;
        return 1;
    case 7:                                                     /* delay: time (ms), feedback, mix */
        if (param == 0) gp5_param_set(GP5_P_DLY_TIME, scale(value, 20, 1000));
        else if (param == 1) gp5_param_set(GP5_P_DLY_FB, scale(value, 0, 95));
        else if (param == 7) gp5_param_set(GP5_P_DLY_MIX, scale(value, 0, 100));
        else return 0;
        return 1;
    case 8:                                                     /* reverb: mix */
        if (param != 0) break;
        gp5_param_set(GP5_P_RV_MIX, scale(value, 0, 100));
        return 1;
    default:
        break;
    }
    return 0;
}
