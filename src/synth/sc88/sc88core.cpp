//
// sc88core.cpp
//
// ACRSynth: engine SC-88 – Roland SC-88 / SC-88Pro, emulace H8/510, XP a LSP
// s firmwarem (viz include/synth/sc88/sc88core.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/sc88/sc88core.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <new>

#include "synth/sc88/sc88emu.h"

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double KaiserBeta = 8.0;
	constexpr double CutoffFactor = 0.45; // mezní kmitočet = 0,45 × nižší z kmitočtů (14,4 kHz při 32 kHz)
	constexpr float DCPole = 0.9995f;
	constexpr float SampleScale = 1.0f / 8388608.0f; // výstup XP je 24bitový (MAME: 1 << 23)

	// Náběh firmwaru: nejvýš 5 s emulovaného času, po obsluze sub-CPU ještě 300 ms
	constexpr unsigned BootLimitMillis = 5000;
	constexpr unsigned BootSettleMillis = 500;
	constexpr unsigned BootStepSamples = 1024;

	// Sady MAME (roland_sc88.cpp, commit 148ff819fe7d)
	const CSC88Core::TRomInfo RomTable[] = {
		{"roland_sc88-control-1.04.ic17", 0x979B6C09, 0x80000, CSC88Core::TModel::SC88, -1, false, "1.04"},
		{"roland_sc88-control-1.03-hn27c4096hg-85.ic17", 0xCF953F71, 0x80000, CSC88Core::TModel::SC88, -1, true, "1.03"},
		{"roland_sc88-control-1.02-hn27c4096h.ic17", 0x9E9C56F9, 0x80000, CSC88Core::TModel::SC88, -1, true, "1.02"},
		{"roland_sc88_vl-1.04.ic29", 0x66AA5762, 0x80000, CSC88Core::TModel::SC88, -1, true, "VL 1.04"},
		{"sc88-pcm-ic-325.ic14", 0xF9DD9E49, 0x200000, CSC88Core::TModel::SC88, 0, false, ""},
		{"sc88-pcm-ic-326.ic8", 0x05F939F2, 0x200000, CSC88Core::TModel::SC88, 1, false, ""},
		{"sc88-pcm-ic-327.ic7", 0xA6FC7393, 0x200000, CSC88Core::TModel::SC88, 2, false, ""},
		{"sc88-pcm-ic-328.ic6", 0x7BC514AA, 0x200000, CSC88Core::TModel::SC88, 3, false, ""},
		{"roland_sc88pro-1.04.ic26", 0x820824D2, 0x100000, CSC88Core::TModel::SC88Pro, -1, false, "1.04"},
		{"roland_sc88pro-1.02.ic26", 0x7B0D392D, 0x100000, CSC88Core::TModel::SC88Pro, -1, false, "1.02"},
		{"roland-r01017834-378.ic20", 0x84DFEA65, 0x400000, CSC88Core::TModel::SC88Pro, 0, false, ""},
		{"roland-r01017845-379.ic21", 0x60210227, 0x400000, CSC88Core::TModel::SC88Pro, 1, false, ""},
		{"roland-r01124778-519.ic22", 0x5F883DDD, 0x400000, CSC88Core::TModel::SC88Pro, 2, false, ""},
		{"roland-r01124789-520.ic23", 0xECB4DD39, 0x400000, CSC88Core::TModel::SC88Pro, 3, false, ""},
		{"roland-r01124790-521.ic24", 0x93541E95, 0x400000, CSC88Core::TModel::SC88Pro, 4, false, ""},
	};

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

	// init_sc88(): adresní a datové vodiče vlnových ROM jsou v blocích 256 kB přeházené
	void Unscramble(uint8_t* pRom, size_t nSize, uint8_t* pTemp)
	{
		static const uint8_t AddressLines[18] = {0, 4, 2, 3, 1, 13, 7, 12, 5, 10, 16, 9, 6, 8, 14, 17, 11, 15};
		static const uint8_t DataLines[8] = {2, 0, 4, 5, 7, 6, 3, 1};

		uint8_t DataMap[256];
		for (unsigned v = 0; v < 256; ++v)
		{
			uint8_t d = 0;
			for (int b = 0; b < 8; ++b)
				if ((v >> DataLines[b]) & 1)
					d |= 1 << b;
			DataMap[v] = d;
		}

		constexpr size_t Block = 0x40000;
		for (size_t nBase = 0; nBase + Block <= nSize; nBase += Block)
		{
			memcpy(pTemp, pRom + nBase, Block);
			for (uint32_t i = 0; i < Block; ++i)
			{
				uint32_t a = 0;
				for (int b = 0; b < 18; ++b)
					if ((i >> b) & 1)
						a |= 1u << AddressLines[b];
				pRom[nBase + i] = DataMap[pTemp[a]];
			}
		}
	}

	// Názvy programů General MIDI (pro OLED a menu presetů; capital tones GS)
	const char* const GMProgramNames[CSC88Core::ProgramCount] = {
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

CSC88Core::CSC88Core(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : 48000),
	  m_Model(TModel::SC88),
	  m_pProgram(nullptr),
	  m_pWave(nullptr),
	  m_WaveModel(TModel::SC88),
	  m_pCPU(nullptr),
	  m_nBootMillis(0)
{
	InitResampler();
}

CSC88Core::~CSC88Core()
{
	delete m_pCPU;
	delete[] m_pWave;
	delete[] m_pProgram;
}

const CSC88Core::TRomInfo* CSC88Core::GetRomTable(size_t& nCount)
{
	nCount = sizeof(RomTable) / sizeof(RomTable[0]);
	return RomTable;
}

const CSC88Core::TRomInfo* CSC88Core::FindRom(uint32_t nCRC32, size_t nSize)
{
	for (const TRomInfo& Info : RomTable)
		if (Info.nCRC32 == nCRC32 && Info.nSize == nSize)
			return &Info;
	return nullptr;
}

size_t CSC88Core::GetProgramSize(TModel Model)
{
	return Model == TModel::SC88Pro ? 0x100000 : 0x80000;
}

size_t CSC88Core::GetWaveChipSize(TModel Model)
{
	return Model == TModel::SC88Pro ? 0x400000 : 0x200000;
}

unsigned CSC88Core::GetWaveChipCount(TModel Model)
{
	return Model == TModel::SC88Pro ? 5 : 4;
}

const char* CSC88Core::GetModelName(TModel Model)
{
	return Model == TModel::SC88Pro ? "SC-88Pro" : "SC-88";
}

uint32_t CSC88Core::CRC32(const uint8_t* pData, size_t nSize)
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

uint8_t* CSC88Core::PrepareWave(TModel Model)
{
	delete m_pCPU;
	m_pCPU = nullptr;
	if (m_pWave && m_WaveModel == Model)
		return m_pWave;

	delete[] m_pWave;
	m_WaveModel = Model;
	m_pWave = new (std::nothrow) uint8_t[GetWaveChipSize(Model) * GetWaveChipCount(Model)];
	return m_pWave;
}

bool CSC88Core::Start(TModel Model, const uint8_t* pProgram, size_t nProgramSize, bool bWordSwap)
{
	delete m_pCPU;
	m_pCPU = nullptr;
	m_nBootMillis = 0;

	const size_t nSize = GetProgramSize(Model);
	if (!pProgram || nProgramSize != nSize || !m_pWave || m_WaveModel != Model)
		return false;

	delete[] m_pProgram;
	m_pProgram = new (std::nothrow) uint8_t[nSize];
	uint8_t* pTemp = new (std::nothrow) uint8_t[0x40000];
	if (!m_pProgram || !pTemp)
	{
		delete[] pTemp;
		return false;
	}

	// 16bitová sběrnice big endian: ROM_LOAD16_WORD má bajty slov v pořadí
	// sběrnice, ROM_LOAD16_WORD_SWAP prohozené
	if (bWordSwap)
		for (size_t i = 0; i < nSize; i += 2)
		{
			m_pProgram[i] = pProgram[i + 1];
			m_pProgram[i + 1] = pProgram[i];
		}
	else
		memcpy(m_pProgram, pProgram, nSize);

	Unscramble(m_pWave, GetWaveChipSize(Model) * GetWaveChipCount(Model), pTemp);
	delete[] pTemp;

	SC88Emu::sc88_device* pCPU = new (std::nothrow) SC88Emu::sc88_device(
		Model == TModel::SC88Pro ? SC88Emu::sc88_device::MODEL_SC88PRO : SC88Emu::sc88_device::MODEL_SC88, m_pProgram, m_pWave);
	if (!pCPU)
		return false;

	// Náběh: firmware inicializuje XP (a LSP), vypíše uvítání na LCD a začne
	// hlavní smyčku (první sken tlačítek panelu přes port sub-CPU, ~150 ms);
	// pak ještě chvíli běží, než se ustálí uvítání a reset GS
	const uint64_t nLimit = CPUClock * BootLimitMillis / 1000;
	uint64_t nReadyAt = 0;
	while (pCPU->total_cycles() < nLimit && !pCPU->illegal_hit())
	{
		pCPU->run_samples(BootStepSamples);
		pCPU->take_samples(pCPU->sample_count());
		if (pCPU->sub().host_ready())
		{
			if (!nReadyAt)
				nReadyAt = pCPU->total_cycles();
			else if (pCPU->total_cycles() - nReadyAt >= CPUClock * BootSettleMillis / 1000)
				break;
		}
	}
	m_nBootMillis = static_cast<unsigned>(pCPU->total_cycles() * 1000 / CPUClock);

	if (pCPU->illegal_hit())
	{
		delete pCPU;
		return false;
	}

	m_Model = Model;
	m_pCPU = pCPU;
	InitResampler();
	return true;
}

bool CSC88Core::IsHostReady() const
{
	return m_pCPU && m_pCPU->sub().host_ready();
}

bool CSC88Core::QueueByte(uint8_t nByte)
{
	return m_pCPU && m_pCPU->midi_in(nByte);
}

bool CSC88Core::ShortMessage(uint32_t nMessage)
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

bool CSC88Core::SysEx(const uint8_t* pData, size_t nSize)
{
	bool bOk = true;
	for (size_t i = 0; i < nSize; ++i)
		bOk = QueueByte(pData[i]) && bOk;
	return bOk;
}

void CSC88Core::AllNotesOff()
{
	if (!m_pCPU)
		return;

	// Na všech kanálech: sustain off, All Sound Off, All Notes Off
	for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		const uint8_t nStatus = static_cast<uint8_t>(0xB0 | nChannel);
		const uint8_t Message[] = {nStatus, 0x40, 0x00, nStatus, 0x78, 0x00, nStatus, 0x7B, 0x00};
		SysEx(Message, sizeof(Message));
	}
}

