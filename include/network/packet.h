#ifndef PACKET_H
#define PACKET_H

#include <stdint.h>

#define PAYLOAD_MAX (4092)

#define PKT_MSG_ACK 0x0c
#define PKT_MSG_ACP 0x02
#define PKT_MSG_DSN 0x03
#define PKT_MSG_REQ 0x06
#define PKT_MSG_RES 0x07
#define PKT_MSG_PNG 0xFF
#define PKT_MSG_POG 0x00

#define BPKG_HASH 64
#define BPKG_INDENT 1024

union btide_payload {
    uint8_t data[PAYLOAD_MAX];

};

struct btide_packet {
    uint16_t msg_code;
    uint16_t error;
    union btide_payload pl;
};

// Function prototypes
uint16_t get_msg_code(const char *msg_type);
struct btide_packet create_btide_packet(const char *msg_type, const uint8_t *payload, size_t payload_len);
void print_req_packet(const struct btide_packet *pkt);
int check_msg_code(const struct btide_packet *pkt, const char *msg_type);

#endif // PACKET_H



