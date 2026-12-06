// DIAGNOSTIKA 2026-12-06: per-block output of the FM piano voice after loadVoiceParameters()
// + keydown without a render in between (note is 'playing' but output is 0).
// Build: as diag_voice_groups.cpp.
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
  E d; d.loadVoiceParameters(FallbackVoice); d.setOPAll(0x3F); d.activate();
  uint8_t cur[156]; d.getVoiceData(cur); int diff=0; for(int k=0;k<155;k++) if(cur[k]!=FallbackVoice[k]) { printf("diff %d: %d vs %d\n",k,cur[k],FallbackVoice[k]); diff++; }
  d.keydown(60,127); printf("after keydown playing %d\n", d.getNumNotesPlaying());
  float b[128];
  for(int k=0;k<12;k++){ d.getSamples(b,128); float pk=0; for(float s:b) pk=fmaxf(pk,fabsf(s)); printf("blk %d pk %f playing %d\n",k,pk,d.getNumNotesPlaying()); }
}
