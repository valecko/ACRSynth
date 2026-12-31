#include "platform/win32/Win32Display.h"

#include <mmsystem.h>
#include <shellapi.h>
#include <math.h>
#include <stdio.h>

#pragma comment(lib, "winmm.lib") // timeBeginPeriod
#pragma comment(lib, "shell32.lib") // DragAcceptFiles, DragQueryFileW

namespace acr {

static const wchar_t * const WindowClassName = L"ACRCompMonitor";

Win32Display::Win32Display(Video & video)
  : m_video(video), m_hwnd(nullptr), m_quit(false), m_titleMode(0), m_frame(0), m_blankHook(nullptr),
    m_outWidth(0), m_outHeight(0), m_lutValid(false), m_paletteVersion(0),
    m_scaleSrcW(0), m_scaleSrcH(0), m_scaleDstW(0), m_scaleDstH(0),
    m_timerPeriodSet(false), m_ticksPerSecond(0), m_frameTicks(0),
    m_nextFrame(0), m_fpsStart(0), m_fpsFrames(0), m_fps(0.0),
    m_keyHead(0), m_keyTail(0), m_hookThread(nullptr), m_hookThreadId(0)
{
  memset(m_lut, 0, sizeof(m_lut));
  memset(m_keys, 0, sizeof(m_keys));
  memset(m_vkCode, 0, sizeof(m_vkCode));
  memset(m_scanCode, 0, sizeof(m_scanCode));
  memset(&m_scaledBmi, 0, sizeof(m_scaledBmi));
  setupBitmap();

  LARGE_INTEGER freq;
  QueryPerformanceFrequency(&freq);
  m_ticksPerSecond = freq.QuadPart;
}

Win32Display::~Win32Display()
{
  stopKeyboardHook();
  if (m_hwnd)
    DestroyWindow(m_hwnd);
  if (m_timerPeriodSet)
    timeEndPeriod(1);
}

// Připraví bitmapu podle výstupu aktuálního režimu.
void Win32Display::setupBitmap()
{
  m_outWidth = m_video.outputWidth();
  m_outHeight = m_video.outputHeight();
  m_line.assign((size_t) m_outWidth, 0);
  m_rgb.assign((size_t) m_outWidth * m_outHeight, 0);
  m_lutValid = false;

  memset(&m_bmi, 0, sizeof(m_bmi));
  m_bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
  m_bmi.bmiHeader.biWidth       = m_outWidth;
  m_bmi.bmiHeader.biHeight      = -m_outHeight; // záporná výška = řádky shora dolů
  m_bmi.bmiHeader.biPlanes      = 1;
  m_bmi.bmiHeader.biBitCount    = 32;
  m_bmi.bmiHeader.biCompression = BI_RGB;
}

bool Win32Display::create(const wchar_t * title, double refreshHz)
{
  HINSTANCE instance = GetModuleHandleW(nullptr);

  // Okno si škálujeme samo; bez tohoto by ho Windows při zvětšení
  // písma (125 %, 150 %...) rozmazaly.
  SetProcessDPIAware();

  WNDCLASSEXW wc = {};
  wc.cbSize        = sizeof(wc);
  wc.style         = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc   = &Win32Display::wndProc;
  wc.hInstance     = instance;
  wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon         = LoadIcon(nullptr, IDI_APPLICATION);
  wc.hbrBackground = nullptr; // pozadí kreslíme sami (bez blikání)
  wc.lpszClassName = WindowClassName;
  if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    return false;

  // největší z 1x, 1,5x ... 3x 800x600, který se i s rámem vejde na pracovní plochu
  const DWORD style = WS_OVERLAPPEDWINDOW;
  RECT work;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  RECT frame = { 0, 0, 0, 0 };
  AdjustWindowRect(&frame, style, FALSE);
  const int availW = (work.right - work.left) - (frame.right - frame.left);
  const int availH = (work.bottom - work.top) - (frame.bottom - frame.top);
  int halves = 6; // měřítko v polovinách: 6 = 3x
  while (halves > 2 && (MonitorWidth * halves / 2 > availW || MonitorHeight * halves / 2 > availH))
    --halves;
  RECT r = { 0, 0, MonitorWidth * halves / 2, MonitorHeight * halves / 2 };
  AdjustWindowRect(&r, style, FALSE);

  m_title = title;
  m_hwnd = CreateWindowExW(0, WindowClassName, title, style,
                           CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                           nullptr, nullptr, instance, this);
  if (!m_hwnd)
    return false;

  ShowWindow(m_hwnd, SW_SHOW);
  UpdateWindow(m_hwnd);
  startKeyboardHook();

  // přesnější Sleep() pro časování snímků
  m_timerPeriodSet = (timeBeginPeriod(1) == TIMERR_NOERROR);
  m_frameTicks = (int64_t) (m_ticksPerSecond / refreshHz);
  m_nextFrame = 0;
  return true;
}

bool Win32Display::processEvents()
{
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    if (msg.message == WM_QUIT)
      m_quit = true;
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  return !m_quit;
}

void Win32Display::present()
{
  if (!m_hwnd)
    return;

  if (m_outWidth != m_video.outputWidth() || m_outHeight != m_video.outputHeight())
    setupBitmap(); // jiný režim
  if (!m_lutValid || m_paletteVersion != m_video.paletteVersion())
    rebuildLut();
  convert();
  ++m_frame;
  if (m_blankHook)
    m_blankHook();   // obraz přečtený: PAGE COPY B/D

  HDC dc = GetDC(m_hwnd);
  paint(dc);
  ReleaseDC(m_hwnd, dc);

  updateFps();
  waitForNextFrame();
}

void Win32Display::rebuildLut()
{
  for (int i = 0; i < Video::PaletteSize; ++i) {
    const Rgb c = m_video.paletteColor((uint8_t) i);
    m_lut[i] = ((uint32_t) c.r << 16) | ((uint32_t) c.g << 8) | c.b;
  }
  m_paletteVersion = m_video.paletteVersion();
  m_lutValid = true;
}

void Win32Display::convert()
{
  uint32_t * dst = m_rgb.data();
  uint8_t * line = m_line.data();
  for (int y = 0; y < m_outHeight; ++y) {
    m_video.renderLine(y, line, m_frame);
    for (int x = 0; x < m_outWidth; ++x)
      *dst++ = m_lut[line[x]];
  }
}

void Win32Display::paint(HDC dc)
{
  RECT client;
  GetClientRect(m_hwnd, &client);
  const int cw = client.right;
  const int ch = client.bottom;
  if (cw <= 0 || ch <= 0 || m_outWidth <= 0)
    return;

  // plocha monitoru: největší obdélník 4:3, který se do okna vejde
  int dw, dh;
  if (cw * 3 <= ch * 4) {
    dw = cw;
    dh = cw * 3 / 4;
  } else {
    dw = ch * 4 / 3;
    dh = ch;
  }
  const int dx = (cw - dw) / 2;
  const int dy = (ch - dh) / 2;

  // černé okraje kolem obrazu
  HBRUSH black = (HBRUSH) GetStockObject(BLACK_BRUSH);
  RECT top    = { 0, 0, cw, dy };
  RECT bottom = { 0, dy + dh, cw, ch };
  RECT left   = { 0, dy, dx, dy + dh };
  RECT right  = { dx + dw, dy, cw, dy + dh };
  FillRect(dc, &top, black);
  FillRect(dc, &bottom, black);
  FillRect(dc, &left, black);
  FillRect(dc, &right, black);

  const bool exact = dw % m_outWidth == 0 && dh % m_outHeight == 0;
  if (exact || dw < m_outWidth || dh < m_outHeight) {
    // celý násobek: nejbližší soused, pixely ostré (zmenšení jen nouzově)
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, dx, dy, dw, dh, 0, 0, m_outWidth, m_outHeight, m_rgb.data(), &m_bmi,
                  DIB_RGB_COLORS, SRCCOPY);
  } else {
    scaleSmooth(dw, dh);
    SetDIBitsToDevice(dc, dx, dy, dw, dh, 0, 0, 0, dh, m_scaled.data(), &m_scaledBmi, DIB_RGB_COLORS);
  }
}

