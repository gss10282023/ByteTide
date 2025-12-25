#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <netdb.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "../include/crypt/sha256.h"
#include "../include/io/slow_load.h"
#include "../include/net/codec.h"
#include "../include/phread/phread_pool.h"
#include "../include/struct/bpkg.h"
#include "../include/tree/fast_construction.h"
#include "../include/tree/slow_construction.h"
#include "../include/utils/tree_utils.h"

static void usage(FILE *out)
{
    fprintf(out,
            "Usage: btidectl --peer <host:port> [--peer <host:port> ...] --bpkg <path> [--out <dir>] [--concurrency N] [--delay-ms N] "
            "[--max-tx-buf <bytes>] [--verify-mode single|pool] [--strategy sequential|rarest] [--endgame-threshold N] [--metrics <path>]\n"
            "Outputs: <out>/<ident>/<filename> and <out>/<ident>/state.bin (auto resume).\n");
}

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void write_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)((v >> 24) & 0xff);
    p[1] = (uint8_t)((v >> 16) & 0xff);
    p[2] = (uint8_t)((v >> 8) & 0xff);
    p[3] = (uint8_t)(v & 0xff);
}

static const char *path_basename(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static int mkdir_p(const char *path)
{
    char tmp[PATH_MAX];
    if (strlen(path) >= sizeof(tmp)) {
        return -1;
    }
    strcpy(tmp, path);

    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0700) != 0 && errno != EEXIST) {
                return -1;
            }
            *p = '/';
        }
    }
    if (mkdir(tmp, 0700) != 0 && errno != EEXIST) {
        return -1;
    }
    return 0;
}

static size_t bitset_bytes(uint32_t nbits) { return (nbits + 7u) / 8u; }
static int bit_get(const uint8_t *bits, uint32_t i) { return (bits[i / 8u] & (uint8_t)(1u << (i % 8u))) != 0; }
static void bit_set(uint8_t *bits, uint32_t i) { bits[i / 8u] |= (uint8_t)(1u << (i % 8u)); }

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static uint64_t thread_cpu_ns(void)
{
#if defined(CLOCK_THREAD_CPUTIME_ID)
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) {
        return 0;
    }
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
#else
    return 0;
#endif
}

static int cmp_u64(const void *a, const void *b)
{
    uint64_t aa = *(const uint64_t *)a;
    uint64_t bb = *(const uint64_t *)b;
    return (aa > bb) - (aa < bb);
}

static const uint16_t *g_avail_count = NULL;

static int cmp_chunk_idx_sequential(const void *a, const void *b)
{
    uint32_t aa = *(const uint32_t *)a;
    uint32_t bb = *(const uint32_t *)b;
    return (aa > bb) - (aa < bb);
}

static int cmp_chunk_idx_rarest(const void *a, const void *b)
{
    uint32_t aa = *(const uint32_t *)a;
    uint32_t bb = *(const uint32_t *)b;
    uint16_t ca = g_avail_count ? g_avail_count[aa] : 0;
    uint16_t cb = g_avail_count ? g_avail_count[bb] : 0;
    if (ca != cb) {
        return (ca > cb) - (ca < cb);
    }
    return (aa > bb) - (aa < bb);
}

static double percentile_ms(uint64_t *vals_ns, size_t n, double p)
{
    if (n == 0) {
        return 0.0;
    }
    double rank = ceil(p * (double)n);
    size_t idx = (size_t)rank;
    if (idx == 0) {
        idx = 1;
    }
    idx -= 1;
    if (idx >= n) {
        idx = n - 1;
    }
    return (double)vals_ns[idx] / 1000000.0;
}

static int write_metrics_json(const char *path,
                              double throughput_mbps,
                              double p95_ms,
                              double p99_ms,
                              double cpu_pct,
                              double event_loop_cpu_pct,
                              double workers_cpu_pct,
                              double rss_mb,
                              uint32_t connections,
                              uint32_t concurrency,
                              uint32_t in_flight_peak,
                              const char *verify_mode)
{
    FILE *f = fopen(path, "w");
    if (!f) {
        return -1;
    }
    fprintf(f,
            "{\n"
            "  \"throughput_MBps\": %.3f,\n"
            "  \"p95_ms\": %.3f,\n"
            "  \"p99_ms\": %.3f,\n"
            "  \"cpu_pct\": %.2f,\n"
            "  \"event_loop_cpu_pct\": %.2f,\n"
            "  \"workers_cpu_pct\": %.2f,\n"
            "  \"rss_mb\": %.2f,\n"
            "  \"connections\": %u,\n"
            "  \"concurrency\": %u,\n"
            "  \"in_flight_requests_peak\": %u,\n"
            "  \"verify_mode\": \"%s\"\n"
            "}\n",
            throughput_mbps,
            p95_ms,
            p99_ms,
            cpu_pct,
            event_loop_cpu_pct,
            workers_cpu_pct,
            rss_mb,
            connections,
            concurrency,
            in_flight_peak,
            verify_mode ? verify_mode : "unknown");
    fclose(f);
    return 0;
}

static void update_in_flight_peak(uint32_t in_flight_total, uint32_t concurrency, uint32_t *peak_in_flight)
{
    if (!peak_in_flight) {
        return;
    }
    if (in_flight_total <= *peak_in_flight) {
        return;
    }
    *peak_in_flight = in_flight_total;
    fprintf(stderr, "[btidectl] in_flight_requests_peak=%u\n", (unsigned)*peak_in_flight);
    if (concurrency != 0 && *peak_in_flight >= concurrency) {
        fprintf(stderr, "[btidectl] pipeline saturated (concurrency=%u)\n", (unsigned)concurrency);
    }
}

static int send_all(int fd, const uint8_t *buf, size_t len)
{
    size_t off = 0;
    while (off < len) {
        ssize_t n = send(fd, buf + off, len - off, 0);
        if (n > 0) {
            off += (size_t)n;
            continue;
        }
        if (n < 0 && errno == EINTR) {
            continue;
        }
        perror("send");
        return -1;
    }
    return 0;
}

static int recv_one_frame(int fd, btide_decoder_t *dec, btide_frame_t *out)
{
    uint8_t buf[4096];
    while (1) {
        int rc = btide_decoder_next(dec, out);
        if (rc == 1) {
            return 0;
        }
        if (rc < 0) {
            return -1;
        }

        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n > 0) {
            if (btide_decoder_feed(dec, buf, (size_t)n) != 0) {
                return -1;
            }
            continue;
        }
        if (n == 0) {
            fprintf(stderr, "peer disconnected\n");
            return -1;
        }
        if (errno == EINTR) {
            continue;
        }
        perror("recv");
        return -1;
    }
}

static int connect_peer(const char *peer, int *out_fd)
{
    const char *colon = strrchr(peer, ':');
    if (!colon || colon == peer || *(colon + 1) == '\0') {
        return -1;
    }

    char host[256];
    char port[16];
    size_t hostlen = (size_t)(colon - peer);
    if (hostlen >= sizeof(host)) {
        return -1;
    }
    memcpy(host, peer, hostlen);
    host[hostlen] = '\0';
    strncpy(port, colon + 1, sizeof(port) - 1);
    port[sizeof(port) - 1] = '\0';

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *res = NULL;
    int rc = getaddrinfo(host, port, &hints, &res);
    if (rc != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rc));
        return -1;
    }

    int fd = -1;
    for (struct addrinfo *ai = res; ai; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) {
            continue;
        }
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0) {
            break;
        }
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);

    if (fd < 0) {
        return -1;
    }
    *out_fd = fd;
    return 0;
}

