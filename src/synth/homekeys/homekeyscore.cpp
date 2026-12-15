//
// homekeyscore.cpp
//
// ACRSynth: engine Home Keys – klávesy Casio s GT913, emulace z MAME
// (viz include/synth/homekeys/homekeyscore.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/homekeys/homekeyscore.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <new>

#include "synth/gz70sp/gt913emu.h"
#include "synth/homekeys/homekeysnames.h"

using namespace GT913Emu;

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double KaiserBeta = 8.0;
	constexpr double CutoffFactor = 0.45; // mezní kmitočet = 0,45 × nižší z kmitočtů
	constexpr float DCPole = 0.9995f;
	constexpr float SampleScale = 1.0f / 32768.0f;

	// Náběh firmwaru: nejvýš 10 s emulovaného času do zapnutí příjmu MIDI,
	// pak ještě SettleMillis (firmware dokončí nastavení zvuku)
	constexpr unsigned BootLimitMillis = 10000;
	constexpr unsigned SettleMillis = 100;
	constexpr unsigned PowerHoldMillis = 150;
	constexpr unsigned BootStepSamples = 2048;

	constexpr uint64_t CyclesPerSample = gt913_device::CYCLES_PER_SAMPLE;

	using TModel = CHomeKeysCore::TModel;

	// Tabulka modelů (ROM_START a machine config v MAME ctk551.cpp)
	const CHomeKeysCore::TModelInfo Models[CHomeKeysCore::ModelCount] = {
		{"ctk551", "CTK-551", "msm538002e-t6gs.lsi2",      "ctk551.lsi2",   0x100000, 0x66FC34CD, 30000000, 2000, HomeKeysNames::CTK551Count},
		{"ctk601", "CTK-601", "mx23c1610mc-12ca62.lsi3",   "ctk601.lsi3",   0x200000, 0x23AE6AB1, 30000000, 1997, HomeKeysNames::CTK601Count},
		{"ctk630", "CTK-630", "mx23c1610mc-12ca20.lsi104", "ctk630.lsi104", 0x200000, 0x69EBC7E5, 20000000, 1995, HomeKeysNames::CTK630Count},
		{"ctk530", "CTK-530", "mx23c8100pc-12ca19.lsi102", "ctk530.lsi102", 0x100000, 0x961BFF85, 20000000, 1995, HomeKeysNames::CTK530Count},
		{"ap10",   "AP-10",   "mx23c8100mc-12ca17.lsi303", "ap10.lsi303",   0x100000, 0x39CAA214, 24000000, 1995, HomeKeysNames::AP10Count},
	};

	gt913_config MachineConfig(TModel Model)
	{
		const CHomeKeysCore::TModelInfo& Info = Models[static_cast<size_t>(Model)];
		gt913_config Config;
		Config.rom_size = Info.nRomSize;
		Config.cpu_clock = Info.nXtal / 2;
		Config.midi_sci = 0; // klávesy: MIDI IN na SCI0 (gz70sp SCI1)
		switch (Model)
		{
		case TModel::CTK551:
		case TModel::CTK530:
			Config.ram_size = 0; // ctk530_map: jen vnitřní RAM
			break;
		case TModel::CTK601:
			Config.ram_size = 0x8000;
			break;
		default:
			Config.ram_size = 0x2000;
			break;
		}
		return Config;
	}

	// MAME bitswap(): Bits[0] je zdrojový bit pro nejvyšší bit výsledku
	uint32_t BitSwap(uint32_t nValue, const uint8_t* pBits, unsigned nCount)
	{
		uint32_t nResult = 0;
		for (unsigned k = 0; k < nCount; ++k)
			nResult |= ((nValue >> pBits[k]) & 1u) << (nCount - 1 - k);
		return nResult;
	}


	// Dekódování ROM do pořadí bajtů CPU (big-endian), stejně jako MAME na
	// little-endian hostiteli: ROM_LOAD16_WORD_SWAP, init_ap10, init_ctk530.
	// Soubory jsou výpisy 16bitových slov little-endian (slovo i = W(i)).
	void DecodeRom(TModel Model, const uint8_t* pFile, uint8_t* pRom, size_t nSize)
	{
		static const uint8_t AP10Data[16] = {15, 14, 13, 10, 11, 12, 9, 8, 7, 6, 2, 3, 4, 5, 1, 0};
		static const uint8_t CTK530Addr[19] = {8, 9, 0, 2, 4, 6, 17, 16, 14, 12, 10, 11, 13, 15, 18, 7, 5, 3, 1};
		static const uint8_t CTK530Data[16] = {0, 2, 15, 13, 4, 6, 11, 9, 1, 3, 14, 12, 5, 7, 10, 8};

		const size_t nWords = nSize / 2;
		for (size_t i = 0; i < nWords; ++i)
		{
			const uint16_t W = static_cast<uint16_t>(pFile[2 * i] | (pFile[2 * i + 1] << 8));
			uint16_t nCPU; // slovo, jak ho čte CPU
			size_t nAddr = i;
			switch (Model)
			{
			case TModel::AP10:
			case TModel::CTK630:
				// region CPU je big-endian: po načtení a post-processu MAME je
				// nativní slovo regionu = W = slovo CPU, init_ap10 prohazuje jeho bity
				nCPU = static_cast<uint16_t>(BitSwap(W, AP10Data, 16));
				break;
			case TModel::CTK530:
				// lsi102 (ROM_REGION16_BE) i maincpu jsou big-endian: nativní slovo
				// = W, resp. slovo CPU; init_ctk530 míchá adresy i data
				nAddr = BitSwap(static_cast<uint32_t>(i), CTK530Addr, 19);
				nCPU = static_cast<uint16_t>(BitSwap(W, CTK530Data, 16));
				break;
			default:
				nCPU = W;
				break;
			}
			pRom[2 * nAddr] = static_cast<uint8_t>(nCPU >> 8);
			pRom[2 * nAddr + 1] = static_cast<uint8_t>(nCPU);
		}
	}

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
}

