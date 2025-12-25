#define _POSIX_C_SOURCE 200809L

#ifndef __linux__
#error "btided requires Linux epoll; run via Docker"
#endif

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../include/io/slow_load.h"
#include "../include/net/codec.h"
#include "../include/struct/bpkg.h"

typedef struct btide_seed {
    Bpkg_obj *bpkg;
    Chunk **chunks;
    int data_fd;
    uint8_t *have_bits;
    size_t have_nbytes;
    int corrupt_once;
} btide_seed_t;

typedef enum btide_hs_state {
    BTIDE_HS_TCP_CONNECTED = 0,
    BTIDE_HS_WAIT_ACK = 1,
    BTIDE_HS_ESTABLISHED = 2,
} btide_hs_state_t;

typedef struct btide_peer {
    int fd;
    btide_hs_state_t hs;
    btide_decoder_t dec;

    uint8_t *tx_buf;
    size_t tx_len;
    size_t tx_off;
    size_t tx_cap;
    size_t max_tx_buf;

    struct btide_peer *next;
} btide_peer_t;

static volatile sig_atomic_t g_stop = 0;

static const char *hs_name(btide_hs_state_t hs)
{
    switch (hs) {
    case BTIDE_HS_TCP_CONNECTED:
        return "TCP_CONNECTED";
    case BTIDE_HS_WAIT_ACK:
        return "WAIT_ACK";
    case BTIDE_HS_ESTABLISHED:
        return "ESTABLISHED";
    default:
        return "UNKNOWN";
    }
}

static void peer_hs_transition(btide_peer_t *peer, btide_hs_state_t next, const char *why)
{
    if (!peer || peer->hs == next) {
        return;
    }
    fprintf(stderr,
            "[btided] HS %s -> %s (%s, fd=%d)\n",
            hs_name(peer->hs),
            hs_name(next),
            why ? why : "",
            peer->fd);
    peer->hs = next;
}

static void on_sigint(int signum)
{
    (void)signum;
    g_stop = 1;
}

static void usage(FILE *out)
{
    fprintf(out,
            "Usage: btided --listen <ip:port> --bpkg <path> [--state <state.bin>] [--max-tx-buf <bytes>] [--corrupt-once]\n");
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

static int epoll_add(int epfd, int fd, uint32_t events)
{
    struct epoll_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.events = events;
    ev.data.fd = fd;
    return epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &ev);
}

static int epoll_mod(int epfd, int fd, uint32_t events)
{
    struct epoll_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.events = events;
    ev.data.fd = fd;
    return epoll_ctl(epfd, EPOLL_CTL_MOD, fd, &ev);
}

static btide_peer_t *peer_find(btide_peer_t *head, int fd)
{
    for (btide_peer_t *p = head; p; p = p->next) {
        if (p->fd == fd) {
            return p;
        }
    }
    return NULL;
}

static void peer_remove(btide_peer_t **head, int fd)
{
    btide_peer_t *prev = NULL;
    btide_peer_t *cur = *head;
    while (cur) {
        if (cur->fd == fd) {
            if (prev) {
                prev->next = cur->next;
            } else {
                *head = cur->next;
            }
            close(cur->fd);
            btide_decoder_destroy(&cur->dec);
            free(cur->tx_buf);
            free(cur);
            return;
        }
        prev = cur;
        cur = cur->next;
    }
}

static int peer_tx_ensure(btide_peer_t *peer, size_t need)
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

static int peer_queue_bytes(btide_peer_t *peer, const uint8_t *bytes, size_t n)
{
    if (n == 0) {
        return 0;
    }
    if (peer->tx_len > peer->max_tx_buf || n > peer->max_tx_buf - peer->tx_len) {
        fprintf(stderr, "[btided] tx buffer overflow (fd=%d, max=%zu)\n", peer->fd, peer->max_tx_buf);
        return -1;
    }
    if (peer_tx_ensure(peer, peer->tx_len + n) != 0) {
        return -1;
    }
    memcpy(peer->tx_buf + peer->tx_len, bytes, n);
    peer->tx_len += n;
    return 0;
}

