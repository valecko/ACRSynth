// =============================================================================
//  Video.h – video obvod počítače: paměť obrazu, režimy, paleta (přenositelné)
// =============================================================================
//  Sdílené mezi Windows (Visual C++) a ESP32 (FabGL), proto jen C++11 a bez
//  hlaviček OS.
//
//  Paměť obrazu (RamSize = 38 400 B) má podle režimu tento formát:
//    * grafika 8 bpp: 1 bajt = 1 pixel = index do palety (256 barev, jen MODE 0),
//    * grafika 4 bpp: 1 bajt = 2 pixely, horní 4 bity = levý pixel (16 barev),
//    * grafika 2 bpp: 1 bajt = 4 pixely, horní 2 bity = levý pixel (4 barvy),
//    * grafika 1 bpp: 1 bajt = 8 pixelů, bit 7 = levý pixel (2 barvy),
//    * text: na každý znak 2 bajty – kód znaku a atribut
//            (dolní 4 bity = barva písma, horní 4 bity = barva pozadí).
//
//  Výchozí palety (nastaví je setMode):
//    * 256 barev: RGB332 – index RRRGGGBB, viz rgb332(),
//    * 16 barev a text: standardní paleta CGA/EGA, viz Color16,
//    * 4 barvy: černá, světle azurová, světle purpurová, bílá (jako CGA),
//    * 2 barvy: černá a bílá.
//  Paletu lze kdykoli přenastavit, změna se projeví při dalším snímku.
//  Mimo 256 barev se barvy palety zaokrouhlí na RGB222 (64 barev) – tolik
//  umí VGA výstup TTGO VGA32; Windows tak ukazují totéž co ESP32.
//
//  Výstup: renderLine() vykreslí jeden řádek obrazu jako indexy palety. Volá
//  ho okno ve Windows i přerušení VGA na ESP32 (proto ACR_IRAM). Řádek
//  zahrnuje i border kolem obrazu (setBorder, index barvy palety), viz
//  VideoMode.h.
// =============================================================================
#pragma once

#include <stdint.h>
#include <string.h>

#include "core/Font8x12.h"
#include "core/VideoMode.h"

// Na ESP32 musí být kód volaný z přerušení VGA v IRAM.
#if defined(ESP_PLATFORM) || defined(ARDUINO_ARCH_ESP32)
#include "esp_attr.h"
#define ACR_IRAM IRAM_ATTR
#else
#define ACR_IRAM
#endif

namespace acr {

struct Rgb {
  uint8_t r, g, b;
};

inline Rgb makeRgb(uint8_t r, uint8_t g, uint8_t b)
{
  Rgb c;
  c.r = r;
  c.g = g;
  c.b = b;
  return c;
}

// 8bitová složka -> nejbližší 2bitová (0..3); VGA32 umí jen 64 barev (RGB222)
constexpr uint8_t reduce8to2(uint8_t v) { return (uint8_t) ((v + 42) / 85); }

// Index barvy ve výchozí paletě 256 barev (RGB332) z 8bitových složek.
constexpr uint8_t rgb332(uint8_t r, uint8_t g, uint8_t b)
{
  return (uint8_t) ((r & 0xE0) | ((g & 0xE0) >> 3) | (b >> 6));
}

// Barvy výchozí palety 16 barev (režim 640x240 a text).
enum Color16 {
  Black, Blue, Green, Cyan, Red, Magenta, Brown, LightGray,
  DarkGray, LightBlue, LightGreen, LightCyan, LightRed, LightMagenta, Yellow, White,
};

// Atribut znaku v textovém režimu.
constexpr uint8_t textAttr(uint8_t fg, uint8_t bg)
{
  return (uint8_t) (((bg & 15) << 4) | (fg & 15));
}

class Video {
public:
  enum {
    RamSize      = 320 * 240 / 2, // paměť pro režimy 1..10 (320x240x4, 640x240x2 i 640x480x1 = 38 400 B), tolik má ESP32
    MaxRamSize   = 800 * 600, // i režim 0 (800x600x8 jako CMM2), jen Windows
    PaletteSize  = 256,
    LineBorderSize = 300,         // border po řádcích: řádků výstupu 400x300 a 800x300 (okno stroje)
  };

