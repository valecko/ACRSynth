# ACRSynth – instrukce pro Claude

## O projektu
- **ACRSynth** je rozšíření [mt32-pi](https://github.com/dwhinham/mt32-pi) (bare-metal syntezátor
  na Raspberry Pi 3, framework Circle) o další zvukové enginy. Prvním je varhanní
  engine Hammond postavený na **setBfree** (nástupce Beatrix, GPLv2+).
- Enginy neběží souběžně, vybírají se z menu (tlačítko nebo SysEx). Vybraný engine
  se celý inicializuje a má pro sebe celý výkon i celou RAM Pi 3.
- Hardware: Raspberry Pi 3 + MT32 hat (MIDI IN, DAC Burr-Brown na I2S, OLED SSD1306
  128x32 inverted). Konfigurace uživatele je v `config\mt32-pi.cfg`.
- Ovládání enginů je z MIDI kontrolerů (táhla, tlačítka klávesnice), ne z tlačítek hatu.
- **MIDI klávesnice uživatele:** 8 knobů na CC 20–27 (hex 14–1B) a 9 táhel na CC 70–78
  (hex 46–4E). Převádí je `CControllerMap` (`src\controllermap.cpp`) na parametry
  enginu. **Každý nový engine** musí v `controllermap.cpp` dostat svůj řádek (profil
  knobů K1–K8 a táhel F1–F9; nejdůležitější parametry na knoby, hlasitost /
  expression na táhla, u multitimbrálních enginů hlasitost kanálů), doplnit ho do
  tabulky „Knoby a táhla MIDI klávesnice“ v `docs\README_ACRSynth.md` a ověřit host
  testem `tests\infoscreen` (static_assert hlídá počet profilů podle `TSynth`).
- **Tlačítka a OLED:** tlačítko 1 volí engine / variantu / preset, 3/4 dolů / nahoru,
  2 přehrávač MIDI souborů (`CMIDIPlayer`; složka → soubor → spustit / pauza)
  (`CPanel`, `src\panel.cpp`). **Každý nový engine** musí
  implementovat v `CSynthBase` metody `GetVariant…/SetVariant` (banka, SoundFont,
  režim; jinak počet 0) a `GetPreset…/SetPreset` (program s názvem), přidat se do
  `m_Panel.AddEngine` v `src\mt32pi.cpp` a `win\hat.cpp`; engine s jedním zvukem pro
  všechny MIDI kanály patří i do `CPanel::IsSinglePart`. OLED vždy ukazuje
  název presetu; maximální úroveň výstupu je jen na informačním displeji.
  Nedostupný engine zůstává v menu: při selhání `Initialize()` nastav
  `m_pInitError` (krátký důvod, max. 21 znaků) a engine s ROM doplň do
  `CPanel::NeedFor` (co a kam nahrát). Plánované enginy jsou v menu přes
  `CPanel::AddPlannedEngines`; hotový engine odtud odeber.
- **Informační displej** 320×240 (`src\infoscreen.cpp`, `[lcd] info_screen`) je
  navíc k OLED: na Pi na video výstupu, ve Windows vedle hatu. Nové údaje pro
  všechny enginy patří tam, OLED zůstává beze změny.
- Kandidáti na další enginy (MiniDexed, OPL3, MiniSynth Pi, Open303, Plaits, AMY…)
  jsou v `docs\NAVRH_MT32PI_SETBFREE.md`, sekce „Kandidáti na další enginy“.

