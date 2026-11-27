/* valeton_frame.h — the Valeton app's SysEx envelope, as measured from a real pedal.
 *
 * The app (com.sonicake.gp_5 v2.1.0) and a stock GP-5 exchange, over BLE-MIDI:
 *
 *     80 80 F0 <nibble-expanded body> F7
 *     body = crc | kind | seq | len | payload[len]
 *     crc  = CRC-8, polynomial 0x07, init 0, over body[1..]
 *     len  = 2 + number of argument bytes (len counts the two payload bytes below)
 *
 * The two first payload bytes are the flag and command for kind 0x01 (every command frame);
 * for the other kinds (0x04, 0x05, 0x0e, 0x15 — list and patch-data replies) those two bytes
 * are data, so this module exposes them as `flag`/`cmd` only positionally and leaves the
 * meaning to the caller.
 *
 * WHERE THIS COMES FROM: 269 frames decoded from two btsnoop captures of the official app
 * talking to a stock pedal, all CRC-valid (tools/valeton/fixtures/captured_frames.json).
 * This is the same envelope OpenGP5's proto.c parses; the two must not drift apart, which is
 * what the host test in tools/valeton/ is for.
 */
#ifndef VALETON_FRAME_H
#define VALETON_FRAME_H

#include <stdint.h>

#define VALETON_FRAME_CRC_POLY 0x07u
#define VALETON_FRAME_HDR      4u   /* crc, kind, seq, len */
#define VALETON_FRAME_MIN      6u   /* header + flag + cmd (len = 2) */
#define VALETON_FRAME_MAX      255u /* len is one byte and counts the payload */

/* A parsed frame. `payload` points into the caller's buffer; nothing is copied. */
struct valeton_frame {
    uint8_t kind;
    uint8_t seq;
    uint8_t len;                  /* 2 + nargs, as carried on the wire            */
    uint8_t flag;                 /* payload[0]; flag for kind 0x01, else data     */
    uint8_t cmd;                  /* payload[1]; command for kind 0x01, else data  */
    const uint8_t *args;          /* payload[2..len)                              */
    unsigned nargs;               /* len - 2                                       */
};

/* CRC-8/0x07, init 0, MSB-first. `seed` lets a running CRC continue across chunks. */
uint8_t valeton_crc8(uint8_t seed, const uint8_t *data, unsigned n);

/* Parse and validate one logical body (the bytes between F0 and F7 after de-nibbling).
 * Returns 1 on success, 0 if the body is too short, `len` does not describe the body, or the
 * CRC does not match. `out` may be NULL to only validate. */
int valeton_frame_parse(const uint8_t *body, unsigned n, struct valeton_frame *out);

/* Build one logical body from kind, seq and a payload of `payload_n` bytes (the payload is
 * flag, cmd and the arguments — exactly what `len` counts). Returns the body length, or 0 if
 * it does not fit or the arguments exceed 253 bytes. */
unsigned valeton_frame_build(uint8_t kind, uint8_t seq, const uint8_t *payload,
                             unsigned payload_n, uint8_t *out, unsigned cap);

/* The wire form: every logical byte becomes two bytes, each carrying one nibble in its low
 * half (high nibble first), so the value recombines as (hi << 4) | lo. These are the bytes
 * that sit between F0 and F7. Both return the number of bytes written, or 0 on overflow. */
unsigned valeton_nibble_expand(const uint8_t *in, unsigned n, uint8_t *out, unsigned cap);
unsigned valeton_nibble_collapse(const uint8_t *in, unsigned n, uint8_t *out, unsigned cap);

#endif /* VALETON_FRAME_H */