  // Paměť obrazu si alokuje sám (Windows).
  Video() : m_ram(new uint8_t[MaxRamSize]), m_ramSize(MaxRamSize), m_ownsRam(true) { init(); }

  // Paměť dodá volající (size bajtů, obvykle RamSize). Režimy, které se do ní
  // nevejdou (MODE 0), nejdou zapnout. Na ESP32 ve vnitřní RAM (statické
  // pole), protože ji čte přerušení VGA.
  explicit Video(uint8_t * ram, int size = RamSize) : m_ram(ram), m_ramSize(size), m_ownsRam(false) { init(); }

  ~Video()
  {
    if (m_ownsRam)
      delete [] m_ram;
  }

  Video(const Video &) = delete;
  Video & operator=(const Video &) = delete;

  // --- Režim ------------------------------------------------------------------

  // Přepne režim: nastaví jeho výchozí paletu, smaže obraz, kurzor do rohu,
  // border černý. Vrací false, když režim neexistuje.
  bool setMode(int number)
  {
    const VideoMode * m = findVideoMode(number);
    return m && setMode(*m);
  }

  // Flexibilní režim emulátorů („okno stroje“, bez čísla): obraz přesně podle
  // stroje uprostřed výstupu 400x300 (wide 800x300), kolem border po řádcích.
  // Šířka je násobek 8, bitů na bod 1, 2 nebo 4 (wide 1 nebo 2). Vrací false
  // a režim nechá beze změny, když rozměr nevyhovuje nebo se obraz nevejde
  // do paměti. MMBasic ho nevidí (není v kVideoModes).
  bool setWindowMode(int width, int height, int bitsPerPixel, bool wide = false)
  {
    const int outWidth = wide ? 800 : 400, outHeight = LineBorderSize;
    if (width <= 0 || width > outWidth || width % 8 != 0 || height <= 0 || height > outHeight ||
        !(bitsPerPixel == 1 || bitsPerPixel == 2 || (bitsPerPixel == 4 && !wide)))
      return false;
    VideoMode m = VideoMode();
    m.number = WindowModeNumber;
    m.kind = ModeGraphics;
    m.bitsPerPixel = (uint8_t) bitsPerPixel;
    m.width = (uint16_t) width;
    m.height = (uint16_t) height;
    m.outWidth = (uint16_t) outWidth;
    m.outHeight = (uint16_t) outHeight;
    m.name = "machine window";
    m.lineBorder = 1;
    return setMode(m);
  }

  // Přepne na režim daný parametry – kopie režimu jiného Video (menu F10);
  // u okna stroje číslo režimu nestačí.
  bool setMode(const VideoMode & mode)
  {
    if (videoModeRamSize(mode) > m_ramSize)
      return false;
    m_mode = mode;
    loadFont();
    m_border = 0;
    m_extendBorder = false;
    memset(m_lineBorder, 0, sizeof(m_lineBorder));
    m_cursorCol = m_cursorRow = 0;
    m_cursorVisible = isText();
    resetPalette();
    clear(isText() ? textAttr(LightGray, Black) : 0);
    ++m_modeVersion;
    return true;
  }

  const VideoMode & mode() const { return m_mode; }
  // Zvyšuje se při každém nastavení režimu. Výstup podle toho pozná změnu
  // (číslo režimu u okna stroje nestačí).
  uint32_t modeVersion() const   { return m_modeVersion; }
  bool isText() const            { return m_mode.kind == ModeText; }
  int outputWidth() const        { return m_mode.outWidth; }
  int outputHeight() const       { return m_mode.outHeight; }

