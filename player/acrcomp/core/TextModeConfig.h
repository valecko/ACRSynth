// =============================================================================
//  TextModeConfig.h – volba časování textových režimů 6, 7 a 10
// =============================================================================
//  1 = 720x400 70 Hz (textový režim VGA: buňka 9 bodů, 6x8 má 120 sloupců),
//  0 = 640x480 60 Hz (buňka 8 bodů, 9. sloupec chybí; stabilnější – na ESP32
//      méně práce pro přerušení VGA a monitor 640x480 vzorkuje bez potíží).
//
//    MODE  font        1 = 720x400 70 Hz            0 = 640x480 60 Hz
//    6     VGA 8x16    80x25, buňka 9x16            80x30, buňka 8x16
//    7     MDA 9x14    80x28, buňka 9x14 (392 ř.)   80x34, buňka 8x14 (476 ř.)
//    10    6x8        120x50                       104x60 (624 bodů, border 8)
//
//  Používá ho tabulka režimů (core/VideoMode.h) i MMBasic (xres/yres
//  v third_party/MMB4W/Draw.cpp). Lze přepsat i z příkazové řádky překladače
//  (-DACR_MODE7_720=0).
// =============================================================================
#pragma once

#ifndef ACR_MODE6_720
#define ACR_MODE6_720 1
#endif
#ifndef ACR_MODE7_720
#define ACR_MODE7_720 1
#endif
#ifndef ACR_MODE10_720
#define ACR_MODE10_720 1
#endif

// Velikost znaku výchozího fontu textových režimů v MMBasicu (ACR_FONT_DEFAULT_TEXT
// v third_party/MMB4W/Draw.h, IBM VGA 8x16): MMBasic v textovém režimu počítá
// v bodech tohoto fontu (MM.HRES = sloupce x W, MM.VRES = řádky x H) a most
// (src/basic/MMB4WBridge.cpp) z nich počítá sloupec a řádek znaku.
// Při změně výchozího fontu textu sem dát jeho velikost.
#define ACR_TEXT_CHAR_W 8
#define ACR_TEXT_CHAR_H 16

// Sloupce a řádky textových režimů 5, 6 a 9 (MMBasic: x ACR_TEXT_CHAR_W a x ACR_TEXT_CHAR_H bodů)
#if ACR_MODE6_720
#define ACR_MODE6_COLS 80
#define ACR_MODE6_ROWS 25
#else
#define ACR_MODE6_COLS 80
#define ACR_MODE6_ROWS 30
#endif
#if ACR_MODE7_720
#define ACR_MODE7_COLS 80
#define ACR_MODE7_ROWS 28
#else
#define ACR_MODE7_COLS 80
#define ACR_MODE7_ROWS 34
#endif
#if ACR_MODE10_720
#define ACR_MODE10_COLS 120
#define ACR_MODE10_ROWS 50
#else
#define ACR_MODE10_COLS 104
#define ACR_MODE10_ROWS 60
#endif
