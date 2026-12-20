// =============================================================================
//  ChipMea8000.cpp – Philips MEA 8000 (viz ChipMea8000.h)
// =============================================================================
//  Port z MAME mea8000.cpp (BSD-3-Clause, Antoine Miné), verze
//  MEA8000_FLOAT_MODE. Rozdíly: počítá se přímo na 8 kHz (MAME 64 kHz
//  s lineárním převzorkováním – to dělá SpeechChip), šum z LFSR místo
//  tabulky náhodných čísel, float místo double (ESP32 má FPU jen pro float).
//  ACRSynth: výška zpěvu (setPitch, computeSample), appendData().
// =============================================================================
#include "synth/speech/chipmea8000.h"

#include <cstddef>
#include <math.h>
#include <string.h>

namespace acr {
namespace sound {

static const float kPi = 3.14159265358979f;

// tabulky kvantování (Hz, amplituda × 1000, změna výšky v Hz / 8 ms)
static const int16_t s_fm1[32] = {
  150,  162,  174,  188,  202,  217,  233,  250,  267,  286,  305,  325,  346,  368,  391,  415,
  440,  466,  494,  523,  554,  587,  622,  659,  698,  740,  784,  830,  880,  932,  988, 1047 };
static const int16_t s_fm2[32] = {
  440,  466,  494,  523,  554,  587,  622,  659,  698,  740,  784,  830,  880,  932,  988, 1047,
 1100, 1179, 1254, 1337, 1428, 1528, 1639, 1761, 1897, 2047, 2214, 2400, 2609, 2842, 3105, 3400 };
static const int16_t s_fm3[8] = { 1179, 1337, 1528, 1761, 2047, 2400, 2842, 3400 };
static const int16_t s_fm4 = 3500;
static const int16_t s_bw[4] = { 726, 309, 125, 50 };
static const int16_t s_ampl[16] = {
    0,   8,  11,  16,  22,  31,  44,   62,  88, 125, 177, 250, 354, 500, 707, 1000 };
static const int8_t s_pi[32] = {
    0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15,
    0 /* šum */, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1 };

// MAME počítá rámec v krocích 64 kHz (8× převzorkování); jeden vzorek 8 kHz = 8 kroků
static const int kSuper = 8;

ChipMea8000::ChipMea8000(uint32_t clock)
{
  m_clock = clock ? clock : 3840000;
  m_dataPos = 0;
  reset();
  setRate(m_rate);
}

void ChipMea8000::setClock(uint32_t hz)
{
  m_clock = hz ? hz : 3840000;
  resetResampler();
}

void ChipMea8000::reset()
{
  m_state = STOPPED;
  memset(m_buf, 0, sizeof(m_buf));
  m_bufPos = 0;
  m_cont = m_roe = false;
  m_frameLength = m_framePos = 0;
  m_frameLog = 0;
  memset(m_f, 0, sizeof(m_f));
  m_lastAmpl = m_ampl = 0;
  m_lastPitch = m_pitch = 0;
  m_noise = false;
  m_phi = 0;
  m_rng = 1;
  m_out = 0;
}

bool ChipMea8000::acceptByte() const
{
  return m_state == STOPPED || m_state == WAIT_FIRST || (m_state == STARTED && m_bufPos < 4);
}

uint8_t ChipMea8000::read(uint32_t reg)
{
  (void) reg;
  return (uint8_t) (acceptByte() << 7);
}

void ChipMea8000::write(uint32_t reg, uint8_t value)
{
  if (reg == 0) {
    dataWrite(value);
    return;
  }
  // příkazový registr
  const bool stop = (value >> 4) & 1;
  if (value & 8) m_cont = (value >> 2) & 1;
  if (value & 2) m_roe = value & 1;
  if (stop) stopFrame();
}

void ChipMea8000::dataWrite(uint8_t data)
{
  if (m_state == STOPPED) {
    m_pitch = 2 * data;   // bajt výšky tónu před prvním rámcem
    m_state = WAIT_FIRST;
    m_bufPos = 0;
  } else if (m_bufPos == 4) {
    // přetečení – bajt se zahodí
  } else {
    m_buf[m_bufPos++] = data;
    if (m_bufPos == 4 && m_state == WAIT_FIRST) {
      // první rámec náběhem z nulové hlasitosti
      const int oldPitch = m_pitch;
      m_lastPitch = oldPitch;
      decodeFrame();
      shiftFrame();
      m_lastPitch = oldPitch;
      m_ampl = 0;
      startFrame();
      m_state = STARTED;
    }
  }
}

void ChipMea8000::shiftFrame()
{
  m_lastPitch = m_pitch;
  for (int i = 0; i < 4; ++i) {
    m_f[i].lastBw = m_f[i].bw;
    m_f[i].lastFm = m_f[i].fm;
  }
  m_lastAmpl = m_ampl;
}

void ChipMea8000::decodeFrame()
{
  const int fd = (m_buf[3] >> 5) & 3;   // 0 = 8 ms … 3 = 64 ms
  const int pi = s_pi[m_buf[3] & 0x1F] * (1 << fd);
  m_noise = (m_buf[3] & 0x1F) == 16;
  m_pitch = m_lastPitch + pi;
  m_f[0].bw = s_bw[m_buf[0] >> 6];
  m_f[1].bw = s_bw[(m_buf[0] >> 4) & 3];
  m_f[2].bw = s_bw[(m_buf[0] >> 2) & 3];
  m_f[3].bw = s_bw[m_buf[0] & 3];
  m_f[3].fm = s_fm4;
  m_f[2].fm = s_fm3[m_buf[1] >> 5];
  m_f[1].fm = s_fm2[m_buf[1] & 0x1F];
  m_f[0].fm = s_fm1[m_buf[2] >> 3];
  m_ampl = s_ampl[((m_buf[2] & 7) << 1) | (m_buf[3] >> 7)];
  m_frameLog = fd + 6 + 3;   // 64 kroků na ms … 8 ms = 512 kroků
  m_frameLength = 1 << m_frameLog;
  m_bufPos = 0;
}

void ChipMea8000::startFrame()
{
  m_framePos = 0;
}

void ChipMea8000::stopFrame()
{
  m_state = STOPPED;
  m_out = 0;
}

float ChipMea8000::interp(float org, float dst) const
{
  return org + ((dst - org) * m_framePos) / m_frameLength;
}

float ChipMea8000::filterStep(int i, float input)
{
  const float fs = (float) nativeRate();
  const float fm = interp(m_f[i].lastFm, m_f[i].fm);
  const float bw = interp(m_f[i].lastBw, m_f[i].bw);
  const float b = 2.f * cosf(2.f * kPi * fm / fs);
  const float c = -expf(-kPi * bw / fs);
  const float next = input - c * (b * m_f[i].out + c * m_f[i].lastOut);
  m_f[i].lastOut = m_f[i].out;
  m_f[i].out = next;
  return next;
}

float ChipMea8000::computeSample()
{
  const float ampl = interp(8.f * m_lastAmpl, 8.f * m_ampl);
  float out;
  if (m_noise) {
    // šum -1..1 (MAME bere náhodná čísla z tabulky)
    m_rng = m_rng * 1103515245u + 12345u;
    out = (float) ((int32_t) ((m_rng >> 8) & 0x3FF) - 512) / 512.f;
  } else {
    // pila na frekvenci výšky tónu, -1..1
    const uint32_t f0 = nativeRate();
    if (m_pitchOverride > 0.f) {
      // ACRSynth: výška zpěvu
      m_phase += m_pitchOverride / (float) f0;
      if (m_phase >= 1.f)
        m_phase -= 1.f;
      out = 2.f * m_phase - 1.f;
    } else {
      const int pitch = (int) interp((float) m_lastPitch, (float) m_pitch);
      m_phi = (m_phi + (uint32_t) (pitch > 0 ? pitch : 0)) % f0;
      out = (float) m_phi / (f0 / 2.f) - 1.f;
    }
  }
  out *= ampl;
  for (int i = 0; i < 4; ++i)
    out = filterStep(i, out);
  if (out > 32767.f) out = 32767.f;
  if (out < -32767.f) out = -32767.f;
  return out;
}

int16_t ChipMea8000::nextSample()
{
  feed();
  if (m_state != STARTED && m_state != SLOWING)
    return 0;
  m_out = computeSample();
  m_framePos += kSuper;
  if (m_framePos >= m_frameLength) {
    shiftFrame();
    if (m_bufPos == 4) {          // další rámec je připravený
      decodeFrame();
      startFrame();
    } else if (m_cont) {          // opakování rámce
      startFrame();
    } else if (m_state == STARTED) {   // pomalé zastavení: rámec do ticha
      m_ampl = 0;
      startFrame();
      m_state = SLOWING;
    } else {
      stopFrame();
    }
  }
  return (int16_t) m_out;
}

void ChipMea8000::feed()
{
  // jako procesor na REQ: doplnit bajty, dokud je čip přijímá
  while (m_dataPos < m_data.size() && acceptByte())
    dataWrite(m_data[m_dataPos++]);
}

void ChipMea8000::speakData(const uint8_t * data, size_t size)
{
  reset();
  m_data.assign(data, data + size);
  m_dataPos = 0;
  feed();
}

ChipMea8000::Tables ChipMea8000::tables()
{
  return Tables{ s_fm1, s_fm2, s_fm3, s_fm4, s_bw, s_ampl };
}

float ChipMea8000::setPitch(float hz)
{
  // pila až do čtvrtiny frekvence vzorků (2 kHz při 8 kHz)
  const float maxHz = (float) nativeRate() * 0.25f;
  m_pitchOverride = hz <= 0.f ? 0.f : (hz > maxHz ? maxHz : hz);
  return m_pitchOverride;
}

void ChipMea8000::appendData(const uint8_t * data, size_t size)
{
  if (m_dataPos > 0) {
    m_data.erase(m_data.begin(), m_data.begin() + (std::ptrdiff_t) m_dataPos);
    m_dataPos = 0;
  }
  m_data.insert(m_data.end(), data, data + size);
  feed();
}

bool ChipMea8000::busy() const
{
  return m_state == STARTED || m_state == SLOWING || m_dataPos < m_data.size();
}

void ChipMea8000::stopSpeech()
{
  m_data.clear();
  m_dataPos = 0;
  reset();
}

int ChipMea8000::channelLevel(int ch) const
{
  (void) ch;
  if (m_state != STARTED && m_state != SLOWING)
    return 0;
  const int l = (int) (m_ampl * 15 / 1000);
  return l < 1 ? 1 : (l > 15 ? 15 : l);
}

double ChipMea8000::channelFrequency(int ch) const
{
  (void) ch;
  if ((m_state != STARTED && m_state != SLOWING) || m_noise || m_pitch <= 0)
    return 0.0;
  return (double) m_pitch;
}

}  // namespace sound
}  // namespace acr
