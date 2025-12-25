#include <net/codec.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void failf(const char *name, const char *msg)
{
    fprintf(stderr, "[FAIL] %s: %s\n", name, msg);
    failures++;
}

static void assert_int_eq(const char *name, const char *label, int got, int want)
{
    if (got != want) {
        char buf[128];
        snprintf(buf, sizeof(buf), "%s: got=%d want=%d", label, got, want);
        failf(name, buf);
    }
}

static void assert_u32_eq(const char *name, const char *label, uint32_t got, uint32_t want)
{
    if (got != want) {
        char buf[128];
        snprintf(buf, sizeof(buf), "%s: got=%u want=%u", label, got, want);
        failf(name, buf);
    }
}

static void assert_mem_eq(const char *name, const char *label, const void *got, const void *want, size_t n)
{
    if (n == 0) {
        return;
    }
    if (memcmp(got, want, n) != 0) {
        char buf[128];
        snprintf(buf, sizeof(buf), "%s: payload mismatch (n=%zu)", label, n);
        failf(name, buf);
    }
}

static void test_roundtrip_empty_payload(void)
{
    const char *name = "roundtrip_empty_payload";
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_PNG, BTIDE_EOK, NULL, 0, &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);
    assert_u32_eq(name, "enc_len", (uint32_t)enc_len, BTIDE_FRAME_HEADER_SIZE);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 1024, BTIDE_FRAME_MAX_PAYLOAD);
    rc = btide_decoder_feed(&dec, enc, enc_len);
    assert_int_eq(name, "feed rc", rc, 0);

    btide_frame_t frame;
    rc = btide_decoder_next(&dec, &frame);
    assert_int_eq(name, "next rc", rc, 1);
    assert_u32_eq(name, "frame len", frame.len, 0);
    assert_int_eq(name, "frame msg", (int)frame.msg, BTIDE_MSG_PNG);
    assert_int_eq(name, "frame error", (int)frame.error, BTIDE_EOK);
    btide_frame_destroy(&frame);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_roundtrip_small_payload(void)
{
    const char *name = "roundtrip_small_payload";
    const uint8_t payload[] = {1, 2, 3, 4, 5};
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_ACK, 7, payload, (uint32_t)sizeof(payload), &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, BTIDE_FRAME_MAX_PAYLOAD);
    rc = btide_decoder_feed(&dec, enc, enc_len);
    assert_int_eq(name, "feed rc", rc, 0);

    btide_frame_t frame;
    rc = btide_decoder_next(&dec, &frame);
    assert_int_eq(name, "next rc", rc, 1);
    assert_u32_eq(name, "frame len", frame.len, (uint32_t)sizeof(payload));
    assert_int_eq(name, "frame msg", (int)frame.msg, BTIDE_MSG_ACK);
    assert_int_eq(name, "frame error", (int)frame.error, 7);
    assert_mem_eq(name, "payload", frame.payload, payload, sizeof(payload));
    btide_frame_destroy(&frame);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_half_header_then_rest(void)
{
    const char *name = "half_header_then_rest";
    const uint8_t payload[] = {9, 8, 7};
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_POG, 0, payload, (uint32_t)sizeof(payload), &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, BTIDE_FRAME_MAX_PAYLOAD);

    rc = btide_decoder_feed(&dec, enc, 7);
    assert_int_eq(name, "feed1 rc", rc, 0);
    btide_frame_t frame;
    rc = btide_decoder_next(&dec, &frame);
    assert_int_eq(name, "next1 rc", rc, 0);

    rc = btide_decoder_feed(&dec, enc + 7, enc_len - 7);
    assert_int_eq(name, "feed2 rc", rc, 0);
    rc = btide_decoder_next(&dec, &frame);
    assert_int_eq(name, "next2 rc", rc, 1);
    assert_u32_eq(name, "len", frame.len, (uint32_t)sizeof(payload));
    assert_mem_eq(name, "payload", frame.payload, payload, sizeof(payload));
    btide_frame_destroy(&frame);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_half_payload_then_rest(void)
{
    const char *name = "half_payload_then_rest";
    uint8_t payload[128];
    for (size_t i = 0; i < sizeof(payload); i++) {
        payload[i] = (uint8_t)i;
    }

    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_REQ, 0, payload, (uint32_t)sizeof(payload), &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, BTIDE_FRAME_MAX_PAYLOAD);

    size_t cut = BTIDE_FRAME_HEADER_SIZE + 10;
    rc = btide_decoder_feed(&dec, enc, cut);
    assert_int_eq(name, "feed1 rc", rc, 0);
    btide_frame_t frame;
    rc = btide_decoder_next(&dec, &frame);
    assert_int_eq(name, "next1 rc", rc, 0);

    rc = btide_decoder_feed(&dec, enc + cut, enc_len - cut);
    assert_int_eq(name, "feed2 rc", rc, 0);
    rc = btide_decoder_next(&dec, &frame);
    assert_int_eq(name, "next2 rc", rc, 1);
    assert_u32_eq(name, "len", frame.len, (uint32_t)sizeof(payload));
    assert_mem_eq(name, "payload", frame.payload, payload, sizeof(payload));
    btide_frame_destroy(&frame);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_sticky_two_frames(void)
{
    const char *name = "sticky_two_frames";
    const uint8_t p1[] = {1};
    const uint8_t p2[] = {2, 3};

    uint8_t *e1 = NULL;
    size_t l1 = 0;
    uint8_t *e2 = NULL;
    size_t l2 = 0;
    int rc = btide_frame_encode(BTIDE_MSG_PNG, 0, p1, (uint32_t)sizeof(p1), &e1, &l1);
    assert_int_eq(name, "encode1 rc", rc, 0);
    rc = btide_frame_encode(BTIDE_MSG_POG, 0, p2, (uint32_t)sizeof(p2), &e2, &l2);
    assert_int_eq(name, "encode2 rc", rc, 0);

    uint8_t *all = malloc(l1 + l2);
    memcpy(all, e1, l1);
    memcpy(all + l1, e2, l2);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, BTIDE_FRAME_MAX_PAYLOAD);
    rc = btide_decoder_feed(&dec, all, l1 + l2);
    assert_int_eq(name, "feed rc", rc, 0);

    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next1 rc", rc, 1);
    assert_int_eq(name, "msg1", (int)f.msg, BTIDE_MSG_PNG);
    btide_frame_destroy(&f);

    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next2 rc", rc, 1);
    assert_int_eq(name, "msg2", (int)f.msg, BTIDE_MSG_POG);
    btide_frame_destroy(&f);

    btide_decoder_destroy(&dec);
    free(all);
    free(e1);
    free(e2);
}

