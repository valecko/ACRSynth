// =============================================================================
//  FileSys.h – přenositelné procházení adresářů a čtení souborů (UTF-8 cesty)
// =============================================================================
//  Pro výběr souborů v OSD menu emulátorů (osd/FileBrowser). Cesty jsou
//  v UTF-8 s oddělovačem podle platformy (Windows '\', jinde '/'):
//    - Windows: FindFirstFileW / _wfopen (cesty převedené z UTF-8),
//    - ostatní (ESP32: VFS, SD karta pod /sd): opendir / readdir / stat.
//  Na ESP32 zatím nepřekládáno (docs/EMU_OSD_NAVRH.md, krok 6).
//
//  MMBasic má vlastní ACR_FindFirst (src/basic/BasicPlatform.h, cesty
//  MMBasicu A:\, ANSI); sjednocení viz TODO_IOS.md.
//
//  Připojené svazky (mount): cesty "PREFIX/..." (např. "PC:/games/x.tap")
//  obslouží objekt Volume místo souborového systému platformy – tak jde
//  soubory číst ze serveru na PC přes sériovou linku (core/remote,
//  tools/acr_file_server.py). Ve svazku je oddělovač vždy '/', kořen
//  svazku je "PC:/". roots() vrací kořeny pro výběr v prohlížeči souborů
//  (disky Windows / SD karta a připojené svazky).
// =============================================================================
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <functional>
#include <string>
#include <vector>

