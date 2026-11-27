/* test_frame.c — host test for the Valeton envelope codec against every captured frame.
 *
 * What it proves:
 *   1. every one of the captured bodies parses, and its kind/seq agree with the capture;
 *   2. re-encoding the parsed frame reproduces the captured body BYTE FOR BYTE;
 *   3. the nibble wire form expands and collapses back to the same body;
 *   4. malformed input is rejected (bad CRC, truncated, length mismatch, bad nibble).
 *
 * Build and run with tools/valeton/run_tests.sh. */
#include <stdio.h>
#include <string.h>

#include "valeton_frame.h"
#include "fixtures/frames.h"

static int failures;

static void ck(int cond, const char *what)
{
    if (!cond) {
        printf("FAIL %s\n", what);
        failures++;
    }
}

static unsigned unhex(const char *s, uint8_t *out, unsigned cap)
{
    unsigned n = 0;
    while (s[0] != '\0' && s[1] != '\0') {
        unsigned hi, lo;
        const char *p = s;
        if (p[0] >= '0' && p[0] <= '9') hi = (unsigned)(p[0] - '0');
        else if (p[0] >= 'a' && p[0] <= 'f') hi = (unsigned)(p[0] - 'a' + 10);
        else if (p[0] >= 'A' && p[0] <= 'F') hi = (unsigned)(p[0] - 'A' + 10);
        else return 0;
        if (p[1] >= '0' && p[1] <= '9') lo = (unsigned)(p[1] - '0');
        else if (p[1] >= 'a' && p[1] <= 'f') lo = (unsigned)(p[1] - 'a' + 10);
        else if (p[1] >= 'A' && p[1] <= 'F') lo = (unsigned)(p[1] - 'A' + 10);
        else return 0;
        if (n >= cap) return 0;
        out[n++] = (uint8_t)((hi << 4) | lo);
        s += 2;
    }
    return s[0] == '\0' ? n : 0;
}

int main(void)
{
    unsigned i;
    unsigned parsed = 0;

    /* 1..3: every captured frame, both directions and every kind. */
    for (i = 0; i < CAPTURED_FRAME_COUNT; i++) {
        const struct captured_frame *c = &captured_frames[i];
        uint8_t body[VALETON_FRAME_MAX];
        uint8_t rebuilt[VALETON_FRAME_MAX];
        uint8_t wire[2u * VALETON_FRAME_MAX];
        uint8_t collapsed[VALETON_FRAME_MAX];
        unsigned n, r, w, b;
        struct valeton_frame f;

        n = unhex(c->body_hex, body, sizeof body);
        if (n == 0) { printf("FAIL fixture %u: bad hex\n", i); failures++; continue; }

        if (!valeton_frame_parse(body, n, &f)) {
            printf("FAIL fixture %u (%s %s): did not parse\n", i, c->session, c->direction);
            failures++;
            continue;
        }
        parsed++;
        if (f.kind != c->kind || f.seq != c->seq) {
            printf("FAIL fixture %u: kind/seq %02x/%u != captured %02x/%u\n",
                   i, f.kind, f.seq, c->kind, c->seq);
            failures++;
        }

        /* The payload is everything after the header; len says how long it is. */
        r = valeton_frame_build(f.kind, f.seq, body + VALETON_FRAME_HDR, f.len,
                                rebuilt, sizeof rebuilt);
        if (r != n || memcmp(rebuilt, body, n) != 0) {
            printf("FAIL fixture %u: re-encode differs (got %u bytes, want %u)\n", i, r, n);
            failures++;
        }

        /* Wire form: expand, check the wire bytes are all nibbles, collapse back. */
        w = valeton_nibble_expand(body, n, wire, sizeof wire);
        ck(w == 2u * n, "nibble expand length");
        for (b = 0; b < w; b++)
            if (wire[b] > 0x0Fu) { printf("FAIL fixture %u: wire byte > 0x0f\n", i); failures++; break; }
        if (w != 0) {
            unsigned back = valeton_nibble_collapse(wire, w, collapsed, sizeof collapsed);
            if (back != n || memcmp(collapsed, body, n) != 0) {
                printf("FAIL fixture %u: nibble round-trip differs\n", i);
                failures++;
            }
        }
    }

    printf("fixtures: %u parsed, %u failures\n", parsed, failures);

    /* 4: malformed input is rejected, and the boundary cases are boundaries. */
    {
        uint8_t body[VALETON_FRAME_MAX];
        uint8_t out[VALETON_FRAME_MAX];
        uint8_t payload[4] = { 0x12, 0x32, 0xAA, 0xBB };
        unsigned n = valeton_frame_build(0x01, 0x00, payload, sizeof payload, body, sizeof body);

        ck(n == 8u, "build: 4-byte payload gives an 8-byte body");
        ck(valeton_frame_parse(body, n, NULL), "parse: a built body parses");

        body[0] ^= 0xFFu;
        ck(!valeton_frame_parse(body, n, NULL), "parse: a wrong CRC is rejected");
        body[0] ^= 0xFFu;

        ck(!valeton_frame_parse(body, n - 1u, NULL), "parse: a truncated body is rejected");
        body[3] = (uint8_t)(body[3] + 1u);
        ck(!valeton_frame_parse(body, n, NULL), "parse: a length mismatch is rejected");
        body[3] = (uint8_t)(body[3] - 1u);

        ck(valeton_frame_build(0x01, 0x00, payload, 1u, out, sizeof out) == 0u,
           "build: a payload shorter than flag+cmd is refused");
        ck(valeton_frame_build(0x01, 0x00, NULL, 2u, out, sizeof out) == 0u,
           "build: no payload is refused");

        {
            uint8_t wire[8] = { 0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x1F, 0x0F };
            ck(valeton_nibble_collapse(wire, sizeof wire, out, sizeof out) == 0u,
               "collapse: a byte with a high nibble is refused");
            wire[6] = 0x00; wire[7] = 0x0F;
            ck(valeton_nibble_collapse(wire, sizeof wire, out, sizeof out) == 4u,
               "collapse: valid nibbles give the logical bytes");
        }
    }

    if (failures == 0) {
        printf("PASS: envelope codec round-trips all %u captured frames\n", CAPTURED_FRAME_COUNT);
        return 0;
    }
    printf("FAILED: %d failure(s)\n", failures);
    return 1;
}