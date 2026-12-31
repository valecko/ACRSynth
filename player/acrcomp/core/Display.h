// =============================================================================
//  Display.h – rozhraní mezi emulátorem a výstupem obrazu
// =============================================================================
//  Implementace:
//    * platform/win32/Win32Display  – okno ve Windows (GDI)
//    * platform/fabgl/FabGLDisplay  – VGA výstup na ESP32 (FabGL)
//
//  Hlavní smyčka je na obou platformách stejná:
//
//      while (display.processEvents()) {
//        emulator.runFrame();   // zapisuje do Framebufferu
//        display.present();     // zobrazí a počká na další snímek
//      }
// =============================================================================
#pragma once

namespace acr {

class Display {
public:
  virtual ~Display() {}

  // Zpracuje události platformy. Vrací false, když má program skončit
  // (např. uživatel zavřel okno).
  virtual bool processEvents() = 0;

  // Zobrazí aktuální obsah framebufferu a počká na začátek dalšího snímku.
  // Tím udává tempo emulace (Windows: časovač, ESP32: snímková frekvence VGA).
  virtual void present() = 0;
};

} // namespace acr
