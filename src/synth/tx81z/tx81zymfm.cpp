//
// tx81zymfm.cpp
//
// ACRSynth: engine TX81Z – překlad YM2414 (OPZ) z ymfm (external/ymfm/src/ymfm_opz.cpp,
// Aaron Giles, BSD-3) s opravou pevné frekvence operátoru. Zdroj ymfm se nemění
// a nekopíruje, vkládá se sem; ymfm_opz.cpp se proto nepřekládá samostatně
// (Kernel.mk, win/Makefile).
//
// Oprava: ymfm 81aec25 v opz_registers::compute_phase_step() počítá v režimu pevné
// frekvence krok fáze jako (75·f) >> 12, fáze má ale 10 desetinných bitů (krok
// 0.10, viz opm_key_code_to_phase_step) – tón vychází 1024× nižší (operátor
// prakticky nezní). Správně 75·f·2^10 >> 12 = f · 2^20 / 55 930 Hz (vzorkovací
// kmitočet OPZ při 3,579545 MHz). Makro přičte 10 k posunu o rozsah pevné
// frekvence (freq <<= op_fix_range(opoffs)); hlavička je už vložená, makro tedy
// mění jen tělo ymfm_opz.cpp (a ladicí výpis log_keyon). 75·255·2^17 se vejde do
// uint32_t.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "ymfm_opz.h"

#define op_fix_range(opoffs) op_fix_range(opoffs) + 10
#include "ymfm_opz.cpp"
#undef op_fix_range
