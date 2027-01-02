#!/usr/bin/env python3
"""english_all.py - ClanOS: everything English, nothing Polish, no duplicates.
  audit  report collisions/duplicates; edits nothing (exit 1 if any)
  apply  refuse unless audit clean; rename identifiers/keys/paths, convert strings, gate docs
  gate   hard zero-Polish gate -> english_worklist.txt
Fail-closed. No auto-suffixes. Undo: git checkout . && git clean -fd
"""
import os, re, sys, json, shutil, collections, tempfile

MODE = sys.argv[1] if len(sys.argv) > 1 else "audit"
REPO = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else ".")
os.chdir(REPO)
# Reports contain original names, so they must never become conversion inputs.
REPORT_DIR = os.path.abspath(os.environ.get("ENGLISH_REPORT_DIR") or tempfile.mkdtemp(prefix="english-reports-"))
if os.path.commonpath((REPO, REPORT_DIR)) == REPO:
    sys.exit("REFUSING: ENGLISH_REPORT_DIR must be outside the repository")
os.makedirs(REPORT_DIR, exist_ok=True)
def report(name): return os.path.join(REPORT_DIR, name)
print("reports: " + REPORT_DIR)
rd = lambda p: open(p, encoding="utf-8", errors="ignore").read()
def wr(p, s): open(p, "w", encoding="utf-8").write(s)
def third(r): return r.startswith(("src/zewnetrzne/", "musl/")) or r in ("src/zewnetrzne", "musl")
def protected(r):
    name = os.path.basename(r).upper()
    return (os.path.realpath(r) in {os.path.realpath(__file__),
            os.path.join(REPO, "english_dictionary.py"),
            os.path.join(REPO, "english_concepts.py")} or third(r)
            or name == "NOTICE" or name.startswith(("LICENSE", "COPYING")))

from english_dictionary import C_KEYWORDS, LIBC_RESERVED, PROTECT
from english_concepts import (CONCEPTS, OVERRIDES, SENSITIVE, PHRASES,
                              PL_WORDS, PL, TEXT_EXT)

# Reviewed identifiers with different meanings must never share a target.
OVERRIDES = {**OVERRIDES,
 "C1_KOM_WYLACZ":"C1_MESSAGE_POWER_ACTION","C1_KOM_WYLACZANIE":"C1_MESSAGE_POWERING_DOWN",
 "C1_POWIAD_MAKS":"C1_NOTIFICATION_MAX_BYTES","C1_POW_MAKS":"C1_SURFACES_PER_CLIENT_MAX",
 "C1_SKALA_H":"C1_UI_SCALE_H","C1_SKALUJ_H":"C1_IMAGE_RESIZE_H",
 "KANALOW":"VAULT_WRITE_CHANNELS_LIMIT","KANALY":"BLUETOOTH_TEST_CHANNELS_LIMIT"}

def build():
    m, amb = {}, set()
    for eng, forms in CONCEPTS:
        for f in forms.split():
            if f in m and m[f] != eng: amb.add(f); continue
            m[f] = eng
    for f in amb: m.pop(f, None)
    return m, sorted(amb)
MAP, AMBIGUOUS = build()
def _seg(p):
    if p in MAP: return MAP[p]
    q = p.lower()
    if q in MAP:
        t = MAP[q]
        if p.isupper(): return t.upper()
        if p[0].isupper(): return t[0].upper() + t[1:]
        return t
    return p
def mtok(t):
    if t in OVERRIDES: return OVERRIDES[t]
    return "_".join(_seg(p) for p in t.split("_"))
def files():
    for dp, dn, fs in os.walk("."):
        if ".git" in dp.split(os.sep): continue
        for f in fs:
            r = os.path.relpath(os.path.join(dp, f), ".")
            if os.path.splitext(f)[1].lower() in TEXT_EXT or f in ("Makefile","SECURITY","VERSION","NOTICE"):
                yield r
def spans(t):
    i, L = 0, len(t)
    while i < L:
        if t[i] == '"':
            j = i + 1
            while j < L and t[j] != '"': j += 2 if t[j] == '\\' else 1
            yield "str", t[i:j+1]; i = j + 1
        elif t.startswith("//", i):
            j = t.find("\n", i); j = L if j < 0 else j
            yield "com", t[i:j]; i = j
        elif t.startswith("/*", i):
            j = t.find("*/", i); j = L if j < 0 else j + 2
            yield "com", t[i:j]; i = j
        else:
            j = i
            while j < L and t[j] != '"' and not t.startswith("//", j) and not t.startswith("/*", j): j += 1
            yield "code", t[i:j]; i = j
TOK = re.compile(r'\b[A-Za-z_][A-Za-z0-9_]*\b')
def polish(t):
    if PL.search(t): return True
    return any(w.lower() in PL_WORDS for w in re.findall(r"[A-Za-z\u0105\u0107\u0119\u0142\u0144\u00f3\u015b\u017a\u017c]+", t))

declared = set()
for r in files():
    if r.endswith((".c", ".h")):
        for k, s in spans(rd(r)):
            if k == "code": declared.update(m.group(0) for m in TOK.finditer(s))
declared -= C_KEYWORDS

merges, blockers = [], []
tgt = collections.defaultdict(set)
for t in declared:
    if t in PROTECT: continue
    m = mtok(t)
    if m != t: tgt[m].add(t)
for m, o in sorted(tgt.items()):
    existing_target = m in declared and m not in o
    reserved = m in C_KEYWORDS or m in LIBC_RESERVED
    if len(o) > 1 or (existing_target and not reserved):
        note = " (existing target already declared: %s)" % m if existing_target else ""
        merges.append("MERGE (needs review) %s <- %s%s" % (m, sorted(o), note))
    if reserved: blockers.append("BLOCK reserved: %s <- %s" % (m, sorted(o)))

