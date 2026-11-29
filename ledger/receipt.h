#ifndef TARSKI_LEDGER_RECEIPT_H
#define TARSKI_LEDGER_RECEIPT_H

#include "decompiler/dag.h"
#include "gauntlet/runner.h"
#include "registry/spec_registry.h"

#include <stdbool.h>

typedef enum TarskiVerdict {
    TARSKI_VERDICT_VERIFIED = 0,
    TARSKI_VERDICT_AUDIT_ONLY,
    TARSKI_VERDICT_REJECTED_AXIOM,
    TARSKI_VERDICT_REJECTED_KERNEL,
    TARSKI_VERDICT_REJECTED_TARGET,
    TARSKI_VERDICT_REJECTED_SPEC
} TarskiVerdict;

typedef struct TarskiReceiptInput {
    const char *repo_path;
    const char *target_theorem;
    const TarskiGauntletReport *gauntlet;
    const TarskiDag *dag;
    const TarskiAuditResult *audit;
    const TarskiSpecCheckResult *spec; /* Optional Layer 4 spec check result */
} TarskiReceiptInput;

/* Computes the canonical TARSKI verdict from gauntlet + DAG audit + spec registry. */
TarskiVerdict tarski_compute_verdict(
    const TarskiGauntletReport *gauntlet,
    const TarskiAuditResult *audit,
    const TarskiSpecCheckResult *spec
);

/* Human-readable string for TarskiVerdict. */
const char *tarski_verdict_str(TarskiVerdict verdict);

/* Writes a deterministic JSON receipt (`tarski.receipt.json`) to `out_path`. */
bool tarski_receipt_write_json(const TarskiReceiptInput *in, const char *out_path);

#endif /* TARSKI_LEDGER_RECEIPT_H */