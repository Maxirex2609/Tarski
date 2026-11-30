#ifndef TARSKI_DECOMPILER_ENV_LOADER_H
#define TARSKI_DECOMPILER_ENV_LOADER_H

#include "core/arena.h"
#include "decompiler/ndjson_stream.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum TarskiLevelKind {
    TARSKI_LVL_NONE = 0,
    TARSKI_LVL_ZERO,
    TARSKI_LVL_SUCC,
    TARSKI_LVL_MAX,
    TARSKI_LVL_IMAX,
    TARSKI_LVL_PARAM
} TarskiLevelKind;

typedef struct TarskiLineSpan {
    uint64_t offset; /* Byte offset from start of NDJSON file/buffer */
    uint32_t length; /* Line length in bytes (excluding '\n') */
} TarskiLineSpan;

typedef struct TarskiEnv {
    /* Backing buffer (mmap'd file or non-owning caller buffer) */
    const char *buf;
    size_t buf_len;
    bool owns_mmap;

    /* Bump arena for formatted numeric name components */
    TarskiArena str_arena;

    TarskiLineSpan meta_span;
    bool has_meta;

    /* Flat direct-indexed `in` (Name) tables, indexed by name_id */
    uint32_t *name_pre;
    const char **name_part;
    uint32_t *name_part_len;
    uint8_t *name_present;
    TarskiLineSpan *name_span;
    uint32_t name_cap;
    uint32_t max_name_id;

    /* Flat direct-indexed `il` (Level) tables, indexed by level_id */
    uint8_t *level_kind;
    uint32_t *level_c0;
    uint32_t *level_c1;
    TarskiLineSpan *level_span;
    uint32_t level_cap;
    uint32_t max_level_id;

    /* Flat direct-indexed `ie` (Expr) tables, indexed by expr_id */
    uint8_t *expr_kind;
    uint32_t *expr_name_id;
    uint32_t *expr_c0;
    uint32_t *expr_c1;
    uint32_t *expr_c2;
    uint8_t *expr_child_count;
    uint8_t *expr_bi;
    uint32_t *expr_aux;
    const char **expr_lit;
    uint32_t *expr_lit_len;
    TarskiLineSpan *expr_span;
    uint32_t expr_cap;
    uint32_t max_expr_id;

    /* Flat declaration tables (0..decl_count-1; 1-to-1 with TarskiDag node IDs) */
    uint32_t *decl_name_id;
    TarskiDeclKind *decl_kind;
    uint32_t *decl_type_expr;
    uint32_t *decl_val_expr;
    TarskiLineSpan *decl_span;
    uint32_t decl_count;
    uint32_t decl_cap;

    /* Direct O(1) map: lean4export name_id -> decl index (TARSKI_ID_NONE if not a declaration) */
    uint32_t *name_to_decl;

    TarskiStreamStats stats;
} TarskiEnv;

bool tarski_env_load_file(TarskiEnv *env, const char *path);
bool tarski_env_load_buffer(TarskiEnv *env, const char *buf, size_t len);
void tarski_env_destroy(TarskiEnv *env);

/* Formats a hierarchical Lean name `in` ID into `out` (returns length written, excluding NUL). */
size_t tarski_env_format_name(const TarskiEnv *env, uint32_t name_id, char *out, size_t cap);

#endif /* TARSKI_DECOMPILER_ENV_LOADER_H */