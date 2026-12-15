//
// homekeyshd6301.cpp
//
// ACRSynth: engine Home Keys – klávesy Yamaha s HD6301Y0 a čipem FM (zapojení
// podle MAME, BSD-3, autor Carl):
//   - PSR-11 (1986, yamaha/ympsr11.cpp): CPU 3,58 MHz, YM3812 (OPL2) na
//     adresách 0x1ffe–0x1fff, klávesy čte port 2 (výběr porty 5 a 6, aktivní v 1)
//   - PSS-170 (1986, yamaha/ympss170.cpp): CPU 4 MHz, YM2413 (OPLL) zapisovaný
//     přes porty 3 a 7, klávesy čte port 4 (výběr porty 5 a 6, aktivní v 0)
// Oba stroje nemají MIDI: noty a program change převádí CKeyMatrixMachine na
// stisky kláves a tlačítek hlasů (homekeysmachine.h). Čipy FM jsou z ymfm
// (external/ymfm), stejně jako u ostatních enginů.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/homekeys/homekeysmachine.h"

#include <new>

#include "synth/homekeys/hd6301emu.h"
#include "ymfm_opl.h"

using namespace HD6301Emu;

namespace
{
	using TModel = CHomeKeysCore::TModel;

	constexpr double FMClock = 3579545.0;       // YM3812 i YM2413 (krystal 3,58 MHz)
	constexpr double NativeRate = FMClock / 72; // 49 716 Hz
	constexpr unsigned FMClocksPerSample = 72;
	constexpr unsigned LowNote = 36;            // C2, nejnižší klávesa (49 kláves)
	constexpr unsigned HighNote = 84;           // C6
	constexpr unsigned KeyCount = HighNote - LowNote + 1;
	constexpr unsigned RowCount = 17;
	constexpr unsigned BootMillis = 1000;       // náběh: firmware nemá znak „hotovo“
	constexpr unsigned EventStep = 16;          // události kláves po 16 vzorcích (0,3 ms)

	// Kód tlačítka panelu na řádku nRow (8–16) matice, bit nBit
	constexpr unsigned ButtonCode(unsigned nRow, unsigned nBit) { return 128 + (nRow - 8) * 8 + nBit; }
}

// Společný základ: CPU, časování CPU proti vzorkům FM, klávesová matice
class CHD6301Machine : public hd6301y_device, public CKeyMatrixMachine
{
public:
	CHD6301Machine(TModel Model, const uint8_t* pRom)
		: hd6301y_device(pRom),
		  CKeyMatrixMachine(LowNote, HighNote, NativeRate),
		  m_Model(Model),
		  m_nCycleFrac(0),
		  m_nKeyOn(0)
	{
		// takt CPU (E = krystal / 4) v cyklech na vzorek FM, 32.32
		const double nCycles = CHomeKeysCore::GetModelInfo(Model).nXtal / 4.0 / NativeRate;
		m_nCycleStep = static_cast<uint64_t>(nCycles * 4294967296.0);
		for (uint8_t& nRow : m_Rows)
			nRow = 0;
	}

	bool Boot(unsigned& nBootMillis) override
	{
		reset();
		ResetChip();
		int16_t Buffer[2 * 256];
		const unsigned nSamples = static_cast<unsigned>(NativeRate * BootMillis / 1000);
		for (unsigned n = 0; n < nSamples && !illegal_hit(); n += 256)
			Run(Buffer, 256);
		nBootMillis = BootMillis;
		return !illegal_hit() && !standby();
	}

	double GetNativeRate() const override { return NativeRate; }

	unsigned Run(int16_t* pOut, unsigned nSamples) override
	{
		for (unsigned n = 0; n < nSamples; ++n)
		{
			if (m_nTime % EventStep == 0)
			{
				ProcessEvents(m_nTime);
				UpdateRows();
			}
			m_nCycleFrac += m_nCycleStep;
			run(static_cast<int>(m_nCycleFrac >> 32));
			m_nCycleFrac &= 0xFFFFFFFFu;

			const int16_t nSample = Generate();
			pOut[2 * n] = nSample;
			pOut[2 * n + 1] = nSample;
			++m_nTime;
		}
		return nSamples;
	}

	unsigned GetActiveVoices() const override
	{
		unsigned nCount = 0;
		for (uint32_t nBits = m_nKeyOn; nBits; nBits &= nBits - 1)
			++nCount;
		return nCount;
	}

	bool HasCrashed() const override { return illegal_hit(); }

protected:
	virtual void ResetChip() = 0;
	virtual int16_t Generate() = 0;

	// Řádek matice nRow s klávesou k (0 = C2) a jejím bitem
	virtual void KeyPosition(unsigned k, unsigned& nRow, unsigned& nBit) const = 0;

