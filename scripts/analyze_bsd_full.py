import json, os, re, time
from collections import defaultdict, deque

t0 = time.time()
REPO = os.path.expanduser("~/bsd-audit/math")
LEAN_DIR = os.path.join(REPO, "lean")
OUT = os.path.expanduser("~/tarski/docs/data/bsd_full_graph.json")

IMP_RE = re.compile(r'^(?:public\s+)?import\s+([A-Za-z0-9_.]+)', re.M)
DECL_RE = re.compile(
    r'^(?:(?:public|private|protected|noncomputable|unsafe|partial)\s+)*'
    r'(theorem|lemma|def|structure|class|abbrev|axiom|inductive)\s+([^\s:({\[]+)',
    re.M
)

# 1. Index all local .lean files under lean/
mod_to_file = {}
for root, _, files in os.walk(LEAN_DIR):
    for fn in files:
        if not fn.endswith(".lean"):
            continue
        full = os.path.join(root, fn)
        rel = os.path.relpath(full, LEAN_DIR)
        mod = rel[:-5].replace(os.sep, ".")
        mod_to_file[mod] = full

print(f"Indexed {len(mod_to_file)} local Lean files in {time.time()-t0:.1f}s")

def strip_comments(src: str) -> str:
    # Fast non-recursive block & line comment stripper
    out = []
    i = 0
    n = len(src)
    depth = 0
    while i < n:
        if depth == 0 and src[i] == '-' and i + 1 < n and src[i+1] == '-':
            j = src.find('\n', i)
            if j == -1:
                break
            out.append('\n')
            i = j + 1
        elif src[i] == '/' and i + 1 < n and src[i+1] == '-':
            depth += 1
            i += 2
        elif depth > 0 and src[i] == '-' and i + 1 < n and src[i+1] == '/':
            depth -= 1
            i += 2
        else:
            if depth == 0:
                out.append(src[i])
            elif src[i] == '\n':
                out.append('\n')
            i += 1
    return "".join(out)

# 2. BFS exact transitive import cone from OAI.NumberTheory.BSD.WeakBSD
ROOT_MOD = "OAI.NumberTheory.BSD.WeakBSD"
assert ROOT_MOD in mod_to_file, f"Missing {ROOT_MOD}"

cone_depth = {ROOT_MOD: 0}
q = deque([ROOT_MOD])
imports_map = {}
external_imports = defaultdict(int)
fan_in = defaultdict(int)

stats = {
    "total_lines": 0,
    "total_decls": 0,
    "by_kind": defaultdict(int),
    "sorry_files": [],
    "axiom_files": [],
    "native_decide_files": [],
    "unsafe_files": [],
    "implemented_by_files": [],
}

mod_meta = {}
subsys_stats = defaultdict(lambda: {"files": 0, "lines": 0, "decls": 0})

# Target alien abstractions for Rosetta Stone extraction
ROSETTA_TARGETS = {
    "Coh", "UPTheory", "CoreAction", "PadSupply", "BookData", "CalBase",
    "IsoSatService", "luxury", "stood", "Atlas", "Arithmetic", "Room",
    "MainStatement", "LowerShort", "IsLFunction", "Upper", "Rig", "Joint", "Shifted"
}
rosetta_hits = {}

def classify_subsys(mod: str) -> str:
    parts = mod.split(".")
    if len(parts) >= 5 and parts[2] == "BSD" and parts[3] == "RADCOM":
        return f"BSD.RADCOM.{parts[4]}"
    if len(parts) >= 4 and parts[2] == "BSD":
        return f"BSD.{parts[3]}"
    if len(parts) >= 3:
        return parts[2]
    return mod