  uint8_t * ram()                { return m_ram; }
  const uint8_t * ram() const    { return m_ram; }

  // Border (rámeček kolem obrazu): index barvy v paletě režimu.
  // V režimu s borderem po řádcích (lineBorder) vyplní barvou všechny řádky.
  void setBorder(uint8_t color)
  {
    m_border = color;
    if (m_mode.lineBorder)
      memset(m_lineBorder, (color & 15) * 0x11, sizeof(m_lineBorder));
  }
  uint8_t border() const         { return m_border; }

  // Border po řádcích (okno stroje, VideoMode::lineBorder): bajt na
  // řádek výstupu (outputHeight() <= LineBorderSize) = levá barva << 4 | pravá.
  // Řádek s obrazem: vlevo od obrazu levá, vpravo pravá; řádek nad a pod
  // obrazem: levá polovina výstupu levá, pravá polovina pravá.
  bool hasLineBorder() const     { return m_mode.lineBorder != 0; }
  uint8_t * lineBorder()         { return m_lineBorder; }
  const uint8_t * lineBorder() const { return m_lineBorder; }
  void setLineBorder(int y, uint8_t left, uint8_t right)
  {
    if ((unsigned) y < (unsigned) LineBorderSize)
      m_lineBorder[y] = (uint8_t) (((left & 15) << 4) | (right & 15));
  }

  // Border prodloužený z obrazu (jen grafika 4 bity na bod, jinak se nepoužije):
  // vlevo barva prvního bodu řádku, vpravo posledního, nad obrazem barva
  // prvního bodu horního řádku, pod ním dolního. Pro emulátory, které mají
  // vlastní border v obraze (ZX: výřez s borderem ZX) – border režimu pak
  // pokračuje pruhy borderu stroje místo jedné barvy. setMode ho vypne.
  void setExtendBorder(bool on)  { m_extendBorder = on; }
  bool extendBorder() const      { return m_extendBorder && m_mode.kind == ModeGraphics && m_mode.bitsPerPixel == 4; }

  // Levý horní roh obrazu režimu ve výstupu (šířka borderu vlevo a nahoře).
  int borderLeft() const         { return (m_mode.outWidth - m_mode.width) / 2; }
  int borderTop() const          { return (m_mode.outHeight - m_mode.height) / 2; }

  // Bajtů na řádek: pixelů (grafika) nebo znaků (text, 2 bajty na znak).
  int pitch() const
  {
    return isText() ? m_mode.columns * 2 : m_mode.width * m_mode.bitsPerPixel / 8;
  }

  // Smaže obraz: v grafice barvou color, v textu mezerami s atributem color.
  void clear(uint8_t color)
  {
    if (isText()) {
      uint8_t * p = m_ram;
      for (int i = 0; i < m_mode.columns * m_mode.rows; ++i) {
        *p++ = ' ';
        *p++ = color;
      }
    } else if (m_mode.bitsPerPixel == 4) {
      memset(m_ram, (color & 15) * 0x11, (size_t) videoModeRamSize(m_mode));
    } else if (m_mode.bitsPerPixel == 2) {
      memset(m_ram, (color & 3) * 0x55, (size_t) videoModeRamSize(m_mode));
    } else if (m_mode.bitsPerPixel == 1) {
      memset(m_ram, (color & 1) ? 0xFF : 0, (size_t) videoModeRamSize(m_mode));
    } else {
      memset(m_ram, color, (size_t) videoModeRamSize(m_mode));
    }
  }

  // --- Grafika ----------------------------------------------------------------