// Váhy pro jednu osu (src -> dst pixelů, dst >= src). Výstupní pixel i
// pokrývá úsek zdroje <i*src/dst, (i+1)*src/dst); leží buď celý v jednom
// zdrojovém pixelu (váha 256), nebo zasahuje i do následujícího.
static void buildTaps(std::vector<Win32Display::ScaleTap> & taps, int src, int dst)
{
  taps.resize((size_t) dst);
  for (int i = 0; i < dst; ++i) {
    const int64_t a = (int64_t) i * src, b = (int64_t) (i + 1) * src; // v jednotkách 1/dst pixelu
    const int j = (int) (a / dst);
    const int64_t edge = (int64_t) (j + 1) * dst;
    taps[i].index = (uint16_t) j;
    taps[i].weight = (uint16_t) (b > edge ? (edge - a) * 256 / (b - a) : 256);
  }
}

// a * w/256 + b * (256-w)/256 po složkách (0x00RRGGBB)
static inline uint32_t blend(uint32_t a, uint32_t b, uint32_t w)
{
  const uint32_t iw = 256 - w;
  const uint32_t rb = (((a & 0xFF00FF) * w + (b & 0xFF00FF) * iw) >> 8) & 0xFF00FF;
  const uint32_t g  = (((a & 0x00FF00) * w + (b & 0x00FF00) * iw) >> 8) & 0x00FF00;
  return rb | g;
}

