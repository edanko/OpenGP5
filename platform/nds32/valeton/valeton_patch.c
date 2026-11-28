/* valeton_patch.c — see valeton_patch.h. */
#include "valeton_patch.h"
#include "valeton_defaults.h"


void valeton_patch_init(uint8_t *record)
{
    unsigned i;
    if (record == 0)
        return;
    for (i = 0; i < VALETON_PATCH_BYTES; i++)
        record[i] = valeton_default_patch[i];
}

void valeton_patch_set_effect(uint8_t *record, unsigned slot, uint32_t id)
{
    unsigned off;
    if (record == 0 || slot >= VALETON_PATCH_EFFECTS)
        return;
    off = VALETON_PATCH_EFFECT_BASE + slot * 4u;
    record[off] = (uint8_t)(id & 0xFFu);
    record[off + 1u] = (uint8_t)((id >> 8) & 0xFFu);
    record[off + 2u] = (uint8_t)((id >> 16) & 0xFFu);
    record[off + 3u] = (uint8_t)((id >> 24) & 0xFFu);
}

uint32_t valeton_patch_get_effect(const uint8_t *record, unsigned slot)
{
    unsigned off;
    if (record == 0 || slot >= VALETON_PATCH_EFFECTS)
        return 0;
    off = VALETON_PATCH_EFFECT_BASE + slot * 4u;
    return (uint32_t)record[off] | ((uint32_t)record[off + 1u] << 8)
         | ((uint32_t)record[off + 2u] << 16) | ((uint32_t)record[off + 3u] << 24);
}

void valeton_patch_set_param(uint8_t *record, unsigned block, unsigned param, float value)
{
    unsigned off;
    valeton_f32 v;
    if (record == 0 || block >= 10u || param >= VALETON_PATCH_PARAMS)
        return;
    off = VALETON_PATCH_PARAM_BASE + block * VALETON_PATCH_BLOCK_STRIDE + param * 4u;
    v.f = value;
    record[off] = (uint8_t)(v.u & 0xFFu);
    record[off + 1u] = (uint8_t)((v.u >> 8) & 0xFFu);
    record[off + 2u] = (uint8_t)((v.u >> 16) & 0xFFu);
    record[off + 3u] = (uint8_t)((v.u >> 24) & 0xFFu);
}

int valeton_patch_get_param(const uint8_t *record, unsigned block, unsigned param, float *value)
{
    unsigned off;
    valeton_f32 v;
    if (record == 0 || value == 0 || block >= 10u || param >= VALETON_PATCH_PARAMS)
        return 0;
    off = VALETON_PATCH_PARAM_BASE + block * VALETON_PATCH_BLOCK_STRIDE + param * 4u;
    v.u = (uint32_t)record[off] | ((uint32_t)record[off + 1u] << 8)
        | ((uint32_t)record[off + 2u] << 16) | ((uint32_t)record[off + 3u] << 24);
    *value = v.f;
    return 1;
}