static int connect_peer_retry(const char *peer, int *out_fd, int attempts, uint32_t delay_ms)
{
    for (int i = 0; i < attempts; i++) {
        if (connect_peer(peer, out_fd) == 0) {
            return 0;
        }
        usleep((useconds_t)delay_ms * 1000u);
    }
    return -1;
}

typedef struct peer_conn {
    const char *addr;
    int fd;
    int alive;
    btide_decoder_t dec;

    uint8_t *tx_buf;
    size_t tx_len;
    size_t tx_off;
    size_t tx_cap;
    size_t max_tx_buf;

    uint8_t *have_bits;
    size_t have_nbytes;

    uint32_t in_flight;
} peer_conn_t;

static void bit_clear(uint8_t *bits, uint32_t i) { bits[i / 8u] &= (uint8_t) ~(1u << (i % 8u)); }

typedef struct verify_result {
    uint32_t idx;
    uint32_t off;
    uint32_t sz;
    int ok;
    uint8_t *payload; /* owned by consumer; NULL when !ok */
} verify_result_t;

typedef struct verify_queue {
    pthread_mutex_t lock;
    pthread_cond_t not_full;

    verify_result_t *items;
    size_t cap;
    size_t head;
    size_t tail;
    size_t len;

    int closed;
    int notify_fd;
} verify_queue_t;

typedef struct verify_job {
    verify_queue_t *out;
    uint32_t idx;
    uint32_t off;
    uint32_t sz;
    char expected_hash[SHA256_CHUNK_SZ + 1];
    uint8_t *payload; /* owns frame payload buffer */
} verify_job_t;

static int verify_queue_init(verify_queue_t *q, size_t cap, int notify_fd)
{
    memset(q, 0, sizeof(*q));
    q->cap = cap;
    q->notify_fd = notify_fd;
    if (pthread_mutex_init(&q->lock, NULL) != 0) {
        return -1;
    }
    if (pthread_cond_init(&q->not_full, NULL) != 0) {
        pthread_mutex_destroy(&q->lock);
        return -1;
    }
    q->items = calloc(cap, sizeof(*q->items));
    if (!q->items) {
        pthread_cond_destroy(&q->not_full);
        pthread_mutex_destroy(&q->lock);
        return -1;
    }
    return 0;
}

static void verify_queue_close(verify_queue_t *q)
{
    if (!q) {
        return;
    }
    pthread_mutex_lock(&q->lock);
    q->closed = 1;
    pthread_cond_broadcast(&q->not_full);
    pthread_mutex_unlock(&q->lock);
}

static void verify_queue_destroy(verify_queue_t *q)
{
    if (!q) {
        return;
    }
    verify_queue_close(q);
    pthread_cond_destroy(&q->not_full);
    pthread_mutex_destroy(&q->lock);
    free(q->items);
    q->items = NULL;
}

static int verify_queue_push(verify_queue_t *q, const verify_result_t *res)
{
    pthread_mutex_lock(&q->lock);
    while (!q->closed && q->len == q->cap) {
        pthread_cond_wait(&q->not_full, &q->lock);
    }
    if (q->closed) {
        pthread_mutex_unlock(&q->lock);
        return -1;
    }
    q->items[q->tail] = *res;
    q->tail = (q->tail + 1) % q->cap;
    q->len++;
    pthread_mutex_unlock(&q->lock);

    if (q->notify_fd >= 0) {
        uint8_t b = 0;
        (void)write(q->notify_fd, &b, 1);
    }
    return 0;
}

static int verify_queue_pop(verify_queue_t *q, verify_result_t *out)
{
    pthread_mutex_lock(&q->lock);
    if (q->len == 0) {
        pthread_mutex_unlock(&q->lock);
        return 0;
    }
    *out = q->items[q->head];
    q->head = (q->head + 1) % q->cap;
    q->len--;
    pthread_cond_signal(&q->not_full);
    pthread_mutex_unlock(&q->lock);
    return 1;
}

static void verify_worker(void *arg)
{
    verify_job_t *job = arg;
    if (!job) {
        return;
    }

    verify_result_t res;
    memset(&res, 0, sizeof(res));
    res.idx = job->idx;
    res.off = job->off;
    res.sz = job->sz;

    const uint8_t *data = job->payload + BTIDE_REQ_PAYLOAD_SIZE;
    char got_hash[SHA256_CHUNK_SZ + 1];
    calculate_sha256((const char *)data, job->sz, got_hash);

    res.ok = (strncmp(got_hash, job->expected_hash, SHA256_CHUNK_SZ) == 0);
    if (res.ok) {
        res.payload = job->payload;
    } else {
        free(job->payload);
        res.payload = NULL;
    }

    if (verify_queue_push(job->out, &res) != 0) {
        free(res.payload);
    }
    free(job);
}

static int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        return -1;
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        return -1;
    }
    return 0;
}

static int peer_tx_ensure(peer_conn_t *peer, size_t need)
{
    if (need <= peer->tx_cap) {
        return 0;
    }
    size_t new_cap = peer->tx_cap ? peer->tx_cap : 4096;
    while (new_cap < need) {
        if (new_cap > SIZE_MAX / 2) {
            return -1;
        }
        new_cap *= 2;
    }
    uint8_t *p = realloc(peer->tx_buf, new_cap);
    if (!p) {
        return -1;
    }
    peer->tx_buf = p;
    peer->tx_cap = new_cap;
    return 0;
}

static int peer_queue_bytes(peer_conn_t *peer, const uint8_t *bytes, size_t n)
{
    if (n == 0) {
        return 0;
    }
    if (peer->tx_len > peer->max_tx_buf || n > peer->max_tx_buf - peer->tx_len) {
        fprintf(stderr,
                "[btidectl] tx buffer overflow (peer=%s fd=%d max=%zu)\n",
                peer->addr ? peer->addr : "unknown",
                peer->fd,
                peer->max_tx_buf);
        return -1;
    }
    if (peer_tx_ensure(peer, peer->tx_len + n) != 0) {
        return -1;
    }
    memcpy(peer->tx_buf + peer->tx_len, bytes, n);
    peer->tx_len += n;
    return 0;
}

static int peer_queue_frame(peer_conn_t *peer, uint16_t msg, uint16_t error, const uint8_t *payload, uint32_t len)
{
    uint8_t *bytes = NULL;
    size_t out_len = 0;
    if (btide_frame_encode(msg, error, payload, len, &bytes, &out_len) != 0) {
        return -1;
    }
    int rc = peer_queue_bytes(peer, bytes, out_len);
    free(bytes);
    return rc;
}

static int peer_flush(peer_conn_t *peer)
{
    while (peer->tx_off < peer->tx_len) {
        ssize_t n = send(peer->fd, peer->tx_buf + peer->tx_off, peer->tx_len - peer->tx_off, 0);
        if (n > 0) {
            peer->tx_off += (size_t)n;
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return 0;
        }
        if (n < 0 && errno == EINTR) {
            continue;
        }
        return -1;
    }

    peer->tx_off = 0;
    peer->tx_len = 0;
    return 0;
}

static void peer_close(peer_conn_t *peer)
{
    if (!peer) {
        return;
    }
    if (peer->fd >= 0) {
        close(peer->fd);
    }
    peer->fd = -1;
    peer->alive = 0;
    btide_decoder_destroy(&peer->dec);
    free(peer->tx_buf);
    peer->tx_buf = NULL;
    peer->tx_len = 0;
    peer->tx_off = 0;
    peer->tx_cap = 0;
    free(peer->have_bits);
    peer->have_bits = NULL;
    peer->have_nbytes = 0;
    peer->in_flight = 0;
}