  void setPixel(int x, int y, uint8_t color)
  {
    if (isText() || (unsigned) x >= (unsigned) m_mode.width || (unsigned) y >= (unsigned) m_mode.height)
      return;
    const int bpp = m_mode.bitsPerPixel;
    if (bpp == 8) {
      m_ram[y * m_mode.width + x] = color;
    } else {
      // 4, 2 nebo 1 bit na pixel, levý pixel v horních bitech bajtu
      const int perByte = 8 / bpp;
      const int shift = (perByte - 1 - x % perByte) * bpp;
      const uint8_t mask = (uint8_t) (((1 << bpp) - 1) << shift);
      uint8_t & b = m_ram[y * (m_mode.width / perByte) + x / perByte];
      b = (uint8_t) ((b & ~mask) | ((color << shift) & mask));
    }
  }

  uint8_t getPixel(int x, int y) const
  {
    if (isText() || (unsigned) x >= (unsigned) m_mode.width || (unsigned) y >= (unsigned) m_mode.height)
      return 0;
    const int bpp = m_mode.bitsPerPixel;
    if (bpp == 8)
      return m_ram[y * m_mode.width + x];
    const int perByte = 8 / bpp;
    const int shift = (perByte - 1 - x % perByte) * bpp;
    return (uint8_t) ((m_ram[y * (m_mode.width / perByte) + x / perByte] >> shift) & ((1 << bpp) - 1));
  }

  // Vyplní obdélník, části mimo obraz se oříznou.
  void fillRect(int x, int y, int w, int h, uint8_t color)
  {
    if (isText())
      return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > m_mode.width)  w = m_mode.width - x;
    if (y + h > m_mode.height) h = m_mode.height - y;
    for (int row = y; row < y + h; ++row) {
      if (m_mode.bitsPerPixel == 8) {
        memset(m_ram + row * m_mode.width + x, color, (size_t) w);
      } else {
        for (int col = x; col < x + w; ++col)
          setPixel(col, row, color);
      }
    }
  }

  // --- Text -------------------------------------------------------------------

  void putChar(int col, int row, uint8_t ch, uint8_t attr)
  {
    if (!isText() || (unsigned) col >= (unsigned) m_mode.columns || (unsigned) row >= (unsigned) m_mode.rows)
      return;
    uint8_t * cell = m_ram + (row * m_mode.columns + col) * 2;
    cell[0] = ch;
    cell[1] = attr;
  }

  // Vypíše řetězec od dané pozice (bez zalamování).
  void print(int col, int row, const char * text, uint8_t attr)
  {
    while (*text)
      putChar(col++, row, (uint8_t) *text++, attr);
  }

  uint8_t charAt(int col, int row) const { return cellByte(col, row, 0); }
  uint8_t attrAt(int col, int row) const { return cellByte(col, row, 1); }

  // Kurzor textového režimu (bliká sám, jako hardwarový).
  void setCursor(int col, int row, bool visible)
  {
    m_cursorCol = col;
    m_cursorRow = row;
    m_cursorVisible = visible;
  }

  int cursorCol() const      { return m_cursorCol; }
  int cursorRow() const      { return m_cursorRow; }
  bool cursorVisible() const { return m_cursorVisible; }

  // --- Paleta -----------------------------------------------------------------

  void setPaletteColor(uint8_t index, Rgb color)
  {
    m_palette[index] = paletteRounded() ? round222(color) : color;
    ++m_paletteVersion;
  }

  // Nejbližší barva RGB222 (složky 0, 85, 170, 255). Vzdálenost v jasu
  // a barevnosti (YCbCr), ne po složkách: zachová odstín (např. tmavě modrá
  // C64 (53,40,121) po složkách vyjde fialová (85,0,85), takhle modrá).
  static Rgb round222(Rgb c) { return round222Avoiding(c, nullptr, 0); }