unsigned CSC88Core::GetActiveVoices() const
{
	return m_pCPU ? m_pCPU->xp().running_voices() : 0;
}

unsigned CSC88Core::GetPendingMIDIBytes() const
{
	return m_pCPU ? m_pCPU->midi_pending() : 0;
}

bool CSC88Core::HasCrashed() const
{
	return m_pCPU && m_pCPU->illegal_hit();
}

unsigned CSC88Core::GetUnmappedAccesses() const
{
	return m_pCPU ? m_pCPU->unmapped_accesses() : 0;
}

uint32_t CSC88Core::GetLastUnmappedAddress() const
{
	return m_pCPU ? m_pCPU->last_unmapped() : 0;
}

unsigned CSC88Core::GetDroppedMessages() const
{
	return m_pCPU ? m_pCPU->sub().dropped() : 0;
}

const char* CSC88Core::GetLCDLine(unsigned nLine) const
{
	return m_pCPU ? m_pCPU->lcd_line(static_cast<int>(nLine)) : "";
}

void CSC88Core::GetLCDInstrument(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	pBuffer[0] = 0;
	if (!m_pCPU)
		return;

	// řádek 1: číslo partu (3 znaky), pak 16 znaků názvu nástroje
	const char* pLine = m_pCPU->lcd_line(0);
	size_t nLen = 16;
	while (nLen && pLine[3 + nLen - 1] == ' ')
		--nLen;
	size_t nStart = 0;
	while (nStart < nLen && pLine[3 + nStart] == ' ')
		++nStart;
	snprintf(pBuffer, nSize, "%.*s", static_cast<int>(nLen - nStart), pLine + 3 + nStart);
}

