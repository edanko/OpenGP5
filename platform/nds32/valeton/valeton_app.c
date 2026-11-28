/* valeton_app.c — see valeton_app.h.
 *
 * Reply shapes below are copied from a real pedal (tools/valeton/fixtures/captured_frames.json):
 * list fragments are kind 0x15 with seq 0..19 carrying 98 bytes (five 20-byte records, the
 * fifth truncated by two bytes), followed by a len-2 terminator; the current-patch answer is
 * kind 0x01 len 4; the two acknowledgements are kind 0x01 len 3. */
#include "valeton_app.h"
#include "valeton_lists.h"
#include "valeton_defaults.h"
#include "valeton_patch.h"
#include <string.h>


#define LIST_RECORD       20u    /* u32 index + 16-byte name */
#define LIST_FRAGMENT     98u    /* bytes of records in one list fragment */
#define LIST_PER_FRAGMENT 5u
#define PATCH_PER_FRAGMENT 98u

static void send_payload(struct valeton_app *a, uint8_t kind, uint8_t seq,
                         const uint8_t *payload, unsigned n)
{
    if (a->send != 0 && n <= VALETON_REPLY_MAX)
        a->send(a->ctx, kind, seq, payload, n);
}

static void send_echo(struct valeton_app *a, const struct valeton_frame *f)
{
    uint8_t payload[VALETON_REPLY_MAX];
    unsigned i;
    if (f->len == 0u || f->len > sizeof payload)
        return;
    payload[0] = f->flag;
    payload[1] = f->cmd;
    for (i = 0; i < f->nargs; i++)
        payload[2u + i] = f->args[i];
    send_payload(a, 0x01u, f->seq, payload, f->len);
}

static void send_status(struct valeton_app *a, uint8_t cmd, uint8_t status)
{
    uint8_t payload[3];
    payload[0] = VALETON_FLAG_GET;
    payload[1] = cmd;
    payload[2] = status;
    send_payload(a, 0x01u, 0u, payload, sizeof payload);
}

static void send_ack(struct valeton_app *a);

/* The app writes a record back the way it reads one: five kind-0x05 fragments, the first carrying
 * flag/cmd and the continuations carrying 00 00, each covering the next 98 bytes. The last one is 66
 * bytes, which is what completes the 458-byte record. */
static void patch_write_fragment(struct valeton_app *a, const struct valeton_frame *f)
{
    unsigned off = (unsigned)f->seq * PATCH_PER_FRAGMENT;
    unsigned n = f->nargs;                                   /* a kind-0x05 payload is the record's bytes */

    if (off >= VALETON_PATCH_BYTES) return;
    if (n > VALETON_PATCH_BYTES - off) n = VALETON_PATCH_BYTES - off;
    memcpy(a->record_buf + off, f->args, n);
    a->record_have |= (uint8_t)(1u << (f->seq & 7u));
    if (a->record_have == 0x1Fu) {                            /* all five parts: a whole record */
        a->record_have = 0;
        if (a->record)
            a->record(a->record_ctx, a->record_buf, VALETON_PATCH_BYTES);
    }
    send_ack(a);
}

static void send_ack(struct valeton_app *a)
{
    static const uint8_t payload[3] = { VALETON_FLAG_ACK, 0x08u, 0x00u };
    send_payload(a, 0x01u, 0u, payload, sizeof payload);
}

/* One 98-byte list fragment: five 20-byte records (u32 LE index + 16-byte name). The stock
 * pedal sends the fifth record short by two bytes, so the same 98-byte shape is reproduced. */
static void send_list_fragment(struct valeton_app *a, unsigned first, uint8_t seq)
{
    uint8_t payload[VALETON_REPLY_MAX];
    unsigned out = 2u, r, b;
    payload[0] = seq == 0u ? VALETON_FLAG_GET : 0x00u;
    payload[1] = seq == 0u ? VALETON_CMD_SLOT_LIST : 0x00u;
    for (r = 0; r < LIST_PER_FRAGMENT; r++) {
        unsigned slot = first + r;
        unsigned take = (r == LIST_PER_FRAGMENT - 1u) ? LIST_RECORD - 2u : LIST_RECORD;
        if (slot >= VALETON_SLOT_COUNT)
            break;
        payload[out++] = (uint8_t)(slot & 0xFFu);
        payload[out++] = (uint8_t)((slot >> 8) & 0xFFu);
        payload[out++] = 0x00u;
        payload[out++] = 0x00u;
        for (b = 4u; b < take; b++)
            payload[out++] = a->state.names[slot][b - 4u];
    }
    send_payload(a, 0x15u, seq, payload, out);
}