while q:
    mod = q.popleft()
    d = cone_depth[mod]
    fp = mod_to_file[mod]
    with open(fp, "r", encoding="utf-8", errors="replace") as f:
        src = f.read()

    lines = src.count("\n") + 1
    stats["total_lines"] += lines

    imps = []
    for m in IMP_RE.finditer(src):
        imp = m.group(1)
        if imp in mod_to_file:
            imps.append(imp)
            fan_in[imp] += 1
            if imp not in cone_depth:
                cone_depth[imp] = d + 1
                q.append(imp)
        elif not imp.startswith("Mathlib") and not imp.startswith("Init") and not imp.startswith("Std") and not imp.startswith("Lean"):
            external_imports[imp.split(".")[0]] += 1

    clean = strip_comments(src)
    if re.search(r'\bsorry\b', clean):
        stats["sorry_files"].append(mod)
    if re.search(r'^\s*(?:public\s+)?axiom\b', clean, re.M):
        stats["axiom_files"].append(mod)
    if "native_decide" in clean:
        stats["native_decide_files"].append(mod)
    if re.search(r'^\s*unsafe\b', clean, re.M):
        stats["unsafe_files"].append(mod)
    if "implemented_by" in clean or "@[extern" in clean:
        stats["implemented_by_files"].append(mod)

    decl_names = []
    for m in DECL_RE.finditer(clean):
        kind, name = m.group(1), m.group(2)
        stats["total_decls"] += 1
        stats["by_kind"][kind] += 1
        if len(decl_names) < 8:
            decl_names.append(f"{kind} {name}")
        short_name = name.split(".")[-1]
        if short_name in ROSETTA_TARGETS and short_name not in rosetta_hits:
            # Capture exact snippet around definition from original src
            idx_pos = src.find(f"{kind} {name}")
            if idx_pos != -1:
                line_no = src[:idx_pos].count("\n") + 1
                src_lines = src.splitlines()
                start_l = max(0, line_no - 5)
                end_l = min(len(src_lines), line_no + 12)
                rosetta_hits[short_name] = {
                    "symbol": short_name,
                    "full_name": name,
                    "kind": kind,
                    "module": mod,
                    "line": line_no,
                    "github_url": f"https://github.com/openai/math/blob/main/lean/{mod.replace('.', '/')}.lean#L{line_no}",
                    "snippet": "\n".join(src_lines[start_l:end_l])[:700]
                }

    sub = classify_subsys(mod)
    subsys_stats[sub]["files"] += 1
    subsys_stats[sub]["lines"] += lines
    subsys_stats[sub]["decls"] += len(decl_names)

    mod_meta[mod] = {
        "m": mod,
        "d": d,
        "l": lines,
        "imps": sorted(set(imps)),
        "top": decl_names[:4],
    }

# Attach fan-in and select top 80 load-bearing hub modules + key spine modules
for mod, info in mod_meta.items():
    info["fi"] = fan_in[mod]

# Extract full detailed declarations for Top 80 highest fan-in hub modules + depth <= 2 spine
hub_mods = sorted(mod_meta.keys(), key=lambda k: (-mod_meta[k]["fi"], mod_meta[k]["d"]))[:80]
spine_mods = [k for k, v in mod_meta.items() if v["d"] <= 2]
detailed_set = list(dict.fromkeys([ROOT_MOD, "OAI.NumberTheory.BSD.RADCOM", "OAI.NumberTheory.BSD.Assembly", "OAI.NumberTheory.EllipticRank", "OAI.NumberTheory.BSD.RADCOM.Hub.Spine"] + spine_mods + hub_mods))[:110]