void Win32Display::scaleSmooth(int dw, int dh)
{
  const int sw = m_outWidth, sh = m_outHeight;
  if (sw != m_scaleSrcW || sh != m_scaleSrcH || dw != m_scaleDstW || dh != m_scaleDstH) {
    buildTaps(m_tapsX, sw, dw);
    buildTaps(m_tapsY, sh, dh);
    m_rows.assign((size_t) sh * dw, 0);
    m_scaled.assign((size_t) dw * dh, 0);
    m_scaledBmi = m_bmi;
    m_scaledBmi.bmiHeader.biWidth = dw;
    m_scaledBmi.bmiHeader.biHeight = -dh;
    m_scaleSrcW = sw;
    m_scaleSrcH = sh;
    m_scaleDstW = dw;
    m_scaleDstH = dh;
  }

  // vodorovně: každý zdrojový řádek na šířku dw
  const ScaleTap * tx = m_tapsX.data();
  for (int y = 0; y < sh; ++y) {
    const uint32_t * src = m_rgb.data() + (size_t) y * sw;
    uint32_t * dst = m_rows.data() + (size_t) y * dw;
    for (int x = 0; x < dw; ++x) {
      const ScaleTap t = tx[x];
      dst[x] = t.weight == 256 ? src[t.index] : blend(src[t.index], src[t.index + 1], t.weight);
    }
  }

  // svisle: z jednoho nebo dvou řádků
  for (int y = 0; y < dh; ++y) {
    const ScaleTap t = m_tapsY[y];
    const uint32_t * r0 = m_rows.data() + (size_t) t.index * dw;
    uint32_t * dst = m_scaled.data() + (size_t) y * dw;
    if (t.weight == 256) {
      memcpy(dst, r0, (size_t) dw * sizeof(uint32_t));
    } else {
      const uint32_t * r1 = r0 + dw;
      for (int x = 0; x < dw; ++x)
        dst[x] = blend(r0[x], r1[x], t.weight);
    }
  }
}

void Win32Display::updateTitle(double fps)
{
  wchar_t modeName[64];
  if (!MultiByteToWideChar(CP_UTF8, 0, m_video.mode().name, -1, modeName, 64))
    modeName[0] = 0;
  const VideoMode & mode = m_video.mode();
  if (!findVideoMode(mode.number))   // okno stroje: rozměr není ve jméně režimu
    swprintf_s(modeName, L"%dx%d, %d colours", mode.width, mode.height, videoModeColours(mode));
  wchar_t text[256];
  const std::wstring title = m_status.empty() ? m_title : m_title + L" – " + m_status;
  if (fps > 0.0)
    swprintf_s(text, L"%s – %s – %.1f fps", title.c_str(), modeName, fps);
  else
    swprintf_s(text, L"%s – %s", title.c_str(), modeName);
  SetWindowTextW(m_hwnd, text);
  m_titleMode = m_video.modeVersion();
}

void Win32Display::updateFps()
{
  const int64_t t = now();
  ++m_fpsFrames;
  if (m_fpsStart == 0) {
    m_fpsStart = t;
    m_fpsFrames = 0;
  } else if (t - m_fpsStart >= m_ticksPerSecond) {
    m_fps = m_fpsFrames * (double) m_ticksPerSecond / (double) (t - m_fpsStart);
    m_fpsStart = t;
    m_fpsFrames = 0;
    updateTitle(m_fps);
  }
  if (m_titleMode != m_video.modeVersion())
    updateTitle(m_fps);
}

