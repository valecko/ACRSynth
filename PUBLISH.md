# PUBLISH – publikování projektu ACRSynth

Tento soubor vede session „publikování“. Obsahuje zadání, rozhodnutí a deník.
**Vše, na čem se s uživatelem domluvíme, se zapisuje sem.**

## Role session
Tato session se stará o publikování ACRSynth:
1. **Webové stránky** – generování a aktualizace.
2. **GIT releasy** – verze, tagy, release notes, přílohy (SD karta, Windows build).
3. **Prezentační videa pro YouTube** – scénář, záznam, sestřih.

Každý úkol může běžet v samostatné podsession (viz pravidla v `CLAUDE.md`:
na commit i push se vždy ptát; najednou jen jedna session, která mění sdílené soubory;
Windows okno / zvuk jen po dotazu, na druhé obrazovce).

## Výchozí stav (zjištěno 2026-12-16)
- Remote `origin` = https://github.com/valecko/ACRSynth, větev `main`; HEAD `b9d6f21` (engine 43 Csound).
- **Tagy** v repozitáři jsou jen z upstreamu mt32-pi (poslední `v0.13.1`); žádný vlastní release ACRSynth zatím není.
- `CHANGELOG.md` je upstreamový (poslední záznam 0.13.1, 2023-03-18) – pro ACRSynth je třeba vlastní
  číslování a changelog.
