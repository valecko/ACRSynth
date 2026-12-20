// =============================================================================
//  ChipTms5220.cpp – TMS5220 / 5220C / 5200 a řada TMS51xx (viz ChipTms5220.h)
// =============================================================================
//  Port z MAME tms5220.cpp (BSD-3-Clause, Frank Palazzolo, Aaron Giles,
//  Jonathan Gevaryahu, Raphael Nabet, Couriersud, Michael Zapf). Zachováno:
//  parsování rámců, interpolace po podcyklech (bez „PERFECT_INTERPOLATION_
//  HACK“), FAST_START_HACK, LFSR 20× za vzorek, mřížkový filtr, ořez na
//  analogový výstup. Vynecháno: časování /READY a /RS /WS (zápis je okamžitý,
//  jako MAME bez m_true_timing), přerušení.
//  Řada TMS51xx podle MAME tms5110.cpp: stejný generátor, jiné tabulky
//  (tms5110r.hxx), výška 5 bitů, bez zákazu interpolace neznělý → ticho,
//  příkazy přes piny CTL (bez Read and Branch a Output).
//  Řečová ROM: zjednodušený model TMS6100 (5 nibblů adresy, čtení bitů od
//  nejnižšího, bez Read and Branch).
//  ACRSynth: definice Coeffs v hlavičce, perioda zpěvu (setPitch, step),
//  appendExternal().
// =============================================================================
#include "synth/speech/chiptms5220.h"

#include <cstddef>
#include <string.h>

