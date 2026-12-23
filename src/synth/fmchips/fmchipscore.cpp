//
// fmchipscore.cpp
//
// ACRSynth: engine FM Chips – MIDI vrstva nad registry FM čipů Yamaha (popis ve
// fmchipscore.h). Čipy emuluje ymfm (external/ymfm, Aaron Giles, BSD-3); obal
// TYmfmEmu vychází z FmChip v ACRComp (src/sound/ChipFm.cpp). YMF271 (OPX) je port
// z MAME (ymf271.cpp, superctr, BSD-3) s obalem CYmf271Emu.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/fmchips/fmchipscore.h"
#include "synth/fmchips/fmchipspatches.h"
#include "synth/fmchips/ymf271.h"

#include <math.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#include "ymfm_opl.h"
#include "ymfm_opm.h"
#include "ymfm_opn.h"

// Rozhraní emulovaného čipu (jedna instance podle varianty)
class CFMChipEmu
{
public:
	virtual ~CFMChipEmu() {}
	virtual void Write(unsigned nPort, uint8_t nAddr, uint8_t nData) = 0;
	// Stereo float, přepíše buffer
	virtual void Render(float* pOut, size_t nFrames, float nScale) = 0;
	// Několik nativních vzorků bez výstupu: čip zpracuje vypnutí klíče před novým úhozem
	virtual void Step() = 0;
	virtual void Reset() = 0;
	// Paměť ADPCM-A (ROM rytmu YM2608, vzorky YM2610), nullptr = bez vzorků (čte se 0)
	virtual void SetAdpcmA(const uint8_t* pData, size_t nSize) = 0;
};

namespace
{
	// převod výstupů ymfm na L/P (jako MixMode v ACRComp ChipFm)
	enum TMix
	{
		MixStereo,  // OPN2, OPM: L, P
		MixSumMono, // OPN (FM + 3× SSG), OPLL (melodie + rytmus)
		MixMono,    // OPL
		MixOPNA     // FM L/P + SSG do obou
	};

	// OPN a OPNA: ymfm počítá SSG výchozí rychlostí až takt/8 (~1 MHz) – nejnižší
	// věrnost (takt/24 a takt/48) stačí a šetří výkon
	inline void SetMinFidelity(ymfm::ym2203& Chip) { Chip.set_fidelity(ymfm::OPN_FIDELITY_MIN); }
	inline void SetMinFidelity(ymfm::ym2608& Chip) { Chip.set_fidelity(ymfm::OPN_FIDELITY_MIN); }
	inline void SetMinFidelity(ymfm::ym2610& Chip) { Chip.set_fidelity(ymfm::OPN_FIDELITY_MIN); }
	template <typename T> inline void SetMinFidelity(T&) {}

	template <typename T, int Mix>
	class TYmfmEmu : public CFMChipEmu, public ymfm::ymfm_interface
	{
	public:
		TYmfmEmu(uint32_t nClock, unsigned nRate)
			: m_Chip(*this),
			  m_pAdpcmA(nullptr),
			  m_nAdpcmASize(0),
			  m_nPhase(0),
			  m_nLastL(0),
			  m_nLastR(0)
		{
			m_Chip.reset();
			SetMinFidelity(m_Chip);
			// nativní vzorky na výstupní vzorek v pevné řádové čárce 16.16
			m_nStep = static_cast<uint32_t>((static_cast<uint64_t>(m_Chip.sample_rate(nClock)) << 16) / nRate);
		}

		virtual void Write(unsigned nPort, uint8_t nAddr, uint8_t nData) override
		{
			m_Chip.write(2 * nPort, nAddr);
			m_Chip.write(2 * nPort + 1, nData);
		}

		virtual void Reset() override
		{
			m_Chip.reset();
			SetMinFidelity(m_Chip);
		}

		virtual void SetAdpcmA(const uint8_t* pData, size_t nSize) override
		{
			m_pAdpcmA = pData;
			m_nAdpcmASize = pData ? nSize : 0;
		}

		// ymfm_interface: paměť ADPCM-A (vnitřní ROM rytmu YM2608 ymfm nemá, u YM2610
		// je to ROM vzorků na desce)
		virtual uint8_t ymfm_external_read(ymfm::access_class Type, uint32_t nAddress) override
		{
			if (Type == ymfm::ACCESS_ADPCM_A && nAddress < m_nAdpcmASize)
				return m_pAdpcmA[nAddress];
			return 0;
		}

		virtual void Step() override
		{
			for (unsigned i = 0; i < 4; ++i)
				m_Chip.generate(&m_Out, 1);
		}

		virtual void Render(float* pOut, size_t nFrames, float nScale) override
		{
			for (size_t f = 0; f < nFrames; ++f)
			{
				m_nPhase += m_nStep;
				const uint32_t n = m_nPhase >> 16;
				m_nPhase &= 0xFFFF;
				if (n)
				{
					// průměr nativních vzorků za interval výstupního vzorku
					int32_t nSumL = 0, nSumR = 0;
					for (uint32_t k = 0; k < n; ++k)
					{
						m_Chip.generate(&m_Out, 1);
						int32_t l, r;
						MixOut(l, r);
						nSumL += l;
						nSumR += r;
					}
					m_nLastL = static_cast<float>(nSumL) / n;
					m_nLastR = static_cast<float>(nSumR) / n;
				}
				pOut[2 * f] = m_nLastL * nScale;
				pOut[2 * f + 1] = m_nLastR * nScale;
			}
		}

	private:
		void MixOut(int32_t& l, int32_t& r) const
		{
			const int32_t* d = m_Out.data;
			constexpr uint32_t n = T::OUTPUTS;
			switch (Mix)
			{
				case MixStereo:
					l = d[0];
					r = d[1 % n];
					break;
				case MixSumMono:
				{
					int32_t s = 0;
					for (uint32_t i = 0; i < n; ++i)
						s += d[i];
					l = r = s;
					break;
				}
				case MixMono:
					l = r = d[0];
					break;
				default: // OPNA
					l = d[0] + d[2 % n];
					r = d[1 % n] + d[2 % n];
					break;
			}
		}

		T m_Chip;
		const uint8_t* m_pAdpcmA;
		size_t m_nAdpcmASize;
		typename T::output_data m_Out;
		uint32_t m_nStep;
		uint32_t m_nPhase;
		float m_nLastL, m_nLastR;
	};

	// YMF271 (OPX, port z MAME): nativní kmitočet takt/384 = 44,1 kHz. Převod na výstup
	// stejným fázovým akumulátorem 16.16 jako TYmfmEmu; nativní kmitočet je nižší než
	// výstupní, proto mezi dvěma nativními vzorky lineární interpolace (místo průměru).
	// Výstup DO1 (CH0 = L, CH1 = P); CH2/3 a EXT se nepoužívají.
	class CYmf271Emu : public CFMChipEmu
	{
	public:
		CYmf271Emu(uint32_t nClock, unsigned nRate)
			: m_nPhase(0),
			  m_nPrevL(0),
			  m_nPrevR(0),
			  m_nCurL(0),
			  m_nCurR(0)
		{
			m_nStep = static_cast<uint32_t>((static_cast<uint64_t>(nClock / 384) << 16) / nRate);
		}

		// port 0-3 = banka S1-S4, port 6 = utility (sync)
		virtual void Write(unsigned nPort, uint8_t nAddr, uint8_t nData) override
		{
			m_Chip.Write(2 * nPort, nAddr);
			m_Chip.Write(2 * nPort + 1, nData);
		}

		virtual void Reset() override { m_Chip.Reset(); }

		virtual void SetAdpcmA(const uint8_t*, size_t) override {}

		virtual void Step() override
		{
			for (unsigned i = 0; i < 4; ++i)
				Next();
		}

		virtual void Render(float* pOut, size_t nFrames, float nScale) override
		{
			for (size_t f = 0; f < nFrames; ++f)
			{
				m_nPhase += m_nStep;
				while (m_nPhase >= 0x10000)
				{
					Next();
					m_nPhase -= 0x10000;
				}
				const float t = m_nPhase * (1.0f / 65536.0f);
				pOut[2 * f] = (m_nPrevL + (m_nCurL - m_nPrevL) * t) * nScale;
				pOut[2 * f + 1] = (m_nPrevR + (m_nCurR - m_nPrevR) * t) * nScale;
			}
		}

	private:
		void Next()
		{
			int32_t Out[CYmf271::Outputs];
			m_Chip.Generate(Out);
			m_nPrevL = m_nCurL;
			m_nPrevR = m_nCurR;
			m_nCurL = static_cast<float>(Out[0]);
			m_nCurR = static_cast<float>(Out[1]);
		}

		CYmf271 m_Chip;
		uint32_t m_nStep;
		uint32_t m_nPhase;
		float m_nPrevL, m_nPrevR, m_nCurL, m_nCurR;
	};

	struct TChipInfo
	{
		const char* pName;
		const char* pKey;
		uint32_t nClock;
		float nGain; // výstup ymfm → ±1 (podle tests/fmchips: RMS akordu ~0,08)
	};