## Složka projektu
- Základní složka projektu je `d:\Sources\CPP\ACRSynth\`. Tam můžeš dělat
  změny bez ptaní.
- Struktura: kořen projektu je **fork mt32-pi** (git s historií upstreamu, GitHub
  `valecko/ACRSynth`, větev `main`). Kód mt32-pi a změny enginů jsou přímo v
  kořeni (`src\`, `include\`, `sdcard\`, `Makefile`, `*.mk`), knihovny jsou
  submoduly v `external\` (setBfree je `external\setBfree`). Naše přidané složky:
  - `docs\` – návrhy a srovnání (`NAVRH_*.md`, `SROVNANI_*.md`) a **všechny dokumenty projektů**
    (`README_*.md`, `TODO_*.md`, `TESTS_*.md`, `THIRD_PARTY.md`). V kořeni zůstávají jen `README.md`,
    `CLAUDE.md`, `PUBLISH.md`, `EXE_PERMIT.md`, `CHANGELOG.md`, `ACRSynth_changes.md`, `ACRSynth_internals.md`.
  - `config\` – konfigurace uživatele (`mt32-pi.cfg` s jeho hardwarem)
  - `docker\` – Dockerfile a skripty pro překlad (`build_baseline.sh`,
    `build_hammond.sh`, `check_setbfree.sh`)
  - `out\` – výstupy překladu (`kernel8.img`, logy) a připravený obsah SD karty
    `out\sdcard\`
  - `wintest\` – testy enginů ve Windows (překlad DSP bez Circle, výstup do WAV)
  - `archive\` – stažené originály (viz „Stažené soubory“)
- Na GitHub se nenahrává `out\`, `wintest\build\` ani obsah `archive\` (jen jeho
  `README.md`), viz `.gitignore`.
- Z žádné jiné složky nečti ani do ní nezapisuj. Pokud to bude nutné, zeptej se
  na svolení. Výjimka: `d:\Sources\CPP\ACRComp\` smíš číst, protože odtud lze
  převzít kód (např. ymfm, `tools\tests_index.py`). Zapisovat do ní nesmíš.
- Pokud potřebuješ spustit nějaký nástroj, poprvé se zeptej. Po schválení zapiš
  cestu k nástroji do souboru `EXE_PERMIT.md`. Nástroje uvedené v `EXE_PERMIT.md`
  smíš spouštět bez ptaní.

## Build
- Uživatel nemá Linux ani WSL/MSYS2. Build běží v **Docker Desktop**, data Dockeru
  jsou na `D:\Docker`. Na disku C: je málo místa, nic velkého tam neukládej
  (obrazy, cache, stažené soubory).
- Obraz `mt32pi-build` (Ubuntu 22.04 + Arm GNU Toolchain aarch64-none-elf,
  stejně jako CI mt32-pi), pracovní data jsou ve svazku `mt32pi-work`.
- Stav implementace a postup jsou v `docs\NAVRH_MT32PI_SETBFREE.md` (sekce „Stav
  implementace“).
- **Buildy se archivují:** každý úspěšný Windows build (`out\win\ACRSynth.exe`)
  zkopíruj do `out\builds\` jako `ACRSynth YYYY-MM-dd HH-mm.exe` (čas překladu,
  např. `ACRSynth 2026-12-11 11-16.exe`). Archiv se nenahrává na GitHub (`out\`).
- **Buildy spouští jen hlavní session, a to až po odsouhlasení uživatelem.**
  Žádná podsession nikdy sama nespouští Windows build (`win/build_win.sh`), Pi build
  (`docker/build_hammond.sh`) ani jiný překlad celé aplikace či kernelu: při
  paralelním vývoji to není únosné. Postup:
  1. podsession dokončí vývoj, ověří engine rychlými testy (host testy a WAV v
     `tests\<engine>\`, kontrola překladu jednotlivých souborů) a commitne do své větve;
  2. hlavní session sloučí jednotlivé větve do `main`, vyřeší konflikty a udělá
     celkový commit a push;
  3. teprve potom, po souhlasu uživatele, spustí hlavní session build (Windows, Pi).
  Buildy se dělají **vždy jen z jedné hlavní sloučené větve** (`main` v hlavní
  složce), nikdy z větví podsessions ani z worktree. Každá podsession tak ušetří
  i překlad celé aplikace od nuly ve vlastní pracovní složce Dockeru.

## Jazyk
- **Kód je jen anglicky:** identifikátory (proměnné, funkce, třídy, soubory,
  konstanty, makra), texty na OLED/LCD, výpisy do logu a na sériovou linku,
  chybové hlášky, položky menu, klíče v `mt32-pi.cfg`. Žádné české názvy ani české
  vypisované texty, ani bez diakritiky. Platí pro nový kód i úpravy.
- **Česky:** komentáře ve vlastním kódu, dokumentace (`README_*.md`, `NAVRH_*.md`,
  `docs/`) a zprávy commitů. Uživateli odpovídej česky.
- Převzatý kód (mt32-pi, setBfree, Circle, Munt, FluidSynth a budoucí enginy) se
  nepřekládá. Vlastní úpravy v něm mají **anglické** komentáře, ve stylu
  upstreamu, aby šly případně poslat zpět autorům.

## Commit
- Vždy se ptej na commit i na push.
- ACRSynth má vlastní git (`D:\Sources\CPP\ACRSynth\.git`), nadřazený repozitář
  `D:\Sources` ho neobsahuje.
- Remote `origin` = https://github.com/valecko/ACRSynth, `upstream` =
  https://github.com/dwhinham/mt32-pi (novinky z mt32-pi se slučují z
  `upstream/main`).

## Spuštění na Raspberry Pi
- Na desku se nahrává přes SD kartu: obsah `out\sdcard\` kopíruje uživatel ručně.
  Vždy připrav kompletní `out\sdcard\` a napiš, co se změnilo a co má uživatel
  ověřit (zvuk, OLED, MIDI, zátěž).
- Minimalizuj počet přenosů SD karty: změny sdružuj a před nahráním vše ověř ve
  Windows (`wintest`).
- Co ještě nebylo ověřeno na desce, zapiš do TODO a do stavu v návrhu.

## Spuštění ve Windows
- Konzolové testy bez okna (např. `wintest`, výstup do WAV) smíš spouštět, pokud
  jsou v `EXE_PERMIT.md`.
- Na spuštění aplikace s oknem nebo s přehráváním zvuku se vždy zeptej, abychom
  si nekradli focus. Okna pouštěj na druhé obrazovce.
- Pokud udělím povolení ke spouštění bez ptaní, platí jen pro danou session a do
  konce dne.
- **Selftest (`ACRSynth.exe --selftest`, všechny enginy) se spouští jen na
  výslovný pokyn uživatele**, a to až po ukončení veškerého vývoje (nepracuje
  žádná podsession, vše je sloučené), jednou v hlavní session. Podsessiony
  enginů ho nespouštějí; svůj engine ověří rychlými testy (host testy,
  `wintest`/`tests\<engine>\`, WAV). Pokud selftest běží bez pokynu uživatele
  (spustila ho kterákoli session), hned ho ukonči.

## Projekty a dokumentace
- `%projekt%` je název projektu nebo enginu pro soubory README, TODO a TESTS:
  - `ACRSynth` – společné věci (menu, přepínání enginů, build, SD karta)
  - `HAMMOND` – engine setBfree
  - další enginy podle názvu (`DEXED`, `OPL3`, …)
- Projekt popisuje `docs\README_%projekt%.md`, návrhy a historie jsou v `NAVRH_*.md`
  nebo v `docs/`.

## Podsessiony enginů
- **Hlavní session je koordinátor:** zadává práci, hlídá společné soubory, dělá
  commity a společné věci (test na desce, menu, hlasitosti enginů, build).
- **Nový engine se vždy dělá ve své nové podsession** (Claude Code session spuštěná
  z hlavní session), ne v hlavní session. Hlavní session ji spustí s úplným
  zadáním (zdroj, licence, rozhraní enginu, build, testy, dokumentace a poučení
  z předchozích enginů) a pak jen zkontroluje a shrne výsledek.
- **Najednou běží jen jedna podsession, která mění kód.** Podsessiony sdílejí
  pracovní složku i Docker svazek `mt32pi-work`; dvě současně by si přepisovaly
  společné soubory (`docs\README_ACRSynth.md`, `sdcard\mt32-pi.cfg`, `Kernel.mk`,
  `src\mt32pi.cpp`, `include\config.def`, `win\`) i výstupy buildu v `out\`.
  Pokud je souběh opravdu potřeba, dostane podsession vlastní git worktree a její
  větev se pak slučuje.
- Drobné úpravy hotového enginu se dělají v hlavní session; vlastní podsession
  jen pro větší práci na jednom enginu.
- Poučení z podsession (nové problémy a jejich řešení) zapiš do
  `ACRSynth_internals.md`, aby je dostala i další podsession.
- I v podsession platí: na commit i push se vždy ptej. Výjimka: podsession ve
  vlastním worktree po dokončení vývoje commitne do své větve (viz „Build“);
  nepushuje a do `main` neslučuje.
- Podsession nespouští buildy (viz „Build“). Hlavní session je nezadává v
  zadání podsession.

## Změny vůči upstreamu
- Dokumentuj změny vůči původnímu mt32-pi a převzatým enginům:
  - `ACRSynth_changes.md` – nové nebo změněné klíče v `mt32-pi.cfg`, SysEx zprávy,
    položky menu, přiřazení tlačítek a MIDI CC
  - `ACRSynth_internals.md` – změny implementace (nové třídy, úpravy v Circle nebo
    knihovnách enginů, patche převzatého kódu)
- Jde jen o krátkou dokumentaci, ne o rozsáhlý popis jako v README.

## Rozpracované úkoly → docs\TODO_%projekt%.md
Rozpracované a nedodělané úkoly, neoptimalizované části a vše, co je ještě třeba
řešit nebo na co narazíš, vždy ukládej do souboru `docs\TODO_%projekt%.md`.

Udělej tam oddíly typu:
- new features
- bugs
- recommended
- optimalization

případně další typy. Cílem je mít přehled o tom, co chybí a co je navrženo, aby
to jiná Claude session z TODO listu pochopila a uměla zrealizovat. Ke každé
položce přidej datum, kdy se navrhla. Když se zrealizuje, zapiš do deníku, že se
zrealizovala.

## Python
- Python je součástí Anacondy: `C:\ProgramData\anaconda3\python.exe`
  (3.12.7, není v PATH, volat plnou cestou).

## Povel DONE!
Na povel DONE! se dočasně uzavře aktuální session:
- projdi tuto session
- zjisti, jestli je potřeba něco dopsat do README, TESTS, TODO, `NAVRH_*.md` nebo
  `ACRSynth_changes.md`
- proveď commit
- přejmenuj chat tak, aby začínal DONE
- vyexportuj session/chat (viz dále)
- dotáhni dostupné archivní materiály, tedy dokumentaci, ROM, obrazy disků, pásků, snapshotů, cartridge, fotek (fotek omezené množství)
- v případě většího množství se zeptej

## Export session
- Celý obsah session vyexportuj do složky `claude_sessions\`.
- Soubor bude v nativním formátu ZIP exportu.
- Název souboru: aktuální čas (`yyyy-MM-dd HH-mm-ss`) + název chatu.
- Pokud název chatu začíná DONE, DONE se do názvu souboru nedává.

## Stažené soubory
Všechny stažené soubory archivuj: zdrojové kódy, ROM, dokumenty, SoundFonty,
banky zvuků, ZIP archivy atd.

Systém ukládání (`%projekt%` = název převzatého projektu, např. `mt32-pi`,
`setbfree`, `beatrix`, `minidexed`):
- `archive\src\%projekt%\` – stažené zdrojové kódy (originální archiv nebo
  klon, nezměněné)
- `archive\doc\%projekt%\` – stažená dokumentace, manuály, datasheety
- `archive\roms\%projekt%\` – ROM (MT-32/CM-32L, JV-880 apod.). ROM nejsou
  volně šiřitelné, nikdy je nedávej do `out\sdcard\` ani do commitu.
- `archive\soundfonts\` – SoundFonty (`.sf2`)
- `archive\banks\%engine%\` – banky a patche enginů (DX7 `.syx`, OPL banky,
  setBfree `.pgm` apod.)
- `archive\tunes\` – MIDI soubory pro testy

Ukládej **původní stažený soubor tak, jak přišel**, včetně zazipovaných
archivů (`.zip`, `.7z`, `.tar.gz` apod.): neukládej jen rozbalený obsah ani
přebalený archiv. Rozbalení pro práci patří vedle, do nové složky, a originál
zůstává nezměněný. U git klonu ulož archiv snapshotu (např. `git archive` nebo
ZIP z GitHubu pro daný commit) a v README uveď commit.

Ke každé složce v archivu patří krátké `README.md`: odkud a kdy byl soubor stažen,
licence, verze nebo commit. Pokud není jasné, kam soubor uložit, zeptej se.

## Testovací kódy a skripty
- Vše archivuj a ke každému testu veď deník `docs\TESTS_%projekt%.md`.
- „Vše“ zahrnuje i pomocné nástroje vzniklé při vývoji nebo ladění: generátory WAV,
  analýzy spektra a zátěže, převodníky bank, skripty pro Docker, MIDI generátory a
  SysEx – i když vznikly jen „na chvíli“ ve scratchpadu. Pokud se jejich výstup
  použil při rozhodování (změřené hodnoty, ověřené parametry), musí jít zopakovat.
- Nástroj ulož do `tests\<oblast>\` hned, jak se poprvé použije k něčemu, co skončí
  v kódu nebo dokumentaci, ne až na konci. Scratchpad slouží jen pro
  mezivýsledky (výstupy, WAVy, obrázky).
- V deníku má nástroj stav `NÁSTROJ`. V záznamu napiš, k čemu se použil.
- Název testu obsahuje čas (`yyyy-MM-dd HH-mm-ss`) + název testu.
- Každý záznam v deníku (nadpis `##`/`###`) má hned pod nadpisem řádek:
  `- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: HAMMOND, LESLIE, CC`
  - Stav: `OK` (prošel), `CHYBA` (ukazuje otevřenou chybu), `ČÁSTEČNĚ`
    (část neověřena), `MĚŘENÍ` (výkon/paměť, srovnávací hodnoty),
    `DIAGNOSTIKA` (jednorázové hledání příčiny), `NÁSTROJ` (pomocný skript),
    `ZASTARALÉ` (už neplatí – napsat, čím je nahrazen)
  - Opakovat: `ano` = vhodný jako regresní test, `ne` = jednorázový
  - Prostředí: `Win`, `Docker`, `Pi3`, `Win + Pi3`
  - Klíče: 3–6 hledatelných slov (engine, soubory, oblast). Stejné věci mají ve
    všech denících stejná slova.
