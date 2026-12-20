// d50_bench.cpp – měření zátěže jádra D-50 (CD50Core, PicoFaceD5) na PC.
// Presety 3 Soft Pad, 1 Fantasia, 4 Bell Ring, 8 Sweep Lead (bez ROM), reverb
// a chorus vypnuté / zapnuté, 1 a 16 hlasů; 10 s výstupu 48 kHz po blocích
// 128 vzorků. Argument 1 = zapnout FTZ/DAZ (flush denormals) pro srovnání.
// Výsledek: % reálného času jednoho jádra PC. Spouští tests/d50/build_d50_bench.sh.
#include <chrono>
#include <cstdio>
#include <vector>
#include <cstdlib>
#include <xmmintrin.h>
#include <pmmintrin.h>
#include "synth/d50/d50core.h"
int main(int argc,char**argv){
  if (argc>1 && atoi(argv[1])) { _mm_setcsr(_mm_getcsr()|0x8040); }
  for (int preset : {2, 0, 3, 7}) for (int fx : {0,1}) for (int nv : {1,16}) {
    CD50Core c(48000); c.Initialize();
    c.ShortMessage(0xC0 | preset<<8);
    c.ShortMessage(0xB0|91<<8|(fx?80:0)<<16); c.ShortMessage(0xB0|93<<8|(fx?80:0)<<16);
    for(int n=0;n<nv;n++) c.ShortMessage(0x90|(36+n*3)<<8|127<<16);
    std::vector<float> b(256);
    for(int i=0;i<375;i++) c.Render(b.data(),128);
    auto t=std::chrono::steady_clock::now();
    for(int i=0;i<3750;i++) c.Render(b.data(),128);
    double s=std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count();
    printf("preset %d fx %d voices %2d: %.2f %%RT\n",preset,fx,nv,s*10);
  }
}
