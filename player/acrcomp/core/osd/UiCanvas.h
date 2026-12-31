// =============================================================================
//  UiCanvas.h – kreslení OSD menu do paměti obrazu (acr::Video)
// =============================================================================
//  Návrh: docs/EMU_OSD_NAVRH.md, kap. 7. Kreslí se do aktuálního režimu
//  stroje (žádné přepínání režimu), v buňkách znaků:
//    - grafické režimy 1/2/4/8 bpp: buňka 6x8, font 6x8 (ASCII 32..127,
//      jako MODE 10; od 2026-12-19, dřív 8x8) zvětšený celým číslem scale
//      jako dřív – aby se vešlo 320x200 bodů (320x240 -> 1x, 53x30 buněk;
//      256x192 -> 1x, 42x24; 640x480 -> 2x, 53x30), mřížka uprostřed obrazu;
//      široké nízké režimy (od 400 bodů: 640x256, 640x240, okno 512x256)
//      mají šířku zdvojenou (buňka 12x8, 53x32 a 42x32 buněk);
//    - textové režimy: buňka = znak režimu (putChar, atribut z barev).
//  Barvy jsou logické (UiColors) – indexy palety, které dodá stroj; bez
//  nich výchozí podle počtu barev režimu (2 barvy: inverze výběru,
//  zakázané položky s hvězdičkou před popisem).
// =============================================================================
#pragma once

#include <stdint.h>

#include <memory>

#include "core/Video.h"

namespace acr {
namespace osd {

// Logické barvy OSD (indexy palety režimu).
struct UiColors {
  uint8_t back;        // pozadí okna
  uint8_t text;        // písmo
  uint8_t selBack;     // vybraná položka – pozadí
  uint8_t selText;     //                 – písmo
  uint8_t disabled;    // zakázaná položka – písmo
  uint8_t frame;       // rámeček okna
  uint8_t titleBack;   // titulek – pozadí
  uint8_t titleText;   //         – písmo
  bool    markDisabled;   // před zakázané položky hvězdička (2 barvy)
};

class UiCanvas {
public:
  // buňka znaku v bodech (grafika, před zvětšením); zvětšení = kolikrát se
  // vejde MinWidth x MinHeight bodů
  enum { CellW = 6, CellH = 8, MinWidth = 320, MinHeight = 200,
         WideWidth = 400 };   // od kolika bodů má řádek písmo zdvojené šířky

  explicit UiCanvas(Video & video);
  ~UiCanvas();

  // Výchozí barvy podle režimu videa.
  static UiColors defaultColors(const Video & video);

  // Kontrola čitelnosti: písmo, které má v paletě videa (paleta, se kterou
  // se obraz zobrazuje) skoro stejný jas jako jeho pozadí (např. stroj
  // předefinoval index na bílou -> bílé na bílém), nahradí indexem palety
  // s největším rozdílem jasu. Pozadí se nemění.
  static UiColors withContrast(UiColors c, const Video & palette);

  // Dávka kreslení (textové režimy): mezi beginBatch a endBatch se kreslí do
  // stínové kopie textu a endBatch zapíše do paměti obrazu jen změněné
  // buňky. Okno se kreslí stylem „vyplnit pozadí, pak text“ – bez dávky by
  // přerušení VGA občas vykreslilo snímek s prázdným oknem (menu přeblikává
  // při pohybu výběru). Dávky se smí vnořovat; v grafice nedělají nic.
  void beginBatch();
  void endBatch();

  // Dávka po dobu platnosti objektu (draw() oken OSD).
  class Batch {
  public:
    explicit Batch(UiCanvas & canvas) : m_canvas(canvas) { m_canvas.beginBatch(); }
    ~Batch() { m_canvas.endBatch(); }
    Batch(const Batch &) = delete;
    Batch & operator=(const Batch &) = delete;
  private:
    UiCanvas & m_canvas;
  };

