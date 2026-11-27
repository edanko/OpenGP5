/* valeton_state.c — see valeton_state.h. */
#include "valeton_state.h"

static void name_copy(uint8_t *dst, const char *src)
{
    unsigned i;
    for (i = 0; i < VALETON_NAME_LEN; i++)
        dst[i] = 0;
    for (i = 0; i < VALETON_NAME_LEN - 1u && src[i] != '\0'; i++)
        dst[i] = (uint8_t)src[i];
}

void valeton_state_set_name(struct valeton_state *s, unsigned slot, const char *name)
{
    if (s == 0 || slot >= VALETON_SLOT_COUNT || name == 0)
        return;
    name_copy(s->names[slot], name);
}

void valeton_state_init(struct valeton_state *s)
{
    unsigned i, j;
    if (s == 0)
        return;
    for (i = 0; i < VALETON_SLOT_COUNT; i++) {
        /* "Patch 001" .. "Patch 100": distinct names, no vendor data. */
        uint8_t *n = s->names[i];
        static const char prefix[] = "Patch ";
        for (j = 0; j < VALETON_NAME_LEN; j++)
            n[j] = 0;
        for (j = 0; j < 6u; j++)
            n[j] = (uint8_t)prefix[j];
        n[6] = (uint8_t)('0' + (i + 1u) / 100u % 10u);
        n[7] = (uint8_t)('0' + (i + 1u) / 10u % 10u);
        n[8] = (uint8_t)('0' + (i + 1u) % 10u);
    }
    for (i = 0; i < VALETON_PATCH_BYTES; i++)
        s->patch[i] = 0;
    s->current = 0;
}