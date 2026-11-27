/* valeton_patch.c — see valeton_patch.h. */
#include "valeton_patch.h"


static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

void valeton_patch_init(uint8_t *record)
{
    unsigned i;
    if (record == 0)
        return;
    for (i = 0; i < VALETON_PATCH_BYTES; i++)
        record[i] = 0;

    /* outer blocks: [id][sub][len16] then the value */
    record[0] = 0xFFu; put16(record + 2, 16u);           /* @0    0xff, 16 bytes              */
    record[20] = 0x00u; put16(record + 22, 16u);         /* @20   0x00, 16 bytes              */
    record[40] = 0x01u; put16(record + 42, 16u);         /* @40   0x01, 16 bytes              */
    record[60] = 0x02u; put16(record + 62, 390u);        /* @60   0x02, the chain, 390 bytes  */
    record[454] = 0x07u; put16(record + 456, 0u);        /* @454  0x07, empty                 */

    /* the chain's sub-blocks, at the offsets the captured record uses */
    record[64] = 0x01u; record[65] = 0x30u; put16(record + 66, 4u);     /* @64   4 bytes  */
    record[72] = 0x02u; record[73] = 0x30u; put16(record + 74, 10u);    /* @72   10 bytes */
    record[86] = 0x03u; record[87] = 0x30u; put16(record + 88, 40u);    /* @86   40 bytes */
    record[128] = 0x04u; record[129] = 0x30u; put16(record + 130, 320u);/* @128  320 bytes */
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
