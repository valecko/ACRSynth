//
// uistubs.cpp
//
// ACRMidiPlayer: přehrávač nemá OLED ani CUserInterface (enginy mají m_pUI ==
// nullptr a každé volání si hlídají), src/lcd/ui.cpp se proto nepřekládá. Tady
// jsou jen symboly, které po enginech chce linker.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "lcd/ui.h"

void CUserInterface::ShowSystemMessage(const char*, bool) {}
void CUserInterface::ClearSpinnerMessage() {}
void CUserInterface::DrawChannelLevels(CLCD&, u8, float*, float*, u8, bool) {}
void CUserInterface::ShowSysExText(TSysExDisplayMessage, const u8*, size_t, u8) {}
void CUserInterface::ShowSysExBitmap(TSysExDisplayMessage, const u8*, size_t) {}