void Win32Display::waitForNextFrame()
{
  int64_t t = now();
  // první snímek nebo velké zpoždění (např. tažení okna myší): nedoháníme, jen navážeme
  if (m_nextFrame == 0 || t - m_nextFrame > 4 * m_frameTicks)
    m_nextFrame = t;
  m_nextFrame += m_frameTicks;

  for (;;) {
    t = now();
    const int64_t remaining = m_nextFrame - t;
    if (remaining <= 0)
      break;
    const int64_t ms = remaining * 1000 / m_ticksPerSecond;
    Sleep(ms > 1 ? (DWORD) (ms - 1) : 0); // poslední milisekundu dočkáme aktivně
  }
}

int64_t Win32Display::now() const
{
  LARGE_INTEGER t;
  QueryPerformanceCounter(&t);
  return t.QuadPart;
}

// --- Klávesnice ---------------------------------------------------------------

bool Win32Display::pollKey(KeyEvent & event)
{
  if (m_keyTail == m_keyHead)
    return false;
  event = m_keys[m_keyTail];
  m_keyTail = (m_keyTail + 1) % KeyQueueSize;
  return true;
}

void Win32Display::pushKey(uint8_t code, bool pressed, uint8_t colour)
{
  const int next = (m_keyHead + 1) % KeyQueueSize;
  if (next == m_keyTail)
    return; // fronta je plná, událost zahodíme
  m_keys[m_keyHead].code = code;
  m_keys[m_keyHead].pressed = pressed;
  m_keys[m_keyHead].colour = colour;
  m_keyHead = next;
}

// Při ztrátě fokusu by uvolnění kláves nedorazilo – uvolníme je sami.
void Win32Display::releaseAllKeys()
{
  for (int i = 0; i < 256; ++i) {
    if (m_vkCode[i]) {
      pushKey(m_vkCode[i], false);
      m_vkCode[i] = 0;
    }
    if (m_scanCode[i]) {
      pushKey(m_scanCode[i], false);
      m_scanCode[i] = 0;
    }
  }
}

// --- US rozložení ----------------------------------------------------------------
//
// Znaky se neberou z WM_CHAR (ty jsou podle rozložení nastaveného ve Windows,
// např. českého), ale z polohy klávesy (scan kód, sada 1) podle anglického
// US rozložení. Tabulky pro scan kódy 0x00..0x39: bez Shiftu a se Shiftem.
static const char kUsNormal[] = "\0\x1B" "1234567890-=" "\b\t" "qwertyuiop[]" "\r\0"
                                "asdfghjkl;'`" "\0\\" "zxcvbnm,./" "\0*\0 ";
static const char kUsShifted[] = "\0\x1B" "!@#$%^&*()_+" "\b\t" "QWERTYUIOP{}" "\r\0"
                                 "ASDFGHJKL:\"~" "\0|" "ZXCVBNM<>?" "\0*\0 ";

// Znak US rozložení pro scan kód (bez Shiftu), nebo 0.
static char usKey(unsigned scan, bool extended)
{
  if (extended || scan >= sizeof(kUsNormal) - 1)
    return 0;
  return kUsNormal[scan];
}

// Ctrl skutečně stisknutý? Pravý Alt na rozloženích s AltGr (české) posílá
// Windows i s falešným levým Ctrl - ten se nepočítá.
static bool ctrlDown(bool async)
{
  SHORT (WINAPI * state)(int) = async ? &GetAsyncKeyState : &GetKeyState;
  const bool left  = (state(VK_LCONTROL) & 0x8000) != 0;
  const bool right = (state(VK_RCONTROL) & 0x8000) != 0;
  const bool altGr = (state(VK_RMENU) & 0x8000) != 0;
  return right || (left && !altGr);
}

