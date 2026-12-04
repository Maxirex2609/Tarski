# TARSKI

TARSKI is a C17 proof verifier and readability tool for Lean 4. It takes a Lean 4 proof from a GitHub URL, local repository, or raw snippet, slices out only the declarations the target theorem actually depends on, checks that cone across four independent kernels in parallel (`leanchecker`, `nanoda`, `con-ron`, `con-leche`), and signs an Ed25519 receipt.

## Why it exists

- Compiling in Lean is not enough on its own. A file can still smuggle a custom `axiom` or hide a `sorry` somewhere in its dependency graph. TARSKI checks the full target cone automatically and rejects non-standard axioms or unproven gaps.
- Raw Lean 4 proofs are often thousands of lines of low-level boilerplate that are hard to follow. TARSKI's Proof Ladder strips the boilerplate down to the load-bearing lemmas and produces a plain-English walkthrough, kept strictly separate from the cryptographic verdict.

## Quickstart

Build the release binary and run all 15 unit test suites:

```bash
make
```

Launch Verification Studio in your browser (paste any GitHub URL, pull request, or `.lean` file, or drag-and-drop directly onto the page):

```bash
./tarski serve --port 8080
```

Run an audit from the command line:

```bash
./tarski audit /path/to/lean-repo \
  --module MyModule \
  --target MyNamespace.my_theorem \
  --jobs 4 \
  --receipt tarski.receipt.json \
  --html tarski_report.html
```

Verify a signed receipt offline:

```bash
./tarski verify tarski.receipt.json
```

## What is already verified

- **Hall of Fame:** 25/25 classical theorems verified across 4/4 kernels with signed Ed25519 receipts (`benchmarks/hall_of_fame_results.json`).
- **Live Left-to-Solve Tracker:** 79 live proofs audited so far (75 verified clean, 4 rejected), including Cinna Davis's proof of Minc's 1979 Problem #27 and Erdős Problem #654 (`benchmarks/live_feed.json`).

## Architecture

- **Pure C17 core:** Built with `-std=c17 -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion` and zero third-party C/C++ runtime dependencies.
- **Target-cone slicer:** Single-pass `mmap` NDJSON parser over `lean4export` output that isolates only declarations reachable from the target theorem.
- **Parallel 4-kernel gauntlet:** POSIX worker pool running `leanchecker`, `nanoda`, `con-ron`, and `con-leche` in parallel on the sliced cone.
- **Ed25519 receipts & HTML certificates:** Self-contained signed JSON receipts and static HTML reports with an interactive 120 FPS Proof DAG (fullscreen, cone tracing, node inspection).
- **Local Studio server:** Single-binary HTTP/1.1 server supporting GitHub repos, `/tree/` subdirectories, `/blob/` files, pull requests, raw snippets, and offline receipt verification.

## License

MIT (see the LICENSE file).
