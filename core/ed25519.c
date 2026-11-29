#include "core/ed25519.h"

#include <string.h>

static uint64_t rotr64(uint64_t x, uint32_t n) {
    return (x >> n) | (x << (64u - n));
}

static uint64_t load_be64(const uint8_t p[8]) {
    return ((uint64_t)p[0] << 56) | ((uint64_t)p[1] << 48) |
           ((uint64_t)p[2] << 40) | ((uint64_t)p[3] << 32) |
           ((uint64_t)p[4] << 24) | ((uint64_t)p[5] << 16) |
           ((uint64_t)p[6] << 8)  | ((uint64_t)p[7]);
}

static void store_be64(uint8_t p[8], uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        p[i] = (uint8_t)((v >> (56 - i * 8)) & 0xFFu);
    }
}

static uint64_t g_sha512_iv[8];
static uint64_t g_sha512_rc[80];
static bool g_sha512_ready = false;

static bool is_prime_u32(uint32_t n) {
    if (n < 2u) return false;
    for (uint32_t d = 2u; d * d <= n; ++d) {
        if (n % d == 0u) return false;
    }
    return true;
}

static void sha512_init_constants(void) {
    if (g_sha512_ready) return;
    uint32_t primes[80];
    uint32_t cnt = 0u;
    for (uint32_t n = 2u; cnt < 80u; ++n) {
        if (is_prime_u32(n)) primes[cnt++] = n;
    }
    for (int i = 0; i < 8; ++i) {
        uint32_t p = primes[i];
        uint64_t ip = 1u;
        while ((ip + 1u) * (ip + 1u) <= p) ip++;
        uint64_t rem = p - ip * ip;
        uint64_t q_hi = 0u, q_lo = ip;
        uint64_t r2_hi = 0u, r2_lo = rem;
        for (int b = 0; b < 64; ++b) {
            r2_hi = (r2_hi << 2) | (r2_lo >> 62);
            r2_lo <<= 2;
            uint64_t c_hi = (q_hi << 2) | (q_lo >> 62);
            uint64_t c_lo = (q_lo << 2) | 1u;
            q_hi = (q_hi << 1) | (q_lo >> 63);
            q_lo <<= 1;
            if (r2_hi > c_hi || (r2_hi == c_hi && r2_lo >= c_lo)) {
                uint64_t borrow = (r2_lo < c_lo) ? 1u : 0u;
                r2_lo -= c_lo;
                r2_hi -= c_hi + borrow;
                q_lo |= 1u;
            }
        }
        g_sha512_iv[i] = q_lo;
    }
    for (int i = 0; i < 80; ++i) {
        uint32_t p = primes[i];
        uint64_t ip = 1u;
        while ((ip + 1u) * (ip + 1u) * (ip + 1u) <= p) ip++;
        uint64_t rem_h = 0u, rem_m = 0u, rem_l = (uint64_t)p - ip * ip * ip;
        uint64_t q_l = ip;
        uint64_t q_h = 0u;
        for (int b = 0; b < 64; ++b) {
            rem_h = (rem_h << 3) | (rem_m >> 61);
            rem_m = (rem_m << 3) | (rem_l >> 61);
            rem_l <<= 3;

            uint64_t a0 = q_l & 0xFFFFFFFFu, a1 = q_l >> 32;
            uint64_t a2 = q_h;
            uint64_t p00 = a0 * a0;
            uint64_t p01 = a0 * a1;
            uint64_t p11 = a1 * a1;
            uint64_t p02 = a0 * a2;
            uint64_t p12 = a1 * a2;
            uint64_t p22 = a2 * a2;

            uint64_t s0 = p00;
            uint64_t s1 = (s0 >> 32) + 2u * (p01 & 0xFFFFFFFFu);
            uint64_t sq_l = (s0 & 0xFFFFFFFFu) | (s1 << 32);

            uint64_t s2 = (s1 >> 32) + 2u * (p01 >> 32) + (p11 & 0xFFFFFFFFu) + 2u * (p02 & 0xFFFFFFFFu);
            uint64_t s3 = (s2 >> 32) + (p11 >> 32) + 2u * (p02 >> 32) + 2u * (p12 & 0xFFFFFFFFu);
            uint64_t sq_m = (s2 & 0xFFFFFFFFu) | (s3 << 32);
            uint64_t sq_h = (s3 >> 32) + 2u * (p12 >> 32) + p22;

            uint64_t t_l = sq_l * 12u;
            uint64_t c0 = ((sq_l & 0xFFFFFFFFu) * 12u) >> 32;
            uint64_t c1 = ((sq_l >> 32) * 12u + c0) >> 32;
            uint64_t t_m = sq_m * 12u + c1;
            uint64_t d0 = ((sq_m & 0xFFFFFFFFu) * 12u) >> 32;
            uint64_t d1 = ((sq_m >> 32) * 12u + d0) >> 32;
            uint64_t t_h = sq_h * 12u + d1;

            uint64_t add_l = q_l * 6u + 1u;
            uint64_t ac0 = ((q_l & 0xFFFFFFFFu) * 6u + 1u) >> 32;
            uint64_t ac1 = ((q_l >> 32) * 6u + ac0) >> 32;
            uint64_t add_m = q_h * 6u + ac1;
            uint64_t old_tl = t_l;
            t_l += add_l;
            uint64_t carry = (t_l < old_tl) ? 1u : 0u;
            uint64_t old_tm = t_m;
            t_m += add_m + carry;
            if (t_m < old_tm || (carry && t_m == old_tm)) t_h++;

            q_h = (q_h << 1) | (q_l >> 63);
            q_l <<= 1;

            bool ge = (rem_h > t_h) || (rem_h == t_h && (rem_m > t_m || (rem_m == t_m && rem_l >= t_l)));
            if (ge) {
                uint64_t b1 = (rem_l < t_l) ? 1u : 0u;
                rem_l -= t_l;
                uint64_t b2 = (rem_m < t_m + b1 || (b1 && t_m == UINT64_MAX)) ? 1u : 0u;
                rem_m -= t_m + b1;
                rem_h -= t_h + b2;
                q_l |= 1u;
            }
        }
        g_sha512_rc[i] = q_l;
    }
    g_sha512_ready = true;
}

