//
// homekeysgew7.cpp
//
// ACRSynth: engine Home Keys – Yamaha PSR-150 (1992) s čipem GEW7 (YMW270-F:
// W65C02 + 12hlasé PCM, 8 MHz), zapojení podle MAME yamaha/ympsr150.cpp
// (BSD-3, autor Devin Acker). Klaviatura 61 kláves (C1–C6 podle MAME, MIDI
// 36–96), výběr řádků matice porty B, A (bity 6–7) a F (bity 0–3, 5),
// návrat porty A (bity 0–5) a C (bity 0–1), vše aktivní v 0. Přepínač režimu
// na portu C stojí na „Voice“. Hlas se volí dvěma číslicemi na číselníku.
// MIDI nemá: noty a program change převádí CKeyMatrixMachine (homekeysmachine.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/homekeys/homekeysmachine.h"

#include <new>

#include "synth/homekeys/gew7emu.h"

using namespace GEW7Emu;

namespace
{
	using TModel = CHomeKeysCore::TModel;

	constexpr u32 Clock = 8000000;                                 // 8_MHz_XTAL
	constexpr unsigned CyclesPerSample = gew7_pcm::CLOCK_DIVIDER;  // 72
	constexpr double NativeRate = double(Clock) / CyclesPerSample; // 111 111 Hz
	constexpr unsigned LowNote = 36;
	constexpr unsigned HighNote = 96;
	constexpr unsigned RowCount = 15;                              // KEY0–KEY14
	constexpr unsigned BootMillis = 1500;
	constexpr unsigned EventStep = 32;
	// Střídavá vazba výstupu (FILTER_RC set_ac: RC = 10 kΩ · 1 µF, asi 16 Hz):
	// firmware v klidu záměrně drží stejnosměrný posun
	constexpr float DCCutoff = 16.0f;

	// Kód tlačítka panelu na řádku nRow (11–14), bit nBit
	constexpr unsigned ButtonCode(unsigned nRow, unsigned nBit) { return 128 + (nRow - 11) * 8 + nBit; }

	// Číselník 0–9 (KEY11–KEY13, ympsr150.cpp): řádek, bit
	constexpr uint8_t Keypad[10][2] = {
		{12, 3}, {12, 4}, {12, 6}, {12, 7}, {13, 7}, {11, 4}, {11, 3}, {13, 6}, {11, 6}, {11, 7},
	};
}

class CPSR150Machine : public gew7_device, public CKeyMatrixMachine
{
public:
	CPSR150Machine(const uint8_t* pRom, size_t nSize)
		: gew7_device(pRom, static_cast<u32>(nSize), Clock),
		  CKeyMatrixMachine(LowNote, HighNote, NativeRate),
		  m_nKeySel(0),
		  m_nSwitch(0x2), // "Voice Play"
		  m_nPF(0xFF)
	{
		for (uint8_t& nRow : m_Rows)
			nRow = 0;

		// Klávesy (ympsr150.cpp, KEY0–KEY10): řádky po šesti klávesách,
		// vzor A = C(o+12), G, B, A#, A, G# a vzor B = F#, C#, F, E, D#, D
		static const uint8_t PatternA[6] = {12, 7, 11, 10, 9, 8};
		static const uint8_t PatternB[6] = {6, 1, 5, 4, 3, 2};
		static const uint8_t RowsA[5] = {5, 10, 2, 3, 0}; // oktávy od C1
		static const uint8_t RowsB[5] = {4, 6, 7, 1, 8};
		for (unsigned o = 0; o < 5; ++o)
			for (unsigned b = 0; b < 6; ++b)
			{
				SetKey(o * 12 + PatternA[b], RowsA[o], b);
				SetKey(o * 12 + PatternB[b], RowsB[o], b);
			}
		SetKey(0, 9, 0); // C1
	}

	bool Boot(unsigned& nBootMillis) override
	{
		reset();
		int16_t Buffer[2 * 256];
		const unsigned nSamples = static_cast<unsigned>(NativeRate * BootMillis / 1000);
		for (unsigned n = 0; n < nSamples; n += 256)
			Run(Buffer, 256);
		nBootMillis = BootMillis;
		return true;
	}

	double GetNativeRate() const override { return NativeRate; }

	unsigned Run(int16_t* pOut, unsigned nSamples) override
	{
		const float nPole = 1.0f - 6.2831853f * DCCutoff / static_cast<float>(NativeRate);
		for (unsigned n = 0; n < nSamples; ++n)
		{
			if (m_nTime % EventStep == 0)
			{
				ProcessEvents(m_nTime);
				UpdateRows();
			}
			run(CyclesPerSample);
			s32 nLeft, nRight;
			pcm().generate(nLeft, nRight);

			// horní propust prvního řádu (střídavá vazba)
			const float L = static_cast<float>(nLeft), R = static_cast<float>(nRight);
			m_nDCOut[0] = L - m_nDCIn[0] + nPole * m_nDCOut[0];
			m_nDCOut[1] = R - m_nDCIn[1] + nPole * m_nDCOut[1];
			m_nDCIn[0] = L;
			m_nDCIn[1] = R;
			pOut[2 * n] = Clamp(m_nDCOut[0]);
			pOut[2 * n + 1] = Clamp(m_nDCOut[1]);
			++m_nTime;
		}
		return nSamples;
	}