def extract_full_decls(mod: str):
    fp = mod_to_file[mod]
    with open(fp, "r", encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    decls = []
    i = 0
    n = len(lines)
    pending_doc = ""
    while i < n:
        ln = lines[i].strip()
        if ln.startswith("/--"):
            dl = [ln[3:]]
            while i < n and "-/" not in lines[i]:
                i += 1
                if i < n: dl.append(lines[i])
            pending_doc = re.sub(r'\s+', ' ', "\n".join(dl).split("-/")[0].strip())[:260]
            i += 1
            continue
        m = DECL_RE.match(lines[i])
        if m:
            kind, name = m.group(1), m.group(2)
            start_line = i + 1
            sig_lines = [lines[i]]
            j = i + 1
            while j < n and j < i + 12:
                if re.search(r':=\s*(by\b|$)|^\s*where\b', sig_lines[-1]):
                    break
                if lines[j].strip() == "" or DECL_RE.match(lines[j]):
                    break
                sig_lines.append(lines[j])
                if re.search(r':=\s*(by\b|$)|^\s*where\b', lines[j]):
                    break
                j += 1
            sig = re.sub(r':=\s*by\b.*', ':= by ...', "\n".join(sig_lines), flags=re.S).strip()
            if len(sig) > 460: sig = sig[:457] + "..."
            decls.append({"kind": kind, "name": name, "line": start_line, "doc": pending_doc, "sig": sig})
            pending_doc = ""
        elif ln and not ln.startswith("--") and not ln.startswith("@["):
            pending_doc = ""
        i += 1
    return decls[:35]

hub_details = {}
for mod in detailed_set:
    hub_details[mod] = {
        "module": mod,
        "depth": mod_meta[mod]["d"],
        "lines": mod_meta[mod]["l"],
        "fan_in": mod_meta[mod]["fi"],
        "imports": mod_meta[mod]["imps"],
        "github_url": f"https://github.com/openai/math/blob/main/lean/{mod.replace('.', '/')}.lean",
        "decls": extract_full_decls(mod)
    }

subsys_ranked = sorted(
    [{"name": k, **v} for k, v in subsys_stats.items()],
    key=lambda x: -x["files"]
)[:30]

# Compact array of ALL cone modules for instant client-side search across the entire proof!
# Format: [short_mod_name, depth, fan_in, lines, top_decl_str]
all_cone_compact = [
    [
        k.replace("OAI.NumberTheory.", ""),
        v["d"],
        v["fi"],
        v["l"],
        " | ".join(v["top"][:2])
    ]
    for k, v in sorted(mod_meta.items(), key=lambda kv: (-kv[1]["fi"], kv[1]["d"]))
]

out_obj = {
    "root_module": ROOT_MOD,
    "target_theorem": "WeierstrassCurve.Affine.Rat.weakBSD",
    "toolchain": "leanprover/lean4:v4.34.1",
    "cone_files": len(mod_meta),
    "total_lines": stats["total_lines"],
    "total_decls": stats["total_decls"],
    "by_kind": dict(stats["by_kind"]),
    "soundness_static_audit": {
        "sorry_count": len(stats["sorry_files"]),
        "sorry_files": stats["sorry_files"][:20],
        "axiom_count": len(stats["axiom_files"]),
        "axiom_files": stats["axiom_files"][:20],
        "native_decide_count": len(stats["native_decide_files"]),
        "unsafe_count": len(stats["unsafe_files"]),
        "implemented_by_count": len(stats["implemented_by_files"]),
        "openai_enable_nanoda": False
    },
    "external_pkg_refs": dict(sorted(external_imports.items(), key=lambda x: -x[1])[:15]),
    "subsystems": subsys_ranked,
    "rosetta": rosetta_hits,
    "hubs": hub_details,
    "all_cone": all_cone_compact
}

with open(OUT, "w", encoding="utf-8") as f:
    json.dump(out_obj, f, separators=(",", ":"))

sz_mb = os.path.getsize(OUT) / (1024 * 1024)
print(f"\n=== FULL BSD CONE ANALYSIS COMPLETE ({time.time()-t0:.1f}s) ===")
print(f"Exact WeakBSD transitive cone: {len(mod_meta):,} Lean files | {stats['total_lines']:,} lines | {stats['total_decls']:,} declarations")
print(f"By kind: {dict(stats['by_kind'])}")
print(f"STATIC SOUNDNESS SCAN ACROSS ALL {len(mod_meta):,} FILES:")
print(f"  sorry:          {len(stats['sorry_files'])}")
print(f"  custom axiom:   {len(stats['axiom_files'])}")
print(f"  native_decide:  {len(stats['native_decide_files'])}")
print(f"  unsafe:         {len(stats['unsafe_files'])}")
print(f"  implemented_by: {len(stats['implemented_by_files'])}")
print(f"External non-Mathlib package refs: {dict(sorted(external_imports.items(), key=lambda x: -x[1])[:10])}")
print(f"Rosetta Stone definitions extracted: {len(rosetta_hits)} -> {sorted(rosetta_hits.keys())}")
print(f"Top 10 Load-Bearing Hub Modules (by fan-in):")
for m in hub_mods[:10]:
    print(f"  fan_in={mod_meta[m]['fi']:4d} | depth={mod_meta[m]['d']:2d} | {m}")
print(f"Wrote {OUT} ({sz_mb:.2f} MB)")
