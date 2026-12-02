#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-repo}"
STATUS_FILE="/tmp/tarski_studio_status.json"
OUT_HTML="/tmp/tarski_studio_last.html"
OUT_REC="/tmp/tarski_studio_last.receipt.json"
OUT_LAD="/tmp/tarski_studio_last.ladder.json"
OUT_BDG="/tmp/tarski_studio_last.badge.svg"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TARSKI_BIN="$ROOT_DIR/tarski"
T0="$(date +%s%3N)"

# Clear stale artifacts immediately so a failed run can never display a prior certificate
rm -f "$OUT_HTML" "$OUT_REC" "$OUT_LAD" "$OUT_BDG"

write_status() {
  local state="$1" stage="$2" label="$3" detail="$4" verdict="${5:-}"
  local now elapsed has_html="false" has_rec="false"
  now="$(date +%s%3N)"
  elapsed="$((now - T0))"
  [[ -f "$OUT_HTML" ]] && has_html="true"
  [[ -f "$OUT_REC" ]] && has_rec="true"
  python3 - "$STATUS_FILE" "$state" "$stage" "$label" "$detail" "$elapsed" "$verdict" "$has_html" "$has_rec" <<'PYEOF'
import json, sys
p, st, sg, lb, dt, el, vd, hh, hr = sys.argv[1:10]
with open(p, "w", encoding="utf-8") as f:
    json.dump({
        "state": st, "stage": int(sg), "total_stages": 5,
        "label": lb, "detail": dt, "elapsed_ms": int(el),
        "verdict": vd, "has_html": hh == "true", "has_receipt": hr == "true"
    }, f, separators=(",", ":"))
    f.write("\n")
PYEOF
}

