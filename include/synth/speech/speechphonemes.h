//
// speechphonemes.h
//
// ACRSynth: engine Speech – fonémy SAM → kódy řečových čipů.
//
// Převzato z ACRComp (src/sound/SpeechPhonemes, vlastní kód): zápis fonémů
// jako u SAM (Software Automatic Mouth, např. "/HEH4LOW"), převod na allofony
// SP0256-AL2 a fonémy Votrax SC-01. Z SAM se bere jen zápis fonémů (názvy),
// kód SAM ani jeho reciter (text → fonémy) se nepoužívá – SAM nemá licenci.
//
// Změny proti ACRComp: převod po jednotlivých fonémech (CSpeechCore skládá
// slabiky: začátek, držená samohláska, dozvuk dvojhlásky, konec), samohláska
// pro držení tónu (holdSp0256), pomlčka je hranice slabiky uvnitř slova
// (pro polohu ve slově se nepočítá), a nová tabulka formantů pro čipy bez
// vlastních fonémů (TMS5220 / 5100 a MEA 8000): foném → 1–2 jednotky
// s formanty F1–F3, hlasitostí, znělostí a délkou (hodnoty podle Peterson &
// Barney a Klatt 1980, mužský hlas, upravené).
//
// SP0256-AL2: allofony podle polohy ve slově jako v datasheetu (HH1 před
// předními samohláskami, HH2 před zadními; KK1/KK3 na začátku, KK2 na konci;
// DD2/DD1, TT2/TT1, NN1/NN2, RR1/RR2, DH1/DH2, GG1/GG2/GG3), pauza PA1 před
// B, D, G, J a PA2 před P, T, K, CH; čárka = PA4, tečka a otazník = PA5.
// Votrax: samohlásky a dvojhlásky na nejbližší fonémy SC-01, přízvuk SAM
// (číslice 1–3) zvedne intonaci o 1; interpunkce = PA1. Kód Votraxu: bity
// 0–5 foném, bity 6–7 intonace.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _speechphonemes_h
#define _speechphonemes_h

#include <stdint.h>

namespace acr {
namespace sound {

// Fonémy SAM (pořadí jako signInputTable1/2 v SAM)
enum SamPh {
  S_SPACE, S_DOT, S_QUEST, S_COMMA, S_DASH,
  S_IY, S_IH, S_EH, S_AE, S_AA, S_AH, S_AO, S_UH, S_AX, S_IX, S_ER, S_UX, S_OH,
  S_RX, S_LX, S_WX, S_YX, S_WH, S_R, S_L, S_W, S_Y, S_M, S_N, S_NX, S_DX, S_Q,
  S_S, S_SH, S_F, S_TH, S_HH, S_HX, S_Z, S_ZH, S_V, S_DH, S_CH, S_J,
  S_EY, S_AY, S_OY, S_AW, S_OW, S_UW, S_B, S_D, S_G, S_GX, S_P, S_T, S_K, S_KX,
  S_UL, S_UM, S_UN, S_COUNT
};

struct SamToken {
  uint8_t ph;
  uint8_t stress;
};

// Rozklad řetězce fonémů SAM; vrací počet, -1 = neznámý foném.
int samTokenize(const char * sam, SamToken * out, int maxOut);

bool samIsVowel(int ph);
// Hranice slabiky (mezera, pomlčka)
bool samIsBoundary(int ph);
// Interpunkce (pauza: čárka, tečka, otazník)
bool samIsPunct(int ph);

// --- SP0256-AL2 ----------------------------------------------------------------
enum Sp0256Allophone {
  AL_PA1 = 0, AL_PA2, AL_PA3, AL_PA4, AL_PA5
};

// Allofony pro foném i (kontext podle sousedů); vrací počet (0–2).
int sp0256Token(const SamToken * t, int n, int i, uint8_t * out);
// Allofon pro držení samohlásky i (čistá samohláska, u dvojhlásky první část)
uint8_t holdSp0256(const SamToken * t, int n, int i);

// --- Votrax SC-01 --------------------------------------------------------------
enum { VTX_PA0 = 3, VTX_PA1 = 62, VTX_STOP = 63 };

// Fonémy pro foném i s intonací base (0..3); vrací počet (0–2).
int votraxToken(const SamToken * t, int n, int i, int base, uint8_t * out);

// --- formanty (TMS5220 / 5100, MEA 8000) ---------------------------------------
enum FormantUnit {
  FU_SIL, FU_PAUSE, FU_PAUSE_LONG, FU_CLOSURE, FU_VOICE_BAR,
  FU_IY, FU_IH, FU_EH, FU_AE, FU_AA, FU_AH, FU_AO, FU_UH, FU_AX, FU_IX, FU_ER,
  FU_UX, FU_OH, FU_UW,
  FU_R, FU_L, FU_W, FU_WH, FU_Y, FU_M, FU_N, FU_NX,
  FU_S, FU_SH, FU_F, FU_TH, FU_HH, FU_Z, FU_ZH, FU_V, FU_DH,
  FU_B, FU_D, FU_G, FU_P, FU_T, FU_K, FU_CH, FU_J,
  FU_COUNT
};

struct FormantData {
  const char * name;
  int16_t f1, f2, f3;    // Hz (neznělé: rezonance F2 a F3 tvarují šum)
  uint8_t amp;           // relativní hlasitost 0–100
  bool voiced;
  bool nasal;            // širší pásmo F1
  uint16_t durMs;        // délka (ms) mimo držení
};

const FormantData & formantData(int unit);

// Jednotky formantů pro foném i; vrací počet (0–2).
int formantToken(const SamToken * t, int n, int i, uint8_t * out);

// --- celé řetězce (jako ACRComp) -----------------------------------------------
// Fonémy SAM → allofony SP0256-AL2, na konec PA5. Vrací počet, -1 = chyba.
int samToSp0256(const char * sam, uint8_t * out, int maxOut);
// Fonémy SAM → fonémy Votrax SC-01. Vrací počet, -1 = neznámý foném.
int samToVotrax(const char * sam, uint8_t * out, int maxOut, int base);

}  // namespace sound
}  // namespace acr

#endif
