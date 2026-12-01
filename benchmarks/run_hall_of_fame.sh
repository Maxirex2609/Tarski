\#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
HOF_LEAN="$ROOT_DIR/benchmarks/hall_of_fame_lean"
HOF_SPEC="$ROOT_DIR/benchmarks/hall_of_fame.json"
ART_BASE="$ROOT_DIR/benchmarks/artifacts/hof"
RESULTS_JSON="$ROOT_DIR/benchmarks/hall_of_fame_results.json"
BENCH_MD="$ROOT_DIR/BENCHMARKS.md"
MINC_LEAN="$HOME/minc27-proof/lean"
TARSKI_BIN="$ROOT_DIR/tarski"

if [[ ! -x "$TARSKI_BIN" ]]; then
  echo "error: $TARSKI_BIN not found; run make release first" >&2
  exit 1
fi

mkdir -p "$HOF_LEAN/.lake" "$ART_BASE"

# 1. Bootstrap lightweight HallOfFame Lean project reusing ~/minc27-proof/lean Mathlib v4.35.0 cache
if [[ -d "$MINC_LEAN/.lake/packages/mathlib" ]]; then
  cp "$MINC_LEAN/lean-toolchain" "$HOF_LEAN/lean-toolchain"
  cp "$MINC_LEAN/lake-manifest.json" "$HOF_LEAN/lake-manifest.json"
  ln -sfn "$MINC_LEAN/.lake/packages" "$HOF_LEAN/.lake/packages"
else
  echo "leanprover/lean4:v4.35.0" > "$HOF_LEAN/lean-toolchain"
fi

cat > "$HOF_LEAN/lakefile.toml" <<'EOF'
name = "hall_of_fame"
version = "0.1.0"
defaultTargets = ["HallOfFame"]

[[require]]
name = "mathlib"
scope = "leanprover-community"

[[lean_lib]]
name = "HallOfFame"
EOF

cat > "$HOF_LEAN/HallOfFame.lean" <<'EOF'
import Mathlib.Data.Nat.Prime.Infinite
import Mathlib.NumberTheory.Real.Irrational
import Mathlib.Data.Nat.Factors
import Mathlib.FieldTheory.Finite.Basic
import Mathlib.Logic.Function.Basic
import Mathlib.Analysis.Complex.Polynomial.Basic
import Mathlib.Geometry.Euclidean.Angle.Unoriented.RightAngle
import Mathlib.FieldTheory.Finite.Basic
import Mathlib.Data.Nat.Totient
import Mathlib.GroupTheory.Coset.Card
import Mathlib.NumberTheory.Wilson

-- Verification anchor confirming all 10 classical theorems resolve in scope
#check @Nat.exists_infinite_primes
#check @irrational_sqrt_two
#check @Nat.primeFactorsList_unique
#check @ZMod.pow_card_sub_one_eq_one
#check @Function.cantor_surjective
#check @Complex.exists_root
#check @EuclideanGeometry.dist_sq_eq_dist_sq_add_dist_sq_iff_angle_eq_pi_div_two
#check @Nat.ModEq.pow_totient
#check @Subgroup.card_subgroup_dvd_card
#check @ZMod.wilsons_lemma
EOF

echo "[hof] Building HallOfFame once (reusing Mathlib v4.35.0 cache)..."
(cd "$HOF_LEAN" && lake build HallOfFame)

EXPORT_FILE="$HOF_LEAN/.tarski_export.ndjson"
EXP_BIN="lean4export"
if [[ -f "$HOF_LEAN/lean-toolchain" ]]; then
  TC_VER="$(sed -E 's/.*://;s/[[:space:]]+//g' "$HOF_LEAN/lean-toolchain")"
  if [[ -x "$HOME/.local/bin/lean4export-${TC_VER}" ]]; then
    EXP_BIN="$HOME/.local/bin/lean4export-${TC_VER}"
  fi
fi

echo "[hof] Exporting HallOfFame once via $EXP_BIN..."
(cd "$HOF_LEAN" && lake env "$EXP_BIN" HallOfFame > "$EXPORT_FILE")
echo "[hof] Export size: $(du -h "$EXPORT_FILE" | awk '{print $1}')"

# 2. Audit all 10 classical theorems using the single shared export
python3 - "$TARSKI_BIN" "$HOF_LEAN" "$EXPORT_FILE" "$HOF_SPEC" "$ART_BASE" "$RESULTS_JSON" "$BENCH_MD" <<'PYEOF'
import datetime, json, platform, re, subprocess, sys
from pathlib import Path

