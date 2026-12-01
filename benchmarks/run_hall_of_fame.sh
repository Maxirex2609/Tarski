#!/usr/bin/env bash
set -euo pipefail

MODE="${1:---quick}"
if [[ "$MODE" != "--quick" && "$MODE" != "--full" ]]; then
  echo "Usage: $0 [--quick|--full]" >&2
  exit 1
fi

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="/tmp/tarski_hof_out"
mkdir -p "$OUT_DIR"

TARSKI_BIN="$ROOT_DIR/tarski"
if [[ ! -x "$TARSKI_BIN" ]]; then
  echo "error: $TARSKI_BIN not found; run make release first" >&2
  exit 1
fi

BENCH_MD="$ROOT_DIR/BENCHMARKS.md"
TIMESTAMP="$(date -u '+%Y-%m-%d %H:%M:%S UTC')"

cat > "$BENCH_MD" <<EOF
# TARSKI v1.3.0 Benchmark & Adversarial Suite

- **Generated:** ${TIMESTAMP}
- **Mode:** \`${MODE}\`
- **Host:** \`$(uname -srmo)\`

| # | Benchmark | Target | Expected | Measured Verdict | Kernels | Wall Time | Receipt |
| --- | --- | --- | --- | --- | --- | --- | --- |
EOF

record_row() {
  local idx="$1"
  local label="$2"
  local target="$3"
  local expected="$4"
  local verdict="$5"
  local kernels="$6"
  local wall="$7"
  local receipt="$8"
  printf "| %s | %s | \`%s\` | **%s** | **%s** | %s | %s | %s |\n" \
    "$idx" "$label" "$target" "$expected" "$verdict" "$kernels" "$wall" "$receipt" >> "$BENCH_MD"
}

run_local_audit() {
  local idx="$1"
  local label="$2"
  local repo="$3"
  local target="$4"
  local expected="$5"
  local skip_flag="${6:-}"

  if [[ ! -d "$repo" ]]; then
    record_row "$idx" "$label" "$target" "$expected" "SKIPPED (repo missing)" "-" "-" "-"
    return 0
  fi

  local slug
  slug="$(echo "$target" | tr -c 'A-Za-z0-9_' '_')"
  local rec="$OUT_DIR/${slug}.receipt.json"
  local lad="$OUT_DIR/${slug}.ladder.json"
  local htm="$OUT_DIR/${slug}.html"
  local bdg="$OUT_DIR/${slug}.badge.svg"
  local log="$OUT_DIR/${slug}.log"

  local t0 t1 wall_ms
  t0="$(date +%s%3N)"
  set +e
  if [[ -n "$skip_flag" ]]; then
    "$TARSKI_BIN" audit "$repo" --target "$target" --skip-build --fast --jobs 4 \
      --receipt "$rec" --ladder "$lad" --html "$htm" --badge "$bdg" >"$log" 2>&1
  else
    "$TARSKI_BIN" audit "$repo" --target "$target" --fast --jobs 4 \
      --receipt "$rec" --ladder "$lad" --html "$htm" --badge "$bdg" >"$log" 2>&1
  fi
  set -e
  t1="$(date +%s%3N)"
  wall_ms="$((t1 - t0)) ms"

  local verdict kernels sig_status
  verdict="$(grep -m1 '^  Verdict' "$log" | awk -F: '{print $2}' | xargs || echo "ERROR")"
  kernels="$(grep -m1 '^  Kernels' "$log" | sed -E 's/.*: ([0-9]+ passed \/ [0-9]+ failed).*/\1/' || echo "-")"

  if [[ -f "$rec" ]]; then
    if "$TARSKI_BIN" verify "$rec" >/dev/null 2>&1; then
      sig_status="VALID"
    else
      sig_status="INVALID"
    fi
  else
    sig_status="NONE"
  fi

  record_row "$idx" "$label" "$target" "$expected" "$verdict" "$kernels" "$wall_ms" "$sig_status"
}

echo "[benchmarks] Running TARSKI v1.3.0 suite ($MODE)..."

run_local_audit "0" "Tarski Stress Cone" "$HOME/tarski_stress" "TarskiStress.verified_path_energy_exists" "VERIFIED" "--skip-build"

if [[ -d "$HOME/tarski_demo" ]]; then
  run_local_audit "0b" "Tarski Demo" "$HOME/tarski_demo" "TarskiDemo.total_energy_lower_bound" "VERIFIED" "--skip-build"
fi

run_local_audit "1" "Erdos #1139" "$HOME/erdos-lean-proofs" "Erdos1139.erdos_1139" "VERIFIED" ""
run_local_audit "2" "Erdos #881 (k=2)" "$HOME/erdos-lean-proofs" "erdos_881_two" "VERIFIED" ""

if [[ "$MODE" == "--full" ]]; then
  HOF_REPOS="/tmp/tarski_hof_repos"
  mkdir -p "$HOF_REPOS"
  if [[ ! -d "$HOF_REPOS/pfr" ]]; then
    git clone --depth 1 https://github.com/teorth/pfr.git "$HOF_REPOS/pfr" || true
  fi
  run_local_audit "3" "Polynomial Freiman-Ruzsa (PFR)" "$HOF_REPOS/pfr" "PFR_conjecture" "VERIFIED" ""

  if [[ ! -d "$HOF_REPOS/PrimeNumberTheoremAnd" ]]; then
    git clone --depth 1 https://github.com/AlexKontorovich/PrimeNumberTheoremAnd.git "$HOF_REPOS/PrimeNumberTheoremAnd" || true
  fi
  run_local_audit "4" "Prime Number Theorem+ (PNT+)" "$HOF_REPOS/PrimeNumberTheoremAnd" "WeakPNT" "VERIFIED" ""

  if [[ ! -d "$HOF_REPOS/mathlib4" ]]; then
    git clone --depth 1 https://github.com/leanprover-community/mathlib4.git "$HOF_REPOS/mathlib4" || true
  fi
  run_local_audit "5" "Dirichlet's Theorem" "$HOF_REPOS/mathlib4" "Nat.forall_exists_prime_gt_and_eq_mod" "VERIFIED" ""
  run_local_audit "6" "Quadratic Reciprocity" "$HOF_REPOS/mathlib4" "legendreSym.quadratic_reciprocity" "VERIFIED" ""
  run_local_audit "7" "Fundamental Theorem of Algebra" "$HOF_REPOS/mathlib4" "Complex.isAlgClosed" "VERIFIED" ""
  run_local_audit "8" "Sylow's First Theorem" "$HOF_REPOS/mathlib4" "Sylow.exists_subgroup_card_pow_prime" "VERIFIED" ""
  run_local_audit "9" "Uncountability of R (Cantor)" "$HOF_REPOS/mathlib4" "Cardinal.not_countable_real" "VERIFIED" ""
else
  record_row "3" "Polynomial Freiman-Ruzsa (PFR)" "PFR_conjecture" "VERIFIED" "SKIPPED (--quick)" "-" "-" "-"
  record_row "4" "Prime Number Theorem+ (PNT+)" "WeakPNT" "VERIFIED" "SKIPPED (--quick)" "-" "-" "-"
  record_row "5" "Dirichlet's Theorem" "Nat.forall_exists_prime_gt_and_eq_mod" "VERIFIED" "SKIPPED (--quick)" "-" "-" "-"
  record_row "6" "Quadratic Reciprocity" "legendreSym.quadratic_reciprocity" "VERIFIED" "SKIPPED (--quick)" "-" "-" "-"
  record_row "7" "Fundamental Theorem of Algebra" "Complex.isAlgClosed" "VERIFIED" "SKIPPED (--quick)" "-" "-" "-"
  record_row "8" "Sylow's First Theorem" "Sylow.exists_subgroup_card_pow_prime" "VERIFIED" "SKIPPED (--quick)" "-" "-" "-"
  record_row "9" "Uncountability of R (Cantor)" "Cardinal.not_countable_real" "VERIFIED" "SKIPPED (--quick)" "-" "-" "-"
fi

# 10a. Adversarial: sorry stub rejection
run_local_audit "10a" "Adversarial: sorry stub" "$HOME/tarski_stress" "TarskiStress.bad_stub" "REJECTED" "--skip-build"

# 10b. Adversarial: 1-byte tampered receipt rejection
GOOD_REC="$OUT_DIR/TarskiStress_verified_path_energy_exists.receipt.json"
BAD_REC="$OUT_DIR/tampered.receipt.json"
if [[ -f "$GOOD_REC" ]]; then
  python3 - "$GOOD_REC" "$BAD_REC" <<'PYEOF'
import sys
data = bytearray(open(sys.argv[1], "rb").read())
idx = data.find(b"VERIFIED")
if idx != -1:
    data[idx] = ord("X")
else:
    data[0] ^= 0x01
open(sys.argv[2], "wb").write(data)
PYEOF
  if "$TARSKI_BIN" verify "$BAD_REC" >/dev/null 2>&1; then
    record_row "10b" "Adversarial: 1-byte tampered receipt" "tampered.receipt.json" "INVALID" "FAIL (ACCEPTED)" "-" "1 ms" "INVALID_EXPECTED"
    exit 1
  else
    record_row "10b" "Adversarial: 1-byte tampered receipt" "tampered.receipt.json" "INVALID" "REJECTED" "-" "1 ms" "INVALID (CAUGHT)"
  fi
fi

echo "[benchmarks] Wrote $BENCH_MD"
cat "$BENCH_MD"