static void test_sticky_then_partial_second(void)
{
    const char *name = "sticky_then_partial_second";
    uint8_t payload[32];
    memset(payload, 0xab, sizeof(payload));

    uint8_t *e1 = NULL;
    size_t l1 = 0;
    uint8_t *e2 = NULL;
    size_t l2 = 0;
    int rc = btide_frame_encode(BTIDE_MSG_ACK, 0, NULL, 0, &e1, &l1);
    assert_int_eq(name, "encode1 rc", rc, 0);
    rc = btide_frame_encode(BTIDE_MSG_RES, 0, payload, (uint32_t)sizeof(payload), &e2, &l2);
    assert_int_eq(name, "encode2 rc", rc, 0);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, BTIDE_FRAME_MAX_PAYLOAD);

    size_t part = l1 + 5;
    uint8_t *mix = malloc(part);
    memcpy(mix, e1, l1);
    memcpy(mix + l1, e2, 5);

    rc = btide_decoder_feed(&dec, mix, part);
    assert_int_eq(name, "feed1 rc", rc, 0);

    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next1 rc", rc, 1);
    assert_int_eq(name, "msg1", (int)f.msg, BTIDE_MSG_ACK);
    btide_frame_destroy(&f);

    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next2 rc", rc, 0);

    rc = btide_decoder_feed(&dec, e2 + 5, l2 - 5);
    assert_int_eq(name, "feed2 rc", rc, 0);
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next3 rc", rc, 1);
    assert_int_eq(name, "msg2", (int)f.msg, BTIDE_MSG_RES);
    btide_frame_destroy(&f);

    btide_decoder_destroy(&dec);
    free(mix);
    free(e1);
    free(e2);
}