// Zapojení jednoho stroje z ctk551.cpp: vstupy portů, ADC, porty DSP,
// přepínač režimu (Normal) a zapnutí
class CHomeKeysMachine : public gt913_device
{
public:
	CHomeKeysMachine(TModel Model, const uint8_t* pRom)
		: gt913_device(pRom, MachineConfig(Model)),
		  m_Model(Model),
		  m_nDSPCtrl(0),
		  m_nInputSel(0x0F)
	{
		PowerOn();
	}

	// Stav po zapnutí: CTK-551 čte přepínač režimu přes klávesovou matici
	// (KI1, bity 4–7, m_switch = 0x2 Normal) – první sken matice ho hlásí
	// jako stisk
	void PowerOn()
	{
		if (m_Model == TModel::CTK551)
			kbd_event((12 << 3) | 5, true);
	}

	// Tlačítko Power (CTK-530/630/601: NMI)
	void PowerButton(bool bPressed) { set_nmi(bPressed); }

protected:
	u8 port_input(int nPort, u8, u8) override
	{
		switch (m_Model)
		{
		case TModel::CTK551:
			// P1: bit 1 pedál (aktivní v 0 = uvolněný 1), bity 4–7 LCD
			// (busy flag 0); P2 a P3 nic
			return nPort == 0 ? 0x02 : 0x00;
		case TModel::CTK530:
			// P1: bit 7 napájení z adaptéru
			return nPort == 0 ? 0x80 : 0x00;
		case TModel::CTK630:
			// P1: bit 7 adaptér; P2: bit 2 pedál (aktivní v 0)
			return nPort == 0 ? 0x80 : nPort == 1 ? 0x04 : 0x00;
		default:
			// AP-10: pedály uvolněné (aktivní v 1), CTK-601: LCD busy 0
			return 0x00;
		}
	}

	u8 adc_input(int nChannel) override
	{
		// CTK-551: AN0 napájení z adaptéru (0), AN1 kolečko ladění uprostřed
		if (m_Model == TModel::CTK551 && nChannel == 1)
			return 0x7F;
		return 0x00;
	}

	// 0x380000-0x3fffff: DSP (MAME ho neemuluje); bajty 0–2 data, příkaz,
	// řízení; bajt 3 = porty DSP A/B podle bitu 4 řízení
	u8 ext_read8(u32 nAddress) override
	{
		if ((nAddress & 3) != 3 || m_Model != TModel::CTK601 || !(m_nDSPCtrl & 0x10))
			return 0;
		// CTK-601 port B: bity 0–3 tlačítka panelu vybraná portem A (aktivní
		// v 0); IN0 = přepínač režimu (Normal = 0x8 -> 0x7), bit 4 pedál
		u8 nResult = 0xFF;
		if (!(m_nInputSel & 1))
			nResult &= static_cast<u8>(~0x08 & 0x0F);
		return static_cast<u8>((nResult & 0x0F) | 0x10);
	}

