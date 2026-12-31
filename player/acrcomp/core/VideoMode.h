// =============================================================================
//  VideoMode.h – tabulka video režimů počítače (přenositelné, C++11)
// =============================================================================
//  Nový režim = nový řádek v kVideoModes (a případně podpora v
//  Video::renderLine). Všechny režimy:
//    * se zobrazují na monitoru 800x600 (poměr stran 4:3): uprostřed je
//      plocha 640x480, kolem ní border (rámeček jako u 8bitových počítačů)
//      80 pixelů vlevo a vpravo, 60 nahoře a dole,
//    * se vejdou do Video::RamSize (37,5 KB), tolik paměti pro obraz má i ESP32;
//      výjimka je režim 0 (800x600, 480 000 B, jen Windows).
//
//  Výstup (outWidth x outHeight) je celý obraz monitoru i s borderem
//  v pixelech režimu. Obraz režimu (width x height) leží uprostřed.
//  Příklad: 320x240 má výstup 400x300, border 40 pixelů po stranách
//  a 30 nahoře a dole (na monitoru dvojnásobek). Režim 4 (640x256) má výstup
//  800x300 (800x600 se zdvojenými řádky): border 80 bodů po stranách a 22
//  nahoře a dole (na monitoru 44).
//  Režimy 3, 5, 13 a textové
//  režimy border nemají (výstup = obraz režimu, celá obrazovka).
//  Čísla jsou jen pro režimy MMBasicu. Emulátory mají jeden flexibilní režim
//  bez čísla („okno stroje“): rozměr a počet barev určí stroj
//  (Video::setWindowMode, docs/VIDEO_WINDOW_NAVRH.md), border je po řádcích
//  (dvě barvy na řádek výstupu, Video::lineBorder).
// =============================================================================
#pragma once

#include <stdint.h>

#include "core/Font8x12.h"
#include "core/TextFonts.h"
#include "core/TextModeConfig.h"   // 720x400 nebo 640x480 pro režimy 6, 7 a 10

