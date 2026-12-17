# Combo – tranzistorové combo varhany (engine 16)

Vlastní model tranzistorových varhan 60. let: **Vox Continental**, **Farfisa
Compact**, **Ace Tone** a **Yamaha YC**. Žádný převzatý kód, žádné ROM.

> **Modely jsou přiblížení.** Hodnoty součástek jsou z veřejně popsaných
> servisních údajů (Vox V301H, Farfisa SE-26/27/28, ruční překres obvodů
> Ace Tone) a z literatury, část je odhadnutá. U Yamahy schéma tvarování chybí
> úplně, hodnoty jsou odvozené z popisu zvuku. Filtry jsou ověřené analyticky
> (přenosová funkce v C++ testu), ne simulací SPICE. Až uživatel dodá schémata,
> modely se zpřesní, případně přibudou další (postup viz „Jak přidat model“).
> Stažené dokumenty jsou v `archive/doc/combo/`, PDF se zatím nezpracovávala.

- Kód: `src/synth/combosynth.cpp` (obal `CComboSynth`), `src/synth/combo/`
  (`combofilter` návrh filtrů, `combomodels` modely, `combocore` syntéza).
- Testy: `tests/combo/` (deník `TESTS_COMBO.md`), úkoly `TODO_COMBO.md`.
- Výběr: menu (za Pd), `default_synth = combo`, SysEx `F0 7D 03 10 F7`.

## Jak vzniká zvuk

1. **Generátory:** 12 oscilátorů nejvyšší oktávy (C–H). Nižší oktávy jsou
   děliče 2:1 (flip-flopy), takže všechny oktávy jedné noty mají pevnou fázovou
   vazbu jako v originálu. Obdélníky jsou pásmově omezené (PolyBLEP); oprava se
   počítá jen blízko hran. Fáze se při startu náhodně rozhodí.
2. **Vibrato** moduluje kmitočet hlavních oscilátorů (všechny oktávy naráz).
   Kmitočet odpovídá RC fázovému oscilátoru ze schématu (Vox 5,8 Hz, Farfisa
   6,5 Hz, Ace Tone 7 Hz, Yamaha 6 Hz), knob K1 ho mění.
3. **Klíčování:** klávesa připojí odbočky generátorů na sběrnice rejstříků.
   Náběh je skoro okamžitý (Vox 0,08 ms a 2 ms zákmitů kontaktu = klik), Farfisa
   a Yamaha mají měkčí klíčování, perkuse má vlastní dozvuk.
4. **Tvarovací filtry:** RC (u Yamahy i LC) články spočítané z hodnot součástek:
   přenos článku → polynomy → bilineární transformace → bikvady. Vox má filtry
   přímo na kartách generátorů (21 sítí podle oktávy děliče), ostatní modely
   na sběrnicích rejstříků (flétny po oktávových sekcích).
5. **Výstup:** jas (náklon 1,5 kHz), předzesilovač s mírnou saturací (tanh),
   expression a hlasitost, DC filtr, **Leslie** (dělení 800 Hz, roh se
   zpožděním ±0,3 ms a AM, buben AM; pomalu 0,8 / 0,67 Hz, rychle 6,8 / 5,9 Hz,
   rozjezd 0,6 s / 3,5 s) a **dozvuk** (4 hřebenové + 2 všepropustné filtry na
   kanál). Leslie i dozvuk jsou vlastní jednoduché, ne ze setBfree.

Polyfonie je neomezená (všechny klávesy), generátory jsou společné.

## Modely (varianta) a rejstříky F1–F8

| Model | F1 | F2 | F3 | F4 | F5 | F6 | F7 | F8 |
|---|---|---|---|---|---|---|---|---|
| **Vox Continental** | 16' | 8' | 4' | IV mixture | Flute `~` | Reed `M` | II 5 1/3+1 3/5 | 2' |
| **Farfisa Compact** | Flute 16' | Flute 8' | Flute 4' | Oboe 8' | Trumpet 8' | Strings 16' | Strings 8+4 | Piccolo 4' |
| **Ace Tone** | Tibia 16' | Tibia 8' | Tibia 4' | Piccolo 2' | Oboe 8' | Horn 8' | Violina 4' | Viole 8' |
| **Yamaha YC** | Flute 16' | Flute 8' | Flute 5 1/3' | Flute 4' | Flute 2 2/3' | Flute 2' | Brass 8' | String 8' |

- **Vox:** táhla mají 8 poloh, úroveň podle odporového žebříku (stopová táhla
  proudově, tónová táhla `~` a `M` napěťovou odbočkou). Horní řady mixtur
  se lámou (breakback) jako v originálu.