// Znak pro stisk klávesy (US rozložení), nebo 0.
uint8_t Win32Display::translateKey(WPARAM vk, LPARAM lParam)
{
  const unsigned scan = (unsigned) ((lParam >> 16) & 0xFF);
  const bool extended = (lParam & (1 << 24)) != 0;
  const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  const bool capsLock = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
  const bool ctrl = ctrlDown(false);
  if ((GetKeyState(VK_MENU) & 0x8000) && !ctrl)
    return 0; // Alt + klávesa: grafika a barvy řeší hook, zbytek Windows (Alt+F4)

  // numerická klávesnice se zapnutým Num Lock
  if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
    return (uint8_t) ('0' + (vk - VK_NUMPAD0));
  switch (vk) {
    case VK_DECIMAL:  return '.';
    case VK_ADD:      return '+';
    case VK_SUBTRACT: return '-';
    case VK_MULTIPLY: return '*';
    case VK_DIVIDE:   return '/';
  }
  if (extended)
    return scan == 0x1C ? (uint8_t) KeyEnter : 0; // Enter na numerické klávesnici

  if (scan >= sizeof(kUsNormal) - 1)
    return 0;
  const char base = kUsNormal[scan];
  if (!base)
    return 0;
  if (ctrl) { // Ctrl + písmeno = 1..26 (Ctrl+C přerušení), Ctrl jinak nic
    if (base >= 'a' && base <= 'z')
      return (uint8_t) (base - 'a' + 1);
    return (base == '\b' || base == '\t' || base == '\r' || base == 0x1B) ? (uint8_t) base : 0;
  }
  const bool letter = base >= 'a' && base <= 'z';
  return (uint8_t) ((shift != (letter && capsLock)) ? kUsShifted[scan] : base);
}

// Alt + klávesa: grafika PETASCII (graphic) nebo barva (colour). Levý Alt =
// klávesa C=, pravý Alt = Shift C64 (u barev BRIGHT). Vrací false, když
// klávesa nic takového nedělá.
static bool altKeyAction(unsigned scan, bool extended, bool leftAlt, bool rightAlt, bool ctrl,
                         uint8_t & graphic, uint8_t & colour)
{
  graphic = colour = 0;
  if (!(rightAlt || (leftAlt && !ctrl)))
    return false;
  const char key = usKey(scan, extended);
  if (key >= '0' && key <= '9') {
    const int digit = key - '0';
    if (digit <= 7)
      colour = (uint8_t) (KeyColourInk + digit + (rightAlt ? 8 : 0));
    else
      colour = (uint8_t) (digit == 9 ? KeyColourReverseOn : KeyColourReverseOff);
    return true;
  }
  graphic = key ? petsciiKey(key, rightAlt) : 0;
  return graphic != 0;
}

uint8_t Win32Display::specialKey(WPARAM vk, bool shift)
{
  if (vk >= VK_F1 && vk <= VK_F12)
    return (uint8_t) ((shift ? KeyShiftF1 : KeyF1) + (vk - VK_F1));
  switch (vk) {
    case VK_UP:     return KeyUp;
    case VK_DOWN:   return KeyDown;
    case VK_LEFT:   return KeyLeft;
    case VK_RIGHT:  return KeyRight;
    case VK_INSERT: return KeyInsert;
    case VK_DELETE: return KeyDelete;
    case VK_HOME:   return KeyHome;
    case VK_END:    return KeyEnd;
    case VK_PRIOR:  return KeyPageUp;
    case VK_NEXT:   return KeyPageDown;
  }
  return 0;
}

// --- Hook klávesnice (grafika PETASCII před globálními zkratkami) ----------------
//
// Globální zkratky jiných programů (RegisterHotKey, např. Ctrl+Alt+A) zpracují
// Windows dřív, než stisk dorazí do okna. Nízkoúrovňový hook (WH_KEYBOARD_LL)
// je volaný ještě před nimi: když má okno fokus a je stisknutý Alt, stisk
// písmena zachytí, pošle oknu jako grafický znak a dál ho nepustí. Ostatní
// klávesy nechává být.
//
// Hook běží ve vlastním vlákně, které nedělá nic jiného než čeká na zprávy:
// Windows hook, který neodpoví včas (výchozí limit je pár set ms), potichu
// odpojí a hlavní vlákno někdy čeká déle (soft reset, konec programu).

static HWND volatile s_hookWindow = nullptr;   // okno, kterému hook posílá znaky
static bool          s_hookSwallowed[256];     // scan kódy, jejichž stisk hook zachytil

