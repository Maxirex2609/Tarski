#ifndef TARSKI_REGISTRY_SPEC_REGISTRY_H
#define TARSKI_REGISTRY_SPEC_REGISTRY_H

#include "core/sha256.h"
#include "decompiler/dag.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TARSKI_MAX_SPECS 256u

typedef enum TarskiSpecStatus {
    TARSKI_SPEC_NONE = 0,     /* No registry provided or target not pinned in registry */
    TARSKI_SPEC_MATCH,        /* Target statement AND custom definitions match canonical spec */
    TARSKI_SPEC_MISMATCH      /* Statement or custom definition spoofed / diverged */
} TarskiSpecStatus;

typedef struct TarskiSpecEntry {
    char name[256];
    char type_sha256[TARSKI_SHA256_HEX_SIZE];
    char spec_sha256[TARSKI_SHA256_HEX_SIZE];
    char description[256];
} TarskiSpecEntry;

typedef struct TarskiSpecRegistry {
    TarskiSpecEntry *entries;
    uint32_t count;
    uint32_t cap;
} TarskiSpecRegistry;

typedef struct TarskiSpecCheckResult {
    TarskiSpecStatus status;
    bool in_registry;
    bool statement_match;
    bool defs_match;
    char actual_type_sha256[TARSKI_SHA256_HEX_SIZE];
    char actual_spec_sha256[TARSKI_SHA256_HEX_SIZE];
    char expected_type_sha256[TARSKI_SHA256_HEX_SIZE];
    char expected_spec_sha256[TARSKI_SHA256_HEX_SIZE];
    char reason[256];
} TarskiSpecCheckResult;

void tarski_spec_registry_init(TarskiSpecRegistry *reg);
void tarski_spec_registry_destroy(TarskiSpecRegistry *reg);

bool tarski_spec_registry_load_file(TarskiSpecRegistry *reg, const char *path);
bool tarski_spec_registry_load_buffer(TarskiSpecRegistry *reg, const char *buf, size_t len);

bool tarski_spec_compute_fingerprints(
    const TarskiDag *dag,
    const TarskiAuditResult *audit,
    char out_type_hex[TARSKI_SHA256_HEX_SIZE],
    char out_spec_hex[TARSKI_SHA256_HEX_SIZE]
);

void tarski_spec_verify(
    const TarskiSpecRegistry *reg,
    const TarskiDag *dag,
    const TarskiAuditResult *audit,
    TarskiSpecCheckResult *out
);

const char *tarski_spec_status_str(TarskiSpecStatus status);

#endif /* TARSKI_REGISTRY_SPEC_REGISTRY_H */