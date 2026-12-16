#!/usr/bin/env python3
"""Adds the downloaded Commons photos (site/data/photos.json) to the gallery of each engine JSON
(site/data/engines/<id>.json). Idempotent: previous photo entries (file img/photos/...) are replaced.
Photos are placed first, own SVG illustrations after them. Usage: python -I site/tools/add_photos.py [max_per_engine]"""
import json, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
MAXN = int(sys.argv[1]) if len(sys.argv) > 1 else 6
# captions where the file title would mislead (related model, generic photo)
ALT = {
 "Casio Celviano AP620.jpg": ("Casio Celviano AP-620 (related model; the emulated one is the AP-10)", "Casio Celviano AP-620 (příbuzný model; emulovaný je AP-10)"),
 "Eurorack Modular Synthesizer.jpg": ("A Eurorack modular system (generic photo; Plaits is a Eurorack module)", "Eurorackový modulární systém (obecná fotka; Plaits je eurorackový modul)"),
 "Yamaha YM3812.jpg": ("Yamaha YM3812 (OPL2) sound chip, related to the chips in Yamaha keyboards", "Zvukový čip Yamaha YM3812 (OPL2), příbuzný čipům v klávesách Yamaha"),
}
photos = json.loads((ROOT / "site" / "data" / "photos.json").read_text(encoding="utf-8"))
by = {}
for p in photos: by.setdefault(p["engine"], []).append(p)
for eng, lst in by.items():
    f = ROOT / "site" / "data" / "engines" / (eng + ".json")
    if not f.exists(): print("no engine json for", eng); continue
    d = json.loads(f.read_text(encoding="utf-8"))
    g = [x for x in d.get("gallery", []) if not str(x.get("file", "")).startswith("img/photos/")]
    new = []
    for p in lst[:MAXN]:
        title = re.sub(r"\.[A-Za-z]+$", "", p["file"]).replace("_", " ")
        credit = (p["author"] + ", " if p["author"] else "") + p["license"] + ", Wikimedia Commons"
        a = ALT.get(p["file"], (title, title))
        new.append({"file": p["web"], "alt": {"en": a[0], "cs": a[1]}, "credit": credit, "url": p["page"]})
    d["gallery"] = new + g
    f.write_text(json.dumps(d, ensure_ascii=False, indent=1), encoding="utf-8")
    print(eng, len(new), "photos")
