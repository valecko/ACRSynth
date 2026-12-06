// DIAGNOSTIKA 2026-12-06: why voices loaded with loadVoiceParameters() were silent.
// Swaps parameter groups between the init voice and the FM piano voice; showed that
// operators with sustain level L3 = 0 went silent -> refresh after keydown jumps to EG stage 3.
// Build: same as build_dexed_test.sh, with this file instead of dexed_wav_test.cpp (add -include cstring).
#include <cstdio>
#include <cmath>
#include "dexed.h"
#define PROGMEM
#include "banks.h"
class E : public Dexed { public: E():Dexed(16,48000){} using Dexed::getSamples; };
static uint8_t FallbackVoice[156] = {
	95, 29, 20, 50, 99, 95, 0, 0, 41, 0, 19, 0, 0, 3, 0, 6, 79, 0, 1, 0, 14,
	95, 20, 20, 50, 99, 95, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 99, 0, 1, 0, 0,
	95, 29, 20, 50, 99, 95, 0, 0, 0, 0, 0, 0, 0, 3, 0, 6, 89, 0, 1, 0, 7,
	95, 20, 20, 50, 99, 95, 0, 0, 0, 0, 0, 0, 0, 3, 0, 2, 99, 0, 1, 0, 7,
	95, 50, 35, 78, 99, 75, 0, 0, 0, 0, 0, 0, 0, 3, 0, 7, 58, 0, 14, 0, 7,
	96, 25, 25, 67, 99, 75, 0, 0, 0, 0, 0, 0, 0, 3, 0, 2, 99, 0, 1, 0, 10,
	94, 67, 95, 60, 50, 50, 50, 50, 4, 6, 0, 34, 33, 0, 0, 0, 4, 3, 24,
	'F', 'M', '-', 'P', 'i', 'a', 'n', 'o', ' ', ' ', 0x3F,
};
float run(E& d){ d.keydown(60,100); float b[128]; float pk=0; for(int k=0;k<100;k++){ d.getSamples(b,128); for(float s:b) pk=fmaxf(pk,fabsf(s)); } d.panic(); for(int k=0;k<50;k++) d.getSamples(b,128); return pk; }
int main(){
  uint8_t iv[156]; { E d; d.getVoiceData(iv); }
  struct R { const char* n; int a, b; } rs[] = {{"OP6",0,21},{"OP5",21,42},{"OP4",42,63},{"OP3",63,84},{"OP2",84,105},{"OP1",105,126},{"PEG",126,134},{"ALG/FB/SYNC",134,137},{"LFO",137,143},{"PMS/TR",143,145}};
  for (auto& r : rs) { uint8_t v[156]; memcpy(v, FallbackVoice, 156); for(int k=r.a;k<r.b;k++) v[k]=iv[k]; E d; d.loadVoiceParameters(v); d.activate(); printf("%s from init -> %f\n", r.n, run(d)); }
  for (auto& r : rs) { uint8_t v[156]; memcpy(v, iv, 156); for(int k=r.a;k<r.b;k++) v[k]=FallbackVoice[k]; E d; d.loadVoiceParameters(v); d.activate(); printf("init with %s from fb -> %f\n", r.n, run(d)); }
}
