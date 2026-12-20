# PicoFaceSM – DSP Soliny (převzatý kód)

- Zdroj: PicoVintageSynthCollection (Michi71), commit `523cf0d3807b00a039381f55cfd3e8a229b8ca28`,
  složka `instruments/PicoFaceSM/include/solina/` a `src/solina/` (archiv
  `archive/src/picovintage/`).
- Licence: GPL-3.0-or-later (SPDX hlavičky); modely DSP převzaté ze
  [string-machine](https://github.com/jpcima/string-machine) (Jean Pierre Cimalando) jsou pod
  Boost Software License 1.0, viz `LICENSE_BSL-1.0.txt`.
- Převzato jen DSP (`solina/*`), bez Pico SDK, TinyUSB, OLED a ovládání (`SM_*.cpp`).
- Úpravy pro ACRSynth jsou v kódu označené `ACRSynth:` (anglicky):
  - `solina_registers.h/.cpp`: přepínače registrů jsou úrovně 0..1 (táhla MIDI klávesnice),
    hodnota 1 dává přesně původní zvuk.
  - `solina.cpp`: předává úrovně registrů místo `value != 0`.
- Překlad: `-DSOLINA_HOST_BUILD -DSAMPLES_PER_BUFFER=64` a include kořen
  `src/synth/solina/picofacesm` (Kernel.mk, win/Makefile).