	const TChipInfo Chips[CFMChipsCore::ChipCount] = {
		{"YM2612", "ym2612", 7670453, 1.0f / 27000}, // Sega Mega Drive (NTSC)
		{"YM3438", "ym3438", 7670453, 1.0f / 27000}, // Mega Drive 2, CMOS OPN2
		{"YM2151", "ym2151", 3579545, 1.0f / 40000}, // arkády, Sharp X68000
		{"YM2413", "ym2413", 3579545, 1.0f / 11000}, // MSX-MUSIC, Master System FM
		{"YM2203", "ym2203", 3993600, 1.0f / 40000}, // NEC PC-88
		{"YM2608", "ym2608", 7987200, 1.0f / 20000}, // NEC PC-98 (PC-9801-86)
		{"Y8950", "y8950", 3579545, 1.0f / 18000},   // MSX-AUDIO
		{"YM2610", "ym2610", 8000000, 1.0f / 20000}, // SNK Neo Geo (OPNB)
		{"YM3526", "ym3526", 3579545, 1.0f / 18000}, // OPL (arkády, C64 Sound Expander)
		{"YMF271", "ymf271", CYmf271::DefaultClock, 1.0f / 64000}, // OPX (arkády Seibu SPI, Jaleco)
	};

	// Kanály YM2610 pro FM hlasy 0-3 (čip má jen kanály 1, 2, 4, 5 z šesti OPNA)
	constexpr uint8_t YM2610Channels[4] = {1, 2, 4, 5};

	// Oblasti nástrojů ve vnitřní ROM rytmu YM2608 (jako ym2608::reset v ymfm), bajty, konec včetně
	constexpr uint16_t RhythmRomStart[6] = {0x0000, 0x01C0, 0x0440, 0x1B80, 0x1D00, 0x1F80};
	constexpr uint16_t RhythmRomEnd[6] = {0x01BF, 0x043F, 0x1B7F, 0x1CFF, 0x1F7F, 0x1FFF};

	// Dekodér ADPCM-A jako ymfm adpcm_a_channel::clock (12bit akumulátor s přetečením)
	const uint16_t AdpcmASteps[49] = {16,  17,  19,  21,  23,  25,  28,  31,  34,  37,   41,   45,   50,
	                                  55,  60,  66,  73,  80,  88,  97,  107, 118, 130,  143,  157,  173,
	                                  190, 209, 230, 253, 279, 307, 337, 371, 408, 449,  494,  544,  598,
	                                  658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552};
	const int8_t AdpcmAStepInc[8] = {-1, -1, -1, -1, 2, 5, 7, 9};

	struct TAdpcmAState
	{
		int nAcc, nStep;
		// nový stav po nibble; vrátí vzorek se znaménkem (-2048..2047)
		int Next(unsigned nNibble)
		{
			int nDelta = (2 * (nNibble & 7) + 1) * AdpcmASteps[nStep] / 8;
			if (nNibble & 8)
				nDelta = -nDelta;
			nAcc = (nAcc + nDelta) & 0xFFF;
			nStep += AdpcmAStepInc[nNibble & 7];
			nStep = nStep < 0 ? 0 : nStep > 48 ? 48 : nStep;
			return nAcc >= 0x800 ? nAcc - 0x1000 : nAcc;
		}
	};

	// Útlum v krocích 0,75 dB pro hodnotu 0..127 (velocity, CC 7, CC 11): 40·log10
	float AttenuationOf(uint8_t nValue)
	{
		if (nValue == 0)
			return 127.0f;
		return -40.0f * log10f(nValue / 127.0f) / 0.75f;
	}

	template <typename T> inline T Clamp(T n, T nMin, T nMax) { return n < nMin ? nMin : n > nMax ? nMax : n; }

	// Nosiče podle algoritmu 4op (bit 0 = S1 … bit 3 = S4)
	constexpr uint8_t Carriers[8] = {0x8, 0x8, 0x8, 0x8, 0xA, 0xE, 0xE, 0xF};
	// YMF271: nosiče 16 algoritmů 4op (bit 0 = S1 … bit 3 = S4, jako alg4 v ymf271.cpp)
	constexpr uint8_t CarriersOPX[16] = {0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0xC, 0xC, 0x9, 0x9, 0xE, 0xE, 0xE, 0xB, 0xD, 0xF};
	// Algoritmus OPN 0-7 → OPX se stejným zapojením, když se prohodí operátory S2 a S3
	// (OPX číslují řetězec S1>S3>S2>S4): bicí FMDrumPatches4 na YMF271
	constexpr uint8_t OPNToOPXAlg[8] = {0, 2, 3, 4, 6, 12, 10, 15};
	constexpr uint8_t OPNToOPXOp[4] = {0, 2, 1, 3}; // pozice OPX ← operátor OPN
	// YMF271: nibble adresy registru pro skupinu (kanál) 0-11 (3, 7, B, F jsou neplatné)
	inline uint8_t OPXGroup(unsigned nVoice) { return static_cast<uint8_t>(nVoice + nVoice / 3); }
	// Registrový posun operátorů S1..S4
	constexpr uint8_t OpOffsetOPN[4] = {0, 8, 4, 12};
	constexpr uint8_t OpOffsetOPM[4] = {0, 16, 8, 24};
	// Kódy not OPM pro C# … C (12 půltónů oktávy)
	constexpr uint8_t OPMNoteCode[12] = {0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14};

	// Rytmus YM2413 / Y8950: bity v 0x0E / 0xBD
	constexpr uint8_t RhythmBD = 0x10, RhythmSD = 0x08, RhythmTOM = 0x04, RhythmCY = 0x02, RhythmHH = 0x01;

	// Základní frekvence rytmických kanálů 6-8 (datasheet YM2413: 0x16-0x18 / 0x26-0x28)
	constexpr float RhythmHz[3] = {288.0f * 49716.0f * 4 / 524288.0f, 336.0f * 49716.0f * 4 / 524288.0f,
	                               448.0f * 49716.0f * 1 / 524288.0f};

	constexpr float TomBaseNote = 48.0f;
	// Rytmus Y8950 je proti melodii hlasitý: útlum 6 dB (0,75 dB kroky)
	constexpr int RhythmOPLAtten = 8;

	// YM2608 ADPCM-A: celková hlasitost rytmu 0x11 (0x3F = 0 dB, krok 0,75 dB).
	// 0x38 = -5,25 dB: vzorek v plném rozkmitu dá při velocity 127 a CC 7 = 100 špičku ~0,24
	// (FM kopák ~0,10) a hlasitý akord + kopák + snare zůstane pod 1 (tests/fmchips, syntetická
	// ROM). Se skutečnou ROM ještě neověřeno.
	constexpr uint8_t AdpcmTotalLevel = 0x38;
}

CFMChipsCore::CFMChipsCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : 48000),
	  m_nChip(0),
	  m_Family(FamOPN2),
	  m_nClock(0),
	  m_pEmu(nullptr),
	  m_nGain(1.0f),
	  m_nFMVoices(0),
	  m_nSSGVoices(0),
	  m_bRhythm(false),
	  m_nPresetCount(0),
	  m_nAge(0),
	  m_nRhythmKeys(0),
	  m_nRhythmPending(0),
	  m_bPending(false),
	  m_nSSGMixer(0x3F),
	  m_bRhythmRom(false),
	  m_pAdpcmA(nullptr),
	  m_nAdpcmASize(0),
	  m_bAdpcmACustom(false),
	  m_bAdpcmDrums(false),
	  m_nAdpcmPort(0),
	  m_nAdpcmBase(0),
	  m_nTickLeft(0)
{
	m_nTickStep = (m_nSampleRate << 8) / ControlRate;
	m_nDcX[0] = m_nDcX[1] = m_nDcY[0] = m_nDcY[1] = 0.0f;
	m_nDcR = 1.0f - 6.2831853f * 10.0f / m_nSampleRate;
	memset(m_Presets, 0, sizeof(m_Presets));
	memset(m_Program, 0, sizeof(m_Program));
	memset(m_Voices, 0, sizeof(m_Voices));
	memset(m_AdpcmAStart, 0, sizeof(m_AdpcmAStart));
	memset(m_AdpcmAEnd, 0, sizeof(m_AdpcmAEnd));
	ResetChannels();
}

CFMChipsCore::~CFMChipsCore()
{
	delete m_pEmu;
	FreeAdpcmA();
}

uint32_t CFMChipsCore::Crc32(const uint8_t* pData, size_t nSize)
{
	uint32_t nCrc = 0xFFFFFFFF;
	for (size_t i = 0; i < nSize; ++i)
	{
		nCrc ^= pData[i];
		for (unsigned k = 0; k < 8; ++k)
			nCrc = (nCrc >> 1) ^ (0xEDB88320 & (0u - (nCrc & 1)));
	}
	return ~nCrc;
}

bool CFMChipsCore::LoadRhythmRom(const uint8_t* pRom, size_t nSize)
{
	if (!pRom || nSize != RhythmRomSize)
		return false;
	memcpy(m_RhythmRom, pRom, RhythmRomSize);
	m_bRhythmRom = true;
	// YM2610 bez vlastní sady: bicí z ROM rytmu YM2608 (bez paměti zůstane FM + SSG)
	if (!m_bAdpcmACustom)
		BuildAdpcmAFromRhythmRom();
	// aktuální čip: rytmus začne hrát s novou inicializací
	if (m_pEmu && m_Family == FamOPNA)
	{
		AttachAdpcm();
		AllSoundOff();
	}
	return true;
}

void CFMChipsCore::EncodeAdpcmA(const int16_t* pSamples, size_t nSamples, uint8_t* pOut)
{
	// pro každý vzorek nibble s nejmenší chybou po dekódování (lichý počet: poslední nibble 0)
	TAdpcmAState State = {0, 0};
	for (size_t i = 0; i < nSamples; ++i)
	{
		unsigned nBest = 0;
		int nBestErr = 1 << 30;
		for (unsigned d = 0; d < 16; ++d)
		{
			TAdpcmAState Try = State;
			const int nErr = abs(Try.Next(d) - pSamples[i]);
			if (nErr < nBestErr)
			{
				nBestErr = nErr;
				nBest = d;
			}
		}
		State.Next(nBest);
		if (i % 2 == 0)
			pOut[i / 2] = static_cast<uint8_t>(nBest << 4);
		else
			pOut[i / 2] |= static_cast<uint8_t>(nBest);
	}
}

