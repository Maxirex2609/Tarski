#ifndef TARSKI_LEDGER_BADGE_H
#define TARSKI_LEDGER_BADGE_H

#include "ledger/receipt.h"

#include <stdbool.h>

/* Emits a flat vector SVG verification badge (`tarski_badge.svg`). */
bool tarski_badge_write_svg(const TarskiReceiptInput *in, const char *out_path);

/* Generates a GitHub Actions CI workflow (`.github/workflows/tarski.yml`). */
bool tarski_ci_write_workflow(const char *target_theorem, const char *out_path);

#endif /* TARSKI_LEDGER_BADGE_H */