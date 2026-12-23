#!/usr/bin/env python3
"""Regenerates the engine table in README.md (one row per engine) from docs/PREHLED_ENGINU.html
and site/engines_en.json. Replaces the text between the markers <!-- ENGINES:START --> and <!-- ENGINES:END -->."""
import html, json, pathlib, re
ROOT = pathlib.Path(__file__).resolve().parents[2]
NEEDS = {"nic": "-", "nic (.syx)": "- (optional .syx)", "ROM": "ROM", "obrazy": "disk images", "banky ECW": "ECW banks",
         "sady WAV": "WAV sets", ".sf2": ".sf2", "patche .pat": "GUS patches (.pat)", "moduly .mod": "MOD modules (.mod)",
         # volitelná ROM (engine hraje i bez ní)
         "ROM volitelně (rytmus YM2608)": "ROM optional (YM2608 rhythm)",
         "SF2; ROM volitelně (AWE32.RAW)": ".sf2; ROM optional (AWE32.RAW)",
         "ROM volitelně (SP0256-AL2, SC-01-A; TMS, MEA bez ROM)": "ROM optional (SP0256-AL2, SC-01-A; TMS, MEA without ROM)",
         "ROM volitelně (D-50, M1, JV-880, RD; reface CP: sady vzorků; Mellotron: pásky sad Tape)": "ROM optional (D-50, M1, JV-880, RD; reface CP: sample sets; Mellotron: Tape sets)"}
src = (ROOT / "docs" / "PREHLED_ENGINU.html").read_text(encoding="utf-8")
en = json.loads((ROOT / "site" / "engines_en.json").read_text(encoding="utf-8"))
strip = lambda s: html.unescape(re.sub(r"<[^>]+>", "", s)).strip()
rows = []
for m in re.finditer(r'<tr><td class="n">(\d+)</td><td class="e">(.*?)<code>(.*?)</code></td><td>(.*?)</td><td>(.*?)</td><td>(.*?)</td><td(?: class="r(?:om(?:opt)?)?")?>(.*?)</td></tr>', src, re.S):
    n, name, ident, kind, desc, voices, needs = m.groups()
    needs = strip(needs)
    rows.append(f"| {n} | [{html.unescape(name)}](https://synth.acrnet.eu/en/engines/{ident}.html) | {en[n].replace('|', '/')} | {NEEDS.get(needs, needs)} |")
table = "| # | Engine | What it is | Needs |\n|---|---|---|---|\n" + "\n".join(rows)
p = ROOT / "README.md"
t = p.read_text(encoding="utf-8")
block = "<!-- ENGINES:START -->\n" + table + "\n<!-- ENGINES:END -->"
if "<!-- ENGINES:START -->" in t:
    t = re.sub(r"<!-- ENGINES:START -->.*<!-- ENGINES:END -->", lambda _: block, t, flags=re.S)
else:
    t = re.sub(r"\| # \| Engine \| What it is \| Needs \|\n(?:\|.*\n)+", lambda _: block + "\n", t, count=1)
p.write_text(t, encoding="utf-8")
print(len(rows), "rows")