void CFMChipsCore::DecodeAdpcmA(const uint8_t* pData, size_t nBytes, int16_t* pOut)
{
	TAdpcmAState State = {0, 0};
	for (size_t i = 0; i < nBytes; ++i)
	{
		pOut[2 * i] = static_cast<int16_t>(State.Next(pData[i] >> 4));
		pOut[2 * i + 1] = static_cast<int16_t>(State.Next(pData[i] & 15));
	}
}

void CFMChipsCore::FreeAdpcmA()
{
	delete[] m_pAdpcmA;
	m_pAdpcmA = nullptr;
	m_nAdpcmASize = 0;
	m_bAdpcmACustom = false;
}

bool CFMChipsCore::BuildAdpcmAFromRhythmRom()
{
	// Šest nástrojů ROM YM2608 do bloků po 256 B pro YM2610. YM2608 hraje TOM a RIM
	// (kanály 4, 5) poloviční rychlostí, YM2610 všechny kanály stejně: tyto dva se
	// dekódují, převzorkují 2× (lineárně) a znovu zakódují; ostatní se zakódují beze
	// změny (kodér na dekódovaných datech vrátí původní nibbly). Konec bloku = ticho.
	size_t nBlocks[6], nTotal = 0;
	for (unsigned i = 0; i < 6; ++i)
	{
		const size_t nBytes = (RhythmRomEnd[i] + 1u - RhythmRomStart[i]) * (i >= 4 ? 2u : 1u);
		nBlocks[i] = (nBytes + AdpcmABlock - 1) / AdpcmABlock;
		nTotal += nBlocks[i];
	}

	uint8_t* pMem = new (std::nothrow) uint8_t[nTotal * AdpcmABlock];
	// PCM cílových bloků (nejdelší nástroj TOP má 24 bloků) a za ním dekódovaný TOM / RIM
	constexpr size_t MaxSamples = 2 * AdpcmABlock * 32;
	int16_t* pPcm = new (std::nothrow) int16_t[MaxSamples + MaxSamples / 4];
	if (!pMem || !pPcm)
	{
		delete[] pMem;
		delete[] pPcm;
		return false;
	}
	FreeAdpcmA();

	int16_t* pSrc = pPcm + MaxSamples;
	size_t nBlock = 0;
	for (unsigned i = 0; i < 6; ++i)
	{
		const size_t nBytes = RhythmRomEnd[i] + 1u - RhythmRomStart[i];
		const size_t nOut = nBlocks[i] * AdpcmABlock * 2; // vzorků v cílových blocích
		size_t nLen = 2 * nBytes;
		if (i >= 4)
		{
			DecodeAdpcmA(&m_RhythmRom[RhythmRomStart[i]], nBytes, pSrc);
			for (size_t k = 0; k < nLen; ++k)
			{
				pPcm[2 * k] = pSrc[k];
				pPcm[2 * k + 1] = static_cast<int16_t>(k + 1 < nLen ? (pSrc[k] + pSrc[k + 1]) / 2 : pSrc[k] / 2);
			}
			nLen *= 2;
		}
		else
			DecodeAdpcmA(&m_RhythmRom[RhythmRomStart[i]], nBytes, pPcm);
		memset(pPcm + nLen, 0, (nOut - nLen) * sizeof(int16_t));
		EncodeAdpcmA(pPcm, nOut, pMem + nBlock * AdpcmABlock);
		m_AdpcmAStart[i] = static_cast<uint16_t>(nBlock);
		nBlock += nBlocks[i];
		m_AdpcmAEnd[i] = static_cast<uint16_t>(nBlock - 1);
	}
	delete[] pPcm;

	m_pAdpcmA = pMem;
	m_nAdpcmASize = nTotal * AdpcmABlock;
	m_bAdpcmACustom = false;
	return true;
}

bool CFMChipsCore::LoadAdpcmASet(const uint8_t* pData, size_t nSize)
{
	if (!pData || nSize < 2 * AdpcmABlock || nSize > AdpcmAMaxSize || memcmp(pData, "ACRADPA1", 8) != 0)
		return false;
	uint16_t Start[6], End[6];
	for (unsigned i = 0; i < 6; ++i)
	{
		Start[i] = static_cast<uint16_t>(pData[8 + 4 * i] | (pData[9 + 4 * i] << 8));
		End[i] = static_cast<uint16_t>(pData[10 + 4 * i] | (pData[11 + 4 * i] << 8));
		// blok 0 je hlavička, vzorek celý v souboru
		if (Start[i] == 0 || End[i] < Start[i] || (End[i] + 1u) * AdpcmABlock > nSize)
			return false;
	}

	uint8_t* pMem = new (std::nothrow) uint8_t[nSize];
	if (!pMem)
		return false;
	memcpy(pMem, pData, nSize);
	FreeAdpcmA();
	m_pAdpcmA = pMem;
	m_nAdpcmASize = nSize;
	m_bAdpcmACustom = true;
	memcpy(m_AdpcmAStart, Start, sizeof(Start));
	memcpy(m_AdpcmAEnd, End, sizeof(End));

	if (m_pEmu && m_Family == FamOPNA)
	{
		AttachAdpcm();
		AllSoundOff();
	}
	return true;
}

void CFMChipsCore::AttachAdpcm()
{
	m_bAdpcmDrums = false;
	if (m_nChip == YM2608 && m_bRhythmRom)
	{
		m_pEmu->SetAdpcmA(m_RhythmRom, RhythmRomSize);
		m_bAdpcmDrums = true;
		m_nAdpcmPort = 0; // 0x10 klíč, 0x11 hlasitost, 0x18-0x1D pan a úroveň
		m_nAdpcmBase = 0x10;
	}
	else if (m_nChip == YM2610 && m_pAdpcmA)
	{
		m_pEmu->SetAdpcmA(m_pAdpcmA, m_nAdpcmASize);
		m_bAdpcmDrums = true;
		m_nAdpcmPort = 1; // port 1: 0x00 klíč, 0x01 hlasitost, 0x08-0x0D pan a úroveň, 0x10-0x2D adresy
		m_nAdpcmBase = 0x00;
	}
	else
		m_pEmu->SetAdpcmA(nullptr, 0);
}

unsigned CFMChipsCore::ChipChannel(unsigned nVoice) const
{
	return m_nChip == YM2610 ? YM2610Channels[nVoice & 3] : nVoice;
}

const char* CFMChipsCore::GetChipName(unsigned nChip)
{
	return nChip < ChipCount ? Chips[nChip].pName : "";
}

int CFMChipsCore::FindChip(const char* pKey)
{
	for (unsigned i = 0; pKey && i < ChipCount; ++i)
		if (strcmp(pKey, Chips[i].pKey) == 0)
			return static_cast<int>(i);
	return -1;
}

bool CFMChipsCore::SetChip(unsigned nChip)
{
	if (nChip >= ChipCount)
		return false;

	delete m_pEmu;
	m_pEmu = nullptr;

	const uint32_t nClock = Chips[nChip].nClock;
	const unsigned nRate = m_nSampleRate;
	switch (nChip)
	{
		case YM2612: m_pEmu = new (std::nothrow) TYmfmEmu<ymfm::ym2612, MixStereo>(nClock, nRate); break;
		case YM3438: m_pEmu = new (std::nothrow) TYmfmEmu<ymfm::ym3438, MixStereo>(nClock, nRate); break;
		case YM2151: m_pEmu = new (std::nothrow) TYmfmEmu<ymfm::ym2151, MixStereo>(nClock, nRate); break;
		case YM2413: m_pEmu = new (std::nothrow) TYmfmEmu<ymfm::ym2413, MixSumMono>(nClock, nRate); break;
		case YM2203: m_pEmu = new (std::nothrow) TYmfmEmu<ymfm::ym2203, MixSumMono>(nClock, nRate); break;
		case YM2608: m_pEmu = new (std::nothrow) TYmfmEmu<ymfm::ym2608, MixOPNA>(nClock, nRate); break;
		case YM2610: m_pEmu = new (std::nothrow) TYmfmEmu<ymfm::ym2610, MixOPNA>(nClock, nRate); break;
		case YM3526: m_pEmu = new (std::nothrow) TYmfmEmu<ymfm::ym3526, MixMono>(nClock, nRate); break;
		case YMF271: m_pEmu = new (std::nothrow) CYmf271Emu(nClock, nRate); break;
		default: m_pEmu = new (std::nothrow) TYmfmEmu<ymfm::y8950, MixMono>(nClock, nRate); break;
	}
	if (!m_pEmu)
		return false;

	m_nChip = nChip;
	m_nClock = nClock;
	m_nGain = Chips[nChip].nGain;
	static const TFamily Families[ChipCount] = {FamOPN2, FamOPN2, FamOPM,  FamOPLL, FamOPN,
	                                            FamOPNA, FamOPL,  FamOPNA, FamOPL,  FamOPX};
	m_Family = Families[nChip];
	AttachAdpcm();

	// Kanály: OPLL a OPL v rytmickém režimu (kanály 7-9 = bicí)
	static const uint8_t FMVoices[ChipCount] = {6, 6, 8, 6, 3, 6, 6, 4, 6, 12};
	m_nFMVoices = FMVoices[nChip];
	m_nSSGVoices = (m_Family == FamOPN || m_Family == FamOPNA) ? 3 : 0;
	m_bRhythm = m_Family == FamOPLL || m_Family == FamOPL;

	// Presety
	m_nPresetCount = 0;
	auto Add = [this](const TFMChipsPreset* pList, unsigned nCount) {
		for (unsigned i = 0; i < nCount && m_nPresetCount < MaxPresets; ++i)
			m_Presets[m_nPresetCount++] = &pList[i];
	};
	if (m_Family == FamOPLL)
		Add(FMBankOPLL, FMBankOPLLSize);
	else if (m_Family == FamOPL)
		Add(FMBankOPL, FMBankOPLSize);
	else if (m_Family == FamOPX)
		Add(FMBankOPX, FMBankOPXSize);
	else
		Add(FMBank4, FMBank4Size);
	if (m_nSSGVoices)
		Add(FMBankSSG, FMBankSSGSize);
	Add(&FMDrumKit, 1);

	for (unsigned i = 0; i < 16; ++i)
		m_Program[i] %= m_nPresetCount;

	memset(m_Voices, 0, sizeof(m_Voices));
	for (unsigned p = 0; p < ShadowPorts; ++p)
		for (unsigned a = 0; a < 256; ++a)
			m_Shadow[p][a] = 0xFFFF;
	m_nRhythmKeys = m_nRhythmPending = 0;
	m_bPending = false;
	m_nTickLeft = 0;
	ResetChannels();
	ChipInit();

	// DC filtr na klidovou úroveň čipu (jinak by start lupnul)
	float Idle[2 * 32];
	m_pEmu->Render(Idle, 32, m_nGain);
	m_nDcX[0] = Idle[2 * 31];
	m_nDcX[1] = Idle[2 * 31 + 1];
	m_nDcY[0] = m_nDcY[1] = 0.0f;
	return true;
}

