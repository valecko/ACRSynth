// =============================================================================
//  ChipSp0256.cpp – GI SP0256 (viz ChipSp0256.h)
// =============================================================================
//  Port z MAME sp0256.cpp (BSD-3-Clause, Joseph Zbiciak, Tim Lindner).
//  Zachováno: mikrosekvencer (micro), formát dat (tabulky sp0256_datafmt
//  a sp0256_df_idx beze změny), 12pólový filtr v režimu HIGH_QUALITY.
//  Změny: vzorek po vzorku místo kruhového bufferu 4096 vzorků, bez FIFO
//  SPB640, registry parametrů přejmenované na SP_AM… (B0 je makro termios).
//  ACRSynth: ROM jen z writeMemory(), perioda zpěvu (setPitch, Lpc12::update).
// =============================================================================
#include "synth/speech/chipsp0256.h"

#include <string.h>

namespace acr {
namespace sound {

#define PER_PAUSE    (64)               /* ekvivalent periody pauzy */
#define PER_NOISE    (64)               /* ekvivalent periody šumu */

static const char * const s_al2Names[64] = {
  "PA1", "PA2", "PA3", "PA4", "PA5", "OY",  "AY",  "EH",
  "KK3", "PP",  "JH",  "NN1", "IH",  "TT2", "RR1", "AX",
  "MM",  "TT1", "DH1", "IY",  "EY",  "DD1", "UW1", "AO",
  "AA",  "YY2", "AE",  "HH1", "BB1", "TH",  "UH",  "UW2",
  "AW",  "DD2", "GG3", "VV",  "GG1", "SH",  "ZH",  "RR2",
  "FF",  "KK2", "KK1", "ZZ",  "NG",  "LL",  "WW",  "XR",
  "WH",  "YY1", "CH",  "ER1", "ER2", "OW",  "DH2", "SS",
  "NN2", "HH2", "OR",  "AR",  "YR",  "GG2", "EL",  "BB2" };

const char * ChipSp0256::allophoneName(int code)
{
  return (code >= 0 && code < 64) ? s_al2Names[code] : nullptr;
}

// --- 12pólový filtr -------------------------------------------------------------

static inline int16_t limit(int16_t s)
{
  if (s > 8191) return 8191;     // HIGH_QUALITY
  if (s < -8192) return -8192;
  return s;
}

int ChipSp0256::Lpc12::update(int16_t * out)
{
  // pulzy (znělé) nebo šum
  bool doInt = false;
  int16_t samp = 0;
  const bool sing = per && perOverride > 0;
  if (sing) {
    // ACRSynth (zpěv): opakování a interpolace podle periody z ROM,
    // pulzy podle perOverride (až za kontrolou rpt – vzorek se jinak
    // nevydá a pulzy by se zrychlily); filtr se nenuluje
    if (cnt <= 0) {
      cnt += per;
      rpt--;
      doInt = interp != 0;
    } else {
      cnt--;
    }
  } else if (per) {
    if (cnt <= 0) {
      cnt += per;
      samp = (int16_t) amp;
      rpt--;
      doInt = interp != 0;
      for (int j = 0; j < 6; j++)
        z[j][1] = z[j][0] = 0;
    } else {
      samp = 0;
      cnt--;
    }
  } else {
    if (--cnt <= 0) {
      doInt = interp != 0;
      cnt = PER_NOISE;
      rpt--;
      for (int j = 0; j < 6; j++)
        z[j][0] = z[j][1] = 0;
    }
    const bool bit = (rng & 1) != 0;
    rng = (rng >> 1) ^ (bit ? 0x4001 : 0);
    samp = (int16_t) (bit ? amp : -amp);
  }

  if (doInt) {   // interpolační registry
    r[0] = (uint8_t) (r[0] + r[14]);
    r[1] = (uint8_t) (r[1] + r[15]);
    amp = (r[0] & 0x1F) << ((r[0] & 0xE0) >> 5);
    per = r[1];
  }

  if (rpt <= 0)
    return 0;

  if (sing) {   // ACRSynth: pulz zpěvu
    if (pcnt <= 0) {
      pcnt += perOverride;
      samp = (int16_t) amp;
    } else {
      pcnt--;
    }
  }

  // 6 stupňů 2. řádu (tvar z aplikačního manuálu)
  for (int j = 0; j < 6; j++) {
    samp = (int16_t) (samp + ((int(bCoef[j]) * int(z[j][1])) >> 9));
    samp = (int16_t) (samp + ((int(fCoef[j]) * int(z[j][0])) >> 8));
    z[j][1] = z[j][0];
    z[j][0] = samp;
  }
  *out = (int16_t) (limit(samp) << 2);
  return 1;
}

void ChipSp0256::Lpc12::regdec()
{
  // amplituda a perioda; cnt = 0 → hned první pulz (opakování je +1)
  amp = (r[0] & 0x1F) << ((r[0] & 0xE0) >> 5);
  cnt = 0;
  per = r[1];

  // koeficienty z tabulky kvantování (datasheet SP0250)
  static const int16_t qtbl[128] = {
      0,   9,  17,  25,  33,  41,  49,  57,  65,  73,  81,  89,  97, 105, 113, 121,
    129, 137, 145, 153, 161, 169, 177, 185, 193, 201, 209, 217, 225, 233, 241, 249,
    257, 265, 273, 281, 289, 297, 301, 305, 309, 313, 317, 321, 325, 329, 333, 337,
    341, 345, 349, 353, 357, 361, 365, 369, 373, 377, 381, 385, 389, 393, 397, 401,
    405, 409, 413, 417, 421, 425, 427, 429, 431, 433, 435, 437, 439, 441, 443, 445,
    447, 449, 451, 453, 455, 457, 459, 461, 463, 465, 467, 469, 471, 473, 475, 477,
    479, 481, 482, 483, 484, 485, 486, 487, 488, 489, 490, 491, 492, 493, 494, 495,
    496, 497, 498, 499, 500, 501, 502, 503, 504, 505, 506, 507, 508, 509, 510, 511 };
  for (int i = 0; i < 6; i++) {
    const uint8_t xb = r[2 + 2 * i], xf = r[3 + 2 * i];
    bCoef[i] = (xb & 0x80) ? qtbl[0x7F & -xb] : (int16_t) -qtbl[xb];
    fCoef[i] = (xf & 0x80) ? qtbl[0x7F & -xf] : (int16_t) -qtbl[xf];
  }
  interp = r[14] || r[15];
}

// --- formát dat mikrosekvenceru (MAME, beze změny kromě názvů registrů) --------

#define CR(l,s,p,d,f,c5,ca)         \
    (                           \
      (((l)  & 15) <<  0) |   \
      (((s)  & 15) <<  4) |   \
      (((p)  & 15) <<  8) |   \
      (((d)  &  1) << 12) |   \
      (((f)  &  1) << 13) |   \
      (((c5) &  1) << 14) |   \
      (((ca) &  1) << 15)     \
    )

#define CR_DELTA  CR(0,0,0,1,0,0,0)
#define CR_FIELD  CR(0,0,0,0,1,0,0)
#define CR_CLR5   CR(0,0,0,0,0,1,0)
#define CR_CLRA   CR(0,0,0,0,0,0,1)
#define CR_LEN(x) ((x) & 15)
#define CR_SHF(x) (((x) >> 4) & 15)
#define CR_PRM(x) (((x) >> 8) & 15)

enum { SP_AM = 0, SP_PR, SP_B0, SP_F0, SP_B1, SP_F1, SP_B2, SP_F2, SP_B3, SP_F3, SP_B4, SP_F4, SP_B5, SP_F5, SP_IA, SP_IP };

static const uint16_t sp0256_datafmt[] =
{
  /* -------------------------------------------------------------------- */
  /*  OPCODE 1111: PAUSE                                                  */
  /* -------------------------------------------------------------------- */
  /*    0 */  CR( 0,  0,  0,  0,  0,  0,  1),     /*  Clear all   */

  /* -------------------------------------------------------------------- */
  /*  Opcode 0001: LOADALL                                                */
  /* -------------------------------------------------------------------- */
        /* All modes                */
  /*    1 */  CR( 8,  0,  SP_AM, 0,  0,  0,  1),     /*  Amplitude   */
  /*    2 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */
  /*    3 */  CR( 8,  0,  SP_B0, 0,  0,  0,  0),     /*  SP_B0          */
  /*    4 */  CR( 8,  0,  SP_F0, 0,  0,  0,  0),     /*  SP_F0          */
  /*    5 */  CR( 8,  0,  SP_B1, 0,  0,  0,  0),     /*  SP_B1          */
  /*    6 */  CR( 8,  0,  SP_F1, 0,  0,  0,  0),     /*  SP_F1          */
  /*    7 */  CR( 8,  0,  SP_B2, 0,  0,  0,  0),     /*  SP_B2          */
  /*    8 */  CR( 8,  0,  SP_F2, 0,  0,  0,  0),     /*  SP_F2          */
  /*    9 */  CR( 8,  0,  SP_B3, 0,  0,  0,  0),     /*  SP_B3          */
  /*   10 */  CR( 8,  0,  SP_F3, 0,  0,  0,  0),     /*  SP_F3          */
  /*   11 */  CR( 8,  0,  SP_B4, 0,  0,  0,  0),     /*  SP_B4          */
  /*   12 */  CR( 8,  0,  SP_F4, 0,  0,  0,  0),     /*  SP_F4          */
  /*   13 */  CR( 8,  0,  SP_B5, 0,  0,  0,  0),     /*  SP_B5          */
  /*   14 */  CR( 8,  0,  SP_F5, 0,  0,  0,  0),     /*  SP_F5          */
        /* Mode 01 and 11 only      */
  /*   15 */  CR( 8,  0,  SP_IA, 0,  0,  0,  0),     /*  Amp Interp  */
  /*   16 */  CR( 8,  0,  SP_IP, 0,  0,  0,  0),     /*  Pit Interp  */

  /* -------------------------------------------------------------------- */
  /*  Opcode 0100: LOAD_4                                                 */
  /* -------------------------------------------------------------------- */
        /* Mode 00 and 01           */
  /*   17 */  CR( 6,  2,  SP_AM, 0,  0,  0,  1),     /*  Amplitude   */
  /*   18 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */
  /*   19 */  CR( 4,  3,  SP_B3, 0,  0,  0,  0),     /*  SP_B3 (S=0)    */
  /*   20 */  CR( 6,  2,  SP_F3, 0,  0,  0,  0),     /*  SP_F3          */
  /*   21 */  CR( 7,  1,  SP_B4, 0,  0,  0,  0),     /*  SP_B4          */
  /*   22 */  CR( 6,  2,  SP_F4, 0,  0,  0,  0),     /*  SP_F4          */
        /* Mode 01 only             */
  /*   23 */  CR( 8,  0,  SP_B5, 0,  0,  0,  0),     /*  SP_B5          */
  /*   24 */  CR( 8,  0,  SP_F5, 0,  0,  0,  0),     /*  SP_F5          */

        /* Mode 10 and 11           */
  /*   25 */  CR( 6,  2,  SP_AM, 0,  0,  0,  1),     /*  Amplitude   */
  /*   26 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */
  /*   27 */  CR( 6,  1,  SP_B3, 0,  0,  0,  0),     /*  SP_B3 (S=0)    */
  /*   28 */  CR( 7,  1,  SP_F3, 0,  0,  0,  0),     /*  SP_F3          */
  /*   29 */  CR( 8,  0,  SP_B4, 0,  0,  0,  0),     /*  SP_B4          */
  /*   30 */  CR( 8,  0,  SP_F4, 0,  0,  0,  0),     /*  SP_F4          */
        /* Mode 11 only             */
  /*   31 */  CR( 8,  0,  SP_B5, 0,  0,  0,  0),     /*  SP_B5          */
  /*   32 */  CR( 8,  0,  SP_F5, 0,  0,  0,  0),     /*  SP_F5          */

  /* -------------------------------------------------------------------- */
  /*  Opcode 0110: SETMSB_6                                               */
  /* -------------------------------------------------------------------- */
        /* Mode 00 only             */
  /*   33 */  CR( 0,  0,  0,  0,  0,  1,  0),     /*  Clear 5     */
        /* Mode 00 and 01           */
  /*   34 */  CR( 6,  2,  SP_AM, 0,  0,  0,  0),     /*  Amplitude   */
  /*   35 */  CR( 6,  2,  SP_F3, 0,  1,  0,  0),     /*  SP_F3 (5 MSBs) */
  /*   36 */  CR( 6,  2,  SP_F4, 0,  1,  0,  0),     /*  SP_F4 (5 MSBs) */
        /* Mode 01 only             */
  /*   37 */  CR( 8,  0,  SP_F5, 0,  1,  0,  0),     /*  SP_F5 (5 MSBs) */

        /* Mode 10 only             */
  /*   38 */  CR( 0,  0,  0,  0,  0,  1,  0),     /*  Clear 5     */
        /* Mode 10 and 11           */
  /*   39 */  CR( 6,  2,  SP_AM, 0,  0,  0,  0),     /*  Amplitude   */
  /*   40 */  CR( 7,  1,  SP_F3, 0,  1,  0,  0),     /*  SP_F3 (6 MSBs) */
  /*   41 */  CR( 8,  0,  SP_F4, 0,  1,  0,  0),     /*  SP_F4 (6 MSBs) */
        /* Mode 11 only             */
  /*   42 */  CR( 8,  0,  SP_F5, 0,  1,  0,  0),     /*  SP_F5 (6 MSBs) */

  /*   43 */  0,  /* unused */
  /*   44 */  0,  /* unused */

  /* -------------------------------------------------------------------- */
  /*  Opcode 1001: DELTA_9                                                */
  /* -------------------------------------------------------------------- */
        /* Mode 00 and 01           */
  /*   45 */  CR( 4,  2,  SP_AM, 1,  0,  0,  0),     /*  Amplitude   */
  /*   46 */  CR( 5,  0,  SP_PR, 1,  0,  0,  0),     /*  Period      */
  /*   47 */  CR( 3,  4,  SP_B0, 1,  0,  0,  0),     /*  SP_B0 4 MSBs   */
  /*   48 */  CR( 3,  3,  SP_F0, 1,  0,  0,  0),     /*  SP_F0 5 MSBs   */
  /*   49 */  CR( 3,  4,  SP_B1, 1,  0,  0,  0),     /*  SP_B1 4 MSBs   */
  /*   50 */  CR( 3,  3,  SP_F1, 1,  0,  0,  0),     /*  SP_F1 5 MSBs   */
  /*   51 */  CR( 3,  4,  SP_B2, 1,  0,  0,  0),     /*  SP_B2 4 MSBs   */
  /*   52 */  CR( 3,  3,  SP_F2, 1,  0,  0,  0),     /*  SP_F2 5 MSBs   */
  /*   53 */  CR( 3,  3,  SP_B3, 1,  0,  0,  0),     /*  SP_B3 5 MSBs   */
  /*   54 */  CR( 4,  2,  SP_F3, 1,  0,  0,  0),     /*  SP_F3 6 MSBs   */
  /*   55 */  CR( 4,  1,  SP_B4, 1,  0,  0,  0),     /*  SP_B4 7 MSBs   */
  /*   56 */  CR( 4,  2,  SP_F4, 1,  0,  0,  0),     /*  SP_F4 6 MSBs   */
        /* Mode 01 only             */
  /*   57 */  CR( 5,  0,  SP_B5, 1,  0,  0,  0),     /*  SP_B5 8 MSBs   */
  /*   58 */  CR( 5,  0,  SP_F5, 1,  0,  0,  0),     /*  SP_F5 8 MSBs   */

        /* Mode 10 and 11           */
  /*   59 */  CR( 4,  2,  SP_AM, 1,  0,  0,  0),     /*  Amplitude   */
  /*   60 */  CR( 5,  0,  SP_PR, 1,  0,  0,  0),     /*  Period      */
  /*   61 */  CR( 4,  1,  SP_B0, 1,  0,  0,  0),     /*  SP_B0 7 MSBs   */
  /*   62 */  CR( 4,  2,  SP_F0, 1,  0,  0,  0),     /*  SP_F0 6 MSBs   */
  /*   63 */  CR( 4,  1,  SP_B1, 1,  0,  0,  0),     /*  SP_B1 7 MSBs   */
  /*   64 */  CR( 4,  2,  SP_F1, 1,  0,  0,  0),     /*  SP_F1 6 MSBs   */
  /*   65 */  CR( 4,  1,  SP_B2, 1,  0,  0,  0),     /*  SP_B2 7 MSBs   */
  /*   66 */  CR( 4,  2,  SP_F2, 1,  0,  0,  0),     /*  SP_F2 6 MSBs   */
  /*   67 */  CR( 4,  1,  SP_B3, 1,  0,  0,  0),     /*  SP_B3 7 MSBs   */
  /*   68 */  CR( 5,  1,  SP_F3, 1,  0,  0,  0),     /*  SP_F3 7 MSBs   */
  /*   69 */  CR( 5,  0,  SP_B4, 1,  0,  0,  0),     /*  SP_B4 8 MSBs   */
  /*   70 */  CR( 5,  0,  SP_F4, 1,  0,  0,  0),     /*  SP_F4 8 MSBs   */
        /* Mode 11 only             */
  /*   71 */  CR( 5,  0,  SP_B5, 1,  0,  0,  0),     /*  SP_B5 8 MSBs   */
  /*   72 */  CR( 5,  0,  SP_F5, 1,  0,  0,  0),     /*  SP_F5 8 MSBs   */

  /* -------------------------------------------------------------------- */
  /*  Opcode 1010: SETMSB_A                                               */
  /* -------------------------------------------------------------------- */
        /* Mode 00 only             */
  /*   73 */  CR( 0,  0,  0,  0,  0,  1,  0),     /*  Clear 5     */
        /* Mode 00 and 01           */
  /*   74 */  CR( 6,  2,  SP_AM, 0,  0,  0,  0),     /*  Amplitude   */
  /*   75 */  CR( 5,  3,  SP_F0, 0,  1,  0,  0),     /*  SP_F0 (5 MSBs) */
  /*   76 */  CR( 5,  3,  SP_F1, 0,  1,  0,  0),     /*  SP_F1 (5 MSBs) */
  /*   77 */  CR( 5,  3,  SP_F2, 0,  1,  0,  0),     /*  SP_F2 (5 MSBs) */

        /* Mode 10 only             */
  /*   78 */  CR( 0,  0,  0,  0,  0,  1,  0),     /*  Clear 5     */
        /* Mode 10 and 11           */
  /*   79 */  CR( 6,  2,  SP_AM, 0,  0,  0,  0),     /*  Amplitude   */
  /*   80 */  CR( 6,  2,  SP_F0, 0,  1,  0,  0),     /*  SP_F0 (6 MSBs) */
  /*   81 */  CR( 6,  2,  SP_F1, 0,  1,  0,  0),     /*  SP_F1 (6 MSBs) */
  /*   82 */  CR( 6,  2,  SP_F2, 0,  1,  0,  0),     /*  SP_F2 (6 MSBs) */

  /* -------------------------------------------------------------------- */
  /*  Opcode 0010: LOAD_2  Mode 00 and 10                                 */
  /*  Opcode 1100: LOAD_C  Mode 00 and 10                                 */
  /* -------------------------------------------------------------------- */
        /* LOAD_2, LOAD_C  Mode 00  */
  /*   83 */  CR( 6,  2,  SP_AM, 0,  0,  0,  1),     /*  Amplitude   */
  /*   84 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */
  /*   85 */  CR( 3,  4,  SP_B0, 0,  0,  0,  0),     /*  SP_B0 (S=0)    */
  /*   86 */  CR( 5,  3,  SP_F0, 0,  0,  0,  0),     /*  SP_F0          */
  /*   87 */  CR( 3,  4,  SP_B1, 0,  0,  0,  0),     /*  SP_B1 (S=0)    */
  /*   88 */  CR( 5,  3,  SP_F1, 0,  0,  0,  0),     /*  SP_F1          */
  /*   89 */  CR( 3,  4,  SP_B2, 0,  0,  0,  0),     /*  SP_B2 (S=0)    */
  /*   90 */  CR( 5,  3,  SP_F2, 0,  0,  0,  0),     /*  SP_F2          */
  /*   91 */  CR( 4,  3,  SP_B3, 0,  0,  0,  0),     /*  SP_B3 (S=0)    */
  /*   92 */  CR( 6,  2,  SP_F3, 0,  0,  0,  0),     /*  SP_F3          */
  /*   93 */  CR( 7,  1,  SP_B4, 0,  0,  0,  0),     /*  SP_B4          */
  /*   94 */  CR( 6,  2,  SP_F4, 0,  0,  0,  0),     /*  SP_F4          */
        /* LOAD_2 only              */
  /*   95 */  CR( 5,  0,  SP_IA, 0,  0,  0,  0),     /*  Ampl. Intr. */
  /*   96 */  CR( 5,  0,  SP_IP, 0,  0,  0,  0),     /*  Per. Intr.  */

        /* LOAD_2, LOAD_C  Mode 10  */
  /*   97 */  CR( 6,  2,  SP_AM, 0,  0,  0,  1),     /*  Amplitude   */
  /*   98 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */
  /*   99 */  CR( 6,  1,  SP_B0, 0,  0,  0,  0),     /*  SP_B0 (S=0)    */
  /*  100 */  CR( 6,  2,  SP_F0, 0,  0,  0,  0),     /*  SP_F0          */
  /*  101 */  CR( 6,  1,  SP_B1, 0,  0,  0,  0),     /*  SP_B1 (S=0)    */
  /*  102 */  CR( 6,  2,  SP_F1, 0,  0,  0,  0),     /*  SP_F1          */
  /*  103 */  CR( 6,  1,  SP_B2, 0,  0,  0,  0),     /*  SP_B2 (S=0)    */
  /*  104 */  CR( 6,  2,  SP_F2, 0,  0,  0,  0),     /*  SP_F2          */
  /*  105 */  CR( 6,  1,  SP_B3, 0,  0,  0,  0),     /*  SP_B3 (S=0)    */
  /*  106 */  CR( 7,  1,  SP_F3, 0,  0,  0,  0),     /*  SP_F3          */
  /*  107 */  CR( 8,  0,  SP_B4, 0,  0,  0,  0),     /*  SP_B4          */
  /*  108 */  CR( 8,  0,  SP_F4, 0,  0,  0,  0),     /*  SP_F4          */
        /* LOAD_2 only              */
  /*  109 */  CR( 5,  0,  SP_IA, 0,  0,  0,  0),     /*  Ampl. Intr. */
  /*  110 */  CR( 5,  0,  SP_IP, 0,  0,  0,  0),     /*  Per. Intr.  */

  /* -------------------------------------------------------------------- */
  /*  OPCODE 1101: DELTA_D                                                */
  /* -------------------------------------------------------------------- */
        /* Mode 00 and 01           */
  /*  111 */  CR( 4,  2,  SP_AM, 1,  0,  0,  0),     /*  Amplitude   */
  /*  112 */  CR( 5,  0,  SP_PR, 1,  0,  0,  0),     /*  Period      */
  /*  113 */  CR( 3,  3,  SP_B3, 1,  0,  0,  0),     /*  SP_B3 5 MSBs   */
  /*  114 */  CR( 4,  2,  SP_F3, 1,  0,  0,  0),     /*  SP_F3 6 MSBs   */
  /*  115 */  CR( 4,  1,  SP_B4, 1,  0,  0,  0),     /*  SP_B4 7 MSBs   */
  /*  116 */  CR( 4,  2,  SP_F4, 1,  0,  0,  0),     /*  SP_F4 6 MSBs   */
        /* Mode 01 only             */
  /*  117 */  CR( 5,  0,  SP_B5, 1,  0,  0,  0),     /*  SP_B5 8 MSBs   */
  /*  118 */  CR( 5,  0,  SP_F5, 1,  0,  0,  0),     /*  SP_F5 8 MSBs   */

        /* Mode 10 and 11           */
  /*  119 */  CR( 4,  2,  SP_AM, 1,  0,  0,  0),     /*  Amplitude   */
  /*  120 */  CR( 5,  0,  SP_PR, 1,  0,  0,  0),     /*  Period      */
  /*  121 */  CR( 4,  1,  SP_B3, 1,  0,  0,  0),     /*  SP_B3 7 MSBs   */
  /*  122 */  CR( 5,  1,  SP_F3, 1,  0,  0,  0),     /*  SP_F3 7 MSBs   */
  /*  123 */  CR( 5,  0,  SP_B4, 1,  0,  0,  0),     /*  SP_B4 8 MSBs   */
  /*  124 */  CR( 5,  0,  SP_F4, 1,  0,  0,  0),     /*  SP_F4 8 MSBs   */
        /* Mode 11 only             */
  /*  125 */  CR( 5,  0,  SP_B5, 1,  0,  0,  0),     /*  SP_B5 8 MSBs   */
  /*  126 */  CR( 5,  0,  SP_F5, 1,  0,  0,  0),     /*  SP_F5 8 MSBs   */

  /* -------------------------------------------------------------------- */
  /*  OPCODE 1110: LOAD_E                                                 */
  /* -------------------------------------------------------------------- */
  /*  127 */  CR( 6,  2,  SP_AM, 0,  0,  0,  0),     /*  Amplitude   */
  /*  128 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */

  /* -------------------------------------------------------------------- */
  /*  Opcode 0010: LOAD_2  Mode 01 and 11                                 */
  /*  Opcode 1100: LOAD_C  Mode 01 and 11                                 */
  /* -------------------------------------------------------------------- */
        /* LOAD_2, LOAD_C  Mode 01  */
  /*  129 */  CR( 6,  2,  SP_AM, 0,  0,  0,  1),     /*  Amplitude   */
  /*  130 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */
  /*  131 */  CR( 3,  4,  SP_B0, 0,  0,  0,  0),     /*  SP_B0 (S=0)    */
  /*  132 */  CR( 5,  3,  SP_F0, 0,  0,  0,  0),     /*  SP_F0          */
  /*  133 */  CR( 3,  4,  SP_B1, 0,  0,  0,  0),     /*  SP_B1 (S=0)    */
  /*  134 */  CR( 5,  3,  SP_F1, 0,  0,  0,  0),     /*  SP_F1          */
  /*  135 */  CR( 3,  4,  SP_B2, 0,  0,  0,  0),     /*  SP_B2 (S=0)    */
  /*  136 */  CR( 5,  3,  SP_F2, 0,  0,  0,  0),     /*  SP_F2          */
  /*  137 */  CR( 4,  3,  SP_B3, 0,  0,  0,  0),     /*  SP_B3 (S=0)    */
  /*  138 */  CR( 6,  2,  SP_F3, 0,  0,  0,  0),     /*  SP_F3          */
  /*  139 */  CR( 7,  1,  SP_B4, 0,  0,  0,  0),     /*  SP_B4          */
  /*  140 */  CR( 6,  2,  SP_F4, 0,  0,  0,  0),     /*  SP_F4          */
  /*  141 */  CR( 8,  0,  SP_B5, 0,  0,  0,  0),     /*  SP_B5          */
  /*  142 */  CR( 8,  0,  SP_F5, 0,  0,  0,  0),     /*  SP_F5          */
        /* LOAD_2 only              */
  /*  143 */  CR( 5,  0,  SP_IA, 0,  0,  0,  0),     /*  Ampl. Intr. */
  /*  144 */  CR( 5,  0,  SP_IP, 0,  0,  0,  0),     /*  Per. Intr.  */

        /* LOAD_2, LOAD_C  Mode 11  */
  /*  145 */  CR( 6,  2,  SP_AM, 0,  0,  0,  1),     /*  Amplitude   */
  /*  146 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */
  /*  147 */  CR( 6,  1,  SP_B0, 0,  0,  0,  0),     /*  SP_B0 (S=0)    */
  /*  148 */  CR( 6,  2,  SP_F0, 0,  0,  0,  0),     /*  SP_F0          */
  /*  149 */  CR( 6,  1,  SP_B1, 0,  0,  0,  0),     /*  SP_B1 (S=0)    */
  /*  150 */  CR( 6,  2,  SP_F1, 0,  0,  0,  0),     /*  SP_F1          */
  /*  151 */  CR( 6,  1,  SP_B2, 0,  0,  0,  0),     /*  SP_B2 (S=0)    */
  /*  152 */  CR( 6,  2,  SP_F2, 0,  0,  0,  0),     /*  SP_F2          */
  /*  153 */  CR( 6,  1,  SP_B3, 0,  0,  0,  0),     /*  SP_B3 (S=0)    */
  /*  154 */  CR( 7,  1,  SP_F3, 0,  0,  0,  0),     /*  SP_F3          */
  /*  155 */  CR( 8,  0,  SP_B4, 0,  0,  0,  0),     /*  SP_B4          */
  /*  156 */  CR( 8,  0,  SP_F4, 0,  0,  0,  0),     /*  SP_F4          */
  /*  157 */  CR( 8,  0,  SP_B5, 0,  0,  0,  0),     /*  SP_B5          */
  /*  158 */  CR( 8,  0,  SP_F5, 0,  0,  0,  0),     /*  SP_F5          */
        /* LOAD_2 only              */
  /*  159 */  CR( 5,  0,  SP_IA, 0,  0,  0,  0),     /*  Ampl. Intr. */
  /*  160 */  CR( 5,  0,  SP_IP, 0,  0,  0,  0),     /*  Per. Intr.  */

  /* -------------------------------------------------------------------- */
  /*  Opcode 0011: SETMSB_3                                               */
  /*  Opcode 0101: SETMSB_5                                               */
  /* -------------------------------------------------------------------- */
        /* Mode 00 only             */
  /*  161 */  CR( 0,  0,  0,  0,  0,  1,  0),     /*  Clear 5     */
        /* Mode 00 and 01           */
  /*  162 */  CR( 6,  2,  SP_AM, 0,  0,  0,  0),     /*  Amplitude   */
  /*  163 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */
  /*  164 */  CR( 5,  3,  SP_F0, 0,  1,  0,  0),     /*  SP_F0 (5 MSBs) */
  /*  165 */  CR( 5,  3,  SP_F1, 0,  1,  0,  0),     /*  SP_F1 (5 MSBs) */
  /*  166 */  CR( 5,  3,  SP_F2, 0,  1,  0,  0),     /*  SP_F2 (5 MSBs) */
        /* SETMSB_3 only            */
  /*  167 */  CR( 5,  0,  SP_IA, 0,  0,  0,  0),     /*  Ampl. Intr. */
  /*  168 */  CR( 5,  0,  SP_IP, 0,  0,  0,  0),     /*  Per. Intr.  */

        /* Mode 10 only             */
  /*  169 */  CR( 0,  0,  0,  0,  0,  1,  0),     /*  Clear 5     */
        /* Mode 10 and 11           */
  /*  170 */  CR( 6,  2,  SP_AM, 0,  0,  0,  0),     /*  Amplitude   */
  /*  171 */  CR( 8,  0,  SP_PR, 0,  0,  0,  0),     /*  Period      */
  /*  172 */  CR( 6,  2,  SP_F0, 0,  1,  0,  0),     /*  SP_F0 (6 MSBs) */
  /*  173 */  CR( 6,  2,  SP_F1, 0,  1,  0,  0),     /*  SP_F1 (6 MSBs) */
  /*  174 */  CR( 6,  2,  SP_F2, 0,  1,  0,  0),     /*  SP_F2 (6 MSBs) */
        /* SETMSB_3 only            */
  /*  175 */  CR( 5,  0,  SP_IA, 0,  0,  0,  0),     /*  Ampl. Intr. */
  /*  176 */  CR( 5,  0,  SP_IP, 0,  0,  0,  0),     /*  Per. Intr.  */
};

static const int16_t sp0256_df_idx[16 * 8] =
{
  /*  OPCODE 0000 */      -1, -1,     -1, -1,     -1, -1,     -1, -1,
  /*  OPCODE 1000 */      -1, -1,     -1, -1,     -1, -1,     -1, -1,
  /*  OPCODE 0100 */      17, 22,     17, 24,     25, 30,     25, 32,
  /*  OPCODE 1100 */      83, 94,     129,142,    97, 108,    145,158,
  /*  OPCODE 0010 */      83, 96,     129,144,    97, 110,    145,160,
  /*  OPCODE 1010 */      73, 77,     74, 77,     78, 82,     79, 82,
  /*  OPCODE 0110 */      33, 36,     34, 37,     38, 41,     39, 42,
  /*  OPCODE 1110 */      127,128,    127,128,    127,128,    127,128,
  /*  OPCODE 0001 */      1,  14,     1,  16,     1,  14,     1,  16,
  /*  OPCODE 1001 */      45, 56,     45, 58,     59, 70,     59, 72,
  /*  OPCODE 0101 */      161,166,    162,166,    169,174,    170,174,
  /*  OPCODE 1101 */      111,116,    111,118,    119,124,    119,126,
  /*  OPCODE 0011 */      161,168,    162,168,    169,176,    170,176,
  /*  OPCODE 1011 */      -1, -1,     -1, -1,     -1, -1,     -1, -1,
  /*  OPCODE 0111 */      -1, -1,     -1, -1,     -1, -1,     -1, -1,
  /*  OPCODE 1111 */      0,  0,      0,  0,      0,  0,      0,  0
};

static inline uint32_t bitrev32(uint32_t val)
{
  val = ((val & 0xFFFF0000) >> 16) | ((val & 0x0000FFFF) << 16);
  val = ((val & 0xFF00FF00) >> 8) | ((val & 0x00FF00FF) << 8);
  val = ((val & 0xF0F0F0F0) >> 4) | ((val & 0x0F0F0F0F) << 4);
  val = ((val & 0xCCCCCCCC) >> 2) | ((val & 0x33333333) << 2);
  val = ((val & 0xAAAAAAAA) >> 1) | ((val & 0x55555555) << 1);
  return val;
}

// --- život čipu -----------------------------------------------------------------

ChipSp0256::ChipSp0256(uint32_t clock)
{
  m_clock = clock ? clock : 3120000;
  m_queuePos = 0;
  m_pitchPer = 0;
  reset();
  setRate(m_rate);
}

void ChipSp0256::setClock(uint32_t hz)
{
  m_clock = hz ? hz : 3120000;
  resetResampler();
}

void ChipSp0256::reset()
{
  memset(&m_filt, 0, sizeof(m_filt));
  m_halted = 1;
  m_filt.rpt = -1;
  m_filt.rng = 1;
  m_lrq = 1;
  m_ald = 0;
  m_pc = 0;
  m_stack = 0;
  m_mode = 0;
  m_page = 0x1000 << 3;
  m_silent = 1;
  m_last = 0;
  m_filt.perOverride = m_pitchPer ? m_pitchPer - 1 : 0;   // pulz každých per + 1 vzorků
}

void ChipSp0256::writeMemory(uint32_t space, uint32_t addr, const uint8_t * data, size_t size)
{
  (void) space;
  if (!data || !size || addr + size > 0x10000)
    return;
  if (m_rom.size() < addr + size)
    m_rom.resize(addr + size, 0);
  memcpy(&m_rom[addr], data, size);
}

uint8_t ChipSp0256::romByte(int idx) const
{
  idx &= 0xFFFF;
  return (size_t) idx < m_rom.size() ? m_rom[idx] : 0;
}

// --- mikrosekvencer -------------------------------------------------------------

uint32_t ChipSp0256::getb(int len)
{
  const int idx0 = m_pc >> 3;
  const int idx1 = (m_pc + 8) >> 3;
  const uint32_t d0 = romByte(idx0);
  const uint32_t d1 = romByte(idx1);
  uint32_t data = ((d1 << 8) | d0) >> (m_pc & 7);
  m_pc += len;
  return data & ((1u << len) - 1);
}

void ChipSp0256::micro()
{
  // instrukce, dokud filtr nemá co hrát (opakování) nebo RTS na 0 nezastaví
  while (m_filt.rpt <= 0) {
    if (m_halted && !m_lrq) {   // čeká nový allofon v ALD
      m_pc = m_ald | (0x1000 << 3);
      m_halted = 0;
      m_lrq = 1;
      m_ald = 0;
      for (int i = 0; i < 16; i++)
        m_filt.r[i] = 0;
    }
    if (m_halted) {
      m_filt.rpt = 1;
      m_lrq = 1;
      m_ald = 0;
      for (int i = 0; i < 16; i++)
        m_filt.r[i] = 0;
      return;
    }

    const uint8_t immed4 = (uint8_t) getb(4);
    const uint8_t opcode = (uint8_t) getb(4);
    int repeat = 0;
    int ctrlXfer = 0;

    switch (opcode) {
      case 0x0:   // RTS / SETPAGE
        if (immed4) {
          m_page = bitrev32(immed4) >> 13;
        } else {
          const uint32_t btrg = (uint32_t) m_stack;
          m_stack = 0;
          if (!btrg) {        // HLT
            m_halted = 1;
            m_pc = 0;
          } else {
            m_pc = (int) btrg;
          }
          ctrlXfer = 1;
        }
        break;
      case 0xE:   // JMP
      case 0xD: { // JSR
        const uint32_t btrg = m_page | (bitrev32(immed4) >> 17) | (bitrev32(getb(8)) >> 21);
        ctrlXfer = 1;
        if (opcode == 0xD)
          m_stack = (m_pc + 7) & ~7;
        m_pc = (int) btrg;
        break;
      }
      case 0x1:   // SETMODE
        m_mode = ((immed4 & 8) >> 2) | (immed4 & 4) | ((immed4 & 3) << 4);
        break;
      default:    // LOAD*, SETMSB*, DELTA*, PAUSE
        repeat = immed4 | (m_mode & 0x30);
        break;
    }
    if (opcode != 1) m_mode &= 0xF;

    if (ctrlXfer)
      continue;   // (FIFO SPB640 se neemuluje)
    if (!repeat)
      continue;

    m_filt.rpt = repeat + 1;

    int i = (opcode << 3) | (m_mode & 6);
    const int idx0 = sp0256_df_idx[i++];
    const int idx1 = sp0256_df_idx[i];
    if (idx0 < 0 || idx1 < idx0)
      continue;

    for (i = idx0; i <= idx1; i++) {
      const uint16_t cr = sp0256_datafmt[i];
      const int len = CR_LEN(cr);
      const int shf = CR_SHF(cr);
      const int prm = CR_PRM(cr);
      const int clra = cr & CR_CLRA;
      const int clr5 = cr & CR_CLR5;
      const int delta = cr & CR_DELTA;
      const int field = cr & CR_FIELD;
      int8_t value = 0;

      if (clra) {
        for (int j = 0; j < 16; j++)
          m_filt.r[j] = 0;
        m_silent = 1;
      }
      if (clr5)
        m_filt.r[SP_B5] = m_filt.r[SP_F5] = 0;
      if (!len)
        continue;

      value = (int8_t) getb(len);
      if (delta && (value & (1 << (len - 1))))   // znaménkové rozšíření
        value = (int8_t) (value | -(1 << len));   // ACRSynth: was (-1 << len), UB warning
      if (shf)
        value = (int8_t) (value << shf);
      m_silent = 0;

      if (field) {            // nahradit pole
        m_filt.r[prm] &= (uint8_t) ~(~0u << shf);
        m_filt.r[prm] |= (uint8_t) value;
        continue;
      }
      if (delta) {            // přičíst změnu
        m_filt.r[prm] = (uint8_t) (m_filt.r[prm] + value);
        continue;
      }
      m_filt.r[prm] = (uint8_t) value;
    }

    if (opcode == 0xF) {      // PAUSE: ekvivalentní perioda
      m_silent = 1;
      m_filt.r[1] = PER_PAUSE;
    }
    m_filt.regdec();
    break;
  }
}

// --- sběrnice a výstup ----------------------------------------------------------

void ChipSp0256::write(uint32_t reg, uint8_t value)
{
  (void) reg;
  if (!m_lrq)
    return;   // zaneprázdněn – zápis se zahodí
  m_lrq = 0;
  m_ald = value << 4;
}

uint8_t ChipSp0256::read(uint32_t reg)
{
  (void) reg;
  const int sby = (m_halted && m_lrq && m_filt.rpt <= 1) ? 1 : 0;
  return (uint8_t) ((m_lrq << 7) | (sby << 6));
}

int16_t ChipSp0256::nextSample()
{
  feed();
  if (m_halted && m_lrq) {   // stojí a nic nečeká (micro běží jen po dohrání filtru)
    m_last = 0;
    return 0;
  }
  // několik pokusů: vypršené opakování přepne mikrosekvencer na další instrukci
  for (int tries = 0; tries < 64; ++tries) {
    if (m_filt.rpt <= 0)
      micro();
    if (m_silent && m_filt.rpt <= 0) {
      m_last = 0;
      return 0;
    }
    int16_t s;
    if (m_filt.update(&s)) {
      // výstup čipu je slabý (8bitový DAC, MAME stejně) – zesílit 4x s ořezem
      int32_t v = (int32_t) s * 4;
      if (v > 32767) v = 32767;
      if (v < -32768) v = -32768;
      m_last = (int16_t) v;
      return m_last;
    }
  }
  m_last = 0;
  return 0;
}

void ChipSp0256::feed()
{
  if (m_queuePos < m_queue.size() && m_lrq)
    write(0, m_queue[m_queuePos++]);
}

void ChipSp0256::speakAllophones(const uint8_t * codes, size_t count)
{
  m_queue.assign(codes, codes + count);
  m_queuePos = 0;
  feed();
}

float ChipSp0256::setPitch(float hz)
{
  // perioda pulzů v celých vzorcích čipu (10 kHz), 8..255 = 39..1250 Hz
  if (hz <= 0.0f) {
    m_pitchPer = 0;
  } else {
    int per = (int) ((float) nativeRate() / hz + 0.5f);
    m_pitchPer = per < 8 ? 8 : (per > 255 ? 255 : per);
  }
  m_filt.perOverride = m_pitchPer ? m_pitchPer - 1 : 0;   // pulz každých per + 1 vzorků
  return m_pitchPer ? (float) nativeRate() / (float) m_pitchPer : 0.0f;
}

bool ChipSp0256::replaceLatched(uint8_t code)
{
  if (m_lrq)
    return false;
  m_ald = code << 4;
  return true;
}

bool ChipSp0256::busy() const
{
  if (m_queuePos < m_queue.size())
    return true;
  return !(m_halted && m_lrq);
}

void ChipSp0256::stopSpeech()
{
  m_queue.clear();
  m_queuePos = 0;
  reset();
}

int ChipSp0256::channelLevel(int ch) const
{
  (void) ch;
  if (m_halted || m_silent || m_filt.amp <= 0)
    return 0;
  int l = 0;
  for (int a = m_filt.amp; a > 0; a >>= 1) ++l;   // log2 amplitudy
  return l > 15 ? 15 : l;
}

double ChipSp0256::channelFrequency(int ch) const
{
  (void) ch;
  if (m_halted || m_silent || m_filt.per == 0)
    return 0.0;
  return (double) nativeRate() / m_filt.per;
}

}  // namespace sound
}  // namespace acr
