#ifndef BTIDE_NET_CODEC_H
#define BTIDE_NET_CODEC_H

#include <stddef.h>
#include <stdint.h>

#include "proto.h"

typedef struct btide_decoder {
    uint8_t *buf;
    size_t len;
    size_t cap;
    size_t max_buf;
    uint32_t max_payload;
} btide_decoder_t;

void btide_decoder_init(btide_decoder_t *decoder, size_t max_buf, uint32_t max_payload);
void btide_decoder_destroy(btide_decoder_t *decoder);

int btide_decoder_feed(btide_decoder_t *decoder, const uint8_t *data, size_t nbytes);

/*
 * Returns:
 *   1: a full frame is decoded into `out`
 *   0: need more bytes
 *  -1: protocol error (invalid header/length)
 */
int btide_decoder_next(btide_decoder_t *decoder, btide_frame_t *out);

/*
 * Encodes a single frame into a newly allocated buffer.
 * Returns 0 on success.
 */
int btide_frame_encode(uint16_t msg,
                       uint16_t error,
                       const uint8_t *payload,
                       uint32_t payload_len,
                       uint8_t **out_bytes,
                       size_t *out_len);

#endif

