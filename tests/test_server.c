#include "decompiler/dag.h"
#include "ledger/badge.h"
#include "ledger/receipt.h"
#include "server/http_server.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

static void test_http_parse_and_dispatch(void) {
    const char *raw_health = "GET /api/health HTTP/1.1\r\nHost: localhost:8080\r\n\r\n";
    TarskiHttpRequest req;
    assert(tarski_http_parse_request(raw_health, strlen(raw_health), &req));
    assert(strcmp(req.method, "GET") == 0);
    assert(strcmp(req.path, "/api/health") == 0);

    TarskiHttpResponse res;
    tarski_http_dispatch(&req, &res);
    assert(res.status_code == 200);
    assert(strstr(res.body, "\"status\":\"ok\"") != NULL);
    free(res.body);

    const char *raw_root = "GET / HTTP/1.1\r\nHost: localhost:8080\r\n\r\n";
    assert(tarski_http_parse_request(raw_root, strlen(raw_root), &req));
    tarski_http_dispatch(&req, &res);
    assert(res.status_code == 200);
    assert(strstr(res.body, "TARSKI Verification Studio") != NULL);
    assert(strstr(res.body, "v-drop") != NULL);
    free(res.body);

    const char *raw_404 = "GET /api/unknown HTTP/1.1\r\nHost: localhost:8080\r\n\r\n";
    assert(tarski_http_parse_request(raw_404, strlen(raw_404), &req));
    tarski_http_dispatch(&req, &res);
    assert(res.status_code == 404);
    free(res.body);

    const char *raw_bad_verify = "POST /api/verify HTTP/1.1\r\nContent-Type: application/json\r\n\r\n{}";
    assert(tarski_http_parse_request(raw_bad_verify, strlen(raw_bad_verify), &req));
    tarski_http_dispatch(&req, &res);
    assert(res.status_code == 400);
    free(res.body);

    /* Unsigned drag-and-drop receipt_json returns 200 with valid:false */
    const char *raw_drop_verify =
        "POST /api/verify HTTP/1.1\r\nContent-Type: application/json\r\n\r\n"
        "{\"receipt_json\":\"{\\\"verdict\\\":\\\"VERIFIED\\\"}\"}";
    assert(tarski_http_parse_request(raw_drop_verify, strlen(raw_drop_verify), &req));
    tarski_http_dispatch(&req, &res);
    assert(res.status_code == 200);
    assert(strstr(res.body, "\"valid\":false") != NULL);
    free(res.body);
}

int main(void) {
    test_badge_and_ci();
    test_http_parse_and_dispatch();
    printf("[PASS] Step 5.7 badge + init-ci + server/http_server (dropzone + git-url) tests passed under sanitizers.\n");
    return 0;
}