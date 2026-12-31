// =============================================================================
//  TextViewer.h – OSD okno s textem (help aplikace), posun a zalamování
// =============================================================================
//  Návrh: docs/MANUAL_NAVRH.md. Ovládání jako FileBrowser: vlastník volá
//  key() a draw(canvas), když dirty(). Text: řádky oddělené '\n', řádek
//  "# X" je nadpis skupiny (zvýrazněný), dlouhé řádky se zalamují po slovech
//  (pokračování odsazené jako začátek řádku).
//  Klávesy: šipky, PgUp/PgDn, Home/End = posun; Esc, Enter, šipka vlevo,
//  Backspace = zavřít (Close).
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "core/Keyboard.h"
#include "core/osd/UiCanvas.h"

namespace acr {
namespace osd {

class TextViewer {
public:
  enum Result { None, Close };

  // footer = text spodního řádku (prázdný = výchozí nápověda kláves).
  TextViewer(const std::string & title, const std::string & text,
             const std::string & footer = std::string());

  Result key(const KeyEvent & event);
  void draw(UiCanvas & canvas);
  bool dirty() const { return m_dirty; }

private:
  struct Line {
    std::string text;
    bool        heading;
  };

  void wrap(int width);
  void scroll(int delta);

  std::string       m_title;
  std::string       m_text;
  std::string       m_footer;
  std::vector<Line> m_lines;
  int               m_width = -1;     // šířka, pro kterou je m_lines zalomené
  int               m_top = 0;
  int               m_visible = 20;   // řádků textu při posledním draw
  bool              m_dirty = true;
};

} // namespace osd
} // namespace acr
