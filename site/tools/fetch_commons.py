#!/usr/bin/env python3
"""Verifies licences of candidate Wikimedia Commons files (site/data/image_candidates/*.md) through the
Commons API and downloads those that are CC0 / public domain / CC BY / CC BY-SA.
Originals (only with --originals) -> archive/doc/site-images/<engine>/, 960 px web copies -> site/public/img/photos/<engine>/.
Writes site/data/photos.json (engine, file, author, licence, page URL, local paths) and
site/data/photos_rejected.md.  Usage: python -I site/tools/fetch_commons.py [--dry]"""
import json, re, sys, time, urllib.parse, urllib.request, pathlib, html

ROOT = pathlib.Path(__file__).resolve().parents[2]
CAND = ROOT / "site" / "data" / "image_candidates"
ARCH = ROOT / "archive" / "doc" / "site-images"
PUB = ROOT / "site" / "public" / "img" / "photos"
API = "https://commons.wikimedia.org/w/api.php"
UA = {"User-Agent": "SiteImageArchiver/1.0 (open-source project website; image licence check)"}
OK_LIC = re.compile(r"^(CC0|Public domain|PD|CC BY(-SA)? [0-9])", re.I)
SKIP = re.compile(r"logo|\.ogg$", re.I)
DRY = "--dry" in sys.argv
ORIG = "--originals" in sys.argv   # originals are big and upload.wikimedia.org rate-limits (HTTP 429); off by default

def get(url, binary=False):
    for i in range(6):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60) as r:
                d = r.read(); return d if binary else d.decode("utf-8")
        except Exception as ex:
            time.sleep(90 * (i + 1) if "429" in str(ex) else 3 * (i + 1)); err = ex
    raise err

def candidates():
    out = {}  # (engine, filename)
    for f in sorted(CAND.glob("*.md")):
        eng = None
        for line in f.read_text(encoding="utf-8").splitlines():
            m = re.match(r"##\s+([a-z0-9]+)\s+\(\d+\)", line)
            if m: eng = m.group(1)
            row = re.match(r"\|\s*([a-z0-9]+)\s*\|", line)
            e = row.group(1) if row and row.group(1) not in ("Engine", "Subject") else eng
            if not e: continue
            names = re.findall(r"File:([^\s;)|`]+?\.(?:jpe?g|png|svg|JPG|JPEG|PNG|webp))", line, re.I)
            names += re.findall(r"`([^`]+\.(?:jpe?g|png|svg|JPG|PNG))`", line, re.I)
            for n in names:
                n = urllib.parse.unquote(n).replace("_", " ").strip(",.")
                if not SKIP.search(n): out[(e, n)] = 1
    return sorted(out)

def main():
    cands = candidates()
    titles = sorted({n for _, n in cands})
    info = {}
    for i in range(0, len(titles), 40):
        chunk = titles[i:i + 40]
        q = urllib.parse.urlencode({"action": "query", "format": "json", "prop": "imageinfo", "iiprop": "url|size|mime|extmetadata",
                                    "iiurlwidth": 960, "titles": "|".join("File:" + t for t in chunk)})
        j = json.loads(get(API + "?" + q))
        for p in j["query"]["pages"].values():
            if "imageinfo" in p:
                info[p["title"][5:]] = p["imageinfo"][0]
        time.sleep(3)
    photos, rejected, seen = [], [], set()
    for eng, name in cands:
        ii = info.get(name)
        if not ii: rejected.append((eng, name, "not found on Commons")); continue
        md = ii["extmetadata"]
        lic = md.get("LicenseShortName", {}).get("value", "")
        author = html.unescape(re.sub(r"<[^>]+>", "\n", md.get("Artist", {}).get("value", "")))
        author = re.sub(r"^.*?\.(?:jpe?g|png|svg)\s*:\s*", "", " ".join(author.split()), flags=re.I)[:90].strip()
        if not OK_LIC.match(lic): rejected.append((eng, name, f"licence '{lic}'")); continue
        if ii["mime"] not in ("image/jpeg", "image/png", "image/svg+xml"): rejected.append((eng, name, ii["mime"])); continue
        key = (eng, name)
        if key in seen: continue
        seen.add(key)
        safe = re.sub(r"[^A-Za-z0-9._-]+", "_", name)
        rec = dict(engine=eng, file=name, author=author, license=lic, page=ii["descriptionurl"],
                   licurl=md.get("LicenseUrl", {}).get("value", ""), orig=f"archive/doc/site-images/{eng}/{safe}",
                   web=f"img/photos/{eng}/{safe}", width=ii["width"], height=ii["height"], size=ii["size"])
        photos.append((rec, ii))
    print(f"candidates {len(cands)}, accepted {len(photos)}, rejected {len(rejected)}, total original size {sum(r['size'] for r,_ in photos)/1e6:.1f} MB")
    if DRY: 
        for r, _ in photos: print(r["engine"], r["file"], r["license"], "|", r["author"][:40])
        for x in rejected: print("REJECT", *x)
        return
    for rec, ii in photos:
        o = ROOT / rec["orig"]; w = ROOT / "site" / "public" / rec["web"]
        o.parent.mkdir(parents=True, exist_ok=True); w.parent.mkdir(parents=True, exist_ok=True)
        if ORIG and not o.exists(): o.write_bytes(get(ii["url"], True)); time.sleep(6)
        if not w.exists():
            wurl = ii["thumburl"] if ii["mime"] != "image/svg+xml" and ii.get("thumburl") else ii["url"]
            w.write_bytes(get(wurl, True)); time.sleep(6)
    (ROOT / "site" / "data" / "photos.json").write_text(json.dumps([r for r, _ in photos], ensure_ascii=False, indent=1), encoding="utf-8")
    (ROOT / "site" / "data" / "photos_rejected.md").write_text("# Rejected candidates\n\n" + "\n".join(f"- {e}: {n} - {why}" for e, n, why in rejected), encoding="utf-8")

main()
