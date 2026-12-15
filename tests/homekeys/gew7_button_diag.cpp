// gew7_button_diag.cpp
//
// ACRSynth: diagnostika enginu Home Keys – program change (tlačítka panelu) na
// modelu GEW7 bez dalších not: pc 0, 11, 22 … 99, špička výstupu 1 s a 2 s po
// stisku. Zvuk po samotném program change = firmware vidí falešné tlačítko
// (např. bicí pad). Použito 2026-12-15 k nalezení chyby masky DDR na PSR-180.
// Překlad: viz TESTS_HOMEKEYS.md (záznam „gew7_button_diag“).
// Spuštění: gew7_button_diag <ROM> <číslo modelu CHomeKeysCore::TModel>
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//
#include "synth/homekeys/homekeyscore.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <cstdlib>
static const unsigned SR=48000;
static uint32_t Msg(uint8_t s,uint8_t a,uint8_t b=0){return s|(a<<8)|(b<<16);}
static double Seg(CHomeKeysCore&C,double sec){std::vector<float>o(SR*2*sec);for(size_t f=0;f<o.size()/2;f+=256)C.Render(&o[f*2],std::min<size_t>(256,o.size()/2-f));double p=0;for(float v:o)p=std::max(p,(double)std::fabs(v));return p;}
int main(int argc,char**argv){
 FILE*f=fopen(argv[1],"rb");std::vector<uint8_t>r(0x80000);size_t n=fread(r.data(),1,r.size(),f);fclose(f);r.resize(n);
 int model=atoi(argv[2]);
 for(int pc=0;pc<=99;pc+=11){
 CHomeKeysCore C(SR);C.Start((CHomeKeysCore::TModel)model,r.data(),r.size());
 C.ShortMessage(Msg(0xC0,pc));double a=Seg(C,1);double b=Seg(C,2);printf("pc %2d after %.3f then %.3f v%u\n",pc,a,b,C.GetActiveVoices());
 }
}
