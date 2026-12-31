// TextViewer.cpp – OSD okno s textem (TextViewer.h).

#include "core/osd/TextViewer.h"

namespace acr {
namespace osd {

TextViewer::TextViewer(const std::string & title, const std::string & text, const std::string & footer)
  : m_title(title), m_text(text), m_footer(footer)
{
  if (m_footer.empty())
    m_footer = "Up/Down PgUp/PgDn=scroll  Esc=back";
}

// Zalomí text na šířku width znaků.
void TextViewer::wrap(int width)
{
  m_width = width;
  m_lines.clear();
  if (width < 8)
    width = 8;
  size_t pos = 0;
  while (pos <= m_text.size()) {
    size_t end = m_text.find('\n', pos);
    if (end == std::string::npos)
      end = m_text.size();
    std::string line = m_text.substr(pos, end - pos);
    pos = end + 1;
    if (!line.empty() && line[line.size() - 1] == '\r')
      line.erase(line.size() - 1);
    if (line.size() >= 2 && line[0] == '#' && line[1] == ' ') {
      m_lines.push_back({ line.substr(2, (size_t) width), true });
      continue;
    }
    size_t indent = 0;
    while (indent < line.size() && line[indent] == ' ')
      ++indent;
    if ((int) indent + 2 > width / 2)
      indent = 0;
    // pokračování o 2 proti začátku řádku; u řádku "klávesa   popis" pod
    // sloupec popisu (první text za mezerou aspoň 2 znaky v levé polovině)
    size_t hang = indent + 2;
    const size_t gap = line.find("  ", indent);
    if (gap != std::string::npos) {
      const size_t desc = line.find_first_not_of(' ', gap);
      if (desc != std::string::npos && (int) desc <= width / 2)
        hang = desc;
    }
    while ((int) line.size() > width) {
      int cut = width;
      while (cut > (int) hang && line[(size_t) cut] != ' ')
        --cut;
      if (cut <= (int) hang)
        cut = width;   // slovo delší než řádek
      m_lines.push_back({ line.substr(0, (size_t) cut), false });
      size_t rest = (size_t) cut;
      while (rest < line.size() && line[rest] == ' ')
        ++rest;
      line = std::string(hang, ' ') + line.substr(rest);
    }
    m_lines.push_back({ line, false });
    if (end >= m_text.size())
      break;
  }
  while (!m_lines.empty() && m_lines.back().text.empty() && !m_lines.back().heading)
    m_lines.pop_back();
}

void TextViewer::scroll(int delta)
{
  int maxTop = (int) m_lines.size() - m_visible;
  if (maxTop < 0)
    maxTop = 0;
  int top = m_top + delta;
  if (top > maxTop) top = maxTop;
  if (top < 0) top = 0;
  if (top != m_top) {
    m_top = top;
    m_dirty = true;
  }
}

TextViewer::Result TextViewer::key(const KeyEvent & event)
{
  if (!event.pressed)
    return None;
  const int page = m_visible > 1 ? m_visible - 1 : 1;
  switch (event.code) {
    case KeyUp:       scroll(-1); return None;
    case KeyDown:     scroll(1); return None;
    case KeyPageUp:   scroll(-page); return None;
    case KeyPageDown:
    case ' ':         scroll(page); return None;
    case KeyHome:     scroll(-(int) m_lines.size()); return None;
    case KeyEnd:      scroll((int) m_lines.size()); return None;
    case KeyEscape:
    case KeyEnter:
    case KeyLeft:
    case KeyBackspace: return Close;
  }
  return None;
}

void TextViewer::draw(UiCanvas & canvas)
{
  UiCanvas::Batch batch(canvas);   // okno najednou, bez přeblikání (UiCanvas::beginBatch)
  const UiColors & c = canvas.colors();
  const int col = 1, row = 1;
  const int w = canvas.columns() - 2;
  const int h = canvas.rows() - 3;   // pod oknem řádek nápovědy
  const int inner = w - 4;
  if (inner != m_width)
    wrap(inner);
  canvas.fillCells(col, row, w, h, c.back);
  canvas.frameCells(col, row, w, h, c.frame);

  // titulek
  std::string title = m_title.substr(0, (size_t) (w - 6 > 0 ? w - 6 : 0));
  const int tl = (int) title.size() + 2;
  const int tc = col + (w - tl) / 2;
  canvas.drawChar(tc, row, ' ', c.titleText, c.titleBack);
  canvas.drawText(tc + 1, row, title.c_str(), c.titleText, c.titleBack);
  canvas.drawChar(tc + tl - 1, row, ' ', c.titleText, c.titleBack);

  m_visible = h - 2;
  if (m_visible < 1)
    m_visible = 1;
  scroll(0);   // po změně velikosti udržet m_top v rozsahu
  for (int k = 0; k < m_visible && m_top + k < (int) m_lines.size(); ++k) {
    const Line & l = m_lines[(size_t) (m_top + k)];
    const int r = row + 1 + k;
    if (l.heading) {
      canvas.fillCells(col + 1, r, w - 2, 1, c.selBack);
      canvas.drawText(col + 2, r, l.text.c_str(), c.selText, c.selBack, inner);
    } else {
      canvas.drawText(col + 2, r, l.text.c_str(), c.text, c.back, inner);
    }
  }
  if (m_top > 0)
    canvas.drawChar(col + w - 2, row, '^', c.frame, c.back);
  if (m_top + m_visible < (int) m_lines.size())
    canvas.drawChar(col + w - 2, row + h - 1, 'v', c.frame, c.back);

  const int fr = canvas.rows() - 1;
  canvas.fillCells(0, fr, canvas.columns(), 1, c.titleBack);
  canvas.drawText(1, fr, m_footer.c_str(), c.titleText, c.titleBack, canvas.columns() - 2);
  m_dirty = false;
}

} // namespace osd
} // namespace acr
