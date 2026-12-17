# Přečíslování enginů v kódu podle nového pořadí (NEW). Jednorázový nástroj z 2026-12-17:
# přeskládá výčet TSynth, ENUM v config.h, profily v controllermap.cpp a seznam názvů v testu.
# Použití: python -I tests/renumber/renumber_code.py <kořen projektu>
import re, sys, pathlib
R = pathlib.Path(sys.argv[1])
OLD = ["MT32","SoundFont","Hammond","Dexed","OPL3","MiniSynth","Open303","Plaits","Amy","JV880","Physical","EPiano","Stk",
       "Aeolus","JX10","Obxd","Piano","Imfc","SC55","SoundScape","OPL4","SID","Chips","Theremin","Sampler","AudioPCI","FMChips",
       "Granular","Vector","Faust","Tape","Bristol","TX81Z","CZ101","GZ70SP","XG","TG100","Pd","Combo","HomeKeys","Ensoniq",
       "SC88","Guitar","Csound"]
NEW = ["MT32","SoundFont",
       "AudioPCI","GZ70SP","OPL4","SC55","SC88","SoundScape","TG100","XG",
       "Ensoniq","HomeKeys","JV880",
       "EPiano","Piano",
       "Aeolus","Combo","Hammond",
       "Bristol","CZ101","JX10","MiniSynth","Obxd","Open303","Vector",
       "Dexed","FMChips","Imfc","OPL3","TX81Z",
       "Chips","SID",
       "Faust","Guitar","Physical","Stk",
       "Amy","Plaits",
       "Granular","Sampler",
       "Tape","Theremin",
       "Csound","Pd"]
assert sorted(OLD) == sorted(NEW) and len(NEW) == 44
NAMES = {"MT32":"MT-32","SoundFont":"SoundFont","Hammond":"Hammond","Dexed":"DX7","OPL3":"OPL3","MiniSynth":"MiniSynth",
 "Open303":"Open303","Plaits":"Plaits","Amy":"AMY","JV880":"JV-880","Physical":"Physical","EPiano":"ePiano","Stk":"STK",
 "Aeolus":"Aeolus","JX10":"JX10","Obxd":"OB-Xd","Piano":"Piano","Imfc":"IMFC","SC55":"SC-55","SoundScape":"SoundScape",
 "OPL4":"OPL4","SID":"SID","Chips":"Chips","Theremin":"Theremin","Sampler":"Sampler","AudioPCI":"AudioPCI","FMChips":"FM Chips",
 "Granular":"Granular","Vector":"Vector","Faust":"Faust","Tape":"Tape","Bristol":"Bristol","TX81Z":"TX81Z","CZ101":"CZ-101",
 "GZ70SP":"GZ-70SP","XG":"XG","TG100":"TG100","Pd":"Pd","Combo":"Combo","HomeKeys":"Home Keys","Ensoniq":"Ensoniq",
 "SC88":"SC-88","Guitar":"Guitar","Csound":"Csound"}

def rw(rel, fn):
    p = R / rel; t = p.read_text(encoding="utf-8"); n = fn(t)
    assert n != t, rel
    p.write_text(n, encoding="utf-8", newline="")

# 1) synth.h: výčet TSynth
def synth(t):
    m = re.search(r"enum class TSynth\s*\{(.*?)\};", t, re.S)
    lines = []
    for i, e in enumerate(NEW):
        extra = " // only built with JV880=1 (ACRSYNTH_JV880)" if e == "JV880" else ""
        lines.append(f"\t{e + ',':<11}// {i}{extra}")
    return t[:m.start(1)] + "\n" + "\n".join(lines) + "\n" + t[m.end(1):]
rw("include/synth/synth.h", synth)

# 2) config.h: ENUM_SYSTEMDEFAULTSYNTH ve stejném pořadí
def config(t):
    m = re.search(r"(#define ENUM_SYSTEMDEFAULTSYNTH\(ENUM\) \\\n)((?:\t\tENUM\([^\n]*\n)+)", t)
    ent = dict(re.findall(r"ENUM\((\w+), (\w+)\)", m.group(2)))
    assert sorted(ent) == sorted(NEW)
    body = []
    for i, e in enumerate(NEW):
        s = f"\t\tENUM({e}, {ent[e]})"
        body.append(s + (" " * max(1, 36 - len(s.expandtabs(4)))) + "\\" if i < len(NEW) - 1 else s)
    return t[:m.start(2)] + "\n".join(body) + "\n" + t[m.end(2):]
rw("include/config.h", config)

# 3) controllermap.cpp: profily s TSynth, nové pořadí a čísla v komentářích
def cmap(t):
    t = t.replace("\t\t// 21 SID, 22 Chips, 23 Theremin: enginy z jiných podsessionů, zde jen prázdné\n", "")
    a = t.index("const CControllerMap::TProfile Profiles[] = {\n") + len("const CControllerMap::TProfile Profiles[] = {\n")
    b = t.index("\n\t};\n", a)
    region = t[a:b]
    starts = [m.start() for m in re.finditer(r"^\t\t// (\d+) ", region, re.M)]
    assert len(starts) == 44, len(starts)
    blocks = {}
    for k, s in enumerate(starts):
        blk = region[s:starts[k + 1] if k + 1 < len(starts) else len(region)].rstrip("\n")
        old = int(re.match(r"\t\t// (\d+) ", blk).group(1))
        e = OLD[old]
        blk = re.sub(r"^\t\t// \d+ ", f"\t\t// {NEW.index(e)} ", blk, count=1)
        i = blk.index("\n\t\t{{")
        blk = blk[:i] + f"\n\t\t{{TSynth::{e},\n\t\t {{" + blk[i + 5:]
        blocks[e] = blk
    region = "\n\n".join(blocks[e] for e in NEW)
    t = t[:a] + region + t[b:]
    t = t.replace("\t// Pořadí podle TSynth (include/synth/synth.h)\n",
                  "\t// Každý profil nese svůj TSynth, pořadí tu nehraje roli (seřazeno jako TSynth)\n")
    t = t.replace("static_cast<unsigned>(TSynth::Csound) + 1", "static_cast<unsigned>(LastSynth) + 1")
    return t
rw("src/controllermap.cpp", cmap)

# 4) test: názvy v pořadí TSynth
def test(t):
    m = re.search(r"const char\* const Engines\[\] = \{.*?\};", t, re.S)
    names = ", ".join(f'"{NAMES[e]}"' for e in NEW)
    t = t[:m.start()] + "const char* const Engines[] = {" + names + "};" + t[m.end():]
    return t.replace("e <= static_cast<unsigned>(TSynth::Csound)", "e <= static_cast<unsigned>(LastSynth)")
rw("tests/infoscreen/controllermap_test.cpp", test)
print("OK")
