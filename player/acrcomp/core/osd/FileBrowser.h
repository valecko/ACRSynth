// =============================================================================
//  FileBrowser.h – výběr souboru v OSD menu (adresáře, filtr přípon)
// =============================================================================
//  Návrh: docs/EMU_OSD_NAVRH.md, kap. 6. Okno přes skoro celé plátno:
//  nahoře aktuální adresář, pod ním seznam – nejdřív ".." a adresáře,
//  pak soubory s příponou z filtru (Tab = všechny soubory / jen filtr),
//  setříděné bez ohledu na velikost písmen, vpravo velikost nebo <DIR>.
//
//  Klávesy: šipky, PgUp/PgDn, Home/End, první písmeno = skok, Enter =
//  otevřít adresář / vybrat soubor, Backspace = nadřazený adresář,
//  Tab = filtr, Esc = zpět. Výsledek přes key(): Selected (path()) nebo Cancel.
//
//  Kořeny: z kořene adresáře vede ".." (Backspace) na seznam kořenů
//  (fs::roots(): disky Windows, SD karta, "PC file server" = svazek PC:/
//  ze serveru tools/acr_file_server.py), když je kam přepnout. Chyba
//  svazku (server neběží) se ukáže místo seznamu (fs::lastError()).
//
//  Paměť: nejvýš MaxEntries položek, uložených těsně za sebou v blocích po
//  BlockSize (položka = 10 B + jméno) a k nim pole ukazatelů. Alokuje se
//  mallocem a jen dokud zbývá MemoryReserve: na ESP32 (bez výjimek C++) by
//  nepovedený růst vektoru shodil desku. Co se nevejde, se ořízne a ohlásí
//  v titulku ("+more"), stejně jako adresář větší než MaxEntries.
// =============================================================================
#pragma once

#include <stdint.h>
#include <string>

#include "core/Keyboard.h"
#include "core/osd/UiCanvas.h"

namespace acr {
namespace osd {

class FileBrowser {
public:
  enum { MaxEntries = 512 };
  enum Result { None, Selected, Cancel };

  // title = titulek okna, exts = filtr "IQT;BIN" (nullptr = všechno).
  // dir "" = seznam jednotek; select = položka, která bude vybraná (jméno
  // souboru, nebo v seznamu jednotek cesta kořene, např. "PC:/").
  FileBrowser(const char * title, const std::string & dir, const char * exts,
              const std::string & select = std::string());
  ~FileBrowser() { clear(); }
  FileBrowser(const FileBrowser &) = delete;
  FileBrowser & operator=(const FileBrowser &) = delete;

  Result key(const KeyEvent & event);
  void draw(UiCanvas & canvas);
  bool dirty() const { return m_dirty; }
  // Překreslit celé okno při dalším draw (např. po zavření okna nad ním).
  void invalidate() { m_dirty = true; }

  const std::string & path() const { return m_path; }   // vybraný soubor
  const std::string & dir() const { return m_dir; }     // aktuální adresář

private:
  enum { BlockSize = 512, MemoryReserve = 2048 };
  enum : uint8_t { KindParent, KindDir, KindFile };   // i pořadí v seznamu
  struct Entry {
    uint32_t sizeLo, sizeHi;
    uint8_t  kind;
    bool     isRoot;        // seznam kořenů: za name následuje cesta kořene
    char     name[2];       // jméno (u kořene popis) s nulou, dál podle délky

    bool isParent() const { return kind == KindParent; }
    bool isDir() const { return kind != KindFile; }
    uint64_t size() const { return ((uint64_t) sizeHi << 32) | sizeLo; }
    const char * root() const;   // cesta kořene, "" = není kořen
  };
  struct Block {
    Block * next;
    size_t  used, size;     // bajtů dat za hlavičkou
  };

  void clear();
  // false = není paměť (položka se nepřidala)
  bool add(uint8_t kind, const std::string & name, uint64_t size, const std::string & root = std::string());
  const Entry & entry(int i) const { return *m_entries[i]; }

  void loadRoots(std::string select);
  bool hasOtherRoots() const;

  void load(std::string dir, std::string select = std::string());
  void move(int delta);
  void fixTop();

  std::string        m_title;
  std::string        m_exts;
  std::string        m_dir;
  std::string        m_path;
  Block *            m_blocks = nullptr;   // data položek
  Entry **           m_entries = nullptr;  // položky v pořadí seznamu
  int                m_count = 0;
  int                m_capacity = 0;
  bool               m_all = false;        // Tab: všechny soubory
  bool               m_truncated = false;  // víc než MaxEntries nebo málo paměti
  bool               m_error = false;      // adresář nejde otevřít
  std::string        m_errorText;          // text chyby svazku (server)
  std::string        m_errorHint;          // rada k chybě (řádky '\n')
  int                m_sel = 0;
  int                m_top = 0;
  int                m_visible = 20;       // řádků seznamu při posledním draw
  bool               m_dirty = true;
};

} // namespace osd
} // namespace acr