static int peer_handshake_and_have(int fd, const Bpkg_obj *obj, uint8_t **out_bits, size_t *out_nbytes)
{
    if (!obj || !out_bits || !out_nbytes) {
        return -1;
    }

    fprintf(stderr, "[btidectl] HS TCP_CONNECTED -> WAIT_ACP (fd=%d)\n", fd);

    size_t want_nbytes = bitset_bytes(obj->nchunks);
    uint8_t *have = calloc(want_nbytes, 1);
    if (!have) {
        return -1;
    }

    btide_decoder_t dec;
    btide_decoder_init(&dec, 4 * 1024 * 1024, BTIDE_FRAME_MAX_PAYLOAD);

    btide_frame_t frame;
    memset(&frame, 0, sizeof(frame));
    uint8_t *ack = NULL;
    size_t ack_len = 0;
    uint8_t *have_req = NULL;
    size_t have_req_len = 0;

    if (recv_one_frame(fd, &dec, &frame) != 0) {
        goto fail;
    }
    if (frame.msg != BTIDE_MSG_ACP) {
        fprintf(stderr, "unexpected handshake msg: 0x%04x\n", frame.msg);
        goto fail;
    }
    btide_frame_destroy(&frame);

    fprintf(stderr, "[btidectl] HS WAIT_ACP -> ESTABLISHED (recv ACP / send ACK, fd=%d)\n", fd);

    if (btide_frame_encode(BTIDE_MSG_ACK, BTIDE_EOK, NULL, 0, &ack, &ack_len) != 0) {
        goto fail;
    }
    if (send_all(fd, ack, ack_len) != 0) {
        goto fail;
    }
    free(ack);
    ack = NULL;

    if (btide_frame_encode(BTIDE_MSG_HAVE, BTIDE_EOK, NULL, 0, &have_req, &have_req_len) != 0) {
        goto fail;
    }
    if (send_all(fd, have_req, have_req_len) != 0) {
        goto fail;
    }
    free(have_req);
    have_req = NULL;

    if (recv_one_frame(fd, &dec, &frame) != 0) {
        goto fail;
    }
    if (frame.msg != BTIDE_MSG_HAVE) {
        fprintf(stderr, "unexpected HAVE msg: 0x%04x\n", frame.msg);
        goto fail;
    }
    if (frame.error != BTIDE_EOK) {
        fprintf(stderr, "HAVE error: %u\n", frame.error);
        goto fail;
    }

    size_t want_len = (size_t)BTIDE_IDENT_MAX_LEN + 4u + want_nbytes;
    if (frame.len != (uint32_t)want_len) {
        fprintf(stderr, "bad HAVE length\n");
        goto fail;
    }

    char ident[BTIDE_IDENT_MAX_LEN + 1];
    memcpy(ident, frame.payload, BTIDE_IDENT_MAX_LEN);
    ident[BTIDE_IDENT_MAX_LEN] = '\0';
    if (strcmp(ident, obj->ident) != 0) {
        fprintf(stderr, "peer ident mismatch\n");
        goto fail;
    }

    uint32_t nchunks = read_be32(frame.payload + BTIDE_IDENT_MAX_LEN);
    if (nchunks != obj->nchunks) {
        fprintf(stderr, "peer nchunks mismatch\n");
        goto fail;
    }

    memcpy(have, frame.payload + BTIDE_IDENT_MAX_LEN + 4u, want_nbytes);
    btide_frame_destroy(&frame);
    btide_decoder_destroy(&dec);

    *out_bits = have;
    *out_nbytes = want_nbytes;
    return 0;

fail:
    btide_frame_destroy(&frame);
    btide_decoder_destroy(&dec);
    free(ack);
    free(have_req);
    free(have);
    return -1;
}

static int write_state(int fd, const uint8_t *state, size_t nbytes)
{
    if (pwrite(fd, state, nbytes, 0) != (ssize_t)nbytes) {
        return -1;
    }
    if (fsync(fd) != 0) {
        return -1;
    }
    return 0;
}

static int preallocate_file(int fd, uint32_t size)
{
    if (ftruncate(fd, (off_t)size) != 0) {
        return -1;
    }
    return 0;
}

static uint32_t find_chunk_index_by_hash(Chunk **chunks, uint32_t nchunks, const char *hash)
{
    if (!chunks || !hash) {
        return UINT32_MAX;
    }
    for (uint32_t i = 0; i < nchunks; i++) {
        if (!chunks[i] || !chunks[i]->hash) {
            continue;
        }
        if (strcmp(chunks[i]->hash, hash) == 0) {
            return i;
        }
    }
    return UINT32_MAX;
}

static int queue_chunk_req(peer_conn_t *peer, const Bpkg_obj *obj, const Chunk *chunk)
{
    if (!peer || !obj || !chunk || !chunk->hash) {
        return -1;
    }
    uint8_t payload[BTIDE_REQ_PAYLOAD_SIZE];
    write_be32(payload + 0, chunk->offset);
    write_be32(payload + 4, chunk->size);
    memset(payload + 8, 0, BTIDE_HASH_HEX_LEN + BTIDE_IDENT_MAX_LEN);
    memcpy(payload + 8, chunk->hash, BTIDE_HASH_HEX_LEN);
    strncpy((char *)(payload + 8 + BTIDE_HASH_HEX_LEN), obj->ident, BTIDE_IDENT_MAX_LEN - 1);

    return peer_queue_frame(peer, BTIDE_MSG_REQ, BTIDE_EOK, payload, BTIDE_REQ_PAYLOAD_SIZE);
}

static int choose_peer_for_chunk(peer_conn_t *peers, size_t peer_count, uint32_t chunk_idx)
{
    int best = -1;
    uint32_t best_inflight = UINT32_MAX;
    for (size_t i = 0; i < peer_count; i++) {
        if (!peers[i].alive) {
            continue;
        }
        if (!bit_get(peers[i].have_bits, chunk_idx)) {
            continue;
        }
        if (peers[i].in_flight < best_inflight) {
            best = (int)i;
            best_inflight = peers[i].in_flight;
        }
    }
    return best;
}

typedef struct download_ctx {
    int payload_fd;
    int state_fd;
    uint8_t *state;
    size_t state_nbytes;
    Chunk **chunks;
    uint32_t nchunks;

    uint8_t *retries;
    uint32_t *queue;
    size_t queue_cap;
    uint32_t *qt;

    uint64_t *sent_ns;
    uint64_t *lat_ns;
    uint32_t remaining;
    uint32_t *done;

    uint8_t *verifying;
    uint32_t *verify_inflight;

    uint32_t delay_ms;
} download_ctx_t;

static void drain_fd(int fd)
{
    uint8_t buf[256];
    while (1) {
        ssize_t n = read(fd, buf, sizeof(buf));
        if (n > 0) {
            continue;
        }
        if (n < 0 && (errno == EINTR)) {
            continue;
        }
        break;
    }
}

