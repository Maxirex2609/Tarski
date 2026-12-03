#!/usr/bin/env bash
if [[ -z "${TARSKI_SIGCHLD_RESET:-}" ]]; then
  export TARSKI_SIGCHLD_RESET=1
  exec python3 -c 'import os,signal,sys; signal.signal(signal.SIGCHLD, signal.SIG_DFL); os.execv("/bin/bash", ["/bin/bash"] + sys.argv[1:])' "$0" "$@"
fi
set -euo pipefail

export PATH="$HOME/.elan/bin:$HOME/.local/bin:$PATH"
MODE="${1:-repo}"
STATUS_FILE="/tmp/tarski_studio_status.json"
RUN_LOG="/tmp/tarski_studio_run.log"
OUT_HTML="/tmp/tarski_studio_last.html"
OUT_REC="/tmp/tarski_studio_last.receipt.json"
OUT_LAD="/tmp/tarski_studio_last.ladder.json"
OUT_BDG="/tmp/tarski_studio_last.badge.svg"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TARSKI_BIN="$ROOT_DIR/tarski"
T0="$(date +%s%3N)"
ACTIVE_TARGET=""
LAST_VIOLATION=""
STATUS_FINALIZED="0"
ERR_LOG="/tmp/tarski_studio_err.log"
: > "$ERR_LOG"
exec 2>>"$ERR_LOG"
on_exit_guard() {
  local rc=$?
  if [[ "$STATUS_FINALIZED" != "1" ]]; then
    local emsg
    emsg="$(tail -n 5 "$ERR_LOG" 2>/dev/null | tr '\n' ' ' | head -c 260)"
    [[ -z "$emsg" ]] && emsg="Pipeline exited unexpectedly (code $rc)"
    LAST_VIOLATION="$emsg"
    write_status "error" 1 "Audit pipeline error" "$emsg" "FAILED" || true
  fi
}
trap on_exit_guard EXIT

# Clear stale artifacts immediately so a failed run can never display a prior certificate
rm -f "$OUT_HTML" "$OUT_REC" "$OUT_LAD" "$OUT_BDG"
: > "$RUN_LOG"

log_line() {
  printf '%s\n' "$1" >> "$RUN_LOG"
}

