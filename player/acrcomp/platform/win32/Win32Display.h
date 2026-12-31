// =============================================================================
//  Win32Display.h – okno Windows jako monitor počítače (čisté Win32 + GDI)
// =============================================================================
//  Bez závislostí (žádné SDL). Každý snímek nechá Video vykreslit řádky
//  obrazu (indexy palety), převede je přes paletu na 32bit RGB a vykreslí
//  pomocí StretchDIBits.
//
//  Okno se chová jako monitor 800x600 (4:3): obraz každého režimu i s borderem
//  roztáhne na největší plochu 4:3, která se do okna vejde. Okno jde
//  zvětšit i maximalizovat.
//    * Celý násobek (např. 320x240 -> 3x): ostré pixely (StretchDIBits).
//    * Jiný poměr (např. 800x600 -> 1,5x): „ostré vyhlazení“ – každý pixel
//      zabírá plochu podle skutečného poměru a jen na hranách pixelů se
//      barvy smíchají. Pixely tak mají všechny stejnou šířku (bez toho by se
//      střídaly sloupce široké 1 a 2 body a písmo by bylo nepravidelné).
//  Výchozí velikost okna: největší z 1x, 1,5x, 2x, 2,5x a 3x 800x600, která se
//  vejde na obrazovku.
//
//  Klávesnice: znaky se počítají z polohy klávesy (scan kód) podle US
//  rozložení, bez ohledu na rozložení ve Windows (WM_CHAR se nepoužívá).
//  Alt + klávesa = grafika PETASCII nebo barva (viz core/Keyboard.h),
//  zachytává ji hook klávesnice.
// =============================================================================
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <stdint.h>
#include <string>
#include <vector>

#include "core/Display.h"
#include "core/Keyboard.h"
#include "core/Video.h"

namespace acr {

class Win32Display : public Display, public Keyboard {
public:
  enum { MonitorWidth = 800, MonitorHeight = 600 }; // monitor i s borderem (4:3)

  // Ostré vyhlazení: pro každý výstupní pixel jedné osy zdrojový pixel
  // a jeho váha (0..256), zbytek váhy má následující zdrojový pixel.
  struct ScaleTap {
    uint16_t index;
    uint16_t weight;
  };

  explicit Win32Display(Video & video);
  ~Win32Display() override;

  Win32Display(const Win32Display &) = delete;
  Win32Display & operator=(const Win32Display &) = delete;

  // Vytvoří a zobrazí okno co největší, aby se vešlo na obrazovku
  // (1x až 3x 800x600 po půlkách). refreshHz = snímková frekvence, na kterou
  // present() přibrzďuje smyčku.
  bool create(const wchar_t * title, double refreshHz = 60.0);

  // Změní snímkovou frekvenci po create() (např. PAL/NTSC model stroje).
  void setRefresh(double refreshHz) { m_frameTicks = (int64_t) (m_ticksPerSecond / refreshHz); }

  // Změní název okna (začátek titulku), např. po změně sestavy stroje.
  void setTitle(const std::wstring & title)
  {
    if (title != m_title) {
      m_title = title;
      if (m_hwnd)
        updateTitle(m_fps);
    }
  }

  // Doplněk titulku za názvem (např. L"THEME C64"), prázdný = nic.
  void setStatus(const std::wstring & status)
  {
    if (status != m_status) {
      m_status = status;
      if (m_hwnd)
        updateTitle(m_fps);
    }
  }

  // Funkce volaná v present() hned po převodu obrazu (paměť obrazu je
  // přečtená, do dalšího převodu je „zatemnění“): PAGE COPY B a D.
  void setBlankHook(void (* hook)()) { m_blankHook = hook; }

  // Přetažení souborů do okna: enableFileDrop() po create(), pollDroppedFile
  // vrací cesty přetažených souborů postupně (false = žádný další).
  void enableFileDrop();
  bool pollDroppedFile(std::wstring & path);

  // Vložení ze schránky: po enablePaste() Shift+Insert nejde emulátoru jako
  // klávesa, jen nastaví požadavek; pollPaste vrátí true jednou za stisk
  // (text schránky si vezme volající, např. Win32Console::pasteClipboard).
  void enablePaste() { m_pasteEnabled = true; }
  bool pollPaste();

  // Myš: klik levým tlačítkem v souřadnicích výstupu obrazu (bod výstupu
  // režimu i s borderem, 0..outWidth-1). Kliky mimo obraz se zahodí.
  bool pollClick(int & x, int & y);