LRESULT CALLBACK Win32Display::lowLevelKeyboard(int code, WPARAM wParam, LPARAM lParam)
{
  const HWND hwnd = s_hookWindow;
  if (code == HC_ACTION && hwnd) {
    const KBDLLHOOKSTRUCT * k = (const KBDLLHOOKSTRUCT *) lParam;
    const unsigned scan = k->scanCode & 0xFF;
    const bool extended = (k->flags & LLKHF_EXTENDED) != 0;
    const bool down = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
    if (down && GetForegroundWindow() == hwnd) {
      // stav Altu a Ctrl: GetKeyState tady neplatí (jiné vlákno), GetAsyncKeyState ano
      const bool rightAlt = (GetAsyncKeyState(VK_RMENU) & 0x8000) != 0;
      const bool leftAlt  = (GetAsyncKeyState(VK_LMENU) & 0x8000) != 0;
      uint8_t graphic, colour;
      if (altKeyAction(scan, extended, leftAlt, rightAlt, ctrlDown(true), graphic, colour)) {
        s_hookSwallowed[scan] = true;
        if (graphic)
          PostMessageW(hwnd, WmGraphicKeyDown, (WPARAM) scan, (LPARAM) graphic);
        else
          PostMessageW(hwnd, WmColourKey, 0, (LPARAM) colour);
        return 1; // dál nepustit (ani do globálních zkratek a mrtvých kláves)
      }
    } else if (!down && s_hookSwallowed[scan]) {
      s_hookSwallowed[scan] = false;
      PostMessageW(hwnd, WmGraphicKeyUp, (WPARAM) scan, 0);
      return 1;
    }
  }
  return CallNextHookEx(nullptr, code, wParam, lParam);
}

struct HookThreadStart {
  HANDLE ready;
};

DWORD WINAPI Win32Display::keyboardHookThread(LPVOID param)
{
  HookThreadStart * start = (HookThreadStart *) param;
  MSG msg;
  PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE); // fronta zpráv pro WM_QUIT
  HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL, &Win32Display::lowLevelKeyboard,
                                 GetModuleHandleW(nullptr), 0);
  SetEvent(start->ready);
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (hook)
    UnhookWindowsHookEx(hook);
  return 0;
}

void Win32Display::startKeyboardHook()
{
  if (m_hookThread || !m_hwnd)
    return;
  memset(s_hookSwallowed, 0, sizeof(s_hookSwallowed));
  s_hookWindow = m_hwnd;
  HookThreadStart start;
  start.ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  m_hookThread = CreateThread(nullptr, 0, &Win32Display::keyboardHookThread, &start, 0, &m_hookThreadId);
  if (m_hookThread)
    WaitForSingleObject(start.ready, 2000); // start žije na zásobníku, počkat
  CloseHandle(start.ready);
}

void Win32Display::stopKeyboardHook()
{
  s_hookWindow = nullptr;
  if (!m_hookThread)
    return;
  PostThreadMessageW(m_hookThreadId, WM_QUIT, 0, 0);
  WaitForSingleObject(m_hookThread, 1000);
  CloseHandle(m_hookThread);
  m_hookThread = nullptr;
  m_hookThreadId = 0;
}

// Zahodí znak, který TranslateMessage k právě zpracovávanému stisku už
// zařadil do fronty (WM_CHAR, u Altu WM_SYSCHAR, případně mrtvá klávesa).
// Když kombinace žádný znak nedává, ve frontě nic není a nic se nezahodí.
void Win32Display::dropTranslatedChar()
{
  MSG m;
  PeekMessageW(&m, m_hwnd, WM_CHAR, WM_DEADCHAR, PM_REMOVE);
  PeekMessageW(&m, m_hwnd, WM_SYSCHAR, WM_SYSDEADCHAR, PM_REMOVE);
}

// --- Zprávy okna -----------------------------------------------------------------

