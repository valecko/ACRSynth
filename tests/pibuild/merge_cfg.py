# Návrh mt32-pi.cfg: aktuální šablona sdcard/mt32-pi.cfg s hodnotami uživatele (config/mt32-pi.cfg).
# Mění jen klíče, které jsou v obou souborech; vypíše změny a klíče uživatele, které šablona nemá.
# Použití: python -I tests/pibuild/merge_cfg.py [šablona] [uživatel] [výstup]
import re, sys
tmpl_p, user_p, out_p = (sys.argv[1:4] + ["sdcard/mt32-pi.cfg", "config/mt32-pi.cfg", "out/mt32-pi.cfg.navrh"][len(sys.argv[1:4]):])
def parse(p):
    d = {}; sec = None
    for l in open(p, encoding="utf-8"):
        m = re.match(r"^\[(\w+)\]", l)
        if m: sec = m.group(1); continue
        m = re.match(r"^(\w+)\s*=\s*(.*?)\s*$", l)
        if m and sec: d[(sec, m.group(1))] = m.group(2)
    return d
user = parse(user_p); out = []; sec = None; tmpl = set()
for l in open(tmpl_p, encoding="utf-8", newline=""):
    m = re.match(r"^\[(\w+)\]", l)
    if m: sec = m.group(1)
    m2 = re.match(r"^(\w+)(\s*=\s*)(.*?)(\s*)$", l)
    if m2 and sec:
        k = (sec, m2.group(1)); tmpl.add(k)
        if k in user and user[k] != m2.group(3):
            print(f"[{sec}] {k[1]}: {m2.group(3)} -> {user[k]}")
            l = f"{m2.group(1)}{m2.group(2)}{user[k]}{m2.group(4)}"
    out.append(l)
open(out_p, "w", encoding="utf-8", newline="").write("".join(out))
print("user keys not in template:", [f"[{s}] {k}" for s, k in user if (s, k) not in tmpl])
