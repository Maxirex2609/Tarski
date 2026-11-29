#include "core/intern.h"

#include <stdlib.h>
#include <string.h>

static uint64_t fnv1a_64(const char *s, size_t len) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint64_t)(uint8_t)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static uint32_t next_pow2_u32(uint32_t v) {
    if (v <= 64u) {
        return 64u;
    }
    if (v > (1u << 30)) {
        return (1u << 30);
    }
    v--;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    return v + 1u;
}

static bool intern_rehash(TarskiIntern *tbl, uint32_t new_bucket_cap) {
    uint32_t *new_buckets = (uint32_t *)malloc((size_t)new_bucket_cap * sizeof(uint32_t));
    if (!new_buckets) {
        return false;
    }
    memset(new_buckets, 0xFF, (size_t)new_bucket_cap * sizeof(uint32_t));

    uint32_t mask = new_bucket_cap - 1u;
    for (uint32_t id = 0; id < tbl->count; ++id) {
        uint32_t slot = (uint32_t)(tbl->hashes[id] & (uint64_t)mask);
        while (new_buckets[slot] != TARSKI_SYM_INVALID) {
            slot = (slot + 1u) & mask;
        }
        new_buckets[slot] = id;
    }

    free(tbl->buckets);
    tbl->buckets = new_buckets;
    tbl->bucket_cap = new_bucket_cap;
    return true;
}

static bool intern_grow_dense(TarskiIntern *tbl) {
    if (tbl->cap > (UINT32_MAX / 2u)) {
        return false;
    }
    uint32_t new_cap = (tbl->cap == 0u) ? 64u : (tbl->cap * 2u);

    const char **new_strings = (const char **)realloc(
        (void *)tbl->strings, (size_t)new_cap * sizeof(const char *));
    if (!new_strings) {
        return false;
    }
    tbl->strings = new_strings;

    uint32_t *new_lengths = (uint32_t *)realloc(
        tbl->lengths, (size_t)new_cap * sizeof(uint32_t));
    if (!new_lengths) {
        return false;
    }
    tbl->lengths = new_lengths;

    uint64_t *new_hashes = (uint64_t *)realloc(
        tbl->hashes, (size_t)new_cap * sizeof(uint64_t));
    if (!new_hashes) {
        return false;
    }
    tbl->hashes = new_hashes;

    tbl->cap = new_cap;
    return true;
}

bool tarski_intern_init(TarskiIntern *tbl, uint32_t initial_cap) {
    if (!tbl) {
        return false;
    }
    memset(tbl, 0, sizeof(*tbl));

    if (!tarski_arena_init(&tbl->str_arena, 64u * 1024u)) {
        return false;
    }

    uint32_t bcap = next_pow2_u32(initial_cap == 0u ? 128u : initial_cap);
    uint32_t dcap = bcap / 2u;

    tbl->strings = (const char **)malloc((size_t)dcap * sizeof(const char *));
    tbl->lengths = (uint32_t *)malloc((size_t)dcap * sizeof(uint32_t));
    tbl->hashes = (uint64_t *)malloc((size_t)dcap * sizeof(uint64_t));
    tbl->buckets = (uint32_t *)malloc((size_t)bcap * sizeof(uint32_t));

    if (!tbl->strings || !tbl->lengths || !tbl->hashes || !tbl->buckets) {
        tarski_intern_destroy(tbl);
        return false;
    }

    memset(tbl->buckets, 0xFF, (size_t)bcap * sizeof(uint32_t));
    tbl->cap = dcap;
    tbl->bucket_cap = bcap;
    tbl->count = 0;
    return true;
}

void tarski_intern_destroy(TarskiIntern *tbl) {
    if (!tbl) {
        return;
    }
    free((void *)tbl->strings);
    free(tbl->lengths);
    free(tbl->hashes);
    free(tbl->buckets);
    tarski_arena_destroy(&tbl->str_arena);
    memset(tbl, 0, sizeof(*tbl));
}

TarskiSymId tarski_intern_find(const TarskiIntern *tbl, const char *s, size_t len) {
    if (!tbl || !tbl->buckets || (!s && len > 0) || len > UINT32_MAX) {
        return TARSKI_SYM_INVALID;
    }
    uint64_t h = fnv1a_64(s, len);
    uint32_t mask = tbl->bucket_cap - 1u;
    uint32_t slot = (uint32_t)(h & (uint64_t)mask);

    for (;;) {
        uint32_t id = tbl->buckets[slot];
        if (id == TARSKI_SYM_INVALID) {
            return TARSKI_SYM_INVALID;
        }
        if (tbl->hashes[id] == h && tbl->lengths[id] == (uint32_t)len &&
            (len == 0 || memcmp(tbl->strings[id], s, len) == 0)) {
            return id;
        }
        slot = (slot + 1u) & mask;
    }
}

TarskiSymId tarski_intern_put(TarskiIntern *tbl, const char *s, size_t len) {
    if (!tbl || !tbl->buckets || (!s && len > 0) || len > UINT32_MAX) {
        return TARSKI_SYM_INVALID;
    }

    /* Keep load factor <= 70% to guarantee short linear-probe chains. */
    if ((uint64_t)(tbl->count + 1u) * 10u >= (uint64_t)tbl->bucket_cap * 7u) {
        if (tbl->bucket_cap > (1u << 29)) {
            return TARSKI_SYM_INVALID;
        }
        if (!intern_rehash(tbl, tbl->bucket_cap * 2u)) {
            return TARSKI_SYM_INVALID;
        }
    }

    uint64_t h = fnv1a_64(s, len);
    uint32_t mask = tbl->bucket_cap - 1u;
    uint32_t slot = (uint32_t)(h & (uint64_t)mask);

    for (;;) {
        uint32_t id = tbl->buckets[slot];
        if (id == TARSKI_SYM_INVALID) {
            break;
        }
        if (tbl->hashes[id] == h && tbl->lengths[id] == (uint32_t)len &&
            (len == 0 || memcmp(tbl->strings[id], s, len) == 0)) {
            return id;
        }
        slot = (slot + 1u) & mask;
    }

    if (tbl->count == UINT32_MAX - 1u) {
        return TARSKI_SYM_INVALID;
    }
    if (tbl->count == tbl->cap) {
        if (!intern_grow_dense(tbl)) {
            return TARSKI_SYM_INVALID;
        }
    }

    char *copy = tarski_arena_strndup(&tbl->str_arena, s, len);
    if (!copy) {
        return TARSKI_SYM_INVALID;
    }

    uint32_t new_id = tbl->count++;
    tbl->strings[new_id] = copy;
    tbl->lengths[new_id] = (uint32_t)len;
    tbl->hashes[new_id] = h;
    tbl->buckets[slot] = new_id;
    return new_id;
}

TarskiSymId tarski_intern_put_cstr(TarskiIntern *tbl, const char *s) {
    if (!s) {
        return TARSKI_SYM_INVALID;
    }
    return tarski_intern_put(tbl, s, strlen(s));
}

const char *tarski_intern_str(const TarskiIntern *tbl, TarskiSymId id) {
    if (!tbl || id >= tbl->count) {
        return NULL;
    }
    return tbl->strings[id];
}

uint32_t tarski_intern_len(const TarskiIntern *tbl, TarskiSymId id) {
    if (!tbl || id >= tbl->count) {
        return 0;
    }
    return tbl->lengths[id];
}

uint32_t tarski_intern_count(const TarskiIntern *tbl) {
    return tbl ? tbl->count : 0;
}