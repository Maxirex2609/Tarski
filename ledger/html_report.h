#ifndef TARSKI_LEDGER_HTML_REPORT_H
#define TARSKI_LEDGER_HTML_REPORT_H

#include "ledger/receipt.h"

#include <stdbool.h>

/* Emits a single, zero-dependency, self-contained HTML/Canvas audit report. */
bool tarski_report_write_html(const TarskiReceiptInput *in, const char *out_path);

#endif /* TARSKI_LEDGER_HTML_REPORT_H */