//
// tg100core.cpp
//
// ACRSynth: engine TG100 – GM modul Yamaha TG100, emulace H8/520, GEW8 a YM3413
// s firmwarem (viz include/synth/tg100/tg100core.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/tg100/tg100core.h"

#include <math.h>
#include <string.h>

#include <new>

#include "synth/tg100/tg100emu.h"

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double KaiserBeta = 8.0;
	constexpr double CutoffFactor = 0.45; // mezní kmitočet = 0,45 × nižší z kmitočtů (18,9 kHz při 41,96 kHz)
	constexpr float DCPole = 0.9995f;
	constexpr float SampleScale = 1.0f / 32768.0f; // GEW8 i LDSP mají po 16 bitech, součet může být víc

	// Náběh firmwaru: nejvýš 10 s emulovaného času do zapnutí příjmu MIDI (SCI2)
	constexpr unsigned BootLimitMillis = 10000;
	constexpr unsigned BootStepSamples = 2048;

	double BesselI0(double x)
	{
		double nSum = 1.0, nTerm = 1.0;
		const double y = x * x / 4.0;
		for (int k = 1; k < 50; ++k)
		{
			nTerm *= y / (static_cast<double>(k) * k);
			nSum += nTerm;
			if (nTerm < 1e-12 * nSum)
				break;
		}
		return nSum;
	}

	// Názvy programů General MIDI (pro OLED a menu presetů)
	const char* const GMProgramNames[CTG100Core::ProgramCount] = {
		"Acoustic Grand", "Bright Acoustic", "Electric Grand", "Honky-tonk", "E.Piano 1", "E.Piano 2", "Harpsichord", "Clavi",
		"Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
		"Drawbar Organ", "Perc. Organ", "Rock Organ", "Church Organ", "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
		"Nylon Guitar", "Steel Guitar", "Jazz Guitar", "Clean Guitar", "Muted Guitar", "Overdrive Guitar", "Distortion Gtr", "Gtr Harmonics",
		"Acoustic Bass", "Finger Bass", "Pick Bass", "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
		"Violin", "Viola", "Cello", "Contrabass", "Tremolo Strings", "Pizzicato Str.", "Orchestral Harp", "Timpani",
		"String Ens. 1", "String Ens. 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
		"Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
		"Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon", "Clarinet",
		"Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
		"Square Lead", "Saw Lead", "Calliope Lead", "Chiff Lead", "Charang Lead", "Voice Lead", "Fifths Lead", "Bass + Lead",
		"New Age Pad", "Warm Pad", "Polysynth Pad", "Choir Pad", "Bowed Pad", "Metallic Pad", "Halo Pad", "Sweep Pad",
		"Rain", "Soundtrack", "Crystal", "Atmosphere", "Brightness", "Goblins", "Echoes", "Sci-fi",
		"Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shanai",
		"Tinkle Bell", "Agogo", "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
		"Gtr Fret Noise", "Breath Noise", "Seashore", "Bird Tweet", "Telephone Ring", "Helicopter", "Applause", "Gunshot",
	};

}

CTG100Core::CTG100Core(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : 48000),
	  m_pFirmware(nullptr),
	  m_pWave(nullptr),
	  m_pCPU(nullptr),
	  m_nBootMillis(0)
{
	InitResampler();
}

CTG100Core::~CTG100Core()
{
	delete m_pCPU;
	delete[] m_pWave;
	delete[] m_pFirmware;
}

uint32_t CTG100Core::CRC32(const uint8_t* pData, size_t nSize)
{
	uint32_t nCRC = 0xFFFFFFFF;
	for (size_t i = 0; i < nSize; ++i)
	{
		nCRC ^= pData[i];
		for (int b = 0; b < 8; ++b)
			nCRC = (nCRC >> 1) ^ (0xEDB88320 & (0U - (nCRC & 1)));
	}
	return ~nCRC;
}

