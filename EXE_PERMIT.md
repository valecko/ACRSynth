# Povolené nástroje

Nástroje, které Claude smí spouštět bez ptaní (viz `CLAUDE.md`).

| Nástroj | Cesta | K čemu | Povoleno |
|---|---|---|---|
| Docker | `C:\Program Files\Docker\Docker\resources\bin\docker.exe` | build v kontejneru `mt32pi-build` (`docker/*.sh`) | 2026-12-06 |
| git | `git` (Git for Windows) | práce s repozitářem ACRSynth; push jen po dotazu | 2026-12-06 |

Příkaz pro build Hammondu (z kořene repozitáře):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/docker/build_hammond.sh
```
