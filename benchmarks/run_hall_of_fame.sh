#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
HOF_LEAN="$ROOT_DIR/benchmarks/hall_of_fame_lean"
HOF_SPEC="$ROOT_DIR/benchmarks/hall_of_fame.json"
ART_BASE="$ROOT_DIR/benchmarks/artifacts/hof"
EXP_CACHE="/tmp/tarski_hof_exports"
RESULTS_JSON="$ROOT_DIR/benchmarks/hall_of_fame_results.json"
BENCH_MD="$ROOT_DIR/BENCHMARKS.md"
TARSKI_BIN="$ROOT_DIR/tarski"

mkdir -p "$ART_BASE" "$EXP_CACHE"

EXP_BIN="lean4export"
if [[ -f "$HOF_LEAN/lean-toolchain" ]]; then
  TC_VER="$(sed -E 's/.*://;s/[[:space:]]+//g' "$HOF_LEAN/lean-toolchain")"
  if [[ -x "$HOME/.local/bin/lean4export-${TC_VER}" ]]; then
    EXP_BIN="$HOME/.local/bin/lean4export-${TC_VER}"
  fi
fi

python3 - "$TARSKI_BIN" "$HOF_LEAN" "$EXP_BIN" "$EXP_CACHE" "$HOF_SPEC" "$ART_BASE" "$RESULTS_JSON" "$BENCH_MD" <<'PYEOF'
import datetime, json, platform, re, subprocess, sys
from pathlib import Path

tarski_bin, hof_lean, exp_bin, exp_cache, spec_path, art_base, results_json, bench_md = sys.argv[1:9]
spec = json.loads(Path(spec_path).read_text(encoding="utf-8"))
art_base_p = Path(art_base)
exp_cache_p = Path(exp_cache)

prev_by_slug = {}
if Path(results_json).exists():
    try:
        for it in json.loads(Path(results_json).read_text(encoding="utf-8", errors="replace")).get("items", []):
            prev_by_slug[it["slug"]] = it
    except Exception:
        pass

def find_sig(obj):
    if isinstance(obj, dict):
        for k in ("signature_hex", "signature", "ed25519_signature", "sig"):
            v = obj.get(k)
            if isinstance(v, str) and len(v) >= 16:
                return v[:16]
        for v in obj.values():
            r = find_sig(v)
            if r:
                return r
    return ""

def save_outputs(items):
    verified_count = sum(1 for x in items if x["verdict"] == "VERIFIED")
    now_utc = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    payload = {
        "suite": spec["suite"],
        "generated_at": now_utc,
        "host": f"{platform.system()} {platform.release()} {platform.machine()}",
        "total": len(spec["targets"]),
        "verified": verified_count,
        "items": items,
    }
    Path(results_json).write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    lines = [
        "# TARSKI v1.3.0 Hall of Fame Benchmarks (25 Landmark Theorems)",
        "",
        f"- **Generated:** {now_utc}",
        f"- **Host:** `{payload['host']}`",
        f"- **Score:** **{verified_count}/{len(spec['targets'])} VERIFIED**",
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

items = []
for entry in spec["targets"]:
    slug = entry["slug"]
    mod = entry["module"]
    target = entry["target"]
    out_dir = art_base_p / slug
    out_dir.mkdir(parents=True, exist_ok=True)
    rec = out_dir / "tarski.receipt.json"
    lad = out_dir / "tarski.ladder.json"
    htm = out_dir / "tarski_report.html"
    bdg = out_dir / "tarski_badge.svg"

    # Resume: reuse already-verified receipt + HTML report immediately
    if rec.exists() and htm.exists() and slug in prev_by_slug and prev_by_slug[slug].get("verdict") == "VERIFIED":
        cached = dict(prev_by_slug[slug])
        cached["rank"] = entry["rank"]
        cached["title"] = entry["title"]
        cached["author"] = entry.get("author", "")
        cached["module"] = mod
        if not cached.get("ed25519_sig_prefix"):
            cached["ed25519_sig_prefix"] = find_sig(json.loads(rec.read_text(encoding="utf-8", errors="replace")))
        items.append(cached)
        print(f"[hof] [{entry['rank']}/25] Reused verified: {entry['title']}")
        save_outputs(items)
        continue

    exp_file = exp_cache_p / (re.sub(r"[^A-Za-z0-9_]+", "_", mod) + ".ndjson")
    print(f"[hof] [{entry['rank']}/25] Exporting {mod}...")
    with exp_file.open("wb") as ef:
        subprocess.run(["lake", "env", exp_bin, mod], cwd=hof_lean, stdout=ef, check=True)

    print(f"[hof] [{entry['rank']}/25] Auditing {entry['title']} ({target})...")
    t0 = datetime.datetime.now(datetime.timezone.utc)
    proc = subprocess.run(
        [
            tarski_bin, "audit", hof_lean,
            "--module", mod, "--target", target,
            "--export", str(exp_file),
            "--skip-build", "--fast", "--jobs", "1",
            "--receipt", str(rec), "--ladder", str(lad),
            "--html", str(htm), "--badge", str(bdg),
        ],
        capture_output=True, text=True, check=False,
    )
    wall_ms = int((datetime.datetime.now(datetime.timezone.utc) - t0).total_seconds() * 1000)
    if exp_file.exists():
        exp_file.unlink()

    out = proc.stdout + "\n" + proc.stderr
    verdict, cone_decls, cone_mb, k_pass, k_fail = "ERROR", 0, 0.0, 0, 0
    for line in out.splitlines():
        s = line.strip()
        if s.startswith("Verdict"):
            verdict = s.split(":", 1)[1].strip()
        elif s.startswith("Target Cone"):
            m = re.search(r"(\d+)\s+decls.*?\(([0-9.]+)\s+MB\)", s)
            if m:
                cone_decls, cone_mb = int(m.group(1)), float(m.group(2))
        elif s.startswith("Kernels"):
            m = re.search(r"(\d+)\s+passed\s*/\s*(\d+)\s+failed", s)
            if m:
                k_pass, k_fail = int(m.group(1)), int(m.group(2))

    sig_prefix = find_sig(json.loads(rec.read_text(encoding="utf-8", errors="replace"))) if rec.exists() else ""
    items.append({
        "rank": entry["rank"], "slug": slug, "title": entry["title"],
        "author": entry.get("author", ""), "target": target, "module": mod,
        "verdict": verdict, "cone_decls": cone_decls, "cone_mb": cone_mb,
        "kernels_passed": k_pass, "kernels_total": k_pass + k_fail,
        "wall_ms": wall_ms, "ed25519_sig_prefix": sig_prefix,
        "report_url": f"/artifacts/hof/{slug}/tarski_report.html" if htm.exists() else "",
        "receipt_url": f"/artifacts/hof/{slug}/tarski.receipt.json" if rec.exists() else "",
    })
    print(f"[hof] [{entry['rank']}/25] -> {verdict} ({k_pass}/{k_pass+k_fail} kernels, {wall_ms} ms)")
    save_outputs(items)

print(f"[hof] Done: {sum(1 for x in items if x['verdict']=='VERIFIED')}/{len(items)} VERIFIED")
PYEOF

cat "$BENCH_MD"
