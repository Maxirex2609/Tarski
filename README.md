# TARSKI

Pure C17 zero-trust formal proof verification, target-cone slicing, proof-ladder decompilation, and Ed25519 cryptographic attestation engine for Lean 4.

Built with zero third-party C/C++ runtime dependencies under strict `-std=c17 -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion` and verified under both ASan/UBSan (`make asan`) and `-O3` (`make release`) across 15 standalone unit test suites.

---

## Architecture

```mermaid
flowchart LR
    A[lean4export NDJSON] --> B[Pure C17 mmap Loader & Interner]
    B --> C[Target-Cone NDJSON Slicer]
    C --> D[Parallel 4-Kernel POSIX Worker Pool\nleanchecker · nanoda · con-ron · con-leche]
    D --> E[Ed25519-SHA256 Signed Receipt\ntarski.receipt.json]
    B --> F[Proof DAG, Ladder & Human Attribution]
    F --> G[Warm Editorial HTML Certificate\nOffline Embedded Receipt]
    F -. Non-Authoritative .-> H[UNVERIFIED_AI_EXPLANATION\nGemini · Anthropic · OpenAI]
    H -. Strictly Excluded from Signature .-> G
```

---

## Verified Benchmarks

### 1. Hall of Fame — 10 Classical Theorems (Mathlib v4.35.0, 2.2 GB Export)

Every theorem below was sliced from a single 2.2 GB `lean4export` stream and verified across all 4 independent kernels (`leanchecker`, `con-ron`, `nanoda_bin`, `con-leche --verified`) with Ed25519-signed receipts:

| # | Theorem | Lean Identifier | Verdict | Kernels | Target Cone | Wall Time |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Infinitude of Primes | `Nat.exists_infinite_primes` | **VERIFIED** | 4/4 | 3,570 decls (11.57 MB) | 37.4 s |
| 2 | Irrationality of √2 | `irrational_sqrt_two` | **VERIFIED** | 4/4 | 11,473 decls (41.50 MB) | 32.8 s |
| 3 | Fundamental Theorem of Arithmetic | `Nat.primeFactorsList_unique` | **VERIFIED** | 4/4 | 3,977 decls (13.12 MB) | 36.4 s |
| 4 | Fermat's Little Theorem | `ZMod.pow_card_sub_one_eq_one` | **VERIFIED** | 4/4 | 9,152 decls (30.46 MB) | 30.8 s |
| 5 | Cantor's Theorem | `Function.cantor_surjective` | **VERIFIED** | 4/4 | 38 decls (0.04 MB) | 40.4 s |
| 6 | Fundamental Theorem of Algebra | `Complex.exists_root` | **VERIFIED** | 4/4 | 48,210 decls (284.88 MB) | 65.8 s |
| 7 | Pythagorean Theorem | `EuclideanGeometry.dist_sq_eq_dist_sq_add_dist_sq_iff_angle_eq_pi_div_two` | **VERIFIED** | 4/4 | 17,232 decls (67.46 MB) | 39.0 s |
| 8 | Euler's Totient Theorem | `Nat.ModEq.pow_totient` | **VERIFIED** | 4/4 | 9,265 decls (31.65 MB) | 35.3 s |
| 9 | Lagrange's Theorem | `Subgroup.card_subgroup_dvd_card` | **VERIFIED** | 4/4 | 7,303 decls (24.57 MB) | 35.5 s |
| 10 | Wilson's Theorem | `ZMod.wilsons_lemma` | **VERIFIED** | 4/4 | 7,497 decls (25.84 MB) | 29.6 s |

### 2. Real-World Research Audit — Cinna Davis, Minc's 1979 Problem #27

Measured on `NemethSeberryShu.permanent_modEq_card` (`Conjectures.NemethSeberryShuCongruence`, Lean 4 v4.35.0):

| Metric | Measured Result |
| --- | --- |
| Verdict | **VERIFIED** (Ed25519-SHA256 Signed) |
| Target Cone | 12,299 decls / 845,769 exprs (46.69 MB) |
| C17 Core Time | 10,177 ms (mmap+parse: 8,570 ms, cone slice: 379 ms) |
| Parallel 4-Kernel Wall Time | 11,284 ms (`leanchecker` 11.3 s · `nanoda` 3.2 s · `con-leche` 2.2 s · `con-ron` 1.5 s) |
| Proof DAG | 11,963 reachable (8,803 boilerplate pruned, 3,160 load-bearing) |
| Allowed Axioms | `propext`, `Quot.sound`, `Classical.choice` (0 forbidden axioms) |

---

## Quickstart

### Native Linux / WSL2

```bash
make && ./tarski serve --port 8080
```

Open `http://127.0.0.1:8080` to use **Audit Studio**, **Hall of Fame (10/10)**, **Live Left-to-Solve**, **Verify Receipt**, and **Explain Ladder**.

Run a single CLI audit and verify its cryptographic receipt:

```bash
./tarski audit /path/to/lean-project \
  --module MyModule \
  --target MyNamespace.my_theorem \
  --fast --jobs 4

./tarski verify tarski.receipt.json
```

Run the full ASan/UBSan + `-O3` test suites (15/15):

```bash
make asan && make release
```

### Docker

```bash
docker compose up --build
```

### Windows 1-Click Desktop Launcher (WSL2)

```bash
make launcher
```

Cross-compiles `tarski-studio.exe` via `mingw-w64` and installs `tarski-studio.exe` and `Tarski Last Certificate.bat` directly to your Windows Desktop.

---

## Model-Agnostic Explanations (`tarski explain`)

AI commentary is strictly optional and isolated under the `UNVERIFIED_AI_EXPLANATION` trust boundary. It is never included in the Ed25519 receipt signature.

```bash
# Gemini (default: gemini-4-hydrogen)
export GEMINI_API_KEY="your-key"
./tarski explain tarski.ladder.json --provider gemini --semantic-audit --out tarski.explain.json

# Anthropic
export ANTHROPIC_API_KEY="your-key"
./tarski explain tarski.ladder.json --provider anthropic --model claude-sonnet-4-20250514 --out tarski.explain.json

# OpenAI / Local OpenAI-Compatible Endpoint (vLLM / Ollama)
export OPENAI_API_KEY="your-key"
./tarski explain tarski.ladder.json --provider openai --base-url [http://127.0.0.1:8000/v1](http://127.0.0.1:8000/v1) --model local-model --out tarski.explain.json
```

---

## License

MIT License — see [LICENSE](LICENSE).