paths = [os.path.relpath(os.path.join(dp,f),".") for dp,_,fs in os.walk(".")
         if ".git" not in dp.split(os.sep) for f in fs]
np = collections.defaultdict(list)
for p in paths:
    d, f = os.path.split(p); b, e = os.path.splitext(f)
    nb = "-".join(mtok(s) for s in b.split("-")) if "-" in b else mtok(b)
    np[os.path.join(d, nb+e)].append(p)
for k, v in sorted(np.items()):
    if len(v) > 1: blockers.append("BLOCK duplicate path: %s <- %s" % (k, v))

wr(report("english_decisions.txt"),
   "AMBIGUOUS (quarantined; need singular/plural context):\n" + "\n".join(AMBIGUOUS) +
   "\n\nBLOCKERS:\n" + "\n".join(blockers) +
   "\n\nMERGES (need review):\n" + "\n".join(merges) + "\n")
print("audit: ambiguous=%d blockers=%d merges=%d" % (len(AMBIGUOUS), len(blockers), len(merges)))
for x in blockers[:20]: print("  " + x)
if MODE == "audit": sys.exit(1 if (blockers or AMBIGUOUS or merges) else 0)
if MODE == "gate":
    res = []
    for r in files():
        for i, l in enumerate(rd(r).split("\n"), 1):
            if polish(l): res.append("%s:%d: %s" % (r, i, l.strip()[:110]))
    for r in files():
        b = os.path.basename(r)
        if polish(b) or any(seg.lower() in MAP for seg in re.split(r"[-_.]", b)):
            res.append("PATH " + r)
    wr(report("english_worklist.txt"), "\n".join(res) + "\n")
    print("gate: %d Polish lines remain" % len(res) if res else "gate PASSED: zero Polish.")
    sys.exit(1 if res else 0)
if blockers or AMBIGUOUS or merges: sys.exit("REFUSING: resolve english_decisions.txt first.")
# A destination directory is also a collision. Check before changing any files.
for p in paths:
    d, f = os.path.split(p); b, e = os.path.splitext(f)
    nb = "-".join(mtok(part) for part in b.split("-")) if "-" in b else mtok(b)
    q = os.path.join(d, nb + e)
    if q != p and os.path.lexists(q):
        sys.exit("REFUSING: destination already exists: " + q)

tmap = {t: mtok(t) for t in declared if t not in PROTECT and mtok(t) != t}
json.dump(tmap, open(report("english_rename_map.json"),"w"), ensure_ascii=False, indent=0)
rx = re.compile(r'\b(' + "|".join(map(re.escape, sorted(tmap, key=len, reverse=True))) + r')\b') if tmap else None
prx = re.compile("|".join(map(re.escape, sorted(PHRASES, key=len, reverse=True))))
srx = re.compile("|".join(map(re.escape, sorted(SENSITIVE, key=len, reverse=True))))
wrx = re.compile(r'\b(' + "|".join(map(re.escape, sorted(MAP, key=len, reverse=True))) + r')\b')
n = 0
for r in files():
    # The gate still scans these; the converter must never rewrite itself or
    # unreviewed vendor code and license material.
    if protected(r): continue
    t = rd(r)
    if r.endswith((".c",".h")):
        out = []
        for k, s in spans(t):
            if k == "code" and rx: s = rx.sub(lambda m: tmap[m.group(0)], s)
            elif k == "str": s = wrx.sub(lambda m: MAP[m.group(0)], prx.sub(lambda m: PHRASES[m.group(0)], s))
            out.append(s)
        nt = "".join(out)
    else:
        nt = prx.sub(lambda m: PHRASES[m.group(0)], t)
        nt = wrx.sub(lambda m: MAP[m.group(0)], nt)
        if rx: nt = rx.sub(lambda m: tmap[m.group(0)], nt)
    nt = srx.sub(lambda m: SENSITIVE[m.group(0)], nt)
    if nt != t: wr(r, nt); n += 1
print("rewrote %d files" % n)
nm = {}
for p in sorted(paths, key=lambda x: -x.count(os.sep)):
    if not os.path.exists(p) or protected(p): continue
    d, f = os.path.split(p); b, e = os.path.splitext(f)
    nb = "-".join(mtok(s) for s in b.split("-")) if "-" in b else mtok(b)
    if nb != b:
        q = os.path.join(d, nb+e)
        if os.path.lexists(q): sys.exit("REFUSING: destination already exists: " + q)
        os.rename(p, q); nm[p] = q
dirs = sorted([os.path.relpath(dp,".") for dp,_,_ in os.walk(".")
               if ".git" not in dp.split(os.sep) and not third(os.path.relpath(dp,"."))],
              key=lambda x:-x.count(os.sep))
for d in dirs:
    if d == "." or not os.path.isdir(d): continue
    par, b = os.path.split(d); nb = mtok(b)
    if nb != b:
        q = os.path.join(par, nb)
        if os.path.lexists(q): sys.exit("REFUSING: destination already exists: " + q)
        os.rename(d, q); nm[d] = q
bmap = {os.path.basename(a): os.path.basename(b) for a, b in nm.items()}
for r in files():
    if protected(r): continue
    t = rd(r); nt = t
    for a, b in sorted(nm.items(), key=lambda x:-len(x[0])): nt = nt.replace(a, b)
    for a, b in sorted(bmap.items(), key=lambda x:-len(x[0])):
        nt = re.sub(r'(?<![\w/])' + re.escape(a) + r'(?![\w])', b, nt)
    if nt != t: wr(r, nt)
json.dump(nm, open(report("english_file_map.json"),"w"), ensure_ascii=False, indent=0)
print("renamed %d paths" % len(nm))
