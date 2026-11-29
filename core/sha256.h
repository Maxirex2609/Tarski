#ifndef TARSKI_CORE_SHA256_H
#define TARSKI_CORE_SHA256_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TARSKI_SHA256_DIGEST_SIZE 32u
#define TARSKI_SHA256_HEX_SIZE    65u /* 64 lowercase hex chars + NUL */

typedef struct TarskiSha256Ctx {
    uint32_t state[8];
    uint64_t total_bytes;
    uint8_t block[64];
    size_t block_len;
} TarskiSha256Ctx;

void tarski_sha256_init(TarskiSha256Ctx *ctx);
void tarski_sha256_update(TarskiSha256Ctx *ctx, const void *data, size_t len);
void tarski_sha256_final(TarskiSha256Ctx *ctx, uint8_t out_digest[TARSKI_SHA256_DIGEST_SIZE]);

/* One-shot helpers for buffers, files, and hex encoding. */
void tarski_sha256_bytes(const void *data, size_t len, uint8_t out_digest[TARSKI_SHA256_DIGEST_SIZE]);
bool tarski_sha256_file(const char *path, uint8_t out_digest[TARSKI_SHA256_DIGEST_SIZE]);
void tarski_sha256_to_hex(const uint8_t digest[TARSKI_SHA256_DIGEST_SIZE], char out_hex[TARSKI_SHA256_HEX_SIZE]);

#endif /* TARSKI_CORE_SHA256_H */