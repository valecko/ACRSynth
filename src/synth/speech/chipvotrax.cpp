// =============================================================================
//  ChipVotrax.cpp – Votrax SC-01-A (viz ChipVotrax.h)
// =============================================================================
//  Port z MAME votrax.cpp (BSD-3-Clause, Olivier Galibert): chip_update,
//  filters_commit, analog_calc a stavba filtrů beze změny výpočtu.
//  Změny: časovač fonému počítá takty hlavních hodin po vzorcích (MAME
//  emu_timer), výstup vzorek po vzorku, typ VotraxReal (float na ESP32).
//  Popis odvození filtrů (bilineární transformace spínaných kondenzátorů)
//  je v původním souboru MAME.
//  ACRSynth: ROM přes setRom(), perioda zpěvu (setPitch, chipUpdate,
//  analogCalc).
// =============================================================================
#include "synth/speech/chipvotrax.h"

#include <math.h>
#include <string.h>

namespace acr {
namespace sound {

static const char * const s_phoneNames[64] = {
  "EH3", "EH2", "EH1", "PA0", "DT",  "A1",  "A2",  "ZH",
  "AH2", "I3",  "I2",  "I1",  "M",   "N",   "B",   "V",
  "CH",  "SH",  "Z",   "AW1", "NG",  "AH1", "OO1", "OO",
  "L",   "K",   "J",   "H",   "G",   "F",   "D",   "S",
  "A",   "AY",  "Y1",  "UH3", "AH",  "P",   "O",   "I",
  "U",   "Y",   "T",   "R",   "E",   "W",   "AE",  "AE1",
  "AW2", "UH2", "UH1", "UH",  "O2",  "O1",  "IU",  "U1",
  "THV", "TH",  "ER",  "EH",  "E1",  "AW",  "PA1", "STOP" };

const char * ChipVotrax::phonemeName(int code)
{
  return (code >= 0 && code < 64) ? s_phoneNames[code] : nullptr;
}

// glotální vlna (žebřík tranzistorů), střed = 0, vrchol = 1
static const VotraxReal s_glottal[9] = {
  0, -4 / 7.0, 7 / 7.0, 6 / 7.0, 5 / 7.0, 4 / 7.0, 3 / 7.0, 2 / 7.0, 1 / 7.0 };

static double bitsToCaps(uint32_t value, const double * caps, int n)
{
  double total = 0;
  for (int i = 0; i < n; ++i) {
    if (value & 1) total += caps[i];
    value >>= 1;
  }
  return total;
}

template <int N> static inline void shiftHist(VotraxReal val, VotraxReal (&h)[N])
{
  for (int i = N - 1; i > 0; i--)
    h[i] = h[i - 1];
  h[0] = val;
}

template <int Nx, int Ny, int Na, int Nb>
static inline VotraxReal applyFilter(const VotraxReal (&x)[Nx], const VotraxReal (&y)[Ny],
                                     const VotraxReal (&a)[Na], const VotraxReal (&b)[Nb])
{
  VotraxReal total = 0;
  for (int i = 0; i < Na; i++)
    total += x[i] * a[i];
  for (int i = 1; i < Nb; i++)
    total -= y[i - 1] * b[i];
  return total / b[0];
}

// výběr bitů jako MAME bitswap (první argument = nejvyšší bit výsledku)
static inline uint8_t bits4(uint64_t v, int a, int b, int c, int d)
{
  return (uint8_t) ((((v >> a) & 1) << 3) | (((v >> b) & 1) << 2) | (((v >> c) & 1) << 1) | ((v >> d) & 1));
}

// --- život čipu -----------------------------------------------------------------

ChipVotrax::ChipVotrax(uint32_t clock)
{
  m_clock = clock ? clock : 720000;
  m_sclock = m_clock / 18.0;
  m_cclock = m_clock / 36.0;
  m_queuePos = 0;
  m_tail = 0;
  reset();
  setRate(m_rate);
}

void ChipVotrax::setClock(uint32_t hz)
{
  m_clock = hz ? hz : 720000;
  m_sclock = m_clock / 18.0;
  m_cclock = m_clock / 36.0;
  filtersCommit(true);
  resetResampler();
}

void ChipVotrax::reset()
{
  // čip reset nemá a začíná náhodně – tady rozumný klidový stav
  m_phone = 0x3F;
  m_inflection = 0;
  m_ar = true;
  m_timerParam = T_NONE;
  m_timerLeft = 0;
  m_sampleCount = 0;
  m_filtF1 = m_filtF2 = m_filtF2q = m_filtF3 = 0;
  phoneCommit();
  m_curFa = m_curFc = m_curVa = 0;
  m_curF1 = m_curF2 = m_curF2q = m_curF3 = 0;
  filtersCommit(true);
  m_pitch = 0;
  m_gate = 0;
  m_closure = 0;
  m_updateCounter = 0;
  m_curClosure = true;
  m_noise = 0;
  m_curNoise = false;
  memset(m_voice1, 0, sizeof(m_voice1));
  memset(m_voice2, 0, sizeof(m_voice2));
  memset(m_voice3, 0, sizeof(m_voice3));
  memset(m_noise1, 0, sizeof(m_noise1));
  memset(m_noise2, 0, sizeof(m_noise2));
  memset(m_noise3, 0, sizeof(m_noise3));
  memset(m_noise4, 0, sizeof(m_noise4));
  memset(m_vn1, 0, sizeof(m_vn1));
  memset(m_vn2, 0, sizeof(m_vn2));
  memset(m_vn3, 0, sizeof(m_vn3));
  memset(m_vn4, 0, sizeof(m_vn4));
  memset(m_vn5, 0, sizeof(m_vn5));
  memset(m_vn6, 0, sizeof(m_vn6));
}

// --- sběrnice -------------------------------------------------------------------

void ChipVotrax::write(uint32_t reg, uint8_t value)
{
  if (reg == 1) {
    m_inflection = value & 3;
    return;
  }
  m_phone = value & 0x3F;
  m_ar = false;
  // potvrzení fonému asi za 0,1 ms (72 taktů), pokud už nějaké neběží
  if (m_timerParam != T_COMMIT_PHONE) {
    m_timerParam = T_COMMIT_PHONE;
    m_timerLeft = 72;
  }
}

uint8_t ChipVotrax::read(uint32_t reg)
{
  (void) reg;
  return (uint8_t) (m_ar << 7);
}

void ChipVotrax::phoneTick()
{
  if (m_timerParam == T_COMMIT_PHONE) {
    phoneCommit();
    m_timerParam = T_END_OF_PHONE;
    m_timerLeft += 16 * (m_romDuration * 4 + 1) * 4 * 9 + 2;
  } else if (m_timerParam == T_END_OF_PHONE) {
    m_ar = true;
    m_timerParam = T_NONE;
  }
}

void ChipVotrax::phoneCommit()
{
  // jen tyto dva čítače se nulují při změně fonému, ostatní běží volně
  m_phonetick = 0;
  m_ticks = 0;
  if (!m_rom)
    return;
  for (int i = 0; i < 64; i++) {
    uint64_t val = 0;
    for (int k = 7; k >= 0; --k)
      val = (val << 8) | m_rom[i * 8 + k];   // 64 bitů, little endian
    if (m_phone != ((val >> 56) & 0x3F))
      continue;
    m_romF1  = bits4(val, 0, 7, 14, 21);
    m_romVa  = bits4(val, 1, 8, 15, 22);
    m_romF2  = bits4(val, 2, 9, 16, 23);
    m_romFc  = bits4(val, 3, 10, 17, 24);
    m_romF2q = bits4(val, 4, 11, 18, 25);
    m_romF3  = bits4(val, 5, 12, 19, 26);
    m_romFa  = bits4(val, 6, 13, 20, 27);
    // obrácené pořadí bitů (chyba prototypu, kompenzovaná v ROM)
    m_romCld = bits4(val, 34, 32, 30, 28);
    m_romVd  = bits4(val, 35, 33, 31, 29);
    m_romClosure = ((val >> 36) & 1) != 0;
    const uint64_t nv = ~val;
    m_romDuration = 0;
    for (int b = 37; b <= 43; ++b)
      m_romDuration = (uint8_t) ((m_romDuration << 1) | ((nv >> b) & 1));
    m_romPause = (m_phone == 0x03) || (m_phone == 0x3E);   // natvrdo na čipu
    if (m_romVd == 0)
      m_curClosure = m_romClosure;
    return;
  }
}

static inline void interpolate(uint8_t & reg, uint8_t target)
{
  // jeden krok: přidá osminu vzdálenosti k cíli
  reg = (uint8_t) (reg - (reg >> 3) + (target << 1));
}

void ChipVotrax::chipUpdate()
{
  if (m_ticks != 0x10) {
    m_phonetick++;
    if (m_phonetick == ((m_romDuration << 2) | 1)) {
      m_phonetick = 0;
      m_ticks++;
      if (m_ticks == m_romVd)
        m_curClosure = m_romClosure;
    }
  }

  m_updateCounter++;
  if (m_updateCounter == 0x30)
    m_updateCounter = 0;
  const bool tick625 = !(m_updateCounter & 0xF);
  const bool tick208 = m_updateCounter == 0x28;

  if (tick208 && (!m_romPause || !(m_filtFa || m_filtVa))) {
    interpolate(m_curF1, m_romF1);
    interpolate(m_curF2, m_romF2);
    interpolate(m_curF2q, m_romF2q);
    interpolate(m_curF3, m_romF3);
  }
  if (tick625) {
    if (m_ticks >= m_romVd) {
      interpolate(m_curFa, m_romFa);
      interpolate(m_curFc, m_romFc);
    }
    if (m_ticks >= m_romCld)
      interpolate(m_curVa, m_romVa);
  }

  if (!m_curClosure && (m_filtFa || m_filtVa))
    m_closure = 0;
  else if (m_closure != 7 << 2)
    m_closure++;

  m_pitch = (uint8_t) ((m_pitch + 1) & 0xFF);
  m_gate = (uint8_t) ((m_gate + 1) & 0xFF);
  const int natural = (0xE0 ^ (m_inflection << 5) ^ (m_filtF1 << 1)) + 2;
  if (m_gate == natural)
    m_gate = 0;
  if (m_pitchPeriod ? m_pitch >= m_pitchPeriod : m_pitch == natural)
    m_pitch = 0;
  if (!m_pitchPeriod)
    m_gate = m_pitch;

  if ((m_pitch & 0xF9) == 0x08)
    filtersCommit(false);

  const bool inp = m_curNoise && (m_noise != 0x7FFF);
  m_noise = (uint16_t) (((m_noise << 1) & 0x7FFE) | (inp ? 1 : 0));
  m_curNoise = !(((m_noise >> 14) ^ (m_noise >> 13)) & 1);
}

void ChipVotrax::filtersCommit(bool force)
{
  m_filtFa = m_curFa >> 4;
  m_filtFc = m_curFc >> 4;
  m_filtVa = m_curVa >> 4;

  static const double capsF1[4] = { 2546, 4973, 9861, 19724 };
  static const double capsF2q[4] = { 1390, 2965, 5875, 11297 };
  static const double capsF2[5] = { 833, 1663, 3164, 6327, 12654 };
  static const double capsF3[4] = { 2226, 4485, 9056, 18111 };

  if (force || m_filtF1 != m_curF1 >> 4) {
    m_filtF1 = m_curF1 >> 4;
    buildStandardFilter(m_f1a, m_f1b, 11247, 11797, 949, 52067,
                        2280 + bitsToCaps(m_filtF1, capsF1, 4), 166272);
  }
  if (force || m_filtF2 != m_curF2 >> 3 || m_filtF2q != m_curF2q >> 4) {
    m_filtF2 = m_curF2 >> 3;
    m_filtF2q = m_curF2q >> 4;
    buildStandardFilter(m_f2va, m_f2vb, 24840, 29154,
                        829 + bitsToCaps(m_filtF2q, capsF2q, 4), 38180,
                        2352 + bitsToCaps(m_filtF2, capsF2, 5), 34270);
    buildInjectionFilter(m_f2na, m_f2nb, 29154,
                         829 + bitsToCaps(m_filtF2q, capsF2q, 4), 38180,
                         2352 + bitsToCaps(m_filtF2, capsF2, 5), 34270);
  }
  if (force || m_filtF3 != m_curF3 >> 4) {
    m_filtF3 = m_curF3 >> 4;
    buildStandardFilter(m_f3a, m_f3b, 0, 17594, 868, 18828,
                        8480 + bitsToCaps(m_filtF3, capsF3, 4), 50019);
  }
  if (force) {
    buildStandardFilter(m_f4a, m_f4b, 0, 28810, 1165, 21457, 8558, 7289);
    buildLowpassFilter(m_fxa, m_fxb, 1122, 23131);
    buildNoiseShaperFilter(m_fna, m_fnb, 15500, 14854, 8450, 9523, 14083);
  }
}

VotraxReal ChipVotrax::analogCalc()
{
  // jen hlas: glotální vlna × zesílení, F1, F2 (hlasová polovina)
  // ACRSynth: krátká perioda zpěvu – glotální pulz zkrácený ve stejném poměru
  const int gp = (m_pitchPeriod && m_pitchPeriod < (9 << 3)) ? m_pitch * 72 / m_pitchPeriod : m_pitch;
  VotraxReal v = gp >= (9 << 3) ? 0 : s_glottal[gp >> 3];
  v = v * m_filtVa / (VotraxReal) 15.0;
  shiftHist(v, m_voice1);
  v = applyFilter(m_voice1, m_voice2, m_f1a, m_f1b);
  shiftHist(v, m_voice2);
  v = applyFilter(m_voice2, m_voice3, m_f2va, m_f2vb);
  shiftHist(v, m_voice3);

  // jen šum: tvarování, vstup do F2
  VotraxReal n = (VotraxReal) 5e3 * ((m_gate & 0x40 ? m_curNoise : false) ? 1 : -1);
  n = n * m_filtFa / (VotraxReal) 15.0;
  shiftHist(n, m_noise1);
  n = applyFilter(m_noise1, m_noise2, m_fna, m_fnb);
  shiftHist(n, m_noise2);
  VotraxReal n2 = n * m_filtFc / (VotraxReal) 15.0;
  shiftHist(n2, m_noise3);
  n2 = applyFilter(m_noise3, m_noise4, m_f2na, m_f2nb);
  shiftHist(n2, m_noise4);

  // společná cesta: F3, druhé vložení šumu, F4, uzávěr, výstupní filtr
  VotraxReal vn = v + n2;
  shiftHist(vn, m_vn1);
  vn = applyFilter(m_vn1, m_vn2, m_f3a, m_f3b);
  shiftHist(vn, m_vn2);
  vn += n * (15 ^ m_filtFc) / (VotraxReal) 15.0;
  shiftHist(vn, m_vn3);
  vn = applyFilter(m_vn3, m_vn4, m_f4a, m_f4b);
  shiftHist(vn, m_vn4);
  vn = vn * (7 ^ (m_closure >> 2)) / (VotraxReal) 7.0;
  shiftHist(vn, m_vn5);
  vn = applyFilter(m_vn5, m_vn6, m_fxa, m_fxb);
  shiftHist(vn, m_vn6);
  return vn * (VotraxReal) 0.35;
}

// --- stavba filtrů (bilineární transformace s předzkreslením) --------------------

void ChipVotrax::buildStandardFilter(VotraxReal * a, VotraxReal * b, double c1t, double c1b,
                                     double c2t, double c2b, double c3, double c4)
{
  const double PI = 3.14159265358979323846;
  const double k0 = c1t / (m_cclock * c1b);
  const double k1 = c4 * c2t / (m_cclock * c1b * c3);
  const double k2 = c4 * c2b / (m_cclock * m_cclock * c1b * c3);
  const double fpeak = sqrt(fabs(k0 * k1 - k2)) / (2 * PI * k2);
  const double zc = 2 * PI * fpeak / tan(PI * fpeak / m_sclock);
  const double m0 = zc * k0, m1 = zc * k1, m2 = zc * zc * k2;
  a[0] = (VotraxReal) (1 + m0);
  a[1] = (VotraxReal) (3 + m0);
  a[2] = (VotraxReal) (3 - m0);
  a[3] = (VotraxReal) (1 - m0);
  b[0] = (VotraxReal) (1 + m1 + m2);
  b[1] = (VotraxReal) (3 + m1 - m2);
  b[2] = (VotraxReal) (3 - m1 - m2);
  b[3] = (VotraxReal) (1 - m1 + m2);
}

void ChipVotrax::buildLowpassFilter(VotraxReal * a, VotraxReal * b, double c1t, double c1b)
{
  const double PI = 3.14159265358979323846;
  // kondenzátory dávají zlom kolem 150 Hz, nahrávky ukazují spíš 4 kHz
  const double k = c1b / (m_cclock * c1t) * (150.0 / 4000.0);
  const double fpeak = 1 / (2 * PI * k);
  const double zc = 2 * PI * fpeak / tan(PI * fpeak / m_sclock);
  const double m = zc * k;
  a[0] = 1;
  b[0] = (VotraxReal) (1 + m);
  b[1] = (VotraxReal) (1 - m);
}

void ChipVotrax::buildNoiseShaperFilter(VotraxReal * a, VotraxReal * b, double c1, double c2t,
                                        double c2b, double c3, double c4)
{
  const double PI = 3.14159265358979323846;
  const double k0 = c2t * c3 * c2b / c4;
  const double k1 = c2t * (m_cclock * c2b);
  const double k2 = c1 * c2t * c3 / (m_cclock * c4);
  const double fpeak = sqrt(1 / k2) / (2 * PI);
  const double zc = 2 * PI * fpeak / tan(PI * fpeak / m_sclock);
  const double m0 = zc * k0, m1 = zc * k1, m2 = zc * zc * k2;
  a[0] = (VotraxReal) m0;
  a[1] = 0;
  a[2] = (VotraxReal) -m0;
  b[0] = (VotraxReal) (1 + m1 + m2);
  b[1] = (VotraxReal) (2 - 2 * m2);
  b[2] = (VotraxReal) (1 - m1 + m2);
}

void ChipVotrax::buildInjectionFilter(VotraxReal * a, VotraxReal * b, double c1b, double c2t,
                                      double c2b, double c3, double c4)
{
  (void) c4;
  const double k0 = m_cclock * c2t;
  const double k1 = m_cclock * (c1b * c3 / c2t + c2t);
  const double k2 = c2b;
  const double zc = 2 * m_sclock;   // bez předzkreslení
  const double m = zc * k2;
  a[0] = (VotraxReal) (k0 + m);
  a[1] = (VotraxReal) (k0 - m);
  b[0] = (VotraxReal) (k1 + m);
  b[1] = (VotraxReal) (k1 - m);
}

// --- výstup ---------------------------------------------------------------------

int16_t ChipVotrax::nextSample()
{
  feed();
  // časovač fonému: jeden vzorek = 18 taktů hlavních hodin
  if (m_timerParam != T_NONE) {
    m_timerLeft -= 18;
    while (m_timerParam != T_NONE && m_timerLeft <= 0)
      phoneTick();
  }
  m_sampleCount++;
  if (m_sampleCount & 1)
    chipUpdate();
  VotraxReal v = analogCalc() * (VotraxReal) 32767.0;
  if (v > 32767) v = 32767;
  if (v < -32767) v = -32767;
  if (m_tail > 0 && m_queuePos >= m_queue.size() && m_ar)
    --m_tail;
  return (int16_t) v;
}

void ChipVotrax::feed()
{
  if (m_queuePos < m_queue.size() && m_ar) {
    const uint8_t c = m_queue[m_queuePos++];
    write(1, (uint8_t) (c >> 6));
    write(0, (uint8_t) (c & 0x3F));
  }
}

void ChipVotrax::speakPhonemes(const uint8_t * codes, size_t count)
{
  m_queue.assign(codes, codes + count);
  m_queue.push_back(0x3F);   // STOP – ticho po poslední hlásce
  m_queuePos = 0;
  m_tail = (int) (nativeRate() / 20);   // 50 ms dozvuku filtrů
  feed();
}

float ChipVotrax::setPitch(float hz)
{
  // čítač výšky běží na polovině vzorků (20 kHz při taktu 720 kHz)
  const float tick = (float) nativeRate() * 0.5f;
  if (hz <= 0.0f) {
    m_pitchPeriod = 0;
    return 0.0f;
  }
  const int p = (int) (tick / hz + 0.5f);
  m_pitchPeriod = p < 16 ? 16 : (p > 255 ? 255 : p);
  return tick / (float) m_pitchPeriod;
}

bool ChipVotrax::busy() const
{
  if (m_queuePos < m_queue.size() || !m_ar)
    return true;
  return m_tail > 0;
}

void ChipVotrax::stopSpeech()
{
  m_queue.clear();
  m_queuePos = 0;
  m_tail = 0;
  reset();
}

int ChipVotrax::channelLevel(int ch) const
{
  (void) ch;
  const int l = m_filtVa > m_filtFa ? m_filtVa : m_filtFa;
  return l > 15 ? 15 : l;
}

}  // namespace sound
}  // namespace acr