const char* CFMChipsCore::GetPresetName(unsigned nIndex) const
{
	return nIndex < m_nPresetCount ? m_Presets[nIndex]->pName : "";
}

void CFMChipsCore::SetProgram(unsigned nChannel, unsigned nIndex)
{
	if (m_nPresetCount)
		m_Program[nChannel & 15] = nIndex % m_nPresetCount;
}

const TFMChipsPreset* CFMChipsCore::PresetFor(uint8_t nChannel) const
{
	return m_Presets[m_Program[nChannel & 15]];
}

void CFMChipsCore::ResetChannels()
{
	for (TMidiChannel& Channel : m_Channels)
		ResetChannel(Channel);
}

void CFMChipsCore::ResetChannel(TMidiChannel& Channel)
{
	Channel.nVolume = 100;
	Channel.nExpression = 127;
	Channel.nPan = 64;
	Channel.nModulation = 0;
	Channel.nModIndex = Channel.nFeedback = Channel.nAlgorithm = 64;
	Channel.nAttack = Channel.nDecay = Channel.nRelease = Channel.nVibRate = 64;
	Channel.bSustain = false;
	Channel.nBend = 0;
}

// ---- inicializace čipu ------------------------------------------------------------

void CFMChipsCore::ChipInit()
{
	switch (m_Family)
	{
		case FamOPNA:
			Write(0, 0x29, 0x80); // 6 kanálů FM
			// fall through
		case FamOPN2:
			Write(0, 0x22, 0x08 | 3); // LFO (pro AM v patchích) 5,56 Hz
			Write(0, 0x2B, 0x00);     // OPN2: DAC vypnutý
			// fall through
		case FamOPN:
			Write(0, 0x27, 0x00); // kanál 3 v normálním režimu
			for (unsigned v = 0; v < m_nFMVoices; ++v)
				KeyOn(v, false);
			if (m_nSSGVoices)
			{
				m_nSSGMixer = 0x3F;
				Write(0, 0x07, m_nSSGMixer);
				for (unsigned i = 0; i < 3; ++i)
					Write(0, 0x08 + i, 0);
			}
			if (m_bAdpcmDrums)
			{
				Write(m_nAdpcmPort, m_nAdpcmBase + 0x01, AdpcmTotalLevel);
				for (unsigned i = 0; i < 6; ++i)
				{
					Write(m_nAdpcmPort, m_nAdpcmBase + 0x08 + i, 0xC0 | 0x1F); // L + P, plná hlasitost nástroje
					if (m_nChip == YM2610)
					{
						// oblasti vzorků v blocích po 256 B (YM2608 je má pevně v ROM)
						Write(1, 0x10 + i, m_AdpcmAStart[i] & 0xFF);
						Write(1, 0x18 + i, m_AdpcmAStart[i] >> 8);
						Write(1, 0x20 + i, m_AdpcmAEnd[i] & 0xFF);
						Write(1, 0x28 + i, m_AdpcmAEnd[i] >> 8);
					}
				}
			}
			break;

		case FamOPM:
			Write(0, 0x01, 0x00);
			Write(0, 0x0F, 0x00); // šum vypnutý
			Write(0, 0x18, 0xC0); // LFO (pro AM v patchích)
			Write(0, 0x19, 0x00);
			Write(0, 0x19, 0x80);
			Write(0, 0x1B, 0x02);
			for (unsigned v = 0; v < m_nFMVoices; ++v)
				KeyOn(v, false);
			break;

		case FamOPLL:
			for (unsigned c = 0; c < 9; ++c)
			{
				Write(0, 0x20 + c, 0x00);
				Write(0, 0x30 + c, 0x0F);
			}
			Write(0, 0x16, 0x20);
			Write(0, 0x26, 0x05);
			Write(0, 0x17, 0x50);
			Write(0, 0x27, 0x05);
			Write(0, 0x18, 0xC0);
			Write(0, 0x28, 0x01);
			Write(0, 0x36, 0x00);
			Write(0, 0x37, 0x00);
			Write(0, 0x38, 0x00);
			Write(0, 0x0E, 0x20); // rytmický režim
			break;

		case FamOPL:
		{
			Write(0, 0x01, 0x00);
			Write(0, 0x08, 0x00);
			for (unsigned c = 0; c < 9; ++c)
				Write(0, 0xB0 + c, 0x00);
			// patche rytmu do kanálů 6-8
			static const uint8_t ModSlot[3] = {0x10, 0x11, 0x12};
			for (unsigned r = 0; r < 3; ++r)
			{
				const TOPLPatch& P = FMRhythmOPL[r];
				for (unsigned k = 0; k < 2; ++k)
				{
					const TOPLOp& Op = P.Op[k];
					const uint8_t nSlot = ModSlot[r] + 3 * k;
					Write(0, 0x20 + nSlot, (Op.AM << 7) | (Op.VIB << 6) | (Op.EG << 5) | (Op.KSR << 4) | Op.MUL);
					Write(0, 0x40 + nSlot, (Op.KSL << 6) | Op.TL);
					Write(0, 0x60 + nSlot, (Op.AR << 4) | Op.DR);
					Write(0, 0x80 + nSlot, (Op.SL << 4) | Op.RR);
				}
				Write(0, 0xC0 + 6 + r, (P.FB << 1) | P.CON);
			}
			Write(0, 0xA6, 576 & 0xFF);
			Write(0, 0xB6, (2 << 2) | (576 >> 8));
			Write(0, 0xA7, 672 & 0xFF);
			Write(0, 0xB7, (2 << 2) | (672 >> 8));
			Write(0, 0xA8, 896 & 0xFF);
			Write(0, 0xB8, (0 << 2) | (896 >> 8));
			Write(0, 0xBD, 0xC0 | 0x20); // hloubka AM a vibrata, rytmický režim
			break;
		}

		case FamOPX:
			// všech 12 skupin ve 4op režimu (sync 0), klíče vypnuté
			for (unsigned v = 0; v < m_nFMVoices; ++v)
			{
				Write(6, OPXGroup(v), 0x00);
				KeyOn(v, false);
			}
			break;
	}
}

// ---- MIDI -----------------------------------------------------------------------

void CFMChipsCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nChannel = nStatus & 0x0F;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	if (nStatus == 0xFF) // MIDI reset
	{
		AllSoundOff();
		ResetChannels();
		return;
	}

	switch (nStatus & 0xF0)
	{
		case 0x80: NoteOff(nChannel, nData1); break;
		case 0x90:
			if (nData2)
				NoteOn(nChannel, nData1, nData2);
			else
				NoteOff(nChannel, nData1);
			break;
		case 0xB0: ControlChange(nChannel, nData1, nData2); break;
		case 0xC0: SetProgram(nChannel, nData1); break;
		case 0xE0: m_Channels[nChannel].nBend = ((nData2 << 7) | nData1) - 8192; break;
		default: break;
	}
}

void CFMChipsCore::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	const TFMChipsPreset* pPreset = PresetFor(nChannel);
	if (nChannel == 9 || pPreset->Kind == KindDrums)
	{
		DrumOn(nChannel, nNote, nVelocity);
		return;
	}

	const bool bSSG = pPreset->Kind == KindSSG;
	const int nVoice = AllocateVoice(bSSG);
	if (nVoice >= 0)
		StartVoice(static_cast<unsigned>(nVoice), nChannel, nNote, nVelocity, pPreset, false);
}

void CFMChipsCore::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	for (unsigned v = 0; v < m_nFMVoices + m_nSSGVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (!Voice.bUsed || Voice.bDrum || Voice.bReleased || Voice.bSustained || Voice.nMidiChannel != nChannel ||
		    Voice.nNote != nNote)
			continue;
		if (m_Channels[nChannel].bSustain)
			Voice.bSustained = true;
		else
			ReleaseVoice(v);
	}
}

