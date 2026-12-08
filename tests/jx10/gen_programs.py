# Generates the CJX10Core program table from mda-lv2 src/mdaJX10.cpp (fillpatch calls).
# Usage: python gen_programs.py path/to/mdaJX10.cpp > programs.inc
# Original slots 0-45 and 58-63 hold the 52 programs (46-57 are "Empty Patch");
# the table keeps them in that order without the gap.
import re
import sys

src = open(sys.argv[1], encoding="utf-8").read()
# skip commented-out lines ("//fillpatch(0, ..." for testing)
code = "\n".join(l for l in src.splitlines() if not l.lstrip().startswith("//"))
rows = re.findall(r'fillpatch\((i\+\+|\d+),\s*"([^"]*)",([^;]*)\);', code)
out = []
for slot, name, args in rows:
    vals = [v.strip() for v in args.split(",")]
    assert len(vals) == 24, name
    out.append('\t\t{"%s", {%s}},' % (name, ", ".join(vals)))
print("\n".join(out))
print("// %d programs" % len(out), file=sys.stderr)
