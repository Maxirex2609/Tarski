#include "decompiler/ndjson_stream.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct TestRecorder {
    uint32_t meta_count;
    uint32_t name_str_count;
    uint32_t name_num_count;
    uint32_t expr_const_count;
    uint32_t expr_app_count;
    uint32_t expr_leaf_count;
    uint32_t decl_axiom_count;
    uint32_t decl_theorem_count;
    uint32_t decl_def_count;
    uint32_t decl_inductive_count;
    uint32_t decl_ctor_count;
    uint32_t last_theorem_name_id;
    uint32_t last_theorem_value_id;
} TestRecorder;

static bool record_event(const TarskiExportEvent *ev, void *ctx) {
    TestRecorder *r = (TestRecorder *)ctx;
    switch (ev->kind) {
        case TARSKI_EV_META:
            r->meta_count++;
            break;
        case TARSKI_EV_NAME_STR:
            r->name_str_count++;
            break;
        case TARSKI_EV_NAME_NUM:
            r->name_num_count++;
            break;
        case TARSKI_EV_EXPR:
            if (ev->data.expr.expr_kind == TARSKI_EXPR_CONST) {
                r->expr_const_count++;
            } else if (ev->data.expr.expr_kind == TARSKI_EXPR_APP) {
                r->expr_app_count++;
            } else if (ev->data.expr.expr_kind == TARSKI_EXPR_LEAF ||
                       ev->data.expr.expr_kind == TARSKI_EXPR_SORT ||
                       ev->data.expr.expr_kind == TARSKI_EXPR_BVAR ||
                       ev->data.expr.expr_kind == TARSKI_EXPR_NATVAL ||
                       ev->data.expr.expr_kind == TARSKI_EXPR_STRVAL) {
                r->expr_leaf_count++;
            }
            break;
        case TARSKI_EV_DECL:
            switch (ev->data.decl.decl_kind) {
                case TARSKI_DECL_AXIOM:     r->decl_axiom_count++; break;
                case TARSKI_DECL_THEOREM:
                    r->decl_theorem_count++;
                    r->last_theorem_name_id = ev->data.decl.name_id;
                    r->last_theorem_value_id = ev->data.decl.value_expr_id;
                    break;
                case TARSKI_DECL_DEF:       r->decl_def_count++; break;
                case TARSKI_DECL_INDUCTIVE: r->decl_inductive_count++; break;
                case TARSKI_DECL_CTOR:      r->decl_ctor_count++; break;
                default: break;
            }
            break;
        default:
            break;
    }
    return true;
}

static const char *SAMPLE_NDJSON =
    "{\"meta\":{\"formatVersion\":\"3.1.0\"}}\n"
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"propext\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":0,\"str\":\"MyProof\"}}\n"
    "{\"in\":3,\"num\":{\"pre\":2,\"i\":1}}\n"
    "{\"il\":1,\"succ\":0}\n"
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":1,\"const\":{\"name\":1,\"us\":[]}}\n"
    "{\"ie\":2,\"app\":{\"fn\":1,\"arg\":0}}\n"
    "{\"axiom\":{\"name\":1,\"levelParams\":[],\"type\":0}}\n"
    "{\"def\":{\"name\":3,\"levelParams\":[],\"type\":0,\"value\":1}}\n"
    "{\"theorem\":{\"name\":2,\"levelParams\":[],\"type\":0,\"value\":2}}\n"
    "{\"inductive\":{\"types\":[{\"name\":4,\"type\":0,\"ctors\":[{\"name\":5,\"type\":0}]}]}}\n";

static void test_parse_buffer(void) {
    TestRecorder rec;
    memset(&rec, 0, sizeof(rec));
    TarskiStreamStats stats;

    assert(tarski_ndjson_parse_buffer(SAMPLE_NDJSON, strlen(SAMPLE_NDJSON), record_event, &rec, &stats));
    assert(stats.lines_read == 12u);
    assert(stats.names_parsed == 3u);
    assert(stats.exprs_parsed == 3u);
    assert(stats.decls_parsed == 5u);

    assert(rec.meta_count == 1u);
    assert(rec.name_str_count == 2u);
    assert(rec.name_num_count == 1u);
    assert(rec.expr_leaf_count == 1u);
    assert(rec.expr_const_count == 1u);
    assert(rec.expr_app_count == 1u);
    assert(rec.decl_axiom_count == 1u);
    assert(rec.decl_def_count == 1u);
    assert(rec.decl_theorem_count == 1u);
    assert(rec.decl_inductive_count == 1u);
    assert(rec.decl_ctor_count == 1u);
    assert(rec.last_theorem_name_id == 2u);
    assert(rec.last_theorem_value_id == 2u);
}

static void test_parse_mmap_file(void) {
    const char *tmp_path = "/tmp/tarski_test_export.ndjson";
    FILE *fp = fopen(tmp_path, "wb");
    assert(fp != NULL);
    assert(fwrite(SAMPLE_NDJSON, 1u, strlen(SAMPLE_NDJSON), fp) == strlen(SAMPLE_NDJSON));
    fclose(fp);

    TestRecorder rec;
    memset(&rec, 0, sizeof(rec));
    TarskiStreamStats stats;

    assert(tarski_ndjson_parse_file(tmp_path, record_event, &rec, &stats));
    assert(stats.decls_parsed == 5u);
    assert(rec.decl_theorem_count == 1u);

    remove(tmp_path);
}

static void test_malformed_json_rejected(void) {
    const char *bad = "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"unterminated}\n";
    TarskiStreamStats stats;
    assert(!tarski_ndjson_parse_buffer(bad, strlen(bad), NULL, NULL, &stats));
}

int main(void) {
    test_parse_buffer();
    test_parse_mmap_file();
    test_malformed_json_rejected();
    printf("[PASS] Step 2 decompiler/ndjson_stream tests passed under sanitizers.\n");
    return 0;
}