- **Farfisa:** flétny mají filtr po oktávových sekcích (FD10), ostré hlasy síť
  FA10. Perkuse (CC 80) a basový manuál (CC 81: klávesy pod C3 hrají jen basové řady).
- **Ace Tone:** sítě podle ručních překresů (ozvalveamps.org), **přibližné**.
- **Yamaha:** **aproximace** – schéma tvarování YC-30/45D nebylo k dispozici.
  Měkká flétna (třípólové RC po oktávách), brass s LC rezonátorem, perkuse.

## Registrace (preset)

| # | Vox Continental | Farfisa Compact | Ace Tone | Yamaha YC |
|---|---|---|---|---|
| 1 | Classic Reed | Full Combo | Bright Combo | Soft Flute 8 |
| 2 | Full Reed | Sharp Oboe | Tibia 16+8+4 | Flute 16+8+4 |
| 3 | Mellow Flute | Trumpet Lead | Oboe Solo | Full Flutes |
| 4 | Flute 16+8 | Strings 16+8 | Horn and Tibia | Quint Flute |
| 5 | Reed and Flute | Flute 8+4 | Violins | Brass 8 |
| 6 | Bright Mixture | Bass and Reed | Piccolo Top | Strings 8 |
| 7 | Thin Reed 8 | Perc Flute | Reedy Lead | Flute and Brass |
| 8 | Hollow Quint | Reed 16+8 | Full Ace | Perc Flute |
| 9 | Bass 16 | All Tabs | Soft Tibia 8 | Bright Lead |
| 10 | Soft Ballad | Mellow 16+8 | – | Ensemble |

Registrace nastaví rejstříky, hloubku vibrata a perkusi. Táhla F1–F8 pak
rejstříky mění. Program change vybere registraci (dokola, bez hlášky).

## MIDI

| Zpráva | Funkce | Knob / táhlo |
|---|---|---|
| CC 102–109 | rejstříky 1–8 | F1–F8 |
| CC 11 | expression | F9 |
| CC 76 | rychlost vibrata (½× až 2×, střed = model) | K1 |
| CC 77 | hloubka vibrata | K2 |
| CC 74 | jas | K3 |
| CC 19 | saturace předzesilovače | K4 |
| CC 1 | Leslie pomalu (< 64) / rychle | K5 |
| CC 92 | mix Leslie (0 = vypnuto) | K6 |
| CC 91 | dozvuk | K7 |
| CC 94 | ladění ±50 centů | K8 |
| CC 80 | perkuse (Farfisa, Yamaha) | – |
| CC 81 | basový manuál (Farfisa) | – |
| CC 7 | hlasitost | – |
| CC 120 / 121 / 123 | ticho / reset ovladačů / uvolnit klávesy | – |
| pitch bend | ±`pitch_bend_range` půltónů | – |

## Nastavení `[combo]` v `mt32-pi.cfg`

| Klíč | Výchozí | Význam |
|---|---|---|
| `gain` | 1,0 | zesílení enginu |
| `channel` | 0 | MIDI kanál (0 = všechny) |
| `model` | 1 | 1 Vox, 2 Farfisa, 3 Ace Tone, 4 Yamaha |
| `preset` | 1 | registrace po startu |
| `pitch_bend_range` | 2 | 0–24 půltónů |
| `reverb` | 20 | dozvuk 0–127 |
| `leslie` | 0 | mix Leslie 0–127 |

## Displej

OLED: řádek 1 číslo a název registrace, řádek 2 model a počet znějících kláves,
vpravo úroveň výstupu. Informační displej ukazuje totéž a profil knobů.

## Ověření

Host test `tests/combo` (Docker): A4 = 440,000 Hz, oktávy 2 : 1, 48 filtrů
proti analogovému přenosu (≤ 1 dB, 30 Hz–5 kHz), vibrato podle modelu, 61 kláves
najednou, zátěž 35–55 ms CPU na 1 s na PC. Netlisty pro ngspice jsou
v `tests/combo/spice/` pro pozdější kontrolu, simulace SPICE se zatím
nepoužívá (viz `TODO_COMBO.md`). Demo WAVy: `out/combo/combo_*.wav`.
**Na Pi 3 neověřeno.**

## Jak přidat model (nebo zpřesnit existující) ze schématu

Model je **jen data** v `src/synth/combo/combomodels.cpp`. Jádro
(`combocore.cpp`) se nemění: generátory, klíčování, vibrato, filtry, perkuse,
basový manuál i výstup čtou všechno z tabulky `ModelTable` (struktura `TModel`
v `include/synth/combo/combocore.h`).

