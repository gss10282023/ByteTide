#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../include/crypt/sha256.h"

static void usage(FILE *out)
{
    fprintf(out,
            "Usage: pkgmake <input_file> -o <output.bpkg> [--chunk-size <bytes>] [--filename <name>] [--ident <hex>]\n");
}

static uint32_t next_pow2_u32(uint32_t x)
{
    if (x <= 1) {
        return 1;
    }
    x--;
    x |= x >> 1;
    x |= x >> 2;
    x |= x >> 4;
    x |= x >> 8;
    x |= x >> 16;
    return x + 1;
}

static uint32_t highest_pow2_u32(uint32_t x)
{
    if (x == 0) {
        return 0;
    }
    x |= x >> 1;
    x |= x >> 2;
    x |= x >> 4;
    x |= x >> 8;
    x |= x >> 16;
    return x - (x >> 1);
}

static const char *path_basename(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static int is_hex_str(const char *s)
{
    if (!s || *s == '\0') {
        return 0;
    }
    for (const char *p = s; *p != '\0'; p++) {
        char c = *p;
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            return 0;
        }
    }
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        usage(stderr);
        return 1;
    }

    const char *input_path = NULL;
    const char *output_path = NULL;
    const char *forced_filename = NULL;
    const char *forced_ident = NULL;
    uint32_t target_chunk_size = 4096;

    input_path = argv[1];
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            output_path = argv[++i];
        } else if (strcmp(argv[i], "--chunk-size") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            char *end = NULL;
            errno = 0;
            unsigned long v = strtoul(argv[++i], &end, 10);
            if (errno != 0 || !end || *end != '\0' || v == 0 || v > UINT32_MAX) {
                fprintf(stderr, "invalid --chunk-size\n");
                return 1;
            }
            target_chunk_size = (uint32_t)v;
        } else if (strcmp(argv[i], "--filename") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            forced_filename = argv[++i];
        } else if (strcmp(argv[i], "--ident") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            forced_ident = argv[++i];
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(stdout);
            return 0;
        } else {
            fprintf(stderr, "unknown arg: %s\n", argv[i]);
            usage(stderr);
            return 1;
        }
    }

    if (!output_path) {
        fprintf(stderr, "-o <output.bpkg> is required\n");
        return 1;
    }

    struct stat st;
    if (stat(input_path, &st) != 0) {
        perror("stat");
        return 1;
    }
    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "input is not a regular file\n");
        return 1;
    }
    if (st.st_size <= 0) {
        fprintf(stderr, "input file is empty\n");
        return 1;
    }
    if ((uint64_t)st.st_size > UINT32_MAX) {
        fprintf(stderr, "input file too large (max 4GiB)\n");
        return 1;
    }

    uint32_t file_size = (uint32_t)st.st_size;

    uint64_t min_chunks64 = (file_size + (uint64_t)target_chunk_size - 1) / (uint64_t)target_chunk_size;
    if (min_chunks64 > UINT32_MAX) {
        fprintf(stderr, "too many chunks\n");
        return 1;
    }
    uint32_t nchunks = next_pow2_u32((uint32_t)min_chunks64);
    if (nchunks == 0) {
        fprintf(stderr, "invalid nchunks\n");
        return 1;
    }
    if (nchunks < 2) {
        nchunks = 2;
    }
    if (nchunks > file_size) {
        nchunks = highest_pow2_u32(file_size);
        if (nchunks == 0) {
            fprintf(stderr, "invalid nchunks\n");
            return 1;
        }
    }
    if (nchunks < 2) {
        fprintf(stderr, "input file too small (minimum size is 2 bytes)\n");
        return 1;
    }

    uint32_t nhashes = nchunks - 1;
    uint32_t base = file_size / nchunks;
    uint32_t rem = file_size % nchunks;
    if (base == 0) {
        fprintf(stderr, "chunk sizing invalid (file too small)\n");
        return 1;
    }
    uint32_t max_chunk = base + (rem ? 1u : 0u);
    if (max_chunk > target_chunk_size) {
        fprintf(stderr, "cannot satisfy --chunk-size with power-of-two chunking; try a larger --chunk-size\n");
        return 1;
    }

    int fd = open(input_path, O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    char(*hashes)[SHA256_CHUNK_SZ + 1] = calloc((size_t)(2u * nchunks), sizeof(*hashes));
    if (!hashes) {
        perror("calloc hashes");
        close(fd);
        return 1;
    }

    uint32_t *chunk_offsets = calloc(nchunks, sizeof(*chunk_offsets));
    uint32_t *chunk_sizes = calloc(nchunks, sizeof(*chunk_sizes));
    if (!chunk_offsets || !chunk_sizes) {
        perror("calloc chunks");
        free(hashes);
        free(chunk_offsets);
        free(chunk_sizes);
        close(fd);
        return 1;
    }

    uint8_t *buf = malloc(max_chunk);
    if (!buf) {
        perror("malloc buf");
        free(hashes);
        free(chunk_offsets);
        free(chunk_sizes);
        close(fd);
        return 1;
    }

    uint32_t off = 0;
    for (uint32_t i = 0; i < nchunks; i++) {
        uint32_t sz = base + (i < rem ? 1u : 0u);
        chunk_offsets[i] = off;
        chunk_sizes[i] = sz;

        ssize_t n = pread(fd, buf, sz, (off_t)off);
        if (n < 0 || (uint32_t)n != sz) {
            perror("pread");
            free(buf);
            free(hashes);
            free(chunk_offsets);
            free(chunk_sizes);
            close(fd);
            return 1;
        }

        calculate_sha256((const char *)buf, sz, hashes[nchunks + i]);
        off += sz;
    }

    for (uint32_t i = nchunks - 1; i >= 1; i--) {
        char combined[SHA256_CHUNK_SZ * 2];
        memcpy(combined, hashes[i * 2], SHA256_CHUNK_SZ);
        memcpy(combined + SHA256_CHUNK_SZ, hashes[i * 2 + 1], SHA256_CHUNK_SZ);
        calculate_sha256(combined, sizeof(combined), hashes[i]);
        if (i == 1) {
            break;
        }
    }

    const char *filename_field = forced_filename ? forced_filename : path_basename(input_path);
    const char *ident_field = forced_ident ? forced_ident : hashes[1]; /* root hash */

    if (!is_hex_str(ident_field) || strlen(ident_field) > 1024) {
        fprintf(stderr, "invalid ident (must be hex, <=1024 chars)\n");
        free(buf);
        free(hashes);
        free(chunk_offsets);
        free(chunk_sizes);
        close(fd);
        return 1;
    }
    if (strlen(filename_field) == 0 || strlen(filename_field) > 256) {
        fprintf(stderr, "invalid filename\n");
        free(buf);
        free(hashes);
        free(chunk_offsets);
        free(chunk_sizes);
        close(fd);
        return 1;
    }

    FILE *outf = fopen(output_path, "w");
    if (!outf) {
        perror("fopen output");
        free(buf);
        free(hashes);
        free(chunk_offsets);
        free(chunk_sizes);
        close(fd);
        return 1;
    }

    fprintf(outf, "ident:%s\n", ident_field);
    fprintf(outf, "filename:%s\n", filename_field);
    fprintf(outf, "size:%u\n", file_size);
    fprintf(outf, "nhashes:%u\n", nhashes);
    fprintf(outf, "hashes:\n");
    for (uint32_t i = 1; i <= nhashes; i++) {
        fprintf(outf, "\t%s\n", hashes[i]);
    }
    fprintf(outf, "nchunks:%u\n", nchunks);
    fprintf(outf, "chunks:\n");
    for (uint32_t i = 0; i < nchunks; i++) {
        fprintf(outf, "\t%s,%u,%u\n", hashes[nchunks + i], chunk_offsets[i], chunk_sizes[i]);
    }

    fclose(outf);
    free(buf);
    free(hashes);
    free(chunk_offsets);
    free(chunk_sizes);
    close(fd);

    return 0;
}