	void ext_write8(u32 nAddress, u8 nData) override
	{
		if (m_Model == TModel::AP10 || m_Model == TModel::CTK630 || m_Model == TModel::CTK601)
		{
			if ((nAddress & 3) == 2)
				m_nDSPCtrl = nData;
			else if ((nAddress & 3) == 3 && !(m_nDSPCtrl & 0x10) && m_Model == TModel::CTK601)
				m_nInputSel = nData & 0x0F; // CTK-601 port A: výběr řádku tlačítek
		}
	}

private:
	TModel m_Model;
	u8 m_nDSPCtrl;
	u8 m_nInputSel;
};

CHomeKeysCore::CHomeKeysCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : 48000),
	  m_Model(TModel::CTK551),
	  m_pRom(nullptr),
	  m_pMachine(nullptr),
	  m_nBootMillis(0)
{
	InitResampler(30000000.0 / 208.0);
}

CHomeKeysCore::~CHomeKeysCore()
{
	delete m_pMachine;
	delete[] m_pRom;
}

const CHomeKeysCore::TModelInfo& CHomeKeysCore::GetModelInfo(TModel Model)
{
	const size_t nIndex = static_cast<size_t>(Model);
	return Models[nIndex < ModelCount ? nIndex : 0];
}

uint32_t CHomeKeysCore::CRC32(const uint8_t* pData, size_t nSize)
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

bool CHomeKeysCore::Start(TModel Model, const uint8_t* pRom, size_t nSize)
{
	delete m_pMachine;
	m_pMachine = nullptr;
	m_nBootMillis = 0;

	if (static_cast<size_t>(Model) >= ModelCount)
		return false;
	const TModelInfo& Info = Models[static_cast<size_t>(Model)];
	if (!pRom || nSize != Info.nRomSize)
		return false;

	// Buffer vždy 2 MB (1MB ROM se v datovém prostoru zrcadlí maskou)
	if (!m_pRom)
	{
		m_pRom = new (std::nothrow) uint8_t[gt913_device::ROM_SIZE];
		if (!m_pRom)
			return false;
	}
	memset(m_pRom, 0, gt913_device::ROM_SIZE);
	DecodeRom(Model, pRom, m_pRom, nSize);
	m_Model = Model;

	CHomeKeysMachine* pMachine = new (std::nothrow) CHomeKeysMachine(Model, m_pRom);
	if (!pMachine)
		return false;

	// Náběh: firmware testuje paměť a připraví zvuk, pak zapne příjem MIDI
	const uint64_t nCPUClock = Info.nXtal / 2;
	const uint64_t nLimit = nCPUClock * BootLimitMillis / 1000;
	auto RunBlock = [pMachine]() {
		pMachine->run_until(pMachine->total_cycles() + BootStepSamples * CyclesPerSample);
		pMachine->take_samples();
	};
	// Firmware čeká v úsporném režimu na tlačítko Power (CTK-601 se po studeném
	// startu sám vypne – auto power off): stisk a uvolnění = NMI
	// Stisk drží PowerHoldMillis: firmware po probuzení přepne hranu NMI a čeká
	// na uvolnění (v MAME se NMI uvolní nejdřív za 100 ms)
	auto RunMillis = [pMachine, nCPUClock, &RunBlock](unsigned nMillis) {
		const uint64_t nEnd = pMachine->total_cycles() + nCPUClock * nMillis / 1000;
		while (pMachine->total_cycles() < nEnd && !pMachine->illegal_hit())
			RunBlock();
	};
	auto PowerIfStandby = [pMachine, &RunMillis]() {
		if (!pMachine->standby())
			return;
		pMachine->PowerButton(true);
		RunMillis(PowerHoldMillis);
		pMachine->PowerButton(false);
		RunMillis(PowerHoldMillis);
	};
	while ((!pMachine->midi_sci().rx_enabled() || pMachine->standby()) && pMachine->total_cycles() < nLimit &&
	       !pMachine->illegal_hit())
	{
		PowerIfStandby();
		RunBlock();
	}
	const uint64_t nSettle = pMachine->total_cycles() + nCPUClock * SettleMillis / 1000;
	while (pMachine->total_cycles() < nSettle && !pMachine->illegal_hit())
	{
		PowerIfStandby();
		RunBlock();
	}
	m_nBootMillis = static_cast<unsigned>(pMachine->total_cycles() * 1000 / nCPUClock);

	if (!pMachine->midi_sci().rx_enabled() || pMachine->standby() || pMachine->illegal_hit())
	{
		delete pMachine;
		return false;
	}

	// Zarovnání na celý vzorek (run_until pak dává vždy celé vzorky)
	const uint64_t nAligned = (pMachine->total_cycles() / CyclesPerSample + 1) * CyclesPerSample;
	pMachine->run_until(nAligned);
	pMachine->take_samples();

	m_pMachine = pMachine;
	InitResampler(Info.nXtal / 208.0);
	return true;
}