void CFMChipsCore::DrumOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	const TFMDrum* pDrum = FMChipsDrumFor(nNote);
	if (!pDrum)
		return;

	if (m_bRhythm || m_bAdpcmDrums)
	{
		TVoice Probe = {};
		Probe.nMidiChannel = nChannel;
		Probe.nVelocity = nVelocity;
		const uint8_t nAtten = static_cast<uint8_t>(Attenuation(Probe));
		if (m_bRhythm)
			RhythmHit(pDrum->nRhythmBit, nAtten, static_cast<uint8_t>(pDrum->nNote));
		else
			AdpcmRhythmHit(pDrum->nAdpcm, nAtten, m_Channels[nChannel].nPan);
		return;
	}

	// OPN / OPNA: snare, hi-hat a činely na šumu SSG, kopák a tomy FM
	const bool bSSG = m_nSSGVoices && pDrum->Type != DrumKick && pDrum->Type != DrumTom;
	const int nVoice = AllocateVoice(bSSG);
	if (nVoice >= 0)
		StartVoice(static_cast<unsigned>(nVoice), nChannel, nNote, nVelocity, nullptr, true);
}

void CFMChipsCore::ControlChange(uint8_t nChannel, uint8_t nCC, uint8_t nValue)
{
	TMidiChannel& Channel = m_Channels[nChannel];
	bool bUpdate = false;
	switch (nCC)
	{
		case 1: Channel.nModulation = nValue; break;
		case 7: Channel.nVolume = nValue; bUpdate = true; break;
		case 10: Channel.nPan = nValue; bUpdate = true; break;
		case 11: Channel.nExpression = nValue; bUpdate = true; break;
		case 70: Channel.nAlgorithm = nValue; bUpdate = true; break;
		case 71: Channel.nFeedback = nValue; bUpdate = true; break;
		case 72: Channel.nRelease = nValue; bUpdate = true; break;
		case 73: Channel.nAttack = nValue; bUpdate = true; break;
		case 74: Channel.nModIndex = nValue; bUpdate = true; break;
		case 75: Channel.nDecay = nValue; bUpdate = true; break;
		case 76: Channel.nVibRate = nValue; break;
		case 64:
			Channel.bSustain = nValue >= 64;
			if (!Channel.bSustain)
				for (unsigned v = 0; v < m_nFMVoices + m_nSSGVoices; ++v)
					if (m_Voices[v].bUsed && m_Voices[v].bSustained && m_Voices[v].nMidiChannel == nChannel)
						ReleaseVoice(v);
			break;
		case 120: AllSoundOff(); break;
		case 121:
		{
			// reset kontrolerů: hlasitost a pan zůstávají
			const uint8_t nVolume = Channel.nVolume, nPan = Channel.nPan;
			ResetChannel(Channel);
			Channel.nVolume = nVolume;
			Channel.nPan = nPan;
			bUpdate = true;
			break;
		}
		case 123:
			for (unsigned v = 0; v < m_nFMVoices + m_nSSGVoices; ++v)
				if (m_Voices[v].bUsed && !m_Voices[v].bDrum && m_Voices[v].nMidiChannel == nChannel)
					ReleaseVoice(v);
			break;
		default: break;
	}

	if (bUpdate)
		for (unsigned v = 0; v < m_nFMVoices + m_nSSGVoices; ++v)
			if (m_Voices[v].bUsed && !m_Voices[v].bDrum && m_Voices[v].nMidiChannel == nChannel && !IsSSG(v))
				LoadPatch(v);
}

void CFMChipsCore::AllSoundOff()
{
	// okamžité ticho i u ROM nástrojů a rytmu YM2413: reset a nová inicializace čipu
	if (!m_pEmu)
		return;
	m_pEmu->Reset();
	for (unsigned v = 0; v < MaxVoices; ++v)
		m_Voices[v].bUsed = m_Voices[v].bKeyOn = m_Voices[v].bPendingOn = m_Voices[v].bSustained = false;
	for (unsigned p = 0; p < ShadowPorts; ++p)
		for (unsigned a = 0; a < 256; ++a)
			m_Shadow[p][a] = 0xFFFF;
	m_nRhythmKeys = m_nRhythmPending = 0;
	m_bPending = false;
	ChipInit();
}

// ---- hlasy ----------------------------------------------------------------------

int CFMChipsCore::AllocateVoice(bool bSSG)
{
	const unsigned nFirst = bSSG ? m_nFMVoices : 0;
	const unsigned nLast = bSSG ? m_nFMVoices + m_nSSGVoices : m_nFMVoices;
	if (nFirst >= nLast)
		return -1;

	// 1. volný (nejdéle uvolněný), 2. nejstarší znějící
	int nBest = -1;
	unsigned nBestAge = ~0u;
	for (unsigned v = nFirst; v < nLast; ++v)
		if ((!m_Voices[v].bUsed || m_Voices[v].bReleased || (!bSSG && !m_Voices[v].bKeyOn && !m_Voices[v].bPendingOn)) &&
		    m_Voices[v].nAge < nBestAge)
		{
			nBest = static_cast<int>(v);
			nBestAge = m_Voices[v].nAge;
		}
	if (nBest >= 0)
		return nBest;

	for (unsigned v = nFirst; v < nLast; ++v)
		if (m_Voices[v].nAge < nBestAge)
		{
			nBest = static_cast<int>(v);
			nBestAge = m_Voices[v].nAge;
		}
	return nBest;
}

void CFMChipsCore::StartVoice(unsigned nVoice, uint8_t nChannel, uint8_t nNote, uint8_t nVelocity,
                              const TFMChipsPreset* pPreset, bool bDrum)
{
	TVoice& Voice = m_Voices[nVoice];
	const bool bRetrigger = !IsSSG(nVoice) && (Voice.bKeyOn || Voice.bPendingOn);
	if (bRetrigger && Voice.bKeyOn)
		KeyOn(nVoice, false);

	Voice.bUsed = true;
	Voice.bSustained = false;
	Voice.bReleased = false;
	Voice.bDrum = bDrum;
	Voice.nMidiChannel = nChannel;
	Voice.nNote = nNote;
	Voice.nVelocity = nVelocity;
	Voice.pPreset = pPreset;
	Voice.nAge = ++m_nAge;
	Voice.nTicks = 0;
	Voice.nEnv = 0.0f;

	if (IsSSG(nVoice))
	{
		if (bDrum)
			Voice.nEnv = 1.0f;
		SSGUpdate(nVoice);
		return;
	}

	LoadPatch(nVoice);
	UpdatePitch(nVoice);
	if (bRetrigger)
	{
		Voice.bPendingOn = true;
		m_bPending = true;
	}
	else
		KeyOn(nVoice, true);
}

void CFMChipsCore::ReleaseVoice(unsigned nVoice)
{
	TVoice& Voice = m_Voices[nVoice];
	Voice.bSustained = false;
	Voice.bReleased = true;
	Voice.nAge = ++m_nAge; // uvolněný hlas se znovu použije až po ostatních volných
	if (!IsSSG(nVoice))
	{
		Voice.bPendingOn = false;
		KeyOn(nVoice, false);
	}
}

unsigned CFMChipsCore::GetActiveChannels() const
{
	unsigned n = 0;
	for (unsigned v = 0; v < m_nFMVoices + m_nSSGVoices; ++v)
		if (IsSSG(v) ? (m_Voices[v].bUsed && !m_Voices[v].bReleased) : (m_Voices[v].bKeyOn || m_Voices[v].bPendingOn))
			++n;
	return n;
}

int CFMChipsCore::Attenuation(const TVoice& Voice) const
{
	const TMidiChannel& Channel = m_Channels[Voice.nMidiChannel & 15];
	const float n = AttenuationOf(Voice.nVelocity) + AttenuationOf(Channel.nVolume) + AttenuationOf(Channel.nExpression);
	return Clamp(static_cast<int>(n + 0.5f), 0, 127);
}

float CFMChipsCore::VoicePitch(const TVoice& Voice) const
{
	const TMidiChannel& Channel = m_Channels[Voice.nMidiChannel & 15];
	if (Voice.bDrum)
	{
		const TFMDrum* pDrum = FMChipsDrumFor(Voice.nNote);
		const float t = static_cast<float>(Voice.nTicks) / ControlRate;
		return pDrum->nNote + pDrum->nSweep * expf(-t / 0.03f);
	}

	float nNote = Voice.nNote + Voice.pPreset->nTranspose + Channel.nBend * (2.0f / 8192.0f);
	if (Channel.nModulation)
	{
		// softwarové vibrato: 5,5 Hz (CC 76: 2,75-11 Hz), hloubka CC 1 až ±0,5 půltónu
		const float nRate = 5.5f * exp2f((Channel.nVibRate - 64) / 64.0f);
		const float nPhase = static_cast<float>(Voice.nTicks) * nRate / ControlRate;
		nNote += Channel.nModulation * (0.5f / 127.0f) * sinf(6.2831853f * nPhase);
	}
	return nNote;
}

// ---- takt MIDI vrstvy -----------------------------------------------------------

void CFMChipsCore::ControlTick()
{
	for (unsigned v = 0; v < m_nFMVoices + m_nSSGVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (!Voice.bUsed)
			continue;
		++Voice.nTicks;

		if (IsSSG(v))
		{
			SSGUpdate(v);
			continue;
		}

		if (Voice.bDrum && Voice.bKeyOn && !Voice.bReleased)
		{
			const TFMDrum* pDrum = FMChipsDrumFor(Voice.nNote);
			if (Voice.nTicks * 1000u >= pDrum->nLengthMs * ControlRate)
				ReleaseVoice(v);
		}
		if (!Voice.bReleased || Voice.bDrum)
			UpdatePitch(v);
	}
}