  // Totéž, ale jiná barva než avoid[0..count-1] (barvy motivu THEME nesmí
  // v 64 barvách splynout, např. modré pozadí a světle modré písmo C64).
  static Rgb round222Avoiding(Rgb c, const Rgb * avoid, int count)
  {
    const int y = (77 * c.r + 150 * c.g + 29 * c.b) >> 8;
    const int cb = c.b - y, cr = c.r - y;
    int best = 0, bestDistance = 0x7FFFFFFF;
    for (int i = 0; i < 64; ++i) {
      const int r = (i >> 4) * 85, g = ((i >> 2) & 3) * 85, b = (i & 3) * 85;
      bool taken = false;
      for (int k = 0; k < count; ++k)
        taken |= avoid[k].r == r && avoid[k].g == g && avoid[k].b == b;
      if (taken)
        continue;
      const int yy = (77 * r + 150 * g + 29 * b) >> 8;
      const int dy = y - yy, dcb = cb - (b - yy), dcr = cr - (r - yy);
      const int distance = dy * dy + 2 * (dcb * dcb + dcr * dcr); // odstín váží víc než jas
      if (distance < bestDistance) {
        bestDistance = distance;
        best = i;
      }
    }
    return makeRgb((uint8_t) ((best >> 4) * 85), (uint8_t) (((best >> 2) & 3) * 85), (uint8_t) ((best & 3) * 85));
  }

  // Zaokrouhluje se paleta na RGB222? (všechno kromě 256 barev, MODE 0)
  bool paletteRounded() const { return isText() || m_mode.bitsPerPixel < 8; }

  Rgb paletteColor(uint8_t index) const { return m_palette[index]; }

  // Zvyšuje se při každé změně palety. Výstup si podle toho přepočítá svou
  // převodní tabulku.
  uint32_t paletteVersion() const { return m_paletteVersion; }

  // Výchozí paleta aktuálního režimu.
  void resetPalette()
  {
    if (!isText() && m_mode.bitsPerPixel == 8) {
      for (int i = 0; i < PaletteSize; ++i) // RRRGGGBB
        m_palette[i] = makeRgb((uint8_t) ((i >> 5) * 255 / 7),
                               (uint8_t) (((i >> 2) & 7) * 255 / 7),
                               (uint8_t) ((i & 3) * 85));
    } else {
      static const uint8_t cga[16][3] = {
        {   0,   0,   0 }, {   0,   0, 170 }, {   0, 170,   0 }, {   0, 170, 170 },
        { 170,   0,   0 }, { 170,   0, 170 }, { 170,  85,   0 }, { 170, 170, 170 },
        {  85,  85,  85 }, {  85,  85, 255 }, {  85, 255,  85 }, {  85, 255, 255 },
        { 255,  85,  85 }, { 255,  85, 255 }, { 255, 255,  85 }, { 255, 255, 255 },
      };
      // 4 barvy: černá, světle azurová, světle purpurová, bílá (CGA paleta 1)
      static const uint8_t four[4] = { 0, 11, 13, 15 };
      const bool fourColours = !isText() && m_mode.bitsPerPixel == 2;
      const bool twoColours = !isText() && m_mode.bitsPerPixel == 1;   // černá a bílá
      for (int i = 0; i < PaletteSize; ++i) {
        const int c = fourColours ? (i < 4 ? four[i] : 0) : twoColours ? (i == 1 ? 15 : 0) : i;
        m_palette[i] = c < 16 ? makeRgb(cga[c][0], cga[c][1], cga[c][2]) : makeRgb(0, 0, 0);
      }
    }
    ++m_paletteVersion;
  }

  // --- Výstup -----------------------------------------------------------------

