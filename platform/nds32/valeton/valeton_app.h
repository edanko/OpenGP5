/* valeton_app.h — the Valeton Android app's command layer.
 *
 * The app talks the envelope in valeton_frame.h. This module turns a parsed request into the
 * replies a stock pedal sends: an echo of every request, state for reads, and the two fixed
 * acknowledgement frames (`12 45 <status>` and `14 08 00`) for writes. It is transport
 * agnostic: the caller supplies a send function, so the same code runs on the pedal (over
 * proto_reply) and in the host tests (over a capture buffer).
 */
#ifndef VALETON_APP_H
#define VALETON_APP_H

#include "valeton_frame.h"
#include "valeton_state.h"

/* The platform reply buffer (proto_reply) accepts this many payload bytes. */
#define VALETON_REPLY_MAX 100u

typedef void (*valeton_send_fn)(void *ctx, uint8_t kind, uint8_t seq,
                                const uint8_t *payload, unsigned n);

/* A parameter write the app sent: the patch's block and parameter index, and the value as the app
 * sent it (a float32 on the wire). The pedal maps it onto its own effect parameters; a host test
 * records it. Optional. */
typedef void (*valeton_param_fn)(void *ctx, unsigned block, unsigned param, float value);

/* The app picked an effect for a block: block index and the effect id it sent. The pedal maps the id
 * onto its own model. Optional. */
typedef void (*valeton_effect_fn)(void *ctx, unsigned block, uint32_t effect_id);

/* The app switched a block on or off: block index and 0/1. Optional. */
typedef void (*valeton_block_fn)(void *ctx, unsigned block, unsigned on);

/* The app selected a preset: the patch number. Optional. */
typedef void (*valeton_patch_fn)(void *ctx, unsigned number);

/* The app asked the pedal to store its current sound in a patch slot (command 0x46). Optional. */
typedef void (*valeton_store_fn)(void *ctx, unsigned slot);

/* The app sent a whole patch record back (command 0x41, five fragments), e.g. after it edited the patch
 * in its own screens or restored one: the pedal applies it. Optional. */
typedef void (*valeton_record_fn)(void *ctx, const uint8_t *record, unsigned len);

struct valeton_app {
    struct valeton_state state;
    valeton_send_fn send;
    void *ctx;
    valeton_param_fn param;
    void *param_ctx;
    valeton_effect_fn effect;
    void *effect_ctx;
    valeton_block_fn block;
    void *block_ctx;
    valeton_patch_fn patch;
    void *patch_ctx;
    valeton_store_fn store;
    void *store_ctx;
    valeton_record_fn record;
    void *record_ctx;
    unsigned slots;                            /* how many preset slots this firmware keeps (100 if unset) */
    uint8_t record_buf[VALETON_PATCH_BYTES];   /* the write side's fragments, assembling one record */
    uint8_t record_have;                        /* one bit per fragment received                  */
};

/* Commands as the app sends them (kind 0x01, flag 0x11 = write, 0x12 = read). */
#define VALETON_CMD_NEGOTIATE    0x32u
#define VALETON_CMD_INFO_10      0x10u
#define VALETON_CMD_IR_LIST      0x20u
#define VALETON_CMD_SNAP_LIST    0x24u
#define VALETON_CMD_SLOT_LIST    0x40u
#define VALETON_CMD_PATCH_DATA   0x41u
#define VALETON_CMD_CONFIG_50    0x50u
#define VALETON_CMD_CURRENT      0x43u
#define VALETON_CMD_STATUS       0x45u
#define VALETON_CMD_CHANGE_EFFECT 0x47u
#define VALETON_CMD_CHANGE_PARAM 0x48u
#define VALETON_CMD_TOGGLE_BLOCK 0x49u
#define VALETON_CMD_OPEN_CHECK   0x4Au
#define VALETON_CMD_RECORD_WRITE 0x46u

#define VALETON_FLAG_SET  0x11u
#define VALETON_FLAG_GET  0x12u
#define VALETON_FLAG_ACK  0x14u

void valeton_app_init(struct valeton_app *a, valeton_send_fn send, void *ctx);

/* Where parameter writes go (optional; without it they only update the patch record). */
void valeton_app_set_param_hook(struct valeton_app *a, valeton_param_fn fn, void *ctx);
void valeton_app_set_effect_hook(struct valeton_app *a, valeton_effect_fn fn, void *ctx);
void valeton_app_set_block_hook(struct valeton_app *a, valeton_block_fn fn, void *ctx);
void valeton_app_set_patch_hook(struct valeton_app *a, valeton_patch_fn fn, void *ctx);
/* How many preset slots the firmware can keep: it lists that many and refuses to change to any other. */
void valeton_app_set_slots(struct valeton_app *a, unsigned count);
void valeton_app_set_record_hook(struct valeton_app *a, valeton_record_fn fn, void *ctx);
void valeton_app_set_store_hook(struct valeton_app *a, valeton_store_fn fn, void *ctx);

/* Handle one request. Returns 1 when the frame belongs to the app and was answered (always
 * echoed), 0 when it is not an app frame and the caller should keep its own handling. */
int valeton_app_handle(struct valeton_app *a, const struct valeton_frame *f);

#endif /* VALETON_APP_H */