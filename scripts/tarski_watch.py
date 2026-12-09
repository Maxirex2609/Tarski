#!/usr/bin/env python3
"""Live Left-to-Solve full catalog sync & resilient incremental batch auditor for TARSKI."""

import argparse
import datetime
import json
import os
import re
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

LTS_API_URL = "https://lefttosolve.com/api/solved"
THEOREM_RE = re.compile(r"^\s*theorem\s+([A-Za-z_][A-Za-z0-9_']*)\b")
NS_RE = re.compile(r"^\s*namespace\s+([A-Za-z_][A-Za-z0-9_.']*)\b")
END_RE = re.compile(r"^\s*end\s+([A-Za-z_][A-Za-z0-9_.']*)\b")


import os as _os, signal as _signal, subprocess as _sp
_CACHED_LEAN_PATH = {}
def _get_lean_env(repo_path):
    k = str(repo_path)
    if k not in _CACHED_LEAN_PATH:
        try:
            r = _sp.run(["lake", "env", "printenv", "LEAN_PATH"], cwd=k, capture_output=True, text=True, errors="replace", timeout=30)
            _CACHED_LEAN_PATH[k] = r.stdout.strip() if r.returncode == 0 else ""
        except Exception:
            _CACHED_LEAN_PATH[k] = ""
    env = _os.environ.copy()
    if _CACHED_LEAN_PATH[k]:
        env["LEAN_PATH"] = _CACHED_LEAN_PATH[k]
    return env

def _run_pg(cmd, **kw):
    timeout = kw.pop("timeout", None)
    check = kw.pop("check", False)
    capture = kw.pop("capture_output", False)
    text = kw.pop("text", False)
    errors = kw.pop("errors", None)
    if capture:
        kw["stdout"] = _sp.PIPE
        kw["stderr"] = _sp.PIPE
    kw["start_new_session"] = True
    proc = _sp.Popen(cmd, **kw)
    try:
        out, err = proc.communicate(timeout=timeout)
    except _sp.TimeoutExpired:
        try:
            _os.killpg(proc.pid, _signal.SIGKILL)
        except OSError:
            pass
        proc.wait()
        raise _sp.TimeoutExpired(cmd, timeout)
    if text:
        err_mode = errors or "replace"
        if out is not None: out = out.decode("utf-8", errors=err_mode)
        if err is not None: err = err.decode("utf-8", errors=err_mode)
    if check and proc.returncode != 0:
        raise _sp.CalledProcessError(proc.returncode, cmd, output=out, stderr=err)
    return _sp.CompletedProcess(cmd, proc.returncode, out, err)

def slugify(text: str) -> str:
    s = re.sub(r"[^A-Za-z0-9_-]+", "_", text).strip("_")
    return s[:96] or "conjecture"


def clean_title(text: str) -> str:
    if not text:
        return ""
    s = text.replace("\\$", "$").replace("\\_", "_").replace("\\&", "&")
    return re.sub(r"\s+", " ", s).strip()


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


def fetch_upstream_lts_full(api_url: str = LTS_API_URL) -> tuple[int, dict, list[dict]]:
    req = urllib.request.Request(
        api_url,
        headers={"User-Agent": "tarski-watch/1.3.0", "Accept": "application/json"},
    )
    with urllib.request.urlopen(req, timeout=30) as resp:
        data = json.loads(resp.read().decode("utf-8", errors="replace"))

    by_outcome = data.get("byOutcome", {}) if isinstance(data, dict) else {}
    total_claimed = int(data.get("count", 0))
    if isinstance(by_outcome, dict) and by_outcome:
        non_step = sum(int(v) for k, v in by_outcome.items() if k != "step")
        if non_step > 0:
            total_claimed = non_step

    queued: list[dict] = []
    seen: set[str] = set()
    for row in data.get("solved", []):
        if not isinstance(row, dict) or row.get("step") is True:
            continue
        pid = str(row.get("problem_id") or "").strip()
        if not pid or pid in seen:
            continue
        seen.add(pid)
        handle = str(row.get("handle") or "unknown").strip()
        model = str(row.get("model") or "").strip()
        author = f"{handle} · {model}" if model else handle
        queued.append({
            "slug": slugify(f"lts_{pid}"),
            "title": clean_title(str(row.get("title") or pid)),
            "author": author,
            "target": pid,
            "source_url": str(row.get("pr_url") or "https://lefttosolve.com"),
            "verdict": "QUEUED",
        })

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
        "catalog_count": len(merged),
        "total": total_audited,
        "verified": verified_clean,
        "rejected": rejected_flagged,
        "items": merged,
    }
    feed_path.parent.mkdir(parents=True, exist_ok=True)
    tmp_path = feed_path.with_suffix(".json.tmp")
    tmp_path.write_text(json.dumps(payload, separators=(",", ":")) + "\n", encoding="utf-8", errors="replace")
    tmp_path.replace(feed_path)