static void test_invalid_magic(void)
{
    const char *name = "invalid_magic";
    uint8_t bad[BTIDE_FRAME_HEADER_SIZE] = {0};

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, BTIDE_FRAME_MAX_PAYLOAD);
    int rc = btide_decoder_feed(&dec, bad, sizeof(bad));
    assert_int_eq(name, "feed rc", rc, 0);
    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next rc", rc, -1);
    btide_decoder_destroy(&dec);
}

static void test_invalid_version(void)
{
    const char *name = "invalid_version";
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_PNG, 0, NULL, 0, &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);
    enc[4] = 0;
    enc[5] = 2; /* version = 2 */

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, BTIDE_FRAME_MAX_PAYLOAD);
    rc = btide_decoder_feed(&dec, enc, enc_len);
    assert_int_eq(name, "feed rc", rc, 0);
    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next rc", rc, -1);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_len_exceeds_max(void)
{
    const char *name = "len_exceeds_max";
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    uint8_t payload[1] = {0};
    int rc = btide_frame_encode(BTIDE_MSG_PNG, 0, payload, 1, &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);

    /* Patch len to 0xFFFFFFFF. */
    enc[8] = 0xff;
    enc[9] = 0xff;
    enc[10] = 0xff;
    enc[11] = 0xff;

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, 16);
    rc = btide_decoder_feed(&dec, enc, enc_len);
    assert_int_eq(name, "feed rc", rc, 0);
    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next rc", rc, -1);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_feed_max_buf_limit(void)
{
    const char *name = "feed_max_buf_limit";
    btide_decoder_t dec;
    btide_decoder_init(&dec, 8, BTIDE_FRAME_MAX_PAYLOAD);
    uint8_t buf[9];
    memset(buf, 0, sizeof(buf));
    int rc = btide_decoder_feed(&dec, buf, sizeof(buf));
    assert_int_eq(name, "feed rc", rc, -1);
    btide_decoder_destroy(&dec);
}

static void test_byte_by_byte(void)
{
    const char *name = "byte_by_byte";
    uint8_t payload[64];
    for (size_t i = 0; i < sizeof(payload); i++) {
        payload[i] = (uint8_t)(0xff - i);
    }

    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_RES, 0, payload, (uint32_t)sizeof(payload), &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, BTIDE_FRAME_MAX_PAYLOAD);
    btide_frame_t f;
    for (size_t i = 0; i < enc_len; i++) {
        rc = btide_decoder_feed(&dec, &enc[i], 1);
        assert_int_eq(name, "feed rc", rc, 0);
    }
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next rc", rc, 1);
    assert_mem_eq(name, "payload", f.payload, payload, sizeof(payload));
    btide_frame_destroy(&f);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_payload_with_nuls(void)
{
    const char *name = "payload_with_nuls";
    uint8_t payload[8] = {0, 1, 0, 2, 0, 3, 0, 4};
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_REQ, 0, payload, (uint32_t)sizeof(payload), &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, BTIDE_FRAME_MAX_PAYLOAD);
    rc = btide_decoder_feed(&dec, enc, enc_len);
    assert_int_eq(name, "feed rc", rc, 0);
    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next rc", rc, 1);
    assert_mem_eq(name, "payload", f.payload, payload, sizeof(payload));
    btide_frame_destroy(&f);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_encode_rejects_oversize_payload(void)
{
    const char *name = "encode_rejects_oversize_payload";
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_PNG, 0, (const uint8_t *)"x", BTIDE_FRAME_MAX_PAYLOAD + 1u, &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, -1);
}

