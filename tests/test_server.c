#include "decompiler/dag.h"
#include "ledger/badge.h"
#include "ledger/receipt.h"
#include "server/http_server.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void test_badge_and_ci(void) {
    TarskiGauntletReport g;
    memset(&g, 0, sizeof(g));
    g.kernels_passed = 4u;
    g.kernels_failed = 0u;
    g.consensus_passed = true;

    TarskiAuditResult a;
    memset(&a, 0, sizeof(a));
    a.target_found = true;
    a.axiom_audit_passed = true;

    TarskiReceiptInput rin;
    memset(&rin, 0, sizeof(rin));
    rin.gauntlet = &g;
    rin.audit = &a;

    const char *bp = "/tmp/tarski_test_badge.svg";
    assert(tarski_badge_write_svg(&rin, bp));

    FILE *fp = fopen(bp, "rb");
    assert(fp != NULL);
    char buf[4096] = {0};
    size_t n = fread(buf, 1u, sizeof(buf) - 1u, fp);
    fclose(fp);
    remove(bp);
    assert(n > 0u);
    assert(strstr(buf, "<svg") != NULL);
    assert(strstr(buf, "TARSKI") != NULL);
    assert(strstr(buf, "VERIFIED") != NULL);
    assert(strstr(buf, "4/4 KERNELS") != NULL);
    assert(strstr(buf, "#15803D") != NULL);

    const char *ci_path = "/tmp/tarski_test_ci/workflows/tarski.yml";
    assert(tarski_ci_write_workflow("Demo.MainThm", ci_path));
    fp = fopen(ci_path, "rb");
    assert(fp != NULL);
    memset(buf, 0, sizeof(buf));
    n = fread(buf, 1u, sizeof(buf) - 1u, fp);
    fclose(fp);
    remove(ci_path);
    rmdir("/tmp/tarski_test_ci/workflows");
    rmdir("/tmp/tarski_test_ci");
    assert(n > 0u);
    assert(strstr(buf, "Demo.MainThm") != NULL);
    assert(strstr(buf, "tarski audit") != NULL);
}

static void test_http_cache_status_and_mathlib(void) {
    TarskiHttpRequest req;
    TarskiHttpResponse res;
    char hdr[1024];

    const char *raw_health = "GET /api/health HTTP/1.1\r\nHost: localhost:8080\r\n\r\n";
    assert(tarski_http_parse_request(raw_health, strlen(raw_health), &req));
    tarski_http_dispatch(&req, &res);
    assert(res.status_code == 200);
    assert(res.no_cache);
    assert(strstr(res.body, "\"version\":\"1.3.0\"") != NULL);
    assert(tarski_http_format_headers(&res, hdr, sizeof(hdr)) > 0u);
    assert(strstr(hdr, "Cache-Control: no-store, no-cache, must-revalidate, max-age=0") != NULL);
    assert(strstr(hdr, "Pragma: no-cache") != NULL);
    assert(strstr(hdr, "Expires: 0") != NULL);
    free(res.body);

    const char *raw_status = "GET /api/status HTTP/1.1\r\nHost: localhost:8080\r\n\r\n";
    assert(tarski_http_parse_request(raw_status, strlen(raw_status), &req));
    tarski_http_dispatch(&req, &res);
    assert(res.status_code == 200);
    assert(res.no_cache);
    assert(strstr(res.body, "\"total_stages\":5") != NULL);
    free(res.body);

    const char *raw_root = "GET / HTTP/1.1\r\nHost: localhost:8080\r\n\r\n";
    assert(tarski_http_parse_request(raw_root, strlen(raw_root), &req));
    tarski_http_dispatch(&req, &res);
    assert(res.status_code == 200);
    assert(strstr(res.body, "Open Warm Editorial Certificate") != NULL);
    assert(strstr(res.body, "Download Receipt (.json)") != NULL);
    assert(strstr(res.body, "View Raw Audit JSON") != NULL);
    free(res.body);

    /* Verify /api/last-receipt sets Content-Disposition + no-cache when receipt exists */
    FILE *rfp = fopen("/tmp/tarski_studio_last.receipt.json", "wb");
    assert(rfp != NULL);
    fputs("{\"verdict\":\"VERIFIED\"}\n", rfp);
    fclose(rfp);

    const char *raw_rec = "GET /api/last-receipt HTTP/1.1\r\nHost: localhost:8080\r\n\r\n";
    assert(tarski_http_parse_request(raw_rec, strlen(raw_rec), &req));
    tarski_http_dispatch(&req, &res);
    assert(res.status_code == 200);
    assert(res.no_cache);
    assert(tarski_http_format_headers(&res, hdr, sizeof(hdr)) > 0u);
    assert(strstr(hdr, "Content-Disposition: attachment; filename=\"tarski.receipt.json\"") != NULL);
    assert(strstr(hdr, "Cache-Control: no-store") != NULL);
    free(res.body);
    remove("/tmp/tarski_studio_last.receipt.json");

    /* Verify Mathlib detector */
    const char *mdir = "/tmp/tarski_test_mathlib_repo";
    (void)mkdir(mdir, 0755);
    FILE *lf = fopen("/tmp/tarski_test_mathlib_repo/lakefile.toml", "wb");
    assert(lf != NULL);
    fputs("[[require]]\nname = \"mathlib\"\n", lf);
    fclose(lf);
    assert(tarski_repo_uses_mathlib(mdir));
    remove("/tmp/tarski_test_mathlib_repo/lakefile.toml");
    assert(!tarski_repo_uses_mathlib(mdir));
    rmdir(mdir);
}

int main(void) {
    test_badge_and_ci();
    test_http_cache_status_and_mathlib();
    printf("[PASS] v1.3 Phase 2 server/http_server (no-cache, /api/status, /api/last-receipt, mathlib-detect) passed under sanitizers.\n");
    return 0;
}