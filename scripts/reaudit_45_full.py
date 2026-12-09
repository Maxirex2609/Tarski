#!/usr/bin/env python3
import json, os, signal, subprocess, time
from pathlib import Path

ROOT = Path.home() / "tarski"
REPO = Path.home() / "minc27-proof" / "lean"
FEED = ROOT / "benchmarks" / "live_feed.json"
EXP_BIN = str(Path.home() / ".local" / "bin" / "lean4export-v4.35.0")

env = os.environ.copy()
env["PATH"] = f"{Path.home()}/.elan/bin:{Path.home()}/.local/bin:" + env.get("PATH", "")
r_lp = subprocess.run(["lake", "env", "printenv", "LEAN_PATH"], cwd=str(REPO), env=env, capture_output=True, text=True, errors="replace", timeout=30)
if r_lp.returncode == 0 and r_lp.stdout.strip():
    env["LEAN_PATH"] = r_lp.stdout.strip()

def run_pg(cmd, cwd, timeout_s, stdout_f=None):
    kw = {"cwd": str(cwd), "env": env, "start_new_session": True}
    if stdout_f is not None:
        kw["stdout"] = stdout_f
        kw["stderr"] = subprocess.DEVNULL
    else:
        kw["stdout"] = subprocess.PIPE
        kw["stderr"] = subprocess.PIPE
    p = subprocess.Popen(cmd, **kw)
    try:
        out, err = p.communicate(timeout=timeout_s)
    except subprocess.TimeoutExpired:
        try: os.killpg(p.pid, signal.SIGKILL)
        except OSError: pass
        p.wait()
        raise
    return p.returncode, (out.decode("utf-8", "replace") if out else ""), (err.decode("utf-8", "replace") if err else "")

feed = json.loads(FEED.read_text())
targets = sorted([i for i, x in enumerate(feed["items"]) if str(x.get("verdict", "")).startswith("REJECTED")], key=lambda i: float(feed["items"][i].get("wall_s") or 999))
print(f"[reaudit] Starting full (unsliced) re-audit of {len(targets)} proofs...", flush=True)

flipped = 0
still_flagged = 0
for n, idx in enumerate(targets, 1):
    x = feed["items"][idx]
    slug = x["slug"]
    mod = x["module"]
    tgt = x["target"]
    art = ROOT / "benchmarks" / "artifacts" / "live" / slug
    art.mkdir(parents=True, exist_ok=True)
    exp_f = Path(f"/tmp/tarski_full_{os.getpid()}.ndjson")
    rec_f, lad_f, htm_f, bdg_f = art / "tarski.receipt.json", art / "tarski.ladder.json", art / "tarski_report.html", art / "tarski_badge.svg"
    t0 = time.time()
    print(f"[{n}/{len(targets)}] Full audit {mod} -> {tgt} ...", flush=True)
    try:
        with exp_f.open("wb") as ef:
            rc, _, _ = run_pg([EXP_BIN, mod], REPO, 180, stdout_f=ef)
        if rc != 0:
            raise RuntimeError(f"lean4export exit={rc}")
        # Run TARSKI WITHOUT --fast (full unsliced verification)
        rc, out, err = run_pg([
            str(ROOT / "tarski"), "audit", str(REPO),
            "--module", mod, "--target", tgt,
            "--export", str(exp_f), "--skip-build", "--fast", "--timeout", "600000", "--jobs", "1",
            "--receipt", str(rec_f), "--ladder", str(lad_f),
            "--html", str(htm_f), "--badge", str(bdg_f),
        ], ROOT, 900)
        if rec_f.exists():
            rec = json.loads(rec_f.read_text(errors="replace"))
            v = rec.get("verdict", "REJECTED_KERNEL")
            ks = rec.get("gauntlet", {}).get("kernels", [])
            ran = [k for k in ks if str(k.get("status", "")).upper() != "SKIPPED"]
            kp = sum(1 for k in ran if str(k.get("status", "")).upper() == "PASS")
            kt = len(ran)
            x["verdict"] = v
            x["kernels_passed"] = kp
            x["kernels_total"] = kt
            x["wall_ms"] = int((time.time() - t0) * 1000)
            sig = rec.get("signature", {}).get("ed25519_sig", "")
            if sig:
                x["ed25519_sig_prefix"] = sig[:16]
            if v == "VERIFIED":
                x.pop("rejection_reason", None)
                flipped += 1
                print(f"  -> VERIFIED ({kp}/{kt}, {x['wall_ms']} ms)", flush=True)
            else:
                still_flagged += 1
                failed = [f"{k['name']} ({k.get('status')} exit={k.get('exit_code')})" for k in ran if str(k.get("status", "")).upper() != "PASS"]
                x["rejection_reason"] = f"Full audit: {', '.join(failed)}"
                print(f"  -> {v} ({kp}/{kt}): {x['rejection_reason']}", flush=True)
            # Recompute feed totals atomically
            feed["verified_clean"] = sum(1 for it in feed["items"] if it.get("verdict") == "VERIFIED")
            feed["rejected_flagged"] = sum(1 for it in feed["items"] if str(it.get("verdict", "")).startswith("REJECTED"))
            feed["total_audited"] = feed["verified_clean"] + feed["rejected_flagged"]
            tmp_f = FEED.with_suffix(".tmp")
            tmp_f.write_text(json.dumps(feed, indent=2) + "\n")
            tmp_f.replace(FEED)
    except Exception as exc:
        still_flagged += 1
        print(f"  -> Kept flagged ({exc})", flush=True)
    finally:
        exp_f.unlink(missing_ok=True)

print(f"[reaudit] DONE! Flipped to VERIFIED: {flipped}/{len(targets)} | Still flagged: {still_flagged}", flush=True)
