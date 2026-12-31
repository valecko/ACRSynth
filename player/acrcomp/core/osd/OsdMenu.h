// =============================================================================
//  OsdMenu.h – widgety OSD menu: zásobník obrazovek (menu, zpráva)
// =============================================================================
//  Návrh: docs/EMU_OSD_NAVRH.md, kap. 6. Obecné – nic neví o emulátorech:
//  položky menu nese číslo příkazu (cmd), které vrátí key() a vyřídí
//  vlastník (EmuHost). Obsah menu vytváří MenuBuilder podle čísla menu, a to
//  znovu při refresh() (stav se mohl změnit), výběr zůstane.
//
//  Obrazovky:
//    - menu: seznam položek (zaškrtnutí, nápověda vpravo – rychlá klávesa,
//      podmenu, oddělovač, zakázaná položka), posouvá se, když se nevejde;
//    - zpráva: text do 4 řádků (\n) a tlačítka OK nebo Yes/No.
//  Podmenu a zprávy se kreslí kaskádovitě přes rodiče. Dole je řádek
//  s nápovědou kláves.
//
//  Klávesy (jen stisky): šipky nahoru/dolů, Home/End, PgUp/PgDn, Enter nebo
//  šipka vpravo = vybrat, Esc / šipka vlevo / Backspace = zpět, první
//  písmeno = skok na položku. Ve zprávě šipky/Tab = tlačítko, Y/N, Enter.
//
//  Paměť: pevná pole, žádná další halda. Položky všech otevřených menu mají
//  společnou zásobu MaxItems (menu Altairu jich má 34, podmenu málo). Vlastník
//  OsdMenu vytvoří při otevření menu a po zavření zruší.
// =============================================================================
#pragma once

#include <stdint.h>

#include "core/Keyboard.h"
#include "core/osd/UiCanvas.h"

namespace acr {
namespace osd {

class OsdMenu;

// Vytváří obsah menu podle čísla (volá addItem/addSeparator/setTitle).
class MenuBuilder {
public:
  virtual ~MenuBuilder() {}
  virtual void buildMenu(uint16_t menuId, OsdMenu & menu) = 0;
};

class OsdMenu {
public:
  enum {
    MaxScreens = 4,
    MaxItems   = 96,   // položek i se separátory ve všech otevřených menu dohromady
    MaxLabel   = 34,   // znaků popisu položky (s koncovou nulou)
    MaxHint    = 8,
    MaxTitle   = 32,
    MaxMessage = 160,
    MaxValue   = 20,
  };

  // Výsledek klávesy.
  struct Event {
    enum Type { None, Command, Close } type;
    uint16_t cmd;    // Command: číslo příkazu položky nebo tlačítka Yes
    int8_t   delta;  // řádek volby: +1 další hodnota (→, Enter, mezerník), -1 předchozí (←)
  };

  explicit OsdMenu(MenuBuilder & builder) : m_builder(builder) {}

  // --- Obrazovky ----------------------------------------------------------
  void openMenu(uint16_t menuId);
  // Zpráva; yesNo = tlačítka Yes/No (Yes vrátí yesCmd), jinak OK.
  // Výchozí tlačítko u Yes/No je No; defaultYes = Yes (potvrzení běžné akce).
  void openMessage(const char * title, const char * text, bool yesNo = false, uint16_t yesCmd = 0,
                   bool defaultYes = false);
  void back();                 // zavře horní obrazovku
  void refresh();              // znovu vytvoří obsah všech menu
  bool empty() const { return m_count == 0; }

  // --- Vytváření obsahu (z MenuBuilder::buildMenu) -------------------------
  void setTitle(const char * title);
  // check: -1 = bez zaškrtávátka, 0/1 = [ ] / [x]
  void addItem(const char * label, uint16_t cmd, bool enabled = true,
               const char * hint = nullptr, int check = -1, bool submenu = false);
  void addSeparator();
  // Řádek volby: popis vlevo, hodnota vpravo "< value >"; ←/→ vrátí
  // Command s delta -1/+1 (Enter a mezerník +1). changed = '*' před popisem.
  void addOption(const char * label, uint16_t cmd, const char * value, bool enabled = true,
                 bool changed = false);

  // --- Ovládání a kreslení ---------------------------------------------------
  Event key(const KeyEvent & event);
  bool dirty() const { return m_dirty; }
  void markDirty() { m_dirty = true; }
  void draw(UiCanvas & canvas);   // všechny obrazovky a řádek nápovědy

private:
  struct Item {
    char     label[MaxLabel];
    char     hint[MaxHint];
    uint16_t cmd;
    bool     enabled;
    bool     separator;
    bool     submenu;
    bool     option;     // řádek volby (value)
    bool     changed;    // volba změněná proti platné konfiguraci
    int8_t   check;
    char     value[MaxValue];
  };

  struct Screen {
    enum Kind : uint8_t { Menu, Message } kind;
    uint16_t menuId;
    char     title[MaxTitle];
    Item *   items;      // v m_items za položkami obrazovek pod ní (build)
    uint8_t  itemCount;
    uint8_t  sel;        // vybraná položka / tlačítko (0 = Yes/OK, 1 = No)
    uint8_t  top;        // první zobrazená položka
    char     text[MaxMessage];
    bool     yesNo;
    uint16_t yesCmd;
    // rozložení z posledního draw (buňky)
    int      col, row, w, h;
  };

  void build(Screen & s);
  Item * newItem();   // další položka vytvářeného menu, nullptr = zásoba došla
  bool selectable(const Screen & s, int i) const;
  void moveSel(Screen & s, int dir, int steps);
  int  visibleItems(const Screen & s) const;
  void layout(UiCanvas & canvas, int index);
  void drawMenu(UiCanvas & canvas, Screen & s);
  void drawMessage(UiCanvas & canvas, Screen & s);
  void drawFooter(UiCanvas & canvas);
  Event menuKey(Screen & s, const KeyEvent & event);
  Event messageKey(Screen & s, const KeyEvent & event);

  MenuBuilder & m_builder;
  Screen        m_screens[MaxScreens];
  Item          m_items[MaxItems];
  int           m_count = 0;
  Screen *      m_building = nullptr;   // menu, které právě vytváří builder
  bool          m_dirty = true;
  int           m_maxRows = 30;         // řádků plátna při posledním draw
};

} // namespace osd
} // namespace acr