bool CTG100Core::Start(const uint8_t* pFirmware, size_t nFirmwareSize, const uint8_t* pWave, size_t nWaveSize)
{
	delete m_pCPU;
	m_pCPU = nullptr;
	m_nBootMillis = 0;

	if (!pFirmware || nFirmwareSize != FirmwareSize || !pWave || nWaveSize != WaveSize)
		return false;

	if (!m_pFirmware)
		m_pFirmware = new (std::nothrow) uint8_t[FirmwareSize];
	if (!m_pWave)
		m_pWave = new (std::nothrow) uint8_t[WaveSize];
	if (!m_pFirmware || !m_pWave)
		return false;

	// 8bitová sběrnice: firmware i vzorky se čtou po bajtech tak, jak jsou ve výpisu
	memcpy(m_pFirmware, pFirmware, FirmwareSize);
	memcpy(m_pWave, pWave, WaveSize);

	TG100Emu::tg100_device* pCPU = new (std::nothrow) TG100Emu::tg100_device(m_pFirmware, m_pWave);
	if (!pCPU)
		return false;

	// Náběh: firmware vypíše uvítání na LCD, inicializuje GEW8 a LDSP, pak zapne
	// příjem MIDI (asi 2 s emulovaného času)
	const uint64_t nLimit = CPUClock * BootLimitMillis / 1000;
	while (!pCPU->midi_sci().rx_enabled() && pCPU->total_cycles() < nLimit && !pCPU->illegal_hit())
	{
		pCPU->run_samples(BootStepSamples);
		pCPU->take_samples();
	}
	m_nBootMillis = static_cast<unsigned>(pCPU->total_cycles() * 1000 / CPUClock);

	if (!pCPU->midi_sci().rx_enabled() || pCPU->illegal_hit())
	{
		delete pCPU;
		return false;
	}

	m_pCPU = pCPU;
	InitResampler();
	return true;
}

bool CTG100Core::QueueByte(uint8_t nByte)
{
	return m_pCPU && m_pCPU->midi_sci().queue_rx(nByte);
}

bool CTG100Core::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	if (nStatus < 0x80)
		return false;

	unsigned nLength = 3;
	if ((nStatus & 0xE0) == 0xC0 || nStatus == 0xF1 || nStatus == 0xF3)
		nLength = 2;
	else if (nStatus >= 0xF4 || nStatus == 0xF0)
		nLength = 1;

	bool bOk = true;
	for (unsigned i = 0; i < nLength; ++i)
		bOk = QueueByte(static_cast<uint8_t>(nMessage >> (8 * i))) && bOk;
	return bOk;
}

bool CTG100Core::SysEx(const uint8_t* pData, size_t nSize)
{
	bool bOk = true;
	for (size_t i = 0; i < nSize; ++i)
		bOk = QueueByte(pData[i]) && bOk;
	return bOk;
}

void CTG100Core::AllNotesOff()
{
	if (!m_pCPU)
		return;

	// Čekající bajty pryč, pak na všech kanálech: sustain off, All Sound Off, All Notes Off
	m_pCPU->midi_sci().flush_rx();
	for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		const uint8_t nStatus = static_cast<uint8_t>(0xB0 | nChannel);
		const uint8_t Message[] = {nStatus, 0x40, 0x00, nStatus, 0x78, 0x00, nStatus, 0x7B, 0x00};
		SysEx(Message, sizeof(Message));
	}
}

unsigned CTG100Core::GetActiveVoices() const
{
	return m_pCPU ? m_pCPU->gew().playing_voices() : 0;
}

unsigned CTG100Core::GetPendingMIDIBytes() const
{
	return m_pCPU ? m_pCPU->midi_sci().rx_pending() : 0;
}

unsigned CTG100Core::GetMIDIOverruns() const
{
	return m_pCPU ? m_pCPU->midi_sci().overruns() : 0;
}

bool CTG100Core::HasCrashed() const
{
	return m_pCPU && m_pCPU->illegal_hit();
}

unsigned CTG100Core::GetUnmappedAccesses() const
{
	return m_pCPU ? m_pCPU->unmapped_accesses() : 0;
}

uint32_t CTG100Core::GetLastUnmappedAddress() const
{
	return m_pCPU ? m_pCPU->last_unmapped() : 0;
}

const char* CTG100Core::GetLCDText() const
{
	return m_pCPU ? m_pCPU->lcd_text() : "";
}

const char* CTG100Core::GetProgramName(unsigned nProgram)
{
	return nProgram < ProgramCount ? GMProgramNames[nProgram] : "";
}

// --- Převzorkování ---------------------------------------------------------