static void test_next_returns_0_on_empty(void)
{
    const char *name = "next_returns_0_on_empty";
    btide_decoder_t dec;
    btide_decoder_init(&dec, 1024, BTIDE_FRAME_MAX_PAYLOAD);
    btide_frame_t f;
    int rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next rc", rc, 0);
    btide_decoder_destroy(&dec);
}

static void test_feed_zero_bytes_is_noop(void)
{
    const char *name = "feed_zero_bytes_is_noop";
    btide_decoder_t dec;
    btide_decoder_init(&dec, 1024, BTIDE_FRAME_MAX_PAYLOAD);
    int rc = btide_decoder_feed(&dec, (const uint8_t *)"x", 0);
    assert_int_eq(name, "feed rc", rc, 0);
    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next rc", rc, 0);
    btide_decoder_destroy(&dec);
}

static void test_reserved_bytes_ignored(void)
{
    const char *name = "reserved_bytes_ignored";
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_PNG, 0, NULL, 0, &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);
    enc[14] = 0xaa;
    enc[15] = 0xbb;

    btide_decoder_t dec;
    btide_decoder_init(&dec, 1024, BTIDE_FRAME_MAX_PAYLOAD);
    rc = btide_decoder_feed(&dec, enc, enc_len);
    assert_int_eq(name, "feed rc", rc, 0);
    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next rc", rc, 1);
    assert_int_eq(name, "msg", (int)f.msg, BTIDE_MSG_PNG);
    btide_frame_destroy(&f);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_unknown_msg_passthrough(void)
{
    const char *name = "unknown_msg_passthrough";
    uint16_t msg = 0x1234;
    uint8_t payload[] = {0xde, 0xad, 0xbe, 0xef};
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(msg, 9, payload, (uint32_t)sizeof(payload), &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 2048, BTIDE_FRAME_MAX_PAYLOAD);
    rc = btide_decoder_feed(&dec, enc, enc_len);
    assert_int_eq(name, "feed rc", rc, 0);
    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next rc", rc, 1);
    assert_int_eq(name, "msg", (int)f.msg, (int)msg);
    assert_int_eq(name, "error", (int)f.error, 9);
    assert_mem_eq(name, "payload", f.payload, payload, sizeof(payload));
    btide_frame_destroy(&f);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_decoder_max_payload_boundary(void)
{
    const char *name = "decoder_max_payload_boundary";
    uint8_t payload_ok[] = {1, 2, 3, 4, 5};
    uint8_t payload_bad[] = {1, 2, 3, 4, 5, 6};

    uint8_t *ok = NULL;
    size_t ok_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_REQ, 0, payload_ok, (uint32_t)sizeof(payload_ok), &ok, &ok_len);
    assert_int_eq(name, "encode ok rc", rc, 0);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4096, 5);
    rc = btide_decoder_feed(&dec, ok, ok_len);
    assert_int_eq(name, "feed ok rc", rc, 0);
    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next ok rc", rc, 1);
    btide_frame_destroy(&f);
    btide_decoder_destroy(&dec);
    free(ok);

    uint8_t *bad = NULL;
    size_t bad_len = 0;
    rc = btide_frame_encode(BTIDE_MSG_REQ, 0, payload_bad, (uint32_t)sizeof(payload_bad), &bad, &bad_len);
    assert_int_eq(name, "encode bad rc", rc, 0);

    btide_decoder_init(&dec, 4096, 5);
    rc = btide_decoder_feed(&dec, bad, bad_len);
    assert_int_eq(name, "feed bad rc", rc, 0);
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next bad rc", rc, -1);
    btide_decoder_destroy(&dec);
    free(bad);
}

