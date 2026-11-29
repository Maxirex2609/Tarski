#ifndef TARSKI_PREFLIGHT_FUZZER_H
#define TARSKI_PREFLIGHT_FUZZER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TARSKI_PREFLIGHT_MAX_ARGS 8u

typedef enum TarskiPreflightStatus {
    TARSKI_PREFLIGHT_SURVIVED = 0, /* No counterexample found within budget */
    TARSKI_PREFLIGHT_KILLED,       /* Concrete counterexample discovered */
    TARSKI_PREFLIGHT_ERROR         /* Invalid config or backend failure */
} TarskiPreflightStatus;

/* Hot-loop predicate: returns true if the property holds for args[0..arity-1],
 * or false to kill the conjecture and record args[] as the counterexample. */
typedef bool (*TarskiPredicateFn)(const int64_t *args, uint32_t arity, void *ctx);

typedef struct TarskiPreflightConfig {
    uint64_t iterations;      /* Total evaluations to run (0 = default 1,000,000) */
    uint64_t seed;            /* Deterministic PRNG seed (0 = default 0x544152534B490001ULL) */
    uint32_t arity;           /* Number of int64_t arguments (1..TARSKI_PREFLIGHT_MAX_ARGS) */
    int64_t min_val;          /* Inclusive lower bound for randomized inputs */
    int64_t max_val;          /* Inclusive upper bound for randomized inputs */
} TarskiPreflightConfig;

typedef struct TarskiPreflightResult {
    TarskiPreflightStatus status;
    const char *backend_name;
    uint64_t iterations_run;
    uint64_t elapsed_ms;
    double evals_per_sec;
    uint32_t counterexample_arity;
    int64_t counterexample[TARSKI_PREFLIGHT_MAX_ARGS];
} TarskiPreflightResult;

/* Pluggable backend vtable (CPU xoshiro256** now; CUDA/GPU backend drops in without refactoring). */
typedef struct TarskiPreflightBackend {
    const char *name;
    bool (*run)(
        const TarskiPreflightConfig *cfg,
        TarskiPredicateFn predicate,
        void *predicate_ctx,
        TarskiPreflightResult *out
    );
} TarskiPreflightBackend;

const TarskiPreflightBackend *tarski_preflight_backend_cpu(void);

bool tarski_preflight_run(
    const TarskiPreflightBackend *backend,
    const TarskiPreflightConfig *cfg,
    TarskiPredicateFn predicate,
    void *predicate_ctx,
    TarskiPreflightResult *out
);

TarskiPredicateFn tarski_preflight_find_builtin(
    const char *name,
    uint32_t *out_arity,
    int64_t *out_min,
    int64_t *out_max
);

const char *tarski_preflight_status_str(TarskiPreflightStatus status);

#endif /* TARSKI_PREFLIGHT_FUZZER_H */