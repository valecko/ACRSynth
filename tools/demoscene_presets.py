# -*- coding: utf-8 -*-
"""
Generátor presetů enginu Demoscene (ACRSynth).

- WaveSabre (Falcon, Slaughter): patche se čtou z testovacích projektů Ableton
  (.als) v repozitáři WaveSabre (Tests/WaveSabreConvertTests/Tests, MIT).
  Preset = stopa projektu: parametry syntezátoru (chunk VST = pole float32 +
  int velikost) a řetězec zapnutých efektů WaveSabre za ním na téže stopě,
  plus tempo projektu (Echo počítá zpoždění z tempa).
- Tunefish 4: tovární patche z src/tunefish4/Source/factorypatches.hpp
  (GPL-3.0), jen pojmenované (bez "INIT ...").

Výstup: src/synth/demoscene/demoscenepresets.inc (C++ tabulky).

Použití:
  python -I tools/demoscene_presets.py <WaveSabre-root> <tunefish-root> <výstup.inc> [--list]
"""

import gzip
import os
import re
import struct
import sys
import xml.etree.ElementTree as ET

SYNTHS = {"Falcon": 32, "Slaughter": 42}
# Efekty WaveSabre, které engine umí (Thunder = GSM vzorky přes Windows ACM, vynechán)
EFFECTS = ["Scissor", "Leveller", "Crusher", "Echo", "Smasher", "Chamber", "Twister", "Cathedral"]
MAX_FX = 4

# Projekty (produkce logicoma a testy autorů). Testovací / duplicitní varianty se přeskakují.
# Krátké názvy skladeb pro obecné stopy (testovací projekty přispěvatelů)
SONG_LABELS = {"Arps": "Arps9", "Bare Faced Cheek": "BFCheek", "nhersierhtest": "Test",
               "eladamri-Try_Stopping_abl11_triplet_issue": "Eladamri"}
SKIP_RE = re.compile(r"(cputest|blanktest|compoedit|looppoints|GroupTest|SideChain)", re.I)


def parse_buffer(text):
    raw = bytes.fromhex("".join(text.split()))
    if len(raw) < 8:
        return None
    n = (len(raw) - 4) // 4
    return list(struct.unpack("<%df" % n, raw[: n * 4]))


def device_on(pd):
    on = pd.find("On/Manual")
    return on is None or on.get("Value") == "true"


def read_als(path):
    root = ET.fromstring(gzip.open(path).read())
    ls = root.find("LiveSet")
    tempo_el = ls.find("MasterTrack/DeviceChain/Mixer/Tempo/Manual")
    tempo = int(round(float(tempo_el.get("Value")))) if tempo_el is not None else 120
    out = []
    for track in ls.find("Tracks"):
        if track.tag != "MidiTrack":
            continue
        name = track.find("Name/EffectiveName").get("Value").strip()
        synth = None
        fx = []
        for pd in track.iter("PluginDevice"):
            pn = pd.find(".//PlugName")
            buf = pd.find(".//Buffer")
            if pn is None or buf is None:
                continue
            plug = pn.get("Value")
            params = parse_buffer(buf.text or "")
            if params is None:
                continue
            if synth is None:
                if plug in SYNTHS and device_on(pd):
                    synth = (plug, params)
                continue
            if plug in EFFECTS and device_on(pd) and len(fx) < MAX_FX:
                fx.append((plug, params))
        if synth:
            out.append((name, tempo, synth[0], synth[1], fx))
    return out


def clean_name(s):
    s = re.sub(r"[^\x20-\x7e]", "", s).strip()
    s = re.sub(r"\s+", " ", s)
    return s or "Untitled"


def collect_wavesabre(ws_root):
    tests = os.path.join(ws_root, "Tests", "WaveSabreConvertTests", "Tests")
    presets = {"Falcon": [], "Slaughter": []}
    seen = set()
    for fn in sorted(os.listdir(tests)):
        if not fn.endswith(".als") or SKIP_RE.search(fn):
            continue
        song = os.path.splitext(fn)[0]
        # SabreWulf 02..21 jsou iterace jedné skladby: stejná stopa se bere jen poprvé
        song_base = re.sub(r"\s*\d+$", "", song)
        for name, tempo, plug, params, fx in read_als(os.path.join(tests, fn)):
            name = clean_name(name)
            # Obecný název stopy ("6-Falcon") -> skladba + číslo stopy
            m = re.match(r"^(\d+)-(Falcon|Slaughter)$", name)
            if m:
                label = SONG_LABELS.get(song_base, song_base)[:12]
                name = "%s %s" % (label, m.group(1))
            key = (plug, tuple(round(p, 5) for p in params), tuple((f, tuple(round(p, 5) for p in q)) for f, q in fx))
            if key in seen or (plug, song_base, name) in seen:
                continue
            seen.add(key)
            seen.add((plug, song_base, name))
            presets[plug].append({"name": name, "song": song, "tempo": tempo,
                                  "params": params, "fx": fx})
    return presets


