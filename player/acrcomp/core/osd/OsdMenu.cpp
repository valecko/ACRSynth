// OsdMenu.cpp – widgety OSD menu (OsdMenu.h).

#include "core/osd/OsdMenu.h"

#include <stdio.h>
#include <string.h>

namespace acr {
namespace osd {

namespace {

void copyText(char * dst, size_t size, const char * src)
{
  snprintf(dst, size, "%s", src ? src : "");
}

char lower(char c)
{
  return (c >= 'A' && c <= 'Z') ? (char) (c - 'A' + 'a') : c;
}

int len(const char * s)
{
  return (int) strlen(s);
}

} // namespace

// --- Obrazovky ---------------------------------------------------------------

void OsdMenu::openMenu(uint16_t menuId)
{
  if (m_count >= MaxScreens)
    return;
  Screen & s = m_screens[m_count++];
  s.kind = Screen::Menu;
  s.menuId = menuId;
  s.sel = 0;
  s.top = 0;
  build(s);
  if (!selectable(s, s.sel))
    moveSel(s, 1, 1);
  m_dirty = true;
}

void OsdMenu::openMessage(const char * title, const char * text, bool yesNo, uint16_t yesCmd, bool defaultYes)
{
  if (m_count >= MaxScreens)
    --m_count;   // místo pro zprávu je důležitější než nejhlubší menu
  Screen & s = m_screens[m_count++];
  s.kind = Screen::Message;
  s.menuId = 0;
  copyText(s.title, sizeof(s.title), title);
  copyText(s.text, sizeof(s.text), text);
  s.itemCount = 0;
  s.yesNo = yesNo;
  s.yesCmd = yesCmd;
  s.sel = yesNo && !defaultYes ? 1 : 0;   // u Yes/No je výchozí No (bezpečnější), když volající nechce Yes
  s.top = 0;
  m_dirty = true;
}

void OsdMenu::back()
{
  if (m_count > 0)
    --m_count;
  m_dirty = true;
}

void OsdMenu::refresh()
{
  for (int i = 0; i < m_count; ++i) {
    Screen & s = m_screens[i];
    if (s.kind != Screen::Menu)
      continue;
    build(s);
    if (s.sel >= s.itemCount)
      s.sel = s.itemCount ? (uint8_t) (s.itemCount - 1) : 0;
    if (!selectable(s, s.sel))
      moveSel(s, 1, 1);
  }
  m_dirty = true;
}

void OsdMenu::build(Screen & s)
{
  s.items = m_items;
  for (const Screen * below = m_screens; below != &s; ++below)
    s.items += below->itemCount;
  s.itemCount = 0;
  s.title[0] = 0;
  m_building = &s;
  m_builder.buildMenu(s.menuId, *this);
  m_building = nullptr;
}

// --- Vytváření obsahu ----------------------------------------------------------

void OsdMenu::setTitle(const char * title)
{
  if (m_building)
    copyText(m_building->title, sizeof(m_building->title), title);
}

OsdMenu::Item * OsdMenu::newItem()
{
  if (!m_building || m_building->items + m_building->itemCount >= m_items + MaxItems)
    return nullptr;
  return &m_building->items[m_building->itemCount++];
}

void OsdMenu::addItem(const char * label, uint16_t cmd, bool enabled, const char * hint,
                      int check, bool submenu)
{
  Item * item = newItem();
  if (!item)
    return;
  Item & it = *item;
  copyText(it.label, sizeof(it.label), label);
  copyText(it.hint, sizeof(it.hint), hint);
  it.cmd = cmd;
  it.enabled = enabled;
  it.separator = false;
  it.submenu = submenu;
  it.option = false;
  it.changed = false;
  it.check = (int8_t) check;
  it.value[0] = 0;
}

void OsdMenu::addOption(const char * label, uint16_t cmd, const char * value, bool enabled,
                        bool changed)
{
  Item * item = newItem();
  if (!item)
    return;
  --m_building->itemCount;   // vyplní ji addItem
  addItem(label, cmd, enabled);
  Item & it = *item;
  it.option = true;
  it.changed = changed;
  copyText(it.value, sizeof(it.value), value);
}

void OsdMenu::addSeparator()
{
  Item * item = newItem();
  if (!item)
    return;
  Item & it = *item;
  it.label[0] = it.hint[0] = 0;
  it.cmd = 0;
  it.enabled = false;
  it.separator = true;
  it.submenu = false;
  it.option = false;
  it.changed = false;
  it.check = -1;
  it.value[0] = 0;
}

// --- Ovládání --------------------------------------------------------------------

bool OsdMenu::selectable(const Screen & s, int i) const
{
  return i >= 0 && i < s.itemCount && s.items[i].enabled && !s.items[i].separator;
}

int OsdMenu::visibleItems(const Screen & s) const
{
  const int maxItems = m_maxRows - 4;   // rámeček a řádek nápovědy
  return s.itemCount < maxItems ? s.itemCount : (maxItems > 1 ? maxItems : 1);
}

// Posune výběr o steps vybratelných položek směrem dir (+1/-1), bez přetečení
// přes okraj (kromě jednoho kroku – ten na konci přeskočí na začátek).
void OsdMenu::moveSel(Screen & s, int dir, int steps)
{
  if (s.itemCount == 0)
    return;
  int i = s.sel;
  for (int moved = 0; moved < steps;) {
    int j = i + dir;
    while (j >= 0 && j < s.itemCount && !selectable(s, j))
      j += dir;
    if (j < 0 || j >= s.itemCount) {
      if (steps > 1 || moved > 0)
        break;
      // jeden krok přes okraj: dokola
      j = dir > 0 ? 0 : s.itemCount - 1;
      while (j >= 0 && j < s.itemCount && !selectable(s, j))
        j += dir;
      if (j < 0 || j >= s.itemCount)
        break;
    }
    i = j;
    ++moved;
  }
  s.sel = (uint8_t) i;
  const int vis = visibleItems(s);
  if (s.sel < s.top)
    s.top = s.sel;
  if (s.sel >= s.top + vis)
    s.top = (uint8_t) (s.sel - vis + 1);
  m_dirty = true;
}

OsdMenu::Event OsdMenu::key(const KeyEvent & event)
{
  Event e = { Event::None, 0, 0 };
  if (!event.pressed || m_count == 0)
    return e;
  Screen & s = m_screens[m_count - 1];
  return s.kind == Screen::Menu ? menuKey(s, event) : messageKey(s, event);
}

OsdMenu::Event OsdMenu::menuKey(Screen & s, const KeyEvent & event)
{
  Event e = { Event::None, 0, 0 };
  // řádek volby: šipky mění hodnotu (místo zpět / otevřít)
  if (selectable(s, s.sel) && s.items[s.sel].option) {
    int delta = 0;
    if (event.code == KeyRight || event.code == KeyEnter || event.code == ' ')
      delta = 1;
    else if (event.code == KeyLeft)
      delta = -1;
    if (delta) {
      e.type = Event::Command;
      e.cmd = s.items[s.sel].cmd;
      e.delta = (int8_t) delta;
      return e;
    }
  }
  switch (event.code) {
    case KeyUp:       moveSel(s, -1, 1); return e;
    case KeyDown:     moveSel(s, 1, 1); return e;
    case KeyPageUp:   moveSel(s, -1, visibleItems(s) - 1 > 0 ? visibleItems(s) - 1 : 1); return e;
    case KeyPageDown: moveSel(s, 1, visibleItems(s) - 1 > 0 ? visibleItems(s) - 1 : 1); return e;
    case KeyHome:     s.sel = 0; s.top = 0;
                      if (!selectable(s, 0)) moveSel(s, 1, 1);
                      m_dirty = true; return e;
    case KeyEnd:      s.sel = (uint8_t) (s.itemCount ? s.itemCount - 1 : 0);
                      if (!selectable(s, s.sel)) moveSel(s, -1, 1);
                      else moveSel(s, 1, 0);
                      m_dirty = true; return e;
    case KeyEscape:
    case KeyLeft:
    case KeyBackspace:
      back();
      if (m_count == 0)
        e.type = Event::Close;
      return e;
    case KeyEnter:
    case KeyRight:
      if (!selectable(s, s.sel))
        return e;
      if (event.code == KeyRight && !s.items[s.sel].submenu)
        return e;
      e.type = Event::Command;
      e.cmd = s.items[s.sel].cmd;
      e.delta = 1;
      return e;
  }
  // první písmeno: další položka, která jím začíná
  if (event.code >= 32 && event.code < 127) {
    const char c = lower((char) event.code);
    for (int k = 1; k <= s.itemCount; ++k) {
      const int i = (s.sel + k) % s.itemCount;
      if (selectable(s, i) && lower(s.items[i].label[0]) == c) {
        s.sel = (uint8_t) i;
        moveSel(s, 1, 0);   // jen dorovnat posun
        break;
      }
    }
  }
  return e;
}

OsdMenu::Event OsdMenu::messageKey(Screen & s, const KeyEvent & event)
{
  Event e = { Event::None, 0, 0 };
  int choice = -1;   // 0 = Yes/OK, 1 = No
  switch (event.code) {
    case KeyLeft:
    case KeyRight:
    case KeyTab:
      if (s.yesNo) {
        s.sel ^= 1;
        m_dirty = true;
      }
      return e;
    case KeyEnter:  choice = s.sel; break;
    case KeyEscape: choice = s.yesNo ? 1 : 0; break;
    case 'y': case 'Y': if (s.yesNo) choice = 0; break;
    case 'n': case 'N': if (s.yesNo) choice = 1; break;
  }
  if (choice < 0)
    return e;
  const uint16_t cmd = s.yesCmd;
  const bool yes = s.yesNo && choice == 0;
  back();
  if (yes) {
    e.type = Event::Command;
    e.cmd = cmd;
  } else if (m_count == 0) {
    e.type = Event::Close;
  }
  return e;
}

// --- Kreslení ----------------------------------------------------------------------

void OsdMenu::layout(UiCanvas & canvas, int index)
{
  Screen & s = m_screens[index];
  const int cols = canvas.columns();
  const int rows = canvas.rows() - 1;   // poslední řádek = nápověda
  int w = 0, h = 0;
  if (s.kind == Screen::Menu) {
    w = len(s.title) + 6;   // titulek s mezerami + rohy rámečku
    for (int i = 0; i < s.itemCount; ++i) {
      const Item & it = s.items[i];
      int iw = len(it.label) + (it.check >= 0 ? 4 : 0) + (it.hint[0] ? len(it.hint) + 2 : 0) +
               (it.submenu ? 2 : 0) + (it.option ? len(it.value) + 6 : 0);
      if (iw + 4 > w)
        w = iw + 4;
    }
    h = visibleItems(s) + 2;
  } else {
    int lines = 1, lineLen = 0, maxLen = 0;
    for (const char * p = s.text; *p; ++p) {
      if (*p == '\n') { ++lines; lineLen = 0; continue; }
      if (++lineLen > maxLen) maxLen = lineLen;
    }
    w = maxLen + 4;
    if (len(s.title) + 6 > w) w = len(s.title) + 6;
    if (w < 18) w = 18;   // tlačítka
    h = lines + 4;        // rámeček, prázdný řádek, tlačítka
  }
  if (w > cols) w = cols;
  if (h > rows) h = rows;
  int col, row;
  if (index == 0) {
    col = (cols - w) / 2;
    row = (rows - h) / 2;
  } else if (s.kind == Screen::Message) {   // vodorovně uprostřed, pod titulkem rodiče
    col = (cols - w) / 2;
    row = m_screens[index - 1].row + 2;
  } else {   // podmenu: kousek vpravo dolů od rodiče
    const Screen & p = m_screens[index - 1];
    col = p.col + 3;
    row = p.row + 2;
  }
  if (col + w > cols) col = cols - w;
  if (row + h > rows) row = rows - h;
  if (col < 0) col = 0;
  if (row < 0) row = 0;
  s.col = col; s.row = row; s.w = w; s.h = h;
}

void OsdMenu::drawMenu(UiCanvas & canvas, Screen & s)
{
  const UiColors & c = canvas.colors();
  canvas.fillCells(s.col, s.row, s.w, s.h, c.back);
  canvas.frameCells(s.col, s.row, s.w, s.h, c.frame);
  if (s.title[0]) {   // titulek přes horní čáru rámečku
    const int tl = len(s.title) + 2;
    const int tc = s.col + (s.w - tl) / 2;
    canvas.drawChar(tc, s.row, ' ', c.titleText, c.titleBack);
    canvas.drawText(tc + 1, s.row, s.title, c.titleText, c.titleBack, s.w - 6);
    canvas.drawChar(tc + tl - 1, s.row, ' ', c.titleText, c.titleBack);
  }
  const int vis = visibleItems(s);
  const int inner = s.w - 2;   // šířka řádku položky uvnitř rámečku
  for (int k = 0; k < vis && s.top + k < s.itemCount; ++k) {
    const int i = s.top + k;
    const Item & it = s.items[i];
    const int r = s.row + 1 + k;
    if (it.separator) {
      for (int x = 1; x < s.w - 1; ++x)
        canvas.drawChar(s.col + x, r, '-', c.frame, c.back);
      continue;
    }
    const bool sel = i == s.sel;
    const uint8_t bg = sel ? c.selBack : c.back;
    const uint8_t fg = sel ? c.selText : (it.enabled ? c.text : c.disabled);
    const bool mark = !it.enabled && c.markDisabled;   // zakázaná: hvězdička před popisem
    canvas.fillCells(s.col + 1, r, inner, 1, bg);
    int x = s.col + 2;
    if (mark || (it.option && it.changed))
      canvas.drawChar(s.col + 1, r, '*', fg, bg);
    if (it.option) {   // řádek volby: "*Label        < value >"
      char val[MaxValue + 4];
      snprintf(val, sizeof(val), "< %s >", it.value);
      const int vx = s.col + s.w - 2 - len(val);
      const int room = vx - 1 - x;
      canvas.drawText(x, r, it.label, fg, bg, room > 0 ? room : 0);
      canvas.drawText(vx, r, val, fg, bg);
      continue;
    }
    if (it.check >= 0) {
      canvas.drawText(x, r, it.check ? "[x]" : "[ ]", fg, bg);
      x += 4;
    }
    const int hintLen = len(it.hint) + (it.submenu ? 2 : 0);
    // hintLen u podmenu bez nápovědy už mezeru před '>' obsahuje (" >"),
    // mezera navíc je jen před nápovědou – jinak by se nejdelší položka
    // oříznula o znak ("Machine configuratio", stejně jako počítá layout)
    const int room = s.col + s.w - 2 - x - (it.hint[0] ? hintLen + 1 : hintLen);
    canvas.drawText(x, r, it.label, fg, bg, room > 0 ? room : 0);
    int hx = s.col + s.w - 2 - hintLen;
    if (it.hint[0]) {
      canvas.drawText(hx, r, it.hint, fg, bg);
      hx += len(it.hint);
    }
    if (it.submenu)
      canvas.drawText(hx + 1, r, ">", fg, bg);
  }
  // značky posunu, když se položky nevejdou
  if (s.top > 0)
    canvas.drawChar(s.col + s.w - 2, s.row, '^', c.frame, c.back);
  if (s.top + vis < s.itemCount)
    canvas.drawChar(s.col + s.w - 2, s.row + s.h - 1, 'v', c.frame, c.back);
}

void OsdMenu::drawMessage(UiCanvas & canvas, Screen & s)
{
  const UiColors & c = canvas.colors();
  canvas.fillCells(s.col, s.row, s.w, s.h, c.back);
  canvas.frameCells(s.col, s.row, s.w, s.h, c.frame);
  if (s.title[0]) {
    const int tl = len(s.title) + 2;
    const int tc = s.col + (s.w - tl) / 2;
    canvas.drawChar(tc, s.row, ' ', c.titleText, c.titleBack);
    canvas.drawText(tc + 1, s.row, s.title, c.titleText, c.titleBack, s.w - 6);
    canvas.drawChar(tc + tl - 1, s.row, ' ', c.titleText, c.titleBack);
  }
  // text po řádcích
  int r = s.row + 1;
  const char * p = s.text;
  while (*p && r < s.row + s.h - 2) {
    const char * nl = strchr(p, '\n');
    const int n = nl ? (int) (nl - p) : len(p);
    char line[MaxMessage];
    memcpy(line, p, (size_t) n);
    line[n] = 0;
    canvas.drawText(s.col + 2, r++, line, c.text, c.back, s.w - 4);
    p = nl ? nl + 1 : p + n;
  }
  // tlačítka
  const int br = s.row + s.h - 2;
  if (s.yesNo) {
    const int bc = s.col + (s.w - 13) / 2;   // " Yes "  " No "
    canvas.drawText(bc, br, " Yes ", s.sel == 0 ? c.selText : c.text, s.sel == 0 ? c.selBack : c.back);
    canvas.drawText(bc + 8, br, " No ", s.sel == 1 ? c.selText : c.text, s.sel == 1 ? c.selBack : c.back);
  } else {
    canvas.drawText(s.col + (s.w - 4) / 2, br, " OK ", c.selText, c.selBack);
  }
}

void OsdMenu::drawFooter(UiCanvas & canvas)
{
  const UiColors & c = canvas.colors();
  const int r = canvas.rows() - 1;
  canvas.fillCells(0, r, canvas.columns(), 1, c.titleBack);
  const bool message = m_count > 0 && m_screens[m_count - 1].kind == Screen::Message;
  // do 38 znaků (40 sloupců bez okrajů)
  const Screen * top = m_count > 0 ? &m_screens[m_count - 1] : nullptr;
  const bool option = top && top->kind == Screen::Menu && top->sel < top->itemCount &&
                      top->items[top->sel].option;
  const char * help = message ? "Left/Right  Enter=OK  Esc=cancel"
                    : option  ? "Left/Right=change  Esc=back  F10=close"
                              : "Up/Dn  Enter=open  Esc=back  F10=close";
  canvas.drawText(1, r, help, c.titleText, c.titleBack, canvas.columns() - 2);
}

void OsdMenu::draw(UiCanvas & canvas)
{
  UiCanvas::Batch batch(canvas);   // okno najednou, bez přeblikání (UiCanvas::beginBatch)
  m_maxRows = canvas.rows();
  for (int i = 0; i < m_count; ++i) {
    Screen & s = m_screens[i];
    if (s.kind == Screen::Menu) {   // výběr mohl po změně velikosti vypadnout z okna
      const int vis = visibleItems(s);
      if (s.sel >= s.top + vis)
        s.top = (uint8_t) (s.sel - vis + 1);
    }
    layout(canvas, i);
    if (s.kind == Screen::Menu)
      drawMenu(canvas, s);
    else
      drawMessage(canvas, s);
  }
  drawFooter(canvas);
  m_dirty = false;
}

} // namespace osd
} // namespace acr
