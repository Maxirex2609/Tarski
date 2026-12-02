#!/usr/bin/env python3
"""Live Left-to-Solve integrity tracker & batch auditor for TARSKI."""

import argparse
import datetime
import json
import os
import re
import shutil
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

LTS_API_URL = "https://lefttosolve.com/api/solved"


def slugify(text: str) -> str:
    s = re.sub(r"[^A-Za-z0-9_-]+", "_", text).strip("_")
    return s[:96] or "conjecture"


def resolve_lean4export(repo_path: Path) -> str:
    tc = repo_path / "lean-toolchain"
    if tc.exists():
        raw = tc.read_text(encoding="utf-8", errors="replace").strip()
        ver = raw.split(":")[-1].strip()
        cand = Path.home() / ".local" / "bin" / f"lean4export-{ver}"
        if cand.exists() and os.access(cand, os.X_OK):
            return str(cand)
    return "lean4export"


def load_feed_raw(feed_path: Path) -> dict:
    if not feed_path.exists():
        return {}
    try:
        return json.loads(feed_path.read_text(encoding="utf-8", errors="replace"))
    except Exception:
        return {}


def parse_receipt_meta(rec_path: Path) -> tuple[str, int, int, str]:
    verdict = "ERROR"
    k_pass = 0
    k_tot = 0
    sig_prefix = ""
    if not rec_path.exists():
        return verdict, k_pass, k_tot, sig_prefix
    try:
        rj = json.loads(rec_path.read_text(encoding="utf-8", errors="replace"))
        verdict = str(rj.get("verdict") or verdict)
        kernels = rj.get("kernels") or rj.get("gauntlet", {}).get("kernels") or []
        if isinstance(kernels, list):
            for k in kernels:
                st = str(k.get("status", "")).upper()
                if st == "PASS":
                    k_pass += 1
                    k_tot += 1
                elif st == "FAIL":
                    k_tot += 1

        def find_sig(obj):
            if isinstance(obj, dict):
                for key in ("signature_hex", "signature", "ed25519_signature", "sig"):
                    val = obj.get(key)
                    if isinstance(val, str) and len(val) >= 16:
                        return val[:16]
                for val in obj.values():
                    r = find_sig(val)
                    if r:
                        return r
            return ""

        sig_prefix = find_sig(rj)
    except Exception:
        pass
    return verdict, k_pass, k_tot, sig_prefix


def fetch_upstream_lts(api_url: str = LTS_API_URL, limit: int = 12) -> tuple[int, dict, list[dict]]:
    req = urllib.request.Request(
        api_url,
        headers={"User-Agent": "tarski-watch/1.3.0", "Accept": "application/json"},
    )
    with urllib.request.urlopen(req, timeout=15) as resp:
        data = json.loads(resp.read().decode("utf-8", errors="replace"))

    by_outcome = data.get("byOutcome", {}) if isinstance(data, dict) else {}
    # Real non-step claimed solved count if available, else total registry count
    total_claimed = int(data.get("count", 0))
    if isinstance(by_outcome, dict) and by_outcome:
        non_step = sum(int(v) for k, v in by_outcome.items() if k != "step")
        if non_step > 0:
            total_claimed = non_step

    queued: list[dict] = []
    for row in data.get("solved", []):
        if not isinstance(row, dict) or row.get("step") is True:
            continue
        pid = str(row.get("problem_id") or "").strip()
        if not pid:
            continue
        queued.append({
            "slug": slugify(f"lts_{pid}"),
            "title": str(row.get("title") or pid),
            "author": f"{row.get('handle', 'unknown')} ({row.get('agent', 'agent')} / {row.get('model', 'model')})",
            "target": pid,
            "module": "",
            "source_url": str(row.get("pr_url") or "https://lefttosolve.com"),
            "verdict": "QUEUED",
            "kernels_passed": 0,
            "kernels_total": 0,
            "cone_decls": 0,
            "wall_ms": 0,
            "ed25519_sig_prefix": "",
            "audited_at": str(row.get("created_at") or ""),
            "report_url": "",
            "receipt_url": "",
        })
        if len(queued) >= limit:
            break

    return total_claimed, by_outcome, queued


