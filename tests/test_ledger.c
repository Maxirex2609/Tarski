#include "core/ed25519.h"
#include "core/sha256.h"
#include "decompiler/attribution.h"
#include "decompiler/dag.h"
#include "decompiler/explain.h"
#include "decompiler/ladder.h"
#include "decompiler/sig_extract.h"
#include "gauntlet/runner.h"
#include "ledger/html_report.h"
#include "ledger/receipt.h"
#include "registry/spec_registry.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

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

static void test_deterministic_signed_receipt_and_trust_boundary(void) {
    TarskiDag dag;
    assert(tarski_dag_build_from_buffer(&dag, LEDGER_FIXTURE, strlen(LEDGER_FIXTURE)));

    TarskiAuditResult audit;
    assert(tarski_dag_audit_target(&dag, "Demo.MainThm", &audit));

    TarskiAttribution attr;
    assert(tarski_attribution_build(&dag, &audit, &attr));
    assert(attr.computed);

    TarskiSigTable sigs;
    assert(tarski_sig_table_init(&sigs, dag.node_count));
    assert(tarski_sig_extract_buffer(&sigs, LEDGER_FIXTURE, strlen(LEDGER_FIXTURE),
                                     &dag, audit.pruned_nodes, audit.pruned_node_count));

    TarskiLadder ladder;
    assert(tarski_ladder_build(&dag, &audit, &ladder));
    const char *lp = "/tmp/tarski_test_ledger_ladder.json";
    const char *ep = "/tmp/tarski_test_ledger_explain.json";
    assert(tarski_ladder_write_json(&ladder, &dag, &sigs, "Demo.MainThm", lp));
    assert(tarski_explain_generate_file(lp, ep, NULL));

    TarskiExplainSet explain;
    assert(tarski_explain_load_file(&explain, ep));

    TarskiGauntletReport gauntlet;
    memset(&gauntlet, 0, sizeof(gauntlet));
    gauntlet.lake_build_ok = true;
    gauntlet.export_ok = true;
    gauntlet.export_hashed = true;
    snprintf(gauntlet.export_sha256, sizeof(gauntlet.export_sha256),
             "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    gauntlet.kernel_count = 1u;
    snprintf(gauntlet.kernels[0].name, sizeof(gauntlet.kernels[0].name), "leanchecker");
    gauntlet.kernels[0].status = TARSKI_KERNEL_PASS;
    gauntlet.kernels_passed = 1u;
    gauntlet.consensus_passed = true;

    TarskiSpecCheckResult spec;
    tarski_spec_verify(NULL, &dag, &audit, &spec);

    const char *keydir = "/tmp/tarski_test_keys";
    char pk_hex[65];
    assert(tarski_keygen_dir(keydir, pk_hex));

    uint8_t seed[TARSKI_ED25519_SEED_SIZE];
    assert(tarski_load_signing_seed(keydir, seed));

    /* Write receipt WITHOUT explain and WITH explain: must be byte-for-byte identical. */
    TarskiReceiptInput in_no_explain = {
        "/tmp/demo_repo", "Demo.MainThm", &gauntlet, &dag, &audit, &spec, seed, &sigs, &ladder, NULL, &attr
    };
    TarskiReceiptInput in_with_explain = {
        "/tmp/demo_repo", "Demo.MainThm", &gauntlet, &dag, &audit, &spec, seed, &sigs, &ladder, &explain, &attr
    };
    const char *p1 = "/tmp/tarski_test_signed_1.json";
    const char *p2 = "/tmp/tarski_test_signed_2.json";
    const char *html_path = "/tmp/tarski_test_report.html";

    assert(tarski_receipt_write_json(&in_no_explain, p1));
    assert(tarski_receipt_write_json(&in_with_explain, p2));
    assert(tarski_report_write_html(&in_with_explain, html_path));

    /* Strict Trust Boundary: Ed25519-signed receipt must NEVER depend on AI explanations. */
    uint8_t d1[TARSKI_SHA256_DIGEST_SIZE], d2[TARSKI_SHA256_DIGEST_SIZE];
    assert(tarski_sha256_file(p1, d1));
    assert(tarski_sha256_file(p2, d2));
    assert(memcmp(d1, d2, TARSKI_SHA256_DIGEST_SIZE) == 0);

    /* Confirm target signature + signed attribution are present, and UNVERIFIED_AI_EXPLANATION is absent */
    FILE *rfp = fopen(p1, "rb");
    assert(rfp != NULL);
    char rbuf[8192] = {0};
    size_t rn = fread(rbuf, 1u, sizeof(rbuf) - 1u, rfp);
    fclose(rfp);
    assert(rn > 0u);
    assert(strstr(rbuf, "\"target_signature\": \"Prop\"") != NULL);
    assert(strstr(rbuf, "\"attribution\":") != NULL);
    assert(strstr(rbuf, "\"namespace_groups\":") != NULL);
    assert(strstr(rbuf, "UNVERIFIED_AI_EXPLANATION") == NULL);

    /* Offline verify succeeds */
    char v_pk[65], v_verdict[64], v_reason[256];
    assert(tarski_receipt_verify_file(p1, v_pk, v_verdict, v_reason));
    assert(strcmp(v_pk, pk_hex) == 0);
    assert(strcmp(v_verdict, "VERIFIED") == 0);

    /* Tamper 1 byte in p1 -> verify must fail */
    FILE *fp = fopen(p1, "r+b");
    assert(fp != NULL);
    fseek(fp, 20, SEEK_SET);
    fputc('X', fp);
    fclose(fp);
    assert(!tarski_receipt_verify_file(p1, v_pk, v_verdict, v_reason));

    remove(p1);
    remove(p2);
    remove(lp);
    remove(ep);
    remove(html_path);
    remove("/tmp/tarski_test_keys/tarski.key");
    remove("/tmp/tarski_test_keys/tarski.pub");
    rmdir(keydir);
    tarski_explain_destroy(&explain);
    tarski_ladder_destroy(&ladder);
    tarski_sig_table_destroy(&sigs);
    tarski_attribution_destroy(&attr);
    tarski_audit_result_destroy(&audit);
    tarski_dag_destroy(&dag);
}

int main(void) {
    test_deterministic_signed_receipt_and_trust_boundary();
    printf("[PASS] Step 5 ledger/receipt + ed25519 + attribution + trust-boundary + html_report tests passed under sanitizers.\n");
    return 0;
}