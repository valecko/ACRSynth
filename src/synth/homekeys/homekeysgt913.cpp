//
// homekeysgt913.cpp
//
// ACRSynth: engine Home Keys – stroje Casio s GT913 (CTK-551, CTK-601, CTK-630,
// CTK-530, AP-10), zapojení podle MAME src/mame/casio/ctk551.cpp. MIDI jde
// do sériového vstupu jako na originálu (viz homekeyscore.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/homekeys/homekeysmachine.h"

#include <string.h>

#include <new>

#include "synth/gz70sp/gt913emu.h"

using namespace GT913Emu;

namespace
{
	// Náběh firmwaru: nejvýš 10 s emulovaného času do zapnutí příjmu MIDI,
	// pak ještě SettleMillis (firmware dokončí nastavení zvuku)
	constexpr unsigned BootLimitMillis = 10000;
	constexpr unsigned SettleMillis = 100;
	constexpr unsigned PowerHoldMillis = 150;
	constexpr unsigned BootStepSamples = 2048;

	constexpr uint64_t CyclesPerSample = gt913_device::CYCLES_PER_SAMPLE;

	using TModel = CHomeKeysCore::TModel;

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

	gt913_config MachineConfig(TModel Model)
	{
		const CHomeKeysCore::TModelInfo& Info = CHomeKeysCore::GetModelInfo(Model);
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

}

// Zapojení jednoho stroje z ctk551.cpp: vstupy portů, ADC, porty DSP,
// přepínač režimu (Normal) a zapnutí
class CGT913Machine : public gt913_device, public CHomeKeysMachine
{
public:
	CGT913Machine(TModel Model, const uint8_t* pRom)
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

public:
	~CGT913Machine() { delete[] m_pDecoded; }
	void SetDecoded(uint8_t* pDecoded) { m_pDecoded = pDecoded; }

	bool Boot(unsigned& nBootMillis) override;
	double GetNativeRate() const override { return CHomeKeysCore::GetModelInfo(m_Model).nXtal / 208.0; }
	unsigned Run(int16_t* pOut, unsigned nSamples) override;
	bool ShortMessage(uint32_t nMessage) override;
	bool SysEx(const uint8_t* pData, size_t nSize) override;
	void AllNotesOff() override;
	unsigned GetActiveVoices() const override { return sound().active_voices(); }
	unsigned GetPendingMIDIBytes() const override { return const_cast<CGT913Machine*>(this)->midi_sci().rx_pending(); }
	bool HasCrashed() const override { return illegal_hit(); }

private:
	TModel m_Model;
	u8 m_nDSPCtrl;
	u8 m_nInputSel;
	uint8_t* m_pDecoded = nullptr; // dekódovaná ROM (2 MB), patří stroji
};


bool CGT913Machine::Boot(unsigned& nBootMillis)
{
	// Náběh: firmware testuje paměť a připraví zvuk, pak zapne příjem MIDI
	const uint64_t nCPUClock = CHomeKeysCore::GetModelInfo(m_Model).nXtal / 2;
	CGT913Machine* pMachine = this;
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
	nBootMillis = static_cast<unsigned>(pMachine->total_cycles() * 1000 / nCPUClock);

	if (!pMachine->midi_sci().rx_enabled() || pMachine->standby() || pMachine->illegal_hit())
		return false;

	// Zarovnání na celý vzorek (run_until pak dává vždy celé vzorky)
	const uint64_t nAligned = (pMachine->total_cycles() / CyclesPerSample + 1) * CyclesPerSample;
	pMachine->run_until(nAligned);
	pMachine->take_samples();
	return true;
}

unsigned CGT913Machine::Run(int16_t* pOut, unsigned nSamples)
{
	if (nSamples > MAX_SAMPLES)
		nSamples = MAX_SAMPLES;
	take_samples();
	run_until(total_cycles() + nSamples * CyclesPerSample);
	const unsigned nGot = sample_count() < nSamples ? sample_count() : nSamples;
	memcpy(pOut, samples(), nGot * 2 * sizeof(int16_t));
	take_samples();
	return nGot;
}

bool CGT913Machine::ShortMessage(uint32_t nMessage)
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
		bOk = midi_sci().queue_rx(static_cast<uint8_t>(nMessage >> (8 * i))) && bOk;
	return bOk;
}

bool CGT913Machine::SysEx(const uint8_t* pData, size_t nSize)
{
	bool bOk = true;
	for (size_t i = 0; i < nSize; ++i)
		bOk = midi_sci().queue_rx(pData[i]) && bOk;
	return bOk;
}

void CGT913Machine::AllNotesOff()
{
	// Čekající bajty pryč, pak na všech kanálech: sustain off, All Sound Off, All Notes Off
	midi_sci().flush_rx();
	for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		const uint8_t nStatus = static_cast<uint8_t>(0xB0 | nChannel);
		const uint8_t Message[] = {nStatus, 0x40, 0x00, nStatus, 0x78, 0x00, nStatus, 0x7B, 0x00};
		SysEx(Message, sizeof(Message));
	}
}

CHomeKeysMachine* CreateGT913Machine(TModel Model, const uint8_t* pRom, size_t nSize)
{
	// Buffer vždy 2 MB (1MB ROM se v datovém prostoru zrcadlí maskou)
	uint8_t* pDecoded = new (std::nothrow) uint8_t[gt913_device::ROM_SIZE];
	if (!pDecoded)
		return nullptr;
	memset(pDecoded, 0, gt913_device::ROM_SIZE);
	DecodeRom(Model, pRom, pDecoded, nSize);

	CGT913Machine* pMachine = new (std::nothrow) CGT913Machine(Model, pDecoded);
	if (!pMachine)
	{
		delete[] pDecoded;
		return nullptr;
	}
	pMachine->SetDecoded(pDecoded);
	return pMachine;
}