tarski_bin, hof_lean, export_file, spec_path, art_base, results_json, bench_md = sys.argv[1:8]
spec = json.loads(Path(spec_path).read_text(encoding="utf-8"))
art_base_p = Path(art_base)

items = []
for entry in spec["targets"]:
    slug = entry["slug"]
    target = entry["target"]
    out_dir = art_base_p / slug
    out_dir.mkdir(parents=True, exist_ok=True)
    rec = out_dir / "tarski.receipt.json"
    lad = out_dir / "tarski.ladder.json"
    htm = out_dir / "tarski_report.html"
    bdg = out_dir / "tarski_badge.svg"

    print(f"[hof] Auditing [{entry['rank']}/10] {entry['title']} ({target})...")
    cmd = [
        tarski_bin, "audit", hof_lean,
        "--module", "HallOfFame",
        "--target", target,
        "--export", export_file,
        "--skip-build", "--fast", "--jobs", "4",
        "--receipt", str(rec),
        "--ladder", str(lad),
        "--html", str(htm),
        "--badge", str(bdg),
    ]
    t0 = datetime.datetime.now(datetime.timezone.utc)
    proc = subprocess.run(cmd, capture_output=True, text=True, check=False)
    wall_ms = int((datetime.datetime.now(datetime.timezone.utc) - t0).total_seconds() * 1000)

    out = proc.stdout + "\n" + proc.stderr
    verdict = "ERROR"
    cone_decls = 0
    cone_mb = 0.0
    k_pass = 0
    k_fail = 0
    for line in out.splitlines():
        s = line.strip()
        if s.startswith("Verdict"):
            verdict = s.split(":", 1)[1].strip()
        elif s.startswith("Target Cone"):
            m = re.search(r"(\d+)\s+decls.*?\(([0-9.]+)\s+MB\)", s)
            if m:
                cone_decls = int(m.group(1))
                cone_mb = float(m.group(2))
        elif s.startswith("Kernels"):
            m = re.search(r"(\d+)\s+passed\s*/\s*(\d+)\s+failed", s)
            if m:
                k_pass = int(m.group(1))
                k_fail = int(m.group(2))

    sig_prefix = ""
    if rec.exists():
        try:
            rj = json.loads(rec.read_text(encoding="utf-8"))
            sig = rj.get("signature") or rj.get("ed25519_signature") or ""
            if isinstance(sig, dict):
                sig = sig.get("signature_hex") or sig.get("sig") or ""
            sig_prefix = str(sig)[:16]
        except Exception:
            sig_prefix = ""

    items.append({
        "rank": entry["rank"],
        "slug": slug,
        "title": entry["title"],
        "author": entry.get("author", ""),
        "target": target,
        "module": "HallOfFame",
        "verdict": verdict,
        "cone_decls": cone_decls,
        "cone_mb": cone_mb,
        "kernels_passed": k_pass,
        "kernels_total": k_pass + k_fail,
        "wall_ms": wall_ms,
        "ed25519_sig_prefix": sig_prefix,
        "report_url": f"/artifacts/hof/{slug}/tarski_report.html" if htm.exists() else "",
        "receipt_url": f"/artifacts/hof/{slug}/tarski.receipt.json" if rec.exists() else "",
    })

verified_count = sum(1 for x in items if x["verdict"] == "VERIFIED")
now_utc = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
payload = {
    "suite": spec["suite"],
    "generated_at": now_utc,
    "host": f"{platform.system()} {platform.release()} {platform.machine()}",
    "total": len(items),
    "verified": verified_count,
    "items": items,
}
Path(results_json).write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")

lines = [
    "# TARSKI v1.3.0 Hall of Fame Benchmarks (10 Classical Theorems)",
    "",
    f"- **Generated:** {now_utc}",
    f"- **Host:** `{payload['host']}`",
    f"- **Score:** **{verified_count}/{len(items)} VERIFIED**",
    "",
    "| # | Theorem | Lean Identifier | Verdict | Kernels | Cone Decls | Wall Time | Ed25519 Sig |",
    "| --- | --- | --- | --- | --- | --- | --- | --- |",
]
for x in items:
    lines.append(
        f"| {x['rank']} | {x['title']} | `{x['target']}` | **{x['verdict']}** | "
        f"{x['kernels_passed']}/{x['kernels_total']} | {x['cone_decls']} ({x['cone_mb']:.2f} MB) | "
        f"{x['wall_ms']} ms | `{x['ed25519_sig_prefix']}` |"
    )
Path(bench_md).write_text("\n".join(lines) + "\n", encoding="utf-8")
print(f"[hof] Completed: {verified_count}/{len(items)} VERIFIED -> {results_json}")
PYEOF

cat "$BENCH_MD"