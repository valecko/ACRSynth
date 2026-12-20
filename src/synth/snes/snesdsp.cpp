//
// snesdsp.cpp
//
// ACRSynth: překlad emulace S-DSP (blargg snes_spc 0.9.0, SPC_DSP.cpp, LGPL-2.1+)
// beze změny převzatého kódu. Funkce copy_state se nepřekládají (potřebují
// SPC_State_Copier z SPC_CPU, který engine nepoužívá).
//

#define SPC_NO_COPY_STATE_FUNCS 1

#include "spc_dsp/SPC_DSP.cpp"
