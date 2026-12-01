# TARSKI

Pure C17 formal proof verification, target-cone slicing, proof-ladder decompilation, and Ed25519 cryptographic attestation engine for Lean 4.

Built with zero third-party C/C++ runtime dependencies under strict `-std=c17 -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion` and verified under both ASan/UBSan (`make asan`) and `-O3` (`make release`).

## Core Architecture

- **Single-Pass Fused NDJSON Loader (`decompiler/env_loader.c`)**: Arena-backed string interning and DAG construction from `lean4export` streams.
- **Target-Cone Slicing (`decompiler/cone_slice.c`)**: Computes the exact reachable declaration/expression/level closure of `--target` and isolates it from sibling `sorry` stubs or unrelated modules.
- **Parallel Multi-Kernel Gauntlet (`gauntlet/runner.c`)**: Executes independent Lean 4 typecheckers (`leanchecker`, `con-ron`, `nanoda_bin`, `con-leche --verified`) in parallel (`--jobs N`) over the sliced cone.
- **Proof Ladder & Attribution (`decompiler/ladder.c`, `decompiler/attribution.c`)**: Extracts coalesced Unicode signatures, topological lemma chains, and git author attribution.
- **Cryptographic Attestation (`ledger/receipt.c`, `ledger/html_report.c`, `ledger/badge.c`)**: Emits Ed25519-signed `.receipt.json` certificates, standalone warm-editorial HTML reports, and SVG verification badges.
- **Verification Studio (`server/http_server.c`)**: Local HTTP server with async 5-stage audit progress, Mathlib `lake exe cache get` auto-detection, strict `Cache-Control: no-store` headers, drag-and-drop receipt verification, and GitHub repo shallow-cloning.
- **Model-Agnostic Proof Explainer (`decompiler/explain.c`)**: Optional natural-language proof overview and semantic audit across Gemini, Anthropic, and OpenAI-compatible endpoints, strictly separated under the `UNVERIFIED_AI_EXPLANATION` trust boundary.

## Verified Benchmark Snapshot (`tarski_stress`)

Measured on WSL2 Ubuntu (`leanprover/lean4:v4.36.0-rc1`, `--fast --jobs 4`) against `TarskiStress.verified_path_energy_exists` in a repository containing an unreachable sibling `bad_stub : False := by sorry`:

| Metric | Measured Result |
| --- | --- |
| Full `lean4export` stream | 332 MB (6.49M NDJSON lines) |
| Target-cone slice (`.tarski_cone.ndjson`) | 4.15 MB (1,543 declarations, 98.75% size reduction) |
| Cone slicing wall time | 43–49 ms |
| Sibling `sorry` isolation | Excluded from target cone (`VERIFIED`) |
| `nanoda_bin` kernel time | 176–202 ms |
| `leanchecker` kernel time | 783–1,632 ms |
| `con-leche --verified` kernel time | 1,183–1,301 ms |
| `con-ron` kernel time | 1,755–1,873 ms |
| Parallel 4-kernel gauntlet wall time | 1.76–1.87 s |

## Quickstart

### 1. Native Linux / WSL2 Build

```bash
make asan      # Compile with ASan/UBSan and run all 14 unit test suites
make release   # Compile optimized -O3 binary and run all 14 unit test suites
```

Run an audit and verify the signed receipt:

```bash
./tarski audit ~/tarski_stress \
  --target TarskiStress.verified_path_energy_exists \
  --skip-build --fast --jobs 4 \
  --receipt /tmp/cone.receipt.json \
  --ladder /tmp/cone.ladder.json \
  --html /tmp/cone.html \
  --badge /tmp/cone.badge.svg

./tarski verify /tmp/cone.receipt.json
```

Start the local Verification Studio:

```bash
./tarski serve --port 8080
```

### 2. 1-Click Windows Desktop Launcher (WSL2)

Cross-compile the native Win32 launcher (requires `mingw-w64`):

```bash
make launcher
```

Copy `tarski-studio.exe` to your Windows Desktop and create `Tarski Last Certificate.bat` beside it:

```bat
@echo off
start "" "%~dp0tarski-studio.exe" --report
```

- Double-clicking `tarski-studio.exe` silently starts `./tarski serve --port 8080` inside WSL2 (if not already running) and opens `http://127.0.0.1:8080`.
- Double-clicking `Tarski Last Certificate.bat` opens the latest generated certificate directly at `http://127.0.0.1:8080/api/last-report`.

### 3. Docker Quickstart

Start Verification Studio with one command:

```bash
docker compose up --build
```

Mount a local Lean 4 repository into `/workspace`:

```bash
TARSKI_WORKSPACE=/path/to/lean-repo docker compose up
```

Or run a one-shot CLI audit inside the container:

```bash
docker run --rm -v /path/to/lean-repo:/workspace tarski:1.3.0 \
  audit /workspace --target MyNamespace.my_theorem --fast --jobs 4 \
  --receipt /workspace/tarski.receipt.json
```

## Model-Agnostic Explanations (`tarski explain`)

Explanations are optional, non-authoritative, and always tagged `UNVERIFIED_AI_EXPLANATION` in JSON and HTML outputs. Cryptographic receipt verification never depends on LLM output.

### Gemini (default: `gemini-4-hydrogen`)

```bash
export GEMINI_API_KEY="your-key"
./tarski explain /tmp/cone.ladder.json --provider gemini --out /tmp/cone.explain.json
```

Override the default Gemini model via `--model` or `TARSKI_GEMINI_MODEL`.

### Anthropic (Claude)

```bash
export ANTHROPIC_API_KEY="your-key"
./tarski explain /tmp/cone.ladder.json --provider anthropic --model claude-sonnet-4-20250514 --out /tmp/cone.explain.json
```

### OpenAI or Local OpenAI-Compatible Endpoints (vLLM / Ollama / Astra)

```bash
export OPENAI_API_KEY="your-key"
./tarski explain /tmp/cone.ladder.json \
  --provider openai \
  --base-url [http://127.0.0.1:8000/v1](http://127.0.0.1:8000/v1) \
  --model your-local-model \
  --semantic-audit \
  --out /tmp/cone.explain.json
```

Add `--semantic-audit` with any provider to run a formal-vs-informal statement alignment check alongside the 3-paragraph `executive_overview`.

## Repository Layout

- `core/`: Arena allocator, string interning, SHA-256, Ed25519
- `decompiler/`: Streaming NDJSON parser, fused env loader, target-cone slicer, DAG, attribution, signature extractor, proof ladder, multi-provider explainer
- `gauntlet/`: Parallel multi-kernel verification runner
- `registry/`: Canonical specification registry
- `preflight/`: Pre-flight falsification fuzzer
- `ledger/`: Signed receipts, warm editorial HTML reports, SVG badges
- `server/`: Local HTTP Verification Studio
- `launcher/`: Native Win32 1-click desktop launcher
- `tests/`: 14 standalone C17 unit test suites