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

/* Write the 458-byte skeleton (all values zero) into `record`. */
void valeton_patch_init(uint8_t *record);

#endif /* VALETON_PATCH_H */
