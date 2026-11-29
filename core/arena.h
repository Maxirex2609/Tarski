#ifndef TARSKI_CORE_ARENA_H
#define TARSKI_CORE_ARENA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct TarskiArenaChunk {
    struct TarskiArenaChunk *next;
    size_t capacity;
    size_t used;
    size_t _pad; /* Keeps data[] 16-byte aligned on 64-bit targets */
    uint8_t data[];
} TarskiArenaChunk;

typedef struct TarskiArena {
    TarskiArenaChunk *first;
    TarskiArenaChunk *current;
    size_t default_chunk_size;
} TarskiArena;

/* Initializes the arena. If default_chunk_size == 0, defaults to 64 KiB. */
bool tarski_arena_init(TarskiArena *arena, size_t default_chunk_size);

/* Allocates `size` bytes aligned to `align` (must be a power of two). */
void *tarski_arena_alloc_aligned(TarskiArena *arena, size_t size, size_t align);

/* Allocates `size` bytes with max_align_t alignment. */
void *tarski_arena_alloc(TarskiArena *arena, size_t size);

/* Zero-initialized allocation with multiplication overflow protection. */
void *tarski_arena_calloc(TarskiArena *arena, size_t count, size_t size);

/* Copies `len` bytes from `s` into the arena and appends a NUL terminator. */
char *tarski_arena_strndup(TarskiArena *arena, const char *s, size_t len);

/* Rewinds all chunks to used = 0 for zero-malloc reuse. */
void tarski_arena_reset(TarskiArena *arena);

/* Frees all underlying chunks and zeroes the arena struct. */
void tarski_arena_destroy(TarskiArena *arena);

/* Returns total bytes currently allocated across all chunks. */
size_t tarski_arena_bytes_used(const TarskiArena *arena);

#endif /* TARSKI_CORE_ARENA_H */