bool CHomeKeysCore::QueueByte(uint8_t nByte)
{
	return m_pMachine && m_pMachine->midi_sci().queue_rx(nByte);
}

bool CHomeKeysCore::ShortMessage(uint32_t nMessage)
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

bool CHomeKeysCore::SysEx(const uint8_t* pData, size_t nSize)
{
	bool bOk = true;
	for (size_t i = 0; i < nSize; ++i)
		bOk = QueueByte(pData[i]) && bOk;
	return bOk;
}

void CHomeKeysCore::AllNotesOff()
{
	if (!m_pMachine)
		return;

	// Čekající bajty pryč, pak na všech kanálech: sustain off, All Sound Off, All Notes Off
	m_pMachine->midi_sci().flush_rx();
	for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		const uint8_t nStatus = static_cast<uint8_t>(0xB0 | nChannel);
		const uint8_t Message[] = {nStatus, 0x40, 0x00, nStatus, 0x78, 0x00, nStatus, 0x7B, 0x00};
		SysEx(Message, sizeof(Message));
	}
}

unsigned CHomeKeysCore::GetActiveVoices() const
{
	return m_pMachine ? m_pMachine->sound().active_voices() : 0;
}

unsigned CHomeKeysCore::GetPendingMIDIBytes() const
{
	return m_pMachine ? m_pMachine->midi_sci().rx_pending() : 0;
}

bool CHomeKeysCore::HasCrashed() const
{
	return m_pMachine && m_pMachine->illegal_hit();
}

const char* CHomeKeysCore::GetPresetName(TModel Model, unsigned nPreset)
{
	return HomeKeysNames::Get(static_cast<unsigned>(Model), nPreset);
}

// --- Převzorkování ---------------------------------------------------------

void CHomeKeysCore::InitResampler(double nNativeRate)
{
	const double nIn = nNativeRate, nOut = m_nSampleRate;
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
	m_nStep = static_cast<uint64_t>(nNativeRate / m_nSampleRate * 4294967296.0);
	m_nDCIn[0] = m_nDCIn[1] = 0.0f;
	m_nDCOut[0] = m_nDCOut[1] = 0.0f;
}

// Další blok nativních vzorků: CPU poběží RunSamples vzorků (MIDI, firmware, zvuk)
void CHomeKeysCore::FillInput()
{
	unsigned nCount = RunSamples;
	if (m_nFill + nCount > InCap)
		nCount = InCap - m_nFill;

	if (!m_pMachine)
	{
		for (unsigned n = 0; n < nCount; ++n)
			m_In[0][m_nFill + n] = m_In[1][m_nFill + n] = 0.0f;
		m_nFill += nCount;
		return;
	}

	m_pMachine->take_samples();
	m_pMachine->run_until(m_pMachine->total_cycles() + nCount * CyclesPerSample);
	const unsigned nGot = m_pMachine->sample_count() < nCount ? m_pMachine->sample_count() : nCount;
	const int16_t* pSamples = m_pMachine->samples();
	for (unsigned n = 0; n < nGot; ++n)
	{
		m_In[0][m_nFill + n] = pSamples[2 * n] * SampleScale;
		m_In[1][m_nFill + n] = pSamples[2 * n + 1] * SampleScale;
	}
	m_nFill += nGot;
	m_pMachine->take_samples();
}

void CHomeKeysCore::Render(float* pOut, size_t nFrames)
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