- Když se změní výsledek nebo platnost testu, aktualizuj jeho řádek Stav (např.
  chyba opravena → `OK`, test nahrazen → `ZASTARALÉ` s poznámkou).
- Po každé úpravě deníku spusť
  `C:\ProgramData\anaconda3\python.exe tools\tests_index.py`. Nástroj přegeneruje
  přehled na začátku deníků (blok `INDEX:START`/`INDEX:END` se ručně neupravuje).
  `--check` jen ověří, že index sedí a žádný záznam nemá chybějící Stav.
- Před psaním nového testu nejdřív hledej v přehledech deníků (podle klíčů), jestli
  už podobný test neexistuje. Regresní testy (`Opakovat: ano`), kterých se změna
  týká, po ní znovu spusť (s ohledem na pravidla pro Windows a desku).



# obecný přístup ke kódování
Tradeoff: Tato pravidla preferují opatrnost před rychlostí. U triviálních úkolů použij selský rozum.

## 1\. Nejdřív přemýšlej, pak piš kód

Nepředpokládej. Neskrývej zmatek. Pojmenuj tradeoffy.

Před implementací:

* Své předpoklady řekni nahlas. Pokud si nejsi jistý, zeptej se.  
* Pokud existuje víc možných výkladů, ukaž je — nevybírej potichu.  
* Pokud existuje jednodušší cesta, řekni to. Když to dává smysl, oponuj.  
* Pokud je něco nejasné, zastav se. Pojmenuj, co tě mate. Zeptej se.