	unsigned GetActiveVoices() const override { return pcm().active_voices(); }
	bool HasCrashed() const override { return false; } // W65C02 nemá neplatné instrukce

protected:
	u8 port_input(int nPort) override
	{
		switch (nPort)
		{
		case 0: // PA: bity 0–5 = keys_r<0> (aktivní v 0), 6–7 výstup
			return static_cast<u8>(0xC0 | (~SelectedKeys() & 0x3F));
		case 2: // PC: bity 0–1 = keys_r<6>, 2–4 = přepínač režimu (aktivní v 0)
			return static_cast<u8>((~(SelectedKeys() >> 6) & 0x03) | ((~m_nSwitch & 0x07) << 2));
		case 5: // PF: bity 0–3, 5 výstup, bit 4 nezapojený (0), 6–7 nezapojené (1)
			return static_cast<u8>(0xC0 | (m_nPF & 0x2F));
		default:
			return 0xFF;
		}
	}

	void port_output(int nPort, u8 nData, u8 nDDR) override
	{
		switch (nPort)
		{
		case 0: // PA bity 6–7 -> výběr 8–9 (aktivní v 0)
			if (nDDR & 0xC0)
				SetSel(8, 2, ~nData >> 6);
			break;
		case 1: // PB -> výběr 0–7
			if (nDDR)
				SetSel(0, 8, ~nData);
			break;
		case 5:
			// port_pullup_w<5>: nezapojené vstupy drží pull-up v 1
			m_nPF = static_cast<u8>((nData & nDDR) | ~nDDR);
			SetSel(11, 4, ~m_nPF);      // bity 0–3 -> výběr 11–14
			SetSel(10, 1, ~m_nPF >> 5); // bit 5 -> výběr 10
			break;
		default:
			break;
		}
	}

	// 10 tlačítek číselníku: hlas 00–99 dvěma číslicemi
	unsigned VoiceButtons(unsigned nPreset, unsigned* pButtons, unsigned nMax) const override
	{
		if (nMax < 2)
			return 0;
		const unsigned nVoice = nPreset % 100;
		const unsigned Digits[2] = {nVoice / 10, nVoice % 10};
		for (unsigned i = 0; i < 2; ++i)
			pButtons[i] = ButtonCode(Keypad[Digits[i]][0], Keypad[Digits[i]][1]);
		return 2;
	}

private:
	static int16_t Clamp(float nValue)
	{
		return static_cast<int16_t>(nValue > 32767.0f ? 32767 : nValue < -32768.0f ? -32768 : static_cast<int>(nValue));
	}

	void SetKey(unsigned k, unsigned nRow, unsigned nBit)
	{
		m_KeyRow[k] = static_cast<uint8_t>(nRow);
		m_KeyBit[k] = static_cast<uint8_t>(nBit);
	}

	// keys_w<StartBit, Count>
	void SetSel(unsigned nStart, unsigned nCount, unsigned nState)
	{
		const uint32_t nMask = (1u << nCount) - 1;
		m_nKeySel &= ~(nMask << nStart);
		m_nKeySel |= (nState & nMask) << nStart;
	}

	// keys_r: OR vybraných řádků (aktivní v 1)
	unsigned SelectedKeys() const
	{
		unsigned nResult = 0;
		for (unsigned i = 0; i < RowCount; ++i)
			if (m_nKeySel & (1u << i))
				nResult |= m_Rows[i];
		return nResult;
	}

	void UpdateRows()
	{
		for (uint8_t& nRow : m_Rows)
			nRow = 0;
		for (unsigned k = 0; k <= HighNote - LowNote; ++k)
			if (IsDown(LowNote + k))
				m_Rows[m_KeyRow[k]] |= static_cast<uint8_t>(1u << m_KeyBit[k]);
		for (unsigned nRow = 11; nRow < RowCount; ++nRow)
			for (unsigned nBit = 0; nBit < 8; ++nBit)
				if (IsDown(ButtonCode(nRow, nBit)))
					m_Rows[nRow] |= static_cast<uint8_t>(1u << nBit);
	}

	uint32_t m_nKeySel;
	uint8_t m_nSwitch;
	uint8_t m_nPF;
	uint8_t m_Rows[RowCount];
	uint8_t m_KeyRow[HighNote - LowNote + 1];
	uint8_t m_KeyBit[HighNote - LowNote + 1];
	float m_nDCIn[2] = {0, 0};
	float m_nDCOut[2] = {0, 0};
};

CHomeKeysMachine* CreateGEW7Machine(TModel Model, const uint8_t* pRom, size_t nSize)
{
	(void)Model;
	// ROM: mocnina dvou, aspoň 32 KB (vektory v 0xc000–0xffff = prvních 16 KB ROM)
	if (nSize < 0x8000 || (nSize & (nSize - 1)))
		return nullptr;
	return new (std::nothrow) CPSR150Machine(pRom, nSize);
}
