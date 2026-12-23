#!/usr/bin/env python3
"""Builds the ACRSynth website (en + cs) into site/public/.
Engine table: Czech rows are parsed from docs/PREHLED_ENGINU.html, English
descriptions come from site/engines_en.json.  Usage: python site/build_site.py [version]"""
import html, json, re, sys, pathlib, datetime

ROOT = pathlib.Path(__file__).resolve().parent
PROJ = ROOT.parent
OUT = ROOT / "public"
REPO = "https://github.com/valecko/ACRSynth"
NAME = "ACR MultiSynth"   # presentation name (internal name stays ACRSynth); change here only
version = sys.argv[1] if len(sys.argv) > 1 else None   # e.g. "2026-12-16 13-50"

KIND = {"emulace":"emulation","vzorky":"samples","varhany":"organ","čip":"chip","analog":"analog",
 "makrooscilátor":"macro oscillator","analog + FM":"analog + FM","fyzikální":"physical modelling",
 "fyzikální + FM":"physical + FM","vlastní DSP":"custom DSP","granulární":"granular","vektorová":"vector",
 "programovatelný":"programmable","fázové zkreslení":"phase distortion",
 "MAME (68000 + ES5505 + ES5510)":"emulation","LA syntéza":"LA synthesis","efekt":"effect",
 "perkusní syntéza":"percussion synthesis","demoscéna":"demoscene"}
NEEDS = {"nic":"nothing","nic (.syx)":"nothing (.syx)","obrazy":"disk images","banky ECW":"ECW banks",
 "sady WAV":"WAV sets","patche .pat":"GUS patches (.pat)",
 "moduly .mod":"MOD modules (.mod)","PCM ROM":"PCM ROM",
 "nic (D-50, M1: ROM)":"nothing (D-50, M1: ROM)",
 "ROM volitelně (rytmus YM2608)":"ROM optional (YM2608 rhythm)",
 "SF2; ROM volitelně (AWE32.RAW)":"SF2; ROM optional (AWE32.RAW)",
 "ROM volitelně (SP0256-AL2, SC-01-A; TMS, MEA bez ROM)":"ROM optional (SP0256-AL2, SC-01-A; TMS, MEA without ROM)",
 "ROM volitelně (D-50, M1, JV-880, RD; reface CP: sady vzorků; Mellotron: pásky sad Tape)":"ROM optional (D-50, M1, JV-880, RD; reface CP: sample sets; Mellotron: Tape sets)"}
VOICES = {"vše":"all","všechny klávesy":"all keys","podle patche":"per patch","podle .csd":"per .csd",
 "6 strun (12)":"6 strings (12)","32 částí":"32 parts"}

def parse_engines():
    src = (PROJ / "docs" / "PREHLED_ENGINU.html").read_text(encoding="utf-8")
    en = json.loads((ROOT / "engines_en.json").read_text(encoding="utf-8"))
    rows = []
    for m in re.finditer(r"<tr><td class=\"n\">(\d+)</td><td class=\"e\">(.*?)<code>(.*?)</code></td>"
                         r"<td>(.*?)</td><td>(.*?)</td><td>(.*?)</td><td(?: class=\"r(?:om(?:opt)?)?\")?>(.*?)</td></tr>", src, re.S):
        n, name, ident, kind, desc, voices, needs = m.groups()
        strip = lambda s: html.unescape(re.sub(r"<[^>]+>", "", s)).strip()
        kind, desc, voices, needs = map(strip, (kind, desc, voices, needs))
        rom = "ROM" in needs or "ECW" in needs
        romopt = "volitelně" in needs  # ROM není povinná, engine hraje i bez ní
        rows.append(dict(n=int(n), name=html.unescape(name), id=ident, rom=rom, romopt=romopt,
            cs=dict(kind=kind, desc=desc, voices=voices, needs=needs),
            en=dict(kind=KIND.get(kind, kind), desc=en[n], voices=VOICES.get(voices, voices),
                    needs="ROM" if needs == "ROM" else NEEDS.get(needs, needs))))
    return rows

