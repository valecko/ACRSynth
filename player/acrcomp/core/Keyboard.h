// =============================================================================
//  Keyboard.h – rozhraní klávesnice (přenositelné)
// =============================================================================
//  Kódy kláves: běžné znaky jsou ASCII (Ctrl+A..Z = 1..26), speciální klávesy
//  mají kódy 0x80..0x9F shodné s MMBasicem (Maximite/Micromite/CMM2), takže
//  je BASIC může použít přímo.
//
//  Znaky se berou vždy podle anglického (US) rozložení podle polohy klávesy,
//  bez ohledu na rozložení nastavené ve Windows.
//
//  Grafické znaky PETASCII (0xA0..0xFF) se píšou jako na Commodore 64, podle
//  polohy klávesy na jeho klávesnici:
//    * pravý Alt (= Shift na C64) + klávesa: znak z pravé strany klávesy,
//    * levý Alt (= klávesa C=) + klávesa: znak z levé strany klávesy.
//  Klávesy + - £ @ * ↑ C64 leží na PC na - = ` [ ] \ (viz petsciiKey).
//  Pozor: Shift+F1..F12 mají kódy 0xD1..0xDC, stejné jako pravý Alt + Q..Z.
// =============================================================================
#pragma once

#include <stdint.h>

namespace acr {

enum KeyCode {
  KeyBackspace = 8,
  KeyTab       = 9,
  KeyEnter     = 13,
  KeyEscape    = 27,
  KeyDelete    = 127,
  KeyUp        = 0x80,
  KeyDown      = 0x81,
  KeyLeft      = 0x82,
  KeyRight     = 0x83,
  KeyInsert    = 0x84,
  KeyHome      = 0x86,
  KeyEnd       = 0x87,
  KeyPageUp    = 0x88,
  KeyPageDown  = 0x89,
  KeyF1        = 0x91,  // F1..F12 = 0x91..0x9C
  KeyShiftF1   = 0xD1,  // Shift+F1..F12 = 0xD1..0xDC
};

// PETASCII: Shift + písmeno (A..Z) v režimu velkých písmen a grafiky C64.
inline uint8_t petsciiShiftLetter(char letter)
{
  return (uint8_t) (0xC1 + (letter - 'A'));
}

// PETASCII: klávesa C= + písmeno (A..Z), podle klávesnice C64.
inline uint8_t petsciiCommodoreLetter(char letter)
{
  static const uint8_t table[26] = {
    0xB0, 0xBF, 0xBC, 0xAC, 0xB1, 0xBB, 0xA5, 0xB4, 0xA2, 0xB5, 0xA1, 0xB6, 0xA7, // A..M
    0xAA, 0xB9, 0xAF, 0xAB, 0xB2, 0xAE, 0xA3, 0xB8, 0xBE, 0xB3, 0xBD, 0xB7, 0xAD, // N..Z
  };
  return table[letter - 'A'];
}

// PETASCII pro klávesu s US znakem `key` (bez Shiftu: a..z, - = ` [ ] \)
// a modifikátorem C64: shift = true pro Shift, false pro C=. 0 = nic.
// Poloha jako na C64: PC - = C64 +, PC = = C64 -, PC [ = @, PC ] = *,
// PC \ = ↑ (π), PC ` = £.
inline uint8_t petsciiKey(char key, bool shift)
{
  if (key >= 'a' && key <= 'z')
    return shift ? petsciiShiftLetter((char) (key - 32)) : petsciiCommodoreLetter((char) (key - 32));
  switch (key) {
    case '-':  return shift ? 0xDB : 0xA6; // C64 +
    case '=':  return shift ? 0xDD : 0xDC; // C64 -
    case '`':  return shift ? 0xA9 : 0xA8; // C64 £
    case '[':  return shift ? 0xBA : 0xA4; // C64 @
    case ']':  return shift ? 0xC0 : 0xDF; // C64 *
    case '\\': return 0xDE;                // C64 ↑ = π
  }
  return 0;
}

// Barevné klávesy (jako CTRL/C= + číslice na C64, barvy ZX Spectra):
// levý Alt + 0..7 = barva písma, pravý Alt + 0..7 = jasná (BRIGHT) barva,
// Alt + 9 = inverze zapnout, Alt + 8 = vypnout. Barvy 0..7 ZX Spectra:
// černá, modrá, červená, purpurová, zelená, azurová, žlutá, bílá.
enum KeyColourAction {
  KeyColourNone       = 0,
  KeyColourInk        = 1,  // 1..16: barva = action - 1 (0..7 normální, 8..15 jasné)
  KeyColourReverseOff = 17,
  KeyColourReverseOn  = 18,
};

struct KeyEvent {
  uint8_t code;     // KeyCode nebo znak ASCII (0 u barevné klávesy)
  bool    pressed;  // true = stisk (opakuje se při držení), false = uvolnění
  uint8_t colour;   // KeyColourAction, jinak KeyColourNone
};

// Barva ZX Spectra 0..15 (8..15 = BRIGHT) jako 0xRRGGBB.
inline uint32_t zxColour(int index)
{
  const uint32_t level = index >= 8 ? 0xFF : 0xD7;
  const int c = index & 7; // bit 0 modrá, bit 1 červená, bit 2 zelená
  return ((c & 2) ? level << 16 : 0) | ((c & 4) ? level << 8 : 0) | ((c & 1) ? level : 0);
}

class Keyboard {
public:
  virtual ~Keyboard() {}

  // Vyzvedne další událost z fronty. Vrací false, když je fronta prázdná.
  virtual bool pollKey(KeyEvent & event) = 0;
};

} // namespace acr
