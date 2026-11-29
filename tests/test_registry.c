#include "decompiler/dag.h"
#include "registry/spec_registry.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Canonical proof: CustomDef uses Nat.add; MainThm has type app(CustomDef, Nat). */
static const char *CANONICAL_NDJSON =
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"Nat\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":1,\"str\":\"add\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":0,\"str\":\"Prob\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":3,\"str\":\"CustomDef\"}}\n"
    "{\"in\":5,\"str\":{\"pre\":3,\"str\":\"MainThm\"}}\n"
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":1,\"const\":{\"name\":1,\"us\":[]}}\n"
    "{\"ie\":2,\"const\":{\"name\":2,\"us\":[]}}\n"
    "{\"ie\":3,\"const\":{\"name\":4,\"us\":[]}}\n"
    "{\"ie\":4,\"app\":{\"fn\":3,\"arg\":1}}\n"
    "{\"def\":{\"name\":4,\"type\":0,\"value\":2}}\n"
    "{\"thm\":{\"name\":5,\"type\":4,\"value\":0}}\n";

/* Spoofed definition: same theorem type, but CustomDef body changed from Nat.add -> Nat! */
static const char *SPOOFED_DEF_NDJSON =
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"Nat\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":1,\"str\":\"add\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":0,\"str\":\"Prob\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":3,\"str\":\"CustomDef\"}}\n"
    "{\"in\":5,\"str\":{\"pre\":3,\"str\":\"MainThm\"}}\n"
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":1,\"const\":{\"name\":1,\"us\":[]}}\n"
    "{\"ie\":3,\"const\":{\"name\":4,\"us\":[]}}\n"
    "{\"ie\":4,\"app\":{\"fn\":3,\"arg\":1}}\n"
    "{\"def\":{\"name\":4,\"type\":0,\"value\":1}}\n"
    "{\"thm\":{\"name\":5,\"type\":4,\"value\":0}}\n";

/* Spoofed statement: theorem type weakened to sort(0) instead of app(CustomDef, Nat)! */
static const char *SPOOFED_STMT_NDJSON =
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"Nat\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":1,\"str\":\"add\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":0,\"str\":\"Prob\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":3,\"str\":\"CustomDef\"}}\n"
    "{\"in\":5,\"str\":{\"pre\":3,\"str\":\"MainThm\"}}\n"
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":2,\"const\":{\"name\":2,\"us\":[]}}\n"
    "{\"def\":{\"name\":4,\"type\":0,\"value\":2}}\n"
    "{\"thm\":{\"name\":5,\"type\":0,\"value\":0}}\n";

static void test_spec_match_and_spoofing_detection(void) {
    /* 1. Compute canonical fingerprints from reference proof */
    TarskiDag canon_dag;
    assert(tarski_dag_build_from_buffer(&canon_dag, CANONICAL_NDJSON, strlen(CANONICAL_NDJSON)));
    TarskiAuditResult canon_audit;
    assert(tarski_dag_audit_target(&canon_dag, "Prob.MainThm", &canon_audit));

    char type_hex[TARSKI_SHA256_HEX_SIZE];
    char spec_hex[TARSKI_SHA256_HEX_SIZE];
    assert(tarski_spec_compute_fingerprints(&canon_dag, &canon_audit, type_hex, spec_hex));

    /* Build a registry JSON pinning those exact hashes */
    char reg_json[512];
    int n = snprintf(reg_json, sizeof(reg_json),
        "{\"specs\":[{\"name\":\"Prob.MainThm\",\"type_sha256\":\"%s\",\"spec_sha256\":\"%s\",\"description\":\"Canonical test\"}]}",
        type_hex, spec_hex);
    assert(n > 0 && (size_t)n < sizeof(reg_json));

    TarskiSpecRegistry reg;
    tarski_spec_registry_init(&reg);
    assert(tarski_spec_registry_load_buffer(&reg, reg_json, (size_t)n));
    assert(reg.count == 1u);

    /* 2. Canonical proof must return SPEC_MATCH */
    TarskiSpecCheckResult chk;
    tarski_spec_verify(&reg, &canon_dag, &canon_audit, &chk);
    assert(chk.status == TARSKI_SPEC_MATCH);
    assert(chk.statement_match && chk.defs_match);

    /* 3. Spoofed custom definition must return SPEC_MISMATCH (statement_match=true, defs_match=false) */
    TarskiDag def_dag;
    assert(tarski_dag_build_from_buffer(&def_dag, SPOOFED_DEF_NDJSON, strlen(SPOOFED_DEF_NDJSON)));
    TarskiAuditResult def_audit;
    assert(tarski_dag_audit_target(&def_dag, "Prob.MainThm", &def_audit));
    tarski_spec_verify(&reg, &def_dag, &def_audit, &chk);
    assert(chk.status == TARSKI_SPEC_MISMATCH);
    assert(chk.statement_match);
    assert(!chk.defs_match);

    /* 4. Spoofed theorem statement must return SPEC_MISMATCH (statement_match=false) */
    TarskiDag stmt_dag;
    assert(tarski_dag_build_from_buffer(&stmt_dag, SPOOFED_STMT_NDJSON, strlen(SPOOFED_STMT_NDJSON)));
    TarskiAuditResult stmt_audit;
    assert(tarski_dag_audit_target(&stmt_dag, "Prob.MainThm", &stmt_audit));
    tarski_spec_verify(&reg, &stmt_dag, &stmt_audit, &chk);
    assert(chk.status == TARSKI_SPEC_MISMATCH);
    assert(!chk.statement_match);

    tarski_spec_registry_destroy(&reg);
    tarski_audit_result_destroy(&canon_audit);
    tarski_dag_destroy(&canon_dag);
    tarski_audit_result_destroy(&def_audit);
    tarski_dag_destroy(&def_dag);
    tarski_audit_result_destroy(&stmt_audit);
    tarski_dag_destroy(&stmt_dag);
}

int main(void) {
    test_spec_match_and_spoofing_detection();
    printf("[PASS] Phase 2.2 registry/spec_registry tests passed under sanitizers.\n");
    return 0;
}