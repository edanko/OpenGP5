/* test_app.c — host test for the Valeton app session layer.
 *
 * Replays every request the official app sent in the captured session and checks the replies
 * against the shapes a stock pedal produced:
 *   - every request is echoed byte-for-byte as the FIRST reply;
 *   - negotiate (0x32) is echo only;
 *   - slot list (0x40) is echo + 20 kind-0x15 fragments + a len-2 terminator;
 *   - current patch read (0x43/0x12) is echo + a len-4 answer carrying the patch number;
 *   - current patch write (0x43/0x11) updates the state and answers 12 45 00 + 14 08 00;
 *   - param/effect writes answer 12 45 00 + 14 08 00; block toggle answers 14 08 00.
 */
#include <stdio.h>
#include <string.h>

#include "valeton_app.h"
#include <string.h>
#include "valeton_patch.h"
#include "fixtures/frames.h"

static int failures;

static void ck(int cond, const char *what)
{
    if (!cond) { printf("FAIL %s\n", what); failures++; }
}

/* ---- a recording transport ------------------------------------------------------------- */
#define MAX_SENT 64
struct sent { uint8_t kind, seq, payload[VALETON_REPLY_MAX]; unsigned n; };
static struct sent sent[MAX_SENT];
static unsigned nsent;

static void record_send(void *ctx, uint8_t kind, uint8_t seq, const uint8_t *payload, unsigned n)
{
    (void)ctx;
    if (nsent < MAX_SENT) {
        sent[nsent].kind = kind;
        sent[nsent].seq = seq;
        sent[nsent].n = n;
        memcpy(sent[nsent].payload, payload, n);
        nsent++;
    }
}

static unsigned unhex(const char *s, uint8_t *out, unsigned cap)
{
    unsigned n = 0;
    while (s[0] != '\0' && s[1] != '\0') {
        unsigned hi, lo;
        if (n >= cap) return 0;
        if (s[0] >= '0' && s[0] <= '9') hi = (unsigned)(s[0] - '0');
        else if (s[0] >= 'a' && s[0] <= 'f') hi = (unsigned)(s[0] - 'a' + 10);
        else return 0;
        if (s[1] >= '0' && s[1] <= '9') lo = (unsigned)(s[1] - '0');
        else if (s[1] >= 'a' && s[1] <= 'f') lo = (unsigned)(s[1] - 'a' + 10);
        else return 0;
        out[n++] = (uint8_t)((hi << 4) | lo);
        s += 2;
    }
    return s[0] == '\0' ? n : 0;
}

/* the patch record's effect-id area: the offsets measured from the stock capture */
static void check_patch_effects(void)
{
    static uint8_t rec[VALETON_PATCH_BYTES];

    valeton_patch_init(rec);
    ck(valeton_patch_get_effect(rec, 0u) == 0x03000000u, "patch: the default drive id is Green Drive");
    valeton_patch_set_effect(rec, 0u, 0x0300002Bu);
    ck(valeton_patch_get_effect(rec, 0u) == 0x0300002Bu, "patch: an effect id round-trips");
    ck(rec[96] == 0x2Bu && rec[97] == 0x00u && rec[98] == 0x00u && rec[99] == 0x03u,
       "patch: the id lands at offset 96, little-endian");
    ck(valeton_patch_get_effect(rec, 1u) == 0x07000075u, "patch: the neighbouring slot is untouched");
    valeton_patch_set_effect(rec, 7u, 0x0F000001u);
    ck(rec[124] == 0x01u && rec[127] == 0x0Fu, "patch: the last slot lands at 124");
}

/* the app writing a whole record back: five kind-0x05 fragments, first carrying flag/cmd */
static uint8_t got_record[512];
static unsigned got_record_len, record_calls;

static void on_record(void *ctx, const uint8_t *rec, unsigned len)
{
    (void)ctx;
    record_calls++;
    got_record_len = len;
    if (len <= sizeof got_record) memcpy(got_record, rec, len);
}

/* the commands that carry the app's model, block, preset and save choices */
static unsigned stored_slot, store_calls, patched_to, patch_calls;