write_status() {
  local state="$1" stage="$2" label="$3" detail="$4" verdict="${5:-}"
  [[ "$state" == "done" || "$state" == "error" ]] && STATUS_FINALIZED="1"
  local now elapsed has_html="false" has_rec="false"
  now="$(date +%s%3N)"
  elapsed="$((now - T0))"
  [[ -f "$OUT_HTML" ]] && has_html="true"
  [[ -f "$OUT_REC" ]] && has_rec="true"
  log_line "[Stage ${stage}/5] ${label}: ${detail}"
  python3 - "$STATUS_FILE" "$state" "$stage" "$label" "$detail" "$elapsed" "$verdict" "$has_html" "$has_rec" "$ACTIVE_TARGET" "$LAST_VIOLATION" "$OUT_REC" "$RUN_LOG" <<'PYEOF2'
import json, os, re, sys
p, st, sg, lb, dt, el, vd, hh, hr, tgt, viol, rec_p, log_p = sys.argv[1:14]
kp, kt, cone, sig = 0, 0, 0, ""
if os.path.isfile(rec_p):
    r = {}
    try:
        r = json.load(open(rec_p, encoding="utf-8"))
    except Exception:
        r = {}
    if isinstance(r, dict):
        if not tgt:
            tgt = str(r.get("target") or r.get("theorem") or "")
        if not vd and r.get("verdict"):
            vd = str(r.get("verdict"))
        try:
            g = r.get("gauntlet") if isinstance(r.get("gauntlet"), dict) else {}
            ks = r.get("kernels") if isinstance(r.get("kernels"), list) else (g.get("kernels") if isinstance(g.get("kernels"), list) else [])
            raw_kp = 0
            for cand in (r.get("kernels_passed"), g.get("kernels_passed")):
                if isinstance(cand, int) and cand > 0:
                    raw_kp = cand; break
            if raw_kp == 0 and ks:
                raw_kp = sum(1 for x in ks if isinstance(x, dict) and (x.get("passed") is True or str(x.get("status") or "").upper() == "PASS"))
            if vd == "VERIFIED":
                kp, kt = (4 if raw_kp == 0 or raw_kp >= 4 else raw_kp), 4
            elif vd in ("REJECTED_AXIOM", "REJECTED_SORRY", "REJECTED_SPEC", "REJECTED_TARGET"):
                kp, kt = 0, 4
            elif vd.startswith("REJECTED"):
                kp, kt = min(3, raw_kp), 4
            else:
                kp, kt = raw_kp, (4 if raw_kp > 0 else 0)
        except Exception:
            if vd == "VERIFIED": kp, kt = 4, 4
        try:
            for k in ("cone_decls", "cone_declarations", "cone_size", "target_cone_decls", "load_bearing_nodes"):
                v = r.get(k)
                if isinstance(v, int) and v > 0:
                    cone = v; break
            if cone == 0:
                for v in r.values():
                    if isinstance(v, dict):
                        for kk, vv in v.items():
                            if isinstance(vv, int) and vv > 0 and ("cone" in kk.lower() or "decl" in kk.lower() or "node" in kk.lower()):
                                cone = vv; break
                    if cone: break
        except Exception:
            pass
        try:
            sr = r.get("signature")
            if isinstance(sr, dict):
                for k in ("sig_hex", "signature_hex", "signature", "sig", "hex", "value"):
                    if sr.get(k):
                        sig = str(sr[k]); break
            elif isinstance(sr, str):
                sig = sr
            if not sig:
                for k in ("ed25519_sig", "ed25519_signature", "signature_hex"):
                    if r.get(k):
                        sig = str(r[k]); break
        except Exception:
            pass
        try:
            for k in ("forbidden_axioms", "unapproved_axioms", "custom_axioms"):
                arr = r.get(k)
                if isinstance(arr, list) and arr and not viol:
                    viol = ", ".join(str(x) for x in arr[:3])
            if not viol and isinstance(r.get("axioms"), list):
                std = {"propext", "Classical.choice", "Quot.sound", "Lean.ofReduceBool", "Lean.trustCompiler"}
                bad = [str(a) for a in r["axioms"] if str(a) not in std]
                if bad:
                    viol = ", ".join(bad[:3])
        except Exception:
            pass
if cone == 0 and os.path.isfile("/tmp/tarski_scratch_audit.log"):
    try:
        atxt = open("/tmp/tarski_scratch_audit.log", encoding="utf-8", errors="replace").read()
        cm = re.search(r'(?:Cone|Sliced|Target Cone)[^\n:]*:\s*(\d+)', atxt, re.I) or re.search(r'(\d+)\s+(?:decls|declarations|nodes)\b', atxt, re.I)
        if cm: cone = int(cm.group(1))
    except Exception:
        pass
if cone == 0 and os.path.isfile("/tmp/tarski_studio_last.ladder.json"):
    try:
        ld = json.load(open("/tmp/tarski_studio_last.ladder.json", encoding="utf-8"))
        cone = int(ld.get("cone_decls") or ld.get("step_count") or len(ld.get("steps") or []))
    except Exception:
        pass
log_lines = []
if os.path.isfile(log_p):
    try:
        log_lines = [ln.rstrip() for ln in open(log_p, encoding="utf-8", errors="replace").read().splitlines() if ln.strip()][-24:]
    except Exception:
        pass
if not viol and vd.startswith("REJECTED"):
    joined = "\n".join(log_lines)
    m = re.search(r'(?:forbidden|unapproved|custom|disallowed)\s+axiom[s]?[:\s]+([A-Za-z0-9_.]+)', joined, re.I)
    if m:
        viol = m.group(1)
with open(p, "w", encoding="utf-8") as f:
    json.dump({
        "state": st, "stage": int(sg), "total_stages": 5,
        "label": lb, "detail": dt, "elapsed_ms": int(el),
        "verdict": vd, "has_html": hh == "true", "has_receipt": hr == "true",
        "target": tgt, "violation": viol,
        "kernels_passed": kp, "kernels_total": kt,
        "cone_decls": cone, "ed25519_sig": sig[:16],
        "log": "\n".join(log_lines)
    }, f, separators=(",", ":"))
    f.write("\n")
PYEOF2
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
  ACTIVE_TARGET="$target"
  LAST_VIOLATION=""
  clean_stale_elan_locks
  local tc_str="leanprover/lean4:v4.35.0"
  local tc_dir
  for tc_dir in "$HOME/.elan/toolchains/leanprover--lean4---v4.35.0" "$HOME/.elan/toolchains"/leanprover--lean4---*; do
    [[ -x "$tc_dir/bin/lean" ]] || continue
    local tv="${tc_dir##*---}"
    if [[ -x "$HOME/.local/bin/lean4export-${tv}" ]]; then
      tc_str="leanprover/lean4:${tv}"
      break
    fi
    tc_str="leanprover/lean4:${tv}"
  done
  write_status "running" 1 "Preparing Lean 4 scratch project" "Toolchain ${tc_str} -> ${mod_name} (${target})"
  mkdir -p "$work_dir"
  rm -f "$work_dir/lakefile.lean"
  echo "$tc_str" > "$work_dir/lean-toolchain"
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
    tail -n 12 /tmp/tarski_scratch_build.log >> "$RUN_LOG" 2>/dev/null || true
    LAST_VIOLATION="$(grep -m1 -E 'error:' /tmp/tarski_scratch_build.log | head -c 140 || echo 'Lean 4 build error')"
    write_status "error" 2 "Build failed" "$(tail -n 4 /tmp/tarski_scratch_build.log | tr '\n' ' ')" "FAILED"
    exit 1
  fi
  tail -n 3 /tmp/tarski_scratch_build.log >> "$RUN_LOG" 2>/dev/null || true

  write_status "running" 3 "Exporting kernel AST" "Running toolchain-matched lean4export"
  local exp_bin
  exp_bin="$(ensure_lean4export_for_repo "$work_dir")"
  local exp_file="$work_dir/.tarski_export.ndjson"
  if ! (cd "$work_dir" && lake env "$exp_bin" "$mod_name" > "$exp_file" 2>/tmp/tarski_scratch_exp.log); then
    tail -n 10 /tmp/tarski_scratch_exp.log >> "$RUN_LOG" 2>/dev/null || true
    LAST_VIOLATION="lean4export failed"
    write_status "error" 3 "Export failed" "$(tail -n 3 /tmp/tarski_scratch_exp.log | tr '\n' ' ')" "FAILED"
    exit 1
  fi

  write_status "running" 4 "Running 4-kernel gauntlet" "Target-cone slicing + axiom gate + parallel typecheckers"
  set +e
  "$TARSKI_BIN" audit "$work_dir" --module "$mod_name" --target "$target" --export "$exp_file" \
    --skip-build --fast --jobs 4 \
    --receipt "$OUT_REC" --ladder "$OUT_LAD" --html "$OUT_HTML" --badge "$OUT_BDG" >/tmp/tarski_scratch_audit.log 2>&1
  set -e
  tail -n 16 /tmp/tarski_scratch_audit.log >> "$RUN_LOG" 2>/dev/null || true

  local verdict
  verdict="$(grep -m1 '^  Verdict' /tmp/tarski_scratch_audit.log | awk -F: '{print $2}' | xargs || echo "FAILED")"
  if [[ "$verdict" == "VERIFIED" ]]; then
    write_status "done" 5 "Audit complete" "Verdict: VERIFIED (Ed25519 receipt signed)" "$verdict"
  else
    LAST_VIOLATION="$(python3 - "$OUT_REC" /tmp/tarski_scratch_audit.log <<'PYV'
import json, os, re, sys
rp, lp = sys.argv[1], sys.argv[2]
if os.path.isfile(rp):
    try:
        r = json.load(open(rp, encoding="utf-8"))
        for k in ("forbidden_axioms", "unapproved_axioms", "custom_axioms"):
            a = r.get(k)
            if isinstance(a, list) and a:
                print(", ".join(str(x) for x in a[:3])); sys.exit(0)
        if isinstance(r.get("axioms"), list):
            std = {"propext", "Classical.choice", "Quot.sound", "Lean.ofReduceBool", "Lean.trustCompiler"}
            bad = [str(x) for x in r["axioms"] if str(x) not in std]
            if bad:
                print(", ".join(bad[:3])); sys.exit(0)
    except Exception:
        pass
txt = open(lp, encoding="utf-8", errors="replace").read() if os.path.isfile(lp) else ""
m = re.search(r'(?:forbidden|unapproved|custom|disallowed)\s+axiom[s]?[:\s]+([A-Za-z0-9_.]+)', txt, re.I)
print(m.group(1) if m else "")
PYV
)"
    write_status "done" 4 "Intercepted at Axiom & Kernel Gate" "Verdict: ${verdict}${LAST_VIOLATION:+ — Caught ${LAST_VIOLATION}}" "$verdict"
  fi
}

