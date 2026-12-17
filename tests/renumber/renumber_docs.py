# Přečíslování enginů v dokumentaci a na webu podle tests/renumber/renumber_code.py (OLD -> NEW).
# Jednorázový nástroj z 2026-12-17. Historické záznamy (deníky TESTS/TODO, historie v internals,
# rešerše) se nemění – platí v nich původní čísla.
# Použití: python -I tests/renumber/renumber_docs.py <kořen projektu>
import json, re, sys, pathlib
sys.path.insert(0, str(pathlib.Path(__file__).parent))
R = pathlib.Path(sys.argv[1])
src = (pathlib.Path(__file__).parent / "renumber_code.py").read_text(encoding="utf-8")
ns = {}
exec(src[:src.index("def rw(")].replace("R = pathlib.Path(sys.argv[1])", ""), ns)
OLD, NEW, NAMES = ns["OLD"], ns["NEW"], ns["NAMES"]
O2N = {o: NEW.index(e) for o, e in enumerate(OLD)}
cfg = (R / "include/config.h").read_text(encoding="utf-8")
KEY = dict(re.findall(r"ENUM\((\w+), (\w+)\)", cfg[cfg.index("ENUM_SYSTEMDEFAULTSYNTH"):cfg.index("ENUM_AUDIOOUTPUTDEVICE")]))
ID2NEW = {KEY[e]: i for i, e in enumerate(NEW)}
HEX = lambda n: f"{n:02X}"
def rw(rel, fn):
    p = R / rel; t = p.read_text(encoding="utf-8"); n = fn(t)
    if n == t: print("unchanged", rel)
    p.write_text(n, encoding="utf-8", newline="")
def sysex_old(t):  # F0 7D 03 XX F7 se starým číslem -> nové
    return re.sub(r"F0 7D 03 ([0-9A-F]{2}) F7", lambda m: f"F0 7D 03 {HEX(O2N[int(m.group(1), 16)])} F7", t)

# 1) README_ACRSynth.md
def readme(t):
    a = re.search(r"^## 0 · ", t, re.M).start()
    b = re.search(r"^## (?!\d)", t[a:], re.M).start() + a
    region = t[a:b]
    parts = re.split(r"(?=^## \d+ · )", region, flags=re.M)
    blocks = {}
    for p in parts:
        if not p: continue
        old = int(re.match(r"## (\d+) · ", p).group(1)); new = O2N[old]
        p = re.sub(r"^## \d+ · ", f"## {new} · ", p, count=1)
        blocks[new] = sysex_old(p).rstrip("\n") + "\n\n"
    assert sorted(blocks) == list(range(44))
    t = t[:a] + "".join(blocks[i] for i in range(44)) + t[b:]
    order = " → ".join(("SoundFont (a skupiny `SF …`)" if e == "SoundFont" else NAMES[e]) for e in NEW)
    t = re.sub(r"Pořadí enginů: MT-32 → .*?Csound\.", lambda _: "Pořadí enginů (číslo = SysEx, od 0): " + order + ".", t, flags=re.S)
    lst = ", ".join(f"{NAMES[e]} = `{HEX(i)}`" for i, e in enumerate(NEW))
    t = re.sub(r"\| `F0 7D 03 xx F7` \| přepnout engine `xx` \(00–10 podle tabulky nahoře.*?\) \|",
               lambda _: f"| `F0 7D 03 xx F7` | přepnout engine `xx` ({lst}) |", t)
    return t
rw("docs/README_ACRSynth.md", readme)

# 2) ACRSynth_changes.md: aktuální tabulka SysEx
def changes(t):
    lst = ", ".join(f"`{HEX(i)}` = {NAMES[e]}" for i, e in enumerate(NEW))
    return re.sub(r"\| `F0 7D 03 xx F7` \| přepnutí enginu, nově i .*?\| 2026-12-05 / 2026-12-06 \|",
                  lambda _: f"| `F0 7D 03 xx F7` | přepnutí enginu: {lst}. Přečíslováno 2026-12-17 podle druhu enginu (00 MT-32 a 01 SoundFont jako v mt32-pi) | 2026-12-05 / 2026-12-17 |", t)
rw("ACRSynth_changes.md", changes)

# 3) PREHLED_ENGINU.html: řádky tabulky
def prehled(t):
    rows = list(re.finditer(r'<tr><td class="n">(\d+)</td>.*?</tr>\n', t))
    assert len(rows) == 44, len(rows)
    new = {}
    for m in rows:
        n = O2N[int(m.group(1))]
        new[n] = re.sub(r'<td class="n">\d+</td>', f'<td class="n">{n}</td>', m.group(0), count=1)
    return t[:rows[0].start()] + "".join(new[i] for i in range(44)) + t[rows[-1].end():]
rw("docs/PREHLED_ENGINU.html", prehled)

# 4) POPIS_ENGINU.html: obsah a sekce
def popis(t):
    lis = list(re.finditer(r'<li><a href="#e-(\d+)"><span class="n">\d+</span>.*?</li>\n', t))
    assert len(lis) == 44
    new = {}
    for m in lis:
        n = O2N[int(m.group(1))]
        new[n] = re.sub(r'#e-\d+"><span class="n">\d+<', f'#e-{n}"><span class="n">{n}<', m.group(0))
    t = t[:lis[0].start()] + "".join(new[i] for i in range(44)) + t[lis[-1].end():]
    secs = list(re.finditer(r'<section id="e-(\d+)">.*?</section>\n', t, re.S))
    assert len(secs) == 44
    new = {}
    for m in secs:
        n = O2N[int(m.group(1))]
        s = re.sub(r'<section id="e-\d+">', f'<section id="e-{n}">', m.group(0), count=1)
        s = re.sub(r'<h2><span class="n">\d+</span>', f'<h2><span class="n">{n}</span>', s, count=1)
        new[n] = sysex_old(s)
    return t[:secs[0].start()] + "".join(new[i] for i in range(44)) + t[secs[-1].end():]
rw("docs/POPIS_ENGINU.html", popis)

# 5) site/engines_en.json: klíče = čísla enginů
p = R / "site/engines_en.json"
d = json.loads(p.read_text(encoding="utf-8"))
assert len(d) == 44
d2 = {str(O2N[int(k)]): v for k, v in d.items()}
p.write_text("{\n" + ",\n".join(f'"{k}":{json.dumps(d2[str(k)], ensure_ascii=False)}' for k in range(44)) + "\n}\n", encoding="utf-8", newline="")

# 6) site/data/engines/<id>.json: SysEx podle id enginu
for f in sorted((R / "site/data/engines").glob("*.json")):
    if f.stem not in ID2NEW: continue
    n = ID2NEW[f.stem]
    rw(str(f.relative_to(R)), lambda t: re.sub(r"F0 7D 03 [0-9A-F]{2} F7", f"F0 7D 03 {HEX(n)} F7", t))

# 7) README_<ENGINE>.md: číslo v nadpisu a SysEx
for f in sorted((R / "docs").glob("README_*.md")):
    if f.name == "README_ACRSynth.md": continue
    def fix(t):
        t = re.sub(r"([Ee]ngine) (\d+)\b", lambda m: f"{m.group(1)} {O2N[int(m.group(2))]}", t)
        return sysex_old(t)
    p2 = f; t0 = p2.read_text(encoding="utf-8"); t1 = fix(t0)
    if t1 != t0: p2.write_text(t1, encoding="utf-8", newline=""); print("fixed", f.name)
print("done")