	static int16_t Clamp(int32_t nValue)
	{
		return static_cast<int16_t>(nValue > 32767 ? 32767 : nValue < -32768 ? -32768 : nValue);
	}

	// Řádky matice (aktivní v 1) podle stisknutých kláves a tlačítek
	void UpdateRows()
	{
		for (uint8_t& nRow : m_Rows)
			nRow = 0;
		for (unsigned k = 0; k < KeyCount; ++k)
			if (IsDown(LowNote + k))
			{
				unsigned nRow, nBit;
				KeyPosition(k, nRow, nBit);
				m_Rows[nRow] |= static_cast<uint8_t>(1u << nBit);
			}
		for (unsigned nRow = 8; nRow < RowCount; ++nRow)
			for (unsigned nBit = 0; nBit < 8; ++nBit)
				if (IsDown(ButtonCode(nRow, nBit)))
					m_Rows[nRow] |= static_cast<uint8_t>(1u << nBit);
	}

	TModel m_Model;
	uint64_t m_nCycleStep;
	uint64_t m_nCycleFrac;
	uint8_t m_Rows[RowCount];
	uint32_t m_nKeyOn; // kanály FM s key on (počet aktivních hlasů)
};

// --- PSR-11: YM3812 ------------------------------------------------------------

class CPSR11Machine : public CHD6301Machine, public ymfm::ymfm_interface
{
public:
	CPSR11Machine(const uint8_t* pRom)
		: CHD6301Machine(TModel::PSR11, pRom),
		  m_Chip(*this),
		  m_nAddress(0),
		  m_nP5(0),
		  m_nP6(0)
	{
		m_nTimer[0] = m_nTimer[1] = -1;
	}

protected:
	void ResetChip() override
	{
		m_Chip.reset();
		m_nKeyOn = 0;
	}

	int16_t Generate() override
	{
		// časovače OPL (firmware může číst jejich příznaky ve stavovém registru)
		for (unsigned t = 0; t < 2; ++t)
			if (m_nTimer[t] >= 0)
			{
				m_nTimer[t] -= FMClocksPerSample;
				if (m_nTimer[t] < 0)
					m_engine->engine_timer_expired(t);
			}
		m_Chip.generate(&m_Out, 1);
		return Clamp(m_Out.data[0]);
	}

	// ymfm: časovač v taktech čipu (-1 = vypnutý)
	void ymfm_set_timer(uint32_t tnum, int32_t duration_in_clocks) override
	{
		if (tnum < 2)
			m_nTimer[tnum] = duration_in_clocks;
	}

	// map(0x1ffe, 0x1fff): YM3812
	u8 ext_read(u16 nAddress) override
	{
		if (nAddress == 0x1ffe || nAddress == 0x1fff)
			return m_Chip.read(nAddress & 1);
		return 0;
	}

	void ext_write(u16 nAddress, u8 nData) override
	{
		if (nAddress != 0x1ffe && nAddress != 0x1fff)
			return;
		m_Chip.write(nAddress & 1, nData);
		if (!(nAddress & 1))
			m_nAddress = nData;
		else if (m_nAddress >= 0xB0 && m_nAddress <= 0xB8)
		{
			// key on = bit 5 registru B0–B8
			const uint32_t nMask = 1u << (m_nAddress - 0xB0);
			m_nKeyOn = (nData & 0x20) ? (m_nKeyOn | nMask) : (m_nKeyOn & ~nMask);
		}
	}

	void port_output(int nPort, u8 nData, u8) override
	{
		if (nPort == 4)
			m_nP5 = nData;
		else if (nPort == 5)
			m_nP6 = nData; // bit 6 LED tempa, bit 7 nezapojený
	}

	// yamaha_psr11_state::p2_r
	u8 port_input(int nPort) override
	{
		if (nPort != 1)
			return 0xFF;

		int i;
		const int p6 = m_nP6 & 0x3f;
		if (p6 == 0x30)
			return !m_nP5 ? m_Rows[16] : 0;

		if (((p6 & 0x30) == 0x20) && (p6 & 0xf))
		{
			if (!m_nP5)
			{
				for (i = 0; i < 4; i++)
					if (p6 & (1 << i))
						break;
				return m_Rows[i + 12];
			}
			return 0;
		}

		for (i = 0; i < 8; i++)
			if (m_nP5 & (1 << i))
				break;

		if ((p6 == 0x20) && (i < 4))
			return m_Rows[i + 8];
		else if (!p6 && (i < 8))
			return m_Rows[i];
		return 0;
	}

	// P7: C2 (bit 6) – F#2 (bit 0); P6 G2 – C3 ... P0 G5 – C6 (bity 5 až 0)
	void KeyPosition(unsigned k, unsigned& nRow, unsigned& nBit) const override
	{
		if (k < 7)
		{
			nRow = 7;
			nBit = 6 - k;
			return;
		}
		const unsigned j = k - 7;
		nRow = 6 - j / 6;
		nBit = 5 - j % 6;
	}