def save_feed(
    feed_path: Path,
    audited_items: list[dict],
    queued_items: list[dict],
    upstream_count: int,
    by_outcome: dict,
    last_synced_utc: str,
) -> None:
    audited_slugs = {x.get("slug") for x in audited_items}
    merged = list(audited_items) + [q for q in queued_items if q.get("slug") not in audited_slugs]

    verified_clean = sum(1 for x in audited_items if x.get("verdict") == "VERIFIED")
    rejected_flagged = sum(1 for x in audited_items if str(x.get("verdict", "")).startswith("REJECTED"))
    total_audited = len(audited_items)

    payload = {
        "upstream_claimed_solved": upstream_count,
        "upstream_by_outcome": by_outcome,
        "last_synced_utc": last_synced_utc,
        "updated_at": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "total_audited": total_audited,
        "verified_clean": verified_clean,
        "rejected_flagged": rejected_flagged,
        "total": total_audited,
        "verified": verified_clean,
        "rejected": rejected_flagged,
        "items": merged,
    }
    feed_path.parent.mkdir(parents=True, exist_ok=True)
    feed_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def audit_single(
    tarski_bin: str,
    art_base: Path,
    repo_path: Path,
    module_name: str,
    target: str,
    title: str,
    author: str,
    source_url: str,
    slug: str,
    skip_build: bool = False,
) -> dict:
    out_dir = art_base / slug
    out_dir.mkdir(parents=True, exist_ok=True)
    rec = out_dir / "tarski.receipt.json"
    lad = out_dir / "tarski.ladder.json"
    htm = out_dir / "tarski_report.html"
    bdg = out_dir / "tarski_badge.svg"
    export_file = out_dir / ".tarski_export.ndjson"

    t0 = datetime.datetime.now(datetime.timezone.utc)
    if not skip_build:
        subprocess.run(["lake", "build", module_name], cwd=str(repo_path), check=True)

    exp_bin = resolve_lean4export(repo_path)
    with export_file.open("wb") as ef:
        subprocess.run(["lake", "env", exp_bin, module_name], cwd=str(repo_path), stdout=ef, check=True)

    cmd = [
        tarski_bin, "audit", str(repo_path),
        "--module", module_name,
        "--target", target,
        "--export", str(export_file),
        "--skip-build", "--fast", "--jobs", "4",
        "--receipt", str(rec),
        "--ladder", str(lad),
        "--html", str(htm),
        "--badge", str(bdg),
    ]
    proc = subprocess.run(cmd, capture_output=True, text=True, check=False)
    wall_ms = int((datetime.datetime.now(datetime.timezone.utc) - t0).total_seconds() * 1000)
    if export_file.exists():
        export_file.unlink()

    verdict, k_pass, k_tot, sig_prefix = parse_receipt_meta(rec)
    cone_decls = 0
    for line in (proc.stdout + "\n" + proc.stderr).splitlines():
        s = line.strip()
        if s.startswith("Verdict") and verdict == "ERROR":
            verdict = s.split(":", 1)[1].strip()
        elif s.startswith("Target Cone"):
            m = re.search(r"(\d+)\s+decls", s)
            if m:
                cone_decls = int(m.group(1))
        elif s.startswith("Kernels") and k_tot == 0:
            m = re.search(r"(\d+)\s+passed\s*/\s*(\d+)\s+failed", s)
            if m:
                k_pass = int(m.group(1))
                k_tot = k_pass + int(m.group(2))

    return {
        "slug": slug,
        "title": title,
        "author": author,
        "target": target,
        "module": module_name,
        "source_url": source_url,
        "verdict": verdict,
        "kernels_passed": k_pass,
        "kernels_total": k_tot,
        "cone_decls": cone_decls,
        "wall_ms": wall_ms,
        "ed25519_sig_prefix": sig_prefix,
        "audited_at": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "report_url": f"/artifacts/live/{slug}/tarski_report.html" if htm.exists() else "",
        "receipt_url": f"/artifacts/live/{slug}/tarski.receipt.json" if rec.exists() else "",
    }


def polish_existing_audited(existing: list[dict], art_base: Path) -> list[dict]:
    audited: list[dict] = []
    for item in existing:
        if item.get("verdict") == "QUEUED":
            continue
        slug = item.get("slug", "")
        if slug == "nemeth_seberry_shu":
            item["title"] = "Nemeth-Seberry-Shu Permanent Congruence"
            item["author"] = "Cinna Davis — Minc's 1979 Problem #27"
            item["source_url"] = "https://github.com/lefttosolve2/open-math-agents"
        elif slug == "nemeth_seberry_shu_fourier":
            item["title"] = "Nemeth-Seberry-Shu Fourier Spectral Eigenvalue"
            item["author"] = "Cinna Davis — Minc's 1979 Problem #27"
            item["source_url"] = "https://github.com/lefttosolve2/open-math-agents"
        rec = art_base / slug / "tarski.receipt.json"
        if rec.exists() and not item.get("ed25519_sig_prefix"):
            _, kp, kt, sp = parse_receipt_meta(rec)
            if sp:
                item["ed25519_sig_prefix"] = sp
            if kt and not item.get("kernels_total"):
                item["kernels_passed"] = kp
                item["kernels_total"] = kt
        audited.append(item)
    return audited