static void on_store(void *ctx, unsigned slot) { (void)ctx; stored_slot = slot; store_calls++; }
static void on_patch(void *ctx, unsigned number) { (void)ctx; patched_to = number; patch_calls++; }

/* build a frame body the parser accepts: crc, kind, seq, len, payload */
static unsigned make_frame(uint8_t *body, uint8_t kind, uint8_t seq, uint8_t flag, uint8_t cmd,
                           const uint8_t *args, unsigned nargs)
{
    unsigned i, n = nargs + 2u;
    body[1] = kind; body[2] = seq; body[3] = (uint8_t)n; body[4] = flag; body[5] = cmd;
    for (i = 0; i < nargs; i++) body[6u + i] = args[i];
    body[0] = valeton_crc8(0, body + 1, n + 3u);
    return n + 4u;
}

static void check_app_commands(void)
{
    static struct valeton_app sub;
    uint8_t body[200], args[8];
    struct valeton_frame f;

    valeton_app_init(&sub, record_send, NULL);
    valeton_app_set_store_hook(&sub, on_store, NULL);
    valeton_app_set_patch_hook(&sub, on_patch, NULL);

    args[0] = 3u; args[1] = args[2] = args[3] = 0u;
    ck(valeton_frame_parse(body, make_frame(body, 1u, 0u, 0x11u, 0x46u, args, 4u), &f),
       "save frame parses");
    ck(valeton_app_handle(&sub, &f) == 1, "0x46 is the app layer's");
    ck(store_calls == 1u && stored_slot == 3u, "0x46 delivers the patch slot");

    /* the patch record coming back: five fragments of 98,98,98,98,66 data bytes */
    {
        static const unsigned part[5] = { 98u, 98u, 98u, 98u, 66u };
        uint8_t data[458];
        unsigned k, off = 0;
        for (k = 0; k < sizeof data; k++) data[k] = (uint8_t)(0x40u + k);
        valeton_app_set_record_hook(&sub, on_record, NULL);
        for (k = 0; k < 5u; k++) {
            unsigned off0 = off;
            off += part[k];
            ck(valeton_frame_parse(body, make_frame(body, 0x05u, (uint8_t)k,
                                                    k == 0u ? 0x11u : 0x00u,   /* the first fragment carries flag/cmd */
                                                    k == 0u ? 0x41u : 0x00u,
                                                    data + off0, part[k]), &f),
               "record fragment parses");
            ck(valeton_app_handle(&sub, &f) == 1, "the app layer takes a record fragment");
        }
        ck(record_calls == 1u && got_record_len == 458u, "the five fragments complete one record");
        ck(got_record[0] == 0x40u && got_record[457] == (uint8_t)(0x40u + 457u), "the record's bytes arrive in order");
    }

    args[0] = 5u; args[1] = args[2] = args[3] = 0u;
    ck(valeton_frame_parse(body, make_frame(body, 1u, 0u, 0x11u, 0x43u, args, 4u), &f),
       "patch-select frame parses");
    ck(valeton_app_handle(&sub, &f) == 1, "0x43 is the app layer's");
    ck(patch_calls == 1u && patched_to == 5u, "0x43 delivers the patch number");
}