static int drain_verify_results(verify_queue_t *q, download_ctx_t *ctx)
{
    verify_result_t res;
    while (verify_queue_pop(q, &res) == 1) {
        if (*ctx->verify_inflight != 0) {
            (*ctx->verify_inflight)--;
        }
        if (ctx->verifying[res.idx] != 0) {
            ctx->verifying[res.idx]--;
        }

        if (bit_get(ctx->state, res.idx)) {
            free(res.payload);
            continue;
        }

        if (!res.ok) {
            fprintf(stderr, "hash mismatch; retrying chunk\n");
            if (ctx->retries[res.idx]++ >= 3) {
                fprintf(stderr, "too many retries for chunk\n");
                free(res.payload);
                return -1;
            }
            if (*ctx->qt >= ctx->queue_cap) {
                fprintf(stderr, "retry queue overflow\n");
                free(res.payload);
                return -1;
            }
            ctx->queue[(*ctx->qt)++] = res.idx;
            free(res.payload);
            continue;
        }

        const uint8_t *data = res.payload + BTIDE_REQ_PAYLOAD_SIZE;
        if (pwrite(ctx->payload_fd, data, res.sz, (off_t)res.off) != (ssize_t)res.sz) {
            perror("pwrite payload");
            free(res.payload);
            return -1;
        }
        if (fsync(ctx->payload_fd) != 0) {
            perror("fsync payload");
            free(res.payload);
            return -1;
        }

        bit_set(ctx->state, res.idx);
        if (write_state(ctx->state_fd, ctx->state, ctx->state_nbytes) != 0) {
            perror("write state");
            free(res.payload);
            return -1;
        }

        if (ctx->lat_ns && *ctx->done < ctx->remaining && ctx->sent_ns[res.idx] != 0) {
            uint64_t now = now_ns();
            ctx->lat_ns[*ctx->done] = now - ctx->sent_ns[res.idx];
        }
        (*ctx->done)++;

        free(res.payload);
        if (ctx->delay_ms != 0) {
            usleep((useconds_t)ctx->delay_ms * 1000u);
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    const char **peer_addrs = NULL;
    size_t peer_count = 0;
    size_t peer_cap = 0;
    const char *bpkg_path = NULL;
    const char *out_dir = "data";
    uint32_t concurrency = 16;
    uint32_t delay_ms = 0;
    size_t max_tx_buf = 4u * 1024u * 1024u;
    const char *verify_mode = "pool";
    const char *strategy = "sequential";
    uint32_t endgame_threshold = 8;
    const char *metrics_path = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--peer") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            const char *addr = argv[++i];
            if (peer_count == peer_cap) {
                size_t new_cap = peer_cap ? peer_cap * 2 : 4;
                const char **new_addrs = realloc(peer_addrs, new_cap * sizeof(*new_addrs));
                if (!new_addrs) {
                    perror("realloc peers");
                    free(peer_addrs);
                    return 1;
                }
                peer_addrs = new_addrs;
                peer_cap = new_cap;
            }
            peer_addrs[peer_count++] = addr;
        } else if (strcmp(argv[i], "--bpkg") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            bpkg_path = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            out_dir = argv[++i];
        } else if (strcmp(argv[i], "--concurrency") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            concurrency = (uint32_t)strtoul(argv[++i], NULL, 10);
            if (concurrency == 0) {
                fprintf(stderr, "invalid --concurrency\n");
                free(peer_addrs);
                return 1;
            }
        } else if (strcmp(argv[i], "--delay-ms") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            delay_ms = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--max-tx-buf") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            char *end = NULL;
            errno = 0;
            unsigned long v = strtoul(argv[++i], &end, 10);
            if (errno != 0 || !end || *end != '\0' || v == 0) {
                fprintf(stderr, "invalid --max-tx-buf\n");
                free(peer_addrs);
                return 1;
            }
            max_tx_buf = (size_t)v;
        } else if (strcmp(argv[i], "--verify-mode") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            verify_mode = argv[++i];
            if (strcmp(verify_mode, "single") != 0 && strcmp(verify_mode, "pool") != 0) {
                fprintf(stderr, "invalid --verify-mode (use single|pool)\n");
                free(peer_addrs);
                return 1;
            }
        } else if (strcmp(argv[i], "--strategy") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            strategy = argv[++i];
            if (strcmp(strategy, "sequential") != 0 && strcmp(strategy, "rarest") != 0) {
                fprintf(stderr, "invalid --strategy (use sequential|rarest)\n");
                free(peer_addrs);
                return 1;
            }
        } else if (strcmp(argv[i], "--endgame-threshold") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            endgame_threshold = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--metrics") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                free(peer_addrs);
                return 1;
            }
            metrics_path = argv[++i];
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(stdout);
            free(peer_addrs);
            return 0;
        } else {
            fprintf(stderr, "unknown arg: %s\n", argv[i]);
            usage(stderr);
            free(peer_addrs);
            return 1;
        }
    }

    if (peer_count == 0 || !bpkg_path) {
        usage(stderr);
        free(peer_addrs);
        return 1;
    }

    Bpkg_obj *obj = handle_file_operations(bpkg_path);
    pass_chunk_descriptor = 0;
    if (!obj) {
        fprintf(stderr, "failed to load bpkg: %s\n", bpkg_path);
        free(peer_addrs);
        return 1;
    }

    Chunk **chunks = chunk_list_to_array(obj->chunks);
    if (!chunks) {
        bpkg_obj_destroy(obj);
        free(peer_addrs);
        return 1;
    }

    char pkg_dir[PATH_MAX];
    if (snprintf(pkg_dir, sizeof(pkg_dir), "%s/%s", out_dir, obj->ident) >= (int)sizeof(pkg_dir)) {
        fprintf(stderr, "output path too long\n");
        free(chunks);
        bpkg_obj_destroy(obj);
        free(peer_addrs);
        return 1;
    }
    if (mkdir_p(pkg_dir) != 0) {
        perror("mkdir");
        free(chunks);
        bpkg_obj_destroy(obj);
        free(peer_addrs);
        return 1;
    }

    const char *fname = path_basename(obj->filename);

    char payload_path[PATH_MAX];
    if (snprintf(payload_path, sizeof(payload_path), "%s/%s", pkg_dir, fname) >= (int)sizeof(payload_path)) {
        fprintf(stderr, "payload path too long\n");
        free(chunks);
        bpkg_obj_destroy(obj);
        free(peer_addrs);
        return 1;
    }

    char state_path[PATH_MAX];
    if (snprintf(state_path, sizeof(state_path), "%s/state.bin", pkg_dir) >= (int)sizeof(state_path)) {
        fprintf(stderr, "state path too long\n");
        free(chunks);
        bpkg_obj_destroy(obj);
        free(peer_addrs);
        return 1;
    }

    int payload_fd = open(payload_path, O_RDWR | O_CREAT, 0600);
    if (payload_fd < 0) {
        perror("open payload");
        free(chunks);
        bpkg_obj_destroy(obj);
        free(peer_addrs);
        return 1;
    }
    if (preallocate_file(payload_fd, obj->size) != 0) {
        perror("ftruncate payload");
        close(payload_fd);
        free(chunks);
        bpkg_obj_destroy(obj);
        free(peer_addrs);
        return 1;
    }

    size_t state_nbytes = bitset_bytes(obj->nchunks);
    uint8_t *state = calloc(state_nbytes, 1);
    if (!state) {
        perror("calloc state");
        close(payload_fd);
        free(chunks);
        bpkg_obj_destroy(obj);
        free(peer_addrs);
        return 1;
    }

    int state_fd = open(state_path, O_RDWR | O_CREAT, 0600);
    if (state_fd < 0) {
        perror("open state");
        free(state);
        close(payload_fd);
        free(chunks);
        bpkg_obj_destroy(obj);
        free(peer_addrs);
        return 1;
    }

    struct stat st;
    if (fstat(state_fd, &st) == 0 && st.st_size == (off_t)state_nbytes) {
        if (pread(state_fd, state, state_nbytes, 0) != (ssize_t)state_nbytes) {
            perror("read state");
            close(state_fd);
            free(state);
            close(payload_fd);
            free(chunks);
            bpkg_obj_destroy(obj);
            free(peer_addrs);
            return 1;
        }
    } else {
        if (ftruncate(state_fd, (off_t)state_nbytes) != 0) {
            perror("ftruncate state");
            close(state_fd);
            free(state);
            close(payload_fd);
            free(chunks);
            bpkg_obj_destroy(obj);
            free(peer_addrs);
            return 1;
        }
        if (write_state(state_fd, state, state_nbytes) != 0) {
            perror("write state");
            close(state_fd);
            free(state);
            close(payload_fd);
            free(chunks);
            bpkg_obj_destroy(obj);
            free(peer_addrs);
            return 1;
        }
    }

    uint32_t remaining = 0;
    uint64_t bytes_todo = 0;
    for (uint32_t i = 0; i < obj->nchunks; i++) {
        if (!bit_get(state, i)) {
            remaining++;
            bytes_todo += chunks[i]->size;
        }
    }

    if (remaining == 0) {
        fprintf(stderr, "nothing to do (already complete)\n");
    }

    peer_conn_t *peers = NULL;
    struct pollfd *pfds = NULL;
    uint16_t *avail_count = NULL;
    uint8_t *inflight = NULL;
    uint8_t *verifying = NULL;
    uint8_t *retries = NULL;
    uint32_t *req_mask = NULL;
    uint32_t *queue = NULL;
    size_t queue_cap = 0;
    uint32_t qh = 0, qt = 0;
    size_t connected = 0;
    uint32_t connections = 0;
    uint32_t done = 0;
    uint32_t in_flight_total = 0;
    uint32_t peak_in_flight = 0;
    uint32_t verify_inflight = 0;
    thread_pool_t *verify_pool = NULL;
    verify_queue_t verify_q;
    memset(&verify_q, 0, sizeof(verify_q));
    int verify_pipe[2] = {-1, -1};
    int use_verify_pool = (strcmp(verify_mode, "pool") == 0);
    int verify_q_inited = 0;
    int peers_shutdown = 0;
    int exit_code = 0;
    uint64_t start_ns = now_ns();
    uint64_t main_cpu_start_ns = thread_cpu_ns();
    uint64_t end_download_ns = start_ns;
    uint64_t *sent_ns = NULL;
    uint64_t *lat_ns = remaining ? malloc((size_t)remaining * sizeof(*lat_ns)) : NULL;

    if (remaining != 0 && !lat_ns) {
        perror("alloc metrics");
        exit_code = 1;
        goto download_cleanup;
    }

    if (remaining != 0) {
        if (peer_count > 32) {
            fprintf(stderr, "too many peers (max 32)\n");
            exit_code = 1;
            goto download_cleanup;
        }

        peers = calloc(peer_count, sizeof(*peers));
        if (!peers) {
            perror("calloc peers");
            exit_code = 1;
            goto download_cleanup;
        }
        for (size_t i = 0; i < peer_count; i++) {
            peers[i].addr = peer_addrs[i];
            peers[i].fd = -1;
            peers[i].alive = 0;
            peers[i].max_tx_buf = max_tx_buf;
        }

        for (size_t i = 0; i < peer_count; i++) {
            int pfd = -1;
            if (connect_peer_retry(peer_addrs[i], &pfd, 50, 100) != 0) {
                fprintf(stderr, "connect failed: %s\n", peer_addrs[i]);
                continue;
            }

            uint8_t *have_bits = NULL;
            size_t have_nbytes = 0;
            if (peer_handshake_and_have(pfd, obj, &have_bits, &have_nbytes) != 0) {
                fprintf(stderr, "handshake/HAVE failed: %s\n", peer_addrs[i]);
                close(pfd);
                continue;
            }
            if (set_nonblocking(pfd) != 0) {
                perror("nonblocking peer");
                close(pfd);
                free(have_bits);
                continue;
            }

            peers[i].fd = pfd;
            peers[i].alive = 1;
            peers[i].have_bits = have_bits;
            peers[i].have_nbytes = have_nbytes;
            peers[i].in_flight = 0;
            btide_decoder_init(&peers[i].dec, 4 * 1024 * 1024, BTIDE_FRAME_MAX_PAYLOAD);
            connected++;
        }

        if (connected == 0) {
            fprintf(stderr, "no peers connected\n");
            exit_code = 1;
            goto download_cleanup;
        }
        connections = (uint32_t)connected;

        avail_count = calloc(obj->nchunks, sizeof(*avail_count));
        if (!avail_count) {
            perror("calloc avail_count");
            exit_code = 1;
            goto download_cleanup;
        }
        for (uint32_t i = 0; i < obj->nchunks; i++) {
            if (bit_get(state, i)) {
                continue;
            }
            uint16_t cnt = 0;
            for (size_t p = 0; p < peer_count; p++) {
                if (!peers[p].alive) {
                    continue;
                }
                if (bit_get(peers[p].have_bits, i)) {
                    cnt++;
                }
            }
            avail_count[i] = cnt;
            if (cnt == 0) {
                fprintf(stderr, "no peer has chunk %u\n", i);
                exit_code = 1;
                goto download_cleanup;
            }
        }

        queue_cap = (size_t)obj->nchunks * 4u;
        if (obj->nchunks == 0 || queue_cap / 4u != (size_t)obj->nchunks) {
            fprintf(stderr, "invalid queue capacity\n");
            exit_code = 1;
            goto download_cleanup;
        }
        queue = malloc(sizeof(*queue) * queue_cap);
        if (!queue) {
            perror("malloc queue");
            exit_code = 1;
            goto download_cleanup;
        }

        qh = 0;
        qt = 0;
        for (uint32_t i = 0; i < obj->nchunks; i++) {
            if (!bit_get(state, i)) {
                queue[qt++] = i;
            }
        }

        if (strcmp(strategy, "rarest") == 0) {
            g_avail_count = avail_count;
            qsort(queue, qt, sizeof(*queue), cmp_chunk_idx_rarest);
        } else {
            qsort(queue, qt, sizeof(*queue), cmp_chunk_idx_sequential);
        }

        inflight = calloc(obj->nchunks, 1);
        verifying = calloc(obj->nchunks, 1);
        retries = calloc(obj->nchunks, 1);
        req_mask = calloc(obj->nchunks, sizeof(*req_mask));
        sent_ns = calloc(obj->nchunks, sizeof(*sent_ns));
        pfds = calloc(peer_count + 1, sizeof(*pfds));
        if (!inflight || !verifying || !retries || !req_mask || !sent_ns || !pfds) {
            perror("alloc download state");
            exit_code = 1;
            goto download_cleanup;
        }

        if (use_verify_pool) {
            if (pipe(verify_pipe) != 0) {
                perror("pipe");
                exit_code = 1;
                goto download_cleanup;
            }
            if (set_nonblocking(verify_pipe[0]) != 0 || set_nonblocking(verify_pipe[1]) != 0) {
                perror("nonblocking pipe");
                exit_code = 1;
                goto download_cleanup;
            }

            size_t qcap = (size_t)concurrency * 4u;
            if (qcap < 32) {
                qcap = 32;
            }
            if (qcap > 65536) {
                qcap = 65536;
            }
            if (verify_queue_init(&verify_q, qcap, verify_pipe[1]) != 0) {
                perror("verify queue init");
                exit_code = 1;
                goto download_cleanup;
            }
            verify_q_inited = 1;

            int pool_cap = (int)qcap;
            verify_pool = thread_pool_create(pool_cap);
            if (!verify_pool) {
                fprintf(stderr, "thread pool init failed\n");
                exit_code = 1;
                goto download_cleanup;
            }
        }

        download_ctx_t dctx;
        memset(&dctx, 0, sizeof(dctx));
        dctx.payload_fd = payload_fd;
        dctx.state_fd = state_fd;
        dctx.state = state;
        dctx.state_nbytes = state_nbytes;
        dctx.chunks = chunks;
        dctx.nchunks = obj->nchunks;
        dctx.retries = retries;
        dctx.queue = queue;
        dctx.queue_cap = queue_cap;
        dctx.qt = &qt;
        dctx.sent_ns = sent_ns;
        dctx.lat_ns = lat_ns;
        dctx.remaining = remaining;
        dctx.done = &done;
        dctx.verifying = verifying;
        dctx.verify_inflight = &verify_inflight;
        dctx.delay_ms = delay_ms;

        while (done < remaining || verify_inflight != 0) {
            if (use_verify_pool) {
                drain_fd(verify_pipe[0]);
                if (verify_q_inited && drain_verify_results(&verify_q, &dctx) != 0) {
                    exit_code = 1;
                    goto download_cleanup;
                }
                if (!peers_shutdown && done >= remaining) {
                    for (size_t i = 0; i < peer_count; i++) {
                        peer_close(&peers[i]);
                    }
                    connected = 0;
                    peers_shutdown = 1;
                }
            }

            uint32_t left = remaining - done;
            int endgame_active = (endgame_threshold != 0 && connections > 1 && left <= endgame_threshold);

            if (done >= remaining) {
                endgame_active = 0;
            }

            if (!endgame_active) {
                while (done < remaining && in_flight_total < concurrency && verify_inflight < concurrency && qh < qt) {
                    uint32_t idx = queue[qh++];
                    if (bit_get(state, idx) || inflight[idx] != 0 || verifying[idx] != 0) {
                        continue;
                    }
                    int pidx = choose_peer_for_chunk(peers, peer_count, idx);
                    if (pidx < 0) {
                        fprintf(stderr, "no available peer for chunk %u\n", idx);
                        exit_code = 1;
                        goto download_cleanup;
                    }
                    if (strcmp(strategy, "rarest") == 0) {
                        fprintf(stderr,
                                "[btidectl] rarest-first: chunk=%u avail=%u peer=%s\n",
                                idx,
                                (unsigned)avail_count[idx],
                                peers[pidx].addr ? peers[pidx].addr : "unknown");
                    }
                    if (queue_chunk_req(&peers[pidx], obj, chunks[idx]) != 0) {
                        fprintf(stderr, "queue REQ failed\n");
                        exit_code = 1;
                        goto download_cleanup;
                    }
                    if (sent_ns[idx] == 0) {
                        sent_ns[idx] = now_ns();
                    }
                    inflight[idx]++;
                    req_mask[idx] |= (1u << pidx);
                    peers[pidx].in_flight++;
                    in_flight_total++;
                    update_in_flight_peak(in_flight_total, concurrency, &peak_in_flight);
                }
            } else {
                int scheduled = 0;
                for (uint32_t qi = 0; qi < qt && in_flight_total < concurrency && verify_inflight < concurrency; qi++) {
                    uint32_t idx = queue[qi];
                    if (bit_get(state, idx) || verifying[idx] != 0) {
                        continue;
                    }
                    for (size_t p = 0; p < peer_count && in_flight_total < concurrency && verify_inflight < concurrency; p++) {
                        if (!peers[p].alive) {
                            continue;
                        }
                        if (!bit_get(peers[p].have_bits, idx)) {
                            continue;
                        }
                        if (req_mask[idx] & (1u << p)) {
                            continue;
                        }
                        fprintf(stderr,
                                "[btidectl] endgame: dup chunk=%u peer=%s\n",
                                idx,
                                peers[p].addr ? peers[p].addr : "unknown");
                        if (queue_chunk_req(&peers[p], obj, chunks[idx]) != 0) {
                            fprintf(stderr, "queue REQ failed\n");
                            exit_code = 1;
                            goto download_cleanup;
                        }
                        if (sent_ns[idx] == 0) {
                            sent_ns[idx] = now_ns();
                        }
                        inflight[idx]++;
                        req_mask[idx] |= (1u << p);
                        peers[p].in_flight++;
                        in_flight_total++;
                        scheduled = 1;
                        update_in_flight_peak(in_flight_total, concurrency, &peak_in_flight);
                    }
                }
                if (!scheduled && in_flight_total == 0 && verify_inflight == 0) {
                    fprintf(stderr, "stuck: cannot schedule any request\n");
                    exit_code = 1;
                    goto download_cleanup;
                }
            }

            if (in_flight_total == 0 && verify_inflight == 0 && done < remaining && qh >= qt && !endgame_active) {
                fprintf(stderr, "stuck: no in-flight requests\n");
                exit_code = 1;
                goto download_cleanup;
            }

            for (size_t i = 0; i < peer_count; i++) {
                pfds[i].fd = peers[i].alive ? peers[i].fd : -1;
                pfds[i].events = 0;
                pfds[i].revents = 0;
                if (!peers[i].alive) {
                    continue;
                }
                pfds[i].events |= POLLIN;
                if (peers[i].tx_len != 0) {
                    pfds[i].events |= POLLOUT;
                }
            }

            size_t pfds_count = peer_count;
            if (use_verify_pool) {
                pfds[peer_count].fd = verify_pipe[0];
                pfds[peer_count].events = POLLIN;
                pfds[peer_count].revents = 0;
                pfds_count++;
            }

            int prc = poll(pfds, (nfds_t)pfds_count, 200);
            if (prc < 0) {
                if (errno == EINTR) {
                    continue;
                }
                perror("poll");
                exit_code = 1;
                goto download_cleanup;
            }
            if (prc == 0) {
                continue;
            }

            if (use_verify_pool && (pfds[peer_count].revents & POLLIN)) {
                drain_fd(verify_pipe[0]);
                if (verify_q_inited && drain_verify_results(&verify_q, &dctx) != 0) {
                    exit_code = 1;
                    goto download_cleanup;
                }
            }

            for (size_t i = 0; i < peer_count; i++) {
                if (!peers[i].alive || pfds[i].fd < 0) {
                    continue;
                }

                if (pfds[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                    fprintf(stderr, "peer disconnected: %s\n", peers[i].addr ? peers[i].addr : "unknown");
                    peer_close(&peers[i]);
                    if (connected > 0) {
                        connected--;
                    }
                    memset(inflight, 0, obj->nchunks);
                    memset(req_mask, 0, (size_t)obj->nchunks * sizeof(*req_mask));
                    in_flight_total = 0;
                    for (size_t k = 0; k < peer_count; k++) {
                        peers[k].in_flight = 0;
                    }
                    continue;
                }

                if (pfds[i].revents & POLLOUT) {
                    if (peer_flush(&peers[i]) != 0) {
                        fprintf(stderr, "peer flush failed: %s\n", peers[i].addr ? peers[i].addr : "unknown");
                        peer_close(&peers[i]);
                        if (connected > 0) {
                            connected--;
                        }
                        memset(inflight, 0, obj->nchunks);
                        memset(req_mask, 0, (size_t)obj->nchunks * sizeof(*req_mask));
                        in_flight_total = 0;
                        for (size_t k = 0; k < peer_count; k++) {
                            peers[k].in_flight = 0;
                        }
                        continue;
                    }
                }

                if (pfds[i].revents & POLLIN) {
                    uint8_t buf[4096];
                    while (1) {
                        ssize_t r = recv(peers[i].fd, buf, sizeof(buf), 0);
                        if (r > 0) {
                            if (btide_decoder_feed(&peers[i].dec, buf, (size_t)r) != 0) {
                                fprintf(stderr, "decoder overflow\n");
                                peer_close(&peers[i]);
                                if (connected > 0) {
                                    connected--;
                                }
                                memset(inflight, 0, obj->nchunks);
                                memset(req_mask, 0, (size_t)obj->nchunks * sizeof(*req_mask));
                                in_flight_total = 0;
                                for (size_t k = 0; k < peer_count; k++) {
                                    peers[k].in_flight = 0;
                                }
                                break;
                            }

                            btide_frame_t frame;
                            int rc;
                            while ((rc = btide_decoder_next(&peers[i].dec, &frame)) == 1) {
                                if (frame.msg == BTIDE_MSG_POG || frame.msg == BTIDE_MSG_PNG || frame.msg == BTIDE_MSG_HAVE) {
                                    btide_frame_destroy(&frame);
                                    continue;
                                }
                                if (frame.msg != BTIDE_MSG_RES) {
                                    fprintf(stderr, "unexpected msg: 0x%04x\n", frame.msg);
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }
                                if (frame.len < BTIDE_REQ_PAYLOAD_SIZE) {
                                    fprintf(stderr, "short RES\n");
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }

                                uint32_t off = read_be32(frame.payload + 0);
                                uint32_t sz = read_be32(frame.payload + 4);

                                char hash[BTIDE_HASH_HEX_LEN + 1];
                                memcpy(hash, frame.payload + 8, BTIDE_HASH_HEX_LEN);
                                hash[BTIDE_HASH_HEX_LEN] = '\0';

                                char ident[BTIDE_IDENT_MAX_LEN + 1];
                                memcpy(ident, frame.payload + 8 + BTIDE_HASH_HEX_LEN, BTIDE_IDENT_MAX_LEN);
                                ident[BTIDE_IDENT_MAX_LEN] = '\0';

                                uint32_t idx = find_chunk_index_by_hash(chunks, obj->nchunks, hash);
                                if (idx == UINT32_MAX) {
                                    fprintf(stderr, "unknown chunk hash\n");
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }

                                if (req_mask[idx] & (1u << i)) {
                                    req_mask[idx] &= ~(1u << i);
                                }
                                if (inflight[idx] != 0) {
                                    inflight[idx]--;
                                }
                                if (peers[i].in_flight != 0) {
                                    peers[i].in_flight--;
                                }
                                if (in_flight_total != 0) {
                                    in_flight_total--;
                                }

                                if (strcmp(obj->ident, ident) != 0) {
                                    fprintf(stderr, "ident mismatch\n");
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }

                                Chunk *c = chunks[idx];
                                if (c->offset != off || c->size != sz) {
                                    fprintf(stderr, "chunk mismatch\n");
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }

                                if (frame.error != BTIDE_EOK) {
                                    if (frame.error == BTIDE_ENOT_FOUND) {
                                        if (bit_get(peers[i].have_bits, idx)) {
                                            bit_clear(peers[i].have_bits, idx);
                                            if (avail_count[idx] != 0) {
                                                avail_count[idx]--;
                                            }
                                        }
                                        if (avail_count[idx] == 0) {
                                            fprintf(stderr, "chunk became unavailable\n");
                                            btide_frame_destroy(&frame);
                                            exit_code = 1;
                                            goto download_cleanup;
                                        }
                                        if (qt >= queue_cap) {
                                            fprintf(stderr, "retry queue overflow\n");
                                            btide_frame_destroy(&frame);
                                            exit_code = 1;
                                            goto download_cleanup;
                                        }
                                        queue[qt++] = idx;
                                        btide_frame_destroy(&frame);
                                        continue;
                                    }

                                    fprintf(stderr, "server error: %u\n", frame.error);
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }

                                if (frame.len != (uint32_t)(BTIDE_REQ_PAYLOAD_SIZE + sz)) {
                                    fprintf(stderr, "bad RES length\n");
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }

                                if (bit_get(state, idx)) {
                                    btide_frame_destroy(&frame);
                                    continue;
                                }

                                if (use_verify_pool) {
                                    verify_job_t *job = malloc(sizeof(*job));
                                    if (!job) {
                                        perror("malloc verify job");
                                        btide_frame_destroy(&frame);
                                        exit_code = 1;
                                        goto download_cleanup;
                                    }
                                    memset(job, 0, sizeof(*job));
                                    job->out = &verify_q;
                                    job->idx = idx;
                                    job->off = off;
                                    job->sz = sz;
                                    strncpy(job->expected_hash, c->hash, SHA256_CHUNK_SZ);
                                    job->expected_hash[SHA256_CHUNK_SZ] = '\0';
                                    job->payload = frame.payload;
                                    frame.payload = NULL;

                                    verifying[idx]++;
                                    verify_inflight++;
                                    if (thread_pool_add_task(verify_pool, verify_worker, job) != 0) {
                                        fprintf(stderr, "verify thread pool queue full\n");
                                        verify_inflight--;
                                        verifying[idx]--;
                                        free(job->payload);
                                        free(job);
                                        btide_frame_destroy(&frame);
                                        exit_code = 1;
                                        goto download_cleanup;
                                    }

                                    btide_frame_destroy(&frame);
                                    continue;
                                }

                                const uint8_t *data = frame.payload + BTIDE_REQ_PAYLOAD_SIZE;
                                char got_hash[SHA256_CHUNK_SZ + 1];
                                calculate_sha256((const char *)data, sz, got_hash);
                                if (strncmp(got_hash, c->hash, SHA256_CHUNK_SZ) != 0) {
                                    fprintf(stderr, "hash mismatch; retrying chunk\n");
                                    if (retries[idx]++ >= 3) {
                                        fprintf(stderr, "too many retries for chunk\n");
                                        btide_frame_destroy(&frame);
                                        exit_code = 1;
                                        goto download_cleanup;
                                    }
                                    if (qt >= queue_cap) {
                                        fprintf(stderr, "retry queue overflow\n");
                                        btide_frame_destroy(&frame);
                                        exit_code = 1;
                                        goto download_cleanup;
                                    }
                                    queue[qt++] = idx;
                                    btide_frame_destroy(&frame);
                                    continue;
                                }

                                if (pwrite(payload_fd, data, sz, (off_t)off) != (ssize_t)sz) {
                                    perror("pwrite payload");
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }
                                if (fsync(payload_fd) != 0) {
                                    perror("fsync payload");
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }

                                bit_set(state, idx);
                                if (write_state(state_fd, state, state_nbytes) != 0) {
                                    perror("write state");
                                    btide_frame_destroy(&frame);
                                    exit_code = 1;
                                    goto download_cleanup;
                                }

                                if (lat_ns && done < remaining && sent_ns[idx] != 0) {
                                    uint64_t now = now_ns();
                                    lat_ns[done] = now - sent_ns[idx];
                                }
                                done++;

                                if (delay_ms != 0) {
                                    usleep((useconds_t)delay_ms * 1000u);
                                }

                                btide_frame_destroy(&frame);
                            }

                            if (rc < 0) {
                                fprintf(stderr, "protocol decode error\n");
                                peer_close(&peers[i]);
                                if (connected > 0) {
                                    connected--;
                                }
                                memset(inflight, 0, obj->nchunks);
                                memset(req_mask, 0, (size_t)obj->nchunks * sizeof(*req_mask));
                                in_flight_total = 0;
                                for (size_t k = 0; k < peer_count; k++) {
                                    peers[k].in_flight = 0;
                                }
                                break;
                            }

                            continue;
                        }

                        if (r == 0) {
                            fprintf(stderr, "peer disconnected: %s\n", peers[i].addr ? peers[i].addr : "unknown");
                            peer_close(&peers[i]);
                            if (connected > 0) {
                                connected--;
                            }
                            memset(inflight, 0, obj->nchunks);
                            memset(req_mask, 0, (size_t)obj->nchunks * sizeof(*req_mask));
                            in_flight_total = 0;
                            for (size_t k = 0; k < peer_count; k++) {
                                peers[k].in_flight = 0;
                            }
                            break;
                        }

                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break;
                        }
                        if (errno == EINTR) {
                            continue;
                        }
                        perror("recv");
                        peer_close(&peers[i]);
                        if (connected > 0) {
                            connected--;
                        }
                        memset(inflight, 0, obj->nchunks);
                        memset(req_mask, 0, (size_t)obj->nchunks * sizeof(*req_mask));
                        in_flight_total = 0;
                        for (size_t k = 0; k < peer_count; k++) {
                            peers[k].in_flight = 0;
                        }
                        break;
                    }
                }
            }

            if (connected == 0 && done < remaining) {
                fprintf(stderr, "all peers disconnected\n");
                exit_code = 1;
                goto download_cleanup;
            }
        }
    }