clean_stale_elan_locks() {
  local lockdir="$HOME/.elan/toolchains"
  [[ -d "$lockdir" ]] || return 0
  for lf in "$lockdir"/*.lock; do
    [[ -f "$lf" ]] || continue
    local pid
    pid="$(tr -cd '0-9' < "$lf" || true)"
    if [[ -z "$pid" ]] || ! kill -0 "$pid" 2>/dev/null; then
      rm -f "$lf" || true
    fi
  done
}

ensure_lean4export_for_repo() {
  local repo="$1"
  local exp_bin="lean4export"
  if [[ -f "$repo/lean-toolchain" ]]; then
    local ver
    ver="$(sed -E 's/.*://;s/[[:space:]]+//g' "$repo/lean-toolchain")"
    if [[ -n "$ver" ]]; then
      local cand="$HOME/.local/bin/lean4export-${ver}"
      if [[ ! -x "$cand" ]]; then
        write_status "running" 3 "Building lean4export-${ver}" "Compiling toolchain-matched lean4export for ${ver} (one-time)"
        local tmp_e="/tmp/tarski_lean4export_${ver}"
        rm -rf "$tmp_e"
        git clone --depth 1 https://github.com/leanprover/lean4export.git "$tmp_e" >/dev/null 2>&1
        (cd "$tmp_e" && cp "$repo/lean-toolchain" lean-toolchain && lake build >/dev/null 2>&1)
        mkdir -p "$HOME/.local/bin"
        cp "$tmp_e/.lake/build/bin/lean4export" "$cand"
        chmod +x "$cand"
        rm -rf "$tmp_e"
      fi
      exp_bin="$cand"
    fi
  fi
  printf '%s' "$exp_bin"
}

run_scratch_lean() {
  local work_dir="$1" mod_name="$2" target="$3" src_file="$4"
  clean_stale_elan_locks
  write_status "running" 1 "Preparing Lean 4 scratch project" "Toolchain v4.35.0 -> $mod_name"
  mkdir -p "$work_dir"
  echo "leanprover/lean4:v4.35.0" > "$work_dir/lean-toolchain"
  cat > "$work_dir/lakefile.toml" <<EOF
name = "tarski_scratch"
version = "0.1.0"
defaultTargets = ["${mod_name}"]

[[lean_lib]]
name = "${mod_name}"
EOF
  cp "$src_file" "$work_dir/${mod_name}.lean"

  write_status "running" 2 "Building Lean 4 module" "lake build ${mod_name}"
  if ! (cd "$work_dir" && lake build "$mod_name" >/tmp/tarski_scratch_build.log 2>&1); then
    write_status "error" 2 "Build failed" "$(tail -n 3 /tmp/tarski_scratch_build.log | tr '\n' ' ')" "FAILED"
    exit 1
  fi

  write_status "running" 3 "Exporting kernel AST" "Running toolchain-matched lean4export"
  local exp_bin
  exp_bin="$(ensure_lean4export_for_repo "$work_dir")"
  local exp_file="$work_dir/.tarski_export.ndjson"
  if ! (cd "$work_dir" && lake env "$exp_bin" "$mod_name" > "$exp_file" 2>/tmp/tarski_scratch_exp.log); then
    write_status "error" 3 "Export failed" "$(tail -n 3 /tmp/tarski_scratch_exp.log | tr '\n' ' ')" "FAILED"
    exit 1
  fi

  write_status "running" 4 "Running 4-kernel gauntlet" "Target-cone slicing + parallel typecheckers"
  set +e
  "$TARSKI_BIN" audit "$work_dir" --module "$mod_name" --target "$target" --export "$exp_file" \
    --skip-build --fast --jobs 4 \
    --receipt "$OUT_REC" --ladder "$OUT_LAD" --html "$OUT_HTML" --badge "$OUT_BDG" >/tmp/tarski_scratch_audit.log 2>&1
  set -e

  local verdict
  verdict="$(grep -m1 '^  Verdict' /tmp/tarski_scratch_audit.log | awk -F: '{print $2}' | xargs || echo "FAILED")"
  write_status "done" 5 "Audit complete" "Verdict: ${verdict} (Ed25519 receipt ready)" "$verdict"
}

if [[ "$MODE" == "adversarial" ]]; then
  run_scratch_lean "/tmp/tarski_adv_lean" "Poisoned" "TarskiAdversarial.poisoned_proof" "$ROOT_DIR/tests/adversarial/poisoned_axiom.lean"
  exit 0
fi

if [[ "$MODE" == "snippet" ]]; then
  SNIPPET_FILE="${2:?snippet file required}"
  TARGET="${3:?target theorem required}"
  run_scratch_lean "/tmp/tarski_snippet_lean" "Snippet" "$TARGET" "$SNIPPET_FILE"
  exit 0
fi

# Smart auto-pipeline for GitHub PR URLs, GitHub Repo URLs, or local paths
REPO_INPUT="${2:?repo required}"
TARGET="${3:-}"
MODULE="${4:-}"
SPEC="${5:-}"
SKIP_BUILD="${6:-0}"
FAST_MODE="${7:-1}"

clean_stale_elan_locks
REPO_DIR="$REPO_INPUT"
IS_PR="0"

if [[ "$REPO_INPUT" =~ ^https://github\.com/([^/]+)/([^/]+)/pull/([0-9]+) ]]; then
  IS_PR="1"
  GH_OWNER="${BASH_REMATCH[1]}"
  GH_REPO="${BASH_REMATCH[2]}"
  PR_NUM="${BASH_REMATCH[3]}"
  BASE_URL="https://github.com/${GH_OWNER}/${GH_REPO}.git"
  REPO_DIR="/tmp/tarski_repos/${GH_OWNER}_${GH_REPO}"
  mkdir -p /tmp/tarski_repos
  if [[ ! -d "$REPO_DIR/.git" ]]; then
    write_status "running" 1 "Cloning base repository" "git clone --depth 1 $BASE_URL"
    if ! git clone --depth 1 "$BASE_URL" "$REPO_DIR" >/tmp/tarski_clone.log 2>&1; then
      write_status "error" 1 "Git clone failed" "$(tail -n 3 /tmp/tarski_clone.log | tr '\n' ' ')" "FAILED"
      exit 1
    fi
  fi
  write_status "running" 1 "Fetching PR #${PR_NUM}" "git fetch origin pull/${PR_NUM}/head:pr-${PR_NUM}"
  if ! (cd "$REPO_DIR" && git fetch origin "pull/${PR_NUM}/head:pr-${PR_NUM}" --force >/tmp/tarski_pr.log 2>&1 && git checkout -f "pr-${PR_NUM}" >>/tmp/tarski_pr.log 2>&1); then
    write_status "error" 1 "PR checkout failed" "$(tail -n 3 /tmp/tarski_pr.log | tr '\n' ' ')" "FAILED"
    exit 1
  fi
elif [[ "$REPO_INPUT" == http://* || "$REPO_INPUT" == https://* || "$REPO_INPUT" == git@* ]]; then
  HASH="$(printf '%s' "$REPO_INPUT" | sha256sum | cut -c1-12)"
  REPO_DIR="/tmp/tarski_repos/$HASH"
  mkdir -p /tmp/tarski_repos
  if [[ ! -d "$REPO_DIR/.git" ]]; then
    write_status "running" 1 "Cloning repository" "Shallow cloning $REPO_INPUT"
    if ! git clone --depth 1 "$REPO_INPUT" "$REPO_DIR" >/tmp/tarski_clone.log 2>&1; then
      write_status "error" 1 "Git clone failed" "$(tail -n 3 /tmp/tarski_clone.log | tr '\n' ' ')" "FAILED"
      exit 1
    fi
  else
    write_status "running" 1 "Using cached repository" "Reusing $REPO_DIR"
  fi
else
  write_status "running" 1 "Locating Lake root" "Inspecting $REPO_DIR"
fi

# Auto-detect Lake root up to depth 3
LAKE_FOUND="$(find "$REPO_DIR" -maxdepth 3 \( -name lakefile.lean -o -name lakefile.toml \) 2>/dev/null | head -n 1 || true)"
LAKE_ROOT="$REPO_DIR"
if [[ -n "$LAKE_FOUND" ]]; then
  LAKE_ROOT="$(dirname "$LAKE_FOUND")"
fi

# If PR checkout, auto-detect changed .lean file + module + primary theorem when needed
if [[ "$IS_PR" == "1" ]]; then
  CHANGED_LEAN="$(cd "$REPO_DIR" && git diff --name-only HEAD~1 -- '*.lean' 2>/dev/null | grep -v 'lakefile\.lean' | head -n 1 || true)"
  if [[ -n "$CHANGED_LEAN" && -f "$REPO_DIR/$CHANGED_LEAN" ]]; then
    ABS_CHANGED="$REPO_DIR/$CHANGED_LEAN"
    REL_TO_LAKE="${ABS_CHANGED#$LAKE_ROOT/}"
    if [[ -z "$MODULE" ]]; then
      MODULE="$(printf '%s' "${REL_TO_LAKE%.lean}" | tr '/' '.')"
    fi
    DETECTED_THM="$(python3 - "$ABS_CHANGED" "$TARGET" <<'PYEOF'
import re, sys
path, want = sys.argv[1], sys.argv[2]
ns = []
found = []
for line in open(path, encoding="utf-8", errors="replace"):
    m = re.match(r"^\s*namespace\s+([A-Za-z0-9_.']+)", line)
    if m: ns.append(m.group(1)); continue
    m = re.match(r"^\s*end\s+([A-Za-z0-9_.']+)", line)
    if m and ns and ns[-1] == m.group(1): ns.pop(); continue
    m = re.match(r"^\s*(?:theorem|lemma)\s+([A-Za-z_][A-Za-z0-9_']*)\b", line)
    if m:
        nm = m.group(1)
        full = ".".join(ns + [nm]) if ns else nm
        found.append(full)
if want and want in found:
    print(want)
elif found:
    print(found[-1])
else:
    print(want)
PYEOF
)"
    if [[ -n "$DETECTED_THM" ]]; then
      TARGET="$DETECTED_THM"
    fi
  fi
fi

if [[ -z "$TARGET" ]]; then
  write_status "error" 1 "Missing target theorem" "Could not infer target theorem from repository" "FAILED"
  exit 1
fi

if [[ -z "$MODULE" ]]; then
  MODULE="${TARGET%%.*}"
fi

# Mathlib cache fetch if needed
if [[ "$SKIP_BUILD" != "1" ]] && grep -qi "mathlib" "$LAKE_ROOT"/lakefile.* 2>/dev/null; then
  if [[ ! -d "$LAKE_ROOT/.lake/packages/mathlib" ]]; then
    write_status "running" 2 "Fetching Mathlib cache" "Running lake exe cache get"
    (cd "$LAKE_ROOT" && lake exe cache get >/tmp/tarski_cache.log 2>&1) || true
  fi
fi

EXP_FILE="$LAKE_ROOT/.tarski_export.ndjson"
if [[ "$SKIP_BUILD" != "1" ]]; then
  write_status "running" 2 "Building module $MODULE" "lake build $MODULE"
  if ! (cd "$LAKE_ROOT" && lake build "$MODULE" >/tmp/tarski_build.log 2>&1); then
    write_status "error" 2 "Lake build failed" "$(tail -n 3 /tmp/tarski_build.log | tr '\n' ' ')" "FAILED"
    exit 1
  fi

  write_status "running" 3 "Exporting kernel AST" "Running toolchain-matched lean4export"
  EXP_BIN="$(ensure_lean4export_for_repo "$LAKE_ROOT")"
  if ! (cd "$LAKE_ROOT" && lake env "$EXP_BIN" "$MODULE" > "$EXP_FILE" 2>/tmp/tarski_export.log); then
    write_status "error" 3 "Export failed" "$(tail -n 3 /tmp/tarski_export.log | tr '\n' ' ')" "FAILED"
    exit 1
  fi
fi

write_status "running" 4 "Running 4-kernel gauntlet" "Target-cone slicing + parallel verification"
ARGS=(audit "$LAKE_ROOT" --module "$MODULE" --target "$TARGET" --export "$EXP_FILE" --skip-build --jobs 4
      --receipt "$OUT_REC" --ladder "$OUT_LAD" --html "$OUT_HTML" --badge "$OUT_BDG")
[[ "$FAST_MODE" == "1" ]] && ARGS+=(--fast)
[[ -n "$SPEC" ]] && ARGS+=(--spec "$SPEC")

set +e
"$TARSKI_BIN" "${ARGS[@]}" >/tmp/tarski_audit_run.log 2>&1
set -e

verdict="$(grep -m1 '^  Verdict' /tmp/tarski_audit_run.log | awk -F: '{print $2}' | xargs || echo "FAILED")"
if [[ ! -f "$OUT_REC" ]]; then
  write_status "error" 4 "Audit failed" "$(tail -n 3 /tmp/tarski_audit_run.log | tr '\n' ' ')" "FAILED"
  exit 1
fi
write_status "done" 5 "Audit complete" "Verdict: ${verdict} (Ed25519 receipt ready)" "$verdict"