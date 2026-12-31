// UiCanvas.cpp – kreslení OSD menu do paměti obrazu (UiCanvas.h).

#include "core/osd/UiCanvas.h"

#include <stdlib.h>
#include <string.h>

#include <new>

#include "core/TextFonts.h"   // font 6x8 (MODE 10, znaky 32..127)

namespace acr {
namespace osd {

namespace {

// Řádek y (0..7) znaku ch ve fontu 6x8 (bit 7 = levý bod); znaky mimo
// 32..127 jako mezera.
inline uint8_t glyphRow(uint8_t ch, int y)
{
  if (ch < kTextFont6x8First || ch >= kTextFont6x8First + kTextFont6x8Count)
    return 0;
  return kTextFont6x8[(ch - kTextFont6x8First) * kTextFont6x8Height + y];
}

// Znaky stínové mřížky v grafice mimo font: rámeček (čára uprostřed buňky)
// a buňka QR kódu.
enum : uint8_t { CellFrameH = 1, CellFrameV, CellFrameTL, CellFrameTR, CellFrameBL, CellFrameBR, CellQr };

} // namespace

UiCanvas::UiCanvas(Video & video)
  : m_video(video), m_colors(defaultColors(video))
{
  const VideoMode & m = video.mode();
  m_text = video.isText();
  if (m_text) {
    m_scale = m_scaleX = 1;
    m_columns = m.columns;
    m_rows = m.rows;
    m_originX = m_originY = 0;
    return;
  }
  // největší celé zvětšení, při kterém se vejde MinWidth x MinHeight bodů
  const int sx = m.width / MinWidth;
  const int sy = m.height / MinHeight;
  m_scale = sx < sy ? sx : sy;
  if (m_scale < 1)
    m_scale = 1;
  // široký režim (od WideWidth bodů a nízký: 640x256, 640x240, okno 512x256):
  // písmo 6x8 se zdvojenou šířkou (buňka 12x8), jinak by bylo na širokých
  // bodech úzké
  m_scaleX = m_scale == 1 && m.width >= WideWidth ? 2 : m_scale;
  const int cw = CellW * m_scaleX, ch = CellH * m_scale;
  m_columns = m.width / cw;
  m_rows = m.height / ch;
  m_originX = (m.width - m_columns * cw) / 2;
  m_originY = (m.height - m_rows * ch) / 2;
}

UiColors UiCanvas::defaultColors(const Video & video)
{
  UiColors c;
  c.markDisabled = false;
  const int bpp = video.isText() ? 4 : video.mode().bitsPerPixel;
  if (bpp == 1) {          // černá a bílá: výběr inverzí, zakázané s hvězdičkou
    c.back = 0; c.text = 1; c.selBack = 1; c.selText = 0;
    c.disabled = 1; c.frame = 1; c.titleBack = 1; c.titleText = 0;
    c.markDisabled = true;
  } else if (bpp == 2) {   // černá, světle azurová, světle purpurová, bílá
    c.back = 0; c.text = 3; c.selBack = 1; c.selText = 0;
    c.disabled = 2; c.frame = 3; c.titleBack = 2; c.titleText = 3;
  } else if (bpp == 8) {   // RGB332
    c.back = rgb332(0, 0, 170); c.text = rgb332(255, 255, 255);
    c.selBack = rgb332(0, 170, 170); c.selText = 0;
    c.disabled = rgb332(85, 85, 255); c.frame = rgb332(255, 255, 255);
    c.titleBack = rgb332(170, 0, 0); c.titleText = rgb332(255, 255, 85);
  } else {                 // 16 barev CGA (i text)
    c.back = Blue; c.text = White; c.selBack = Cyan; c.selText = Black;
    c.disabled = LightBlue; c.frame = White; c.titleBack = Red; c.titleText = Yellow;
  }
  return c;
}

namespace {

// Jas barvy (Rec. 601), 0..255.
int luma(Rgb c)
{
  return (299 * c.r + 587 * c.g + 114 * c.b) / 1000;
}

int lumaDiff(const Video & v, uint8_t a, uint8_t b)
{
  const int d = luma(v.paletteColor(a)) - luma(v.paletteColor(b));
  return d < 0 ? -d : d;
}

// Písmo fg na pozadí bg: když se jasem liší málo, index s největším rozdílem.
void fixPair(const Video & v, int colors, uint8_t & fg, uint8_t bg)
{
  constexpr int kMinDiff = 64;   // výchozí Blue / LightBlue (zakázané) = 85
  if (lumaDiff(v, fg, bg) >= kMinDiff)
    return;
  int best = fg, bestDiff = -1;
  for (int i = 0; i < colors; ++i) {
    const int d = lumaDiff(v, (uint8_t) i, bg);
    if (d > bestDiff) {
      best = i;
      bestDiff = d;
    }
  }
  fg = (uint8_t) best;
}

} // namespace

UiColors UiCanvas::withContrast(UiColors c, const Video & palette)
{
  const int bpp = palette.isText() ? 4 : palette.mode().bitsPerPixel;
  const int colors = bpp >= 8 ? 256 : 1 << bpp;
  fixPair(palette, colors, c.text, c.back);
  fixPair(palette, colors, c.frame, c.back);
  fixPair(palette, colors, c.selText, c.selBack);
  fixPair(palette, colors, c.titleText, c.titleBack);
  fixPair(palette, colors, c.disabled, c.back);
  return c;
}

UiCanvas::~UiCanvas()
{
  free(m_next);   // m_shown je druhá půlka téhož bloku
}

// --- stínová mřížka ---------------------------------------------------------------

bool UiCanvas::enableGrid(Restore restore, void * ctx)
{
  if (m_next)
    return true;
  m_cellBytes = !m_text && m_video.mode().bitsPerPixel > 4 ? 3 : 2;
  const size_t size = (size_t) m_columns * m_rows * m_cellBytes;
  // malloc: na ESP32 new při nedostatku paměti nevrací nullptr, ale skončí abortem
  m_next = (uint8_t *) malloc(size * 2);
  if (!m_next)
    return false;
  m_shown = m_next + size;
  memset(m_next, 0, size * 2);
  m_restore = restore;
  m_restoreCtx = ctx;
  return true;
}

UiCanvas::Cell UiCanvas::cellAt(const uint8_t * grid, int index) const
{
  const uint8_t * p = grid + index * m_cellBytes;
  if (m_cellBytes == 3)
    return Cell{ p[0], p[1], p[2] };
  return Cell{ p[0], (uint8_t) (p[1] >> 4), (uint8_t) (p[1] & 15) };
}

void UiCanvas::setCell(int col, int row, Cell cell)
{
  if (col < 0 || row < 0 || col >= m_columns || row >= m_rows)
    return;
  uint8_t * p = m_next + (row * m_columns + col) * m_cellBytes;
  p[0] = cell.ch;
  if (m_cellBytes == 3) {
    p[1] = cell.fg;
    p[2] = cell.bg;
  } else {
    p[1] = (uint8_t) ((cell.fg << 4) | (cell.bg & 15));
  }
}

void UiCanvas::beginFrame()
{
  if (m_next)
    memset(m_next, 0, (size_t) m_columns * m_rows * m_cellBytes);
  m_qr.n = 0;
}

void UiCanvas::endFrame()
{
  if (!m_next)
    return;
  const int cells = m_columns * m_rows;
  const size_t size = (size_t) cells * m_cellBytes;
  // zmizelo okno: v buňce má být zase obraz stroje
  for (int i = 0; i < cells; ++i)
    if (m_shown[i * m_cellBytes] && !m_next[i * m_cellBytes]) {
      if (m_restore)
        m_restore(m_restoreCtx);
      memset(m_shown, 0, size);
      break;
    }
  for (int i = 0; i < cells; ++i) {
    const uint8_t * n = m_next + i * m_cellBytes;
    uint8_t * s = m_shown + i * m_cellBytes;
    if (memcmp(n, s, (size_t) m_cellBytes) == 0)
      continue;
    renderCell(i % m_columns, i / m_columns, cellAt(m_next, i));   // průhledná se sem nedostane
    memcpy(s, n, (size_t) m_cellBytes);
  }
}

void UiCanvas::renderCell(int col, int row, Cell cell)
{
  if (m_text) {
    m_video.putChar(col, row, cell.ch, textAttr(cell.fg, cell.bg));
    return;
  }
  const int cw = CellW * m_scaleX, chh = CellH * m_scale;
  const int x0 = m_originX + col * cw;
  const int y0 = m_originY + row * chh;
  if (cell.ch == CellQr) {
    const int ms = CellW * m_scaleX / 2, mh = moduleHeight();
    const int qx = (col - m_qr.col) * cw, qy = (row - m_qr.row) * chh;   // bod buňky v QR kódu
    for (int y = 0; y < chh; ++y)
      for (int x = 0; x < cw; ++x) {
        const int mx = (qx + x) / ms, my = (qy + y) / mh;
        const bool on = qx + x >= 0 && qy + y >= 0 && mx < m_qr.n && my < m_qr.n &&
                        (m_qr.bits[(my * m_qr.n + mx) >> 3] >> ((my * m_qr.n + mx) & 7) & 1);
        m_video.setPixel(x0 + x, y0 + y, on ? cell.fg : cell.bg);
      }
    return;
  }
  if (cell.ch < 32) {   // rámeček: čára uprostřed buňky, v rozích jen ke středu
    const int hx = cw / 2, hy = chh / 2;
    const bool left = cell.ch == CellFrameH || cell.ch == CellFrameTR || cell.ch == CellFrameBR;
    const bool right = cell.ch == CellFrameH || cell.ch == CellFrameTL || cell.ch == CellFrameBL;
    const bool up = cell.ch == CellFrameV || cell.ch == CellFrameBL || cell.ch == CellFrameBR;
    const bool down = cell.ch == CellFrameV || cell.ch == CellFrameTL || cell.ch == CellFrameTR;
    for (int y = 0; y < chh; ++y)
      for (int x = 0; x < cw; ++x) {
        const bool onH = y >= hy && y < hy + m_scale && (x < hx ? left : x >= hx + m_scaleX ? right : left || right);
        const bool onV = x >= hx && x < hx + m_scaleX && (y < hy ? up : y >= hy + m_scale ? down : up || down);
        m_video.setPixel(x0 + x, y0 + y, onH || onV ? cell.fg : cell.bg);
      }
    return;
  }
  for (int y = 0; y < chh; ++y) {
    const uint8_t bits = glyphRow(cell.ch, y / m_scale);
    for (int x = 0; x < cw; ++x) {
      const bool on = (bits & (0x80 >> (x / m_scaleX))) != 0;
      m_video.setPixel(x0 + x, y0 + y, on ? cell.fg : cell.bg);
    }
  }
}

// --- dávka v textových režimech (bez mřížky) --------------------------------------

void UiCanvas::beginBatch()
{
  if (m_next)   // se stínovou mřížkou dávky nic nedělají
    return;
  if (m_batch++ > 0 || !m_text || !m_video.isText())
    return;
  const VideoMode & m = m_video.mode();
  m_shadowSize = m.columns * m.rows * 2;
  m_shadow.reset(new (std::nothrow) uint8_t[(size_t) m_shadowSize]);   // bez paměti: kreslí se rovnou
  if (!m_shadow)
    return;
  memcpy(m_shadow.get(), m_video.ram(), (size_t) m_shadowSize);
}

void UiCanvas::endBatch()
{
  if (m_next)
    return;
  if (m_batch <= 0 || --m_batch > 0 || !m_shadow)
    return;
  // do paměti obrazu jen změněné buňky
  const VideoMode & m = m_video.mode();
  uint8_t * ram = m_video.ram();
  if (m_video.isText() && m.columns * m.rows * 2 == m_shadowSize)
    for (int i = 0; i < m_shadowSize; i += 2)
      if (ram[i] != m_shadow[i] || ram[i + 1] != m_shadow[i + 1])
        m_video.putChar((i / 2) % m.columns, (i / 2) / m.columns, m_shadow[i], m_shadow[i + 1]);
  m_shadow.reset();
  m_shadowSize = 0;
}

void UiCanvas::put(int col, int row, uint8_t ch, uint8_t attr)
{
  if (m_shadow) {
    const int columns = m_video.mode().columns;
    if ((unsigned) col >= (unsigned) columns || (unsigned) row >= (unsigned) m_video.mode().rows)
      return;
    uint8_t * cell = m_shadow.get() + (row * columns + col) * 2;
    cell[0] = ch;
    cell[1] = attr;
    return;
  }
  m_video.putChar(col, row, ch, attr);
}

void UiCanvas::fillCells(int col, int row, int w, int h, uint8_t color)
{
  if (m_next) {
    for (int r = row; r < row + h; ++r)
      for (int c = col; c < col + w; ++c)
        setCell(c, r, Cell{ ' ', color, color });
    return;
  }
  if (m_text) {
    for (int r = row; r < row + h; ++r)
      for (int c = col; c < col + w; ++c)
        put(c, r, ' ', textAttr(color, color));
    return;
  }
  const int cw = CellW * m_scaleX, ch = CellH * m_scale;
  m_video.fillRect(m_originX + col * cw, m_originY + row * ch, w * cw, h * ch, color);
}

void UiCanvas::drawChar(int col, int row, uint8_t ch, uint8_t fg, uint8_t bg)
{
  if (col < 0 || row < 0 || col >= m_columns || row >= m_rows)
    return;
  if (m_next) {   // v grafice jsou znaky pod 32 vyhrazené (rámeček, QR)
    setCell(col, row, Cell{ (uint8_t) (ch < 32 && !m_text ? ' ' : ch ? ch : ' '), fg, bg });
    return;
  }
  if (m_text) {
    put(col, row, ch, textAttr(fg, bg));
    return;
  }
  const int cw = CellW * m_scaleX, chh = CellH * m_scale;
  const int x0 = m_originX + col * cw;
  const int y0 = m_originY + row * chh;
  for (int y = 0; y < chh; ++y) {
    const uint8_t bits = glyphRow(ch, y / m_scale);
    for (int x = 0; x < cw; ++x) {
      const bool on = (bits & (0x80 >> (x / m_scaleX))) != 0;
      m_video.setPixel(x0 + x, y0 + y, on ? fg : bg);
    }
  }
}

void UiCanvas::drawText(int col, int row, const char * text, uint8_t fg, uint8_t bg,
                        int maxLen)
{
  for (int i = 0; text[i] && (maxLen < 0 || i < maxLen); ++i)
    drawChar(col + i, row, (uint8_t) text[i], fg, bg);
}

void UiCanvas::hline(int x, int y, int w, uint8_t color)
{
  m_video.fillRect(x, y, w, m_scale, color);
}

void UiCanvas::vline(int x, int y, int h, uint8_t color)
{
  m_video.fillRect(x, y, m_scaleX, h, color);
}

void UiCanvas::frameCells(int col, int row, int w, int h, uint8_t color)
{
  if (w < 2 || h < 2)
    return;
  if (m_next) {   // text: znaky CP437 na pozadí okna, grafika: čára přes pozadí buňky
    const auto set = [&](int c, int r, uint8_t textCh, uint8_t gfxCh) {
      if (c < 0 || r < 0 || c >= m_columns || r >= m_rows)
        return;
      const Cell old = cellAt(m_next, r * m_columns + c);
      setCell(c, r, Cell{ m_text ? textCh : gfxCh, color, m_text || !old.ch ? m_colors.back : old.bg });
    };
    for (int c = col + 1; c < col + w - 1; ++c) {
      set(c, row, 0xC4, CellFrameH);
      set(c, row + h - 1, 0xC4, CellFrameH);
    }
    for (int r = row + 1; r < row + h - 1; ++r) {
      set(col, r, 0xB3, CellFrameV);
      set(col + w - 1, r, 0xB3, CellFrameV);
    }
    set(col, row, 0xDA, CellFrameTL);
    set(col + w - 1, row, 0xBF, CellFrameTR);
    set(col, row + h - 1, 0xC0, CellFrameBL);
    set(col + w - 1, row + h - 1, 0xD9, CellFrameBR);
    return;
  }
  if (m_text) {   // rámeček CP437
    const uint8_t attr = textAttr(color, m_colors.back);
    for (int c = col + 1; c < col + w - 1; ++c) {
      put(c, row, 0xC4, attr);
      put(c, row + h - 1, 0xC4, attr);
    }
    for (int r = row + 1; r < row + h - 1; ++r) {
      put(col, r, 0xB3, attr);
      put(col + w - 1, r, 0xB3, attr);
    }
    put(col, row, 0xDA, attr);
    put(col + w - 1, row, 0xBF, attr);
    put(col, row + h - 1, 0xC0, attr);
    put(col + w - 1, row + h - 1, 0xD9, attr);
    return;
  }
  // čára uprostřed krajních buněk
  const int cw = CellW * m_scaleX, ch = CellH * m_scale;
  const int x0 = m_originX + col * cw + cw / 2;
  const int y0 = m_originY + row * ch + ch / 2;
  const int x1 = m_originX + (col + w - 1) * cw + cw / 2;
  const int y1 = m_originY + (row + h - 1) * ch + ch / 2;
  hline(x0, y0, x1 - x0 + m_scaleX, color);
  hline(x0, y1, x1 - x0 + m_scaleX, color);
  vline(x0, y0, y1 - y0 + m_scale, color);
  vline(x1, y0, y1 - y0 + m_scale, color);
}

// Výška modulu v bodech, aby byl na monitoru 4:3 čtvercový: bod je
// (3 * outWidth) / (4 * outHeight) krát vyšší než širší (640x256 a 640x240
// mají body 2:1, 320x240 a 640x480 čtvercové). Šířka modulu = půl buňky.
int UiCanvas::moduleHeight() const
{
  const int ms = CellW * m_scaleX / 2;
  const VideoMode & m = m_video.mode();
  if (!m.outWidth || !m.outHeight)
    return ms;
  const int mh = (ms * 4 * m.outHeight + (3 * m.outWidth) / 2) / (3 * m.outWidth);
  return mh < 1 ? 1 : mh > 2 * ms ? 2 * ms : mh;
}

void UiCanvas::moduleCells(int n, int & w, int & h) const
{
  if (m_text) {
    w = n;
    h = (n + 1) / 2;
    return;
  }
  const int ch = CellH * m_scale;
  w = (n + 1) / 2;
  h = (n * moduleHeight() + ch - 1) / ch;
}

void UiCanvas::drawModules(int col, int row, int n, bool (*dark)(const void *, int, int),
                           const void * ctx, uint8_t darkColor, uint8_t lightColor)
{
  // paleta stroje může mít barvy obráceně (ZX81: 0 = papír): tmavé moduly tmavší barvou
  if (luma(m_video.paletteColor(darkColor)) > luma(m_video.paletteColor(lightColor))) {
    const uint8_t t = darkColor;
    darkColor = lightColor;
    lightColor = t;
  }
  if (m_next) {
    if (m_text) {
      for (int y = 0; y < n; y += 2)
        for (int x = 0; x < n; ++x) {
          const uint8_t top = dark(ctx, x, y) ? darkColor : lightColor;
          const uint8_t bottom = (y + 1 < n && dark(ctx, x, y + 1)) ? darkColor : lightColor;
          setCell(col + x, row + y / 2, Cell{ 0xDF, top, bottom });
        }
      return;
    }
    // grafika: buňky QR se kreslí až v endFrame, moduly si proto zkopírovat
    // (jedna matice na snímek; větší než QrMax se nekreslí)
    int w, h;
    moduleCells(n, w, h);
    if (n > QrMax)
      n = 0;
    for (int r = row; r < row + h; ++r)
      for (int c = col; c < col + w; ++c)
        setCell(c, r, Cell{ CellQr, darkColor, lightColor });
    memset(m_qr.bits, 0, sizeof(m_qr.bits));
    for (int y = 0; y < n; ++y)
      for (int x = 0; x < n; ++x)
        if (dark(ctx, x, y))
          m_qr.bits[(y * n + x) >> 3] |= (uint8_t) (1 << ((y * n + x) & 7));
    m_qr.col = col;
    m_qr.row = row;
    m_qr.n = n;
    return;
  }
  if (m_text) {   // horní půlblok: popředí = horní modul, pozadí = dolní
    for (int y = 0; y < n; y += 2)
      for (int x = 0; x < n; ++x) {
        const uint8_t top = dark(ctx, x, y) ? darkColor : lightColor;
        const uint8_t bottom = (y + 1 < n && dark(ctx, x, y + 1)) ? darkColor : lightColor;
        put(col + x, row + y / 2, 0xDF, textAttr(top, bottom));
      }
    return;
  }
  const int ms = CellW * m_scaleX / 2;   // šířka modulu v bodech
  const int mh = moduleHeight();       // výška (čtverec na monitoru)
  const int x0 = m_originX + col * CellW * m_scaleX, y0 = m_originY + row * CellH * m_scale;
  int w, h;
  moduleCells(n, w, h);
  fillCells(col, row, w, h, lightColor);
  for (int y = 0; y < n; ++y)
    for (int x = 0; x < n; ++x)
      if (dark(ctx, x, y))
        m_video.fillRect(x0 + x * ms, y0 + y * mh, ms, mh, darkColor);
}

} // namespace osd
} // namespace acr
