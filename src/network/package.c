#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "../../include/network/packet.h"

uint16_t get_msg_code(const char *msg_type) {
    if (strcmp(msg_type, "ACK") == 0) {
        return PKT_MSG_ACK;
    } else if (strcmp(msg_type, "ACP") == 0) {
        return PKT_MSG_ACP;
    } else if (strcmp(msg_type, "DSN") == 0) {
        return PKT_MSG_DSN;
    } else if (strcmp(msg_type, "REQ") == 0) {
        return PKT_MSG_REQ;
    } else if (strcmp(msg_type, "RES") == 0) {
        return PKT_MSG_RES;
    } else if (strcmp(msg_type, "PNG") == 0) {
        return PKT_MSG_PNG;
    } else if (strcmp(msg_type, "POG") == 0) {
        return PKT_MSG_POG;
    } else {
        // Invalid message type
        return 0xFFFF;
    }
}


void print_req_packet(const struct btide_packet *pkt) {
    if (pkt->msg_code != PKT_MSG_REQ) {
        printf("Not a REQ packet\n");
        return;
    }

    uint32_t offset = *((uint32_t *)pkt->pl.data);
    uint32_t data_len = *((uint32_t *)(pkt->pl.data + sizeof(uint32_t)));
    char chunk_hash[BPKG_HASH+1]; // 64 bytes for hash and 1 byte for null terminator
    char identifier[BPKG_INDENT+1]; // 1024 bytes for identifier and 1 byte for null terminator

    memcpy(chunk_hash, pkt->pl.data + 2 * sizeof(uint32_t), BPKG_HASH);
    chunk_hash[BPKG_HASH] = '\0';
    memcpy(identifier, pkt->pl.data + 2 * sizeof(uint32_t) + BPKG_HASH, BPKG_INDENT);
    identifier[BPKG_INDENT] = '\0';

    printf("REQ Packet Information:\n");
    printf("Offset: %u\n", offset);
    printf("Data Length: %u\n", data_len);
    printf("Chunk Hash: %s\n", chunk_hash);
    printf("Identifier: %s\n", identifier);
}


struct btide_packet create_btide_packet(const char *msg_type, const uint8_t *payload, size_t payload_len) {
    struct btide_packet pkt;
    memset(&pkt, 0, sizeof(pkt)); 
    pkt.msg_code = get_msg_code(msg_type);
    pkt.error = 0;

    if (payload_len > PAYLOAD_MAX) {
        // Handle error: payload too large
        pkt.error = 1;
        payload_len = PAYLOAD_MAX; // Truncate payload to fit
    }

    memcpy(pkt.pl.data, payload, payload_len);

    return pkt;
}


int check_msg_code(const struct btide_packet *pkt, const char *msg_type) {
    uint16_t expected_code = get_msg_code(msg_type);
    return pkt->msg_code == expected_code ? 1 : 0;
}