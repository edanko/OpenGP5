/* valeton_state.h — the pedal state the Valeton app reads and writes.
 *
 * The app knows 100 patch slots by index and name, one current patch, and a patch record it
 * reads in fragments. This module owns that state; how it is filled (factory defaults, a
 * stored preset, the DSP engine) is deliberately outside it.
 */
#ifndef VALETON_STATE_H
#define VALETON_STATE_H

#include <stdint.h>

#define VALETON_SLOT_COUNT   100u
#define VALETON_NAME_LEN     16u
/* The captured patch-data stream: four 98-byte fragments plus a 66-byte final part. */
#define VALETON_PATCH_BYTES  458u

struct valeton_state {
    uint8_t  names[VALETON_SLOT_COUNT][VALETON_NAME_LEN];
    uint8_t  patch[VALETON_PATCH_BYTES];
    uint16_t current;
};

/* Fill the state with deterministic defaults: every slot named, current patch 0, an empty
 * patch record. There is no Valeton factory data here by design. */
void valeton_state_init(struct valeton_state *s);

/* Copy `name` into a slot, truncating to 15 characters and NUL-padding the rest. */
void valeton_state_set_name(struct valeton_state *s, unsigned slot, const char *name);

#endif /* VALETON_STATE_H */