T = {
"en": dict(lang="en", other="cs", other_name="Česky", title="ACRSynth - a multi-engine MIDI synthesizer for Raspberry Pi",
 nav=["Engines","Controls","Download","Hardware"],
 tag="One box, {n} synthesizer engines.",
 lead="ACRSynth turns a Raspberry Pi 3 with an MT32 hat into a bare-metal MIDI synthesizer with {n} switchable sound engines: "
      "Roland and Yamaha emulations, organs, FM, analog, chips, samplers, physical models and programmable engines (Pure Data, Csound). "
      "It extends <a href=\"https://github.com/dwhinham/mt32-pi\">mt32-pi</a>. Only one engine runs at a time and it gets the whole CPU and all the RAM.",
 dl_h="Download", dl_win="Windows version (zip)", dl_src="Source code on GitHub", dl_rel="All releases",
 dl_p="The Windows build lets you try every engine on a PC. The package contains the program and the folder structure with README files "
      "showing where to put your own ROMs and sound banks. ROMs are not included and are never distributed with ACRSynth.",
 ver="Latest version", nover="Releases will appear on GitHub.",
 hw_h="Hardware", hw="Raspberry Pi 3, MT32 hat (MIDI IN, Burr-Brown DAC on I2S, SSD1306 128x32 OLED). "
   "The synthesizer is played and controlled from a MIDI keyboard: knobs on CC 20-27, faders on CC 70-78. "
   "A 320x240 info screen can be shown on the video output (and next to the hat in the Windows version).",
 ctl_h="Controls", ctl=["<b>Button 1</b> selects engine, then variant, then preset. <b>3 / 4</b> move down / up, <b>2</b> switches the OLED page.",
   "<b>Program change</b> changes the preset. Knobs (CC 20-27) and faders (CC 70-78) control the engine parameters.",
   "An engine can be selected by SysEx <code>F0 7D 03 xx F7</code> (xx = engine number in hex). The engine at power-on is set by <code>default_synth</code> in <code>mt32-pi.cfg</code>.",
   "Windows version: keys 1-4 and arrows."],
 eng_h="Sound engines", eng_p="Engines marked <span class=\"rom\">ROM</span> need ROMs or other non-distributable data that you copy to the SD card (or the Windows folder) yourself. Without them the engine stays in the menu with a short note on what is missing. Engines marked <span class=\"romopt\">ROM optional</span> play without ROMs and can do more with them.",
 cols=["#","Engine","Type","What it is","Voices","Needs"], lic="Licensed under GPLv2+ like the projects it builds on (mt32-pi, setBfree, Munt, FluidSynth and others).",
 upd="Generated",
 e=dict(back="All engines", what="What it does", origin="Where it comes from", ctl="Controls", knobs="Knobs (CC 20-27)",
  faders="Faders (CC 70-78)", cc="MIDI controllers", variants="Variants / subtypes", buttons="Buttons and display",
  rom="ROM and data files", notes="Notes", credits="Credits", c_cols=["Component","Author","Licence"], none="-",
  nopage="Details coming soon.", photo="Photo", gallery="Photo gallery")),
"cs": dict(lang="cs", other="en", other_name="English", title="ACRSynth - víceenginový MIDI syntezátor pro Raspberry Pi",
 nav=["Enginy","Ovládání","Stažení","Hardware"],
 tag="Jedna krabička, {n} syntezátorových enginů.",
 lead="ACRSynth udělá z Raspberry Pi 3 s MT32 hatem bare-metal MIDI syntezátor s {n} přepínatelnými zvukovými enginy: "
      "emulace Roland a Yamaha, varhany, FM, analog, čipy, samplery, fyzikální modely a programovatelné enginy (Pure Data, Csound). "
      "Rozšiřuje <a href=\"https://github.com/dwhinham/mt32-pi\">mt32-pi</a>. Najednou běží jen jeden engine a má celý výkon i celou RAM.",
 dl_h="Stažení", dl_win="Windows verze (zip)", dl_src="Zdrojové kódy na GitHubu", dl_rel="Všechny releasy",
 dl_p="Windows verze umožní vyzkoušet všechny enginy na PC. Balíček obsahuje program a strukturu složek s README, "
      "kam si uživatel nahraje vlastní ROM a banky zvuků. ROM v balíčku nejsou a ACRSynth je nikdy nešíří.",
 ver="Poslední verze", nover="Releasy se objeví na GitHubu.",
 hw_h="Hardware", hw="Raspberry Pi 3, MT32 hat (MIDI IN, DAC Burr-Brown na I2S, OLED SSD1306 128x32). "
   "Hraje a ovládá se z MIDI klávesnice: knoby na CC 20-27, táhla na CC 70-78. "
   "Informační displej 320x240 je na video výstupu (ve Windows vedle hatu).",
 ctl_h="Ovládání", ctl=["<b>Tlačítko 1</b> vybírá engine, pak variantu, pak preset. <b>3 / 4</b> posouvají dolů / nahoru, <b>2</b> přepíná stránku OLED.",
   "<b>Program change</b> mění preset. Knoby (CC 20-27) a táhla (CC 70-78) ovládají parametry enginu.",
   "Engine lze přepnout SysExem <code>F0 7D 03 xx F7</code> (xx = číslo enginu hexadecimálně). Po zapnutí ho určuje <code>default_synth</code> v <code>mt32-pi.cfg</code>.",
   "Windows verze: klávesy 1-4 a šipky."],
 eng_h="Zvukové enginy", eng_p="Enginy označené <span class=\"rom\">ROM</span> potřebují ROM nebo jiná nešiřitelná data, která si uživatel nahraje na SD kartu (nebo do složky ve Windows) sám. Bez nich engine zůstane v menu s krátkým důvodem. Enginy označené <span class=\"romopt\">ROM volitelně</span> hrají i bez ROM, s ROM umí víc.",
 cols=["#","Engine","Druh","Co to je","Hlasy","Potřebuje"], lic="Licence GPLv2+ jako projekty, na kterých staví (mt32-pi, setBfree, Munt, FluidSynth a další).",
 upd="Vygenerováno",
 e=dict(back="Všechny enginy", what="Co dělá", origin="Z čeho vznikl", ctl="Ovládání", knobs="Knoby (CC 20-27)",
  faders="Táhla (CC 70-78)", cc="MIDI kontrolery", variants="Varianty / subtypy", buttons="Tlačítka a displej",
  rom="ROM a datové soubory", notes="Poznámky", credits="Credits", c_cols=["Součást","Autor","Licence"], none="-",
  nopage="Podrobnosti brzy.", photo="Foto", gallery="Fotogalerie")),
}

