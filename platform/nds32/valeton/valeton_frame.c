/* valeton_frame.c — encode, decode and validate the Valeton app's SysEx envelope.
 * See valeton_frame.h for the measured layout and where it comes from. */
#include "valeton_frame.h"

uint8_t valeton_crc8(uint8_t seed, const uint8_t *data, unsigned n)
{
    uint8_t crc = seed;
    unsigned i;
    while (n--) {
        crc ^= *data++;
        for (i = 0; i < 8u; i++)
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ VALETON_FRAME_CRC_POLY)
                                : (uint8_t)(crc << 1);
    }
    return crc;
}

int valeton_frame_parse(const uint8_t *body, unsigned n, struct valeton_frame *out)
{
    if (body == 0 || n < VALETON_FRAME_MIN)
        return 0;
    /* len counts the payload, and the payload is everything after the four header bytes. */
    if ((unsigned)body[3] + VALETON_FRAME_HDR != n)
        return 0;
    if (valeton_crc8(0, body + 1, n - 1u) != body[0])
        return 0;
    if (out != 0) {
        out->kind  = body[1];
        out->seq   = body[2];
        out->len   = body[3];
        out->flag  = body[4];
        out->cmd   = body[5];
        out->args  = body + VALETON_FRAME_MIN;
        out->nargs = (unsigned)body[3] - 2u;
    }
    return 1;
}

unsigned valeton_frame_build(uint8_t kind, uint8_t seq, const uint8_t *payload,
                             unsigned payload_n, uint8_t *out, unsigned cap)
{
    unsigned i;
    if (out == 0 || payload == 0 || payload_n < 2u || payload_n > 255u)
        return 0;
    if (VALETON_FRAME_HDR + payload_n > cap)
        return 0;
    out[1] = kind;
    out[2] = seq;
    out[3] = (uint8_t)payload_n;
    for (i = 0; i < payload_n; i++)
        out[VALETON_FRAME_HDR + i] = payload[i];
    out[0] = valeton_crc8(0, out + 1, 3u + payload_n);
    return VALETON_FRAME_HDR + payload_n;
}

unsigned valeton_nibble_expand(const uint8_t *in, unsigned n, uint8_t *out, unsigned cap)
{
    unsigned i;
    if (in == 0 || out == 0 || n > cap / 2u)
        return 0;
    for (i = 0; i < n; i++) {
        out[2u * i]      = (uint8_t)(in[i] >> 4);
        out[2u * i + 1u] = (uint8_t)(in[i] & 0x0Fu);
    }
    return 2u * n;
}

unsigned valeton_nibble_collapse(const uint8_t *in, unsigned n, uint8_t *out, unsigned cap)
{
    unsigned i;
    if (in == 0 || out == 0 || (n & 1u) != 0u || n / 2u > cap)
        return 0;
    for (i = 0; i < n / 2u; i++) {
        if ((in[2u * i] & 0xF0u) != 0u || (in[2u * i + 1u] & 0xF0u) != 0u)
            return 0;
        out[i] = (uint8_t)((in[2u * i] << 4) | in[2u * i + 1u]);
    }
    return n / 2u;
}