  // Vykreslí řádek y výstupního obrazu (0..outputHeight()-1) i s borderem
  // jako indexy palety do out (outputWidth() bajtů). frame = pořadové číslo
  // snímku, podle něj bliká kurzor. Na ESP32 to volá přerušení VGA: žádná
  // volání jiných funkcí, čte se jen RAM.
  ACR_IRAM void renderLine(int y, uint8_t * out, uint32_t frame) const
  {
    const int outWidth = m_mode.outWidth;
    uint8_t border = m_border, borderRight = m_border;
    const int top = (m_mode.outHeight - m_mode.height) / 2;
    const int ty = y - top; // řádek obrazu režimu
    const bool lines = m_mode.lineBorder && (unsigned) y < (unsigned) m_mode.outHeight;
    const bool extend = !m_mode.lineBorder && m_extendBorder && m_mode.kind == ModeGraphics && m_mode.bitsPerPixel == 4;
    if (lines) {   // border po řádcích (okno stroje)
      border = (uint8_t) (m_lineBorder[y] >> 4);
      borderRight = (uint8_t) (m_lineBorder[y] & 15);
    }
    if ((unsigned) y >= (unsigned) m_mode.outHeight || (unsigned) ty >= (unsigned) m_mode.height) {
      // border nad a pod obrazem; mimo výstup (na ESP32 může VGA ještě
      // chvíli běžet v předchozím režimu) totéž
      if (lines) {   // levá polovina levou barvou, pravá pravou
        for (int x = 0; x < outWidth; ++x)
          out[x] = x < outWidth / 2 ? border : borderRight;
        return;
      }
      if (extend && (unsigned) y < (unsigned) m_mode.outHeight)
        border = (uint8_t) (m_ram[(ty < 0 ? 0 : m_mode.height - 1) * (m_mode.width / 2)] >> 4);
      for (int x = 0; x < outWidth; ++x)
        out[x] = border;
      return;
    }
    if (extend) {
      const uint8_t * row = m_ram + ty * (m_mode.width / 2);
      border = (uint8_t) (row[0] >> 4);
      borderRight = (uint8_t) (row[m_mode.width / 2 - 1] & 0x0F);
    }

    // border vlevo a vpravo
    const int left = (outWidth - m_mode.width) / 2;
    for (int x = 0; x < left; ++x)
      out[x] = border;
    for (int x = left + m_mode.width; x < outWidth; ++x)
      out[x] = borderRight;
    out += left;

    if (m_mode.kind == ModeGraphics) {
      const int width = m_mode.width;
      if (m_mode.bitsPerPixel == 8) {
        const uint8_t * src = m_ram + ty * width;
        for (int x = 0; x < width; ++x)
          out[x] = src[x];
      } else if (m_mode.bitsPerPixel == 4) {
        const uint8_t * src = m_ram + ty * (width / 2);
        for (int x = 0; x < width; x += 2) {
          const uint8_t b = *src++;
          out[x]     = (uint8_t) (b >> 4);
          out[x + 1] = (uint8_t) (b & 15);
        }
      } else if (m_mode.bitsPerPixel == 1) {
        const uint8_t * src = m_ram + ty * (width / 8);
        for (int x = 0; x < width; x += 8) {
          const uint8_t b = *src++;
          for (int i = 0; i < 8; ++i)
            out[x + i] = (uint8_t) ((b >> (7 - i)) & 1);
        }
      } else {
        const uint8_t * src = m_ram + ty * (width / 4);
        for (int x = 0; x < width; x += 4) {
          const uint8_t b = *src++;
          out[x]     = (uint8_t) (b >> 6);
          out[x + 1] = (uint8_t) ((b >> 4) & 3);
          out[x + 2] = (uint8_t) ((b >> 2) & 3);
          out[x + 3] = (uint8_t) (b & 3);
        }
      }
      return;
    }

    // text: buňky cellWidth x cellHeight, znak z pevného fontu režimu
    // (m_font, kopie v RAM). Buňka 9 bodů: 9. sloupec prázdný, u rámečků
    // 0xC0..0xDF opakuje 8. (lineGraphics).
    const int cellWidth = m_mode.cellWidth;
    const int cellHeight = m_mode.cellHeight;
    const int glyphWidth = cellWidth < 8 ? cellWidth : 8;
    const int row = ty / cellHeight;
    const int line = ty - row * cellHeight;
    const int glyphLine = line - m_mode.glyphTop;
    const uint8_t * glyphRow = fontRow(glyphLine);
    // kurzor: podtržení na předposledních dvou řádcích buňky, bliká ~2 Hz
    const bool cursorLine = m_cursorVisible && row == m_cursorRow &&
                            line >= cellHeight - 3 && line < cellHeight - 1 &&
                            ((frame >> 4) & 1) == 0;

    const uint8_t * cell = m_ram + row * m_mode.columns * 2;
    for (int col = 0; col < m_mode.columns; ++col, cell += 2, out += cellWidth) {
      const uint8_t ch = cell[0];
      const uint8_t fg = (uint8_t) (cell[1] & 15);
      const uint8_t bg = (uint8_t) (cell[1] >> 4);
      uint8_t bits = glyphRow[ch];
      if (cursorLine && col == m_cursorCol)
        bits = 0xFF;
      for (int b = 0; b < glyphWidth; ++b)
        out[b] = (bits & (0x80 >> b)) ? fg : bg;
      if (cellWidth == 9)
        out[8] = (m_lineGraphics && ch >= 0xC0 && ch <= 0xDF && (bits & 1)) ? fg : bg;
    }
  }

private:
  // Výstup VGA na ESP32 kreslí přímo z paměti obrazu do formátu FabGL
  // (rychlejší než renderLine + převod), čte proto vnitřní stav.
  friend class FabGLDisplay;