namespace acr {

// Pevný font textového režimu: řádek znaku = 1 bajt, bit 7 = levý pixel.
struct TextFont {
  const uint8_t * rows;
  uint8_t         height;       // řádků na znak
  uint8_t         first;        // kód prvního znaku
  uint16_t        count;        // počet znaků
  bool            lineGraphics; // buňka 9 bodů: 9. sloupec opakuje 8. u znaků
                                // 0xC0..0xDF (rámečky navazují, jako MDA a VGA)
};

static const TextFont kTextFontMMBasic8x12 = { kFont8x12, FontHeight, FontFirstChar, FontCharCount, false };
static const TextFont kTextFontMMBasic6x8  = { kTextFont6x8, kTextFont6x8Height, kTextFont6x8First,
                                               kTextFont6x8Count, false };
static const TextFont kTextFontKayproII    = { kTextFontKaypro, kTextFontKayproHeight, kTextFontKayproFirst,
                                               kTextFontKayproCount, false };
static const TextFont kTextFontIBMMDA      = { kTextFontMDA, kTextFontMDAHeight, kTextFontMDAFirst,
                                               kTextFontMDACount, true };
static const TextFont kTextFontIBMVGA      = { kTextFontVGA, kTextFontVGAHeight, kTextFontVGAFirst,
                                               kTextFontVGACount, true };

enum VideoModeKind {
  ModeGraphics = 0, // pixely v paměti, hodnota = index barvy v paletě
  ModeText     = 1, // na každý znak 2 bajty: kód znaku a atribut (barvy)
};

struct VideoMode {
  uint8_t      number;       // číslo pro příkaz MODE
  uint8_t      kind;         // VideoModeKind
  uint8_t      bitsPerPixel; // grafika: 8 = 256 barev, 4 = 16, 2 = 4, 1 = 2 barvy; text: 0
  uint8_t      columns;      // text: počet sloupců
  uint8_t      rows;         // text: počet řádků
  uint8_t      cellWidth;    // text: šířka buňky znaku v pixelech (6..9)
  uint8_t      cellHeight;   // text: výška buňky znaku v pixelech
  uint16_t     width;        // grafika: rozlišení; text: columns * cellWidth
  uint16_t     height;       //                     text: rows * cellHeight
  uint16_t     outWidth;     // obraz, který jde na monitor, i s borderem
  uint16_t     outHeight;    // (rozlišení časování VGA, monitor 4:3)
  const char * name;
  const TextFont * font;     // text: pevný font režimu
  uint8_t      glyphTop;     // text: řádek buňky, kde začíná znak
  uint8_t      lineBorder;   // grafika: border po řádcích z Video::lineBorder() (okno stroje)
};

// VideoMode::number režimu „okno stroje“ (Video::setWindowMode): číslo nemá.
enum { WindowModeNumber = 255 };

// Grafické režimy 1..5 podle rozlišení, textové 6..10 od největšího fontu
// k nejmenšímu. Textové režimy vyplní celou obrazovku (výstup = plocha textu):
// sloupců a řádků je tolik, kolik se do obrazu vejde.
// Textová paměť: znak + atribut (nejvýš 120x60x2 = 14 400 B, TextMaxCells).
// Výstup = časování VGA, monitor 4:3. Monitor pozná režim jen podle
// frekvencí a polarity synchronizace: 60 Hz s 31,5 kHz bere jako 640x480
// (720 bodů by vzorkoval po 640 – cuká), 720 bodů na řádek jen u 70 Hz
// (textové režimy VGA 720x400 a MDA 720x350). Proto:
//   320x240, 320x200 -> 400x300 (800x600 60 Hz, zdvojené body i řádky), s borderem;
//   640x240 -> 640x240 (640x480 60 Hz, zdvojené řádky), bez borderu;
//   640x480 (grafika i text s buňkou 8 bodů) -> 640x480 60 Hz;
//   320x240 bez borderu (režim 13) -> 320x240 (640x480 60 Hz, zdvojené
//   body i řádky);
//   640x256 -> 800x300 (800x600 60 Hz, zdvojené řádky), s borderem;
//   text 6 (VGA 9x16, 80x25), 7 (MDA 9x14, 80x28 = 392 řádků, 4 nahoře
//   a dole border) a 10 (6x8, 120x50) -> 720x400 70 Hz. Kdyby byly nestabilní,
//   přepnou se na 640x480 60 Hz v core/TextModeConfig.h (ACR_MODEx_720 0).
static const VideoMode kVideoModes[] = {
  // č. druh          bpp sl. řád. buňka  šířka výška  výstup
  {  1, ModeGraphics,  4,  0,  0, 0,  0,   320,  200,  400, 300, "320x200, 16 colours", nullptr, 0 },
  {  2, ModeGraphics,  4,  0,  0, 0,  0,   320,  240,  400, 300, "320x240, 16 colours", nullptr, 0 },
  {  3, ModeGraphics,  2,  0,  0, 0,  0,   640,  240,  640, 240, "640x240, 4 colours", nullptr, 0 },
  // 640x256 (800x600 60 Hz, zdvojené řádky, border 80/22), 1 bit na bod: 20 480 B.
  // Body jsou dvakrát vyšší než širší (jako 640x240).
  {  4, ModeGraphics,  1,  0,  0, 0,  0,   640,  256,  800, 300, "640x256, 2 colours", nullptr, 0 },
  // vysoké rozlišení 640x480 (60 Hz, bez borderu), 1 bit na bod: 38 400 B
  {  5, ModeGraphics,  1,  0,  0, 0,  0,   640,  480,  640, 480, "640x480, 2 colours", nullptr, 0 },
#if ACR_MODE6_720
  {  6, ModeText,      0, 80, 25, 9, 16,   720,  400,  720, 400, "text 80x25, font IBM VGA 9x16",
     &kTextFontIBMVGA, 0 },
#else
  {  6, ModeText,      0, 80, 30, 8, 16,   640,  480,  640, 480, "text 80x30, font IBM VGA 8x16",
     &kTextFontIBMVGA, 0 },
#endif
#if ACR_MODE7_720
  {  7, ModeText,      0, 80, 28, 9, 14,   720,  392,  720, 400, "text 80x28, font IBM MDA 9x14",
     &kTextFontIBMMDA, 0 },
#else
  {  7, ModeText,      0, 80, 34, 8, 14,   640,  476,  640, 480, "text 80x34, font IBM MDA 8x14",
     &kTextFontIBMMDA, 0 },
#endif
  {  8, ModeText,      0, 80, 40, 8, 12,   640,  480,  640, 480, "text 80x40, font MMBasic 8x12",
     &kTextFontMMBasic8x12, 0 },
  {  9, ModeText,      0, 80, 48, 8, 10,   640,  480,  640, 480, "text 80x48, font Kaypro II 8x10",
     &kTextFontKayproII, 0 },
#if ACR_MODE10_720
  { 10, ModeText,      0,120, 50, 6,  8,   720,  400,  720, 400, "text 120x50, font MMBasic 6x8",
     &kTextFontMMBasic6x8, 0 },
#else
  { 10, ModeText,      0,104, 60, 6,  8,   624,  480,  640, 480, "text 104x60, font MMBasic 6x8",
     &kTextFontMMBasic6x8, 0 },
#endif
  // (11 a 12 byly do 2026-12-27 256x192 pro ZX a TMS9918, dnes okno stroje)
  // 320x240 přes celou obrazovku: VGA 640x480 60 Hz, každý bod 2x2, bez
  // borderu (jinak jako režim 2): 38 400 B.
  { 13, ModeGraphics,  4,  0,  0, 0,  0,   320,  240,  320, 240, "320x240, 16 colours, full", nullptr, 0 },
  // 0 = jako Colour Maximite 2 (MODE 1): celý monitor 800x600 bez borderu.
  // Potřebuje 480 000 B paměti obrazu, proto jen ve Windows (Video::MaxRamSize).
  {  0, ModeGraphics,  8,  0,  0, 0,  0,   800,  600,  800, 600, "800x600, 256 colours (CMM2)", nullptr, 0 },
};

enum { VideoModeCount = sizeof(kVideoModes) / sizeof(kVideoModes[0]) };

// Najde režim podle čísla, nebo vrátí nullptr.
inline const VideoMode * findVideoMode(int number)
{
  for (int i = 0; i < VideoModeCount; ++i)
    if (kVideoModes[i].number == number)
      return &kVideoModes[i];
  return nullptr;
}

inline int videoModeRamSize(const VideoMode & m);

// Největší paměť obrazu, kterou potřebuje textový režim (MMBasic jen s textem).
inline int maxTextModeRamSize()
{
  int size = 0;
  for (int i = 0; i < VideoModeCount; ++i)
    if (kVideoModes[i].kind == ModeText && videoModeRamSize(kVideoModes[i]) > size)
      size = videoModeRamSize(kVideoModes[i]);
  return size;
}

// Kolik bajtů video paměti režim potřebuje.
// Signál VGA, který jde na monitor: rozlišení časování a obnovovací frekvence
// (shodné s FabGLDisplay::modelineFor). 400x300 je 800x600 a 320x240 je
// 640x480 se zdvojenými body i řádky, 640x240 je 640x480 a 800x300 je 800x600
// se zdvojenými řádky.
struct VgaTiming {
  int width, height, refreshHz;
};

inline VgaTiming vgaTiming(const VideoMode & m)
{
  if (m.outWidth == 400 && m.outHeight == 300) return VgaTiming{ 800, 600, 60 };
  if (m.outWidth == 320 && m.outHeight == 240) return VgaTiming{ 640, 480, 60 };
  if (m.outWidth == 640 && m.outHeight == 240) return VgaTiming{ 640, 480, 60 };
  if (m.outWidth == 800 && m.outHeight == 300) return VgaTiming{ 800, 600, 60 };
  if (m.outWidth == 720 && m.outHeight == 400) return VgaTiming{ 720, 400, 70 };
  return VgaTiming{ m.outWidth, m.outHeight, 60 };
}

// Počet barev režimu (text: 16 barev písma i pozadí).
inline int videoModeColours(const VideoMode & m)
{
  return m.kind == ModeText ? 16 : 1 << m.bitsPerPixel;
}

inline int videoModeRamSize(const VideoMode & m)
{
  if (m.kind == ModeText)
    return m.columns * m.rows * 2;
  return m.width * m.height * m.bitsPerPixel / 8;
}

} // namespace acr