int main(void)
{
    check_patch_effects();
    check_app_commands();
    static struct valeton_app app;
    unsigned i, requests = 0;

    valeton_app_init(&app, record_send, NULL);

    for (i = 0; i < CAPTURED_FRAME_COUNT; i++) {
        const struct captured_frame *c = &captured_frames[i];
        uint8_t body[VALETON_FRAME_MAX];
        struct valeton_frame f;
        unsigned n;

        /* session 1 only: the two captures would otherwise interleave two conversations */
        if (strcmp(c->session, "gp5_app_session_2026-11-22.log") != 0)
            continue;
        if (strcmp(c->direction, "host->pedal") != 0)
            continue;

        n = unhex(c->body_hex, body, sizeof body);
        if (n == 0 || !valeton_frame_parse(body, n, &f)) {
            printf("FAIL request %u: did not parse\n", i);
            failures++;
            continue;
        }
        requests++;
        nsent = 0;
        ck(valeton_app_handle(&app, &f) == 1, "the app layer claims the request");

        /* 1. The first reply is always the request echoed byte for byte. */
        {
            uint8_t rebuilt[VALETON_FRAME_MAX];
            unsigned r = 0;
            ck(nsent >= 1, "at least the echo is sent");
            if (nsent >= 1) {
                ck(sent[0].kind == 0x01u && sent[0].seq == f.seq, "echo keeps kind and seq");
                r = valeton_frame_build(sent[0].kind, sent[0].seq, sent[0].payload, sent[0].n,
                                        rebuilt, sizeof rebuilt);
                ck(r == n && memcmp(rebuilt, body, n) == 0, "echo is byte-identical");
            }
        }

        switch (f.cmd) {
        case VALETON_CMD_NEGOTIATE:
            ck(nsent == 1u, "negotiate: echo only");
            break;
        case VALETON_CMD_SLOT_LIST:
            ck(nsent == 1u + 20u + 1u, "slot list: echo + 20 fragments + terminator");
            if (nsent >= 22u) {
                unsigned k;
                for (k = 0; k < 20u; k++) {
                    ck(sent[1u + k].kind == 0x15u, "slot fragment kind 0x15");
                    ck(sent[1u + k].seq == k, "slot fragment seq");
                    ck(sent[1u + k].n == 100u, "slot fragment payload len 100");
                }
                ck(sent[1].payload[0] == VALETON_FLAG_GET && sent[1].payload[1] == VALETON_CMD_SLOT_LIST,
                   "first fragment carries flag/cmd, continuations do not");
                ck(sent[2].payload[0] == 0x00u && sent[2].payload[1] == 0x00u,
                   "continuation fragment payload starts 00 00");
                ck(sent[21].kind == 0x15u && sent[21].seq == 20u && sent[21].n == 2u,
                   "list terminator is kind 0x15 seq 20 len 2");
                /* first record: slot 0, name "Patch 001" */
                ck(sent[1].payload[2] == 0x00u && sent[1].payload[3] == 0x00u,
                   "first record index is 0");
                ck(memcmp(sent[1].payload + 6, "Patch 001", 9) == 0, "first slot name");
            }
            break;
        case VALETON_CMD_IR_LIST:
        case VALETON_CMD_SNAP_LIST: {
            unsigned kind = f.cmd == VALETON_CMD_IR_LIST ? 0x04u : 0x0Eu;
            unsigned want = f.cmd == VALETON_CMD_IR_LIST ? 5u : 15u;   /* echo + 4 / 14 fragments */
            ck(nsent == want, "list read: echo and every fragment");
            if (nsent > 1u) {
                ck(sent[1].kind == kind && sent[1].payload[0] == VALETON_FLAG_GET &&
                   sent[1].payload[1] == f.cmd, "first list fragment names the list and command");
                ck(sent[1].n == 100u, "first list fragment carries 98 data bytes");
            }
            break;
        }
        case VALETON_CMD_PATCH_DATA:
            if (f.flag == VALETON_FLAG_GET) {
                static const unsigned part[5] = { 98u, 98u, 98u, 98u, 66u };
                uint8_t rec[VALETON_PATCH_BYTES];
                unsigned k, off = 0;
                ck(nsent == 6u, "patch data read: echo + 5 fragments");
                for (k = 0; nsent == 6u && k < 5u; k++) {
                    ck(sent[1u + k].kind == 0x05u, "patch fragment kind 0x05");
                    ck(sent[1u + k].seq == k, "patch fragment seq");
                    ck(sent[1u + k].n == 2u + part[k], "patch fragment payload length");
                    ck(sent[1u + k].payload[0] == (k == 0u ? VALETON_FLAG_GET : 0x00u),
                       "patch fragment flag byte");
                    ck(sent[1u + k].payload[1] == (k == 0u ? VALETON_CMD_PATCH_DATA : 0x00u),
                       "patch fragment command byte");
                    memcpy(rec + off, sent[1u + k].payload + 2, part[k]);
                    off += part[k];
                }
                ck(off == VALETON_PATCH_BYTES, "the five fragments reassemble to 458 bytes");
                ck(rec[0] == 0xFFu && rec[60] == 0x02u && rec[128] == 0x04u && rec[454] == 0x07u,
                   "the record carries the measured block skeleton");
            } else {
                ck(nsent == 1u, "patch data write: echo only for now");
            }
            break;
        case VALETON_CMD_CURRENT:
            if (f.flag == VALETON_FLAG_GET) {
                ck(nsent == 2u, "current patch read: echo + answer");
                if (nsent == 2u) {
                    ck(sent[1].n == 4u && sent[1].payload[0] == VALETON_FLAG_GET
                       && sent[1].payload[1] == VALETON_CMD_CURRENT, "current patch shape");
                }
            } else {
                ck(nsent == 3u, "patch write: echo + 12 45 + 14 08 00");
                if (nsent == 3u) {
                    ck(sent[1].n == 3u && sent[1].payload[0] == VALETON_FLAG_GET
                       && sent[1].payload[1] == VALETON_CMD_STATUS, "patch write status frame");
                    ck(sent[2].n == 3u && sent[2].payload[0] == VALETON_FLAG_ACK
                       && sent[2].payload[1] == 0x08u && sent[2].payload[2] == 0x00u,
                       "patch write ack frame");
                }
            }
            break;
        case VALETON_CMD_CHANGE_PARAM:
        case VALETON_CMD_CHANGE_EFFECT:
            ck(nsent == 3u, "write: echo + status + ack");
            break;
        case VALETON_CMD_INFO_10:
            ck(nsent == 2u, "info read: echo + 75-byte blob");
            if (nsent == 2u) ck(sent[1].n == 77u && sent[1].payload[1] == VALETON_CMD_INFO_10,
                                "info blob shape");
            break;
        case VALETON_CMD_CONFIG_50:
            ck(nsent == 2u, "config read: echo + 54-byte blob");
            if (nsent == 2u) ck(sent[1].n == 56u && sent[1].payload[1] == VALETON_CMD_CONFIG_50,
                                "config blob shape");
            break;
        case VALETON_CMD_STATUS:
            ck(nsent == 2u, "status read: echo + status frame");
            if (nsent == 2u) ck(sent[1].n == 3u && sent[1].payload[1] == VALETON_CMD_STATUS,
                                "status read answer");
            break;
        case VALETON_CMD_TOGGLE_BLOCK:
            ck(nsent == 2u, "toggle: echo + ack");
            break;
        case VALETON_CMD_OPEN_CHECK:
            ck(nsent == 4u, "open check: echo + status + 12 1b + ack");
            break;
        default:
            ck(nsent == 1u, "unhandled command: echo only");
            break;
        }
    }

    { unsigned cur1 = app.state.current;
      ck(cur1 == 46u, "the captured patch write moved the current patch to 46"); }

    /* Replay the second session too, then check that its parameter writes landed where the
     * capture says they do: block 1, params 0..3 = 59, 78, 76, 39 (its last parameter writes). */
    for (i = 0; i < CAPTURED_FRAME_COUNT; i++) {
        const struct captured_frame *c = &captured_frames[i];
        uint8_t body[VALETON_FRAME_MAX];
        struct valeton_frame f;
        unsigned n;
        if (strcmp(c->session, "gp5_app_session2_2026-11-22.log") != 0) continue;
        if (strcmp(c->direction, "host->pedal") != 0) continue;
        n = unhex(c->body_hex, body, sizeof body);
        if (n == 0 || !valeton_frame_parse(body, n, &f)) continue;
        (void)valeton_app_handle(&app, &f);
    }
    {
        static const float want[4] = { 59.0f, 78.0f, 76.0f, 39.0f };
        unsigned p2;
        for (p2 = 0; p2 < 4u; p2++) {
            float got = 0.0f;
            ck(valeton_patch_get_param(app.state.patch, 1u, p2, &got), "block 1 parameter is readable");
            ck(got == want[p2], "block 1 parameter matches the captured write");
        }
    }


    printf("session: %u requests replayed, %u failures\n", requests, failures);
    if (failures == 0) {
        printf("PASS: app session layer matches the captured reply shapes\n");
        return 0;
    }
    printf("FAILED: %d failure(s)\n", failures);
    return 1;
}