# Google Analytics 4 (loaded only after the visitor accepts). Put the measurement ID (G-XXXXXXXXXX) into site/analytics_id.txt.
_ga = ROOT / "analytics_id.txt"
GA_ID = _ga.read_text(encoding="utf-8").strip() if _ga.exists() else ""
CONSENT = {
 "en": ("This site uses Google Analytics (cookies) to count visits. No ads. Do you agree?", "Accept", "Decline", "Cookie settings"),
 "cs": ("Tento web používá Google Analytics (cookies) k počítání návštěv. Žádná reklama. Souhlasíte?", "Souhlasím", "Odmítnout", "Nastavení cookies"),
}

def analytics(lang):
    if not GA_ID: return ""
    msg, yes, no, setting = CONSENT[lang]
    return f"""<div id="cb" hidden><span>{msg}</span> <button id="cb-y">{yes}</button> <button id="cb-n">{no}</button></div>
<script>(function(){{var ID="{GA_ID}",K="acr_consent",cb=document.getElementById("cb");
function load(){{if(window.gtag)return;window.dataLayer=window.dataLayer||[];window.gtag=function(){{dataLayer.push(arguments)}};
var s=document.createElement("script");s.async=1;s.src="https://www.googletagmanager.com/gtag/js?id="+ID;document.head.appendChild(s);
gtag("js",new Date());gtag("config",ID,{{anonymize_ip:true}});}}
function set(v){{try{{localStorage.setItem(K,v)}}catch(e){{}}cb.hidden=true;if(v==="y")load();}}
var v=null;try{{v=localStorage.getItem(K)}}catch(e){{}}
if(v==="y")load();else if(v!=="n")cb.hidden=false;
document.getElementById("cb-y").onclick=function(){{set("y")}};document.getElementById("cb-n").onclick=function(){{set("n")}};
var l=document.getElementById("cb-open");if(l)l.onclick=function(e){{e.preventDefault();cb.hidden=false}};}})();</script>"""