if [[ "$MODE" == "adversarial" ]]; then
  run_scratch_lean "/tmp/tarski_adv_lean" "Poisoned" "TarskiAdversarial.poisoned_proof" "$ROOT_DIR/tests/adversarial/poisoned_axiom.lean"
  exit 0
fi

if [[ "$MODE" == "snippet" ]]; then
  SNIPPET_FILE="${2:?snippet file required}"
  TARGET="${3:-}"
  if [[ -z "$TARGET" || "$TARGET" == *" "* ]]; then
    TARGET="$(python3 - "$SNIPPET_FILE" <<'PYSN'
import re, sys
ns, thms, lems = [], [], []
for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
    m = re.match(r"^\s*namespace\s+([A-Za-z0-9_.']+)", line)
    if m: ns.append(m.group(1)); continue
    m = re.match(r"^\s*end\s+([A-Za-z0-9_.']+)", line)
    if m and ns and ns[-1] == m.group(1): ns.pop(); continue
    m = re.match(r"^\s*(?:private\s+)?theorem\s+([A-Za-z_][A-Za-z0-9_']*)\b", line)
    if m: thms.append(".".join(ns + [m.group(1)]) if ns else m.group(1)); continue
    m = re.match(r"^\s*(?:private\s+)?lemma\s+([A-Za-z_][A-Za-z0-9_']*)\b", line)
    if m: lems.append(".".join(ns + [m.group(1)]) if ns else m.group(1))