namespace acr {
namespace sound {

// --- tabulky (MAME tms5110r.hxx) ----------------------------------------------

#define TI_028X_LATER_ENERGY \
  { 0, 1, 2, 3, 4, 6, 8, 11, 16, 23, 33, 47, 63, 85, 114, 0 }
#define TI_0280_PATENT_ENERGY \
  { 0, 0, 1, 1, 2, 3, 5, 7, 10, 15, 21, 30, 43, 61, 86, 0 }

// Chirp (buzení znělých rámců)
static const int8_t s_chirpLater[52] = {   // TMS5110A, 5200, 5220
  0x00, 0x03, 0x0f, 0x28, 0x4c, 0x6c, 0x71, 0x50,
  0x25, 0x26, 0x4c, 0x44, 0x1a, 0x32, 0x3b, 0x13,
  0x37, 0x1a, 0x25, 0x1f, 0x1d, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00 };
#define C8(x) ((int8_t) (x))
static const int8_t s_chirpPatent[52] = {  // TMC0281 / TMC0281D (Speak & Spell)
  C8(0x00), C8(0x2a), C8(0xd4), C8(0x32), C8(0xb2), C8(0x12), C8(0x25), C8(0x14),
  C8(0x02), C8(0xe1), C8(0xc5), C8(0x02), C8(0x5f), C8(0x5a), C8(0x05), C8(0x0f),
  C8(0x26), C8(0xfc), C8(0xa5), C8(0xa5), C8(0xd6), C8(0xdd), C8(0xdc), C8(0xfc),
  C8(0x25), C8(0x2b), C8(0x22), C8(0x21), C8(0x0f), C8(0xff), C8(0xf8), C8(0xee),
  C8(0xed), C8(0xef), C8(0xf7), C8(0xf6), C8(0xfa), C8(0x00), C8(0x03), C8(0x02),
  C8(0x01), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
static const int8_t s_chirp2801[52] = {    // CD2801 (Speak & Math)
  C8(0x00), C8(0x2b), C8(0xd4), C8(0x33), C8(0xb3), C8(0x12), C8(0x25), C8(0x14),
  C8(0x02), C8(0xe2), C8(0xc6), C8(0x03), C8(0x60), C8(0x5b), C8(0x05), C8(0x0f),
  C8(0x26), C8(0xfc), C8(0xa6), C8(0xa5), C8(0xd6), C8(0xdd), C8(0xdd), C8(0xfd),
  C8(0x25), C8(0x2b), C8(0x23), C8(0x22), C8(0x0f), C8(0xff), C8(0xf8), C8(0xef),
  C8(0xed), C8(0xef), C8(0xf7), C8(0xf7), C8(0xfa), C8(0x01), C8(0x04), C8(0x03),
  C8(0x01), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
#undef C8

// výška tónu řady 51xx (5 bitů)
#define TI_0280_2801_PATENT_PITCH \
  {   0,  41,  43,  45,  47,  49,  51,  53,  55,  58,  60,  63,  66,  70,  73,  76, \
     79,  83,  87,  90,  94,  99, 103, 107, 112, 118, 123, 129, 134, 140, 147, 153 }
#define TI_5110_PITCH \
  {   0,  15,  16,  17,  19,  21,  22,  25,  26,  29,  32,  36,  40,  42,  46,  50, \
     55,  60,  64,  68,  72,  76,  80,  84,  86,  93, 101, 110, 120, 132, 144, 159 }

#define TI_0280_PATENT_LPC { \
    { -501, -497, -493, -488, -480, -471, -460, -446, -427, -405, -378, -344, -305, -259, -206, -148, \
       -86,  -21,   45,  110,  171,  227,  277,  320,  357,  388,  413,  434,  451,  464,  474,  498 }, \
    { -349, -328, -305, -280, -252, -223, -192, -158, -124,  -88,  -51,  -14,   23,   60,   97,  133, \
       167,  199,  230,  259,  286,  310,  333,  354,  372,  389,  404,  417,  429,  439,  449,  506 }, \
    { -397, -365, -327, -282, -229, -170, -104,  -36,   35,  104,  169,  228,  281,  326,  364,  396 }, \
    { -369, -334, -293, -245, -191, -131,  -67,   -1,   64,  128,  188,  243,  291,  332,  367,  397 }, \
    { -319, -286, -250, -211, -168, -122,  -74,  -25,   24,   73,  121,  167,  210,  249,  285,  318 }, \
    { -290, -252, -209, -163, -114,  -62,   -9,   44,   97,  147,  194,  238,  278,  313,  344,  371 }, \
    { -291, -256, -216, -174, -128,  -80,  -31,   19,   69,  117,  163,  206,  246,  283,  316,  345 }, \
    { -218, -133,  -38,   59,  152,  235,  305,  361 }, \
    { -226, -157,  -82,   -3,   76,  151,  220,  280 }, \
    { -179, -122,  -61,    1,   62,  123,  179,  231 }, }

// TMS5220 / TMS5220C
static const struct ChipTms5220::Coeffs s_tms5220 = {
  TI_028X_LATER_ENERGY,
  {   0,  15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,
     30,  31,  32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  44,  46,  48,
     50,  52,  53,  56,  58,  60,  62,  65,  68,  70,  72,  76,  78,  80,  84,  86,
     91,  94,  98, 101, 105, 109, 114, 118, 122, 127, 132, 137, 142, 148, 153, 159 },
  {
    { -501, -498, -497, -495, -493, -491, -488, -482, -478, -474, -469, -464, -459, -452, -445, -437,
      -412, -380, -339, -288, -227, -158,  -81,   -1,   80,  157,  226,  287,  337,  379,  411,  436 },
    { -328, -303, -274, -244, -211, -175, -138,  -99,  -59,  -18,   24,   64,  105,  143,  180,  215,
       248,  278,  306,  331,  354,  374,  392,  408,  422,  435,  445,  455,  463,  470,  476,  506 },
    { -441, -387, -333, -279, -225, -171, -117,  -63,   -9,   45,   98,  152,  206,  260,  314,  368 },
    { -328, -273, -217, -161, -106,  -50,    5,   61,  116,  172,  228,  283,  339,  394,  450,  506 },
    { -328, -282, -235, -189, -142,  -96,  -50,   -3,   43,   90,  136,  182,  229,  275,  322,  368 },
    { -256, -212, -168, -123,  -79,  -35,   10,   54,   98,  143,  187,  232,  276,  320,  365,  409 },
    { -308, -260, -212, -164, -117,  -69,  -21,   27,   75,  122,  170,  218,  266,  314,  361,  409 },
    { -256, -161,  -66,   29,  124,  219,  314,  409 },
    { -256, -176,  -96,  -15,   65,  146,  226,  307 },
    { -205, -132,  -59,   14,   87,  160,  234,  307 },
  },
  { 5, 5, 4, 4, 4, 4, 4, 3, 3, 3 },
  6, s_chirpLater,
};

// TMS5200 / CD2501E (TMC0285, TI-99/4A)
static const struct ChipTms5220::Coeffs s_tms5200 = {
  TI_028X_LATER_ENERGY,
  {   0,  14,  15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,
     29,  30,  31,  32,  34,  36,  38,  40,  41,  43,  45,  48,  49,  51,  54,  55,
     57,  60,  62,  64,  68,  72,  74,  76,  81,  85,  87,  90,  96,  99, 103, 107,
    112, 117, 122, 127, 133, 139, 145, 151, 157, 164, 171, 178, 186, 194, 202, 211 },
  {
    { -501, -498, -495, -490, -485, -478, -469, -459, -446, -431, -412, -389, -362, -331, -295, -253,
      -207, -156, -102,  -45,   13,   70,  126,  179,  228,  272,  311,  345,  374,  399,  420,  437 },
    { -376, -357, -335, -312, -286, -258, -227, -195, -161, -124,  -87,  -49,  -10,   29,   68,  106,
       143,  178,  212,  243,  272,  299,  324,  346,  366,  384,  400,  414,  427,  438,  448,  506 },
    { -407, -381, -349, -311, -268, -218, -162, -102,  -39,   25,   89,  149,  206,  257,  302,  341 },
    { -290, -252, -209, -163, -114,  -62,   -9,   44,   97,  147,  194,  238,  278,  313,  344,  371 },
    { -318, -283, -245, -202, -156, -107,  -56,   -3,   49,  101,  150,  196,  239,  278,  313,  344 },
    { -193, -152, -109,  -65,  -20,   26,   71,  115,  158,  198,  235,  270,  301,  330,  355,  377 },
    { -254, -218, -180, -140,  -97,  -53,   -8,   36,   81,  124,  165,  204,  240,  274,  304,  332 },
    { -205, -112,  -10,   92,  187,  269,  336,  387 },
    { -249, -183, -110,  -32,   48,  126,  198,  261 },
    { -190, -133,  -73,  -10,   53,  115,  173,  227 },
  },
  { 5, 5, 4, 4, 4, 4, 4, 3, 3, 3 },
  6, s_chirpLater,
};

// TMS5100 / TMC0281 (Speak & Spell 1978)
static const struct ChipTms5220::Coeffs s_tmc0281 = {
  TI_0280_PATENT_ENERGY, TI_0280_2801_PATENT_PITCH, TI_0280_PATENT_LPC,
  { 5, 5, 4, 4, 4, 4, 4, 3, 3, 3 }, 5, s_chirpPatent,
};
// TMS5100A / TMC0281D (pozdější Speak & Spell)
static const struct ChipTms5220::Coeffs s_tmc0281d = {
  TI_028X_LATER_ENERGY, TI_0280_2801_PATENT_PITCH, TI_0280_PATENT_LPC,
  { 5, 5, 4, 4, 4, 4, 4, 3, 3, 3 }, 5, s_chirpPatent,
};
// CD2801 (Speak & Math): tabulky K jako TMS5200, výška tónu 51xx
static const struct ChipTms5220::Coeffs s_cd2801 = {
  TI_028X_LATER_ENERGY, TI_0280_2801_PATENT_PITCH,
  {
    { -501, -498, -495, -490, -485, -478, -469, -459, -446, -431, -412, -389, -362, -331, -295, -253,
      -207, -156, -102,  -45,   13,   70,  126,  179,  228,  272,  311,  345,  374,  399,  420,  437 },
    { -376, -357, -335, -312, -286, -258, -227, -195, -161, -124,  -87,  -49,  -10,   29,   68,  106,
       143,  178,  212,  243,  272,  299,  324,  346,  366,  384,  400,  414,  427,  438,  448,  506 },
    { -407, -381, -349, -311, -268, -218, -162, -102,  -39,   25,   89,  149,  206,  257,  302,  341 },
    { -290, -252, -209, -163, -114,  -62,   -9,   44,   97,  147,  194,  238,  278,  313,  344,  371 },
    { -318, -283, -245, -202, -156, -107,  -56,   -3,   49,  101,  150,  196,  239,  278,  313,  344 },
    { -193, -152, -109,  -65,  -20,   26,   71,  115,  158,  198,  235,  270,  301,  330,  355,  377 },
    { -254, -218, -180, -140,  -97,  -53,   -8,   36,   81,  124,  165,  204,  240,  274,  304,  332 },
    { -205, -112,  -10,   92,  187,  269,  336,  387 },
    { -249, -183, -110,  -32,   48,  126,  198,  261 },
    { -190, -133,  -73,  -10,   53,  115,  173,  227 },
  },
  { 5, 5, 4, 4, 4, 4, 4, 3, 3, 3 }, 5, s_chirp2801,
};
// TMS5110A: tabulky K jako TMS5220, výška tónu 5110
static const struct ChipTms5220::Coeffs s_tms5110a = {
  TI_028X_LATER_ENERGY, TI_5110_PITCH,
  {
    { -501, -498, -497, -495, -493, -491, -488, -482, -478, -474, -469, -464, -459, -452, -445, -437,
      -412, -380, -339, -288, -227, -158,  -81,   -1,   80,  157,  226,  287,  337,  379,  411,  436 },
    { -328, -303, -274, -244, -211, -175, -138,  -99,  -59,  -18,   24,   64,  105,  143,  180,  215,
       248,  278,  306,  331,  354,  374,  392,  408,  422,  435,  445,  455,  463,  470,  476,  506 },
    { -441, -387, -333, -279, -225, -171, -117,  -63,   -9,   45,   98,  152,  206,  260,  314,  368 },
    { -328, -273, -217, -161, -106,  -50,    5,   61,  116,  172,  228,  283,  339,  394,  450,  506 },
    { -328, -282, -235, -189, -142,  -96,  -50,   -3,   43,   90,  136,  182,  229,  275,  322,  368 },
    { -256, -212, -168, -123,  -79,  -35,   10,   54,   98,  143,  187,  232,  276,  320,  365,  409 },
    { -308, -260, -212, -164, -117,  -69,  -21,   27,   75,  122,  170,  218,  266,  314,  361,  409 },
    { -256, -161,  -66,   29,  124,  219,  314,  409 },
    { -256, -176,  -96,  -15,   65,  146,  226,  307 },
    { -205, -132,  -59,   14,   87,  160,  234,  307 },
  },
  { 5, 5, 4, 4, 4, 4, 4, 3, 3, 3 }, 5, s_chirpLater,
};

static const ChipTms5220::Coeffs * coeffsFor(ChipTms5220::Variant v)
{
  switch (v) {
    case ChipTms5220::TMS5200:  return &s_tms5200;
    case ChipTms5220::TMS5100:  return &s_tmc0281;
    case ChipTms5220::TMS5100A: return &s_tmc0281d;
    case ChipTms5220::CD2801:   return &s_cd2801;
    case ChipTms5220::TMS5110A: return &s_tms5110a;
    default:                    return &s_tms5220;
  }
}

// posun interpolace podle IP
static const uint8_t s_interpShift[8] = { 0, 3, 3, 3, 2, 2, 1, 1 };

// počáteční IP podle rychlosti (TMS5220C), jinak 0
static const uint8_t s_reload[4] = { 0, 2, 4, 6 };

static const uint8_t NoCommand = 0xFF;

// --- život čipu ----------------------------------------------------------------

ChipTms5220::ChipTms5220(Variant variant, uint32_t clock)
  : m_variant(variant), m_coeff(coeffsFor(variant))
{
  m_clock = clock ? clock : 640000;
  m_vsmAddr = 0;
  m_vsmNibbles = 0;
  m_vsmBit = 0;
  m_extPos = 0;
  m_extBit = 0;
  m_extActive = false;
  reset();
  setRate(m_rate);
}

const char * ChipTms5220::name() const
{
  switch (m_variant) {
    case TMS5220C: return "TMS5220C";
    case TMS5200:  return "TMS5200";
    case TMS5100:  return "TMS5100";
    case TMS5100A: return "TMS5100A";
    case CD2801:   return "CD2801";
    case TMS5110A: return "TMS5110A";
    default:       return "TMS5220";
  }
}

void ChipTms5220::setClock(uint32_t hz)
{
  m_clock = hz ? hz : 640000;
  resetResampler();
}

void ChipTms5220::reset()
{
  memset(m_fifo, 0, sizeof(m_fifo));
  m_fifoHead = m_fifoTail = m_fifoCount = m_fifoBitsTaken = 0;
  m_SPEN = m_DDIS = m_TALK = m_TALKD = m_prevTalk = false;
  m_bufferEmpty = m_bufferLow = true;
  m_RDB = false;
  m_scheduleDummyRead = false;
  m_readByte = 0;
  m_newEnergyIdx = m_newPitchIdx = 0;
  memset(m_newKIdx, 0, sizeof(m_newKIdx));
  m_curEnergy = m_curPitch = m_prevEnergy = 0;
  memset(m_curK, 0, sizeof(m_curK));
  m_zpar = m_uvZpar = false;
  m_inhibit = true;
  m_pitchZero = false;
  m_subcycle = m_rateMode = m_PC = 0;
  m_pitchCount = 0;
  m_subcReload = 1;   // FORCE_SUBC_RELOAD
  m_OLDE = m_OLDP = true;
  m_IP = s_reload[m_rateMode & 3];
  m_RNG = 0x1FFF;
  memset(m_u, 0, sizeof(m_u));
  memset(m_x, 0, sizeof(m_x));
  m_excitation = 0;
  m_nextIsAddress = false;
  m_ctlBuffer = 0;
  vsmDummyRead();
}

// --- řečová ROM ----------------------------------------------------------------

void ChipTms5220::writeMemory(uint32_t space, uint32_t addr, const uint8_t * data, size_t size)
{
  (void) space;
  if (!data || !size)
    return;
  if (m_vsm.size() < addr + size)
    m_vsm.resize(addr + size, 0xFF);
  memcpy(&m_vsm[addr], data, size);
}

void ChipTms5220::vsmLoadNibble(uint8_t nibble)
{
  // TMS6100: 5 nibblů od nejnižšího, poslední nese 2 bity adresy (+ výběr čipu)
  if (m_vsmNibbles < 5) {
    const int sh = 4 * m_vsmNibbles;
    m_vsmAddr = (m_vsmAddr & ~(0xFu << sh)) | ((uint32_t) (nibble & 0xF) << sh);
    ++m_vsmNibbles;
  }
  m_vsmBit = 0;
}

void ChipTms5220::vsmDummyRead()
{
  // ukončí načítání adresy; další Load Address začne od nejnižšího nibblu
  m_vsmNibbles = 0;
  m_vsmBit = 0;
  m_scheduleDummyRead = false;
}

int ChipTms5220::extReadBit()
{
  if (m_extPos >= m_ext.size())
    return 1;   // za koncem dat „plave“ 1 → rámec STOP
  const int bit = (m_ext[m_extPos] >> m_extBit) & 1;
  if (++m_extBit >= 8) {
    m_extBit = 0;
    ++m_extPos;
  }
  return bit;
}

int ChipTms5220::vsmReadBit()
{
  if (m_extActive)
    return extReadBit();
  if (m_vsm.empty())
    return 1;   // nic nepřipojeno: data „plavou“ v 1 → rámec STOP (0xF)
  const uint32_t a = m_vsmAddr & 0x3FFFF;
  const uint8_t b = a < m_vsm.size() ? m_vsm[a] : 0xFF;
  const int bit = (b >> m_vsmBit) & 1;
  if (++m_vsmBit >= 8) {
    m_vsmBit = 0;
    m_vsmAddr = (m_vsmAddr & ~0x3FFFFu) | ((a + 1) & 0x3FFFF);
  }
  return bit;
}

// --- sběrnice ------------------------------------------------------------------

void ChipTms5220::write(uint32_t reg, uint8_t value)
{
  (void) reg;
  if (is51xx())
    ctlCommand(value & 0x0F);
  else
    dataWrite(value);
}

uint8_t ChipTms5220::read(uint32_t reg)
{
  (void) reg;
  if (is51xx())
    return (uint8_t) ((talkStatus() << 7) | (m_ctlBuffer & 0x0F));
  return statusRead();
}

void ChipTms5220::startSpeak(bool slow)
{
  if (m_scheduleDummyRead) vsmDummyRead();
  m_SPEN = true;
  m_TALK = true;   // FAST_START_HACK
  m_DDIS = false;
  m_zpar = m_uvZpar = true;
  m_OLDE = m_OLDP = true;
  m_subcReload = slow ? 0 : 1;
  clearNewFrame();
}

void ChipTms5220::ctlCommand(uint8_t ctl)
{
  // řada 51xx: příkaz na pinech CTL při sestupné hraně PDC (MAME PDC_set)
  if (m_nextIsAddress) {
    m_nextIsAddress = false;
    vsmLoadNibble(ctl & 0x0F);
    m_scheduleDummyRead = true;
    return;
  }
  switch (ctl & 0x0E) {
    case 0x0:   // Reset
      if (m_scheduleDummyRead) vsmDummyRead();
      reset();
      m_ext.clear();
      m_extPos = 0;
      m_extActive = false;
      break;
    case 0x2:   // Load Address – další zápis je nibble adresy
      m_nextIsAddress = true;
      m_extActive = false;
      break;
    case 0x6:   // Speak Slow (rámec dvojnásobně dlouhý)
      startSpeak(true);
      break;
    case 0x8:   // Read Bit
      if (m_scheduleDummyRead)
        vsmDummyRead();
      else
        m_ctlBuffer = (uint8_t) (((m_ctlBuffer >> 1) | (vsmReadBit() << 3)) & 0x0F);
      break;
    case 0xA:   // Speak
      startSpeak(false);
      break;
    default:    // Output, Read and Branch, Test Talk: stav čte read(0)
      break;
  }
}

uint8_t ChipTms5220::statusRead()
{
  if (m_RDB) {
    m_RDB = false;
    return m_readByte;
  }
  return (uint8_t) ((talkStatus() << 7) | (m_bufferLow << 6) | (m_bufferEmpty << 5));
}

void ChipTms5220::clearNewFrame()
{
  // „semi-hack“ z MAME: odpovídá klidovému stavu čipu
  m_newEnergyIdx = 0;
  m_newPitchIdx = 0;
  for (int i = 0; i < 4; ++i) m_newKIdx[i] = 0;
  for (int i = 4; i < 7; ++i) m_newKIdx[i] = 0xF;
  for (int i = 7; i < 10; ++i) m_newKIdx[i] = 0x7;
}

void ChipTms5220::dataWrite(uint8_t data)
{
  const bool oldBufferLow = m_bufferLow;
  if (m_DDIS) {   // Speak External: bajt do FIFO
    if (m_fifoCount < 16) {
      m_fifo[m_fifoTail] = data;
      m_fifoTail = (m_fifoTail + 1) & 15;
      ++m_fifoCount;
      updateFifoStatus();
      // FIFO přešlo přes polovinu a SPEN ještě neběží → začít mluvit
      if (!m_SPEN && oldBufferLow && !m_bufferLow) {
        m_zpar = m_uvZpar = true;
        m_OLDE = m_OLDP = true;
        m_SPEN = true;
        m_TALK = true;   // FAST_START_HACK
        clearNewFrame();
      }
    }
  } else {
    processCommand(data);
  }
}

void ChipTms5220::updateFifoStatus()
{
  m_bufferLow = m_fifoCount <= 8;
  if (m_fifoCount == 0) {
    m_bufferEmpty = true;
    if (m_DDIS)
      m_TALK = m_SPEN = false;   // /BE v režimu Speak External ukončí řeč
  } else {
    m_bufferEmpty = false;
  }
  if (m_prevTalk && !talkStatus())
    m_DDIS = false;   // konec řeči ruší režim Speak External
  m_prevTalk = talkStatus();
}

int ChipTms5220::readBits(int count)
{
  int val = 0;
  if (m_DDIS) {
    while (count--) {
      val = (val << 1) | ((m_fifo[m_fifoHead] >> m_fifoBitsTaken) & 1);
      if (++m_fifoBitsTaken >= 8) {
        if (m_fifoCount) --m_fifoCount;
        m_fifo[m_fifoHead] = 0;
        m_fifoHead = (m_fifoHead + 1) & 15;
        m_fifoBitsTaken = 0;
        updateFifoStatus();
      }
    }
  } else {
    while (count--)
      val = (val << 1) | vsmReadBit();
  }
  return val;
}

void ChipTms5220::processCommand(uint8_t cmd)
{
  switch (cmd & 0x70) {
    case 0x10:   // Read Byte
      if (!talkStatus()) {
        if (m_scheduleDummyRead) vsmDummyRead();
        m_readByte = (uint8_t) readBits(8);
        m_RDB = true;
      }
      break;
    case 0x00:
    case 0x20:   // Set Rate (TMS5220C), jinak NOP
      if (m_variant == TMS5220C)
        m_rateMode = cmd & 0x0F;
      break;
    case 0x30:   // Read and Branch – model ROM ho neumí
      if (!talkStatus())
        m_RDB = false;
      break;
    case 0x40:   // Load Address
      if (!talkStatus()) {
        vsmLoadNibble(cmd & 0x0F);
        m_scheduleDummyRead = true;
      }
      break;
    case 0x50:   // Speak (z ROM)
      startSpeak(false);
      break;
    case 0x60:   // Speak External
      memset(m_fifo, 0, sizeof(m_fifo));
      m_fifoHead = m_fifoTail = m_fifoCount = m_fifoBitsTaken = 0;
      m_DDIS = true;
      m_zpar = m_uvZpar = true;
      m_OLDE = m_OLDP = true;
      clearNewFrame();
      m_RDB = false;
      break;
    case 0x70:   // Reset
      if (m_scheduleDummyRead) vsmDummyRead();
      reset();   // připojená ROM zůstává
      m_ext.clear();
      m_extPos = 0;
      m_extActive = false;
      break;
  }
  updateFifoStatus();
}

void ChipTms5220::parseFrame()
{
  m_uvZpar = m_zpar = false;

  if (m_variant == TMS5220C && (m_rateMode & 0x04))
    m_IP = s_reload[readBits(2)];
  else
    m_IP = s_reload[m_rateMode & 3];

  updateFifoStatus();
  if (m_DDIS && m_bufferEmpty) return;

  m_newEnergyIdx = (uint8_t) readBits(4);
  updateFifoStatus();
  if (m_DDIS && m_bufferEmpty) return;
  if (m_newEnergyIdx == 0 || m_newEnergyIdx == 15)
    return;

  const int rep = readBits(1);
  m_newPitchIdx = (uint8_t) readBits(m_coeff->pitchBits);
  m_uvZpar = newUnvoiced();
  updateFifoStatus();
  if (m_DDIS && m_bufferEmpty) return;
  if (rep)
    return;   // opakovaný rámec: stejné koeficienty K

  for (int i = 0; i < 4; ++i) {
    m_newKIdx[i] = (uint8_t) readBits(m_coeff->kbits[i]);
    updateFifoStatus();
    if (m_DDIS && m_bufferEmpty) return;
  }
  if (m_newPitchIdx == 0)
    return;   // neznělý: jen K1..K4
  for (int i = 4; i < 10; ++i) {
    m_newKIdx[i] = (uint8_t) readBits(m_coeff->kbits[i]);
    updateFifoStatus();
    if (m_DDIS && m_bufferEmpty) return;
  }
}

// --- generátor -----------------------------------------------------------------

static inline int32_t matrixMultiply(int32_t a, int32_t b)
{
  while (a > 511) a -= 1024;
  while (a < -512) a += 1024;
  while (b > 16383) b -= 32768;
  while (b < -16384) b += 32768;
  return (a * b) >> 9;
}

int32_t ChipTms5220::lattice()
{
  m_u[10] = matrixMultiply(m_prevEnergy, m_excitation << 6);
  for (int i = 9; i >= 0; --i)
    m_u[i] = m_u[i + 1] - matrixMultiply(m_curK[i], m_x[i]);
  for (int i = 9; i >= 1; --i)
    m_x[i] = m_x[i - 1] + matrixMultiply(m_curK[i - 1], m_u[i - 1]);
  m_x[0] = m_u[0];
  m_prevEnergy = m_curEnergy;
  return m_u[0];
}

int16_t ChipTms5220::clipAnalog(int32_t c) const
{
  if (c > 2047) c = 2047;
  else if (c < -2048) c = -2048;
  c &= ~0xF;
  return (int16_t) ((c << 4) | ((c & 0x7F0) >> 3) | ((c & 0x400) >> 10));
}

int16_t ChipTms5220::step()
{
  int16_t out;
  if (m_TALKD) {
    if (m_IP == 0 && m_PC == 12 && m_subcycle == 1) {
      m_IP = s_reload[m_rateMode & 3];
      parseFrame();
      if (newStop()) {
        m_TALK = m_SPEN = false;
        updateFifoStatus();
      }
      // zákaz interpolace při změně znělý/neznělý a při náběhu z ticha
      // (neznělý → ticho jen řada 52xx; 51xx ho nemá)
      m_inhibit = (!m_OLDP && newUnvoiced()) || (m_OLDP && !newUnvoiced()) ||
                  (m_OLDE && !newSilence()) || (!is51xx() && m_OLDP && newSilence());
    } else {
      const int inh = (m_inhibit && m_IP != 0) ? 1 : 0;
      const int sh = s_interpShift[m_IP];
      if (m_subcycle == 2) {
        if (m_PC == 0) {
          if (m_IP == 0) m_pitchZero = false;
          m_curEnergy = (m_curEnergy + (((m_coeff->energy[m_newEnergyIdx] - m_curEnergy) * (1 - inh)) >> sh)) * (1 - m_zpar);
        } else if (m_PC == 1) {
          // ACRSynth: znělý rámec při zpěvu má periodu z setPitch()
          const int32_t target = (m_pitchOverride && m_newPitchIdx) ? m_pitchOverride : m_coeff->pitch[m_newPitchIdx];
          m_curPitch = (m_curPitch + (((target - m_curPitch) * (1 - inh)) >> sh)) * (1 - m_zpar);
        } else if (m_PC <= 11) {
          const int k = m_PC - 2;
          const int z = k < 4 ? m_zpar : m_uvZpar;
          m_curK[k] = (m_curK[k] + (((m_coeff->k[k][m_newKIdx[k]] - m_curK[k]) * (1 - inh)) >> sh)) * (1 - z);
        }
      }
    }

    if (m_OLDP)   // neznělý: šum ±0x40
      m_excitation = (m_RNG & 1) ? ~0x3F : 0x40;
    else          // znělý: chirp
      m_excitation = m_coeff->chirp[m_pitchCount >= 51 ? 51 : m_pitchCount];

    for (int i = 0; i < 20; ++i) {
      const int bit = ((m_RNG >> 12) ^ (m_RNG >> 3) ^ (m_RNG >> 2) ^ m_RNG) & 1;
      m_RNG = (uint16_t) ((m_RNG << 1) | bit);
    }
    int32_t s = lattice();
    while (s > 16383) s -= 32768;
    while (s < -16384) s += 32768;
    out = clipAnalog(s);

    ++m_subcycle;
    if (m_subcycle == 2 && m_PC == 12) {
      if (m_IP == 7 && m_inhibit) m_pitchZero = true;
      if (m_IP == 7) {
        m_OLDE = newSilence();
        m_OLDP = newUnvoiced();
        m_TALKD = m_TALK;
        updateFifoStatus();
        if (!m_TALK && m_SPEN) m_TALK = true;
      }
      m_subcycle = m_subcReload;
      m_PC = 0;
      m_IP = (m_IP + 1) & 7;
    } else if (m_subcycle == 3) {
      m_subcycle = m_subcReload;
      ++m_PC;
    }
    ++m_pitchCount;
    if (m_pitchCount >= m_curPitch || m_pitchZero) m_pitchCount = 0;
    m_pitchCount &= 0x1FF;
  } else {
    ++m_subcycle;
    if (m_subcycle == 2 && m_PC == 12) {
      if (m_IP == 7) {
        m_TALKD = m_TALK;
        updateFifoStatus();
        if (!m_TALK && m_SPEN) m_TALK = true;
      }
      m_subcycle = m_subcReload;
      m_PC = 0;
      m_IP = (m_IP + 1) & 7;
    } else if (m_subcycle == 3) {
      m_subcycle = m_subcReload;
      ++m_PC;
    }
    out = -1;   // čip v klidu dává -1
  }
  return out;
}

void ChipTms5220::feedExternal()
{
  // jako procesor na přerušení „buffer low“: doplnit FIFO, dokud je místo
  if (m_extActive || m_extPos >= m_ext.size())
    return;
  if (!m_DDIS) {   // řeč skončila (STOP nebo prázdné FIFO) – zbytek zahodit
    m_ext.clear();
    m_extPos = 0;
    return;
  }
  while (m_fifoCount < 16 && m_extPos < m_ext.size())
    dataWrite(m_ext[m_extPos++]);
}

int16_t ChipTms5220::nextSample()
{
  feedExternal();
  return step();
}

// --- pomůcky -------------------------------------------------------------------

void ChipTms5220::speakExternal(const uint8_t * data, size_t size)
{
  if (is51xx()) {
    // bez FIFO: data se čtou jako řečová ROM od začátku
    processCommand(0x70);
    m_ext.assign(data, data + size);
    m_extPos = 0;
    m_extBit = 0;
    m_extActive = true;
    startSpeak(false);
    return;
  }
  m_ext.assign(data, data + size);
  // čip začne mluvit, až má FIFO víc než 8 bajtů – krátká data doplnit
  // nulami (rámce ticha; za rámcem STOP se už nečtou)
  if (m_ext.size() < 16)
    m_ext.resize(16, 0);
  m_extPos = 0;
  processCommand(0x60);
  feedExternal();
}

void ChipTms5220::speakRom(uint32_t addr)
{
  for (int i = 0; i < 5; ++i)
    processCommand((uint8_t) (0x40 | ((addr >> (4 * i)) & 0xF)));
  processCommand(0x50);
}

float ChipTms5220::setPitch(float hz)
{
  if (hz <= 0.0f) {
    m_pitchOverride = 0;
    return 0.0f;
  }
  const int p = (int) ((float) nativeRate() / hz + 0.5f);
  m_pitchOverride = p < 10 ? 10 : (p > 400 ? 400 : p);
  return (float) nativeRate() / (float) m_pitchOverride;
}

void ChipTms5220::appendExternal(const uint8_t * data, size_t size)
{
  if (m_extPos > 0) {
    m_ext.erase(m_ext.begin(), m_ext.begin() + (std::ptrdiff_t) m_extPos);
    m_extPos = 0;
  }
  m_ext.insert(m_ext.end(), data, data + size);
  feedExternal();
}

size_t ChipTms5220::pendingExternal() const
{
  const size_t ext = m_ext.size() > m_extPos ? m_ext.size() - m_extPos : 0;
  return ext + (is51xx() ? 0 : m_fifoCount);
}

bool ChipTms5220::busy() const
{
  if (m_extActive)
    return talkStatus();
  return talkStatus() || m_extPos < m_ext.size();
}

void ChipTms5220::stopSpeech()
{
  processCommand(0x70);
}

int ChipTms5220::channelLevel(int ch) const
{
  (void) ch;
  if (!m_TALKD || m_curEnergy <= 0)
    return 0;
  const int l = (int) (m_curEnergy * 15 / 114);
  return l < 1 ? 1 : (l > 15 ? 15 : l);
}

double ChipTms5220::channelFrequency(int ch) const
{
  (void) ch;
  if (!m_TALKD || m_OLDP || m_curPitch <= 0)
    return 0.0;
  return (double) nativeRate() / m_curPitch;
}

}  // namespace sound
}  // namespace acr