def cookie_link(lang):
    return f' <a href="#" id="cb-open">{CONSENT[lang][3]}</a>' if GA_ID else ""

def _rename(o):
    if isinstance(o, str): return o.replace("ACRSynth", NAME)
    if isinstance(o, list): return [_rename(x) for x in o]
    if isinstance(o, dict): return {k: _rename(v) for k, v in o.items()}
    return o
T = _rename(T)

CSS = """:root{--fg:#1d1d1f;--muted:#6e6e73;--line:#e3e3e8;--head:#f5f5f7;--accent:#0b5cad;--rom:#a3460a;--bg:#fff}
@media(prefers-color-scheme:dark){:root{--fg:#e8e8ed;--muted:#a1a1a6;--line:#38383d;--head:#1c1c1e;--accent:#4da3ff;--rom:#ff9f5a;--bg:#000}}
*{box-sizing:border-box}body{font:16px/1.55 system-ui,"Segoe UI",sans-serif;color:var(--fg);background:var(--bg);margin:0}
a{color:var(--accent)}header,main,footer{max-width:1100px;margin:0 auto;padding:0 1rem}
nav{display:flex;gap:1.2rem;flex-wrap:wrap;align-items:center;padding:1rem 0;border-bottom:1px solid var(--line)}
nav .brand{font-weight:700;font-size:1.2rem;margin-right:auto;text-decoration:none;color:var(--fg)}
.hero{padding:3rem 0 1.5rem}.hero h1{font-size:2.3rem;line-height:1.15;margin:0 0 1rem}.hero p{font-size:1.1rem;max-width:46em;color:var(--muted)}
.btns{display:flex;gap:.8rem;flex-wrap:wrap;margin:1.2rem 0}.btn{display:inline-block;padding:.6rem 1.1rem;border-radius:8px;border:1px solid var(--accent);text-decoration:none;font-weight:600}
.btn.p{background:var(--accent);color:var(--bg)}h2{font-size:1.5rem;margin:2.5rem 0 .6rem;border-bottom:1px solid var(--line);padding-bottom:.2rem}
table{border-collapse:collapse;width:100%;font-size:.92rem}th,td{text-align:left;padding:.4rem .6rem;border-bottom:1px solid var(--line);vertical-align:top}
th{background:var(--head);font-size:.8rem}td.n{color:var(--muted);text-align:right;width:2.5rem}td.e{font-weight:600;white-space:nowrap}
td.e code{display:block;font-weight:400;color:var(--muted);font-size:.78rem}.rom{color:var(--rom);font-weight:600}.romopt{color:var(--rom);font-style:italic}
.gal{display:grid;grid-template-columns:repeat(auto-fill,minmax(260px,1fr));gap:1rem}figure{margin:0}.gal img{height:190px;object-fit:cover}.gal img[src$=".svg"]{height:auto}figure img{width:100%;height:auto;border-radius:8px;border:1px solid var(--line)}figcaption{font-size:.8rem;color:var(--muted)}
h1 small{color:var(--muted);font-weight:400}.lead2{font-size:1.1rem;color:var(--muted)}h3{margin:1.2rem 0 .3rem}.pn{display:flex;justify-content:space-between;margin-top:2rem}
#cb{position:fixed;left:0;right:0;bottom:0;background:var(--head);border-top:1px solid var(--line);padding:.7rem 1rem;display:flex;gap:.8rem;flex-wrap:wrap;align-items:center;z-index:9}#cb[hidden]{display:none}#cb button{padding:.35rem .9rem;border-radius:6px;border:1px solid var(--accent);background:var(--bg);color:var(--fg);cursor:pointer}#cb-y{background:var(--accent)!important;color:var(--bg)!important}
code{font:.88em ui-monospace,Consolas,monospace}.tw{overflow-x:auto}footer{color:var(--muted);font-size:.85rem;padding:2rem 1rem}
"""

DATA = ROOT / "data" / "engines"

def has_page(r):
    return (DATA / (r["id"] + ".json")).exists()

def esc(x): return html.escape(x)

