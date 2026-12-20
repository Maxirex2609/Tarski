import json, os, re, subprocess
from collections import deque

REPO = os.path.expanduser("~/bsd-audit/math")
OUT  = os.path.expanduser("~/tarski/docs/data/bsd_decompiled.json")

SEEDS = [
    "ComparatorChallenges.BSD",
    "OAI.NumberTheory.BSD.WeakBSD",
    "OAI.NumberTheory.BSD.RADCOM",
    "OAI.NumberTheory.BSD.Assembly",
    "OAI.NumberTheory.BSD.Statement",
    "OAI.NumberTheory.EllipticRank",
    "OAI.NumberTheory.EllipticRank.Statement",
    "OAI.NumberTheory.EllipticRank.UpperOfArithmetic",
    "OAI.NumberTheory.EllipticRank.Main",
    "OAI.NumberTheory.RankCircuits.LT.Coda",
    "OAI.NumberTheory.BSD.RADCOM.Hub.Spine",
]

MAX_FILES = 72
MAX_DEPTH = 2

def mod_to_path(mod: str) -> str:
    return "lean/" + mod.replace(".", "/") + ".lean"

# Build fast lookup set of all paths in HEAD
all_paths = set(
    subprocess.check_output(
        ["git", "-C", REPO, "ls-tree", "-r", "--name-only", "HEAD", "--", "lean"],
        text=True
    ).splitlines()
)

bsd_total = sum(1 for p in all_paths if p.startswith("lean/OAI/NumberTheory/BSD/"))
radcom_total = sum(1 for p in all_paths if p.startswith("lean/OAI/NumberTheory/BSD/RADCOM/"))

def git_show(path: str) -> str:
    return subprocess.check_output(
        ["git", "-C", REPO, "--no-pager", "show", f"HEAD:{path}"],
        text=True,
        errors="replace"
    )

DECL_RE = re.compile(
    r'^(?:(?:public|private|protected|noncomputable|unsafe|partial)\s+)*'
    r'(theorem|lemma|def|structure|class|abbrev|axiom)\s+([^\s:({\[]+)',
    re.M
)
IMP_RE = re.compile(r'^(?:public\s+)?import\s+([A-Za-z0-9_.]+)', re.M)

def parse_lean_file(mod: str, path: str, src: str):
    lines = src.splitlines()
    imports = []
    for m in IMP_RE.finditer(src):
        imp = m.group(1)
        if imp.startswith("OAI.") or imp.startswith("ComparatorChallenges."):
            imports.append(imp)

    decls = []
    # Walk lines to capture preceding /-- ... -/ docstrings and full signature up to := / where / by
    i = 0
    n = len(lines)
    pending_doc = ""
    while i < n:
        ln = lines[i].strip()
        if ln.startswith("/--"):
            doc_lines = [ln[3:]]
            while i < n and "-/" not in lines[i]:
                i += 1
                if i < n:
                    doc_lines.append(lines[i])
            doc_txt = "\n".join(doc_lines)
            doc_txt = doc_txt.split("-/")[0].strip()
            pending_doc = re.sub(r'\s+', ' ', doc_txt)[:280]
            i += 1
            continue

        m = DECL_RE.match(lines[i])
        if m:
            kind, name = m.group(1), m.group(2)
            start_line = i + 1
            sig_lines = [lines[i]]
            j = i + 1
            while j < n and j < i + 14:
                cur = lines[j]
                if re.search(r':=\s*(by\b|$)|^\s*where\b', sig_lines[-1]):
                    break
                if cur.strip() == "" or DECL_RE.match(cur):
                    break
                sig_lines.append(cur)
                if re.search(r':=\s*(by\b|$)|^\s*where\b', cur):
                    break
                j += 1
            sig = "\n".join(sig_lines)
            # Trim proof body after ':= by' or ':='
            sig = re.sub(r':=\s*by\b.*', ':= by ...', sig, flags=re.S)
            if len(sig) > 520:
                sig = sig[:517] + "..."
            decls.append({
                "kind": kind,
                "name": name,
                "line": start_line,
                "doc": pending_doc,
                "signature": sig.strip()
            })
            pending_doc = ""
        elif ln and not ln.startswith("--") and not ln.startswith("@["):
            pending_doc = ""
        i += 1

    # Strip line/block comments for conservative sorry/axiom scan
    no_comments = re.sub(r'/-.*?-/', '', src, flags=re.S)
    no_comments = re.sub(r'--.*', '', no_comments)
    has_sorry = bool(re.search(r'\bsorry\b', no_comments))
    has_axiom = bool(re.search(r'^\s*(?:public\s+)?axiom\b', no_comments, re.M))
    has_native = "native_decide" in no_comments

    return {
        "module": mod,
        "path": path,
        "github_url": f"https://github.com/openai/math/blob/main/{path}",
        "lines": len(lines),
        "imports": sorted(set(imports)),
        "decls": decls,
        "sorry_in_source": has_sorry,
        "axiom_in_source": has_axiom,
        "native_decide_in_source": has_native
    }

visited = set()
queue = deque((m, 0) for m in SEEDS)
modules = {}

while queue and len(modules) < MAX_FILES:
    mod, depth = queue.popleft()
    if mod in visited:
        continue
    path = mod_to_path(mod)
    if path not in all_paths:
        continue
    visited.add(mod)
    try:
        src = git_show(path)
    except Exception:
        continue
    info = parse_lean_file(mod, path, src)
    info["depth"] = depth
    modules[mod] = info
    if depth < MAX_DEPTH:
        for imp in info["imports"]:
            if imp not in visited:
                queue.append((imp, depth + 1))

total_decls = sum(len(m["decls"]) for m in modules.values())
sorry_mods = [m["module"] for m in modules.values() if m["sorry_in_source"] and not m["module"].startswith("ComparatorChallenges.")]
axiom_mods = [m["module"] for m in modules.values() if m["axiom_in_source"]]

out = {
    "repo": "https://github.com/openai/math",
    "toolchain": "leanprover/lean4:v4.34.1",
    "target_theorem": "WeierstrassCurve.Affine.Rat.weakBSD",
    "bsd_total_files": bsd_total,
    "radcom_total_files": radcom_total,
    "extracted_module_count": len(modules),
    "extracted_decl_count": total_decls,
    "non_challenge_sorry_modules": sorry_mods,
    "axiom_modules": axiom_mods,
    "openai_comparator_nanoda": False,
    "modules": modules
}

with open(OUT, "w", encoding="utf-8") as f:
    json.dump(out, f, indent=2)

print(f"Extracted {len(modules)} real BSD spine modules, {total_decls} real declarations -> {OUT}")
print(f"Non-challenge sorry hits in spine: {len(sorry_mods)} | Custom axiom hits in spine: {len(axiom_mods)}")