static int peer_queue_frame(btide_peer_t *peer, uint16_t msg, uint16_t error, const uint8_t *payload, uint32_t len)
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

static int peer_flush(btide_peer_t *peer)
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

static int parse_listen(const char *s, struct sockaddr_in *out)
{
    memset(out, 0, sizeof(*out));
    out->sin_family = AF_INET;

    const char *colon = strrchr(s, ':');
    const char *host = NULL;
    const char *port_str = NULL;

    if (!colon) {
        host = "0.0.0.0";
        port_str = s;
    } else {
        host = s;
        port_str = colon + 1;
    }

    char hostbuf[64];
    if (colon) {
        size_t hostlen = (size_t)(colon - s);
        if (hostlen == 0 || hostlen >= sizeof(hostbuf)) {
            return -1;
        }
        memcpy(hostbuf, s, hostlen);
        hostbuf[hostlen] = '\0';
        host = hostbuf;
    }

    char *end = NULL;
    errno = 0;
    unsigned long port_ul = strtoul(port_str, &end, 10);
    if (errno != 0 || !end || *end != '\0' || port_ul == 0 || port_ul > 65535) {
        return -1;
    }

    if (inet_pton(AF_INET, host, &out->sin_addr) != 1) {
        return -1;
    }
    out->sin_port = htons((uint16_t)port_ul);
    return 0;
}

static char *dirname_dup(const char *path)
{
    const char *slash = strrchr(path, '/');
    if (!slash) {
        return strdup(".");
    }
    size_t len = (size_t)(slash - path);
    if (len == 0) {
        return strdup("/");
    }
    char *dir = malloc(len + 1);
    if (!dir) {
        return NULL;
    }
    memcpy(dir, path, len);
    dir[len] = '\0';
    return dir;
}

static char *path_join(const char *a, const char *b)
{
    size_t alen = strlen(a);
    size_t blen = strlen(b);
    size_t need = alen + 1 + blen + 1;
    if (need > (size_t)PATH_MAX) {
        return NULL;
    }
    char *out = malloc(need);
    if (!out) {
        return NULL;
    }
    strcpy(out, a);
    if (alen != 0 && out[alen - 1] != '/') {
        strcat(out, "/");
    }
    strcat(out, b);
    return out;
}

static int seed_load(btide_seed_t *seed, const char *bpkg_path)
{
    memset(seed, 0, sizeof(*seed));
    seed->data_fd = -1;

    Bpkg_obj *obj = handle_file_operations(bpkg_path);
    pass_chunk_descriptor = 0;
    if (!obj) {
        fprintf(stderr, "failed to load bpkg: %s\n", bpkg_path);
        return -1;
    }

    char *dir = dirname_dup(bpkg_path);
    if (!dir) {
        bpkg_obj_destroy(obj);
        return -1;
    }

    char *data_path = NULL;
    if (obj->filename && obj->filename[0] == '/') {
        data_path = strdup(obj->filename);
    } else {
        data_path = path_join(dir, obj->filename ? obj->filename : "");
    }
    free(dir);
    if (!data_path) {
        bpkg_obj_destroy(obj);
        return -1;
    }

    free(obj->filename);
    obj->filename = data_path;

    int fd = open(obj->filename, O_RDONLY);
    if (fd < 0) {
        perror("open data");
        bpkg_obj_destroy(obj);
        return -1;
    }

    seed->bpkg = obj;
    seed->data_fd = fd;
    return 0;
}