  // Myš se stavem (MMBasic): po enableMouse() vrací pollMouse postupně změny
  // polohy, tlačítek a kolečka. Souřadnice jako u pollClick, ale i mimo obraz
  // (při tažení ven z okna), pohyby se stejnými tlačítky se slučují.
  struct MouseEvent {
    int x, y;
    uint8_t buttons;   // bit 0 levé, 1 pravé, 2 prostřední
    int wheel;         // zuby kolečka od minulé události, + = od sebe
  };
  void enableMouse() { m_mouseEnabled = true; }
  bool pollMouse(MouseEvent & event);

  bool processEvents() override;
  void present() override;
  bool pollKey(KeyEvent & event) override;

private:
  static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
  LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

  void pushMouse(UINT msg, WPARAM wParam, LPARAM lParam);

  void setupBitmap();
  void rebuildLut();
  void convert();
  void paint(HDC dc);
  void scaleSmooth(int dw, int dh);
  void updateTitle(double fps);
  void updateFps();
  void waitForNextFrame();
  int64_t now() const;

  void pushKey(uint8_t code, bool pressed, uint8_t colour = 0);
  void releaseAllKeys();
  static uint8_t specialKey(WPARAM vk, bool shift);
  static uint8_t translateKey(WPARAM vk, LPARAM lParam);
  void dropTranslatedChar();

  // Hook klávesnice: Alt + písmeno (grafika PETASCII) zachytí dřív než
  // globální zkratky jiných programů (např. Ctrl+Alt+A = pravý Alt + A),
  // jen když má okno fokus. Běží ve vlastním vlákně.
  enum {
    WmGraphicKeyDown = WM_APP + 1,  // wParam = scan kód, lParam = kód PETASCII
    WmGraphicKeyUp   = WM_APP + 2,  // wParam = scan kód
    WmColourKey      = WM_APP + 3,  // lParam = KeyColourAction
  };
  void startKeyboardHook();
  void stopKeyboardHook();
  static DWORD WINAPI keyboardHookThread(LPVOID param);
  static LRESULT CALLBACK lowLevelKeyboard(int code, WPARAM wParam, LPARAM lParam);

  Video &               m_video;
  HWND                  m_hwnd;
  bool                  m_quit;
  std::wstring          m_title;
  std::wstring          m_status;     // doplněk titulku (např. "THEME C64")
  uint32_t              m_titleMode;  // režim zobrazený v titulku (Video::modeVersion)
  uint32_t              m_frame;      // číslo snímku (blikání kurzoru)
  void               (* m_blankHook)(); // po převodu obrazu (setBlankHook), nebo nullptr
  std::vector<std::wstring> m_droppedFiles; // přetažené soubory (pollDroppedFile)
  bool                  m_pasteEnabled = false;   // enablePaste
  bool                  m_pasteRequested = false; // Shift+Insert (pollPaste)
  std::vector<POINT>    m_clicks;     // kliky myší (pollClick)
  bool                  m_mouseEnabled = false;   // enableMouse
  std::vector<MouseEvent> m_mouse;    // události myši (pollMouse)

  // převod obrazu
  int                   m_outWidth;   // rozměry aktuálního výstupu režimu
  int                   m_outHeight;
  uint32_t              m_lut[Video::PaletteSize]; // index -> 0x00RRGGBB
  bool                  m_lutValid;
  uint32_t              m_paletteVersion;
  std::vector<uint8_t>  m_line;       // jeden řádek v indexech palety
  std::vector<uint32_t> m_rgb;        // poslední převedený snímek
  BITMAPINFO            m_bmi;

  // ostré vyhlazení (necelý poměr), viz ScaleTap
  std::vector<ScaleTap> m_tapsX;
  std::vector<ScaleTap> m_tapsY;
  int                   m_scaleSrcW, m_scaleSrcH, m_scaleDstW, m_scaleDstH;
  std::vector<uint32_t> m_rows;       // zdrojové řádky po vodorovném škálování
  std::vector<uint32_t> m_scaled;     // výsledný obraz pro okno
  BITMAPINFO            m_scaledBmi;

  // časování
  bool                  m_timerPeriodSet;
  int64_t               m_ticksPerSecond;
  int64_t               m_frameTicks;
  int64_t               m_nextFrame;
  int64_t               m_fpsStart;
  int                   m_fpsFrames;
  double                m_fps;

  // klávesnice
  enum { KeyQueueSize = 256 };
  KeyEvent              m_keys[KeyQueueSize];
  int                   m_keyHead;
  int                   m_keyTail;
  uint8_t               m_vkCode[256];  // virtuální klávesa -> kód, který vytvořila (pro uvolnění)
  uint8_t               m_scanCode[256]; // scan kód -> grafický znak, který vytvořil (Alt + klávesa)
  HANDLE                m_hookThread;
  DWORD                 m_hookThreadId;
};

} // namespace acr
