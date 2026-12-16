#!/usr/bin/env python3
"""One-off: moves all root *.md (except the keep list) into docs/ with git mv and rewrites relative markdown links
`](path)` in every tracked .md so they still resolve. Usage: python -I site/tools/move_md_to_docs.py [--dry]"""
import os, re, subprocess, sys, pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
KEEP = {"ACRSynth_changes.md", "ACRSynth_internals.md", "CLAUDE.md", "EXE_PERMIT.md", "CHANGELOG.md", "PUBLISH.md", "README.md"}
DRY = "--dry" in sys.argv
os.chdir(ROOT)
moved = {f: "docs/" + f for f in sorted(os.listdir(".")) if f.endswith(".md") and f not in KEEP and os.path.isfile(f)}
files = [f for f in subprocess.check_output(["git", "ls-files", "*.md"], text=True).split("\n") if f and not f.startswith("external/")]
files = sorted(set(files) | set(moved))
LINK = re.compile(r"(\]\()([^)\s]+)(\))")
changed = 0
for old in files:
    new = moved.get(old, old)
    src = pathlib.Path(old)
    if not src.exists(): continue
    text = src.read_text(encoding="utf-8")
    def fix(m):
        url = m.group(2)
        if re.match(r"^(https?:|mailto:|#|/)", url): return m.group(0)
        path, _, frag = url.partition("#")
        if not path: return m.group(0)
        tgt = os.path.normpath(os.path.join(os.path.dirname(old), path)).replace("\\", "/")
        tgt_new = moved.get(tgt, tgt)
        if tgt not in moved and not os.path.exists(tgt): return m.group(0)
        rel = os.path.relpath(tgt_new, os.path.dirname(new) or ".").replace("\\", "/")
        if path.endswith("/") and not rel.endswith("/"): rel += "/"
        return m.group(1) + rel + ("#" + frag if frag else "") + m.group(3)
    out = LINK.sub(fix, text)
    if out != text:
        changed += 1
        if not DRY: src.write_text(out, encoding="utf-8")
print(len(moved), "files to move,", changed, "files with changed links")
if not DRY:
    for a, b in moved.items(): subprocess.check_call(["git", "mv", a, b])