static void seed_destroy(btide_seed_t *seed)
{
    if (!seed) {
        return;
    }
    if (seed->data_fd >= 0) {
        close(seed->data_fd);
    }
    free(seed->chunks);
    free(seed->have_bits);
    if (seed->bpkg) {
        bpkg_obj_destroy(seed->bpkg);
    }
    seed->bpkg = NULL;
    seed->chunks = NULL;
    seed->have_bits = NULL;
    seed->have_nbytes = 0;
    seed->data_fd = 0;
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

static size_t bitset_bytes(uint32_t nbits) { return (nbits + 7u) / 8u; }
static int bit_get(const uint8_t *bits, uint32_t i) { return (bits[i / 8u] & (uint8_t)(1u << (i % 8u))) != 0; }

static int seed_load_have(btide_seed_t *seed, const char *state_path)
{
    seed->have_nbytes = bitset_bytes(seed->bpkg->nchunks);
    seed->have_bits = calloc(seed->have_nbytes, 1);
    if (!seed->have_bits) {
        return -1;
    }

    if (!state_path) {
        /* Full seed: mark all chunks as available. */
        for (uint32_t i = 0; i < seed->bpkg->nchunks; i++) {
            seed->have_bits[i / 8u] |= (uint8_t)(1u << (i % 8u));
        }
        return 0;
    }

    struct stat st;
    if (stat(state_path, &st) != 0) {
        perror("stat state");
        return -1;
    }
    if (st.st_size != (off_t)seed->have_nbytes) {
        fprintf(stderr, "[btided] invalid state size: got=%lld want=%zu\n", (long long)st.st_size, seed->have_nbytes);
        return -1;
    }

    int fd = open(state_path, O_RDONLY);
    if (fd < 0) {
        perror("open state");
        return -1;
    }

    ssize_t n = read(fd, seed->have_bits, seed->have_nbytes);
    close(fd);
    if (n != (ssize_t)seed->have_nbytes) {
        perror("read state");
        return -1;
    }
    return 0;
}

static int seed_find_chunk(btide_seed_t *seed, const char *hash, uint32_t off, uint32_t sz, uint32_t *out_idx, Chunk **out_chunk)
{
    if (!seed || !hash || !out_idx || !out_chunk) {
        return -1;
    }
    *out_idx = UINT32_MAX;
    *out_chunk = NULL;
    for (uint32_t i = 0; i < seed->bpkg->nchunks; i++) {
        Chunk *c = seed->chunks[i];
        if (!c || !c->hash) {
            continue;
        }
        if (strcmp(c->hash, hash) == 0) {
            if (c->offset != off || c->size != sz) {
                return 0;
            }
            *out_idx = i;
            *out_chunk = c;
            return 1;
        }
    }
    return 0;
}

static int queue_res_meta(btide_peer_t *peer,
                          uint16_t error,
                          uint32_t off,
                          uint32_t sz,
                          const char *hash,
                          const char *ident)
{
    uint8_t payload[BTIDE_REQ_PAYLOAD_SIZE];
    write_be32(payload + 0, off);
    write_be32(payload + 4, sz);
    memset(payload + 8, 0, BTIDE_HASH_HEX_LEN + BTIDE_IDENT_MAX_LEN);
    if (hash) {
        memcpy(payload + 8, hash, BTIDE_HASH_HEX_LEN);
    }
    if (ident) {
        strncpy((char *)(payload + 8 + BTIDE_HASH_HEX_LEN), ident, BTIDE_IDENT_MAX_LEN - 1);
    }
    return peer_queue_frame(peer, BTIDE_MSG_RES, error, payload, BTIDE_REQ_PAYLOAD_SIZE);
}

static int handle_req(btide_seed_t *seed, btide_peer_t *peer, const btide_frame_t *frame)
{
    if (frame->len < BTIDE_REQ_PAYLOAD_SIZE) {
        return peer_queue_frame(peer, BTIDE_MSG_RES, BTIDE_EBAD_REQUEST, NULL, 0);
    }

    uint32_t off = read_be32(frame->payload + 0);
    uint32_t sz = read_be32(frame->payload + 4);

    char hash[BTIDE_HASH_HEX_LEN + 1];
    memcpy(hash, frame->payload + 8, BTIDE_HASH_HEX_LEN);
    hash[BTIDE_HASH_HEX_LEN] = '\0';

    char ident[BTIDE_IDENT_MAX_LEN + 1];
    memcpy(ident, frame->payload + 8 + BTIDE_HASH_HEX_LEN, BTIDE_IDENT_MAX_LEN);
    ident[BTIDE_IDENT_MAX_LEN] = '\0';

    if (!seed->bpkg || strcmp(seed->bpkg->ident, ident) != 0) {
        return queue_res_meta(peer, BTIDE_ENOT_FOUND, off, sz, hash, ident);
    }

    uint32_t idx = UINT32_MAX;
    Chunk *chunk = NULL;
    int found = seed_find_chunk(seed, hash, off, sz, &idx, &chunk);
    if (found != 1) {
        return queue_res_meta(peer, BTIDE_ENOT_FOUND, off, sz, hash, ident);
    }
    if (idx == UINT32_MAX || !bit_get(seed->have_bits, idx)) {
        return queue_res_meta(peer, BTIDE_ENOT_FOUND, off, sz, hash, ident);
    }

    uint8_t *data = malloc(sz);
    if (!data) {
        return queue_res_meta(peer, BTIDE_EINTERNAL, off, sz, hash, ident);
    }
    ssize_t n = pread(seed->data_fd, data, sz, (off_t)off);
    if (n < 0 || (uint32_t)n != sz) {
        free(data);
        return queue_res_meta(peer, BTIDE_EINTERNAL, off, sz, hash, ident);
    }

    if (seed->corrupt_once) {
        data[0] ^= 0xff;
        seed->corrupt_once = 0;
        fprintf(stderr, "[btided] fault injected: corrupted one chunk response\n");
    }

    uint32_t payload_len = BTIDE_REQ_PAYLOAD_SIZE + sz;
    uint8_t *payload = malloc(payload_len);
    if (!payload) {
        free(data);
        return queue_res_meta(peer, BTIDE_EINTERNAL, off, sz, hash, ident);
    }

    write_be32(payload + 0, off);
    write_be32(payload + 4, sz);
    memcpy(payload + 8, hash, BTIDE_HASH_HEX_LEN);
    memset(payload + 8 + BTIDE_HASH_HEX_LEN, 0, BTIDE_IDENT_MAX_LEN);
    strncpy((char *)(payload + 8 + BTIDE_HASH_HEX_LEN), ident, BTIDE_IDENT_MAX_LEN - 1);
    memcpy(payload + BTIDE_REQ_PAYLOAD_SIZE, data, sz);

    int rc = peer_queue_frame(peer, BTIDE_MSG_RES, BTIDE_EOK, payload, payload_len);
    free(payload);
    free(data);
    return rc;
}

static int handle_have(btide_seed_t *seed, btide_peer_t *peer)
{
    size_t bits_nbytes = seed->have_nbytes;
    size_t payload_len = (size_t)BTIDE_IDENT_MAX_LEN + 4u + bits_nbytes;
    if (payload_len > BTIDE_FRAME_MAX_PAYLOAD) {
        return -1;
    }

    uint8_t *payload = calloc(payload_len, 1);
    if (!payload) {
        return -1;
    }

    strncpy((char *)payload, seed->bpkg->ident ? seed->bpkg->ident : "", BTIDE_IDENT_MAX_LEN - 1);
    write_be32(payload + BTIDE_IDENT_MAX_LEN, seed->bpkg->nchunks);
    memcpy(payload + BTIDE_IDENT_MAX_LEN + 4u, seed->have_bits, bits_nbytes);

    int rc = peer_queue_frame(peer, BTIDE_MSG_HAVE, BTIDE_EOK, payload, (uint32_t)payload_len);
    free(payload);
    return rc;
}

int main(int argc, char **argv)
{
    const char *listen_str = "0.0.0.0:9000";
    const char *bpkg_path = NULL;
    const char *state_path = NULL;
    size_t max_tx_buf = 4u * 1024u * 1024u;
    int corrupt_once = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--listen") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            listen_str = argv[++i];
        } else if (strcmp(argv[i], "--bpkg") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            bpkg_path = argv[++i];
        } else if (strcmp(argv[i], "--state") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            state_path = argv[++i];
        } else if (strcmp(argv[i], "--max-tx-buf") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            char *end = NULL;
            errno = 0;
            unsigned long v = strtoul(argv[++i], &end, 10);
            if (errno != 0 || !end || *end != '\0' || v == 0) {
                fprintf(stderr, "invalid --max-tx-buf\n");
                return 1;
            }
            max_tx_buf = (size_t)v;
        } else if (strcmp(argv[i], "--corrupt-once") == 0) {
            corrupt_once = 1;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(stdout);
            return 0;
        } else {
            fprintf(stderr, "unknown arg: %s\n", argv[i]);
            usage(stderr);
            return 1;
        }
    }

    if (!bpkg_path) {
        fprintf(stderr, "--bpkg is required\n");
        return 1;
    }

    if (signal(SIGINT, on_sigint) == SIG_ERR) {
        perror("signal");
        return 1;
    }
    if (signal(SIGTERM, on_sigint) == SIG_ERR) {
        perror("signal");
        return 1;
    }

    btide_seed_t seed;
    if (seed_load(&seed, bpkg_path) != 0) {
        return 1;
    }
    seed.corrupt_once = corrupt_once;
    seed.chunks = chunk_list_to_array(seed.bpkg->chunks);
    if (!seed.chunks) {
        fprintf(stderr, "failed to index chunks\n");
        seed_destroy(&seed);
        return 1;
    }
    if (seed_load_have(&seed, state_path) != 0) {
        fprintf(stderr, "failed to load --state\n");
        seed_destroy(&seed);
        return 1;
    }

    struct sockaddr_in addr;
    if (parse_listen(listen_str, &addr) != 0) {
        fprintf(stderr, "invalid --listen\n");
        seed_destroy(&seed);
        return 1;
    }

    int sfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sfd < 0) {
        perror("socket");
        seed_destroy(&seed);
        return 1;
    }

    int opt = 1;
    setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        perror("bind");
        close(sfd);
        seed_destroy(&seed);
        return 1;
    }
    if (listen(sfd, 128) != 0) {
        perror("listen");
        close(sfd);
        seed_destroy(&seed);
        return 1;
    }
    if (set_nonblocking(sfd) != 0) {
        perror("nonblocking listen");
        close(sfd);
        seed_destroy(&seed);
        return 1;
    }

    int epfd = epoll_create1(0);
    if (epfd < 0) {
        perror("epoll_create1");
        close(sfd);
        seed_destroy(&seed);
        return 1;
    }

    if (epoll_add(epfd, sfd, EPOLLIN) != 0) {
        perror("epoll add listen");
        close(epfd);
        close(sfd);
        seed_destroy(&seed);
        return 1;
    }

    btide_peer_t *peers = NULL;
    struct epoll_event events[64];

    fprintf(stderr, "[btided] listening on %s (ident=%s)\n", listen_str, seed.bpkg->ident ? seed.bpkg->ident : "");

    while (!g_stop) {
        int n = epoll_wait(epfd, events, 64, 200);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("epoll_wait");
            break;
        }

        for (int i = 0; i < n; i++) {
            int fd = events[i].data.fd;

            if (fd == sfd) {
                while (1) {
                    struct sockaddr_in caddr;
                    socklen_t clen = sizeof(caddr);
                    int cfd = accept(sfd, (struct sockaddr *)&caddr, &clen);
                    if (cfd < 0) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break;
                        }
                        if (errno == EINTR) {
                            continue;
                        }
                        perror("accept");
                        break;
                    }

                    if (set_nonblocking(cfd) != 0) {
                        close(cfd);
                        continue;
                    }

                    btide_peer_t *peer = calloc(1, sizeof(*peer));
                    if (!peer) {
                        close(cfd);
                        continue;
                    }
                    peer->fd = cfd;
                    peer->hs = BTIDE_HS_TCP_CONNECTED;
                    btide_decoder_init(&peer->dec, 4 * 1024 * 1024, BTIDE_FRAME_MAX_PAYLOAD);
                    peer->max_tx_buf = max_tx_buf;
                    peer->next = peers;
                    peers = peer;

                    if (epoll_add(epfd, cfd, EPOLLIN) != 0) {
                        peer_remove(&peers, cfd);
                        continue;
                    }

                    if (peer_queue_frame(peer, BTIDE_MSG_ACP, BTIDE_EOK, NULL, 0) != 0) {
                        peer_remove(&peers, cfd);
                        continue;
                    }
                    peer_hs_transition(peer, BTIDE_HS_WAIT_ACK, "send ACP");

                    if (epoll_mod(epfd, cfd, EPOLLIN | EPOLLOUT) != 0) {
                        peer_remove(&peers, cfd);
                        continue;
                    }
                }
                continue;
            }

            if (events[i].events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
                peer_remove(&peers, fd);
                continue;
            }

            btide_peer_t *peer = peer_find(peers, fd);
            if (!peer) {
                close(fd);
                continue;
            }

            if (events[i].events & EPOLLOUT) {
                if (peer_flush(peer) != 0) {
                    peer_remove(&peers, fd);
                    continue;
                }
                if (peer->tx_len == 0) {
                    epoll_mod(epfd, fd, EPOLLIN);
                }
            }

            if (events[i].events & EPOLLIN) {
                uint8_t buf[4096];
                while (1) {
                    ssize_t r = recv(fd, buf, sizeof(buf), 0);
                    if (r > 0) {
                        if (btide_decoder_feed(&peer->dec, buf, (size_t)r) != 0) {
                            fprintf(stderr, "[btided] decoder overflow/protocol error (fd=%d)\n", fd);
                            peer_remove(&peers, fd);
                            break;
                        }

                        btide_frame_t frame;
                        int rc;
                        while ((rc = btide_decoder_next(&peer->dec, &frame)) == 1) {
                            if (peer->hs != BTIDE_HS_ESTABLISHED) {
                                if (frame.msg == BTIDE_MSG_ACK) {
                                    peer_hs_transition(peer, BTIDE_HS_ESTABLISHED, "recv ACK");
                                } else if (frame.msg == BTIDE_MSG_DSN) {
                                    fprintf(stderr, "[btided] HS %s -> CLOSED (recv DSN, fd=%d)\n", hs_name(peer->hs), fd);
                                    btide_frame_destroy(&frame);
                                    peer_remove(&peers, fd);
                                    break;
                                } else {
                                    fprintf(stderr,
                                            "[btided] handshake unexpected msg=0x%04x (state=%s fd=%d)\n",
                                            frame.msg,
                                            hs_name(peer->hs),
                                            fd);
                                    btide_frame_destroy(&frame);
                                    peer_remove(&peers, fd);
                                    break;
                                }
                            } else {
                                if (frame.msg == BTIDE_MSG_PNG) {
                                    if (peer_queue_frame(peer, BTIDE_MSG_POG, BTIDE_EOK, NULL, 0) != 0) {
                                        btide_frame_destroy(&frame);
                                        peer_remove(&peers, fd);
                                        break;
                                    }
                                } else if (frame.msg == BTIDE_MSG_HAVE) {
                                    if (handle_have(&seed, peer) != 0) {
                                        btide_frame_destroy(&frame);
                                        peer_remove(&peers, fd);
                                        break;
                                    }
                                } else if (frame.msg == BTIDE_MSG_REQ) {
                                    if (handle_req(&seed, peer, &frame) != 0) {
                                        btide_frame_destroy(&frame);
                                        peer_remove(&peers, fd);
                                        break;
                                    }
                                } else if (frame.msg == BTIDE_MSG_DSN) {
                                    btide_frame_destroy(&frame);
                                    peer_remove(&peers, fd);
                                    break;
                                }
                            }

                            btide_frame_destroy(&frame);
                        }

                        if (rc < 0) {
                            fprintf(stderr, "[btided] protocol decode error (fd=%d)\n", fd);
                            peer_remove(&peers, fd);
                            break;
                        }

                        btide_peer_t *still = peer_find(peers, fd);
                        if (!still) {
                            break;
                        }
                        if (still->tx_len != 0) {
                            epoll_mod(epfd, fd, EPOLLIN | EPOLLOUT);
                        }

                        continue;
                    }
                    if (r == 0) {
                        peer_remove(&peers, fd);
                        break;
                    }
                    if (errno == EAGAIN || errno == EWOULDBLOCK) {
                        break;
                    }
                    if (errno == EINTR) {
                        continue;
                    }
                    peer_remove(&peers, fd);
                    break;
                }
            }
        }
    }

    while (peers) {
        btide_peer_t *next = peers->next;
        close(peers->fd);
        btide_decoder_destroy(&peers->dec);
        free(peers->tx_buf);
        free(peers);
        peers = next;
    }

    close(epfd);
    close(sfd);
    seed_destroy(&seed);
    return 0;
}
