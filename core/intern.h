#ifndef TARSKI_CORE_INTERN_H
#define TARSKI_CORE_INTERN_H

#include "core/arena.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint32_t TarskiSymId;

#define TARSKI_SYM_INVALID UINT32_MAX

typedef struct TarskiIntern {
    TarskiArena str_arena;
    const char **strings;   /* Dense SoA: id -> NUL-terminated string in str_arena */
    uint32_t *lengths;      /* Dense SoA: id -> byte length (excluding NUL) */
    uint64_t *hashes;       /* Dense SoA: id -> cached FNV-1a 64-bit hash */
    uint32_t count;
    uint32_t cap;

    uint32_t *buckets;      /* Open-addressed table storing TarskiSymId or TARSKI_SYM_INVALID */
    uint32_t bucket_cap;    /* Always a power of two */
} TarskiIntern;

/* Initializes the intern table. initial_cap == 0 uses a sensible default. */
bool tarski_intern_init(TarskiIntern *tbl, uint32_t initial_cap);

/* Frees all internal buffers and string arena. */
void tarski_intern_destroy(TarskiIntern *tbl);

/* Interns `s[0..len)` and returns its dense ID (or TARSKI_SYM_INVALID on error). */
TarskiSymId tarski_intern_put(TarskiIntern *tbl, const char *s, size_t len);

/* Convenience wrapper for NUL-terminated C strings. */
TarskiSymId tarski_intern_put_cstr(TarskiIntern *tbl, const char *s);

/* Read-only lookup. Returns TARSKI_SYM_INVALID if not present. */
TarskiSymId tarski_intern_find(const TarskiIntern *tbl, const char *s, size_t len);

/* Reverse lookups by dense ID. */
const char *tarski_intern_str(const TarskiIntern *tbl, TarskiSymId id);
uint32_t tarski_intern_len(const TarskiIntern *tbl, TarskiSymId id);
uint32_t tarski_intern_count(const TarskiIntern *tbl);

#endif /* TARSKI_CORE_INTERN_H */