void CFMChipsCore::Render(float* pOut, size_t nFrames)
{
	if (!m_pEmu)
	{
		memset(pOut, 0, nFrames * 2 * sizeof(float));
		return;
	}

	// nové úhozy na kanálech, které ještě zněly: klíč se vypnul, čip musí proběhnout
	if (m_bPending)
	{
		m_pEmu->Step();
		for (unsigned v = 0; v < m_nFMVoices; ++v)
			if (m_Voices[v].bPendingOn)
			{
				m_Voices[v].bPendingOn = false;
				KeyOn(v, true);
			}
		if (m_nRhythmPending)
		{
			m_nRhythmKeys |= m_nRhythmPending;
			m_nRhythmPending = 0;
			if (m_Family == FamOPLL)
				Write(0, 0x0E, 0x20 | m_nRhythmKeys);
			else
				Write(0, 0xBD, 0xE0 | m_nRhythmKeys);
		}
		m_bPending = false;
	}

	size_t nDone = 0;
	while (nDone < nFrames)
	{
		if (m_nTickLeft < 256)
		{
			ControlTick();
			m_nTickLeft += m_nTickStep;
		}
		size_t nChunk = m_nTickLeft >> 8;
		if (nChunk > nFrames - nDone)
			nChunk = nFrames - nDone;
		m_pEmu->Render(pOut + 2 * nDone, nChunk, m_nGain);
		RemoveDC(pOut + 2 * nDone, nChunk);
		nDone += nChunk;
		m_nTickLeft -= static_cast<uint32_t>(nChunk) << 8;
	}
}

void CFMChipsCore::RemoveDC(float* pOut, size_t nFrames)
{
	// horní propust ~10 Hz: YM2612 (ladder effect v ymfm) má stejnosměrný posun
	for (size_t i = 0; i < nFrames; ++i)
		for (unsigned c = 0; c < 2; ++c)
		{
			const float x = pOut[2 * i + c];
			const float y = x - m_nDcX[c] + m_nDcR * m_nDcY[c];
			m_nDcX[c] = x;
			m_nDcY[c] = y;
			pOut[2 * i + c] = y;
		}
}

// ---- ovladače registrů ----------------------------------------------------------

void CFMChipsCore::Write(unsigned nPort, uint8_t nAddr, uint8_t nValue)
{
	m_pEmu->Write(nPort, nAddr, nValue);
	m_Shadow[nPort % ShadowPorts][nAddr] = nValue;
}

void CFMChipsCore::WriteIfChanged(unsigned nPort, uint8_t nAddr, uint8_t nValue)
{
	if (m_Shadow[nPort % ShadowPorts][nAddr] != nValue)
		Write(nPort, nAddr, nValue);
}

void CFMChipsCore::KeyOn(unsigned nVoice, bool bOn)
{
	TVoice& Voice = m_Voices[nVoice];
	Voice.bKeyOn = bOn;
	switch (m_Family)
	{
		case FamOPN2:
		case FamOPNA:
		{
			const unsigned nCh = ChipChannel(nVoice);
			Write(0, 0x28, (bOn ? 0xF0 : 0x00) | (nCh % 3) | ((nCh / 3) << 2));
			break;
		}
		case FamOPN: Write(0, 0x28, (bOn ? 0xF0 : 0x00) | nVoice); break;
		case FamOPM: Write(0, 0x08, (bOn ? 0x78 : 0x00) | nVoice); break;
		case FamOPLL:
		{
			const uint16_t nOld = m_Shadow[0][0x20 + nVoice];
			Write(0, 0x20 + nVoice, ((nOld == 0xFFFF ? 0 : nOld) & 0x0F) | (bOn ? 0x10 : 0x00));
			break;
		}
		case FamOPL:
		{
			const uint16_t nOld = m_Shadow[0][0xB0 + nVoice];
			Write(0, 0xB0 + nVoice, ((nOld == 0xFFFF ? 0 : nOld) & 0x1F) | (bOn ? 0x20 : 0x00));
			break;
		}
		case FamOPX:
			// registr 0 klíčového slotu S1 se v režimu 4op kopíruje do všech 4 slotů;
			// každý zápis KON = 1 spouští obálku znovu
			Write(0, 0x00 | OPXGroup(nVoice), bOn ? 0x01 : 0x00);
			break;
	}
}

void CFMChipsCore::LoadPatch(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	if (m_Family == FamOPLL)
	{
		const int nVolume = Clamp(Attenuation(Voice) / 4, 0, 15); // 3 dB kroky
		WriteIfChanged(0, 0x30 + nVoice, static_cast<uint8_t>((Voice.pPreset->nInstrument << 4) | nVolume));
	}
	else if (m_Family == FamOPL)
		LoadPatchOPL(nVoice);
	else if (m_Family == FamOPX)
		LoadPatchOPX(nVoice);
	else
		LoadPatch4(nVoice);
}

void CFMChipsCore::LoadPatch4(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TMidiChannel& Channel = m_Channels[Voice.nMidiChannel & 15];
	const TFMPatch4& P = Voice.bDrum ? FMDrumPatches4[FMChipsDrumFor(Voice.nNote)->nPatch] : *Voice.pPreset->pFM4;

	// Knoby (64 = hodnota patche); bicí bez úprav
	const bool bEdit = !Voice.bDrum;
	const int nAlg = bEdit ? Clamp(P.ALG + (Channel.nAlgorithm - 64) / 16, 0, 7) : P.ALG;
	const int nFB = bEdit ? Clamp(P.FB + (Channel.nFeedback - 64) / 16, 0, 7) : P.FB;
	const int nModOffset = bEdit ? (64 - Channel.nModIndex) / 2 : 0;
	const int nAttack = bEdit ? (Channel.nAttack - 64) / 4 : 0;
	const int nDecay = bEdit ? (Channel.nDecay - 64) / 4 : 0;
	const int nRelease = bEdit ? (Channel.nRelease - 64) / 8 : 0;
	const int nAtten = Attenuation(Voice);

	// Pan: OPN2 / OPNA / OPM jen vlevo, vpravo nebo oba
	const uint8_t nPan = Channel.nPan;
	const bool bLeft = nPan <= 85, bRight = nPan >= 43;

	const uint8_t nCarriers = Carriers[nAlg];
	for (unsigned k = 0; k < 4; ++k)
	{
		const TFMOp4& Op = P.Op[k];
		const bool bCarrier = (nCarriers >> k) & 1;
		const int nTL = Clamp(Op.TL + (bCarrier ? nAtten : nModOffset), 0, 127);
		const int nAR = Clamp(Op.AR - nAttack, 1, 31);
		const int nDR = Clamp(Op.DR - nDecay, 0, 31);
		const int nRR = Clamp(Op.RR - nRelease, 1, 15);

		if (m_Family == FamOPM)
		{
			const uint8_t r = OpOffsetOPM[k] + nVoice;
			WriteIfChanged(0, 0x40 + r, (Op.DT << 4) | Op.MUL);
			WriteIfChanged(0, 0x60 + r, nTL);
			WriteIfChanged(0, 0x80 + r, (Op.KS << 6) | nAR);
			WriteIfChanged(0, 0xA0 + r, (Op.AM << 7) | nDR);
			WriteIfChanged(0, 0xC0 + r, Op.SR);
			WriteIfChanged(0, 0xE0 + r, (Op.SL << 4) | nRR);
		}
		else
		{
			const unsigned nCh = ChipChannel(nVoice);
			const unsigned nPort = nCh / 3;
			const uint8_t r = OpOffsetOPN[k] + nCh % 3;
			WriteIfChanged(nPort, 0x30 + r, (Op.DT << 4) | Op.MUL);
			WriteIfChanged(nPort, 0x40 + r, nTL);
			WriteIfChanged(nPort, 0x50 + r, (Op.KS << 6) | nAR);
			WriteIfChanged(nPort, 0x60 + r, (Op.AM << 7) | nDR);
			WriteIfChanged(nPort, 0x70 + r, Op.SR);
			WriteIfChanged(nPort, 0x80 + r, (Op.SL << 4) | nRR);
			WriteIfChanged(nPort, 0x90 + r, 0);
		}
	}

	if (m_Family == FamOPM)
	{
		WriteIfChanged(0, 0x20 + nVoice, (bRight ? 0x80 : 0) | (bLeft ? 0x40 : 0) | (nFB << 3) | nAlg);
		WriteIfChanged(0, 0x38 + nVoice, P.AMS & 3);
	}
	else
	{
		const unsigned nCh = ChipChannel(nVoice);
		const unsigned nPort = nCh / 3;
		const uint8_t c = nCh % 3;
		WriteIfChanged(nPort, 0xB0 + c, (nFB << 3) | nAlg);
		if (m_Family != FamOPN)
			WriteIfChanged(nPort, 0xB4 + c, (bLeft ? 0x80 : 0) | (bRight ? 0x40 : 0) | ((P.AMS & 3) << 4));
	}
}