def engine_page(lang, r, rows):
    t = T[lang]; e = t["e"]
    d = json.loads((DATA / (r["id"] + ".json")).read_text(encoding="utf-8"))
    L = d[lang]; c = L["controls"]
    imgs = d.get("gallery") or ([d["image"]] if d.get("image") else [])
    figs = []
    for img in imgs:
        f = img.get("svg") or img.get("file")
        cap = esc(img["alt"][lang]) if isinstance(img.get("alt"), dict) else ""
        credit = ""
        if img.get("credit"):
            u = img.get("url")
            credit = f' - {e["photo"]}: ' + (f'<a href="{esc(u)}">{esc(img["credit"])}</a>' if u else esc(img["credit"]))
        figs.append(f'<figure><img src="../../{esc(f)}" alt="{cap}" loading="lazy"><figcaption>{cap}{credit}</figcaption></figure>')
    fig = ""
    gallery = f'<h2>{e["gallery"]}</h2><div class="gal">{"".join(figs)}</div>' if figs else ""
    ul = lambda items: "<ul>" + "".join(f"<li>{esc(i)}</li>" for i in items) + "</ul>"
    sec = lambda h, body: f"<h3>{h}</h3>{body}" if body else ""
    ccs = ""
    if c.get("cc"):
        ccs = "<table><tbody>" + "".join(f"<tr><td><code>{esc(a)}</code></td><td>{esc(b)}</td></tr>" for a, b in c["cc"]) + "</tbody></table>"
    cred = "".join(f'<tr><td>{(f"<a href={chr(34)}{esc(u)}{chr(34)}>{esc(n)}</a>" if u else esc(n))}</td><td>{esc(a)}</td><td>{esc(l)}</td></tr>'
                   for n, a, l, u in L["credits"])
    body = f"""<h1>{esc(r["name"])} <small>#{r["n"]}</small></h1><p class="lead2">{esc(L["summary"])}</p>
<h2>{e["what"]}</h2>{"".join(f"<p>{esc(x)}</p>" for x in L["what"])}
<h2>{e["origin"]}</h2>{"".join(f"<p>{esc(x)}</p>" for x in L["origin"])}
{gallery}
<h2>{e["ctl"]}</h2>
{sec(e["rom"], f"<p>{esc(c['rom'])}</p>" if c.get("rom") else "")}
{sec(e["variants"], ul(c["variants"]) if c.get("variants") else "")}
{sec(e["knobs"], ul(c["knobs"]) if c.get("knobs") else "")}
{sec(e["faders"], ul(c["faders"]) if c.get("faders") else "")}
{sec(e["cc"], ccs)}
{sec(e["buttons"], f"<p>{esc(c['buttons'])}</p>" if c.get("buttons") else "")}
{sec(e["notes"], ul(c["notes"]) if c.get("notes") else "")}
<h2>{e["credits"]}</h2><table><thead><tr>{"".join(f"<th>{x}</th>" for x in e["c_cols"])}</tr></thead><tbody>{cred}</tbody></table>"""
    i = rows.index(r)
    pn = ""
    if i > 0 and has_page(rows[i-1]): pn += f'<a href="{rows[i-1]["id"]}.html">&larr; {esc(rows[i-1]["name"])}</a> '
    if i + 1 < len(rows) and has_page(rows[i+1]): pn += f'<a href="{rows[i+1]["id"]}.html">{esc(rows[i+1]["name"])} &rarr;</a>'
    other = f'<a href="../../{t["other"]}/engines/{r["id"]}.html">{t["other_name"]}</a>'
    return f"""<!DOCTYPE html>
<html lang="{lang}"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>{esc(r["name"])} - {NAME}</title><meta name="description" content="{esc(L["summary"])}">
<link rel="alternate" hreflang="en" href="../../en/engines/{r["id"]}.html"><link rel="alternate" hreflang="cs" href="../../cs/engines/{r["id"]}.html">
<link rel="stylesheet" href="../../style.css"></head><body>
<header><nav><a class="brand" href="../">{NAME}</a><a href="../#engines">{e["back"]}</a>{other}</nav></header>
<main>{body}<p class="pn">{pn}</p></main><footer>{t["lic"]}{cookie_link(lang)}</footer>{analytics(lang)}</body></html>"""