- `README.md` je upstreamový mt32-pi; projekt popisuje `README_ACRSynth.md`.
- `docs\` obsahuje interní návrhy a rešerše (`*.md`, `*.html`); `docs\index.html` je zatím rešerše
  Kronos/MOSS/Zynthian, **ne** úvodní stránka projektu. Přehledy enginů: `docs\PREHLED_ENGINU.html`,
  `docs\POPIS_ENGINU.html`, `docs\SOUNDFONTY.html`.
- Buildy: `out\builds\ACRSynth YYYY-MM-dd HH-mm.exe` (Windows), `out\sdcard\` (SD karta Pi). `out\` se na GitHub nenahrává
  → přílohy releasu se nahrávají přes GitHub Release, ne přes git.
- ROM (MT-32, JV-880, SC-88 …) nejsou šiřitelné: **nikdy do releasu, SD karty ani commitu**.

## Rozhodnutí (2026-12-16)
- **Hosting webu: vlastní webhosting uživatele (rozhodnuto 2026-12-16, GitHub repo zůstává soukromé).**
  Původně: nejdřív zkusit GitHub Pages. Zjištěno: `https://github.com/valecko/ACRSynth`
  anonymně vrací 404 → repozitář je **soukromý** (nebo neexistuje). Pages ze soukromého repa vyžaduje placený plán a web je stejně veřejný;
  na veřejném repu zdarma. Rozhodnout: zveřejnit repo / placený plán / vlastní hosting. Web je statický s relativními odkazy, takže
  funguje kdekoli (nahrání složky `site\public\`). Na stroji není `gh`.
- **Jazyky webu:** angličtina (výchozí) + čeština. Kořen `index.html` přesměruje na `en/`, prohlížeče s `cs` na `cs/`.
- **Verzování releasů:** podle data a času, např. `2026-12-16 13-50` (čas překladu, shodně s `out\builds\`). Git tag nesmí obsahovat mezeru →
  tag `v2026-12-16-13-50`.
- **Obsah releasu:** zip s `ACRSynth.exe` a vším potřebným ke spuštění ve Windows, co lze volně šířit, včetně struktury
  složek s README, kam si uživatel nahraje ROM sám. Žádné ROM.
- **Video:** zatím jednoduché; capture Windows verze, každý engine ~15 s s anglickými titulky, co to je.

## Další rozhodnutí
- **URL webu:** https://synth.acrnet.eu/ . **Nahrávání:** zatím ručně (uživatel nahraje obsah `site\public\`).
- **Zveřejnění repa:** uživatel zvažuje veřejné repo; audit viz níže.

## Audit před zveřejněním repa (2026-12-16)
Prověřeno: 1045 sledovaných souborů a celá historie (692 commitů, ~24 MB).
- **ROM / SoundFonty / binárky:** v historii ani ve stromu žádné (`.rom .bin .sf2 .syx .wav .exe .zip` nikdy commitnuty; `.gitignore` je blokuje).
  Jediné velké soubory jsou upstreamové obrázky mt32-pi (GIFy, PNG). `.pgm` jsou setBfree programy (GPL).
- **Hesla a klíče:** nenalezeny. `ftp_password = mt32-pi` a `my-ssid/my-password` jsou upstreamové výchozí hodnoty.
  `config/mt32-pi.cfg` je konfigurace uživatelova hardwaru bez tajných údajů.
- **Osobní údaje:** v 77 commitech je e-mail `valecko@atlas.cz` (veřejný po zveřejnění; ostatní autoři jsou z upstreamu mt32-pi, Dale Whinham a další).
  Řešení: nechat, nebo přepsat historii na GitHub noreply (`git filter-repo`, změní hashe, nutný force-push; neprovádět bez výslovného pokynu).
- **IMFC:** `src/synth/imfc/imfcfirmware.cpp` je GPL port Z80 firmwaru z DOSBox Staging (už veřejně šířený pod GPL-2.0+) – v pořádku, ale zachovat hlavičky autorů.
- **Další sledované soubory:** `CLAUDE.md` a `EXE_PERMIT.md` obsahují jen lokální cesty (`D:\Sources`, cesty k Dockeru, 7-Zip) a pracovní pravidla; nejsou tajné, ale prozrazují prostředí.
  `claude_sessions\`, `out\`, `archive\` obsah nejsou sledované.
- **Licence:** projekt je GPL (fork mt32-pi). Před zveřejněním ještě projít licence submodulů (13 repozitářů v `.gitmodules`) a
  doplnit do README přehled licencí a poděkování; submoduly jsou jen odkazy na veřejné repozitáře.

## Otevřené otázky
- Zip releasu: pokud repo zůstane soukromé, hostovat zip na synth.acrnet.eu; pokud bude veřejné, stačí GitHub Release (odkaz už je v `build_site.py`).
- Název a umístění zip balíčku (návrh: `ACRSynth-2026-12-16_13-50-windows.zip`), kernel8.img / SD karta se do releasu nedává (zatím).
- Video: nástroj pro capture a sestřih (ffmpeg → po schválení do `EXE_PERMIT.md`), hlas/hudba, YouTube kanál (upload dělá uživatel).

## Plán
| # | Úkol | Podsession | Stav |
|---|------|------------|------|
| 1 | Web: `site\build_site.py` generuje `site\public\{en,cs}` (44 enginů z `docs\PREHLED_ENGINU.html` + `site\engines_en.json`) | tato session | první verze hotová, neověřeno v prohlížeči, necommitnuto |
| 2 | Release: číslování, CHANGELOG, release notes, balíček SD karty bez ROM, Windows exe | – | nezahájeno |
| 3 | Video: scénář, ukázky enginů, záznam, sestřih, popis a kapitoly pro YouTube | – | nezahájeno |

## Deník
- 2026-12-16 – Založen `PUBLISH.md`; zmapován výchozí stav (viz výše). Čeká se na rozhodnutí k otevřeným otázkám.
- 2026-12-16 – Zapsána rozhodnutí (viz výše). Vytvořen generátor webu `site\build_site.py` (+ `site\engines_en.json`), výstup `site\public\`
  (en, cs, `style.css`, kořenové přesměrování). Spuštění: `C:\ProgramData\anaconda3\python.exe site\build_site.py [verze]`
  (s verzí vloží odkaz na zip releasu). Při změně enginů se tabulka přegeneruje z `PREHLED_ENGINU.html` – nový engine je třeba doplnit i do `engines_en.json`.
- 2026-12-16 – Rozhodnuto: vlastní webhosting. Dopad: odkazy ke stažení na webu musí mířit na vlastní hosting (build_site.py je zatím generuje na GitHub Releases – upravit po zadání URL).
- 2026-12-16 – URL webu synth.acrnet.eu, nahrávání ručně. Proveden audit repa před zveřejněním (výsledek výše): žádné ROM ani hesla, jen e-mail v historii a licence submodulů k dořešení.
- 2026-12-16 – **Přepsána historie `main`** (jen lokálně, NEPUSHNUTO): e-mail `valecko@atlas.cz` → `valecko@users.noreply.github.com`
  v autorovi i commiteru (`git filter-branch`, 611 commitů). Strom souborů je identický (`git diff` prázdný), hashe se změnily
  (starý `main` = `b9d6f21`, nový `253cf8b`). Záloha celého repa před přepisem: `out\backup\ACRSynth-before-rewrite-2026-12-16.bundle`
  (ověřený bundle, mimo git). Starý stav je i v `refs/original/refs/heads/main`.
  Větve `claude/*` a jejich worktrees se NEPŘEPISOVALY (neposílají se na GitHub; obsahují starý e-mail jen lokálně).
  Zbývá: force-push `main` na `origin` (`git push --force-with-lease origin main`) – jen na výslovný pokyn; tím se přepíše
  historie na GitHubu. Před zveřejněním repa také smazat/ověřit na GitHubu staré větve a PR (cache starých commitů zůstává dostupná,
  dokud GitHub nepřepíše; nejčistší je nově založit veřejné repo a pushnout tam).
- 2026-12-16 – Force-push `main` na origin proběhl (b9d6f21 → 253cf8b) na pokyn uživatele. Repo je stále soukromé; GitHub může držet staré commity v cache. Další: licence submodulů, README, pak případné zveřejnění.
- 2026-12-16 – Prověřeny licence (archive/src/README.md + hlavičky): vše slučitelné s GPLv3 kromě Mini-JV880 (licence Nuked-SC55, nekomerční). Vytvořen `THIRD_PARTY.md` (anglicky). **Pozor: `win/build_win.sh` a `win/Makefile` mají výchozí JV880=1 – release zip se MUSÍ stavět s JV880=0 a bez složky jv880 s ROM.** Neověřeno: licence nesledovaných/neinicializovaných submodulů (circle-stdlib, munt, fluidsynth, inih, setBfree) jsou z paměti / z archive README; Csound a Mutable-Instruments části doplnit po kontrole.

## Zadání: README a stránky enginů (2026-12-16)
- **Hlavní `README.md` pro GitHub** (nahradí upstreamové mt32-pi README; atribuce mt32-pi zachovat).
- **Stránka každého enginu** (en + cs) v pořadí: (1) co dělá, (2) z čeho vznikl, (3) ovládání: kontrolery (knoby K1–K8, táhla F1–F9),
  subtype/varianty, potřeba ROM a kam ji nahrát, (4) obrázek, (5) na konci podrobné **credits**.
- **Obrázky:** fotky emulovaných syntezátorů/čipů jen s volnou licencí z Wikimedia Commons (CC/PD), originály do `archive\doc\site-images\`
  s README (autor, licence, URL, datum), autor se uvádí na stránce; kde fotka není nebo engine nic neemuluje, vlastní SVG schéma principu.
  Stahování souborů: před hromadným stažením potvrdit seznam s uživatelem.
- **Postup:** já udělám šablonu + pilot (Hammond), po schválení 4 podsessions po ~11 enginech; každá píše jen do vlastních souborů
  `site\data\engines\<id>.json` (+ `site\public\img\<id>.*`), takže se nepřepisují.
- 2026-12-16 – Hlavní `README.md` (anglicky) napsán; původní upstreamový přesunut do `README_MT32PI.md`. Neověřeno: popis instalace na Pi/Windows
  (názvy složek ve Windows zipu) – upřesnit při přípravě releasu.
- 2026-12-16 – Šablona stránky enginu hotová (`engine_page` v `site\build_site.py`), pilot **Hammond**: `site\data\engines\hammond.json`,
  `site\public\img\hammond.svg`, výstup `site\public\{en,cs}\engines\hammond.html`. Schéma JSON: `n, id, name, image{svg|file, alt{en,cs}, credit, url},
  en|cs{summary, what[], origin[], controls{knobs[], faders[], cc[[cc,popis]], variants[], buttons, rom, notes[]}, credits[[součást, autor, licence, url]]}`.
  Náhled lokálně: `python -m http.server` ve `site\public` (file:// nenačte CSS).
  Zbývá po schválení pilotu: dávky podsessions (enginy 0–10, 11–21, 22–32, 33–43), obrázky z Wikimedia, nasazení.

## Upřesnění zadání (2026-12-16)
- **Prezentační název: „ACR MultiSynth“** (může se změnit). Interní název **ACRSynth** zůstává (repo, kód, soubory, zip). V `site\build_site.py`
  je jedna konstanta `NAME`; README.md má hlavičku s poznámkou. Při změně názvu upravit `NAME` a hlavičku README.md, případně titulek na GitHubu.
- **Galerie:** každý engine má sekci **Fotogalerie / Photo gallery** s **aspoň 3 obrázky** (fotky z Wikimedia CC/PD + vlastní SVG principu/panelu).
  **Home Keys: aspoň jeden obrázek pro každý emulovaný stroj** (Casio CTK-551/601/630/530, AP-10; Yamaha PSR-11, PSS-170, PSR-150, PSR-75/110/180/76/190/78, PSS-12/6 …).
  JSON: pole `gallery` místo `image` (`[{svg|file, alt{en,cs}, credit, url}]`, `image` zůstává jako zpětná kompatibilita).
- Pilot Hammond má 3 obrázky (všechny vlastní SVG: táhla, Leslie, signálová cesta – schéma signálové cesty je hrubé, před zveřejněním vizuálně doladit).
- 2026-12-16 – Podsessions A–D (enginy 0–43) dokončily: 44 JSON v `site\data\engines\`, 155 souborů v `site\public\img\`, stránky `site\public\{en,cs}\engines\` (44×2),
  kandidáti na Commons fotky v `site\data\image_candidates\{a,b,c,d}.md` (**nic nestaženo**). Kontrola: každý engine ≥3 obrázky, existují soubory, texty en+cs vyplněny.
  Neověřeno: část SVG jen načtením (ne očima), licence/autoři fotek v `image_candidates`. Zbývá: schválit seznam fotek → stažení do `archive\doc\site-images\`
  + README, doplnit `gallery` o fotky s `credit`/`url`, vizuální kontrola, commit, nasazení na synth.acrnet.eu.
- 2026-12-16 – **Fotky:** skripty `site\tools\fetch_commons.py` (ověří licenci přes Commons API, stahuje jen CC0 / PD / CC BY / CC BY-SA, 960px kopie do `site\public\img\photos\<engine>\`,
  metadata do `site\data\photos.json`, zamítnuté do `site\data\photos_rejected.md`) a `site\tools\add_photos.py` (vloží fotky do `gallery` enginů, autor a licence jako `credit`, odkaz na stránku souboru).
  Originály (~121 MB) se stahují jen s `--originals`; upload.wikimedia.org vrací HTTP 429, proto jsou výchozí jen 960px kopie a v `photos.json` je URL zdroje. Stahování jede pomalu (6 s mezi soubory + pauzy při 429).
- 2026-12-16 – **Fotky z inzerátů (eBay, Reverb, Kleinanzeigen) se nepoužijí:** jsou chráněné autorským právem prodejců a bez jejich souhlasu je nelze zveřejnit na webu;
  navíc podmínky těchto služeb stahování zakazují. Alternativy: vlastní fotky uživatele, souhlas prodejce/fotografa (písemně, uložit do `archive\doc\site-images\`), tiskové obrázky výrobce se svolením,
  nebo ponechat vlastní SVG. Díry (Home Keys stroje, GZ-70SP, TG100, MU10/MU50, JV-880, Plaits aj.) jsou v `site\data\image_candidates\`.
- 2026-12-16 – README.md doplněn: upozornění na vývojovou verzi (funkční jen Windows, cíl RPi), sekce „How it is made“ (Claude Code + existující projekty), výzva k testování a námětům.
- 2026-12-16 – **Plán: přesun všech MD z rootu do plochého `docs\`** (v rootu zůstává jen ACRSynth_changes.md, ACRSynth_internals.md, CLAUDE.md, EXE_PERMIT.md, CHANGELOG.md, PUBLISH.md, README.md).
  Nejdřív musí být sloučené worktrees. Po přepisu historie main (41efe10) nejsou větve `claude/*` předky main; plně sloučené (obsah v main): bristol, ensoniq, guitar, sc88, tx81z, win-soundfont.
  **Nesloučené:** `claude/chips-hwenv` (7e0ea34 Chips: presety s hw obálkou, 1 commit, sessionu nemá), `claude/engine-csound-7c754b` (2a8cfa6 + rozpracované TESTS/TODO_CSOUND.md; session engine-csound požádána),
  `claude/engine-tape-a68640` (60de9a7; session eng-tape požádána). Obě mají po commitu udělat `git rebase --onto main <starý základ> <větev>` a ohlásit se; já pak fast-forward do main. Pak teprve přesun MD.
- 2026-12-16 – Větev claude/engine-tape-a68640 (adfcdea) fast-forwardnuta do main (lokálně, nepushnuto). Čeká: csound (session čeká na souhlas uživatele s commitem), chips-hwenv (rozhodnutí uživatele). Stahování fotek skončilo (site\data\photos.json existuje) – zbývá add_photos.py.
- 2026-12-16 – Csound větev ff-merged do main (lokálně). POZOR: commit 41efe10 (publikace, už pushnutý) a nově tape/csound commity mají autora valecko@atlas.cz (globální git config) – do repa nastaven lokální user.email = valecko@users.noreply.github.com; commity 41efe10..main je třeba přepsat a force-pushnout (čeká na souhlas uživatele).
- 2026-12-16 – Přepsáno 4 commity (41efe10, tape, 2× csound) na noreply e-mail a force-pushnuto: main = 21df61d (starý origin/main 41efe10). Větve claude/engine-tape-a68640 a claude/engine-csound-7c754b teď ukazují na staré hashe (obsah je v main) – už je nebrat. Zbývá: chips-hwenv, pak přesun MD do docs\.
- 2026-12-16 – chips-hwenv commit 7e0ea34 cherry-pickem přenesen do main (1a4862b, autor noreply, lokálně, nepushnuto).
- 2026-12-16 – **MD přesunuty do plochého docs\** (101 souborů; v kořeni jen README, CLAUDE, PUBLISH, EXE_PERMIT, CHANGELOG, ACRSynth_changes/internals). Odkazy `](…)` přepsány skriptem `site\tools\move_md_to_docs.py`; upraveny cesty v CLAUDE.md; v komentářích kódu a v textech webu zůstaly holé názvy souborů (jsou jednoznačné). Otevřené: tests_index.py (CLAUDE.md ho volá z tools\, v repu není) a běžící sessions musí vědět o nových cestách.
- 2026-12-16 – Fotky z Commons vloženy do galerií (`add_photos.py 8`, 98+ položek, atribuce pod obrázky); upraveny popisky u příbuzných/obecných fotek (AP-620, Eurorack, YM3812); CSS galerie. Nepokryto fotkou: většina strojů Home Keys (jen CTK-530, PSS-170 + příbuzné), GZ-70SP, TG100, MU10/MU50, JV-880, Plaits, VFX-SD/SD-1. Necommitnuto.
- 2026-12-16 – Commit d9c48db (fotky) pushnut. Pozor: v commit message je chybně „originály jsou v archive\doc\site-images“ – stažených originálů je jen pár (HTTP 429), zbytek jen přes fetch_commons.py --originals; v archivu opraveno README.
- 2026-12-16 – README.md: tabulka enginů má řádek pro každý engine (44 řádků, odkaz na stránku enginu na webu); generuje ji `site\tools\readme_engine_table.py` mezi značkami ENGINES:START/END.
- 2026-12-16 – **Release 2026-12-16 18-42 připraven (lokálně):** build `JV880=0` do `out\release\win\` (Docker, `WIN_WORK=/work/win-release`, 43 enginů bez JV-880, v exe 0 odkazů na jv880, jen systémové DLL),
  kopie `out\builds\ACRSynth 2026-12-16 18-42.exe`, zip `out\release\ACRSynth-2026-12-16_18-42-windows.zip` (7,0 MB, 55 souborů, složky jen s README; balí `tests\release\make_release_zip.py` z `git archive HEAD`, takže se tam nemůžou dostat lokální ROM),
  release notes `out\release\RELEASE_NOTES.md`. **Neověřeno: spuštění exe** (okno / selftest – jen na pokyn uživatele). Zbývá: commit+push, tag `v2026-12-16-18-42`, vytvoření GitHub Release a upload zipu (`gh` není, nahrát přes web).
- 2026-12-16 – Stažen GitHub CLI 2.107.0 → `archive\tools\gh\gh_2.107.0\bin\gh.exe` (SHA-256 ověřen, README u souboru). Ještě nespuštěn: čeká na zápis do EXE_PERMIT.md (schválení) a na `gh auth login` uživatelem.
- 2026-12-16 – **Release vydán:** https://github.com/valecko/ACRSynth/releases/tag/v2026-12-16-18-42 (pre-release, zip 7,0 MB, stažení ověřeno HTTP 200), tag v2026-12-16-18-42 = commit 0c57788. gh povolen v EXE_PERMIT.md, uživatel je přihlášen. Web přegenerován s verzí (`build_site.py "2026-12-16 18-42"`) – necommitnuto, nenasazeno. Exe nebylo spuštěno (neověřeno).
- 2026-12-16 – Commit 2acf10f (web s odkazem na release) pushnut. Video: uživatel zvolil živý capture okna; ffmpeg + exe povoleny; podsession video-engines (local_9d983b26…) – přidá `--record-wav` do win/main_win.cpp (Windows nemá loopback zvuku), pilot 3 enginy, pak celé video do out\video\, skripty do tests\video\.
- 2026-12-16 – Video v1 (bez živého capture): `tests\video\build_video.py` skládá video offline ze selftestu (WAV + info displej + OLED + anglický titulek z site\data\engines). Pilot 3 enginy: out\video\pilot\. Uživatel chce i enginy s ROM → selftest běží v `out\video\win\` (exe z release buildu bez JV-880 + data/ROM uživatele zkopírované z out\win, bez jv880 a bez 6 GB soundfontů); ROM se nikdy nedávají do release zipu (ten se balí z git archive). Zastavená podsession video-engines: nedokončený `--record-wav` uložen jako out\video\record_wav_partial.patch, win/main_win.cpp vrácen.
- 2026-12-16 – ZJIŠTĚNO: selftest WAV daného enginu jsou 2–3× bajtově identické (stále stejný testovací akord, ~4 s) → video z selftestu má ~4 s zvuku na engine, ne 15 s. build_video.py používá jen první WAV. Pro delší hudební ukázky je potřeba skutečná hra (MIDI soubor / --record-wav).
- 2026-12-16 – Video v1 (offline z selftestu, `tests\video\build_video.py`, pilot out\video\pilot) → uživatel chce v2: každý engine vč. ROM/data, 3 RŮZNÉ zvuky na engine. Spuštěna podsession video-engines-v2 (local_511941e4…; model Opus byl požadován, aplikace ho nemusela použít – ověřit). Výstup out\video\v2\. Riziko: zvuk renderovaný z ROM Roland/Yamaha ve veřejném videu = autorská práva (rozhodnutí uživatele).
- 2026-12-17 – Google Analytics 4 do webu: `site\build_site.py` vkládá gtag jen po souhlasu návštěvníka (banner en/cs, odkaz „Cookie settings“ v patičce, anonymize_ip); měřicí ID (G-XXXXXXXXXX) se píše do `site\analytics_id.txt` (zatím neexistuje → bez ID se nic nevkládá). Čeká na ID od uživatele a přegenerování + nasazení.
- 2026-12-17 – GA4 měřicí ID G-PB493WGSWT zapsáno do site\analytics_id.txt, web přegenerován (en/cs, vč. banneru souhlasu). Čeká na commit a ruční nasazení site\public\ na synth.acrnet.eu.