  void init()
  {
    m_paletteVersion = 0;
    m_modeVersion = 0;
    // první režim, který se vejde do paměti (MMBasic jen s textem: textový režim)
    for (int i = 0; i < VideoModeCount; ++i)
      if (setMode(kVideoModes[i].number))
        break;
  }

  // Font textového režimu do RAM (na ESP32 ho čte přerušení VGA, flash je
  // pomalá), uložený po řádcích: m_font[řádek * 256 + znak]. Znaky mimo font
  // a řádek FontRows (mimo glyf) jsou nulové – kreslení pak nic nekontroluje.
  enum { FontRows = 16 };
  void loadFont()
  {
    memset(m_font, 0, sizeof(m_font));
    const TextFont * f = m_mode.font;
    if (!f) {
      m_fontHeight = 0;
      m_lineGraphics = false;
      return;
    }
    const int height = f->height < FontRows ? f->height : FontRows;
    for (int i = 0; i < f->count && f->first + i < 256; ++i)
      for (int y = 0; y < height; ++y)
        m_font[y * 256 + f->first + i] = f->rows[i * f->height + y];
    m_fontHeight = (uint8_t) height;
    m_lineGraphics = f->lineGraphics;
  }

  // Řádek glyphLine fontu pro všech 256 znaků (mimo glyf nulový řádek).
  const uint8_t * fontRow(int glyphLine) const
  {
    return m_font + ((glyphLine >= 0 && glyphLine < m_fontHeight) ? glyphLine : FontRows) * 256;
  }

  uint8_t cellByte(int col, int row, int offset) const
  {
    if (!isText() || (unsigned) col >= (unsigned) m_mode.columns || (unsigned) row >= (unsigned) m_mode.rows)
      return 0;
    return m_ram[(row * m_mode.columns + col) * 2 + offset];
  }

  uint8_t * m_ram;
  int       m_ramSize;   // velikost paměti obrazu (režimy, které se nevejdou, nejdou zapnout)
  bool      m_ownsRam;
  VideoMode m_mode;
  uint8_t   m_border;
  bool      m_extendBorder;   // setExtendBorder
  uint8_t   m_lineBorder[LineBorderSize];   // border po řádcích (lineBorder), levá << 4 | pravá
  int       m_cursorCol;
  int       m_cursorRow;
  bool      m_cursorVisible;
  uint32_t  m_paletteVersion;
  uint32_t  m_modeVersion;
  Rgb       m_palette[PaletteSize];
  uint8_t   m_font[256 * (FontRows + 1)];  // font po řádcích (loadFont), poslední řádek nulový
  uint8_t   m_fontHeight;
  bool      m_lineGraphics;
};

} // namespace acr
