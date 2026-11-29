#ifndef TARSKI_DECOMPILER_NDJSON_STREAM_H
#define TARSKI_DECOMPILER_NDJSON_STREAM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TARSKI_ID_NONE UINT32_MAX

typedef enum TarskiEventKind {
    TARSKI_EV_NONE = 0,
    TARSKI_EV_META,
    TARSKI_EV_NAME_STR,
    TARSKI_EV_NAME_NUM,
    TARSKI_EV_EXPR,
    TARSKI_EV_DECL
} TarskiEventKind;

typedef enum TarskiExprKind {
    TARSKI_EXPR_LEAF = 0,
    TARSKI_EXPR_CONST,
    TARSKI_EXPR_APP,
    TARSKI_EXPR_LAM,
    TARSKI_EXPR_FORALL,
    TARSKI_EXPR_LET,
    TARSKI_EXPR_PROJ,
    TARSKI_EXPR_MDATA,
    TARSKI_EXPR_BVAR,
    TARSKI_EXPR_SORT,
    TARSKI_EXPR_NATVAL,
    TARSKI_EXPR_STRVAL
} TarskiExprKind;

typedef enum TarskiBinderInfo {
    TARSKI_BI_DEFAULT = 0,
    TARSKI_BI_IMPLICIT,
    TARSKI_BI_STRICT_IMPLICIT,
    TARSKI_BI_INST_IMPLICIT
} TarskiBinderInfo;

typedef enum TarskiDeclKind {
    TARSKI_DECL_AXIOM = 0,
    TARSKI_DECL_THEOREM,
    TARSKI_DECL_DEF,
    TARSKI_DECL_OPAQUE,
    TARSKI_DECL_QUOT,
    TARSKI_DECL_INDUCTIVE,
    TARSKI_DECL_CTOR,
    TARSKI_DECL_REC
} TarskiDeclKind;

typedef struct TarskiExportEvent {
    TarskiEventKind kind;
    uint64_t line_no;

    union {
        struct {
            uint32_t id;
            uint32_t pre_id;
            const char *str; /* Zero-copy slice into mmap/buffer (NOT NUL-terminated) */
            size_t str_len;
        } name_str;

        struct {
            uint32_t id;
            uint32_t pre_id;
            uint64_t num;
        } name_num;

        struct {
            uint32_t id;
            TarskiExprKind expr_kind;
            uint32_t const_name_id;   /* CONST (name), PROJ (typeName), or binder name (LAM/FORALL/LET) */
            uint32_t children[3];     /* Up to 3 child expr IDs, unused slots = TARSKI_ID_NONE */
            uint8_t child_count;
            uint8_t binder_info;      /* TarskiBinderInfo for LAM/FORALL */
            uint32_t aux_idx;         /* bvar index, sort level id, or proj idx */
            const char *lit_str;      /* Zero-copy slice for natVal/strVal (not NUL-terminated) */
            size_t lit_len;
        } expr;

        struct {
            TarskiDeclKind decl_kind;
            uint32_t name_id;
            uint32_t type_expr_id;
            uint32_t value_expr_id; /* TARSKI_ID_NONE for axioms/inductives/ctors/quot/recs */
        } decl;
    } data;
} TarskiExportEvent;

typedef struct TarskiStreamStats {
    uint64_t lines_read;
    uint64_t names_parsed;
    uint64_t exprs_parsed;
    uint64_t decls_parsed;
    uint64_t bytes_processed;
    uint64_t error_line; /* 0 on success, 1-based line number on parse failure */
} TarskiStreamStats;

typedef bool (*TarskiEventCallback)(const TarskiExportEvent *ev, void *user_ctx);

bool tarski_ndjson_parse_buffer(
    const char *buf,
    size_t len,
    TarskiEventCallback cb,
    void *user_ctx,
    TarskiStreamStats *out_stats
);

bool tarski_ndjson_parse_file(
    const char *path,
    TarskiEventCallback cb,
    void *user_ctx,
    TarskiStreamStats *out_stats
);

#endif /* TARSKI_DECOMPILER_NDJSON_STREAM_H */