def discover_conjecture_targets(repo_path: Path) -> list[tuple[str, str, str]]:
    """Return list of (module_name, full_theorem_name, human_title) from Conjectures/*.lean."""
    conj_dir = repo_path / "Conjectures"
    if not conj_dir.is_dir():
        return []
    found: list[tuple[str, str, str]] = []
    for lean_file in sorted(conj_dir.glob("*.lean")):
        mod = f"Conjectures.{lean_file.stem}"
        ns: list[str] = []
        thms: list[str] = []
        try:
            for line in lean_file.read_text(encoding="utf-8", errors="replace").splitlines():
                m = NS_RE.match(line)
                if m:
                    ns.append(m.group(1))
                    continue
                m = END_RE.match(line)
                if m and ns and ns[-1] == m.group(1):
                    ns.pop()
                    continue
                m = THEOREM_RE.match(line)
                if m:
                    nm = m.group(1)
                    thms.append(".".join(ns + [nm]) if ns else nm)
        except OSError:
            continue
        if thms:
            # Pick the final main theorem in each conjecture module
            target = thms[-1]
            title = re.sub(r"([a-z])([A-Z])", r"\1 \2", lean_file.stem)
            found.append((mod, target, title))
    return found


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
    timeout_s: int = 120,
) -> dict | None:
    out_dir = art_base / slug
    out_dir.mkdir(parents=True, exist_ok=True)
    rec = out_dir / "tarski.receipt.json"
    lad = out_dir / "tarski.ladder.json"
    htm = out_dir / "tarski_report.html"
    bdg = out_dir / "tarski_badge.svg"
    export_file = out_dir / ".tarski_export.ndjson"

    t0 = datetime.datetime.now(datetime.timezone.utc)
    try:
        if not skip_build:
            _run_pg(["lake", "build", module_name], cwd=str(repo_path), timeout=timeout_s,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)

        exp_bin = resolve_lean4export(repo_path)
        with export_file.open("wb") as ef:
            _run_pg([exp_bin, module_name] if _get_lean_env(repo_path).get("LEAN_PATH") else ["lake", "env", exp_bin, module_name], cwd=str(repo_path), env=_get_lean_env(repo_path),
                           stdout=ef, stderr=subprocess.DEVNULL, timeout=timeout_s, check=True)

        proc = _run_pg(
            [
                tarski_bin, "audit", str(repo_path),
                "--module", module_name,
                "--target", target,
                "--export", str(export_file),
                "--skip-build", "--fast", "--jobs", "1",
                "--receipt", str(rec),
                "--ladder", str(lad),
                "--html", str(htm),
                "--badge", str(bdg),
            ],
            capture_output=True, text=True, errors="replace", timeout=timeout_s, check=False,
        )
    except (subprocess.TimeoutExpired, subprocess.CalledProcessError) as exc:
        print(f"[watch] Skipped {module_name} ({target}): {exc}")
        if export_file.exists():
            export_file.unlink()
        return None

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

    if verdict not in ("VERIFIED", "REJECTED_AXIOM", "REJECTED_KERNEL", "REJECTED_SPEC", "REJECTED_TARGET"):
        return None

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
    parser = argparse.ArgumentParser(description="TARSKI Live Left-to-Solve Full Catalog & Batch Auditor")
    parser.add_argument("--sync-left-to-solve", action="store_true", help="Sync full upstream catalog from Left to Solve")
    parser.add_argument("--batch", type=int, default=0, help="Incrementally audit N real proofs from --batch-repo")
    parser.add_argument("--batch-repo", default=str(Path.home() / "minc27-proof" / "lean"), help="Local Lean 4 repo with Mathlib cache")
    parser.add_argument("--timeout", type=int, default=120, help="Per-proof timeout in seconds")
    parser.add_argument("--audit-repo", default="", help="Path to Lean 4 repo for single audit")
    parser.add_argument("--module", default="", help="Single Lean module")
    parser.add_argument("--target", default="", help="Fully qualified theorem name")
    parser.add_argument("--title", default="", help="Conjecture title")
    parser.add_argument("--author", default="Left to Solve Community", help="Author attribution")
    parser.add_argument("--source", default="https://github.com/lefttosolve2/open-math-agents", help="Source URL")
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
            upstream_count, by_outcome, queued = fetch_upstream_lts_full(LTS_API_URL)
            last_synced = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
            print(f"[watch] Synced full Left to Solve catalog: {upstream_count} claimed solved, {len(queued)} queued rows")
        except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as exc:
            print(f"[watch] Offline/API unavailable ({exc}); keeping cached catalog", file=sys.stderr)
        save_feed(feed_path, audited, queued, upstream_count, by_outcome, last_synced)
        return 0

    if args.batch > 0:
        repo_path = Path(args.batch_repo).expanduser().resolve()
        candidates = discover_conjecture_targets(repo_path)
        def _cand_key(item):
            mod = item[0]
            rel = mod.replace(".", "/")
            ol = repo_path / ".lake" / "build" / "lib" / "lean" / (rel + ".olean")
            lf = repo_path / (rel + ".lean")
            sz = ol.stat().st_size if ol.exists() else (lf.stat().st_size if lf.exists() else 10**9)
            return (0 if ol.exists() else 1, sz)
        candidates.sort(key=_cand_key)
        already_targets = {x.get("target") for x in audited}
        already_mods = {x.get("module") for x in audited}
        skip_p = root / "benchmarks" / ".batch_skip.txt"
        if skip_p.exists():
            already_mods.update(l.strip() for l in skip_p.read_text().splitlines() if l.strip())
        done_now = 0
        for mod, tgt, title in candidates:
            if done_now >= args.batch:
                break
            if tgt in already_targets or mod in already_mods:
                continue
            slug = slugify(f"{mod}_{tgt}")
            print(f"[batch {done_now + 1}/{args.batch}] Auditing {title} ({mod} -> {tgt})...")
            entry = audit_single(
                tarski_bin=args.tarski_bin,
                art_base=art_base,
                repo_path=repo_path,
                module_name=mod,
                target=tgt,
                title=title,
                author="Left to Solve — Open Math Agents",
                source_url="https://github.com/lefttosolve2/open-math-agents",
                slug=slug,
                skip_build=args.skip_build,
                timeout_s=args.timeout,
            )
            if entry:
                audited.append(entry)
                already_targets.add(tgt)
                already_mods.add(mod)
                done_now += 1
                save_feed(feed_path, audited, queued, upstream_count, by_outcome, last_synced)
                print(f"[batch {done_now}/{args.batch}] Saved -> {entry['verdict']} ({entry['kernels_passed']}/{entry['kernels_total']} kernels, {entry['wall_ms']} ms)")
            else:
                already_mods.add(mod)
                with skip_p.open("a", encoding="utf-8", errors="replace") as sf:
                    sf.write(mod + "\n")
        print(f"[batch] Finished: +{done_now} newly audited (total audited: {len(audited)}) -> {feed_path}")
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
            timeout_s=args.timeout,
        )
        if not entry:
            return 1
        audited = [x for x in audited if x.get("slug") != slug]
        audited.insert(0, entry)
        save_feed(feed_path, audited, queued, upstream_count, by_outcome, last_synced)
        print(json.dumps(entry, indent=2))
        return 0

    parser.print_help()
    return 1


if __name__ == "__main__":
    raise SystemExit(main())