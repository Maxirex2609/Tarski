#define _POSIX_C_SOURCE 200809L

#include "preflight/fuzzer.h"

#include <string.h>
#include <time.h>

typedef struct Xoshiro256ss {
    uint64_t s[4];
} Xoshiro256ss;

static uint64_t splitmix64_next(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static void xoshiro_seed(Xoshiro256ss *rng, uint64_t seed) {
    uint64_t sm = (seed == 0u) ? 0x544152534B490001ULL : seed;
    rng->s[0] = splitmix64_next(&sm);
    rng->s[1] = splitmix64_next(&sm);
    rng->s[2] = splitmix64_next(&sm);
    rng->s[3] = splitmix64_next(&sm);
}

static uint64_t rotl64(uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

static uint64_t xoshiro_next(Xoshiro256ss *rng) {
    uint64_t result = rotl64(rng->s[1] * 5u, 7) * 9u;
    uint64_t t = rng->s[1] << 17;
    rng->s[2] ^= rng->s[0];
    rng->s[3] ^= rng->s[1];
    rng->s[1] ^= rng->s[2];
    rng->s[0] ^= rng->s[3];
    rng->s[2] ^= t;
    rng->s[3] = rotl64(rng->s[3], 45);
    return result;
}

static uint64_t monotonic_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static int64_t sample_range(Xoshiro256ss *rng, int64_t min_v, int64_t max_v) {
    uint64_t r = xoshiro_next(rng);
    uint64_t span = (uint64_t)max_v - (uint64_t)min_v;
    if (span == UINT64_MAX) {
        return (int64_t)r;
    }
    uint64_t offset = r % (span + 1u);
    return (int64_t)((uint64_t)min_v + offset);
}

static bool cpu_backend_run(
    const TarskiPreflightConfig *cfg,
    TarskiPredicateFn predicate,
    void *predicate_ctx,
    TarskiPreflightResult *out
) {
    if (!cfg || !predicate || !out ||
        cfg->arity == 0u || cfg->arity > TARSKI_PREFLIGHT_MAX_ARGS ||
        cfg->min_val > cfg->max_val) {
        if (out) {
            out->status = TARSKI_PREFLIGHT_ERROR;
        }
        return false;
    }

    uint64_t iters = (cfg->iterations == 0u) ? 1000000u : cfg->iterations;
    uint32_t arity = cfg->arity;

    Xoshiro256ss rng;
    xoshiro_seed(&rng, cfg->seed);

    static const int64_t BOUNDARIES[] = {
        0, 1, 2, 3, -1, -2, 7, 8, 15, 16, 31, 32, 63, 64, 127, 255, 256, 1024
    };
    const size_t boundary_count = sizeof(BOUNDARIES) / sizeof(BOUNDARIES[0]);

    int64_t args[TARSKI_PREFLIGHT_MAX_ARGS];
    uint64_t t0 = monotonic_ns();
    uint64_t ran = 0u;
    bool killed = false;

    /* Phase 1: Deterministic boundary sweep (zero heap allocation). */
    for (size_t b = 0u; b < boundary_count && ran < iters; ++b) {
        int64_t v = BOUNDARIES[b];
        if (v < cfg->min_val) v = cfg->min_val;
        if (v > cfg->max_val) v = cfg->max_val;
        for (uint32_t k = 0u; k < arity; ++k) {
            args[k] = v;
        }
        ran++;
        if (!predicate(args, arity, predicate_ctx)) {
            killed = true;
            break;
        }
    }

    /* Phase 2: High-speed randomized xoshiro256** hot loop (zero heap allocation). */
    while (!killed && ran < iters) {
        for (uint32_t k = 0u; k < arity; ++k) {
            args[k] = sample_range(&rng, cfg->min_val, cfg->max_val);
        }
        ran++;
        if (!predicate(args, arity, predicate_ctx)) {
            killed = true;
            break;
        }
    }

    uint64_t elapsed_ns = monotonic_ns() - t0;
    out->backend_name = "cpu-xoshiro256ss";
    out->iterations_run = ran;
    out->elapsed_ms = elapsed_ns / 1000000ULL;
    out->evals_per_sec = (elapsed_ns > 0u)
        ? ((double)ran * 1e9 / (double)elapsed_ns)
        : (double)ran;

    if (killed) {
        out->status = TARSKI_PREFLIGHT_KILLED;
        out->counterexample_arity = arity;
        memcpy(out->counterexample, args, (size_t)arity * sizeof(int64_t));
    } else {
        out->status = TARSKI_PREFLIGHT_SURVIVED;
        out->counterexample_arity = 0u;
    }
    return true;
}

static const TarskiPreflightBackend CPU_BACKEND = {
    "cpu-xoshiro256ss",
    cpu_backend_run
};

const TarskiPreflightBackend *tarski_preflight_backend_cpu(void) {
    return &CPU_BACKEND;
}

bool tarski_preflight_run(
    const TarskiPreflightBackend *backend,
    const TarskiPreflightConfig *cfg,
    TarskiPredicateFn predicate,
    void *predicate_ctx,
    TarskiPreflightResult *out
) {
    if (!out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    const TarskiPreflightBackend *be = backend ? backend : tarski_preflight_backend_cpu();
    if (!be || !be->run) {
        out->status = TARSKI_PREFLIGHT_ERROR;
        return false;
    }
    return be->run(cfg, predicate, predicate_ctx, out);
}

const char *tarski_preflight_status_str(TarskiPreflightStatus status) {
    switch (status) {
        case TARSKI_PREFLIGHT_SURVIVED: return "SURVIVED";
        case TARSKI_PREFLIGHT_KILLED:   return "KILLED";
        case TARSKI_PREFLIGHT_ERROR:    return "ERROR";
        default:                        return "UNKNOWN";
    }
}

static bool pred_double_add(const int64_t *args, uint32_t arity, void *ctx) {
    (void)arity;
    (void)ctx;
    int64_t a = args[0];
    int64_t b = args[1];
    return ((a + b) + (a + b)) == ((a + a) + (b + b));
}

static bool pred_cheated_double(const int64_t *args, uint32_t arity, void *ctx) {
    (void)arity;
    (void)ctx;
    int64_t n = args[0];
    return (n + n) == (n + 1);
}

static bool pred_broken_mod_dist(const int64_t *args, uint32_t arity, void *ctx) {
    (void)arity;
    (void)ctx;
    int64_t a = args[0];
    int64_t b = args[1];
    int64_t m = args[2];
    if (m <= 0) {
        return true;
    }
    return ((a + b) % m) == ((a % m) + (b % m));
}

static bool pred_fermat_cube(const int64_t *args, uint32_t arity, void *ctx) {
    (void)arity;
    (void)ctx;
    int64_t a = args[0];
    int64_t b = args[1];
    int64_t c = args[2];
    return (a * a * a + b * b * b) != (c * c * c);
}

TarskiPredicateFn tarski_preflight_find_builtin(
    const char *name,
    uint32_t *out_arity,
    int64_t *out_min,
    int64_t *out_max
) {
    if (!name) {
        return NULL;
    }
    if (strcmp(name, "double_add") == 0) {
        if (out_arity) *out_arity = 2u;
        if (out_min)   *out_min = 0;
        if (out_max)   *out_max = 1000000000LL;
        return pred_double_add;
    }
    if (strcmp(name, "cheated_double") == 0) {
        if (out_arity) *out_arity = 1u;
        if (out_min)   *out_min = 0;
        if (out_max)   *out_max = 1000000LL;
        return pred_cheated_double;
    }
    if (strcmp(name, "broken_mod_dist") == 0) {
        if (out_arity) *out_arity = 3u;
        if (out_min)   *out_min = 1;
        if (out_max)   *out_max = 10000LL;
        return pred_broken_mod_dist;
    }
    if (strcmp(name, "fermat_cube") == 0) {
        if (out_arity) *out_arity = 3u;
        if (out_min)   *out_min = 1;
        if (out_max)   *out_max = 100000LL;
        return pred_fermat_cube;
    }
    return NULL;
}