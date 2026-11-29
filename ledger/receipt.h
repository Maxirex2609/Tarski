#ifndef TARSKI_LEDGER_RECEIPT_H
#define TARSKI_LEDGER_RECEIPT_H

#include "decompiler/dag.h"
#include "gauntlet/runner.h"

#include <stdbool.h>

typedef enum TarskiVerdict {
    TARSKI_VERDICT_VERIFIED = 0,
    TARSKI_VERDICT_AUDIT_ONLY,
    TARSKI_VERDICT_REJECTED_AXIOM,
    TARSKI_VERDICT_REJECTED_KERNEL,
    TARSKI_VERDICT_REJECTED_TARGET
} TarskiVerdict;

typedef struct TarskiReceiptInput {
    const char *repo_path;
    const char *target_theorem;
    const TarskiGauntletReport *gauntlet;
    const TarskiDag *dag;
    const TarskiAuditResult *audit;
} TarskiReceiptInput;

/* Computes the canonical TARSKI verdict from gauntlet + DAG audit results. */
TarskiVerdict tarski_compute_verdict(
    const TarskiGauntletReport *gauntlet,
    const TarskiAuditResult *audit
);

/* Human-readable string for TarskiVerdict. */
const char *tarski_verdict_str(TarskiVerdict verdict);

/* Writes a deterministic JSON receipt (`tarski.receipt.json`) to `out_path`. */
bool tarski_receipt_write_json(const TarskiReceiptInput *in, const char *out_path);

#endif /* TARSKI_LEDGER_RECEIPT_H */