static void send_slot_list(struct valeton_app *a)
{
    unsigned seq;
    unsigned count = a->slots ? a->slots : VALETON_SLOT_COUNT;   /* what this firmware can actually keep */
    if (count > VALETON_SLOT_COUNT) count = VALETON_SLOT_COUNT;
    for (seq = 0; seq * LIST_PER_FRAGMENT < count; seq++)
        send_list_fragment(a, seq * LIST_PER_FRAGMENT, (uint8_t)seq);
    {   /* the captured terminator: kind 0x15, len 2, two zero payload bytes */
        static const uint8_t payload[2] = { 0x00u, 0x00u };
        send_payload(a, 0x15u, (uint8_t)seq, payload, sizeof payload);
    }
}

/* The patch record travels as five kind-0x05 fragments: four of 98 data bytes and one of 66.
 * The first carries flag/cmd; the continuations carry 00 00 in those two positions. */
static void send_patch_data(struct valeton_app *a)
{
    static const unsigned part[5] = { 98u, 98u, 98u, 98u, 66u };
    uint8_t payload[VALETON_REPLY_MAX];
    unsigned seq, off = 0, i;
    for (seq = 0; seq < 5u; seq++) {
        payload[0] = seq == 0u ? VALETON_FLAG_GET : 0x00u;
        payload[1] = seq == 0u ? VALETON_CMD_PATCH_DATA : 0x00u;
        for (i = 0; i < part[seq]; i++)
            payload[2u + i] = a->state.patch[off + i];
        off += part[seq];
        send_payload(a, 0x05u, (uint8_t)seq, payload, 2u + part[seq]);
    }
}

/* Replies whose payload the captures give in shape but not in meaning: the stock pedal sends
 * a fixed-length blob and the app reads fields out of it. The same length and flag/command are
 * sent with zero values until the fields are decoded, so the app's sequence completes with a
 * neutral device description rather than stalling on a missing answer. */
/* the device description (0x10) and configuration (0x50) blobs the app parses; the measured factory
 * content is in valeton_defaults.h (zero-filled stand-ins make the app's parsers throw) */
static void send_blob(struct valeton_app *a, uint8_t cmd, const uint8_t *data, unsigned n)
{
    uint8_t payload[VALETON_REPLY_MAX];
    unsigned i;
    if (2u + n > sizeof payload)
        return;
    payload[0] = VALETON_FLAG_GET;
    payload[1] = cmd;
    for (i = 0; i < n; i++)
        payload[2u + i] = data[i];
    send_payload(a, 0x01u, 0u, payload, 2u + n);
}

/* The IR and snaptone lists travel in their own envelope kinds (0x04 and 0x0e), as consecutive
 * fragments of 98 data bytes (the last one shorter). The app feeds whatever arrives for those
 * commands straight into its list models, so an echo or an empty list is not a valid answer —
 * it needs real entries (valeton_lists.h holds the factory content, generated from a capture). */
static void send_list(struct valeton_app *a, uint8_t kind, uint8_t cmd, const uint8_t *data, unsigned len)
{
    uint8_t payload[2u + VALETON_IR_FRAGMENT];
    unsigned off = 0, seq = 0, i;
    do {
        /* Only the FIRST fragment carries the flag and command; every later one is data from its first byte.
         * The stock's fragments are 98 data bytes in the first (plus those two bytes) and 100 in the rest, so a
         * reader that expects data at offset 0 in the continuation fragments sees our old header as two bytes of
         * silence - which is how the app ended up with empty lists. */
        unsigned hdr = seq == 0u ? 2u : 0u;
        unsigned room = VALETON_IR_FRAGMENT + (hdr ? 0u : 2u);   /* 98 with the header, 100 without */
        unsigned n = len - off > room ? room : len - off;
        payload[0] = hdr ? VALETON_FLAG_GET : 0x00u;
        payload[1] = hdr ? cmd : 0x00u;
        for (i = 0; i < n; i++) payload[hdr + i] = data[off + i];
        send_payload(a, kind, (uint8_t)seq, payload, hdr + n);
        off += n; seq++;
    } while (off < len);
}