def collect_tunefish(tf_root):
    path = os.path.join(tf_root, "src", "tunefish4", "Source", "factorypatches.hpp")
    text = open(path, encoding="latin-1").read()
    m = re.search(r"TF_FACTORY_PATCHES\[[^\]]*\]\[[^\]]*\]\s*=\s*\{(.*?)\n\};", text, re.S)
    rows = re.findall(r"\{([^{}]*)\}", m.group(1))
    patches = [[float(v) for v in r.replace("\n", " ").split(",") if v.strip()] for r in rows]
    m = re.search(r"TF_FACTORY_PATCH_NAMES\[[^\]]*\]\s*=\s*\{(.*?)\};", text, re.S)
    names = re.findall(r"\"([^\"]*)\"", m.group(1))
    out = []
    for name, params in zip(names, patches):
        if name.startswith("INIT"):
            continue
        out.append({"name": clean_name(name), "params": params})
    return out


def fnum(v):
    s = "%.7gf" % v
    if "." not in s and "e" not in s:
        s = s[:-1] + ".0f"
    return s


def unique_names(lst, key):
    count = {}
    for p in lst:
        count[p[key]] = count.get(p[key], 0) + 1
    taken = set(count)
    used = {}
    for p in lst:
        if count[p[key]] > 1:
            base = p[key]
            while True:
                used[base] = used.get(base, 0) + 1
                cand = "%s %d" % (base, used[base])
                if cand not in taken:
                    break
            taken.add(cand)
            p[key] = cand


def write_inc(path, ws, tf):
    L = []
    L.append("// Generated by tools/demoscene_presets.py - do not edit.")
    L.append("// WaveSabre patches: tracks of the test projects in WaveSabre (MIT),")
    L.append("// Tunefish 4 patches: factorypatches.hpp of Tunefish (GPL-3.0-or-later).")
    L.append("")
    fx_index = {n: i for i, n in enumerate(EFFECTS)}
    for plug in ("Falcon", "Slaughter"):
        lst = ws[plug]
        for i, p in enumerate(lst):
            fx = p["fx"]
            for j, (f, q) in enumerate(fx):
                L.append("static const float %s%dFx%d[] = {%s};" % (plug, i, j, ", ".join(fnum(v) for v in q)))
            if fx:
                L.append("static const TDemosceneFx %s%dFx[] = {%s};" % (
                    plug, i, ", ".join("{TDemosceneFxType::%s, %s%dFx%d, %d}" % (f, plug, i, j, len(q))
                                       for j, (f, q) in enumerate(fx))))
            L.append("static const float %s%dParams[] = {%s};" % (plug, i, ", ".join(fnum(v) for v in p["params"])))
        L.append("static const TDemoscenePatch %sPatches[] = {" % plug)
        for i, p in enumerate(lst):
            fx = "%s%dFx" % (plug, i) if p["fx"] else "nullptr"
            L.append("\t{\"%s\", \"%s\", %d, %s%dParams, %d, %s, %d}," % (
                p["name"].replace("\"", "'"), p["song"], p["tempo"], plug, i, len(p["params"]), fx, len(p["fx"])))
        L.append("};")
        L.append("")
    L.append("static const float TunefishParams[][%d] = {" % len(tf[0]["params"]))
    for p in tf:
        L.append("\t{%s}," % ", ".join(fnum(v) for v in p["params"]))
    L.append("};")
    L.append("static const char* const TunefishNames[] = {")
    for p in tf:
        L.append("\t\"%s\"," % p["name"].replace("\"", "'"))
    L.append("};")
    L.append("")
    open(path, "w", encoding="ascii", newline="\n").write("\n".join(L))


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 1
    ws = collect_wavesabre(sys.argv[1])
    tf = collect_tunefish(sys.argv[2])
    for plug in ws:
        unique_names(ws[plug], "name")
    unique_names(tf, "name")
    if "--list" in sys.argv:
        for plug, lst in ws.items():
            print("%s: %d" % (plug, len(lst)))
            for p in lst:
                print("  %-24s %-16s %3d bpm  fx=%s" % (p["name"], p["song"], p["tempo"], ",".join(f for f, _ in p["fx"])))
        print("Tunefish: %d" % len(tf))
        print("  " + ", ".join(p["name"] for p in tf))
    write_inc(sys.argv[3], ws, tf)
    return 0


if __name__ == "__main__":
    sys.exit(main())
