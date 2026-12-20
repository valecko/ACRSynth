// Diagnostika: výška SP0256 na notách 79–84 přes DFT (ověření, že -33 centů na
// notě 81 v speech_wav_test byla chyba autokorelačního detektoru, ne čipu).
// Překlad viz docs/TESTS_SPEECH.md (záznam speech_pitch_dbg).
#include "synth/speech/speechcore.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <cstdint>
using namespace acr::sound;
static const int Rate=48000;
int main(){
  std::vector<uint8_t> Sp(2048); FILE*f=fopen("/roms/sp0256-al2.bin","rb"); if(fread(Sp.data(),1,2048,f)!=2048) return 1; fclose(f);
  for(int note: {79,80,81,82,84}){
  CSpeechCore Core(Rate); Core.SetRom(CSpeechCore::ChipSP0256,Sp.data(),Sp.size()); Core.SetChip(CSpeechCore::ChipSP0256); Core.SetPreset(0);
  Core.ShortMessage(0x90|(note<<8)|(100<<16));
  std::vector<float> M; float B[512];
  for(int i=0;i<Rate*2/256;i++){Core.Render(B,256);for(int k=0;k<256;k++)M.push_back(B[2*k]);}
  float ref=440*powf(2,(note-69)/12.f);
  // DFT peak search around ref
  size_t a=Rate/2,n=Rate; double best=0,bf=0;
  for(double fr=ref*0.9;fr<ref*1.1;fr+=0.25){double re=0,im=0;for(size_t i=0;i<n;i++){double w=2*M_PI*fr*i/Rate;re+=M[a+i]*cos(w);im+=M[a+i]*sin(w);}double p=re*re+im*im;if(p>best){best=p;bf=fr;}}
  printf("note %d ref %.2f peak %.2f (%.1f cents) pitch reported %.2f\n",note,ref,bf,1200*log2(bf/ref),Core.GetPitch());
  }
}