### 1. Co ze schématu vyčíst

| Část schématu | Co hledat | Kam to patří |
|---|---|---|
| Generátor a děliče | rozsah hlavních oscilátorů (nejvyšší oktáva), nejnižší a nejvyšší nota, co se děje nad rozsahem (opakování oktávy, NC kontakty) | `nGenLow`, `nGenHigh`, `bBreakTop` |
| Karta generátoru | RC člen za každým děličem (R, C k zemi, vazební C), liší-li se podle skupin not | `TGenShaping` (`pNetworks`, `nGroups`, `nDividers`, `nTopOctave`, `GroupOfClass`) |
| Kontakty kláves | které stopy (16', 8', 5 1/3'…) jdou na kterou sběrnici a kterým táhlem | `TRank` (posun v půltónech, sběrnice, táhlo, zesílení) |
| Tvarovací filtry rejstříků | příčkový článek od sběrnice k výstupu: sériové R/C/L, R/C/LC k zemi, odpor zdroje a zátěže (0 = virtuální země) | `TElement` + `TNetwork`, hlas `TVoice` |
| Flétny po oktávách | filtr se mění s oktávou generátoru | `pSectFilters`, `nSectBase` (MIDI nota prvního C), hlas s `bSectioned` |
| Táhla | posuvník (lineární) nebo odporový žebřík (8 rezistorů, odpor zdroje) | `StopCurves`, `TLadder` |
| Vibrato | RC fázový oscilátor: R a C článků (kmitočet 1 / (2π·R·C·√6)), nebo udaný kmitočet; hloubka v centech, tvar | `nVibR`, `nVibC`, `nVibratoHz`, `nVibratoCents`, `nVibratoClip` |
| Klíčování | náběh / uvolnění (RC klíčovacího obvodu), zákmity kontaktu | `nAttackMs`, `nReleaseMs`, `nBounceMs` |
| Perkuse | stopa, sběrnice, doba doznívání | `nPercOffset`, `nPercBus`, `nPercDecayS` |
| Basový manuál | dělicí bod, sběrnice, úroveň | `nBassSplit`, `nBassBus`, `nBassGain` |
| Předzesilovač | míra saturace (výchozí), vyrovnání hlasitosti | `nDrive`, `nOutGain` |

Hodnoty se zapisují v ohmech, faradech a henry (konstanty `k`, `n`, `p`).
Komentář u hodnot uvede, odkud jsou (obrázek, pozice součástky) a co je
odhad.

### 2. Kam to zapsat

1. Sítě (`TElement` pole + `TNetwork`) a řady (`TRank`), hlasy (`TVoice`),
   registrace (`TPreset`, 8–12, obecné názvy) do nového bloku
   v `combomodels.cpp`.
2. Každou novou síť přidat do `AllNetworks` (filtry karet generátoru se
   přidají samy přes `pGenShaping`) – tak ji zkontroluje test.
3. Položku do `ModelTable` a `Models` v `combocore.h` o 1 víc (hlídá to
   `static_assert`). Názvy táhel v `StopNames` (F1–F8), název modelu je název
   varianty na OLED.
4. `README_COMBO.md` (tabulka rejstříků a registrací), `[combo] model`
   v `sdcard/mt32-pi.cfg` a `include/config.def` (horní mez).

### 3. Jak to ověřit

- **Host test** `tests/combo` (příkaz v `TESTS_COMBO.md`): ladění A4 a oktávy,
  každá síť číslicově proti analogovému přenosu (≤ 1 dB, 30 Hz–5 kHz), vibrato
  proti kmitočtu z tabulky modelu, 61 kláves, zátěž, demo WAV. Nový model
  projde všemi smyčkami přes `Models` sám, demo WAV je potřeba doplnit.
- **Přenosová funkce** sítě se dá spočítat i nezávisle (Python, `scipy.signal`)
  z polynomů článku; test vypisuje návrh každé sítě (počet pólů a sekcí)
  a odchylku číslicového filtru od analogového přenosu.
- **ngspice** (volitelné, až to uživatel povolí): `combo_test --netlists`
  zapíše netlisty `.cir`, `tests/combo/spice.sh` je nasimuluje a `combo_test`
  pak výsledky porovná s návrhem (≤ 0,1 dB).
- **Úroveň:** akord 4 kláves běžné registrace má na výstupu špičku kolem 0,3–0,6;
  jinak upravit `nOutGain` modelu.