static void test_feed_limit_exactly_then_overflow(void)
{
    const char *name = "feed_limit_exactly_then_overflow";
    btide_decoder_t dec;
    btide_decoder_init(&dec, 16, BTIDE_FRAME_MAX_PAYLOAD);
    uint8_t buf[16];
    memset(buf, 0xaa, sizeof(buf));
    int rc = btide_decoder_feed(&dec, buf, sizeof(buf));
    assert_int_eq(name, "feed exact rc", rc, 0);
    uint8_t one = 0xbb;
    rc = btide_decoder_feed(&dec, &one, 1);
    assert_int_eq(name, "feed overflow rc", rc, -1);
    btide_decoder_destroy(&dec);
}

static void test_partial_payload_does_not_consume(void)
{
    const char *name = "partial_payload_does_not_consume";
    uint8_t payload[3] = {7, 8, 9};
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    int rc = btide_frame_encode(BTIDE_MSG_RES, 0, payload, (uint32_t)sizeof(payload), &enc, &enc_len);
    assert_int_eq(name, "encode rc", rc, 0);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 1024, BTIDE_FRAME_MAX_PAYLOAD);
    rc = btide_decoder_feed(&dec, enc, BTIDE_FRAME_HEADER_SIZE + 2);
    assert_int_eq(name, "feed1 rc", rc, 0);
    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next1 rc", rc, 0);

    rc = btide_decoder_feed(&dec, enc + BTIDE_FRAME_HEADER_SIZE + 2, 1);
    assert_int_eq(name, "feed2 rc", rc, 0);
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next2 rc", rc, 1);
    assert_mem_eq(name, "payload", f.payload, payload, sizeof(payload));
    btide_frame_destroy(&f);
    btide_decoder_destroy(&dec);
    free(enc);
}

static void test_multiple_zero_len_frames(void)
{
    const char *name = "multiple_zero_len_frames";
    uint8_t *a = NULL;
    size_t la = 0;
    uint8_t *b = NULL;
    size_t lb = 0;
    int rc = btide_frame_encode(BTIDE_MSG_PNG, 0, NULL, 0, &a, &la);
    assert_int_eq(name, "encode a rc", rc, 0);
    rc = btide_frame_encode(BTIDE_MSG_POG, 0, NULL, 0, &b, &lb);
    assert_int_eq(name, "encode b rc", rc, 0);

    uint8_t *mix = malloc(la + lb);
    memcpy(mix, a, la);
    memcpy(mix + la, b, lb);

    btide_decoder_t dec;
    btide_decoder_init(&dec, 1024, BTIDE_FRAME_MAX_PAYLOAD);
    rc = btide_decoder_feed(&dec, mix, la + lb);
    assert_int_eq(name, "feed rc", rc, 0);

    btide_frame_t f;
    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next1 rc", rc, 1);
    assert_int_eq(name, "msg1", (int)f.msg, BTIDE_MSG_PNG);
    btide_frame_destroy(&f);

    rc = btide_decoder_next(&dec, &f);
    assert_int_eq(name, "next2 rc", rc, 1);
    assert_int_eq(name, "msg2", (int)f.msg, BTIDE_MSG_POG);
    btide_frame_destroy(&f);

    btide_decoder_destroy(&dec);
    free(mix);
    free(a);
    free(b);
}

int main(void)
{
    test_roundtrip_empty_payload();
    test_roundtrip_small_payload();
    test_half_header_then_rest();
    test_half_payload_then_rest();
    test_sticky_two_frames();
    test_sticky_then_partial_second();
    test_invalid_magic();
    test_invalid_version();
    test_len_exceeds_max();
    test_feed_max_buf_limit();
    test_byte_by_byte();
    test_payload_with_nuls();
    test_encode_rejects_oversize_payload();
    test_next_returns_0_on_empty();
    test_feed_zero_bytes_is_noop();
    test_reserved_bytes_ignored();
    test_unknown_msg_passthrough();
    test_decoder_max_payload_boundary();
    test_feed_limit_exactly_then_overflow();
    test_partial_payload_does_not_consume();
    test_multiple_zero_len_frames();

    if (failures != 0) {
        fprintf(stderr, "FAILURES: %d\n", failures);
        return 1;
    }
    printf("OK\n");
    return 0;
}
