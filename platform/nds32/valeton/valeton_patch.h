/* valeton_patch.h — the patch record the app reads with command 0x41.
 *
 * The record is 458 bytes, served in five fragments (four of 98 data bytes, one of 66).
 * Its skeleton was decoded from a real pedal's replies: an outer sequence of tagged blocks
 * (0xff/0x00/0x01/0x02/0x07) where block 0x02 carries the chain's own tagged sub-blocks
 * (0x3001 size 4, 0x3002 size 10, 0x3003 size 40, 0x3004 size 320) and the last two bytes.
 *
 * This module owns the SKELETON and the offsets the app's reader is known to use. Values the
 * port has not decoded are left zero, so the app sees a valid empty chain rather than a
 * malformed one; block enable bits and effect ids are filled from valeton_state once their
 * offsets are confirmed against the app on hardware.
 */
#ifndef VALETON_PATCH_H
#define VALETON_PATCH_H

#include <stdint.h>

#include "valeton_state.h"

/* A float viewed as its IEEE-754 bits (freestanding: no libm, no memcpy needed). */
typedef union valeton_f32 { float f; uint32_t u; } valeton_f32;

/* Write the 458-byte skeleton (all values zero) into `record`. */
void valeton_patch_init(uint8_t *record);

/* The chain's parameter area: ten blocks of 8 float32 slots, 32 bytes each, from offset 132.
 * Measured from the captures: block 1's four writes (59/78/76/39) land at 164/168/172/176, and
 * the area ends exactly at the 0x3004 block's end (132 + 320 = 452). */
#define VALETON_PATCH_PARAM_BASE   132u
#define VALETON_PATCH_BLOCK_STRIDE 32u
#define VALETON_PATCH_PARAMS       8u

/* The chain's effect ids: eight u32 little-endian slots from offset 96, in the order the captured
 * stock record uses -- drive, amp, cabinet, eq, mod, delay, reverb, tone catch. Measured from the
 * capture whose models are known: Green Drive 0x03000000 sits at 96, Aozora Chorus 0x04000000 at 112,
 * Pure Eko 0x0b000000 at 116, Studio 0x0c00000b at 120 and Tone Catch 0x0f000000 at 124. */
#define VALETON_PATCH_EFFECT_BASE 96u
#define VALETON_PATCH_EFFECTS     8u

void valeton_patch_set_effect(uint8_t *record, unsigned slot, uint32_t id);
uint32_t valeton_patch_get_effect(const uint8_t *record, unsigned slot);

void valeton_patch_set_param(uint8_t *record, unsigned block, unsigned param, float value);
int  valeton_patch_get_param(const uint8_t *record, unsigned block, unsigned param, float *value);

#endif /* VALETON_PATCH_H */