def page(lang, rows):
    t = T[lang]; n = len(rows)
    ids = ["engines", "controls", "download", "hardware"]
    nav = "".join(f'<a href="#{i}">{html.escape(x)}</a>' for i, x in zip(ids, t["nav"]))
    trs = "".join(
        f'<tr><td class="n">{r["n"]}</td><td class="e">{(f'<a href="engines/{r["id"]}.html">' + html.escape(r["name"]) + '</a>') if has_page(r) else html.escape(r["name"])}<code>{r["id"]}</code></td>'
        f'<td>{html.escape(r[lang]["kind"])}</td><td>{html.escape(r[lang]["desc"])}</td><td>{html.escape(r[lang]["voices"])}</td>'
        f'<td{" class=romopt" if r["romopt"] else " class=rom" if r["rom"] else ""}>{html.escape(r[lang]["needs"])}</td></tr>' for r in rows)
    th = "".join(f"<th>{c}</th>" for c in t["cols"])
    ctl = "".join(f"<li>{c}</li>" for c in t["ctl"])
    if version:
        tag = "v" + version.replace(" ", "-")  # git tag cannot contain a space
        win = f"{REPO}/releases/download/{tag}/ACRSynth-{version.replace(' ', '_')}-windows.zip"
        verline = f'<p>{t["ver"]}: <b>{version}</b></p>'
        main_btn = f'<a class="btn p" href="{win}">{t["dl_win"]}</a>'
    else:
        verline = f'<p>{t["nover"]}</p>'; main_btn = ""
    rel = f'<a class="btn" href="{REPO}/releases">{t["dl_rel"]}</a>'
    src = f'<a class="btn" href="{REPO}">{t["dl_src"]}</a>'
    other = f'<a href="../{t["other"]}/">{t["other_name"]}</a>'
    return f"""<!DOCTYPE html>
<html lang="{lang}"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>{t["title"]}</title><meta name="description" content="{html.escape(t["tag"].format(n=n))}">
<link rel="alternate" hreflang="en" href="../en/"><link rel="alternate" hreflang="cs" href="../cs/">
<link rel="stylesheet" href="../style.css"></head><body>
<header><nav><a class="brand" href="#">{NAME}</a>{nav}{other}</nav>
<div class="hero"><h1>{t["tag"].format(n=n)}</h1><p>{t["lead"].format(n=n)}</p>
<div class="btns">{main_btn}{rel}{src}</div></div></header>
<main>
<h2 id="engines">{t["eng_h"]}</h2><p>{t["eng_p"]}</p>
<div class="tw"><table><thead><tr>{th}</tr></thead><tbody>{trs}</tbody></table></div>
<h2 id="controls">{t["ctl_h"]}</h2><ul>{ctl}</ul>
<h2 id="download">{t["dl_h"]}</h2>{verline}<p>{t["dl_p"]}</p><div class="btns">{main_btn}{rel}{src}</div>
<h2 id="hardware">{t["hw_h"]}</h2><p>{t["hw"]}</p>
</main><footer>{t["lic"]}<br>{t["upd"]} {datetime.date.today().isoformat()}{cookie_link(lang)}</footer>{analytics(lang)}</body></html>"""

def main():
    rows = parse_engines()
    for lang in ("en", "cs"):
        d = OUT / lang; d.mkdir(parents=True, exist_ok=True)
        (d / "index.html").write_text(page(lang, rows), encoding="utf-8")
        (d / "engines").mkdir(exist_ok=True)
        for r in rows:
            if has_page(r):
                (d / "engines" / (r["id"] + ".html")).write_text(engine_page(lang, r, rows), encoding="utf-8")
    (OUT / "style.css").write_text(CSS, encoding="utf-8")
    # root page: English is the default, Czech browsers are redirected
    (OUT / "index.html").write_text("""<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<title>ACR MultiSynth</title><link rel="canonical" href="en/"><meta http-equiv="refresh" content="0;url=en/">
<script>if((navigator.language||"").toLowerCase().startsWith("cs"))location.replace("cs/");</script></head>
<body><a href="en/">English</a> | <a href="cs/">Česky</a></body></html>""", encoding="utf-8")
    print(f"{len(rows)} engines -> {OUT}")

main()
