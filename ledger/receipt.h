#ifndef TARSKI_LEDGER_RECEIPT_H
#define TARSKI_LEDGER_RECEIPT_H

#include "core/ed25519.h"
#include "decompiler/attribution.h"
#include "decompiler/dag.h"
#include "decompiler/explain.h"
#include "decompiler/ladder.h"
#include "decompiler/sig_extract.h"
#include "gauntlet/runner.h"
#include "registry/spec_registry.h"

#include <stdbool.h>

typedef enum TarskiVerdict {
    TARSKI_VERDICT_VERIFIED = 0,
    TARSKI_VERDICT_AUDIT_ONLY,
    TARSKI_VERDICT_REJECTED_AXIOM,
    TARSKI_VERDICT_REJECTED_KERNEL,
    TARSKI_VERDICT_REJECTED_TARGET,
    TARSKI_VERDICT_REJECTED_SPEC,
    TARSKI_VERDICT_TIMEOUT
} TarskiVerdict;

typedef struct TarskiReceiptInput {
    const char *repo_path;
    const char *target_theorem;
    const TarskiGauntletReport *gauntlet;
    const TarskiDag *dag;
    const TarskiAuditResult *audit;
    const TarskiSpecCheckResult *spec;   /* Optional Layer 4 spec check result */
    const uint8_t *signing_seed;         /* Optional 32-byte Ed25519 seed (NULL = unsigned) */
    const TarskiSigTable *sigs;          /* Optional extracted human-readable signatures */
    const TarskiLadder *ladder;          /* Optional deterministic first-principles ladder */
    const TarskiExplainSet *explain;     /* Optional UNVERIFIED_AI_EXPLANATION (UI ONLY; NEVER signed) */
    const TarskiAttribution *attribution; /* Optional human attribution lineage ledger (signed) */
} TarskiReceiptInput;

TarskiVerdict tarski_compute_verdict(
    const TarskiGauntletReport *gauntlet,
    const TarskiAuditResult *audit,
    const TarskiSpecCheckResult *spec
);

const char *tarski_verdict_str(TarskiVerdict verdict);

bool tarski_receipt_write_json(const TarskiReceiptInput *in, const char *out_path);

/* Generates a new Ed25519 keypair from /dev/urandom into `<dir>/tarski.key` (0600) + `<dir>/tarski.pub`. */
bool tarski_keygen_dir(
    const char *dir_path,
    char out_pk_hex[TARSKI_ED25519_PK_SIZE * 2u + 1u]
);

/* Loads a 32-byte Ed25519 seed from `<dir>/tarski.key`. Returns false if absent or invalid. */
bool tarski_load_signing_seed(
    const char *dir_path,
    uint8_t out_seed[TARSKI_ED25519_SEED_SIZE]
);

/* Offline verification of `tarski.receipt.json`: checks receipt SHA-256 + Ed25519 signature. */
bool tarski_receipt_verify_file(
    const char *receipt_path,
    char out_pk_hex[TARSKI_ED25519_PK_SIZE * 2u + 1u],
    char out_verdict[64],
    char out_reason[256]
);

#endif /* TARSKI_LEDGER_RECEIPT_H */