LRESULT CALLBACK Win32Display::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
  if (msg == WM_NCCREATE) {
    CREATESTRUCTW * cs = (CREATESTRUCTW *) lParam;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR) cs->lpCreateParams);
  }
  Win32Display * self = (Win32Display *) GetWindowLongPtrW(hwnd, GWLP_USERDATA);
  if (self && self->m_hwnd == hwnd)
    return self->handleMessage(msg, wParam, lParam);
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT Win32Display::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam)
{
  if (m_mouseEnabled)
    pushMouse(msg, wParam, lParam);

  switch (msg) {
    case WM_ERASEBKGND:
      return 1; // celou plochu překreslí WM_PAINT

    case WM_PAINT: {
      // obnova okna (zakrytí, změna velikosti) z posledního snímku
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(m_hwnd, &ps);
      paint(dc);
      EndPaint(m_hwnd, &ps);
      return 0;
    }

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
      const unsigned scan = (unsigned) ((lParam >> 16) & 0xFF);
      const bool extended = (lParam & (1 << 24)) != 0;
      uint8_t graphic, colour; // Alt + klávesa, když hook neběží
      if (altKeyAction(scan, extended, (GetKeyState(VK_LMENU) & 0x8000) != 0,
                       (GetKeyState(VK_RMENU) & 0x8000) != 0, ctrlDown(false), graphic, colour)) {
        if (graphic) {
          pushKey(graphic, true);
          m_scanCode[scan] = graphic;
        } else {
          pushKey(0, true, colour);
        }
        dropTranslatedChar();
        return 0;
      }
      if (m_pasteEnabled && wParam == VK_INSERT && (GetKeyState(VK_SHIFT) & 0x8000) &&
          !ctrlDown(false)) {   // Shift+Insert = vložit ze schránky (enablePaste)
        if ((lParam & (1 << 30)) == 0)   // jen první stisk, ne opakování
          m_pasteRequested = true;
        dropTranslatedChar();
        return 0;
      }
      const uint8_t special = specialKey(wParam, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
      if (special) {
        pushKey(special, true);
        m_vkCode[wParam & 0xFF] = special;
        dropTranslatedChar();
        return 0; // F10 jinak aktivuje systémové menu
      }
      const uint8_t ch = translateKey(wParam, lParam);
      if (ch) {   // znak podle US rozložení, WM_CHAR z rozložení Windows zahodit
        pushKey(ch, true);
        m_vkCode[wParam & 0xFF] = ch;
        dropTranslatedChar();
        return 0;
      }
      break;      // Alt+F4, Alt+mezerník... zpracují Windows
    }

    case WM_CHAR:
      // Znaky bereme z WM_KEYDOWN (US rozložení). WM_CHAR z klávesnice má
      // v lParam vždy počet opakování >= 1; lParam = 0 znamená text poslaný
      // jiným programem (automatizace, testy) - ten se přijme jako znak.
      if (lParam == 0 && wParam < 256) {
        pushKey((uint8_t) wParam, true);
        pushKey((uint8_t) wParam, false);
      }
      return 0;

    case WM_DEADCHAR:
      return 0;

    case WmColourKey: // od hooku klávesnice: Alt + číslice = barva
      pushKey(0, true, (uint8_t) lParam);
      return 0;

    case WM_KEYUP:
    case WM_SYSKEYUP: {
      if (m_vkCode[wParam & 0xFF]) {
        pushKey(m_vkCode[wParam & 0xFF], false);
        m_vkCode[wParam & 0xFF] = 0;
      }
      const unsigned scan = (unsigned) ((lParam >> 16) & 0xFF);
      if (m_scanCode[scan]) {
        pushKey(m_scanCode[scan], false);
        m_scanCode[scan] = 0;
      }
      break;
    }

    case WmGraphicKeyDown: // od hooku klávesnice: Alt + klávesa = grafika PETASCII
      pushKey((uint8_t) lParam, true);
      m_scanCode[wParam & 0xFF] = (uint8_t) lParam;
      return 0;

    case WmGraphicKeyUp:   // wParam = scan kód
      if (m_scanCode[wParam & 0xFF]) {
        pushKey(m_scanCode[wParam & 0xFF], false);
        m_scanCode[wParam & 0xFF] = 0;
      }
      return 0;

    case WM_DROPFILES: {
      HDROP drop = (HDROP) wParam;
      const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
      for (UINT i = 0; i < count; ++i) {
        const UINT len = DragQueryFileW(drop, i, nullptr, 0);
        std::vector<wchar_t> path(len + 1, 0);
        DragQueryFileW(drop, i, path.data(), len + 1);
        m_droppedFiles.push_back(std::wstring(path.data()));
      }
      DragFinish(drop);
      return 0;
    }

    case WM_LBUTTONDOWN: {
      // stejná plocha 4:3 jako v paint()
      RECT client;
      GetClientRect(m_hwnd, &client);
      const int cw = client.right, ch = client.bottom;
      if (cw <= 0 || ch <= 0 || m_outWidth <= 0)
        return 0;
      const int dw = cw * 3 <= ch * 4 ? cw : ch * 4 / 3;
      const int dh = cw * 3 <= ch * 4 ? cw * 3 / 4 : ch;
      const int mx = (short) LOWORD(lParam) - (cw - dw) / 2;
      const int my = (short) HIWORD(lParam) - (ch - dh) / 2;
      if (mx >= 0 && my >= 0 && mx < dw && my < dh && m_clicks.size() < 64) {
        POINT p = { mx * m_outWidth / dw, my * m_outHeight / dh };
        m_clicks.push_back(p);
      }
      return 0;
    }

    case WM_KILLFOCUS:
      releaseAllKeys();
      break;

    case WM_SYSCOMMAND:
      // Samotný Alt (i puštěný po Alt+písmeno = grafika PETASCII) nebo F10 by
      // přepnul okno do režimu menu a další stisk klávesy by se ztratil.
      // Alt+mezerník (systémové menu, lParam = ' ') zůstává.
      if ((wParam & 0xFFF0) == SC_KEYMENU && lParam == 0)
        return 0;
      break;

    case WM_CLOSE:
      DestroyWindow(m_hwnd);
      return 0;

    case WM_DESTROY:
      s_hookWindow = nullptr;
      m_hwnd = nullptr;
      // konec hlásí jen m_quit: WM_QUIT by zůstal ve frontě vlákna a ukončil
      // i další okno (ACRAll: menu -> emulátor -> menu v jednom procesu)
      m_quit = true;
      return 0;
  }
  return DefWindowProcW(m_hwnd, msg, wParam, lParam);
}

