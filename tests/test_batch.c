#define _POSIX_C_SOURCE 200809L

#include "ledger/batch.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_parse_targets_str(void) {
    const char *sample =
        "# Comment line should be ignored\n"
        "\n"
        "   # Indented comment\n"
        "TarskiDemo.total_energy_lower_bound\n"
        "  Erdos1139 | Erdos1139.erdos_1139  \n"
        "Mathlib.Algebra.Ring Mathlib.Algebra.Ring.add_comm\r\n"
        "\n";

    TarskiBatchTargetList list;
    assert(tarski_batch_parse_targets_str(sample, &list));
    assert(list.count == 3u);

    assert(strcmp(list.items[0].module_name, "TarskiDemo") == 0);
    assert(strcmp(list.items[0].target_name, "TarskiDemo.total_energy_lower_bound") == 0);

    assert(strcmp(list.items[1].module_name, "Erdos1139") == 0);
    assert(strcmp(list.items[1].target_name, "Erdos1139.erdos_1139") == 0);

    assert(strcmp(list.items[2].module_name, "Mathlib.Algebra.Ring") == 0);
    assert(strcmp(list.items[2].target_name, "Mathlib.Algebra.Ring.add_comm") == 0);

    tarski_batch_targets_destroy(&list);
}

static void test_parse_targets_file_and_summary(void) {
    const char *tgt_path = "/tmp/tarski_test_batch_targets.txt";
    FILE *f = fopen(tgt_path, "wb");
    assert(f != NULL);
    fputs("# Batch test\nFoo.bar\nBaz | Baz.qux\n", f);
    fclose(f);

    TarskiBatchTargetList list;
    assert(tarski_batch_parse_targets_file(tgt_path, &list));
    assert(list.count == 2u);
    assert(strcmp(list.items[0].module_name, "Foo") == 0);
    assert(strcmp(list.items[1].target_name, "Baz.qux") == 0);
    tarski_batch_targets_destroy(&list);

    TarskiBatchSummary sum;
    tarski_batch_summary_init(&sum);
    sum.total_wall_ms = 2150u;

    TarskiBatchEntryResult e1;
    memset(&e1, 0, sizeof(e1));
    snprintf(e1.target, sizeof(e1.target), "Foo.bar");
    snprintf(e1.module_name, sizeof(e1.module_name), "Foo");
    snprintf(e1.verdict, sizeof(e1.verdict), "VERIFIED");
    e1.axiom_clean = true;
    e1.kernels_passed = 4u;
    e1.kernels_total = 4u;
    e1.cone_reduction_pct = 98.75;
    e1.peak_rss_kb = 167104u;
    e1.wall_ms = 1800u;
    snprintf(e1.receipt_path, sizeof(e1.receipt_path), "/tmp/Foo_bar.receipt.json");

    TarskiBatchEntryResult e2;
    memset(&e2, 0, sizeof(e2));
    snprintf(e2.target, sizeof(e2.target), "Baz.qux");
    snprintf(e2.module_name, sizeof(e2.module_name), "Baz");
    snprintf(e2.verdict, sizeof(e2.verdict), "REJECTED");
    e2.axiom_clean = false;
    e2.kernels_passed = 0u;
    e2.kernels_total = 4u;
    e2.cone_reduction_pct = 45.00;
    e2.peak_rss_kb = 64000u;
    e2.wall_ms = 350u;
    snprintf(e2.receipt_path, sizeof(e2.receipt_path), "/tmp/Baz_qux.receipt.json");

    assert(tarski_batch_summary_add(&sum, &e1));
    assert(tarski_batch_summary_add(&sum, &e2));
    assert(sum.count == 2u);
    assert(sum.verified_count == 1u);
    assert(sum.rejected_count == 1u);
    assert(sum.error_count == 0u);

    const char *json_out = "/tmp/tarski_test_batch_summary.json";
    const char *md_out = "/tmp/tarski_test_batch_summary.md";
    assert(tarski_batch_write_summary_json(&sum, json_out));
    assert(tarski_batch_write_summary_md(&sum, md_out));

    FILE *jf = fopen(json_out, "rb");
    assert(jf != NULL);
    char buf[4096];
    size_t n = fread(buf, 1u, sizeof(buf) - 1u, jf);
    fclose(jf);
    buf[n] = '\0';
    assert(strstr(buf, "\"total_targets\": 2") != NULL);
    assert(strstr(buf, "\"verified\": 1") != NULL);
    assert(strstr(buf, "\"rejected\": 1") != NULL);
    assert(strstr(buf, "98.75") != NULL);

    tarski_batch_summary_destroy(&sum);
}

int main(void) {
    test_parse_targets_str();
    test_parse_targets_file_and_summary();
    printf("[PASS] v1.3 Phase 5 ledger/batch (target parsing + summary JSON/MD) passed under sanitizers.\n");
    return 0;
}