void CFMChipsCore::LoadPatchOPL(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TMidiChannel& Channel = m_Channels[Voice.nMidiChannel & 15];
	const TOPLPatch& P = *Voice.pPreset->pOPL;

	const int nCon = Clamp(P.CON + (Channel.nAlgorithm - 64) / 32, 0, 1);
	const int nFB = Clamp(P.FB + (Channel.nFeedback - 64) / 16, 0, 7);
	const int nModOffset = (64 - Channel.nModIndex) / 4;
	const int nAttack = (Channel.nAttack - 64) / 8;
	const int nDecay = (Channel.nDecay - 64) / 8;
	const int nRelease = (Channel.nRelease - 64) / 8;
	const int nAtten = Attenuation(Voice);

	const uint8_t nModSlot = (nVoice / 3) * 8 + nVoice % 3;
	for (unsigned k = 0; k < 2; ++k)
	{
		const TOPLOp& Op = P.Op[k];
		const bool bCarrier = k == 1 || nCon == 1;
		const uint8_t nSlot = nModSlot + 3 * k;
		const int nTL = Clamp(Op.TL + (bCarrier ? nAtten : nModOffset), 0, 63);
		WriteIfChanged(0, 0x20 + nSlot, (Op.AM << 7) | (Op.VIB << 6) | (Op.EG << 5) | (Op.KSR << 4) | Op.MUL);
		WriteIfChanged(0, 0x40 + nSlot, (Op.KSL << 6) | nTL);
		WriteIfChanged(0, 0x60 + nSlot, (Clamp(Op.AR - nAttack, 1, 15) << 4) | Clamp(Op.DR - nDecay, 0, 15));
		WriteIfChanged(0, 0x80 + nSlot, (Op.SL << 4) | Clamp(Op.RR - nRelease, 1, 15));
	}
	WriteIfChanged(0, 0xC0 + nVoice, (nFB << 1) | nCon);
}

void CFMChipsCore::LoadPatchOPX(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TMidiChannel& Channel = m_Channels[Voice.nMidiChannel & 15];

	// bicí: 4op patch OPN převedený na OPX (S2 ↔ S3, algoritmus podle OPNToOPXAlg, KS + 1)
	TOPXPatch P;
	if (Voice.bDrum)
	{
		const TFMPatch4& D = FMDrumPatches4[FMChipsDrumFor(Voice.nNote)->nPatch];
		P = {OPNToOPXAlg[D.ALG & 7], D.FB, 0, 0, 0, 0, {}};
		for (unsigned k = 0; k < 4; ++k)
		{
			const TFMOp4& Op = D.Op[OPNToOPXOp[k]];
			P.Op[k] = {Op.AR, Op.DR, Op.SR, Op.RR, Op.SL, Op.TL, static_cast<uint8_t>(Op.KS + 1), Op.MUL, Op.DT, 0, 0, 0, 0};
		}
	}
	else
		P = FMPatchesOPX[Voice.pPreset->nInstrument];

	// Knoby (64 = hodnota patche); bicí bez úprav. Algoritmů je 16 (krok 8).
	const bool bEdit = !Voice.bDrum;
	const int nAlg = bEdit ? Clamp(P.ALG + (Channel.nAlgorithm - 64) / 8, 0, 15) : P.ALG;
	const int nFB = bEdit ? Clamp(P.FB + (Channel.nFeedback - 64) / 16, 0, 7) : P.FB;
	const int nModOffset = bEdit ? (64 - Channel.nModIndex) / 2 : 0;
	const int nAttack = bEdit ? (Channel.nAttack - 64) / 4 : 0;
	const int nDecay = bEdit ? (Channel.nDecay - 64) / 4 : 0;
	const int nRelease = bEdit ? (Channel.nRelease - 64) / 8 : 0;
	const int nAtten = Attenuation(Voice);

	const uint8_t g = OPXGroup(nVoice);
	const uint8_t nCarriers = CarriersOPX[nAlg];
	for (unsigned k = 0; k < 4; ++k)
	{
		const TOPXOp& Op = P.Op[k];
		const bool bCarrier = (nCarriers >> k) & 1;
		const int nTL = Clamp(Op.TL + (bCarrier ? nAtten : nModOffset), 0, 127);
		const int nAR = Clamp(Op.AR - nAttack, 1, 31);
		const int nDR = Clamp(Op.DR - nDecay, 0, 31);
		const int nRR = Clamp(Op.RR - nRelease, 1, 15);
		// FB slotu: u S1 zpětná vazba, u modulovaných slotů hloubka modulace (0 = jako OPM)
		const uint8_t nFBField = k == 0 ? static_cast<uint8_t>(nFB) : Op.ML & 7;
		WriteIfChanged(k, 0x10 | g, P.LFO);
		WriteIfChanged(k, 0x20 | g, (Op.AM ? (P.AMS & 3) << 6 : 0) | ((P.PMS & 7) << 3) | (P.LFOW & 3));
		WriteIfChanged(k, 0x30 | g, ((Op.DT & 7) << 4) | (Op.MUL & 15));
		WriteIfChanged(k, 0x40 | g, nTL);
		WriteIfChanged(k, 0x50 | g, ((Op.KS & 7) << 5) | nAR);
		WriteIfChanged(k, 0x60 | g, nDR);
		WriteIfChanged(k, 0x70 | g, Op.SR & 31);
		WriteIfChanged(k, 0x80 | g, ((Op.SL & 15) << 4) | nRR);
		WriteIfChanged(k, 0xB0 | g, ((Op.ACC & 1) << 7) | (nFBField << 4) | (Op.WS & 7));
	}

	// algoritmus a úrovně výstupů (CH0 = L, CH1 = P) se zápisem do S1 kopírují do celé skupiny.
	// Úroveň L 0-15: liché ×0,75, každé 2 o 6 dB tišší, 13+ = ticho. Pan CC 10 plynule.
	WriteIfChanged(0, 0xC0 | g, static_cast<uint8_t>(nAlg));
	const int nPan = Channel.nPan;
	const uint8_t nLeft = static_cast<uint8_t>(nPan > 64 ? ((nPan - 64) * 13 + 31) / 63 : 0);
	const uint8_t nRight = static_cast<uint8_t>(nPan < 64 ? ((64 - nPan) * 13 + 32) / 64 : 0);
	WriteIfChanged(0, 0xD0 | g, static_cast<uint8_t>((nLeft << 4) | nRight));
}

void CFMChipsCore::UpdatePitch(unsigned nVoice)
{
	const float nNote = VoicePitch(m_Voices[nVoice]);
	SetFrequency(nVoice, 440.0f * exp2f((nNote - 69.0f) / 12.0f), nNote);
}

void CFMChipsCore::SetFrequency(unsigned nVoice, float nHz, float nNote)
{
	const TVoice& Voice = m_Voices[nVoice];

	if (IsSSG(nVoice))
	{
		// tón SSG = takt SSG / (16 × perioda); ymfm (výchozí předdělička) taktuje SSG
		// taktem/2 (OPN) a taktem/4 (OPNA)
		const float nSSGClock = m_nClock / (m_Family == FamOPN ? 2.0f : 4.0f);
		const unsigned nPeriod = Clamp(static_cast<unsigned>(nSSGClock / (16.0f * nHz) + 0.5f), 1u, 4095u);
		const unsigned i = nVoice - m_nFMVoices;
		WriteIfChanged(0, 2 * i, nPeriod & 0xFF);
		WriteIfChanged(0, 2 * i + 1, nPeriod >> 8);
		return;
	}

	switch (m_Family)
	{
		case FamOPM:
		{
			// KC/KF: takt 3,579545 MHz ladí A4 = 440 Hz (KC 0x4A)
			const float n = Clamp(nNote, 13.0f, 108.98f);
			const int nInt = static_cast<int>(n);
			const unsigned nKF = static_cast<unsigned>((n - nInt) * 64.0f) & 63;
			const int nOct = (nInt - 1) / 12 - 1;
			const int nSemi = (nInt - 1) % 12;
			WriteIfChanged(0, 0x28 + nVoice, static_cast<uint8_t>((nOct << 4) | OPMNoteCode[nSemi]));
			WriteIfChanged(0, 0x30 + nVoice, static_cast<uint8_t>(nKF << 2));
			break;
		}

		case FamOPLL:
		case FamOPL:
		{
			const bool bOPLL = m_Family == FamOPLL;
			const float nRate = m_nClock / 72.0f;
			const unsigned nMax = bOPLL ? 512 : 1024;
			float nF = nHz * (bOPLL ? 524288.0f : 1048576.0f) / nRate;
			unsigned nBlock = 0;
			while (nF >= nMax - 0.5f && nBlock < 7)
			{
				nF *= 0.5f;
				++nBlock;
			}
			const unsigned nFnum = Clamp(static_cast<unsigned>(nF + 0.5f), 1u, nMax - 1);
			const uint8_t nKey = Voice.bKeyOn ? (bOPLL ? 0x10 : 0x20) : 0;
			if (bOPLL)
			{
				WriteIfChanged(0, 0x10 + nVoice, nFnum & 0xFF);
				WriteIfChanged(0, 0x20 + nVoice, nKey | (nBlock << 1) | (nFnum >> 8));
			}
			else
			{
				WriteIfChanged(0, 0xA0 + nVoice, nFnum & 0xFF);
				WriteIfChanged(0, 0xB0 + nVoice, nKey | (nBlock << 2) | (nFnum >> 8));
			}
			break;
		}

		case FamOPX:
		{
			// f = fnum · 2^(blok − 21) · fs, fs = takt/384; fnum 12 bitů v 2048-4095, blok −8..7
			const float nRate = m_nClock / 384.0f;
			float nF = nHz * 2097152.0f / nRate;
			int nBlock = 0;
			while (nF >= 4095.5f && nBlock < 7)
			{
				nF *= 0.5f;
				++nBlock;
			}
			while (nF < 2047.5f && nBlock > -8)
			{
				nF *= 2.0f;
				--nBlock;
			}
			const unsigned nFnum = Clamp(static_cast<unsigned>(nF + 0.5f), 1u, 4095u);
			const uint8_t g = OPXGroup(nVoice);
			const uint8_t nHi = static_cast<uint8_t>(((nBlock & 15) << 4) | (nFnum >> 8));
			const uint8_t nLo = nFnum & 0xFF;
			// blok a horní bity do západky (A), platí až zápisem dolních (9)
			if (m_Shadow[0][0xA0 | g] != nHi || m_Shadow[0][0x90 | g] != nLo)
			{
				Write(0, 0xA0 | g, nHi);
				Write(0, 0x90 | g, nLo);
			}
			break;
		}

		default: // OPN, OPN2, OPNA
		{
			const float nRate = m_nClock / (m_Family == FamOPN ? 72.0f : 144.0f);
			float nF = nHz * 2097152.0f / nRate;
			unsigned nBlock = 0;
			while (nF >= 2047.5f && nBlock < 7)
			{
				nF *= 0.5f;
				++nBlock;
			}
			const unsigned nFnum = Clamp(static_cast<unsigned>(nF + 0.5f), 1u, 2047u);
			const unsigned nCh = ChipChannel(nVoice);
			const unsigned nPort = nCh / 3;
			const uint8_t c = nCh % 3;
			const uint8_t nHi = static_cast<uint8_t>((nBlock << 3) | (nFnum >> 8));
			const uint8_t nLo = nFnum & 0xFF;
			// horní bity se zapíšou do západky, platí až zápisem dolních
			if (m_Shadow[nPort][0xA4 + c] != nHi || m_Shadow[nPort][0xA0 + c] != nLo)
			{
				Write(nPort, 0xA4 + c, nHi);
				Write(nPort, 0xA0 + c, nLo);
			}
			break;
		}
	}
}

