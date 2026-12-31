// FileBrowser.cpp – výběr souboru v OSD menu (FileBrowser.h).

#include "core/osd/FileBrowser.h"

#include <algorithm>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "core/FileSys.h"

namespace acr {
namespace osd {

namespace {

char lower(char c)
{
  return (c >= 'A' && c <= 'Z') ? (char) (c - 'A' + 'a') : c;
}

bool lessNoCase(const char * a, const char * b)
{
  for (; *a && *b; ++a, ++b) {
    const char ca = lower(*a), cb = lower(*b);
    if (ca != cb)
      return (unsigned char) ca < (unsigned char) cb;
  }
  return !*a && *b;
}

// Text do šířky width: dlouhý se zkrátí uprostřed ("ABCDEF~XYZ.TAP").
std::string fit(const std::string & s, int width)
{
  if (width <= 0)
    return std::string();
  if ((int) s.size() <= width)
    return s;
  if (width < 4)
    return s.substr(0, (size_t) width);
  const int tail = width / 3;
  return s.substr(0, (size_t) (width - tail - 1)) + "~" + s.substr(s.size() - (size_t) tail);
}

// Cesta do šířky width: zkrátí se zleva ("...\games\zx").
std::string fitLeft(const std::string & s, int width)
{
  if ((int) s.size() <= width)
    return s;
  if (width <= 3)
    return s.substr(s.size() - (size_t) (width > 0 ? width : 0));
  return "..." + s.substr(s.size() - (size_t) (width - 3));
}

std::string sizeText(uint64_t size)
{
  char buf[16];
  if (size < 10000)
    snprintf(buf, sizeof(buf), "%u", (unsigned) size);
  else if (size < 10000ull * 1024)
    snprintf(buf, sizeof(buf), "%uK", (unsigned) ((size + 1023) / 1024));
  else
    snprintf(buf, sizeof(buf), "%uM", (unsigned) ((size + (1 << 20) - 1) >> 20));
  return buf;
}

} // namespace

FileBrowser::FileBrowser(const char * title, const std::string & dir, const char * exts,
                         const std::string & select)
  : m_title(title ? title : ""), m_exts(exts ? exts : "")
{
  load(dir, select);
}

const char * FileBrowser::Entry::root() const
{
  return isRoot ? name + strlen(name) + 1 : "";
}

void FileBrowser::clear()
{
  while (m_blocks) {
    Block * next = m_blocks->next;
    free(m_blocks);
    m_blocks = next;
  }
  free(m_entries);
  m_entries = nullptr;
  m_count = m_capacity = 0;
}

namespace {

// malloc, který nechá volných aspoň reserve bajtů (kreslení, další odpověď
// serveru); nullptr = není místo.
void * allocate(size_t size, size_t reserve)
{
  void * probe = malloc(size + reserve);
  if (!probe)
    return nullptr;
  free(probe);
  return malloc(size);
}

} // namespace

bool FileBrowser::add(uint8_t kind, const std::string & name, uint64_t size, const std::string & root)
{
  if (m_count == m_capacity) {
    const int capacity = m_capacity ? m_capacity * 2 : 32;
    Entry ** p = (Entry **) allocate((size_t) capacity * sizeof(Entry *), MemoryReserve);
    if (!p)
      return false;
    if (m_count)
      memcpy(p, m_entries, (size_t) m_count * sizeof(Entry *));
    free(m_entries);
    m_entries = p;
    m_capacity = capacity;
  }
  const bool isRoot = !root.empty();
  size_t need = offsetof(Entry, name) + name.size() + 1 + (isRoot ? root.size() + 1 : 0);
  need = (need + 3) & ~(size_t) 3;
  if (!m_blocks || m_blocks->size - m_blocks->used < need) {
    const size_t data = std::max(need, (size_t) BlockSize - sizeof(Block));
    Block * b = (Block *) allocate(sizeof(Block) + data, MemoryReserve);
    if (!b)
      return false;
    b->next = m_blocks;
    b->used = 0;
    b->size = data;
    m_blocks = b;
  }
  Entry * e = (Entry *) ((char *) (m_blocks + 1) + m_blocks->used);
  m_blocks->used += need;
  e->sizeLo = (uint32_t) size;
  e->sizeHi = (uint32_t) (size >> 32);
  e->kind = kind;
  e->isRoot = isRoot;
  memcpy(e->name, name.c_str(), name.size() + 1);
  if (isRoot)
    memcpy(e->name + name.size() + 1, root.c_str(), root.size() + 1);
  m_entries[m_count++] = e;
  return true;
}

// Jiný kořen než ten, ve kterém je aktuální adresář (je kam přepnout).
bool FileBrowser::hasOtherRoots() const
{
  const std::vector<fs::Root> roots = fs::roots();
  const std::string top = [this]() {
    std::string d = m_dir;
    for (std::string up = fs::parent(d); up != d; up = fs::parent(d))
      d = up;
    return d;
  }();
  for (const fs::Root & r : roots)
    if (r.path != top)
      return true;
  return false;
}

// Seznam kořenů (m_dir prázdný); select = cesta kořene, který vybrat.
// Argumenty load/loadRoots se berou hodnotou: volá se i s m_dir nebo s cestou
// položky m_entries, které se tu mažou (reference by ukazovala do smazaného).
void FileBrowser::loadRoots(std::string select)
{
  m_dir.clear();
  clear();
  m_truncated = false;
  m_error = false;
  m_errorText.clear();
  m_errorHint.clear();
  m_sel = 0;
  for (const fs::Root & r : fs::roots()) {
    if (r.path == select)
      m_sel = m_count;
    if (!add(KindDir, r.label, 0, r.path)) {
      m_truncated = true;
      break;
    }
  }
  m_top = 0;
  fixTop();
  m_dirty = true;
}

void FileBrowser::load(std::string dir, std::string select)
{
  if (dir.empty()) {
    loadRoots(select);
    return;
  }
  m_dir = dir;
  clear();
  m_truncated = false;
  const std::string up = fs::parent(dir);
  if (up != dir || hasOtherRoots())   // z kořene ".." = seznam kořenů
    add(KindParent, "..", 0);
  const int first = m_count;
  const char * exts = m_all ? nullptr : m_exts.c_str();
  m_error = !fs::listDir(dir, [&](const fs::DirEntry & d) {
    if (m_count - first >= MaxEntries) {
      m_truncated = true;
      return false;
    }
    // ZIP ze serveru PC: stroj, který bere ZIP celý (je v příponách), ho
    // vybere jako soubor; jinak se do něj vstoupí jako do adresáře
    bool ok = true;
    if (d.isDir && !(d.isArchive && fs::matchesExtensions(d.name, exts)))
      ok = add(KindDir, d.name, 0);
    else if (fs::matchesExtensions(d.name, exts))
      ok = add(KindFile, d.name, d.size);
    if (!ok)
      m_truncated = true;   // málo paměti: ukázat, co se vešlo
    return ok;
  });
  m_errorText = m_error && fs::lastError() ? fs::lastError() : "";
  m_errorHint = m_error && fs::lastErrorHint() ? fs::lastErrorHint() : "";
  std::sort(m_entries, m_entries + m_count, [](const Entry * a, const Entry * b) {
    return a->kind != b->kind ? a->kind < b->kind : lessNoCase(a->name, b->name);
  });

  m_sel = 0;
  // po návratu do nadřazeného adresáře vybrat ten, ze kterého se přišlo;
  // jinak první soubor (adresáře jsou nahoře, soubor je častější cíl)
  bool found = false;
  for (int i = 0; i < m_count && !select.empty(); ++i)
    if (entry(i).isDir() && select == entry(i).name) {
      m_sel = i;
      found = true;
    }
  if (!found)
    for (int i = 0; i < m_count; ++i)
      if (!entry(i).isDir()) {
        m_sel = i;
        break;
      }
  m_top = 0;
  fixTop();
  m_dirty = true;
}

void FileBrowser::fixTop()
{
  if (m_sel < m_top)
    m_top = m_sel;
  if (m_sel >= m_top + m_visible)
    m_top = m_sel - m_visible + 1;
  if (m_top < 0)
    m_top = 0;
}

void FileBrowser::move(int delta)
{
  if (!m_count)
    return;
  m_sel += delta;
  if (m_sel < 0) m_sel = 0;
  if (m_sel >= m_count) m_sel = m_count - 1;
  fixTop();
  m_dirty = true;
}

FileBrowser::Result FileBrowser::key(const KeyEvent & event)
{
  if (!event.pressed)
    return None;
  const int page = m_visible > 1 ? m_visible - 1 : 1;
  switch (event.code) {
    case KeyUp:       move(-1); return None;
    case KeyDown:     move(1); return None;
    case KeyPageUp:   move(-page); return None;
    case KeyPageDown: move(page); return None;
    case KeyHome:     move(-m_count); return None;
    case KeyEnd:      move(m_count); return None;
    case KeyEscape:   return Cancel;
    case KeyTab:      m_all = !m_all; load(m_dir); return None;
    case KeyBackspace:
    case KeyLeft: {
      if (m_dir.empty())
        return None;
      const std::string up = fs::parent(m_dir);
      if (up != m_dir)
        load(up, fs::fileName(m_dir));
      else if (hasOtherRoots())
        loadRoots(m_dir);
      return None;
    }
    case KeyEnter:
    case KeyRight: {
      if (!m_count)
        return None;
      const Entry & e = entry(m_sel);
      if (e.isParent()) {
        const std::string up = fs::parent(m_dir);
        if (up != m_dir)
          load(up, fs::fileName(m_dir));
        else
          loadRoots(m_dir);
        return None;
      }
      if (e.isRoot) {   // seznam kořenů
        load(e.root());
        return None;
      }
      if (e.isDir()) {
        load(fs::join(m_dir, e.name));
        return None;
      }
      if (event.code == KeyRight)
        return None;
      m_path = fs::join(m_dir, e.name);
      return Selected;
    }
  }
  // první písmeno: další položka, která jím začíná
  if (event.code > 32 && event.code < 127 && m_count) {
    const char c = lower((char) event.code);
    const int n = m_count;
    for (int k = 1; k <= n; ++k) {
      const int i = (m_sel + k) % n;
      if (!entry(i).isParent() && lower(entry(i).name[0]) == c) {
        m_sel = i;
        fixTop();
        m_dirty = true;
        break;
      }
    }
  }
  return None;
}

void FileBrowser::draw(UiCanvas & canvas)
{
  UiCanvas::Batch batch(canvas);   // okno najednou, bez přeblikání (UiCanvas::beginBatch)
  const UiColors & c = canvas.colors();
  const int col = 1, row = 1;
  const int w = canvas.columns() - 2;
  const int h = canvas.rows() - 3;   // pod oknem řádek nápovědy
  canvas.fillCells(col, row, w, h, c.back);
  canvas.frameCells(col, row, w, h, c.frame);

  // titulek: název, filtr
  std::string title = m_title + (m_all ? " (all files)" : m_exts.empty() ? "" : " (" + m_exts + ")");
  if (m_truncated)
    title += " +more";
  title = fit(title, w - 6);
  const int tl = (int) title.size() + 2;
  const int tc = col + (w - tl) / 2;
  canvas.drawChar(tc, row, ' ', c.titleText, c.titleBack);
  canvas.drawText(tc + 1, row, title.c_str(), c.titleText, c.titleBack);
  canvas.drawChar(tc + tl - 1, row, ' ', c.titleText, c.titleBack);

  // adresář
  const int inner = w - 4;
  canvas.drawText(col + 2, row + 1, m_dir.empty() ? "Select drive" : fitLeft(m_dir, inner).c_str(),
                  c.disabled, c.back);
  for (int x = 1; x < w - 1; ++x)
    canvas.drawChar(col + x, row + 2, '-', c.frame, c.back);

  // seznam
  m_visible = h - 4;
  if (m_visible < 1)
    m_visible = 1;
  fixTop();
  if (m_error || m_count <= (m_count && entry(0).isParent() ? 1 : 0)) {
    // chyba pod "..", aby šlo odejít na jiný kořen
    const int er = row + 3 + (m_count ? 1 : 0);
    const char * text = !m_error ? (m_dir.empty() ? "No drives" : "No matching files")
                        : !m_errorText.empty() ? m_errorText.c_str() : "Cannot read directory";
    canvas.drawText(col + 2, er, fit(text, inner).c_str(), c.text, c.back);
    int hr = er + 1;
    for (size_t from = 0; from < m_errorHint.size() && hr < row + h - 1; ++hr) {
      const size_t end = std::min(m_errorHint.find('\n', from), m_errorHint.size());
      canvas.drawText(col + 2, hr, fit(m_errorHint.substr(from, end - from), inner).c_str(), c.text, c.back);
      from = end + 1;
    }
  }
  for (int k = 0; k < m_visible && m_top + k < m_count; ++k) {
    const int i = m_top + k;
    const Entry & e = entry(i);
    const int r = row + 3 + k;
    const bool sel = i == m_sel;
    const uint8_t bg = sel ? c.selBack : c.back;
    const uint8_t fg = sel ? c.selText : c.text;
    canvas.fillCells(col + 1, r, w - 2, 1, bg);
    const std::string right = e.isRoot ? "<DRV>" : e.isDir() ? "<DIR>" : sizeText(e.size());
    const int nameWidth = inner - (int) right.size() - 1;
    canvas.drawText(col + 2, r, fit(e.name, nameWidth).c_str(), fg, bg);
    canvas.drawText(col + w - 2 - (int) right.size(), r, right.c_str(), fg, bg);
  }
  if (m_top > 0)
    canvas.drawChar(col + w - 2, row + 2, '^', c.frame, c.back);
  if (m_top + m_visible < m_count)
    canvas.drawChar(col + w - 2, row + h - 1, 'v', c.frame, c.back);

  // nápověda (přes řádek nápovědy menu)
  const int fr = canvas.rows() - 1;
  canvas.fillCells(0, fr, canvas.columns(), 1, c.titleBack);
  canvas.drawText(1, fr, "Enter=open Bksp=up Tab=filter Esc=back", c.titleText, c.titleBack,
                  canvas.columns() - 2);
  m_dirty = false;
}

} // namespace osd
} // namespace acr