download_cleanup:
    end_download_ns = now_ns();
    g_avail_count = NULL;

    if (verify_q_inited) {
        verify_queue_close(&verify_q);
    }

    free(pfds);
    pfds = NULL;

    if (peers) {
        for (size_t i = 0; i < peer_count; i++) {
            peer_close(&peers[i]);
        }
    }
    free(peers);
    peers = NULL;

    if (verify_pool) {
        thread_pool_destroy(verify_pool);
        verify_pool = NULL;
    }
    if (verify_pipe[0] >= 0) {
        close(verify_pipe[0]);
    }
    if (verify_pipe[1] >= 0) {
        close(verify_pipe[1]);
    }
    verify_pipe[0] = -1;
    verify_pipe[1] = -1;
    if (verify_q_inited) {
        verify_queue_destroy(&verify_q);
    }

    free(avail_count);
    avail_count = NULL;

    free(inflight);
    inflight = NULL;
    free(verifying);
    verifying = NULL;
    free(retries);
    retries = NULL;
    free(req_mask);
    req_mask = NULL;
    free(queue);
    queue = NULL;
    free(sent_ns);
    sent_ns = NULL;

    close(state_fd);
    close(payload_fd);

    free(peer_addrs);
    peer_addrs = NULL;

    if (exit_code != 0) {
        free(lat_ns);
        free(state);
        free(chunks);
        bpkg_obj_destroy(obj);
        return exit_code;
    }

    /* Merkle root verification. */
    uint64_t verify_start_ns = now_ns();
    char *old = obj->filename;
    obj->filename = strdup(payload_path);
    free(old);

    struct merkle_tree_node *root = NULL;
    if (strcmp(verify_mode, "single") == 0) {
        root = build_merkle_tree(obj);
    } else {
        int height = obj->tree_height;
        int num_nodes = (1 << height) - 1;
        thread_pool_t *pool = thread_pool_create(num_nodes);
        if (!pool) {
            fprintf(stderr, "thread pool init failed\n");
            free(lat_ns);
            free(state);
            free(chunks);
            bpkg_obj_destroy(obj);
            return 1;
        }
        root = build_merkle_tree_parallel(obj, pool);
        thread_pool_destroy(pool);
    }
    if (!root) {
        fprintf(stderr, "merkle verify failed\n");
        free(lat_ns);
        free(state);
        free(chunks);
        bpkg_obj_destroy(obj);
        return 1;
    }

    int ok = root->is_valid;
    free_merkle_tree_node(root);
    uint64_t verify_end_ns = now_ns();

    if (lat_ns && remaining != 0) {
        qsort(lat_ns, remaining, sizeof(*lat_ns), cmp_u64);
    }
    double p95_ms = percentile_ms(lat_ns, remaining, 0.95);
    double p99_ms = percentile_ms(lat_ns, remaining, 0.99);

    double wall_s = (double)(verify_end_ns - start_ns) / 1000000000.0;
    double throughput = wall_s > 0.0 ? ((double)bytes_todo / (1024.0 * 1024.0)) / wall_s : 0.0;

    struct rusage ru;
    memset(&ru, 0, sizeof(ru));
    getrusage(RUSAGE_SELF, &ru);
    double cpu_s = (double)ru.ru_utime.tv_sec + (double)ru.ru_utime.tv_usec / 1000000.0 +
                   (double)ru.ru_stime.tv_sec + (double)ru.ru_stime.tv_usec / 1000000.0;
    double cpu_pct = wall_s > 0.0 ? (cpu_s / wall_s) * 100.0 : 0.0;

    uint64_t main_cpu_end_ns = thread_cpu_ns();
    double main_cpu_s = 0.0;
    if (main_cpu_start_ns != 0 && main_cpu_end_ns > main_cpu_start_ns) {
        main_cpu_s = (double)(main_cpu_end_ns - main_cpu_start_ns) / 1000000000.0;
    }
    double workers_cpu_s = cpu_s - main_cpu_s;
    if (workers_cpu_s < 0.0) {
        workers_cpu_s = 0.0;
    }
    double event_loop_cpu_pct = wall_s > 0.0 ? (main_cpu_s / wall_s) * 100.0 : 0.0;
    double workers_cpu_pct = wall_s > 0.0 ? (workers_cpu_s / wall_s) * 100.0 : 0.0;

    double rss_mb = 0.0;