const char* CSC88Core::GetProgramName(unsigned nProgram)
{
	return nProgram < ProgramCount ? GMProgramNames[nProgram] : "";
}

// --- Převzorkování ---------------------------------------------------------

void CSC88Core::InitResampler()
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
	m_nStep = static_cast<uint64_t>(NativeRate / m_nSampleRate * 4294967296.0 + 0.5);
	m_nDCIn[0] = m_nDCIn[1] = 0.0f;
	m_nDCOut[0] = m_nDCOut[1] = 0.0f;
}

// Další blok nativních vzorků: CPU poběží RunSamples rámců XP (MIDI, firmware, zvuk)
void CSC88Core::FillInput()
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

	m_pCPU->run_samples(nCount);
	const unsigned nGot = m_pCPU->sample_count() < nCount ? m_pCPU->sample_count() : nCount;
	const int32_t* pSamples = m_pCPU->samples();
	for (unsigned n = 0; n < nGot; ++n)
	{
		m_In[0][m_nFill + n] = pSamples[2 * n] * SampleScale;
		m_In[1][m_nFill + n] = pSamples[2 * n + 1] * SampleScale;
	}
	m_nFill += nGot;
	m_pCPU->take_samples(nGot);
}

void CSC88Core::Render(float* pOut, size_t nFrames)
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
