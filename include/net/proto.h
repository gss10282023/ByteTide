#ifndef BTIDE_NET_PROTO_H
#define BTIDE_NET_PROTO_H

#include <stdint.h>
#include <stddef.h>

#define BTIDE_MAGIC_UINT32 0x42544944u /* "BTID" */
#define BTIDE_PROTO_VERSION 1u

#define BTIDE_HASH_HEX_LEN 64u
#define BTIDE_IDENT_MAX_LEN 1024u

#define BTIDE_REQ_PAYLOAD_SIZE (4u + 4u + BTIDE_HASH_HEX_LEN + BTIDE_IDENT_MAX_LEN)

enum btide_msg_code {
    BTIDE_MSG_POG = 0x0000,
    BTIDE_MSG_ACP = 0x0002,
    BTIDE_MSG_DSN = 0x0003,
    BTIDE_MSG_HAVE = 0x0004,
    BTIDE_MSG_REQ = 0x0006,
    BTIDE_MSG_RES = 0x0007,
    BTIDE_MSG_ACK = 0x000c,
    BTIDE_MSG_PNG = 0x00ff,
};

enum btide_error_code {
    BTIDE_EOK = 0,
    BTIDE_EBAD_REQUEST = 1,
    BTIDE_ENOT_FOUND = 2,
    BTIDE_EINTERNAL = 3,
};

/*
 * Frame header (16 bytes, network byte order):
 *   magic(u32) | version(u16) | msg(u16) | len(u32) | error(u16) | reserved(u16)
 */
#define BTIDE_FRAME_HEADER_SIZE 16u
#define BTIDE_FRAME_MAX_PAYLOAD (4u * 1024u * 1024u) /* 4 MiB */

typedef struct btide_frame {
    uint16_t msg;
    uint16_t error;
    uint32_t len;
    uint8_t *payload; /* owned; free with btide_frame_destroy() */
} btide_frame_t;

void btide_frame_destroy(btide_frame_t *frame);

#endif