## 2\. Nejdřív jednoduchost

Minimum kódu, který řeší daný problém. Nic spekulativního.

* Žádné featury navíc, které nebyly zadány.  
* Žádné abstrakce pro kód použitý jen jednou.  
* Žádná „flexibilita" nebo „konfigurovatelnost", o kterou nikdo nepožádal.  
* Žádné ošetření chyb pro scénáře, které nemůžou nastat.  
* Pokud jsi napsal 200 řádek a šlo to na 50, přepiš to.

Zeptej se sám sebe: „Řekl by senior engineer, že je to zbytečně složité?" Pokud ano, zjednoduš.

## 3\. Zásahy, opravy a updaty

Sahej jen na to, na co musíš. Uklízej jen po sobě.

Když upravuješ existující kód:

* „Nevylepšuj" sousední kód, komentáře ani formátování.  
* Nerefaktoruj věci, které nejsou rozbité.  
* Drž se stávajícího stylu, i kdybys to dělal jinak.  
* Pokud si všimneš nesouvisejícího mrtvého kódu, zmiň ho — nemaž ho.

Když tvé změny vytvoří „osiřelý" kód:

* Smaž importy / proměnné / funkce, které tvé změny udělaly nepoužívanými.  
* Nemaž mrtvý kód, který tu byl už předtím, pokud o to nikdo nepožádá.

Test: Každý změněný řádek by měl jít přímo dohledat k požadavku uživatele.

## 4\. Exekuce podle cíle

Definuj kritéria úspěchu. Cyklicky ověřuj, dokud nesedí.

Z úkolů udělej ověřitelné cíle:

* „Přidej validaci" → „Napiš testy pro neplatné vstupy a pak je doveď k zelené."  
* „Oprav ten bug" → „Napiš test, který bug reprodukuje, a pak ho doveď k zelené."  
* „Zrefaktoruj X" → „Zkontroluj, že testy projdou před i po."

U vícekrokových úkolů sepiš krátký plán:

```
1. [Krok] → ověření: [kontrola]
2. [Krok] → ověření: [kontrola]
3. [Krok] → ověření: [kontrola]
```

&nbsp;

Silná kritéria úspěchu ti umožní pracovat samostatně v cyklu. Slabá kritéria („udělej to, ať to funguje") vyžadují neustálé doptávání.

---

Tato pravidla fungují, když: v diffech je méně zbytečných změn, méně přepisování kvůli překomplikování, a doptávání přichází před implementací, ne až po chybách.