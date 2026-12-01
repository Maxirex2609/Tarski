#ifndef TARSKI_LEDGER_BATCH_H
#define TARSKI_LEDGER_BATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char module_name[256];
    char target_name[256];
} TarskiBatchTarget;

typedef struct {
    TarskiBatchTarget *items;
    uint32_t count;
    uint32_t cap;
} TarskiBatchTargetList;

typedef struct {
    const char *repo_path;
    const char *targets_file;
    const char *out_dir;
    const char *spec_path;
    const char *key_dir;
    const char *kernels_csv;
    uint32_t max_jobs;
    uint32_t timeout_ms;
    bool fast_mode;
    bool skip_build;
    bool show_internals;
} TarskiBatchConfig;

typedef struct {
    char target[256];
    char module_name[256];
    char verdict[32];
    bool axiom_clean;
    uint32_t kernels_passed;
    uint32_t kernels_total;
    double cone_reduction_pct;
    uint64_t peak_rss_kb;
    uint64_t wall_ms;
    char receipt_path[512];
} TarskiBatchEntryResult;

typedef struct {
    TarskiBatchEntryResult *entries;
    uint32_t count;
    uint32_t cap;
    uint32_t verified_count;
    uint32_t rejected_count;
    uint32_t error_count;
    uint64_t total_wall_ms;
} TarskiBatchSummary;

void tarski_batch_targets_init(TarskiBatchTargetList *list);
void tarski_batch_targets_destroy(TarskiBatchTargetList *list);
bool tarski_batch_parse_targets_str(const char *text, TarskiBatchTargetList *out);
bool tarski_batch_parse_targets_file(const char *path, TarskiBatchTargetList *out);

void tarski_batch_summary_init(TarskiBatchSummary *sum);
void tarski_batch_summary_destroy(TarskiBatchSummary *sum);
bool tarski_batch_summary_add(TarskiBatchSummary *sum, const TarskiBatchEntryResult *entry);

bool tarski_batch_write_summary_json(const TarskiBatchSummary *sum, const char *path);
bool tarski_batch_write_summary_md(const TarskiBatchSummary *sum, const char *path);

int tarski_batch_run(const TarskiBatchConfig *cfg, TarskiBatchSummary *out_sum);

#ifdef __cplusplus
}
#endif

#endif /* TARSKI_LEDGER_BATCH_H */