#ifdef __linux__
    rss_mb = (double)ru.ru_maxrss / 1024.0;
#endif

    if (metrics_path) {
        fprintf(stderr,
                "[btidectl] metrics: thr=%.3fMB/s p95=%.3fms p99=%.3fms cpu=%.2f%% (event_loop=%.2f%% workers=%.2f%%) rss=%.2fMB in_flight_peak=%u\n",
                throughput,
                p95_ms,
                p99_ms,
                cpu_pct,
                event_loop_cpu_pct,
                workers_cpu_pct,
                rss_mb,
                (unsigned)peak_in_flight);
        if (write_metrics_json(metrics_path,
                               throughput,
                               p95_ms,
                               p99_ms,
                               cpu_pct,
                               event_loop_cpu_pct,
                               workers_cpu_pct,
                               rss_mb,
                               connections,
                               concurrency,
                               peak_in_flight,
                               verify_mode) != 0) {
            fprintf(stderr, "failed to write metrics: %s\n", metrics_path);
        }
    }

    (void)verify_start_ns;
    (void)end_download_ns;

    free(lat_ns);
    free(state);
    free(chunks);
    bpkg_obj_destroy(obj);

    if (!ok) {
        fprintf(stderr, "VERIFY FAILED\n");
        return 2;
    }
    printf("VERIFY OK\n");
    return 0;
}