void Win32Display::enableFileDrop()
{
  if (m_hwnd)
    DragAcceptFiles(m_hwnd, TRUE);
}

bool Win32Display::pollDroppedFile(std::wstring & path)
{
  if (m_droppedFiles.empty())
    return false;
  path = m_droppedFiles.front();
  m_droppedFiles.erase(m_droppedFiles.begin());
  return true;
}

void Win32Display::pushMouse(UINT msg, WPARAM wParam, LPARAM lParam)
{
  switch (msg) {
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_LBUTTONUP:
    case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: case WM_RBUTTONUP:
    case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: case WM_MBUTTONUP:
    case WM_MOUSEWHEEL:
      break;
    case WM_CAPTURECHANGED:   // zachycení převzalo jiné okno: tlačítka pustit
      if ((HWND) lParam != m_hwnd && !m_mouse.empty() && m_mouse.back().buttons) {
        MouseEvent e = m_mouse.back();
        e.buttons = 0;
        e.wheel = 0;
        m_mouse.push_back(e);
      }
      return;
    default:
      return;
  }

  RECT client;
  GetClientRect(m_hwnd, &client);
  const int cw = client.right, ch = client.bottom;
  if (cw <= 0 || ch <= 0 || m_outWidth <= 0)
    return;
  POINT p = { (short) LOWORD(lParam), (short) HIWORD(lParam) };
  if (msg == WM_MOUSEWHEEL)
    ScreenToClient(m_hwnd, &p);   // kolečko má souřadnice obrazovky

  // stejná plocha 4:3 jako v paint(); mimo ni záporné nebo za okrajem
  const int dw = cw * 3 <= ch * 4 ? cw : ch * 4 / 3;
  const int dh = cw * 3 <= ch * 4 ? cw * 3 / 4 : ch;
  MouseEvent e;
  e.x = (int) floor((double) (p.x - (cw - dw) / 2) * m_outWidth / dw);
  e.y = (int) floor((double) (p.y - (ch - dh) / 2) * m_outHeight / dh);
  const WORD keys = LOWORD(wParam);
  e.buttons = (uint8_t) ((keys & MK_LBUTTON ? 1 : 0) | (keys & MK_RBUTTON ? 2 : 0) | (keys & MK_MBUTTON ? 4 : 0));
  e.wheel = msg == WM_MOUSEWHEEL ? (short) HIWORD(wParam) / WHEEL_DELTA : 0;

  // tažení i za okrajem okna
  if (e.buttons && GetCapture() != m_hwnd)
    SetCapture(m_hwnd);
  else if (!e.buttons && GetCapture() == m_hwnd)
    ReleaseCapture();

  if (msg == WM_MOUSEMOVE && !m_mouse.empty() && m_mouse.back().buttons == e.buttons && !m_mouse.back().wheel)
    m_mouse.back() = e;
  else if (m_mouse.size() < 256)
    m_mouse.push_back(e);
}

bool Win32Display::pollMouse(MouseEvent & event)
{
  if (m_mouse.empty())
    return false;
  event = m_mouse.front();
  m_mouse.erase(m_mouse.begin());
  return true;
}

bool Win32Display::pollClick(int & x, int & y)
{
  if (m_clicks.empty())
    return false;
  x = m_clicks.front().x;
  y = m_clicks.front().y;
  m_clicks.erase(m_clicks.begin());
  return true;
}

bool Win32Display::pollPaste()
{
  const bool r = m_pasteRequested;
  m_pasteRequested = false;
  return r;
}

} // namespace acr