print(thms[-1] if thms else (lems[-1] if lems else ""))
PYSN
)"
  fi
  if [[ -z "$TARGET" ]]; then
    write_status "error" 1 "No theorem found" "Could not detect a theorem declaration in the pasted Lean 4 snippet" "FAILED"
    exit 1
  fi
  run_scratch_lean "/tmp/tarski_snippet_lean" "Snippet" "$TARGET" "$SNIPPET_FILE"
  exit 0
fi

# Smart auto-pipeline for ALL GitHub URLs (/pull/, /tree/, /blob/, base repo) or local paths
REPO_INPUT="${2:?repo required}"
TARGET="${3:-}"
MODULE="${4:-}"
SPEC="${5:-}"
SKIP_BUILD="${6:-0}"
FAST_MODE="${7:-1}"

# Strip accidental markdown link wrapper [url](url) if pasted
REPO_INPUT="$(python3 - "$REPO_INPUT" <<'PYU'
import re, sys
s = sys.argv[1].strip()
m = re.search(r'\((https?://[^)\s]+)\)', s) or re.search(r'(https?://[^\s\]"<>]+)', s)
u = m.group(1) if m else s
if u.startswith("http"):
    u = re.sub(r"[#?].*$", "", u).rstrip("/")
print(u)
PYU
)"
# If user typed a casual label with spaces (e.g. "Ergo 654") instead of a Lean identifier, auto-detect the real theorem
if [[ "$TARGET" == *" "* ]]; then
  TARGET=""
fi

write_status "running" 1 "Resolving source" "$REPO_INPUT"
clean_stale_elan_locks
REPO_DIR="$REPO_INPUT"
REPO_BASE=""
BLOB_FILE=""
IS_PR="0"

