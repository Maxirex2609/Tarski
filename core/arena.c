#include "core/arena.h"

#include <stdlib.h>
#include <string.h>

#define TARSKI_ARENA_DEFAULT_CHUNK ((size_t)(64u * 1024u))

static TarskiArenaChunk *arena_chunk_create(size_t capacity) {
    if (capacity > SIZE_MAX - sizeof(TarskiArenaChunk)) {
        return NULL;
    }
    TarskiArenaChunk *chunk = (TarskiArenaChunk *)malloc(sizeof(TarskiArenaChunk) + capacity);
    if (!chunk) {
        return NULL;
    }
    chunk->next = NULL;
    chunk->capacity = capacity;
    chunk->used = 0;
    chunk->_pad = 0;
    return chunk;
}

static void *arena_chunk_try_alloc(TarskiArenaChunk *chunk, size_t size, size_t align) {
    uintptr_t base = (uintptr_t)(chunk->data + chunk->used);
    uintptr_t mask = (uintptr_t)(align - 1u);
    uintptr_t aligned = (base + mask) & ~mask;
    size_t padding = (size_t)(aligned - base);

    if (padding > chunk->capacity - chunk->used) {
        return NULL;
    }
    if (size > chunk->capacity - chunk->used - padding) {
        return NULL;
    }

    chunk->used += padding + size;
    return (void *)aligned;
}

bool tarski_arena_init(TarskiArena *arena, size_t default_chunk_size) {
    if (!arena) {
        return false;
    }
    size_t cap = (default_chunk_size == 0) ? TARSKI_ARENA_DEFAULT_CHUNK : default_chunk_size;
    TarskiArenaChunk *chunk = arena_chunk_create(cap);
    if (!chunk) {
        arena->first = NULL;
        arena->current = NULL;
        arena->default_chunk_size = 0;
        return false;
    }
    arena->first = chunk;
    arena->current = chunk;
    arena->default_chunk_size = cap;
    return true;
}

void *tarski_arena_alloc_aligned(TarskiArena *arena, size_t size, size_t align) {
    if (!arena || !arena->current || align == 0 || (align & (align - 1u)) != 0u) {
        return NULL;
    }
    if (size == 0) {
        size = 1u;
    }

    void *ptr = arena_chunk_try_alloc(arena->current, size, align);
    if (ptr) {
        return ptr;
    }

    /* Walk any already-allocated chunks (e.g., after tarski_arena_reset). */
    while (arena->current->next != NULL) {
        arena->current = arena->current->next;
        ptr = arena_chunk_try_alloc(arena->current, size, align);
        if (ptr) {
            return ptr;
        }
    }

    /* Need a new chunk big enough to guarantee alignment + size. */
    if (size > SIZE_MAX - align) {
        return NULL;
    }
    size_t min_needed = size + align;
    size_t new_cap = (min_needed > arena->default_chunk_size) ? min_needed : arena->default_chunk_size;

    TarskiArenaChunk *next = arena_chunk_create(new_cap);
    if (!next) {
        return NULL;
    }
    arena->current->next = next;
    arena->current = next;
    return arena_chunk_try_alloc(next, size, align);
}

void *tarski_arena_alloc(TarskiArena *arena, size_t size) {
    return tarski_arena_alloc_aligned(arena, size, _Alignof(max_align_t));
}

void *tarski_arena_calloc(TarskiArena *arena, size_t count, size_t size) {
    if (count != 0 && size > SIZE_MAX / count) {
        return NULL;
    }
    size_t total = count * size;
    void *ptr = tarski_arena_alloc(arena, total);
    if (ptr && total > 0) {
        memset(ptr, 0, total);
    }
    return ptr;
}

char *tarski_arena_strndup(TarskiArena *arena, const char *s, size_t len) {
    if (!arena || (!s && len > 0) || len == SIZE_MAX) {
        return NULL;
    }
    char *copy = (char *)tarski_arena_alloc_aligned(arena, len + 1u, 1u);
    if (!copy) {
        return NULL;
    }
    if (len > 0) {
        memcpy(copy, s, len);
    }
    copy[len] = '\0';
    return copy;
}

void tarski_arena_reset(TarskiArena *arena) {
    if (!arena) {
        return;
    }
    for (TarskiArenaChunk *c = arena->first; c != NULL; c = c->next) {
        c->used = 0;
    }
    arena->current = arena->first;
}

void tarski_arena_destroy(TarskiArena *arena) {
    if (!arena) {
        return;
    }
    TarskiArenaChunk *c = arena->first;
    while (c != NULL) {
        TarskiArenaChunk *next = c->next;
        free(c);
        c = next;
    }
    arena->first = NULL;
    arena->current = NULL;
    arena->default_chunk_size = 0;
}

size_t tarski_arena_bytes_used(const TarskiArena *arena) {
    if (!arena) {
        return 0;
    }
    size_t total = 0;
    for (const TarskiArenaChunk *c = arena->first; c != NULL; c = c->next) {
        total += c->used;
    }
    return total;
}