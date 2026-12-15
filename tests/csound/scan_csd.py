# Prohledá stažené sbírky .csd (archive/banks/csound/extracted) a vybere kandidáty
# na nástroje pro engine Csound: hratelné z MIDI, bez souborů, oken a pluginů.
#
# Použití (Windows, z kořene repozitáře):
#   C:\ProgramData\anaconda3\python.exe -I tests\csound\scan_csd.py <extracted> <výstup>
# Výstup: <výstup>/cand/<zdroj>__<jméno>.csd (kandidáti) a <výstup>/scan.csv
# (všechny soubory s důvodem vyřazení). Příklady FLOSS manuálu jsou vložené
# v kapitolách book/*.md – skript je vytáhne podle značek <CsoundSynthesizer>.
import csv
import os
import re
import sys

SRC, OUT = sys.argv[1], sys.argv[2]

MIDI = re.compile(r"\b(massign|cpsmidi|notnum|midinoteon\w*|ampmidi|veloc|pgmassign|cpsmidib|midictrl|ctrl7)\b|-M\s*\d|-+midi-device")
FILES = re.compile(
    r"\b(soundin|diskin2?|mp3in|loscil\w*|flooper\w*|sndwarp\w*|fout\w*|fprints|fprintks|readk\w*|"
    r"sfload|sfplay\w*|fluid\w+|pvsfread|pvoc|lpread|hrtf\w+|ftsamplebank|ftload\w*|ftsave\w*|"
    r"filelen|filesr|filenchnls|directory|dumpk\w*|readf\w*|ATS\w+|lpfreson|convolve|pconvolve|"
    r"ftconv|socksend|sockrecv|OSC\w+|serial\w+|midifilestatus|ftaudio|syncloop|mincer|temposcal|"
    r"filescal|filevalid|readscore|system_i|system)\b|\"[^\"\n]*\.(wav|aiff?|flac|ogg|mp3|sf2|txt|mid|"
    r"pvx|het|lpc|ats|csd|orc|sco|dat|raw|cv)\"|\bGEN0?1\b|ftgen[^\n]*,\s*0?1\s*,\s*\"|^\s*f[^\n;]*\s0?1\s+\"", re.I | re.M)
GUI = re.compile(r"\b(FL\w+|invalue|outvalue|chnget\s*\"_|cabbage\w*)\b|<Cabbage>", re.I)
PLUGIN = re.compile(r"\b(py\w*init|pyrun\w*|pycall\w*|lua_\w+|STK\w+|faust\w+|vst\w+|dssi\w+|"
                    r"ladspa\w*|jack\w+|p5g\w+|wii\w+|cudasynth|websocket|imageload\w*|chuap)\b", re.I)
# (o tom, co knihovna opravdu má, rozhodne až překlad v csound_scan.cpp)
TAG = re.compile(r"<CsoundSynthesizer>.*?</CsoundSynthesizer>", re.S)


def sources():
    for root, _, files in os.walk(SRC):
        rel = os.path.relpath(root, SRC).replace("\\", "/")
        src = rel.split("/")[0].split("_")[0]
        for f in sorted(files):
            p = os.path.join(root, f)
            if f.endswith(".csd"):
                yield src, rel + "/" + f, open(p, encoding="utf-8", errors="replace").read()
            elif f.endswith(".md") and "csound-floss" in rel and "/book/" in "/" + rel + "/":
                text = open(p, encoding="utf-8", errors="replace").read()
                for i, m in enumerate(TAG.finditer(text)):
                    yield src, "%s/%s#%d" % (rel, f, i + 1), m.group(0)


def score_notes(text):
    # i-příkazy ve skóre (kromě f0 / e): nástroj by hrál sám od sebe
    m = re.search(r"<CsScore[^>]*>(.*?)</CsScore>", text, re.S)
    if not m:
        return 0
    body = re.sub(r";[^\n]*", "", m.group(1))
    return len(re.findall(r"^\s*i\s*\"?\w", body, re.M))


def main():
    os.makedirs(os.path.join(OUT, "cand"), exist_ok=True)
    rows, used = [], set()
    for src, name, text in sources():
        orc = re.sub(r";[^\n]*", "", text)
        why = []
        if not MIDI.search(orc):
            why.append("no-midi")
        if FILES.search(orc):
            why.append("files")
        if GUI.search(orc):
            why.append("gui")
        if PLUGIN.search(orc):
            why.append("plugin")
        notes = score_notes(text)
        rows.append([src, name, notes, " ".join(why) or "candidate"])
        if not why:
            base = re.sub(r"[^A-Za-z0-9_-]+", "_", name.split("/")[-1].replace(".csd", "").replace(".md", ""))
            out = "%s__%s.csd" % (src, base)
            k = 2
            while out in used:
                out = "%s__%s_%d.csd" % (src, base, k)
                k += 1
            used.add(out)
            rows[-1].append(out)
            open(os.path.join(OUT, "cand", out), "w", encoding="utf-8", newline="\n").write(text)
    with open(os.path.join(OUT, "scan.csv"), "w", encoding="utf-8", newline="") as f:
        csv.writer(f).writerows([["source", "file", "score_notes", "result", "candidate"]] + rows)
    total = {}
    for r in rows:
        total.setdefault(r[0], [0, 0])
        total[r[0]][0] += 1
        total[r[0]][1] += r[3] == "candidate"
    for s, (n, c) in sorted(total.items()):
        print("%-20s %5d files, %4d candidates" % (s, n, c))


main()