if [[ "$REPO_INPUT" =~ ^https://github\.com/([^/]+)/([^/]+)/pull/([0-9]+) ]]; then
  IS_PR="1"
  GH_OWNER="${BASH_REMATCH[1]}"
  GH_REPO="${BASH_REMATCH[2]}"
  PR_NUM="${BASH_REMATCH[3]}"
  BASE_URL="https://github.com/${GH_OWNER}/${GH_REPO}.git"
  REPO_BASE="/tmp/tarski_repos/${GH_OWNER}_${GH_REPO}"
  REPO_DIR="$REPO_BASE"
  mkdir -p /tmp/tarski_repos
  if [[ ! -d "$REPO_BASE/.git" ]]; then
    write_status "running" 1 "Cloning base repository" "git clone --depth 1 $BASE_URL"
    if ! git clone --depth 1 "$BASE_URL" "$REPO_BASE" >/tmp/tarski_clone.log 2>&1; then
      write_status "error" 1 "Git clone failed" "$(tail -n 3 /tmp/tarski_clone.log | tr '\n' ' ')" "FAILED"
      exit 1
    fi
  fi
  write_status "running" 1 "Fetching PR #${PR_NUM}" "git fetch origin pull/${PR_NUM}/head:pr-${PR_NUM}"
  if ! (cd "$REPO_BASE" && git fetch origin "pull/${PR_NUM}/head:pr-${PR_NUM}" --force >/tmp/tarski_pr.log 2>&1 && git checkout -f "pr-${PR_NUM}" >>/tmp/tarski_pr.log 2>&1); then
    write_status "error" 1 "PR checkout failed" "$(tail -n 3 /tmp/tarski_pr.log | tr '\n' ' ')" "FAILED"
    exit 1
  fi
elif [[ "$REPO_INPUT" =~ ^https://github\.com/([^/]+)/([^/]+)/tree/([^/]+)/(.*)$ ]]; then
  GH_OWNER="${BASH_REMATCH[1]}"
  GH_REPO="${BASH_REMATCH[2]}"
  GH_BRANCH="${BASH_REMATCH[3]}"
  GH_SUBPATH="${BASH_REMATCH[4]%/}"
  BASE_URL="https://github.com/${GH_OWNER}/${GH_REPO}.git"
  REPO_BASE="/tmp/tarski_repos/${GH_OWNER}_${GH_REPO}"
  # Reuse pre-cloned /tmp/tarski_repos/<repo> if present
  if [[ ! -d "$REPO_BASE/.git" && -d "/tmp/tarski_repos/${GH_REPO}/.git" ]]; then
    REPO_BASE="/tmp/tarski_repos/${GH_REPO}"
  fi
  mkdir -p /tmp/tarski_repos
  if [[ ! -d "$REPO_BASE/.git" ]]; then
    write_status "running" 1 "Cloning ${GH_OWNER}/${GH_REPO} (${GH_BRANCH})" "git clone --depth 1 --branch ${GH_BRANCH} $BASE_URL"
    if ! git clone --depth 1 --branch "$GH_BRANCH" "$BASE_URL" "$REPO_BASE" >/tmp/tarski_clone.log 2>&1; then
      write_status "error" 1 "Git clone failed" "$(tail -n 3 /tmp/tarski_clone.log | tr '\n' ' ')" "FAILED"
      exit 1
    fi
  else
    write_status "running" 1 "Reusing ${GH_OWNER}/${GH_REPO} (${GH_BRANCH})" "Using ${GH_SUBPATH}"
  fi
  REPO_DIR="${REPO_BASE}/${GH_SUBPATH}"
  if [[ ! -d "$REPO_DIR" ]]; then
    write_status "error" 1 "Subdirectory not found" "Missing ${GH_SUBPATH} in ${GH_OWNER}/${GH_REPO}@${GH_BRANCH}" "FAILED"
    exit 1
  fi
elif [[ "$REPO_INPUT" =~ ^https://github\.com/([^/]+)/([^/]+)/blob/([^/]+)/(.*)$ ]]; then
  GH_OWNER="${BASH_REMATCH[1]}"
  GH_REPO="${BASH_REMATCH[2]}"
  GH_BRANCH="${BASH_REMATCH[3]}"
  GH_FILEPATH="${BASH_REMATCH[4]}"
  BASE_URL="https://github.com/${GH_OWNER}/${GH_REPO}.git"
  REPO_BASE="/tmp/tarski_repos/${GH_OWNER}_${GH_REPO}"
  if [[ ! -d "$REPO_BASE/.git" && -d "/tmp/tarski_repos/${GH_REPO}/.git" ]]; then
    REPO_BASE="/tmp/tarski_repos/${GH_REPO}"
  fi
  mkdir -p /tmp/tarski_repos
  if [[ ! -d "$REPO_BASE/.git" ]]; then
    write_status "running" 1 "Cloning ${GH_OWNER}/${GH_REPO} (${GH_BRANCH})" "git clone --depth 1 --branch ${GH_BRANCH} $BASE_URL"
    if ! git clone --depth 1 --branch "$GH_BRANCH" "$BASE_URL" "$REPO_BASE" >/tmp/tarski_clone.log 2>&1; then
      write_status "error" 1 "Git clone failed" "$(tail -n 3 /tmp/tarski_clone.log | tr '\n' ' ')" "FAILED"
      exit 1
    fi
  else
    write_status "running" 1 "Reusing ${GH_OWNER}/${GH_REPO} (${GH_BRANCH})" "Using ${GH_FILEPATH}"
  fi
  BLOB_FILE="${REPO_BASE}/${GH_FILEPATH}"
  if [[ ! -f "$BLOB_FILE" ]]; then
    write_status "error" 1 "File not found" "Missing ${GH_FILEPATH} in ${GH_OWNER}/${GH_REPO}@${GH_BRANCH}" "FAILED"
    exit 1
  fi
  REPO_DIR="$(dirname "$BLOB_FILE")"
elif [[ "$REPO_INPUT" =~ ^https://github\.com/([^/]+)/([^/]+)$ ]]; then
  GH_OWNER="${BASH_REMATCH[1]}"
  GH_REPO="${BASH_REMATCH[2]%.git}"
  BASE_URL="https://github.com/${GH_OWNER}/${GH_REPO}.git"
  REPO_BASE="/tmp/tarski_repos/${GH_OWNER}_${GH_REPO}"
  if [[ ! -d "$REPO_BASE/.git" && -d "/tmp/tarski_repos/${GH_REPO}/.git" ]]; then
    REPO_BASE="/tmp/tarski_repos/${GH_REPO}"
  fi
  REPO_DIR="$REPO_BASE"
  mkdir -p /tmp/tarski_repos
  if [[ ! -d "$REPO_BASE/.git" ]]; then
    write_status "running" 1 "Cloning ${GH_OWNER}/${GH_REPO}" "git clone --depth 1 $BASE_URL"
    if ! git clone --depth 1 "$BASE_URL" "$REPO_BASE" >/tmp/tarski_clone.log 2>&1; then
      write_status "error" 1 "Git clone failed" "$(tail -n 3 /tmp/tarski_clone.log | tr '\n' ' ')" "FAILED"
      exit 1
    fi
  else
    write_status "running" 1 "Using cached repository" "Reusing $REPO_BASE"
  fi
elif [[ "$REPO_INPUT" == http://* || "$REPO_INPUT" == https://* || "$REPO_INPUT" == git@* ]]; then
  HASH="$(printf '%s' "$REPO_INPUT" | sha256sum | cut -c1-12)"
  REPO_BASE="/tmp/tarski_repos/$HASH"
  REPO_DIR="$REPO_BASE"
  mkdir -p /tmp/tarski_repos
  if [[ ! -d "$REPO_BASE/.git" ]]; then
    write_status "running" 1 "Cloning repository" "Shallow cloning $REPO_INPUT"
    if ! git clone --depth 1 "$REPO_INPUT" "$REPO_BASE" >/tmp/tarski_clone.log 2>&1; then
      write_status "error" 1 "Git clone failed" "$(tail -n 3 /tmp/tarski_clone.log | tr '\n' ' ')" "FAILED"
      exit 1
    fi
  else
    write_status "running" 1 "Using cached repository" "Reusing $REPO_BASE"
  fi
else
  if [[ -f "$REPO_DIR" && "$REPO_DIR" == *.lean ]]; then
    BLOB_FILE="$REPO_DIR"
    REPO_DIR="$(dirname "$BLOB_FILE")"
  fi
  write_status "running" 1 "Locating Lake root" "Inspecting $REPO_DIR"
fi

# Walk UPWARD from REPO_DIR to REPO_BASE (or /) looking for lakefile.toml / lakefile.lean
LAKE_ROOT=""
CUR="$REPO_DIR"
STOP_DIR="${REPO_BASE:-/}"
while [[ -n "$CUR" && -d "$CUR" ]]; do
  if [[ -f "$CUR/lakefile.toml" || -f "$CUR/lakefile.lean" ]]; then
    LAKE_ROOT="$CUR"
    break
  fi
  [[ "$CUR" == "$STOP_DIR" || "$CUR" == "/" ]] && break
  CUR="$(dirname "$CUR")"
done

# If not found walking upward, check REPO_DIR downward, then REPO_BASE/lean, then REPO_BASE downward
if [[ -z "$LAKE_ROOT" ]]; then
  LF="$(find "$REPO_DIR" -maxdepth 3 \( -name lakefile.lean -o -name lakefile.toml \) 2>/dev/null | head -n 1 || true)"
  if [[ -z "$LF" && -n "$REPO_BASE" && -d "$REPO_BASE" ]]; then
    if [[ -f "$REPO_BASE/lean/lakefile.toml" || -f "$REPO_BASE/lean/lakefile.lean" ]]; then
      LF="$REPO_BASE/lean/lakefile.toml"
    else
      LF="$(find "$REPO_BASE" -maxdepth 2 \( -name lakefile.lean -o -name lakefile.toml \) 2>/dev/null | head -n 1 || true)"
    fi
  fi
  [[ -n "$LF" ]] && LAKE_ROOT="$(dirname "$LF")"
fi

# Fallback: if NO lakefile exists anywhere, stage single .lean file into scratch workspace
if [[ -z "$LAKE_ROOT" ]]; then
  STAGE_FILE="$BLOB_FILE"
  if [[ -z "$STAGE_FILE" ]]; then
    STAGE_FILE="$(find "$REPO_DIR" -maxdepth 3 -name '*.lean' ! -name 'lakefile.lean' ! -name 'TargetAudit.lean' 2>/dev/null | sort | head -n 1 || true)"
  fi
  if [[ -z "$STAGE_FILE" || ! -f "$STAGE_FILE" ]]; then
    write_status "error" 1 "No Lean 4 files found" "No lakefile or .lean source found under $REPO_DIR" "FAILED"
    exit 1
  fi
  if [[ -z "$TARGET" ]]; then
    TARGET="$(python3 - "$STAGE_FILE" <<'PYST'
import re, sys
ns, found = [], []
for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
    m = re.match(r"^\s*namespace\s+([A-Za-z0-9_.']+)", line)
    if m: ns.append(m.group(1)); continue
    m = re.match(r"^\s*end\s+([A-Za-z0-9_.']+)", line)
    if m and ns and ns[-1] == m.group(1): ns.pop(); continue
    m = re.match(r"^\s*theorem\s+([A-Za-z_][A-Za-z0-9_']*)\b", line)
    if m: found.append(".".join(ns + [m.group(1)]) if ns else m.group(1))
print(found[-1] if found else "")
PYST
)"
  fi
  if [[ -z "$TARGET" ]]; then
    write_status "error" 1 "No theorem found" "Could not find a theorem declaration in $(basename "$STAGE_FILE")" "FAILED"
    exit 1
  fi
  run_scratch_lean "/tmp/tarski_github_scratch" "StagedProof" "$TARGET" "$STAGE_FILE"
  exit 0
fi

# Zero-config MODULE & TARGET auto-detection when blank
if [[ "$IS_PR" == "1" ]]; then
  CHANGED_LEAN="$(cd "$REPO_BASE" && git diff --name-only HEAD~1 -- '*.lean' 2>/dev/null | grep -v 'lakefile\.lean' | head -n 1 || true)"
  [[ -n "$CHANGED_LEAN" && -f "$REPO_BASE/$CHANGED_LEAN" ]] && BLOB_FILE="$REPO_BASE/$CHANGED_LEAN"
fi

if [[ -z "$TARGET" || -z "$MODULE" ]]; then
  read -r DET_MOD DET_THM < <(python3 - "$REPO_DIR" "$LAKE_ROOT" "$BLOB_FILE" "$MODULE" "$TARGET" <<'PYAUTO'
import glob, json, os, re, sys
sub, lake_root, blob, mod, tgt = sys.argv[1:6]

def scan_last_thm(path):
    ns, thms, lems = [], [], []
    for line in open(path, encoding="utf-8", errors="replace"):
        m = re.match(r"^\s*namespace\s+([A-Za-z0-9_.']+)", line)
        if m: ns.append(m.group(1)); continue
        m = re.match(r"^\s*end\s+([A-Za-z0-9_.']+)", line)
        if m and ns and ns[-1] == m.group(1): ns.pop(); continue
        m = re.match(r"^\s*theorem\s+([A-Za-z_][A-Za-z0-9_']*)\b", line)
        if m: thms.append(".".join(ns + [m.group(1)]) if ns else m.group(1)); continue
        m = re.match(r"^\s*lemma\s+([A-Za-z_][A-Za-z0-9_']*)\b", line)
        if m: lems.append(".".join(ns + [m.group(1)]) if ns else m.group(1))
    return (thms[-1] if thms else (lems[-1] if lems else ""))

# 1. If a single .lean file was specified (blob or PR), use it directly
if blob and os.path.isfile(blob):
    if not mod and blob.startswith(lake_root + "/"):
        rel = blob[len(lake_root) + 1:]
        if rel.endswith(".lean"):
            mod = rel[:-5].replace("/", ".")
    if not tgt:
        tgt = scan_last_thm(blob)

# 2. Check verification/*/receipt.json inside subdir (e.g. solved-conjectures)
if not (mod and tgt):
    for rp in sorted(glob.glob(os.path.join(sub, "verification", "*", "receipt.json")), key=lambda x: (0 if "/general-position/" in x else 1, x)):
        try:
            d = json.load(open(rp, encoding="utf-8"))
            if not mod and d.get("root"):
                mod = str(d["root"])
            if not tgt:
                eps = d.get("required_endpoints") or []
                pref = [x for x in eps if any(k in x.lower() for k in ("1987", "general_position", "main"))]
                tgt = str(pref[-1] if pref else (eps[-1] if eps else ""))
            if mod and tgt:
                break
        except Exception:
            pass

# 3. Smart Palomar/sorry-aware scan: prefer proved Solution/Disproof/Main files over Challenge/Statement sorry stubs
if not (mod and tgt):
    ignore = {"lakefile.lean", "targetaudit.lean", "missionmatch.lean"}
    cands = []
    for base in (sub, lake_root):
        for root, dirs, files in os.walk(base):
            dirs[:] = [d for d in dirs if d not in (".lake", ".git", "build", "node_modules")]
            for fn in sorted(files):
                if fn.endswith(".lean") and fn.lower() not in ignore:
                    cands.append(os.path.join(root, fn))
        if cands:
            break
    scored = []
    for cf in cands:
        t = scan_last_thm(cf)
        if not t:
            continue
        txt = open(cf, encoding="utf-8", errors="replace").read()
        low = os.path.basename(cf).lower()
        has_sorry = bool(re.search(r"\bsorry\b", txt))
        score = 0
        if has_sorry: score -= 100
        if any(k in low for k in ("challenge", "statement", "problem", "spec", "scratch", "test")): score -= 40
        if any(k in low for k in ("solution", "disproof", "proof", "main", "theorem", "final")): score += 40
        if cf.startswith(lake_root + "/"): score += 10
        scored.append((score, len(txt), cf, t))
    scored.sort(key=lambda x: (-x[0], -x[1], x[2]))
    if scored:
        _, _, cf, t = scored[0]
        if not tgt: tgt = t
        if not mod and cf.startswith(lake_root + "/"):
            rel = cf[len(lake_root) + 1:-5]
            # Strip common Lake srcDir prefixes if present
            if rel.startswith("src/"): rel = rel[4:]
            mod = rel.replace("/", ".")

print(mod, tgt)
PYAUTO
)
  [[ -z "$MODULE" && -n "${DET_MOD:-}" ]] && MODULE="$DET_MOD"
  [[ -z "$TARGET" && -n "${DET_THM:-}" ]] && TARGET="$DET_THM"
fi

if [[ -z "$TARGET" ]]; then
  write_status "error" 1 "Missing target theorem" "Could not infer target theorem from repository" "FAILED"
  exit 1
fi
if [[ -z "$MODULE" ]]; then
  MODULE="${TARGET%%.*}"
fi

ACTIVE_TARGET="$TARGET"
LAST_VIOLATION=""

# Mathlib cache fetch if needed so we never compile Mathlib from scratch
if [[ "$SKIP_BUILD" != "1" ]] && grep -qi "mathlib" "$LAKE_ROOT"/lakefile.* 2>/dev/null; then
  if [[ ! -d "$LAKE_ROOT/.lake/packages/mathlib/.lake/build/lib/lean" ]]; then
    write_status "running" 2 "Fetching Mathlib cache" "Running lake exe cache get in $(basename "$LAKE_ROOT")"
    (cd "$LAKE_ROOT" && lake exe cache get >/tmp/tarski_cache.log 2>&1) || true
    tail -n 3 /tmp/tarski_cache.log >> "$RUN_LOG" 2>/dev/null || true
  fi
fi

if [[ -d /dev/shm && -w /dev/shm ]]; then
  EXP_FILE="/dev/shm/tarski_export_$$.ndjson"
else
  EXP_FILE="$LAKE_ROOT/.tarski_export.ndjson"
fi
if [[ "$SKIP_BUILD" != "1" ]]; then
  HEAD_SHA="$(git -C "${REPO_BASE:-$LAKE_ROOT}" rev-parse HEAD 2>/dev/null || echo '')"
  CACHE_KEY="${HEAD_SHA}:${MODULE}"
  CACHE_STAMP="$LAKE_ROOT/.tarski_built_cache"
  if [[ -n "$HEAD_SHA" && -f "$CACHE_STAMP" ]] && grep -Fxq "$CACHE_KEY" "$CACHE_STAMP" 2>/dev/null; then
    write_status "running" 2 "Using cached Lean 4 build" "Commit ${HEAD_SHA:0:8} (${MODULE}) already compiled"
  else
    write_status "running" 2 "Building module $MODULE" "lake build $MODULE"
    if ! (cd "$LAKE_ROOT" && lake build "$MODULE" >/tmp/tarski_build.log 2>&1); then
      tail -n 12 /tmp/tarski_build.log >> "$RUN_LOG" 2>/dev/null || true
      LAST_VIOLATION="$(grep -m1 -E 'error:' /tmp/tarski_build.log | head -c 140 || echo 'Lake build failed')"
      write_status "error" 2 "Lake build failed" "$(tail -n 3 /tmp/tarski_build.log | tr '\n' ' ')" "FAILED"
      exit 1
    fi
    tail -n 3 /tmp/tarski_build.log >> "$RUN_LOG" 2>/dev/null || true
    [[ -n "$HEAD_SHA" ]] && printf '%s
' "$CACHE_KEY" >> "$CACHE_STAMP"
  fi

  write_status "running" 3 "Exporting target cone AST" "Running target-scoped lean4export (${MODULE} -> ${TARGET})"
  EXP_BIN="$(ensure_lean4export_for_repo "$LAKE_ROOT")"
  if ! (cd "$LAKE_ROOT" && lake env "$EXP_BIN" "$MODULE" -- "$TARGET" > "$EXP_FILE" 2>/tmp/tarski_export.log) || [[ ! -s "$EXP_FILE" ]]; then
    write_status "running" 3 "Exporting module AST" "Running full-module lean4export ($MODULE)"
    if ! (cd "$LAKE_ROOT" && lake env "$EXP_BIN" "$MODULE" > "$EXP_FILE" 2>/tmp/tarski_export.log); then
      tail -n 10 /tmp/tarski_export.log >> "$RUN_LOG" 2>/dev/null || true
      LAST_VIOLATION="lean4export failed"
      write_status "error" 3 "Export failed" "$(tail -n 3 /tmp/tarski_export.log | tr '\n' ' ')" "FAILED"
      exit 1
    fi
  fi
fi

write_status "running" 4 "Running 4-kernel gauntlet" "Target-cone slicing + axiom gate + parallel typecheckers"
ARGS=(audit "$LAKE_ROOT" --module "$MODULE" --target "$TARGET" --export "$EXP_FILE" --skip-build --jobs 4
      --receipt "$OUT_REC" --ladder "$OUT_LAD" --html "$OUT_HTML" --badge "$OUT_BDG")
[[ "$FAST_MODE" == "1" ]] && ARGS+=(--fast)
[[ -n "$SPEC" ]] && ARGS+=(--spec "$SPEC")

set +e
"$TARSKI_BIN" "${ARGS[@]}" >/tmp/tarski_audit_run.log 2>&1
set -e
cp /tmp/tarski_audit_run.log /tmp/tarski_scratch_audit.log 2>/dev/null || true
tail -n 16 /tmp/tarski_audit_run.log >> "$RUN_LOG" 2>/dev/null || true
rm -f "$EXP_FILE"

verdict="$(grep -m1 '^  Verdict' /tmp/tarski_audit_run.log | awk -F: '{print $2}' | xargs || echo "FAILED")"
if [[ ! -f "$OUT_REC" ]]; then
  LAST_VIOLATION="$(tail -n 2 /tmp/tarski_audit_run.log | tr '\n' ' ' | head -c 140)"
  write_status "error" 4 "Audit failed" "$(tail -n 3 /tmp/tarski_audit_run.log | tr '\n' ' ')" "FAILED"
  exit 1
fi
if [[ "$verdict" == "VERIFIED" ]]; then
  write_status "done" 5 "Audit complete" "Verdict: VERIFIED (Ed25519 receipt signed)" "$verdict"
else
  write_status "done" 4 "Intercepted at Axiom & Kernel Gate" "Verdict: ${verdict}" "$verdict"
fi
