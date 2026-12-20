# archive/banks/gus – sady patchů pro engine GUS

| Soubor | Původ | Verze | Staženo | Licence |
|---|---|---|---|---|
| `freepats_20060219.orig.tar.gz` (25 789 552 B) | Debian, <http://deb.debian.org/debian/pool/main/f/freepats/> (původní web freepats.opensrc.org už neexistuje, <http://freepats.zenvoid.org/> má jen nové sady SF2/SFZ) | FreePats 2006-02-19 | 2026-12-19 | GPL-2.0-or-later s výjimkou pro skladby (viz `README` v archivu) |
| `freepats_20060219-4.dsc` | Debian, popis zdrojového balíku | 20060219-4 | 2026-12-19 | – |

SHA-256 archivu `70bf8ca084df3903d6c9de43fe20539fc0a553d95cfba4d525da3fe66fda5f10`
souhlasí s `freepats_20060219-4.dsc`. Archiv obsahuje
`freepats-20060219/upstream/freepats-20060219.tar.bz2` – v něm složka
`freepats/` (33 MB): `freepats.cfg` (128 položek: 72 melodických, 56 bicích
patchů `Tone_000`, `Drum_000`), `crude.cfg` (doplní chybějící programy GM
náhradami: 120 melodických, 50 bicích), `README`, `COPYING`.

Rozbaleno pro práci do `out\win\gus\` (Windows; na SD kartu do `gus/`).
Patche se do gitu ani do `sdcard\` nedávají. Test: `tests\gus\run_gus_test.ps1
D:\Sources\CPP\ACRSynth\out\win\gus freepats.cfg`.