static void send_current_patch(struct valeton_app *a)
{
    uint8_t payload[4];
    payload[0] = VALETON_FLAG_GET;
    payload[1] = VALETON_CMD_CURRENT;
    payload[2] = (uint8_t)(a->state.current & 0xFFu);
    payload[3] = (uint8_t)((a->state.current >> 8) & 0xFFu);
    send_payload(a, 0x01u, 0u, payload, sizeof payload);
}

/* a little-endian u32 at byte offset i of the request's arguments */
static uint32_t arg_u32(const struct valeton_frame *f, unsigned i)
{
    return (uint32_t)f->args[i] | ((uint32_t)f->args[i + 1] << 8)
         | ((uint32_t)f->args[i + 2] << 16) | ((uint32_t)f->args[i + 3] << 24);
}

/* The app writes a 32-bit patch number; the reply is the stock pedal's status pair. */
/* block u32, param u32, value float32 LE -- the capture's 0x48 argument layout. */
static void handle_change_param(struct valeton_app *a, const struct valeton_frame *f)
{
    if (f->nargs >= 12u) {
        unsigned block = (unsigned)f->args[0] | ((unsigned)f->args[1] << 8)
                       | ((unsigned)f->args[2] << 16) | ((unsigned)f->args[3] << 24);
        unsigned param = (unsigned)f->args[4] | ((unsigned)f->args[5] << 8)
                       | ((unsigned)f->args[6] << 16) | ((unsigned)f->args[7] << 24);
        valeton_f32 v;
        v.u = (uint32_t)f->args[8] | ((uint32_t)f->args[9] << 8)
            | ((uint32_t)f->args[10] << 16) | ((uint32_t)f->args[11] << 24);
        valeton_patch_set_param(a->state.patch, block, param, v.f);
        if (a->param)
            a->param(a->param_ctx, block, param, v.f);
    }
    send_status(a, VALETON_CMD_STATUS, 0x00u);
    send_ack(a);
}

static void handle_change_patch(struct valeton_app *a, const struct valeton_frame *f)
{
    if (f->nargs >= 4u) {
        unsigned p = (unsigned)f->args[0] | ((unsigned)f->args[1] << 8);
        if (p < (a->slots ? a->slots : VALETON_SLOT_COUNT)) {
            a->state.current = (uint16_t)p;
            if (a->patch) a->patch(a->patch_ctx, p);
        }
    }
    send_status(a, VALETON_CMD_STATUS, 0x00u);
    send_ack(a);
}

void valeton_app_set_param_hook(struct valeton_app *a, valeton_param_fn fn, void *ctx)
{
    if (a == 0)
        return;
    a->param = fn;
    a->param_ctx = ctx;
}

void valeton_app_set_effect_hook(struct valeton_app *a, valeton_effect_fn fn, void *ctx)
{
    if (a == 0) return;
    a->effect = fn;
    a->effect_ctx = ctx;
}

void valeton_app_set_block_hook(struct valeton_app *a, valeton_block_fn fn, void *ctx)
{
    if (a == 0) return;
    a->block = fn;
    a->block_ctx = ctx;
}

void valeton_app_set_slots(struct valeton_app *a, unsigned count)
{
    if (a) a->slots = count;
}

void valeton_app_set_record_hook(struct valeton_app *a, valeton_record_fn fn, void *ctx)
{
    if (a == 0) return;
    a->record = fn;
    a->record_ctx = ctx;
}

void valeton_app_set_store_hook(struct valeton_app *a, valeton_store_fn fn, void *ctx)
{
    if (a == 0) return;
    a->store = fn;
    a->store_ctx = ctx;
}

void valeton_app_set_patch_hook(struct valeton_app *a, valeton_patch_fn fn, void *ctx)
{
    if (a == 0) return;
    a->patch = fn;
    a->patch_ctx = ctx;
}

void valeton_app_init(struct valeton_app *a, valeton_send_fn send, void *ctx)
{
    if (a == 0)
        return;
    valeton_state_init(&a->state);
    a->send = send;
    a->ctx = ctx;
    a->param = 0;
    a->param_ctx = 0;
    a->effect = 0;
    a->effect_ctx = 0;
    a->block = 0;
    a->block_ctx = 0;
    a->patch = 0;
    a->patch_ctx = 0;
    a->store = 0;
    a->store_ctx = 0;
    a->record = 0;
    a->record_ctx = 0;
    a->record_have = 0;
}