namespace acr {
namespace fs {

#ifdef _WIN32
constexpr char PathSeparator = '\\';
#else
constexpr char PathSeparator = '/';
#endif

struct DirEntry {
  std::string name;     // jen název (bez cesty), UTF-8
  bool        isDir = false;
  bool        isArchive = false;   // ZIP, který server PC rozbaluje (isDir = true, size = ZIP)
  uint64_t    size = 0;
};

// Projde adresář (bez "." a ".."). Vrací false, když adresář nejde otevřít.
// Volá callback pro každou položku; callback vrátí false = přestat.
template <typename F>
bool listDir(const std::string & dir, F callback);

// Totéž bez šablony (implementace).
bool listDirImpl(const std::string & dir, bool (*cb)(const DirEntry &, void *), void * ctx);

template <typename F>
bool listDir(const std::string & dir, F callback)
{
  return listDirImpl(dir, [](const DirEntry & e, void * ctx) { return (*(F *) ctx)(e); }, &callback);
}

// Průběh dlouhé operace (přenos ze serveru): přeneseno / celkem bajtů.
using Progress = std::function<void(uint64_t done, uint64_t total)>;

// Přečte celý soubor (nejvýš maxSize bajtů). false = nejde otevřít, je
// větší než maxSize nebo chyba čtení.
bool readFile(const std::string & path, std::vector<uint8_t> & data, size_t maxSize,
              const Progress & progress = Progress());

// Přečte část souboru: nejvýš count bajtů od offset do out (na konci
// souboru méně, za koncem nic). fileSize = celková délka souboru. Pro média,
// která se nevejdou do RAM celá (páska se čte po blocích). false = chyba.
bool readRange(const std::string & path, uint32_t offset, uint32_t count,
               std::vector<uint8_t> & out, uint32_t & fileSize);

// Otevře místní soubor ke čtení (Windows: cesta UTF-8), pro čtení po částech
// s otevřeným souborem. Svazky (PC:/) ne – nullptr. Zavírá volající (fclose).
FILE * openReadLocal(const std::string & path);
// Totéž pro zápis (přepíše) – soubor zapisovaný po částech (rozbalené VGZ
// na SD kartě). Svazky ne – nullptr.
FILE * openWriteLocal(const std::string & path);
// Vytvoří místní adresář (existující je v pořádku). Svazky ne – false.
bool makeDirLocal(const std::string & path);
// Smaže místní soubor / prázdný adresář, přejmenuje místní soubor nebo
// adresář (cíl nesmí existovat). Svazky ne – false.
bool removeLocal(const std::string & path);
bool removeDirLocal(const std::string & path);
bool renameLocal(const std::string & from, const std::string & to);

// Zapíše soubor celý (přepíše). false = chyba.
bool writeFile(const std::string & path, const void * data, size_t size,
               const Progress & progress = Progress());

class Volume;

// Zápis souboru po částech (přepíše) – pro data, která se nevejdou do RAM
// celá (snímek stroje na ESP32). Místní soubor i svazek; total je jen pro
// průběh. Po chybě další zápisy vrací false, úspěch potvrdí až close().
class Writer {
public:
  Writer(const std::string & path, uint32_t total, const Progress & progress = Progress());
  ~Writer();
  Writer(const Writer &) = delete;
  Writer & operator=(const Writer &) = delete;
  bool write(const void * data, size_t size);
  bool close();
  uint32_t size() const { return m_size; }   // zapsáno bajtů
private:
  std::string m_inner;             // cesta ve svazku
  Volume *    m_volume = nullptr;
  FILE *      m_file = nullptr;
  uint32_t    m_total;
  uint32_t    m_size = 0;
  bool        m_ok = true;
  Progress    m_progress;
};

// Text poslední chyby připojeného svazku ("PC file server not responding"),
// nullptr = žádná nebo chyba místního souborového systému. Maže ji každé
// volání listDir/readFile/writeFile.
const char * lastError();
// Rada k poslední chybě svazku (řádky oddělené '\n', nejvýš 34 znaků), nullptr
// = žádná. Dnes jen když server PC neodpovídá: jak ho spustit.
const char * lastErrorHint();

// --- Připojené svazky ---------------------------------------------------------

// Svazek dostává cestu uvnitř svazku bez prefixu a úvodního '/'
// ("" = kořen, "games/x.tap"), oddělovač '/'.
class Volume {
public:
  virtual ~Volume() {}
  virtual bool listDir(const std::string & path, bool (*cb)(const DirEntry &, void *), void * ctx) = 0;
  virtual bool readFile(const std::string & path, std::vector<uint8_t> & data, size_t maxSize,
                        const Progress & progress) = 0;
  virtual bool writeFile(const std::string & path, const void * data, size_t size,
                         const Progress & progress) = 0;
  // Část souboru (fs::readRange). Výchozí: celý soubor a výřez.
  virtual bool readRange(const std::string & path, uint32_t offset, uint32_t count,
                         std::vector<uint8_t> & out, uint32_t & fileSize);
  // Zápis části od offset (fs::Writer), offset 0 soubor založí / zkrátí.
  // Výchozí: svazek to neumí.
  virtual bool writeRange(const std::string & path, uint32_t offset, const void * data, size_t size)
  { (void) path; (void) offset; (void) data; (void) size; return false; }
  // Text poslední chyby (nullptr = žádná).
  virtual const char * error() const { return nullptr; }
  // Rada k poslední chybě (fs::lastErrorHint), nullptr = žádná.
  virtual const char * errorHint() const { return nullptr; }
};

enum { MaxMounts = 4 };

// Připojí svazek pod prefix ("PC:", bez lomítka; kořen pak "PC:/"), label =
// popis v seznamu kořenů. Svazek musí žít, dokud se neodpojí. false = plno.
bool mount(const char * prefix, const char * label, Volume * volume);
void unmount(const char * prefix);

// Cesta patří připojenému svazku.
bool isMounted(const std::string & path);

struct Root {
  std::string label;   // "C: disk", "SD card", "PC file server"
  std::string path;    // "C:\" (Windows), "/sd", "PC:/"
};

// Kořeny pro výběr: místní (Windows disky, ESP32 /sd, když jde otevřít)
// a připojené svazky.
std::vector<Root> roots();

// Aktuální adresář procesu.
std::string currentDir();

// Adresář spuštěného programu (Windows: složka exe), "" = neznámý (ESP32).
std::string programDir();

// Spojí adresář a název (oddělovač jen jednou).
std::string join(const std::string & dir, const std::string & name);

// Nadřazený adresář ("C:\a\b" -> "C:\a", "C:\a" -> "C:\", "/sd/x" -> "/sd",
// "PC:/a/b" -> "PC:/a", "PC:/a" -> "PC:/"). Pro kořen vrátí totéž.
std::string parent(const std::string & dir);

// Název souboru z cesty (za posledním oddělovačem).
std::string fileName(const std::string & path);

// Přípona souboru (bez tečky) je v seznamu "IQT;BIN" (bez ohledu na
// velikost písmen). Prázdný seznam nebo nullptr = všechno.
bool matchesExtensions(const std::string & name, const char * exts);

} // namespace fs
} // namespace acr
