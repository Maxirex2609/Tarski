#include "core/sha256.h"
#include "decompiler/dag.h"
#include "gauntlet/runner.h"
#include "ledger/html_report.h"
#include "ledger/receipt.h"
#include "registry/spec_registry.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *LEDGER_FIXTURE =
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"propext\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":0,\"str\":\"Demo\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":2,\"str\":\"CustomMetric\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":2,\"str\":\"MainThm\"}}\n"
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":1,\"const\":{\"name\":1,\"us\":[]}}\n"
    "{\"ie\":2,\"const\":{\"name\":3,\"us\":[]}}\n"
    "{\"axiom\":{\"name\":1,\"type\":0}}\n"
    "{\"def\":{\"name\":3,\"type\":0,\"value\":1}}\n"
    "{\"theorem\":{\"name\":4,\"type\":0,\"value\":2}}\n";

static void test_deterministic_json_and_html_report(void) {
    TarskiDag dag;
    assert(tarski_dag_build_from_buffer(&dag, LEDGER_FIXTURE, strlen(LEDGER_FIXTURE)));

    TarskiAuditResult audit;
    assert(tarski_dag_audit_target(&dag, "Demo.MainThm", &audit));

    TarskiGauntletReport gauntlet;
    memset(&gauntlet, 0, sizeof(gauntlet));
    gauntlet.lake_build_ok = true;
    gauntlet.export_ok = true;
    gauntlet.export_hashed = true;
    snprintf(gauntlet.export_sha256, sizeof(gauntlet.export_sha256),
             "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    gauntlet.kernel_count = 2u;
    snprintf(gauntlet.kernels[0].name, sizeof(gauntlet.kernels[0].name), "leanchecker");
    gauntlet.kernels[0].status = TARSKI_KERNEL_PASS;
    gauntlet.kernels[0].exit_code = 0;
    gauntlet.kernels[0].duration_ms = 42u;
    gauntlet.kernels[0].peak_rss_kb = 12000u;
    snprintf(gauntlet.kernels[1].name, sizeof(gauntlet.kernels[1].name), "nanoda");
    gauntlet.kernels[1].status = TARSKI_KERNEL_PASS;
    gauntlet.kernels[1].exit_code = 0;
    gauntlet.kernels[1].duration_ms = 17u;
    gauntlet.kernels[1].peak_rss_kb = 8000u;
    gauntlet.kernels_passed = 2u;
    gauntlet.consensus_passed = true;

    TarskiSpecCheckResult spec;
    tarski_spec_verify(NULL, &dag, &audit, &spec);
    assert(spec.status == TARSKI_SPEC_NONE);

    assert(tarski_compute_verdict(&gauntlet, &audit, &spec) == TARSKI_VERDICT_VERIFIED);

    TarskiReceiptInput in = { "/tmp/demo_repo", "Demo.MainThm", &gauntlet, &dag, &audit, &spec };
    const char *p1 = "/tmp/tarski_test_receipt_1.json";
    const char *p2 = "/tmp/tarski_test_receipt_2.json";
    const char *html_path = "/tmp/tarski_test_report.html";

    assert(tarski_receipt_write_json(&in, p1));
    assert(tarski_receipt_write_json(&in, p2));
    assert(tarski_report_write_html(&in, html_path));

    uint8_t d1[TARSKI_SHA256_DIGEST_SIZE];
    uint8_t d2[TARSKI_SHA256_DIGEST_SIZE];
    assert(tarski_sha256_file(p1, d1));
    assert(tarski_sha256_file(p2, d2));
    assert(memcmp(d1, d2, TARSKI_SHA256_DIGEST_SIZE) == 0);

    FILE *fp = fopen(html_path, "rb");
    assert(fp != NULL);
    char buf[16384] = {0};
    size_t n = fread(buf, 1u, sizeof(buf) - 1u, fp);
    fclose(fp);
    assert(n > 0u);
    assert(strstr(buf, "<canvas id=\"dag-canvas\">") != NULL);
    assert(strstr(buf, "TARSKI_GRAPH") != NULL);
    assert(strstr(buf, "VERIFIED") != NULL);
    assert(strstr(buf, "Demo.CustomMetric") != NULL);
    assert(strstr(buf, "SPEC_NONE") != NULL);

    remove(p1);
    remove(p2);
    remove(html_path);
    tarski_audit_result_destroy(&audit);
    tarski_dag_destroy(&dag);
}

int main(void) {
    test_deterministic_json_and_html_report();
    printf("[PASS] Step 5 ledger/receipt + ledger/html_report tests passed under sanitizers.\n");
    return 0;
}