	// 16 tlačítek hlasů: řádky P10 a P11
	unsigned VoiceButtons(unsigned nPreset, unsigned* pButtons, unsigned nMax) const override
	{
		if (!nMax)
			return 0;
		const unsigned nVoice = nPreset % 16;
		pButtons[0] = ButtonCode(10 + nVoice / 8, nVoice % 8);
		return 1;
	}

private:
	ymfm::ym3812 m_Chip;
	ymfm::ym3812::output_data m_Out;
	int32_t m_nTimer[2];
	uint8_t m_nAddress;
	uint8_t m_nP5, m_nP6;
};

// --- PSS-170: YM2413 -------------------------------------------------------------

class CPSS170Machine : public CHD6301Machine, public ymfm::ymfm_interface
{
public:
	CPSS170Machine(const uint8_t* pRom)
		: CHD6301Machine(TModel::PSS170, pRom),
		  m_Chip(*this),
		  m_nAddress(0),
		  m_nP3(0),
		  m_nP5(0xFF),
		  m_nP6(0xFF)
	{
	}

protected:
	void ResetChip() override
	{
		m_Chip.reset();
		m_nKeyOn = 0;
	}

	int16_t Generate() override
	{
		m_Chip.generate(&m_Out, 1);
		int32_t nSum = 0;
		for (uint32_t i = 0; i < ymfm::ym2413::OUTPUTS; ++i)
			nSum += m_Out.data[i];
		return Clamp(nSum);
	}

	void port_output(int nPort, u8 nData, u8) override
	{
		switch (nPort)
		{
		case 2: m_nP3 = nData; break;
		case 4: m_nP5 = nData; break;
		case 5: m_nP6 = nData; break;
		case 6:
			// P7: bit 1 v 0 = zápis do YM2413 (adresa = bit 0, data = port 3),
			// bit 4 v 0 = reset YM2413; P1 a P2 jsou displej (neemuluje se)
			if (!(nData & 2))
				WriteChip(nData & 1, m_nP3);
			if (!(nData & 0x10))
				ResetChip();
			break;
		default:
			break;
		}
	}

	// yamaha_pss170_state::p4_r (klávesy aktivní v 0)
	u8 port_input(int nPort) override
	{
		if (nPort != 3)
			return 0xFF;
		u8 nData = 0xFF;
		for (int i = 0; i < 8; i++)
			if (!(m_nP5 & (1 << i)))
				nData &= static_cast<u8>(~m_Rows[i]);
		for (int i = 0; i < 6; i++)
			if (!(m_nP6 & (1 << i)))
				nData &= static_cast<u8>(~m_Rows[i + 8]);
		return nData;
	}

	// P8 bit 0: C2; P7 C#2 – F#2 ... P0 G5 – C6 (bity 5 až 0)
	void KeyPosition(unsigned k, unsigned& nRow, unsigned& nBit) const override
	{
		if (k == 0)
		{
			nRow = 8;
			nBit = 0;
			return;
		}
		const unsigned j = k - 1;
		nRow = 7 - j / 6;
		nBit = 5 - j % 6;
	}

	// Hlas 00–99: dvě číslice (0–4 řádek P12, 5–9 řádek P13, bity 0–4)
	unsigned VoiceButtons(unsigned nPreset, unsigned* pButtons, unsigned nMax) const override
	{
		if (nMax < 2)
			return 0;
		const unsigned nVoice = nPreset % 100;
		const unsigned Digits[2] = {nVoice / 10, nVoice % 10};
		for (unsigned i = 0; i < 2; ++i)
			pButtons[i] = ButtonCode(Digits[i] < 5 ? 12 : 13, Digits[i] % 5);
		return 2;
	}

private:
	void WriteChip(unsigned nOffset, uint8_t nData)
	{
		m_Chip.write(nOffset, nData);
		if (!nOffset)
			m_nAddress = nData;
		else if (m_nAddress >= 0x20 && m_nAddress <= 0x28)
		{
			// key on = bit 4 registru 20–28
			const uint32_t nMask = 1u << (m_nAddress - 0x20);
			m_nKeyOn = (nData & 0x10) ? (m_nKeyOn | nMask) : (m_nKeyOn & ~nMask);
		}
	}

	ymfm::ym2413 m_Chip;
	ymfm::ym2413::output_data m_Out;
	uint8_t m_nAddress;
	uint8_t m_nP3, m_nP5, m_nP6;
};

CHomeKeysMachine* CreateHD6301Machine(TModel Model, const uint8_t* pRom, size_t nSize)
{
	if (nSize != 0x4000)
		return nullptr;
	if (Model == TModel::PSS170)
		return new (std::nothrow) CPSS170Machine(pRom);
	return new (std::nothrow) CPSR11Machine(pRom);
}
