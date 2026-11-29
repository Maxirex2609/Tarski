# TARSKI v1.0.0

Zero-trust formal verification, multi-kernel consensus, pre-flight falsification, and proof-decompilation engine for Lean 4 repositories. Written in pure C17 with zero external runtime dependencies.

## Architecture

| Layer | Module | Responsibility |
|---|---|---|
| Core | `core/arena.c`, `intern.c`, `sha256.c`, `ed25519.c` | 16B-aligned bump arena, FNV-1a string interner, FIPS 180-4 SHA-256, RFC 8032 Ed25519 + SHA-512 |
| Layer 1 · Pre-Flight Killer | `preflight/fuzzer.c` | Deterministic `xoshiro256**` + boundary falsifier with pluggable backend vtable (CPU/CUDA-ready) |
| Layer 2 · Kernel Gauntlet | `gauntlet/runner.c` | Sandboxed `fork`/`execvp` orchestrator (`poll`, `SIGKILL` watchdog, `setrlimit`, `wait4` peak RSS) across `leanchecker`, `leanchecker-paranoid`, `con-ron`, and `nanoda_bin` |
| Layer 3 · Proof Decompiler | `decompiler/ndjson_stream.c`, `dag.c`, `sig_extract.c`, `ladder.c`, `explain.c` | Zero-copy `mmap` `lean4export` 3.1.0 NDJSON parser, SoA/CSR proof DAG, strict axiom auditor, Lean 4 signature extractor, deterministic 4-tier First-Principles Ladder, optional untrusted explanation hook |
| Layer 4 · Spec Registry | `registry/spec_registry.c` | Prefix-free structural AST SHA-256 fingerprinting (`type_sha256` + `spec_sha256`) to detect statement and definition spoofing |
| Layer 5 · Cryptographic Ledger | `ledger/receipt.c`, `html_report.c` | Deterministic Ed25519-SHA256 signed `tarski.receipt.json`, offline verifier, and single-file offline HTML5 audit certificate |

## Verified Benchmarks (WSL Ubuntu, Lean `v4.36.0-rc1`)

- **Compilation**: `-std=c17 -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion`, 10/10 unit test suites passing under both AddressSanitizer/UBSan (`make asan`) and `-O3` (`make release`).
- **Layer 1 Pre-Flight Killer**: `10,000,000` evaluations in `44 ms` (**222.92 M evals/sec** on CPU).
- **Layer 3 `mmap` NDJSON Pipeline**: `332 MB` / `6,495,644` lines parsed, hashed, DAG-built, pruned, and emitted in `~2.2 s`.
- **Layer 2 Multi-Kernel Consensus** (4-module inductive `TarskiStress.verified_path_energy_exists`):
  - `leanchecker`: `PASS` (`765 ms`, `816 MB` peak RSS)
  - `leanchecker-paranoid`: `PASS` (`40.8 s`, `583 MB` peak RSS)
  - `con-ron --verified`: `PASS` (`19.8 s`, `1,529 MB` peak RSS)
  - `nanoda_bin`: `PASS` (`33.1 s`, `433 MB` peak RSS)

## Build & Usage

```bash
# Build and run all 10 test suites under ASan/UBSan and Release (-O3)
make asan && make release

# Generate an Ed25519 signing keypair (~/.tarski/tarski.key 0600 + tarski.pub)
./tarski keygen

# Pin canonical structural AST hashes for anti-spoofing verification
./tarski pin-spec <repo_path> --target <Module.theorem_name> --out registry/canonical_specs.json

# Run full zero-trust multi-kernel audit + ladder + signed receipt + HTML certificate
./tarski audit <repo_path> --target <Module.theorem_name> --spec registry/canonical_specs.json

# Optional: generate 3-level explanations (strictly tagged UNVERIFIED_AI_EXPLANATION, never signed)
./tarski explain tarski.ladder.json --out tarski.explain.json
./tarski audit <repo_path> --target <Module.theorem_name> --skip-build --spec registry/canonical_specs.json --explain tarski.explain.json

# Offline cryptographic receipt verification
./tarski verify tarski.receipt.json

# Layer 1 pre-flight falsifier
./tarski preflight --builtin broken_mod_dist --iters 10000000