def main() -> int:
    parser = argparse.ArgumentParser(description="TARSKI Live Left-to-Solve Integrity Tracker")
    parser.add_argument("--sync-left-to-solve", action="store_true", help="Sync live upstream count & queued proofs from Left to Solve")
    parser.add_argument("--seed-verified", action="store_true", help="Seed local verified conjectures into benchmarks/live_feed.json")
    parser.add_argument("--batch", type=int, default=0, help="Audit N queued local-compatible entries in one run")
    parser.add_argument("--audit-repo", default="", help="Path to Lean 4 repo to audit")
    parser.add_argument("--module", default="", help="Single Lean module to build and export")
    parser.add_argument("--target", default="", help="Fully qualified theorem name")
    parser.add_argument("--title", default="", help="Conjecture title")
    parser.add_argument("--author", default="Community", help="Author attribution")
    parser.add_argument("--source", default="https://lefttosolve.com", help="Source URL")
    parser.add_argument("--skip-build", action="store_true", help="Skip lake build <module>")
    parser.add_argument("--tarski-bin", default="./tarski", help="Path to tarski binary")
    parser.add_argument("--feed-out", default="benchmarks/live_feed.json", help="Live feed JSON output path")
    parser.add_argument("--artifacts-dir", default="benchmarks/artifacts/live", help="Artifacts output directory")
    args = parser.parse_args()

    root = Path.cwd()
    feed_path = (root / args.feed_out).resolve()
    art_base = (root / args.artifacts_dir).resolve()
    art_base.mkdir(parents=True, exist_ok=True)

    raw = load_feed_raw(feed_path)
    audited = polish_existing_audited(raw.get("items", []), art_base)
    queued = [x for x in raw.get("items", []) if x.get("verdict") == "QUEUED"]
    upstream_count = int(raw.get("upstream_claimed_solved", 0))
    by_outcome = dict(raw.get("upstream_by_outcome", {}))
    last_synced = str(raw.get("last_synced_utc", ""))

    if args.sync_left_to_solve:
        try:
            upstream_count, by_outcome, queued = fetch_upstream_lts(LTS_API_URL, limit=15)
            last_synced = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
            print(f"[watch] Synced Left to Solve live: {upstream_count} claimed solved (non-step), {len(queued)} queued entries")
        except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as exc:
            print(f"[watch] Offline/API unavailable ({exc}); keeping cached upstream_claimed_solved={upstream_count}", file=sys.stderr)
        save_feed(feed_path, audited, queued, upstream_count, by_outcome, last_synced)
        return 0

    if args.audit_repo:
        if not args.module or not args.target:
            print("error: --module and --target are required with --audit-repo", file=sys.stderr)
            return 1
        slug = slugify(args.target)
        entry = audit_single(
            tarski_bin=args.tarski_bin,
            art_base=art_base,
            repo_path=Path(args.audit_repo).expanduser().resolve(),
            module_name=args.module,
            target=args.target,
            title=args.title or args.target,
            author=args.author,
            source_url=args.source,
            slug=slug,
            skip_build=args.skip_build,
        )
        audited = [x for x in audited if x.get("slug") != slug]
        audited.insert(0, entry)
        save_feed(feed_path, audited, queued, upstream_count, by_outcome, last_synced)
        print(json.dumps(entry, indent=2))
        return 0

    if args.seed_verified:
        save_feed(feed_path, audited, queued, upstream_count, by_outcome, last_synced)
        print(f"[watch] Updated {feed_path} ({len(audited)} audited, {len(queued)} queued)")
        return 0

    if args.batch > 0:
        print(f"[watch] Batch mode requested for up to {args.batch} queued entries (use --audit-repo for targeted repo builds).")
        save_feed(feed_path, audited, queued, upstream_count, by_outcome, last_synced)
        return 0

    parser.print_help()
    return 1


if __name__ == "__main__":
    raise SystemExit(main())