  // Stínová mřížka (menu F10 nad obrazem stroje, grafika i text): kreslí se
  // do mřížky buněk (znak, barvy; buňka bez kreslení = průhledná, zůstává
  // v ní obraz stroje) a endFrame zapíše do paměti obrazu jen buňky, které
  // se od zobrazených liší – každou rovnou hotovou, VGA nezachytí mezistav.
  // Paměť: 2 mřížky po 2 bajtech na buňku (3 při 256 barvách), tj. jednotky
  // KB místo dvou kopií obrazu. Když zmizí okno a buňka má být zase průhledná,
  // zavolá se restore (stroj překreslí celý svůj obraz) a mřížka se zapíše
  // znovu celá. Mezi beginFrame a endFrame se kreslí vždy všechna okna.
  // Bez paměti vrací enableGrid false a kreslí se přímo jako bez mřížky.
  using Restore = void (*)(void * ctx);
  bool enableGrid(Restore restore, void * ctx);
  bool hasGrid() const { return m_next != nullptr; }
  void beginFrame();
  void endFrame();

  void setColors(const UiColors & colors) { m_colors = colors; }
  const UiColors & colors() const { return m_colors; }

  int columns() const { return m_columns; }
  int rows() const    { return m_rows; }

  // Vyplní obdélník buněk barvou.
  void fillCells(int col, int row, int w, int h, uint8_t color);

  // Znak / text v buňkách (text se ořízne na maxLen znaků, -1 = celý).
  void drawChar(int col, int row, uint8_t ch, uint8_t fg, uint8_t bg);
  void drawText(int col, int row, const char * text, uint8_t fg, uint8_t bg,
                int maxLen = -1);

  // Rámeček: čára uprostřed krajních buněk obdélníku (grafika), v textu
  // znaky rámečku CP437.
  void frameCells(int col, int row, int w, int h, uint8_t color);

  // Matice n x n čtverečků (QR kód): v grafice modul široký půl buňky,
  // vysoký tak, aby byl na monitoru 4:3 čtvercový (podle outWidth/outHeight
  // režimu), v textu půlblok CP437 (1 sloupec x půl řádku).
  // moduleCells = rozměr v buňkách; dark(ctx, x, y) = tmavý modul.
  void moduleCells(int n, int & w, int & h) const;
  void drawModules(int col, int row, int n, bool (*dark)(const void * ctx, int x, int y),
                   const void * ctx, uint8_t darkColor, uint8_t lightColor);

private:
  int  moduleHeight() const;   // výška modulu QR v bodech (grafika)
  void hline(int x, int y, int w, uint8_t color);
  void vline(int x, int y, int h, uint8_t color);
  void put(int col, int row, uint8_t ch, uint8_t attr);   // znak v textu (do dávky nebo paměti obrazu)

  Video &  m_video;
  UiColors m_colors;
  bool     m_text;      // textový režim
  int      m_scale;     // zvětšení fontu (grafika), svisle
  int      m_scaleX;    // zvětšení vodorovně (široké režimy 2 * m_scale)
  int      m_columns;   // velikost mřížky v buňkách
  int      m_rows;
  int      m_originX;   // levý horní roh mřížky v bodech (grafika)
  int      m_originY;
  // stínová mřížka (enableGrid)
  struct Cell { uint8_t ch, fg, bg; };   // ch 0 = průhledná buňka
  Cell cellAt(const uint8_t * grid, int index) const;
  void setCell(int col, int row, Cell cell);   // do m_next, mimo mřížku nic
  void renderCell(int col, int row, Cell cell);
  uint8_t * m_next = nullptr;    // skládaný snímek menu (jeden blok s m_shown)
  uint8_t * m_shown = nullptr;   // co je teď v paměti obrazu
  int       m_cellBytes = 2;
  Restore   m_restore = nullptr;
  void *    m_restoreCtx = nullptr;
  enum { QrMax = 64 };           // největší matice drawModules v mřížce (QR verze 10 + tichá zóna)
  struct {                       // QR kód kreslený v tomto snímku (drawModules):
    int col, row, n;             // kopie modulů, funkce dark po návratu neplatí
    uint8_t bits[QrMax * QrMax / 8];
  } m_qr = { 0, 0, 0, {} };

  int      m_batch = 0;                 // hloubka vnoření dávek
  int      m_shadowSize = 0;            // bajty stínové kopie (sloupce x řádky x 2)
  std::unique_ptr<uint8_t[]> m_shadow;  // stínová kopie textu během dávky
};

} // namespace osd
} // namespace acr