void CFMChipsCore::SSGUpdate(unsigned nVoice)
{
	TVoice& Voice = m_Voices[nVoice];
	const unsigned i = nVoice - m_nFMVoices;
	const float nDt = 1000.0f / ControlRate; // ms na takt
	bool bNoise = false, bTone = true;

	if (Voice.bDrum)
	{
		const TFMDrum* pDrum = FMChipsDrumFor(Voice.nNote);
		// exponenciální doznění: -60 dB za nLengthMs
		Voice.nEnv *= expf(-6.9f * nDt / pDrum->nLengthMs);
		bNoise = true;
		bTone = pDrum->nToneHz != 0;
		if (Voice.nTicks == 0)
		{
			WriteIfChanged(0, 0x06, pDrum->nNoise & 0x1F);
			if (bTone)
				SetFrequency(nVoice, pDrum->nToneHz, 0.0f);
		}
	}
	else
	{
		const TSSGPatch& P = *Voice.pPreset->pSSG;
		if (Voice.bReleased)
			Voice.nEnv -= nDt / P.nReleaseMs;
		else
		{
			const float nT = Voice.nTicks * nDt;
			if (nT < P.nAttackMs)
				Voice.nEnv = nT / P.nAttackMs;
			else
			{
				const float nD = (nT - P.nAttackMs) / P.nDecayMs;
				Voice.nEnv = nD >= 1.0f ? P.nSustain : 1.0f - (1.0f - P.nSustain) * nD;
			}
			if (P.nSustain <= 0.0f && nT >= P.nAttackMs && Voice.nEnv <= 0.0f)
				Voice.bReleased = true;
		}
		UpdatePitch(nVoice);
	}

	if (Voice.nEnv < 0.001f)
	{
		Voice.nEnv = 0.0f;
		if (Voice.bReleased || Voice.bDrum)
			Voice.bUsed = false;
	}

	// úroveň: obálka a útlum (0,75 dB kroky) → hlasitost SSG 0-15 (~3 dB na krok)
	int nVolume = 0;
	if (Voice.bUsed && Voice.nEnv > 0.0f)
	{
		const float nDb = 20.0f * log10f(Voice.nEnv) - Attenuation(Voice) * 0.75f;
		nVolume = Clamp(static_cast<int>(15.0f + nDb / 3.0f + 0.5f), 0, 15);
	}
	WriteIfChanged(0, 0x08 + i, static_cast<uint8_t>(nVolume));

	uint8_t nMixer = m_nSSGMixer | (0x09 << i);
	if (Voice.bUsed)
	{
		if (bTone)
			nMixer &= ~(0x01 << i);
		if (bNoise)
			nMixer &= ~(0x08 << i);
	}
	m_nSSGMixer = nMixer;
	WriteIfChanged(0, 0x07, nMixer);
}

void CFMChipsCore::AdpcmRhythmHit(uint8_t nInstrument, uint8_t nAtten, uint8_t nPan)
{
	// YM2608 0x18-0x1D (YM2610 port 1 0x08-0x0D): pan L/P (bity 7/6) a hlasitost nástroje 0-31 (krok 0,75 dB jako nAtten);
	// pan CC 10 jen tři polohy (čip nemá jemnější)
	const uint8_t nPanBits = nPan < 43 ? 0x80 : nPan > 84 ? 0x40 : 0xC0;
	const uint8_t nLevel = static_cast<uint8_t>(31 - Clamp<int>(nAtten, 0, 31));
	WriteIfChanged(m_nAdpcmPort, m_nAdpcmBase + 0x08 + nInstrument, nPanBits | nLevel);
	// klíč (bit 7 = 0), nový úhoz vzorek spustí od začátku; vzorky jsou jednorázové
	Write(m_nAdpcmPort, m_nAdpcmBase, 1u << nInstrument);
}

void CFMChipsCore::RhythmHit(uint8_t nBit, uint8_t nAtten, uint8_t nNote)
{
	// hlasitost nástroje
	if (m_Family == FamOPLL)
	{
		const uint8_t nVol = static_cast<uint8_t>(Clamp(nAtten / 4, 0, 15));
		auto Nibble = [this](uint8_t nAddr, bool bHigh, uint8_t nValue) {
			uint16_t nOld = m_Shadow[0][nAddr];
			if (nOld == 0xFFFF)
				nOld = 0;
			const uint8_t nNew = bHigh ? ((nOld & 0x0F) | (nValue << 4)) : ((nOld & 0xF0) | nValue);
			WriteIfChanged(0, nAddr, nNew);
		};
		switch (nBit)
		{
			case RhythmBD: Nibble(0x36, false, nVol); break;
			case RhythmHH: Nibble(0x37, true, nVol); break;
			case RhythmSD: Nibble(0x37, false, nVol); break;
			case RhythmTOM: Nibble(0x38, true, nVol); break;
			default: Nibble(0x38, false, nVol); break;
		}
	}
	else
	{
		uint8_t nSlot;
		unsigned nPatch, nOp;
		switch (nBit)
		{
			case RhythmBD: nSlot = 0x13; nPatch = 0; nOp = 1; break;
			case RhythmHH: nSlot = 0x11; nPatch = 1; nOp = 0; break;
			case RhythmSD: nSlot = 0x14; nPatch = 1; nOp = 1; break;
			case RhythmTOM: nSlot = 0x12; nPatch = 2; nOp = 0; break;
			default: nSlot = 0x15; nPatch = 2; nOp = 1; break;
		}
		const TOPLOp& Op = FMRhythmOPL[nPatch].Op[nOp];
		WriteIfChanged(0, 0x40 + nSlot, static_cast<uint8_t>((Op.KSL << 6) | Clamp(Op.TL + nAtten + RhythmOPLAtten, 0, 63)));
	}

	// výška tomů (kanál 8, sdílí ho činel)
	if (nBit == RhythmTOM)
	{
		const float nHz = RhythmHz[2] * exp2f((nNote - TomBaseNote) / 12.0f);
		const bool bOPLL = m_Family == FamOPLL;
		const float nRate = m_nClock / 72.0f;
		const unsigned nMax = bOPLL ? 512 : 1024;
		float nF = nHz * (bOPLL ? 524288.0f : 1048576.0f) / nRate;
		unsigned nBlock = 0;
		while (nF >= nMax - 0.5f && nBlock < 7)
		{
			nF *= 0.5f;
			++nBlock;
		}
		const unsigned nFnum = Clamp(static_cast<unsigned>(nF + 0.5f), 1u, nMax - 1);
		if (bOPLL)
		{
			WriteIfChanged(0, 0x18, nFnum & 0xFF);
			WriteIfChanged(0, 0x28, (nBlock << 1) | (nFnum >> 8));
		}
		else
		{
			WriteIfChanged(0, 0xA8, nFnum & 0xFF);
			WriteIfChanged(0, 0xB8, (nBlock << 2) | (nFnum >> 8));
		}
	}

	// úhoz: znějící nástroj se musí nejdřív vypnout (čip potřebuje takt)
	const uint8_t nBase = m_Family == FamOPLL ? 0x20 : 0xE0;
	const uint8_t nAddr = m_Family == FamOPLL ? 0x0E : 0xBD;
	if (m_nRhythmKeys & nBit)
	{
		m_nRhythmKeys &= ~nBit;
		Write(0, nAddr, nBase | m_nRhythmKeys);
		m_nRhythmPending |= nBit;
		m_bPending = true;
	}
	else if (!(m_nRhythmPending & nBit))
	{
		m_nRhythmKeys |= nBit;
		Write(0, nAddr, nBase | m_nRhythmKeys);
	}
}
