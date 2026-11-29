#include "core/sha256.h"

#include <stdio.h>
#include <string.h>

static uint32_t g_sha256_iv[8];
static uint32_t g_sha256_rc[64];
static bool g_sha256_ready = false;

static bool is_prime_u32(uint32_t n) {
    if (n < 2u) {
        return false;
    }
    for (uint32_t d = 2u; d * d <= n; ++d) {
        if (n % d == 0u) {
            return false;
        }
    }
    return true;
}

/* Computes floor(frac(sqrt(p)) * 2^32) via Newton's method in IEEE-754 binary64. */
static uint32_t frac_sqrt_u32(uint32_t p) {
    double dp = (double)p;
    double x = dp * 0.5 + 1.0;
    for (int i = 0; i < 16; ++i) {
        x = 0.5 * (x + dp / x);
    }
    double frac = x - (double)(uint32_t)x;
    return (uint32_t)(frac * 4294967296.0);
}

/* Computes floor(frac(cbrt(p)) * 2^32) via Newton's method in IEEE-754 binary64. */
static uint32_t frac_cbrt_u32(uint32_t p) {
    double dp = (double)p;
    double x = dp / 3.0 + 1.0;
    for (int i = 0; i < 24; ++i) {
        x = (2.0 * x + dp / (x * x)) / 3.0;
    }
    double frac = x - (double)(uint32_t)x;
    return (uint32_t)(frac * 4294967296.0);
}

static void sha256_init_constants(void) {
    if (g_sha256_ready) {
        return;
    }
    uint32_t found = 0u;
    for (uint32_t n = 2u; found < 64u; ++n) {
        if (!is_prime_u32(n)) {
            continue;
        }
        if (found < 8u) {
            g_sha256_iv[found] = frac_sqrt_u32(n);
        }
        g_sha256_rc[found] = frac_cbrt_u32(n);
        found++;
    }
    g_sha256_ready = true;
}

static uint32_t rotr32(uint32_t x, uint32_t bits) {
    return (x >> bits) | (x << (32u - bits));
}

static uint32_t load_be32(const uint8_t p[4]) {
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |
           ((uint32_t)p[3]);
}

static void store_be32(uint8_t p[4], uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8)  & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static void sha256_compress(uint32_t st[8], const uint8_t blk[64]) {
    uint32_t w[64];
    for (size_t i = 0; i < 16; ++i) {
        w[i] = load_be32(blk + i * 4u);
    }
    for (size_t i = 16; i < 64; ++i) {
        uint32_t s0 = rotr32(w[i - 15], 7u) ^ rotr32(w[i - 15], 18u) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr32(w[i - 2], 17u) ^ rotr32(w[i - 2], 19u) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = st[0];
    uint32_t b = st[1];
    uint32_t c = st[2];
    uint32_t d = st[3];
    uint32_t e = st[4];
    uint32_t f = st[5];
    uint32_t g = st[6];
    uint32_t h = st[7];

    for (size_t i = 0; i < 64; ++i) {
        uint32_t big_s1 = rotr32(e, 6u) ^ rotr32(e, 11u) ^ rotr32(e, 25u);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + big_s1 + ch + g_sha256_rc[i] + w[i];
        uint32_t big_s0 = rotr32(a, 2u) ^ rotr32(a, 13u) ^ rotr32(a, 22u);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = big_s0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    st[0] += a;
    st[1] += b;
    st[2] += c;
    st[3] += d;
    st[4] += e;
    st[5] += f;
    st[6] += g;
    st[7] += h;
}

void tarski_sha256_init(TarskiSha256Ctx *ctx) {
    if (!ctx) {
        return;
    }
    sha256_init_constants();
    memcpy(ctx->state, g_sha256_iv, sizeof(ctx->state));
    ctx->total_bytes = 0u;
    ctx->block_len = 0u;
}

void tarski_sha256_update(TarskiSha256Ctx *ctx, const void *data, size_t len) {
    if (!ctx || (!data && len > 0)) {
        return;
    }
    const uint8_t *bytes = (const uint8_t *)data;
    ctx->total_bytes += (uint64_t)len;

    if (ctx->block_len > 0u) {
        size_t space = 64u - ctx->block_len;
        size_t take = (len < space) ? len : space;
        memcpy(ctx->block + ctx->block_len, bytes, take);
        ctx->block_len += take;
        bytes += take;
        len -= take;

        if (ctx->block_len == 64u) {
            sha256_compress(ctx->state, ctx->block);
            ctx->block_len = 0u;
        }
    }

    while (len >= 64u) {
        sha256_compress(ctx->state, bytes);
        bytes += 64u;
        len -= 64u;
    }

    if (len > 0u) {
        memcpy(ctx->block, bytes, len);
        ctx->block_len = len;
    }
}

void tarski_sha256_final(TarskiSha256Ctx *ctx, uint8_t out_digest[TARSKI_SHA256_DIGEST_SIZE]) {
    if (!ctx || !out_digest) {
        return;
    }

    uint64_t total_bits = ctx->total_bytes * 8u;

    ctx->block[ctx->block_len++] = 0x80u;
    if (ctx->block_len > 56u) {
        memset(ctx->block + ctx->block_len, 0, 64u - ctx->block_len);
        sha256_compress(ctx->state, ctx->block);
        ctx->block_len = 0u;
    }

    memset(ctx->block + ctx->block_len, 0, 56u - ctx->block_len);
    store_be32(ctx->block + 56u, (uint32_t)(total_bits >> 32));
    store_be32(ctx->block + 60u, (uint32_t)(total_bits & 0xFFFFFFFFu));
    sha256_compress(ctx->state, ctx->block);

    for (size_t i = 0; i < 8; ++i) {
        store_be32(out_digest + i * 4u, ctx->state[i]);
    }
}

void tarski_sha256_bytes(const void *data, size_t len, uint8_t out_digest[TARSKI_SHA256_DIGEST_SIZE]) {
    TarskiSha256Ctx ctx;
    tarski_sha256_init(&ctx);
    tarski_sha256_update(&ctx, data, len);
    tarski_sha256_final(&ctx, out_digest);
}

bool tarski_sha256_file(const char *path, uint8_t out_digest[TARSKI_SHA256_DIGEST_SIZE]) {
    if (!path || !out_digest) {
        return false;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }

    TarskiSha256Ctx ctx;
    tarski_sha256_init(&ctx);

    uint8_t buf[4096];
    for (;;) {
        size_t n = fread(buf, 1u, sizeof(buf), fp);
        if (n > 0u) {
            tarski_sha256_update(&ctx, buf, n);
        }
        if (n < sizeof(buf)) {
            if (ferror(fp)) {
                fclose(fp);
                return false;
            }
            break;
        }
    }

    fclose(fp);
    tarski_sha256_final(&ctx, out_digest);
    return true;
}

void tarski_sha256_to_hex(const uint8_t digest[TARSKI_SHA256_DIGEST_SIZE], char out_hex[TARSKI_SHA256_HEX_SIZE]) {
    static const char HEX[] = "0123456789abcdef";
    for (size_t i = 0; i < TARSKI_SHA256_DIGEST_SIZE; ++i) {
        out_hex[i * 2u]      = HEX[(digest[i] >> 4) & 0x0Fu];
        out_hex[i * 2u + 1u] = HEX[digest[i] & 0x0Fu];
    }
    out_hex[64] = '\0';
}