int valeton_app_handle(struct valeton_app *a, const struct valeton_frame *f)
{
    if (f->kind == 0x05u && f->flag != VALETON_FLAG_GET) {     /* the record coming back from the app */
        patch_write_fragment(a, f);
        return 1;
    }
    if (a == 0 || f == 0 || f->kind != 0x01u || f->seq != 0u || f->nargs > VALETON_REPLY_MAX)
        return 0;
    if (f->flag != VALETON_FLAG_SET && f->flag != VALETON_FLAG_GET && f->flag != VALETON_FLAG_ACK)
        return 0;

    send_echo(a, f);

    switch (f->cmd) {
    case VALETON_CMD_NEGOTIATE:      /* echo is the whole stock answer */
        break;
    case VALETON_CMD_SLOT_LIST:
        if (f->flag == VALETON_FLAG_GET)
            send_slot_list(a);
        break;
    case VALETON_CMD_INFO_10:        /* 75-byte device description */
        if (f->flag == VALETON_FLAG_GET)
            send_blob(a, VALETON_CMD_INFO_10, valeton_default_info, sizeof valeton_default_info);
        break;
    case VALETON_CMD_CONFIG_50:      /* 54-byte configuration blob */
        if (f->flag == VALETON_FLAG_GET)
            send_blob(a, VALETON_CMD_CONFIG_50, valeton_default_config, sizeof valeton_default_config);
        break;
    case VALETON_CMD_STATUS:
        if (f->flag == VALETON_FLAG_GET)
            send_status(a, VALETON_CMD_STATUS, 0x00u);
        break;
    case VALETON_CMD_IR_LIST:
        if (f->flag == VALETON_FLAG_GET)
            send_list(a, 0x04u, VALETON_CMD_IR_LIST, valeton_ir_list, sizeof valeton_ir_list);
        break;
    case VALETON_CMD_SNAP_LIST:
        if (f->flag == VALETON_FLAG_GET)
            send_list(a, 0x0Eu, VALETON_CMD_SNAP_LIST, valeton_snaptone_list, sizeof valeton_snaptone_list);
        break;
    case VALETON_CMD_PATCH_DATA:
        if (f->flag == VALETON_FLAG_GET)
            send_patch_data(a);
        break;
    case VALETON_CMD_CURRENT:
        if (f->flag == VALETON_FLAG_GET)
            send_current_patch(a);
        else
            handle_change_patch(a, f);
        break;
    case VALETON_CMD_CHANGE_PARAM:
        handle_change_param(a, f);
        break;
    case VALETON_CMD_RECORD_WRITE:               /* the stock's record write: low byte = slot */
        if (f->nargs >= 4u && a->store)
            a->store(a->store_ctx, (unsigned)f->args[0]);
        send_status(a, VALETON_CMD_STATUS, 0x00u);
        send_ack(a);
        break;
    case VALETON_CMD_CHANGE_EFFECT:              /* block u32, block u32, effect id u32 */
        if (f->nargs >= 12u && a->effect)
            a->effect(a->effect_ctx, arg_u32(f, 0), arg_u32(f, 8));
        send_status(a, VALETON_CMD_STATUS, 0x00u);
        send_ack(a);
        break;
    case VALETON_CMD_TOGGLE_BLOCK:               /* block u32, on/off u32 */
        if (f->nargs >= 8u && a->block)
            a->block(a->block_ctx, arg_u32(f, 0), arg_u32(f, 4) != 0u);
        send_ack(a);
        break;
    case VALETON_CMD_OPEN_CHECK:
        send_status(a, VALETON_CMD_STATUS, 0x00u);
        {   /* the stock answer to 0x4a carries a four-byte 2 */
            static const uint8_t payload[6] = { VALETON_FLAG_GET, 0x1Bu, 0x02u, 0x00u, 0x00u, 0x00u };
            send_payload(a, 0x01u, 0u, payload, sizeof payload);
        }
        send_ack(a);
        break;
    default:                         /* not a command this layer answers yet: the echo stands */
        break;
    }
    return 1;
}