void CTG100Core::InitResampler()
{
	const double nIn = NativeRate, nOut = m_nSampleRate;
	const double nCutoff = CutoffFactor * (nIn < nOut ? nIn : nOut) / nIn; // v násobcích vstupního kmitočtu
	const double nHalf = Taps / 2;
	const double nNorm = BesselI0(KaiserBeta);

	for (unsigned p = 0; p <= Phases; ++p)
	{
		const double f = static_cast<double>(p) / Phases;
		double nSum = 0.0;
		double Coef[Taps];
		for (unsigned k = 0; k < Taps; ++k)
		{
			// vzdálenost vzorku i-(H-1)+k od výstupního času i+f
			const double x = (static_cast<double>(k) - (nHalf - 1)) - f;
			const double a = 2.0 * nCutoff * x;
			const double nSinc = fabs(a) < 1e-9 ? 1.0 : sin(Pi * a) / (Pi * a);
			const double w = x / nHalf;
			const double nWin = fabs(w) >= 1.0 ? 0.0 : BesselI0(KaiserBeta * sqrt(1.0 - w * w)) / nNorm;
			Coef[k] = nSinc * nWin;
			nSum += Coef[k];
		}
		for (unsigned k = 0; k < Taps; ++k)
			m_Coef[p][k] = static_cast<float>(Coef[k] / nSum);
	}

	memset(m_In, 0, sizeof(m_In));
	m_nFill = Taps / 2 - 1;
	m_nPos = static_cast<uint64_t>(Taps / 2 - 1) << 32;
	// 41 964,29 Hz / výstup v 32.32
	m_nStep = static_cast<uint64_t>(NativeRate / m_nSampleRate * 4294967296.0 + 0.5);
	m_nDCIn[0] = m_nDCIn[1] = 0.0f;
	m_nDCOut[0] = m_nDCOut[1] = 0.0f;
}

// Další blok nativních vzorků: CPU poběží RunSamples vzorků (MIDI, firmware, zvuk)
void CTG100Core::FillInput()
{
	unsigned nCount = RunSamples;
	if (m_nFill + nCount > InCap)
		nCount = InCap - m_nFill;

	if (!m_pCPU)
	{
		for (unsigned n = 0; n < nCount; ++n)
			m_In[0][m_nFill + n] = m_In[1][m_nFill + n] = 0.0f;
		m_nFill += nCount;
		return;
	}

	m_pCPU->take_samples();
	m_pCPU->run_samples(nCount);
	const unsigned nGot = m_pCPU->sample_count() < nCount ? m_pCPU->sample_count() : nCount;
	const int32_t* pSamples = m_pCPU->samples();
	for (unsigned n = 0; n < nGot; ++n)
	{
		m_In[0][m_nFill + n] = pSamples[2 * n] * SampleScale;
		m_In[1][m_nFill + n] = pSamples[2 * n + 1] * SampleScale;
	}
	m_nFill += nGot;
	m_pCPU->take_samples();
}

void CTG100Core::Render(float* pOut, size_t nFrames)
{
	constexpr unsigned H = Taps / 2;
	constexpr size_t Chunk = 256;
	while (nFrames)
	{
		const size_t nCount = nFrames < Chunk ? nFrames : Chunk;
		for (size_t f = 0; f < nCount; ++f)
		{
			const unsigned i = static_cast<unsigned>(m_nPos >> 32);
			while (i + H >= m_nFill && m_nFill < InCap)
				FillInput();

			const uint32_t nFrac = static_cast<uint32_t>(m_nPos);
			const unsigned p = nFrac >> 25; // 7 bitů = 128 fází
			const float w = static_cast<float>((nFrac >> 9) & 0xFFFF) * (1.0f / 65536.0f);
			const float* c0 = m_Coef[p];
			const float* c1 = m_Coef[p + 1];
			for (unsigned ch = 0; ch < 2; ++ch)
			{
				const float* x = &m_In[ch][i - (H - 1)];
				float y = 0.0f;
				for (unsigned k = 0; k < Taps; ++k)
					y += (c0[k] + w * (c1[k] - c0[k])) * x[k];

				// potlačení stejnosměrné složky
				const float nOut = y - m_nDCIn[ch] + DCPole * m_nDCOut[ch];
				m_nDCIn[ch] = y;
				m_nDCOut[ch] = nOut;
				*pOut++ = nOut;
			}
			m_nPos += m_nStep;
		}
		nFrames -= nCount;

		// spotřebované vstupní vzorky pryč (zůstane historie H-1)
		const unsigned i = static_cast<unsigned>(m_nPos >> 32);
		if (i > H - 1)
		{
			const unsigned nDrop = i - (H - 1);
			const unsigned nKeep = m_nFill > nDrop ? m_nFill - nDrop : 0;
			memmove(m_In[0], m_In[0] + nDrop, nKeep * sizeof(float));
			memmove(m_In[1], m_In[1] + nDrop, nKeep * sizeof(float));
			m_nFill = nKeep;
			m_nPos -= static_cast<uint64_t>(nDrop) << 32;
		}
	}
}
