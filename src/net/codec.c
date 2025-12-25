#include "../../include/net/codec.h"

#include <stdlib.h>
#include <string.h>

static uint16_t read_be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void write_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)((v >> 8) & 0xff);
    p[1] = (uint8_t)(v & 0xff);
}

static void write_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)((v >> 24) & 0xff);
    p[1] = (uint8_t)((v >> 16) & 0xff);
    p[2] = (uint8_t)((v >> 8) & 0xff);
    p[3] = (uint8_t)(v & 0xff);
}

void btide_frame_destroy(btide_frame_t *frame)
{
    if (!frame) {
        return;
    }
    free(frame->payload);
    frame->payload = NULL;
    frame->len = 0;
    frame->msg = 0;
    frame->error = 0;
}

void btide_decoder_init(btide_decoder_t *decoder, size_t max_buf, uint32_t max_payload)
{
    if (!decoder) {
        return;
    }
    decoder->buf = NULL;
    decoder->len = 0;
    decoder->cap = 0;
    decoder->max_buf = max_buf;
    decoder->max_payload = max_payload;
}

void btide_decoder_destroy(btide_decoder_t *decoder)
{
    if (!decoder) {
        return;
    }
    free(decoder->buf);
    decoder->buf = NULL;
    decoder->len = 0;
    decoder->cap = 0;
}

static int ensure_capacity(btide_decoder_t *decoder, size_t needed)
{
    if (needed <= decoder->cap) {
        return 0;
    }

    size_t new_cap = decoder->cap ? decoder->cap : 1024;
    while (new_cap < needed) {
        if (new_cap > SIZE_MAX / 2) {
            return -1;
        }
        new_cap *= 2;
    }
    uint8_t *new_buf = realloc(decoder->buf, new_cap);
    if (!new_buf) {
        return -1;
    }
    decoder->buf = new_buf;
    decoder->cap = new_cap;
    return 0;
}

int btide_decoder_feed(btide_decoder_t *decoder, const uint8_t *data, size_t nbytes)
{
    if (!decoder || (!data && nbytes != 0)) {
        return -1;
    }
    if (nbytes == 0) {
        return 0;
    }
    if (decoder->len > decoder->max_buf || nbytes > decoder->max_buf - decoder->len) {
        return -1;
    }

    size_t needed = decoder->len + nbytes;
    if (ensure_capacity(decoder, needed) != 0) {
        return -1;
    }

    memcpy(decoder->buf + decoder->len, data, nbytes);
    decoder->len += nbytes;
    return 0;
}

int btide_decoder_next(btide_decoder_t *decoder, btide_frame_t *out)
{
    if (!decoder || !out) {
        return -1;
    }
    memset(out, 0, sizeof(*out));

    if (decoder->len < BTIDE_FRAME_HEADER_SIZE) {
        return 0;
    }

    const uint8_t *p = decoder->buf;
    uint32_t magic = read_be32(p + 0);
    if (magic != BTIDE_MAGIC_UINT32) {
        return -1;
    }

    uint16_t version = read_be16(p + 4);
    if (version != BTIDE_PROTO_VERSION) {
        return -1;
    }

    uint16_t msg = read_be16(p + 6);
    uint32_t payload_len = read_be32(p + 8);
    uint16_t error = read_be16(p + 12);

    if (payload_len > decoder->max_payload) {
        return -1;
    }

    size_t frame_total = (size_t)BTIDE_FRAME_HEADER_SIZE + (size_t)payload_len;
    if (frame_total < BTIDE_FRAME_HEADER_SIZE) {
        return -1;
    }
    if (decoder->len < frame_total) {
        return 0;
    }

    uint8_t *payload = NULL;
    if (payload_len != 0) {
        payload = malloc(payload_len);
        if (!payload) {
            return -1;
        }
        memcpy(payload, decoder->buf + BTIDE_FRAME_HEADER_SIZE, payload_len);
    }

    out->msg = msg;
    out->error = error;
    out->len = payload_len;
    out->payload = payload;

    size_t remaining = decoder->len - frame_total;
    if (remaining != 0) {
        memmove(decoder->buf, decoder->buf + frame_total, remaining);
    }
    decoder->len = remaining;

    return 1;
}

int btide_frame_encode(uint16_t msg,
                       uint16_t error,
                       const uint8_t *payload,
                       uint32_t payload_len,
                       uint8_t **out_bytes,
                       size_t *out_len)
{
    if (!out_bytes || !out_len) {
        return -1;
    }
    if (payload_len != 0 && !payload) {
        return -1;
    }
    if (payload_len > BTIDE_FRAME_MAX_PAYLOAD) {
        return -1;
    }

    size_t total = (size_t)BTIDE_FRAME_HEADER_SIZE + (size_t)payload_len;
    uint8_t *buf = malloc(total);
    if (!buf) {
        return -1;
    }

    write_be32(buf + 0, BTIDE_MAGIC_UINT32);
    write_be16(buf + 4, BTIDE_PROTO_VERSION);
    write_be16(buf + 6, msg);
    write_be32(buf + 8, payload_len);
    write_be16(buf + 12, error);
    write_be16(buf + 14, 0);

    if (payload_len != 0) {
        memcpy(buf + BTIDE_FRAME_HEADER_SIZE, payload, payload_len);
    }

    *out_bytes = buf;
    *out_len = total;
    return 0;
}

