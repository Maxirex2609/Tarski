#include "core/arena.h"
#include "core/ed25519.h"
#include "core/intern.h"
#include "core/sha256.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void test_arena_basic_and_alignment(void) {
    TarskiArena arena;
    assert(tarski_arena_init(&arena, 256));

    void *p1 = tarski_arena_alloc_aligned(&arena, 7, 1);
    void *p8 = tarski_arena_alloc_aligned(&arena, 13, 8);
    void *p16 = tarski_arena_alloc_aligned(&arena, 24, 16);
    void *p64 = tarski_arena_alloc_aligned(&arena, 32, 64);

    assert(p1 && p8 && p16 && p64);
    assert(((uintptr_t)p8 % 8u) == 0u);
    assert(((uintptr_t)p16 % 16u) == 0u);
    assert(((uintptr_t)p64 % 64u) == 0u);
    assert(tarski_arena_alloc_aligned(&arena, 16, 3) == NULL);

    tarski_arena_destroy(&arena);
}

static void test_arena_calloc_and_strndup(void) {
    TarskiArena arena;
    assert(tarski_arena_init(&arena, 128));

    uint64_t *arr = (uint64_t *)tarski_arena_calloc(&arena, 8, sizeof(uint64_t));
    assert(arr != NULL);
    for (size_t i = 0; i < 8; ++i) {
        assert(arr[i] == 0);
    }
    assert(tarski_arena_calloc(&arena, SIZE_MAX, 2) == NULL);

    const char *raw = "Nat.add_comm_extra";
    char *slice = tarski_arena_strndup(&arena, raw, 12);
    assert(slice != NULL);
    assert(strcmp(slice, "Nat.add_comm") == 0);

    tarski_arena_destroy(&arena);
}

static void test_arena_growth_and_reset(void) {
    TarskiArena arena;
    assert(tarski_arena_init(&arena, 64));

    char *first_str = tarski_arena_strndup(&arena, "pinned_pointer", 14);
    assert(first_str != NULL);

    for (int i = 0; i < 20; ++i) {
        void *blk = tarski_arena_alloc(&arena, 40);
        assert(blk != NULL);
        memset(blk, 0xAB, 40);
    }
    void *big = tarski_arena_alloc(&arena, 512);
    assert(big != NULL);
    memset(big, 0xCD, 512);

    assert(strcmp(first_str, "pinned_pointer") == 0);
    assert(tarski_arena_bytes_used(&arena) > 512);

    tarski_arena_reset(&arena);
    assert(tarski_arena_bytes_used(&arena) == 0);

    void *reused = tarski_arena_alloc(&arena, 32);
    assert(reused != NULL);
    assert(tarski_arena_bytes_used(&arena) >= 32);

    tarski_arena_destroy(&arena);
}

static void test_intern_basic_and_dedup(void) {
    TarskiIntern tbl;
    assert(tarski_intern_init(&tbl, 64));

    TarskiSymId a = tarski_intern_put_cstr(&tbl, "propext");
    TarskiSymId b = tarski_intern_put_cstr(&tbl, "Classical.choice");
    TarskiSymId c = tarski_intern_put(&tbl, "propext_suffix", 7);
    TarskiSymId empty = tarski_intern_put(&tbl, "", 0);

    assert(a == 0u);
    assert(b == 1u);
    assert(c == a);
    assert(empty == 2u);
    assert(tarski_intern_count(&tbl) == 3u);

    assert(strcmp(tarski_intern_str(&tbl, a), "propext") == 0);
    assert(tarski_intern_len(&tbl, b) == 16u);
    assert(tarski_intern_find(&tbl, "Classical.choice", 16) == b);
    assert(tarski_intern_find(&tbl, "sorryAx", 7) == TARSKI_SYM_INVALID);

    tarski_intern_destroy(&tbl);
}

static void test_intern_stress_rehash(void) {
    TarskiIntern tbl;
    assert(tarski_intern_init(&tbl, 64));

    char buf[64];
    for (uint32_t i = 0; i < 5000u; ++i) {
        int n = snprintf(buf, sizeof(buf), "Mathlib.Algebra.Lemma_%u", i);
        assert(n > 0);
        TarskiSymId id = tarski_intern_put(&tbl, buf, (size_t)n);
        assert(id == i);
    }
    assert(tarski_intern_count(&tbl) == 5000u);

    for (uint32_t i = 0; i < 5000u; ++i) {
        int n = snprintf(buf, sizeof(buf), "Mathlib.Algebra.Lemma_%u", i);
        assert(n > 0);
        TarskiSymId id = tarski_intern_find(&tbl, buf, (size_t)n);
        assert(id == i);
        assert(tarski_intern_len(&tbl, id) == (uint32_t)n);
        assert(strcmp(tarski_intern_str(&tbl, id), buf) == 0);
    }

    tarski_intern_destroy(&tbl);
}

static void test_sha256_nist_vectors(void) {
    uint8_t digest[TARSKI_SHA256_DIGEST_SIZE];
    char hex[TARSKI_SHA256_HEX_SIZE];

    tarski_sha256_bytes("", 0, digest);
    tarski_sha256_to_hex(digest, hex);
    assert(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0);

    tarski_sha256_bytes("abc", 3, digest);
    tarski_sha256_to_hex(digest, hex);
    assert(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);

    const char *msg = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    TarskiSha256Ctx ctx;
    tarski_sha256_init(&ctx);
    tarski_sha256_update(&ctx, msg, 17);
    tarski_sha256_update(&ctx, msg + 17, strlen(msg) - 17);
    tarski_sha256_final(&ctx, digest);
    tarski_sha256_to_hex(digest, hex);
    assert(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0);
}

static void test_ed25519_rfc8032(void) {
    /* RFC 8032 Section 7.1 TEST 1 (empty message) */
    const char *seed_hex = "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60";
    const char *pk_exp   = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a";
    const char *sig_exp  = "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e06522490155"
                           "5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b";

    uint8_t seed[32], pk[32], sig[64];
    char pk_hex[65], sig_hex[129];

    assert(tarski_hex_decode(seed_hex, seed, 32));
    tarski_ed25519_public_key(pk, seed);
    tarski_hex_encode(pk, 32, pk_hex);
    assert(strcmp(pk_hex, pk_exp) == 0);

    tarski_ed25519_sign(sig, (const uint8_t *)"", 0, seed, pk);
    tarski_hex_encode(sig, 64, sig_hex);
    assert(strcmp(sig_hex, sig_exp) == 0);

    assert(tarski_ed25519_verify(sig, (const uint8_t *)"", 0, pk));
    sig[0] ^= 1u;
    assert(!tarski_ed25519_verify(sig, (const uint8_t *)"", 0, pk));
}

int main(void) {
    test_arena_basic_and_alignment();
    test_arena_calloc_and_strndup();
    test_arena_growth_and_reset();
    test_intern_basic_and_dedup();
    test_intern_stress_rehash();
    test_sha256_nist_vectors();
    test_ed25519_rfc8032();
    printf("[PASS] all core tests (arena + intern + sha256 + ed25519) passed under sanitizers.\n");
    return 0;
}