//
// speechphonemes.cpp
//
// ACRSynth: engine Speech – fonémy SAM → kódy čipů (viz speechphonemes.h).
// Převzato z ACRComp (src/sound/SpeechPhonemes.cpp) a rozděleno na převod
// jednotlivých fonémů; tabulka formantů je nová.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/speech/speechphonemes.h"

#include <string.h>

namespace acr {
namespace sound {

namespace {

struct Name { const char * n; uint8_t ph; };
// dvojznakové napřed (jako SAM), pak jednoznakové
const Name s_names[] = {
  { "IY", S_IY }, { "IH", S_IH }, { "EH", S_EH }, { "AE", S_AE }, { "AA", S_AA },
  { "AH", S_AH }, { "AO", S_AO }, { "UH", S_UH }, { "AX", S_AX }, { "IX", S_IX },
  { "ER", S_ER }, { "UX", S_UX }, { "OH", S_OH }, { "RX", S_RX }, { "LX", S_LX },
  { "WX", S_WX }, { "YX", S_YX }, { "WH", S_WH }, { "NX", S_NX }, { "DX", S_DX },
  { "SH", S_SH }, { "TH", S_TH }, { "/H", S_HH }, { "/X", S_HX }, { "ZH", S_ZH },
  { "DH", S_DH }, { "CH", S_CH }, { "EY", S_EY }, { "AY", S_AY }, { "OY", S_OY },
  { "AW", S_AW }, { "OW", S_OW }, { "UW", S_UW }, { "GX", S_GX }, { "KX", S_KX },
  { "UL", S_UL }, { "UM", S_UM }, { "UN", S_UN },
  { " ", S_SPACE }, { ".", S_DOT }, { "?", S_QUEST }, { ",", S_COMMA }, { "-", S_DASH },
  { "R", S_R }, { "L", S_L }, { "W", S_W }, { "Y", S_Y }, { "M", S_M }, { "N", S_N },
  { "Q", S_Q }, { "S", S_S }, { "F", S_F }, { "Z", S_Z }, { "V", S_V }, { "J", S_J },
  { "B", S_B }, { "D", S_D }, { "G", S_G }, { "P", S_P }, { "T", S_T }, { "K", S_K },
};

bool isPause(int ph) { return ph <= S_COMMA; }   // mezera a interpunkce (pomlčka ne)
bool isFrontVowel(int ph)
{
  return ph == S_IY || ph == S_IH || ph == S_EH || ph == S_AE || ph == S_EY ||
         ph == S_AY || ph == S_ER || ph == S_AX || ph == S_IX || ph == S_Y || ph == S_YX;
}

// sousední foném; pomlčka (hranice slabiky uvnitř slova) se přeskakuje
int prevPh(const SamToken * t, int i)
{
  for (int j = i - 1; j >= 0; --j)
    if (t[j].ph != S_DASH)
      return t[j].ph;
  return S_SPACE;
}

int nextPh(const SamToken * t, int n, int i)
{
  for (int j = i + 1; j < n; ++j)
    if (t[j].ph != S_DASH)
      return t[j].ph;
  return S_SPACE;
}

enum Al2 {
  PA1 = 0, PA2, PA3, PA4, PA5, OY, AY, EH, KK3, PP, JH, NN1, IH, TT2, RR1, AX,
  MM, TT1, DH1, IY, EY, DD1, UW1, AO, AA, YY2, AE, HH1, BB1, TH, UH, UW2,
  AW, DD2, GG3, VV, GG1, SH, ZH, RR2, FF, KK2, KK1, ZZ, NG, LL, WW, XR,
  WH, YY1, CH, ER1, ER2, OW, DH2, SS, NN2, HH2, OR, AR, YR, GG2, EL, BB2
};

enum Vtx {
  V_EH3 = 0, V_EH2, V_EH1, V_PA0, V_DT, V_A1, V_A2, V_ZH, V_AH2, V_I3, V_I2, V_I1, V_M, V_N, V_B, V_V,
  V_CH, V_SH, V_Z, V_AW1, V_NG, V_AH1, V_OO1, V_OO, V_L, V_K, V_J, V_H, V_G, V_F, V_D, V_S,
  V_A, V_AY, V_Y1, V_UH3, V_AH, V_P, V_O, V_I, V_U, V_Y, V_T, V_R, V_E, V_W, V_AE, V_AE1,
  V_AW2, V_UH2, V_UH1, V_UH, V_O2, V_O1, V_IU, V_U1, V_THV, V_TH, V_ER, V_EH, V_E1, V_AW, V_PA1, V_STOP
};

struct Out {
  uint8_t * p; int n, max;
  void put(int c) { if (n < max) p[n] = (uint8_t) c; ++n; }
};

// Formanty (Hz), hlasitost 0–100, znělost, nosovka, délka (ms)
const FormantData s_formants[FU_COUNT] = {
  { "SIL",    0,    0,    0,   0, false, false,  40 },
  { "PAUSE",  0,    0,    0,   0, false, false, 150 },
  { "PAUSE2", 0,    0,    0,   0, false, false, 300 },
  { "CL",     0,    0,    0,   0, false, false,  50 },   // uzávěr neznělé hlásky
  { "VB",   200,  900, 2400,  15, true,  true,   40 },   // znělý uzávěr (B, D, G)
  { "IY",   300, 2300, 3000,  80, true,  false, 130 },
  { "IH",   400, 1900, 2550,  85, true,  false, 100 },
  { "EH",   550, 1750, 2500,  90, true,  false, 110 },
  { "AE",   700, 1650, 2450, 100, true,  false, 130 },
  { "AA",   750, 1150, 2500, 100, true,  false, 140 },
  { "AH",   650, 1200, 2500,  95, true,  false, 110 },
  { "AO",   600,  900, 2450,  95, true,  false, 140 },
  { "UH",   450, 1100, 2300,  85, true,  false, 100 },
  { "AX",   550, 1400, 2400,  80, true,  false,  70 },
  { "IX",   420, 1800, 2500,  75, true,  false,  70 },
  { "ER",   480, 1300, 1650,  85, true,  false, 130 },
  { "UX",   350, 1400, 2250,  80, true,  false, 120 },
  { "OH",   500,  850, 2400,  95, true,  false, 130 },
  { "UW",   320,  850, 2250,  80, true,  false, 120 },
  { "R",    350, 1100, 1450,  70, true,  false,  70 },
  { "L",    350, 1000, 2800,  70, true,  false,  70 },
  { "W",    300,  650, 2200,  60, true,  false,  60 },
  { "WH",   300,  650, 2200,  30, false, false,  60 },
  { "Y",    280, 2200, 3000,  60, true,  false,  60 },
  { "M",    280, 1050, 2200,  45, true,  true,   80 },
  { "N",    280, 1600, 2600,  45, true,  true,   70 },
  { "NX",   280, 2000, 2700,  45, true,  true,   80 },
  { "S",    300, 3000, 3400,  45, false, false, 110 },
  { "SH",   300, 2100, 2850,  50, false, false, 110 },
  { "F",    300, 1400, 2700,  20, false, false, 100 },
  { "TH",   300, 1600, 2600,  20, false, false, 100 },
  { "HH",   500, 1500, 2500,  35, false, false,  70 },
  { "Z",    250, 1700, 2700,  35, true,  false,  90 },
  { "ZH",   250, 1800, 2500,  35, true,  false,  90 },
  { "V",    250, 1100, 2200,  30, true,  false,  80 },
  { "DH",   280, 1500, 2500,  30, true,  false,  70 },
  { "B",    300,  900, 2200,  50, true,  false,  20 },
  { "D",    300, 1700, 2600,  50, true,  false,  20 },
  { "G",    300, 2000, 2500,  50, true,  false,  25 },
  { "P",    400, 1100, 2200,  40, false, false,  25 },
  { "T",    400, 2500, 3300,  45, false, false,  25 },
  { "K",    400, 1800, 2600,  45, false, false,  30 },
  { "CH",   300, 2200, 2900,  50, false, false,  70 },
  { "J",    280, 1800, 2500,  40, true,  false,  60 },
};

}  // namespace

int samTokenize(const char * s, SamToken * out, int maxOut)
{
  int n = 0;
  while (*s) {
    char c = *s;
    if (c >= 'a' && c <= 'z') c = (char) (c - 32);
    if (c >= '1' && c <= '8') {   // přízvuk k předchozí samohlásce
      if (n > 0) out[n - 1].stress = (uint8_t) (c - '0');
      ++s;
      continue;
    }
    if (c == '\r' || c == '\n' || c == '\t') { ++s; continue; }
    int found = -1, len = 0;
    for (size_t i = 0; i < sizeof(s_names) / sizeof(s_names[0]); ++i) {
      const char * nm = s_names[i].n;
      const int l = (int) strlen(nm);
      bool ok = true;
      for (int k = 0; k < l; ++k) {
        char d = s[k];
        if (d >= 'a' && d <= 'z') d = (char) (d - 32);
        if (d != nm[k]) { ok = false; break; }
      }
      if (ok) { found = s_names[i].ph; len = l; break; }
    }
    if (found < 0)
      return -1;
    if (n < maxOut) {
      out[n].ph = (uint8_t) found;
      out[n].stress = 0;
      ++n;
    }
    s += len;
  }
  return n;
}

bool samIsVowel(int ph)
{
  return (ph >= S_IY && ph <= S_OH) || (ph >= S_EY && ph <= S_UW) || ph >= S_UL;
}

bool samIsBoundary(int ph) { return ph == S_SPACE || ph == S_DASH; }
bool samIsPunct(int ph) { return ph == S_DOT || ph == S_QUEST || ph == S_COMMA; }

// --- SP0256-AL2 -------------------------------------------------------------------

int sp0256Token(const SamToken * t, int n, int i, uint8_t * out)
{
  Out o = { out, 0, 2 };
  const int ph = t[i].ph;
  const int prev = prevPh(t, i);
  const int next = nextPh(t, n, i);
  const bool initial = isPause(prev);
  const bool final = isPause(next) || !samIsVowel(next);
  switch (ph) {
    case S_SPACE: case S_DASH: break;   // hranice slabik: pauzy přidává CSpeechCore
    case S_COMMA: o.put(PA4); break;
    case S_DOT: case S_QUEST: o.put(PA5); break;
    case S_IY: o.put(IY); break;
    case S_IH: case S_IX: o.put(IH); break;
    case S_EH: o.put(EH); break;
    case S_AE: o.put(AE); break;
    case S_AA: o.put(AA); break;
    case S_AH: case S_AX: o.put(AX); break;
    case S_AO: o.put(AO); break;
    case S_UH: o.put(UH); break;
    case S_ER: o.put(t[i].stress && t[i].stress <= 4 ? ER2 : ER1); break;
    case S_UX: o.put(UW1); break;
    case S_OH: case S_OW: o.put(OW); break;
    case S_RX: o.put(RR2); break;
    case S_LX: o.put(LL); break;
    case S_WX: case S_YX: break;   // přechody – dvojhlásky čipu je mají v sobě
    case S_WH: o.put(WH); break;
    case S_R: o.put(initial ? RR1 : RR2); break;
    case S_L: o.put(LL); break;
    case S_W: o.put(WW); break;
    case S_Y: o.put(initial ? YY1 : YY2); break;
    case S_M: o.put(MM); break;
    case S_N: o.put(final && !initial ? NN2 : NN1); break;
    case S_NX: o.put(NG); break;
    case S_DX: o.put(DD1); break;
    case S_Q: o.put(PA1); break;
    case S_S: o.put(SS); break;
    case S_SH: o.put(SH); break;
    case S_F: o.put(FF); break;
    case S_TH: o.put(TH); break;
    case S_HH: case S_HX: o.put(isFrontVowel(next) ? HH1 : HH2); break;
    case S_Z: o.put(ZZ); break;
    case S_ZH: o.put(ZH); break;
    case S_V: o.put(VV); break;
    case S_DH: o.put(initial ? DH1 : DH2); break;
    case S_CH: o.put(PA2); o.put(CH); break;
    case S_J: o.put(PA1); o.put(JH); break;
    case S_EY: o.put(EY); break;
    case S_AY: o.put(AY); break;
    case S_OY: o.put(OY); break;
    case S_AW: o.put(AW); break;
    case S_UW: o.put(prev == S_Y ? UW1 : UW2); break;
    case S_B: o.put(PA1); o.put(initial || !final ? BB2 : BB1); break;
    case S_D: o.put(PA1); o.put(final && !initial ? DD1 : DD2); break;
    case S_G: case S_GX:
      o.put(PA1);
      o.put(final && !initial ? GG3 : (isFrontVowel(next) ? GG1 : GG2));
      break;
    case S_P: o.put(PA2); o.put(PP); break;
    case S_T: o.put(PA2); o.put(final && !initial ? TT1 : TT2); break;
    case S_K: case S_KX:
      o.put(PA2);
      o.put(final && !initial ? KK2 : (isFrontVowel(next) ? KK1 : KK3));
      break;
    case S_UL: o.put(EL); break;
    case S_UM: o.put(AX); o.put(MM); break;
    case S_UN: o.put(AX); o.put(NN2); break;
    default: break;
  }
  return o.n;
}

uint8_t holdSp0256(const SamToken * t, int n, int i)
{
  // čistá samohláska pro držení tónu; dvojhláska drží první část
  switch (t[i].ph) {
    case S_OH: case S_OW: case S_OY: return AO;
    case S_EY: return EH;
    case S_AY: case S_AW: return AA;
    case S_UL: case S_UM: case S_UN: return AX;
    default: {
      uint8_t c[2];
      return sp0256Token(t, n, i, c) > 0 ? c[0] : (uint8_t) AX;
    }
  }
}

int samToSp0256(const char * sam, uint8_t * out, int maxOut)
{
  SamToken t[512];
  const int nt = samTokenize(sam, t, 512);
  if (nt < 0)
    return -1;
  Out o = { out, 0, maxOut };
  for (int i = 0; i < nt; ++i) {
    if (t[i].ph == S_SPACE || t[i].ph == S_DASH) {   // jako ACRComp: mezera = PA2
      o.put(PA2);
      continue;
    }
    uint8_t c[2];
    const int k = sp0256Token(t, nt, i, c);
    for (int j = 0; j < k; ++j)
      o.put(c[j]);
  }
  o.put(PA5);
  return o.n < maxOut ? o.n : maxOut;
}

// --- Votrax SC-01 -----------------------------------------------------------------

int votraxToken(const SamToken * t, int n, int i, int base, uint8_t * out)
{
  (void) n;
  if (base < 0) base = 0;
  if (base > 3) base = 3;
  Out o = { out, 0, 2 };
  const int ph = t[i].ph;
  int inf = base;
  if (t[i].stress >= 1 && t[i].stress <= 3 && inf < 3) ++inf;
  const int fl = inf << 6;
#define P1(a) o.put((a) | fl)
#define P2(a, b) do { o.put((a) | fl); o.put((b) | fl); } while (0)
  switch (ph) {
    case S_SPACE: case S_DASH: break;   // hranice slabik
    case S_COMMA: case S_DOT: case S_QUEST: P2(V_PA1, V_PA1); break;
    case S_IY: P1(V_E); break;
    case S_IH: P1(V_I); break;
    case S_IX: P1(V_I3); break;
    case S_EH: P1(V_EH); break;
    case S_AE: P1(V_AE); break;
    case S_AA: P1(V_AH1); break;
    case S_AH: P1(V_UH); break;
    case S_AX: P1(V_UH2); break;
    case S_AO: P1(V_AW); break;
    case S_UH: P1(V_OO); break;
    case S_ER: P1(V_ER); break;
    case S_UX: P1(V_IU); break;
    case S_OH: P1(V_O); break;
    case S_RX: case S_R: P1(V_R); break;
    case S_LX: case S_L: P1(V_L); break;
    case S_WX: case S_YX: break;
    case S_WH: case S_W: P1(V_W); break;
    case S_Y: P1(V_Y1); break;
    case S_M: P1(V_M); break;
    case S_N: P1(V_N); break;
    case S_NX: P1(V_NG); break;
    case S_DX: P1(V_DT); break;
    case S_Q: P1(V_PA0); break;
    case S_S: P1(V_S); break;
    case S_SH: P1(V_SH); break;
    case S_F: P1(V_F); break;
    case S_TH: P1(V_TH); break;
    case S_HH: case S_HX: P1(V_H); break;
    case S_Z: P1(V_Z); break;
    case S_ZH: P1(V_ZH); break;
    case S_V: P1(V_V); break;
    case S_DH: P1(V_THV); break;
    case S_CH: P1(V_CH); break;
    case S_J: P1(V_J); break;
    case S_EY: P2(V_A1, V_Y); break;
    case S_AY: P2(V_AH1, V_Y); break;
    case S_OY: P2(V_O1, V_Y); break;
    case S_AW: P2(V_AH1, V_U1); break;
    case S_OW: P2(V_O, V_U1); break;
    case S_UW: P1(V_U1); break;
    case S_B: P1(V_B); break;
    case S_D: P1(V_D); break;
    case S_G: case S_GX: P1(V_G); break;
    case S_P: P1(V_P); break;
    case S_T: P1(V_T); break;
    case S_K: case S_KX: P1(V_K); break;
    case S_UL: P2(V_UH2, V_L); break;
    case S_UM: P2(V_UH2, V_M); break;
    case S_UN: P2(V_UH2, V_N); break;
    default: break;
  }
#undef P1
#undef P2
  return o.n;
}

int samToVotrax(const char * sam, uint8_t * out, int maxOut, int base)
{
  SamToken t[512];
  const int nt = samTokenize(sam, t, 512);
  if (nt < 0)
    return -1;
  Out o = { out, 0, maxOut };
  for (int i = 0; i < nt; ++i) {
    if (t[i].ph == S_SPACE || t[i].ph == S_DASH) {   // jako ACRComp: mezera = PA0
      o.put(V_PA0);
      continue;
    }
    uint8_t c[2];
    const int k = votraxToken(t, nt, i, base, c);
    for (int j = 0; j < k; ++j)
      o.put(c[j]);
  }
  return o.n < maxOut ? o.n : maxOut;
}

// --- formanty ---------------------------------------------------------------------

const FormantData & formantData(int unit)
{
  return s_formants[(unit >= 0 && unit < FU_COUNT) ? unit : FU_SIL];
}

int formantToken(const SamToken * t, int n, int i, uint8_t * out)
{
  (void) n;
  Out o = { out, 0, 2 };
  switch (t[i].ph) {
    case S_SPACE: case S_DASH: case S_WX: case S_YX: break;
    case S_COMMA: o.put(FU_PAUSE); break;
    case S_DOT: case S_QUEST: o.put(FU_PAUSE_LONG); break;
    case S_IY: o.put(FU_IY); break;
    case S_IH: o.put(FU_IH); break;
    case S_IX: o.put(FU_IX); break;
    case S_EH: o.put(FU_EH); break;
    case S_AE: o.put(FU_AE); break;
    case S_AA: o.put(FU_AA); break;
    case S_AH: o.put(FU_AH); break;
    case S_AX: o.put(FU_AX); break;
    case S_AO: o.put(FU_AO); break;
    case S_UH: o.put(FU_UH); break;
    case S_ER: o.put(FU_ER); break;
    case S_UX: o.put(FU_UX); break;
    case S_OH: o.put(FU_OH); break;
    case S_UW: o.put(FU_UW); break;
    case S_EY: o.put(FU_EH); o.put(FU_IY); break;
    case S_AY: o.put(FU_AA); o.put(FU_IY); break;
    case S_OY: o.put(FU_AO); o.put(FU_IY); break;
    case S_AW: o.put(FU_AA); o.put(FU_UW); break;
    case S_OW: o.put(FU_OH); o.put(FU_UW); break;
    case S_UL: o.put(FU_AX); o.put(FU_L); break;
    case S_UM: o.put(FU_AX); o.put(FU_M); break;
    case S_UN: o.put(FU_AX); o.put(FU_N); break;
    case S_RX: case S_R: o.put(FU_R); break;
    case S_LX: case S_L: o.put(FU_L); break;
    case S_W: o.put(FU_W); break;
    case S_WH: o.put(FU_WH); break;
    case S_Y: o.put(FU_Y); break;
    case S_M: o.put(FU_M); break;
    case S_N: o.put(FU_N); break;
    case S_NX: o.put(FU_NX); break;
    case S_DX: o.put(FU_D); break;
    case S_Q: o.put(FU_SIL); break;
    case S_S: o.put(FU_S); break;
    case S_SH: o.put(FU_SH); break;
    case S_F: o.put(FU_F); break;
    case S_TH: o.put(FU_TH); break;
    case S_HH: case S_HX: o.put(FU_HH); break;
    case S_Z: o.put(FU_Z); break;
    case S_ZH: o.put(FU_ZH); break;
    case S_V: o.put(FU_V); break;
    case S_DH: o.put(FU_DH); break;
    case S_CH: o.put(FU_CLOSURE); o.put(FU_CH); break;
    case S_J: o.put(FU_VOICE_BAR); o.put(FU_J); break;
    case S_B: o.put(FU_VOICE_BAR); o.put(FU_B); break;
    case S_D: o.put(FU_VOICE_BAR); o.put(FU_D); break;
    case S_G: case S_GX: o.put(FU_VOICE_BAR); o.put(FU_G); break;
    case S_P: o.put(FU_CLOSURE); o.put(FU_P); break;
    case S_T: o.put(FU_CLOSURE); o.put(FU_T); break;
    case S_K: case S_KX: o.put(FU_CLOSURE); o.put(FU_K); break;
    default: break;
  }
  return o.n;
}

}  // namespace sound
}  // namespace acr