typedef struct Sha512Ctx {
    uint64_t state[8];
    uint64_t total_lo;
    uint64_t total_hi;
    uint8_t buf[128];
    size_t buf_len;
} Sha512Ctx;

static void sha512_compress(uint64_t st[8], const uint8_t blk[128]) {
    uint64_t w[80];
    for (int i = 0; i < 16; ++i) w[i] = load_be64(blk + i * 8);
    for (int i = 16; i < 80; ++i) {
        uint64_t s0 = rotr64(w[i - 15], 1u) ^ rotr64(w[i - 15], 8u) ^ (w[i - 15] >> 7);
        uint64_t s1 = rotr64(w[i - 2], 19u) ^ rotr64(w[i - 2], 61u) ^ (w[i - 2] >> 6);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint64_t a = st[0], b = st[1], c = st[2], d = st[3];
    uint64_t e = st[4], f = st[5], g = st[6], h = st[7];
    for (int i = 0; i < 80; ++i) {
        uint64_t S1 = rotr64(e, 14u) ^ rotr64(e, 18u) ^ rotr64(e, 41u);
        uint64_t ch = (e & f) ^ ((~e) & g);
        uint64_t t1 = h + S1 + ch + g_sha512_rc[i] + w[i];
        uint64_t S0 = rotr64(a, 28u) ^ rotr64(a, 34u) ^ rotr64(a, 39u);
        uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint64_t t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    st[0] += a; st[1] += b; st[2] += c; st[3] += d;
    st[4] += e; st[5] += f; st[6] += g; st[7] += h;
}

static void sha512_init(Sha512Ctx *ctx) {
    sha512_init_constants();
    memcpy(ctx->state, g_sha512_iv, sizeof(ctx->state));
    ctx->total_lo = 0u;
    ctx->total_hi = 0u;
    ctx->buf_len = 0u;
}

static void sha512_update(Sha512Ctx *ctx, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint64_t old = ctx->total_lo;
    ctx->total_lo += (uint64_t)len;
    if (ctx->total_lo < old) ctx->total_hi++;
    if (ctx->buf_len > 0u) {
        size_t take = 128u - ctx->buf_len;
        if (len < take) take = len;
        memcpy(ctx->buf + ctx->buf_len, p, take);
        ctx->buf_len += take;
        p += take; len -= take;
        if (ctx->buf_len == 128u) {
            sha512_compress(ctx->state, ctx->buf);
            ctx->buf_len = 0u;
        }
    }
    while (len >= 128u) {
        sha512_compress(ctx->state, p);
        p += 128u; len -= 128u;
    }
    if (len > 0u) {
        memcpy(ctx->buf, p, len);
        ctx->buf_len = len;
    }
}

static void sha512_final(Sha512Ctx *ctx, uint8_t out[64]) {
    uint64_t bits_lo = ctx->total_lo << 3;
    uint64_t bits_hi = (ctx->total_hi << 3) | (ctx->total_lo >> 61);
    ctx->buf[ctx->buf_len++] = 0x80u;
    if (ctx->buf_len > 112u) {
        memset(ctx->buf + ctx->buf_len, 0, 128u - ctx->buf_len);
        sha512_compress(ctx->state, ctx->buf);
        ctx->buf_len = 0u;
    }
    memset(ctx->buf + ctx->buf_len, 0, 112u - ctx->buf_len);
    store_be64(ctx->buf + 112u, bits_hi);
    store_be64(ctx->buf + 120u, bits_lo);
    sha512_compress(ctx->state, ctx->buf);
    for (int i = 0; i < 8; ++i) store_be64(out + i * 8, ctx->state[i]);
}

typedef struct gf { int64_t v[16]; } gf;
typedef struct ed_pt { gf c[4]; } ed_pt;

static void gf_set0(gf *o) { for (int i = 0; i < 16; ++i) o->v[i] = 0; }
static void gf_set1(gf *o) { gf_set0(o); o->v[0] = 1; }
static void gf_add(gf *o, const gf *a, const gf *b) { for (int i = 0; i < 16; ++i) o->v[i] = a->v[i] + b->v[i]; }
static void gf_sub(gf *o, const gf *a, const gf *b) { for (int i = 0; i < 16; ++i) o->v[i] = a->v[i] - b->v[i]; }

static void gf_carry(gf *o) {
    for (int i = 0; i < 16; ++i) {
        o->v[i] += (1LL << 16);
        int64_t c = o->v[i] >> 16;
        o->v[(i + 1) * (i < 15)] += (c - 1) + 37 * (c - 1) * (i == 15);
        o->v[i] -= c * 65536LL;
    }
}

static void gf_mul(gf *o, const gf *a, const gf *b) {
    int64_t t[31];
    for (int i = 0; i < 31; ++i) t[i] = 0;
    for (int i = 0; i < 16; ++i) {
        for (int j = 0; j < 16; ++j) {
            t[i + j] += a->v[i] * b->v[j];
        }
    }
    for (int i = 0; i < 15; ++i) t[i] += 38 * t[i + 16];
    for (int i = 0; i < 16; ++i) o->v[i] = t[i];
    gf_carry(o);
    gf_carry(o);
}

static void gf_sq(gf *o, const gf *a) { gf_mul(o, a, a); }

static void gf_sel(gf *p, gf *q, int b) {
    int64_t c = ~(int64_t)(b - 1);
    for (int i = 0; i < 16; ++i) {
        int64_t t = c & (p->v[i] ^ q->v[i]);
        p->v[i] ^= t;
        q->v[i] ^= t;
    }
}

static void gf_inv(gf *o, const gf *i) {
    gf c = *i;
    for (int a = 253; a >= 0; --a) {
        gf_sq(&c, &c);
        if (a != 2 && a != 4) gf_mul(&c, &c, i);
    }
    *o = c;
}

static void gf_pow2523(gf *o, const gf *i) {
    gf c = *i;
    for (int a = 250; a >= 0; --a) {
        gf_sq(&c, &c);
        if (a != 1) gf_mul(&c, &c, i);
    }
    *o = c;
}

static void gf_pack(uint8_t o[32], const gf *n) {
    gf m, t = *n;
    gf_carry(&t); gf_carry(&t); gf_carry(&t);
    for (int j = 0; j < 2; ++j) {
        m.v[0] = t.v[0] - 0xffed;
        for (int i = 1; i < 15; ++i) {
            m.v[i] = t.v[i] - 0xffff - ((m.v[i - 1] >> 16) & 1);
            m.v[i - 1] &= 0xffff;
        }
        m.v[15] = t.v[15] - 0x7fff - ((m.v[14] >> 16) & 1);
        int b = (int)((m.v[15] >> 16) & 1);
        m.v[14] &= 0xffff;
        gf_sel(&t, &m, 1 - b);
    }
    for (int i = 0; i < 16; ++i) {
        o[2 * i]     = (uint8_t)(t.v[i] & 0xff);
        o[2 * i + 1] = (uint8_t)((t.v[i] >> 8) & 0xff);
    }
}

static void gf_unpack(gf *o, const uint8_t n[32]) {
    for (int i = 0; i < 16; ++i) {
        o->v[i] = (int64_t)n[2 * i] + ((int64_t)n[2 * i + 1] << 8);
    }
    o->v[15] &= 0x7fff;
}

static int gf_neq(const gf *a, const gf *b) {
    uint8_t c[32], d[32];
    gf_pack(c, a);
    gf_pack(d, b);
    uint8_t diff = 0u;
    for (int i = 0; i < 32; ++i) diff |= (uint8_t)(c[i] ^ d[i]);
    return diff != 0u;
}

static int gf_par(const gf *a) {
    uint8_t d[32];
    gf_pack(d, a);
    return d[0] & 1;
}

static const gf GF_D  = {{0x78a3,0x1359,0x4dca,0x75eb,0xd8ab,0x4141,0x0a4d,0x0070,0xe898,0x7779,0x4079,0x8cc7,0xfe73,0x2b6f,0x6cee,0x5203}};
static const gf GF_D2 = {{0xf159,0x26b2,0x9b94,0xebd6,0xb156,0x8283,0x149a,0x00e0,0xd130,0xeef3,0x80f2,0x198e,0xfce7,0x56df,0xd9dc,0x2406}};
static const gf GF_X  = {{0xd51a,0x8f25,0x2d60,0xc956,0xa7b2,0x9525,0xc760,0x692c,0xdc5c,0xfdd6,0xe231,0xc0a4,0x53fe,0xcd6e,0x36d3,0x2169}};
static const gf GF_Y  = {{0x6658,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666}};
static const gf GF_I  = {{0xa0b0,0x4a0e,0x1b27,0xc4ee,0xe478,0xad2f,0x1806,0x2f43,0xd7a7,0x3dfb,0x0099,0x2b4d,0xdf0b,0x4fc1,0x2480,0x2b83}};

static void pt_add(ed_pt *p, const ed_pt *q) {
    gf a, b, c, d, t, e, f, g, h;
    gf_sub(&a, &p->c[1], &p->c[0]);
    gf_sub(&t, &q->c[1], &q->c[0]);
    gf_mul(&a, &a, &t);
    gf_add(&b, &p->c[0], &p->c[1]);
    gf_add(&t, &q->c[0], &q->c[1]);
    gf_mul(&b, &b, &t);
    gf_mul(&c, &p->c[3], &q->c[3]);
    gf_mul(&c, &c, &GF_D2);
    gf_mul(&d, &p->c[2], &q->c[2]);
    gf_add(&d, &d, &d);
    gf_sub(&e, &b, &a);
    gf_sub(&f, &d, &c);
    gf_add(&g, &d, &c);
    gf_add(&h, &b, &a);
    gf_mul(&p->c[0], &e, &f);
    gf_mul(&p->c[1], &h, &g);
    gf_mul(&p->c[2], &g, &f);
    gf_mul(&p->c[3], &e, &h);
}

static void pt_cswap(ed_pt *p, ed_pt *q, uint8_t b) {
    for (int i = 0; i < 4; ++i) gf_sel(&p->c[i], &q->c[i], b);
}

static void pt_pack(uint8_t r[32], const ed_pt *p) {
    gf tx, ty, zi;
    gf_inv(&zi, &p->c[2]);
    gf_mul(&tx, &p->c[0], &zi);
    gf_mul(&ty, &p->c[1], &zi);
    gf_pack(r, &ty);
    r[31] ^= (uint8_t)(gf_par(&tx) << 7);
}

static void pt_scalarmult(ed_pt *p, const ed_pt *q, const uint8_t s[32]) {
    ed_pt base = *q;
    gf_set0(&p->c[0]); gf_set1(&p->c[1]); gf_set1(&p->c[2]); gf_set0(&p->c[3]);
    for (int i = 255; i >= 0; --i) {
        uint8_t b = (uint8_t)((s[i / 8] >> (i & 7)) & 1);
        pt_cswap(p, &base, b);
        pt_add(&base, p);
        pt_add(p, p);
        pt_cswap(p, &base, b);
    }
}

static void pt_scalarbase(ed_pt *p, const uint8_t s[32]) {
    ed_pt q;
    q.c[0] = GF_X;
    q.c[1] = GF_Y;
    gf_set1(&q.c[2]);
    gf_mul(&q.c[3], &GF_X, &GF_Y);
    pt_scalarmult(p, &q, s);
}

static int pt_unpack_neg(ed_pt *r, const uint8_t p[32]) {
    gf t, chk, num, den, den2, den4, den6, zero;
    gf_set0(&zero);
    gf_set1(&r->c[2]);
    gf_unpack(&r->c[1], p);
    gf_sq(&num, &r->c[1]);
    gf_mul(&den, &num, &GF_D);
    gf_sub(&num, &num, &r->c[2]);
    gf_add(&den, &r->c[2], &den);

    gf_sq(&den2, &den);
    gf_sq(&den4, &den2);
    gf_mul(&den6, &den4, &den2);
    gf_mul(&t, &den6, &num);
    gf_mul(&t, &t, &den);

    gf_pow2523(&t, &t);
    gf_mul(&t, &t, &num);
    gf_mul(&t, &t, &den);
    gf_mul(&t, &t, &den);
    gf_mul(&r->c[0], &t, &den);

    gf_sq(&chk, &r->c[0]);
    gf_mul(&chk, &chk, &den);
    if (gf_neq(&chk, &num)) gf_mul(&r->c[0], &r->c[0], &GF_I);

    gf_sq(&chk, &r->c[0]);
    gf_mul(&chk, &chk, &den);
    if (gf_neq(&chk, &num)) return -1;

    if (gf_par(&r->c[0]) == (p[31] >> 7)) gf_sub(&r->c[0], &zero, &r->c[0]);
    gf_mul(&r->c[3], &r->c[0], &r->c[1]);
    return 0;
}

static const uint64_t ED_L[32] = {
    0xed,0xd3,0xf5,0x5c,0x1a,0x63,0x12,0x58,0xd6,0x9c,0xf7,0xa2,0xde,0xf9,0xde,0x14,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0x10
};

static void modL(uint8_t r[32], int64_t x[64]) {
    for (int i = 63; i >= 32; --i) {
        int64_t carry = 0;
        for (int j = i - 32; j < i - 12; ++j) {
            x[j] += carry - 16 * x[i] * (int64_t)ED_L[j - (i - 32)];
            carry = (x[j] + 128) >> 8;
            x[j] -= carry * 256LL;
        }
        x[i - 12] += carry;
        x[i] = 0;
    }
    int64_t carry = 0;
    for (int j = 0; j < 32; ++j) {
        x[j] += carry - (x[31] >> 4) * (int64_t)ED_L[j];
        carry = x[j] >> 8;
        x[j] &= 255;
    }
    for (int j = 0; j < 32; ++j) x[j] -= carry * (int64_t)ED_L[j];
    for (int i = 0; i < 32; ++i) {
        x[i + 1] += x[i] >> 8;
        r[i] = (uint8_t)(x[i] & 255);
    }
}

static void reduce64(uint8_t r[64]) {
    int64_t x[64];
    for (int i = 0; i < 64; ++i) x[i] = (int64_t)r[i];
    memset(r, 0, 64);
    modL(r, x);
}

void tarski_ed25519_public_key(
    uint8_t out_pk[TARSKI_ED25519_PK_SIZE],
    const uint8_t seed[TARSKI_ED25519_SEED_SIZE]
) {
    uint8_t h[64];
    Sha512Ctx ctx;
    sha512_init(&ctx);
    sha512_update(&ctx, seed, 32u);
    sha512_final(&ctx, h);

    h[0]  &= 248u;
    h[31] &= 127u;
    h[31] |= 64u;

    ed_pt p;
    pt_scalarbase(&p, h);
    pt_pack(out_pk, &p);
}

void tarski_ed25519_sign(
    uint8_t out_sig[TARSKI_ED25519_SIG_SIZE],
    const uint8_t *msg,
    size_t msg_len,
    const uint8_t seed[TARSKI_ED25519_SEED_SIZE],
    const uint8_t pk[TARSKI_ED25519_PK_SIZE]
) {
    uint8_t d[64], r[64], hram[64];
    Sha512Ctx ctx;

    sha512_init(&ctx);
    sha512_update(&ctx, seed, 32u);
    sha512_final(&ctx, d);
    d[0]  &= 248u;
    d[31] &= 127u;
    d[31] |= 64u;

    sha512_init(&ctx);
    sha512_update(&ctx, d + 32, 32u);
    if (msg && msg_len > 0u) sha512_update(&ctx, msg, msg_len);
    sha512_final(&ctx, r);
    reduce64(r);

    ed_pt p;
    pt_scalarbase(&p, r);
    pt_pack(out_sig, &p);

    sha512_init(&ctx);
    sha512_update(&ctx, out_sig, 32u);
    sha512_update(&ctx, pk, 32u);
    if (msg && msg_len > 0u) sha512_update(&ctx, msg, msg_len);
    sha512_final(&ctx, hram);
    reduce64(hram);

    int64_t x[64];
    for (int i = 0; i < 32; ++i) x[i] = (int64_t)r[i];
    for (int i = 32; i < 64; ++i) x[i] = 0;
    for (int i = 0; i < 32; ++i) {
        for (int j = 0; j < 32; ++j) {
            x[i + j] += (int64_t)hram[i] * (int64_t)d[j];
        }
    }
    modL(out_sig + 32, x);
}

bool tarski_ed25519_verify(
    const uint8_t sig[TARSKI_ED25519_SIG_SIZE],
    const uint8_t *msg,
    size_t msg_len,
    const uint8_t pk[TARSKI_ED25519_PK_SIZE]
) {
    if (!sig || !pk) return false;
    ed_pt p, q;
    if (pt_unpack_neg(&q, pk) != 0) return false;

    uint8_t h[64];
    Sha512Ctx ctx;
    sha512_init(&ctx);
    sha512_update(&ctx, sig, 32u);
    sha512_update(&ctx, pk, 32u);
    if (msg && msg_len > 0u) sha512_update(&ctx, msg, msg_len);
    sha512_final(&ctx, h);
    reduce64(h);

    pt_scalarmult(&p, &q, h);
    pt_scalarbase(&q, sig + 32);
    pt_add(&p, &q);

    uint8_t t[32];
    pt_pack(t, &p);
    uint8_t diff = 0u;
    for (int i = 0; i < 32; ++i) diff |= (uint8_t)(t[i] ^ sig[i]);
    return diff == 0u;
}

void tarski_hex_encode(const uint8_t *in, size_t len, char *out_hex) {
    static const char HEX[] = "0123456789abcdef";
    for (size_t i = 0u; i < len; ++i) {
        out_hex[i * 2u]      = HEX[(in[i] >> 4) & 0x0Fu];
        out_hex[i * 2u + 1u] = HEX[in[i] & 0x0Fu];
    }
    out_hex[len * 2u] = '\0';
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

bool tarski_hex_decode(const char *hex, uint8_t *out, size_t out_len) {
    if (!hex || !out) return false;
    for (size_t i = 0u; i < out_len; ++i) {
        int hi = hex_nibble(hex[i * 2u]);
        int lo = hex_nibble(hex[i * 2u + 1u]);
        if (hi < 0 || lo < 0) return false;
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return hex[out_len * 2u] == '\0';
}