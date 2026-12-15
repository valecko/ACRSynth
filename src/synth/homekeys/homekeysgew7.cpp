//
// homekeysgew7.cpp
//
// ACRSynth: engine Home Keys – klávesy Yamaha s čipem GEW7 (YMW270-F: W65C02 +
// 12hlasé PCM, 8 MHz), rodina PSR-150 podle MAME yamaha/ympsr150.cpp (BSD-3,
// autor Devin Acker): PSR-150, PSR-110, PSR-75, PSR-180, PSR-76, PSS-12, PSS-6,
// PSR-190 a PSR-78. Zapojení portů a klávesové matice každého modelu je
// v tabulkách gew7models.hxx, které generuje tests/homekeys/gen_gew7_models.py
// z bloků INPUT_PORTS v MAME. Stroj napodobuje vstupně-výstupní porty MAME
// (ioport): pole aktivní v 0 se invertují, nezapojené vstupy čtou 0xff.
// MIDI nemají: noty a program change převádí CKeyMatrixMachine (homekeysmachine.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/homekeys/homekeysmachine.h"

#include <new>
#include <string.h>

#include "synth/homekeys/gew7emu.h"

using namespace GEW7Emu;

namespace
{
	using TModel = CHomeKeysCore::TModel;

	// Druh pole portu (musí sedět s gen_gew7_models.py)
	enum TFieldKind : uint8_t
	{
		FieldNone,
		FieldKeysIn,  // keys_r<nParam1>: OR vybraných řádků matice
		FieldSwitch,  // přepínač režimu (Song / Voice / Style)
		FieldDial,    // otočný ovladač (DD-9), stojí
		FieldLcdIn,   // data LCD (KS0066), čte 0 = nečinný
		FieldKeysOut, // keys_w<nParam1, nParam2>: výběr řádků
		FieldPwmCol,  // pwm_col_w<nParam1>: sloupec displeje = výběr řádku 11 + n
	};

	struct TPortField
	{
		uint8_t nPort;   // 0 = A … 5 = F
		uint8_t bWrite;  // 0 = čtení, 1 = zápis
		uint8_t nMask;
		uint8_t nKind;   // TFieldKind
		uint8_t nParam1;
		uint8_t nParam2;
	};

	struct TKey
	{
		uint8_t nRow;    // KEY0–KEY18
		uint8_t nBit;    // 0–15
		uint8_t nNote;   // MIDI nota (pButton == nullptr)
		const char* pButton; // název tlačítka panelu podle MAME
	};

	struct TModelWiring
	{
		const TPortField* pFields;
		unsigned nFields;
		const TKey* pKeys;
		unsigned nKeys;
		uint8_t nReadPorts;   // bit n = port má vstupní callback
		uint8_t nWritePorts;  // bit n = port má výstupní callback
		uint8_t ReadDefault[6];  // defvalue polí pro čtení (aktivní v 0 = 1)
		uint8_t WriteDefault[6]; // defvalue polí pro zápis
		uint8_t Pullup[6];       // port_pullup_w: maska pull-upů (0 = přímý zápis)
		uint8_t ForceBits[6];
		uint8_t ForceMask[6];
		uint8_t nChannel;     // 2 = stereo, 0 / 1 = mono z kanálu
		uint8_t nLowNote;
		uint8_t nHighNote;
	};

#include "synth/homekeys/gew7models.hxx"

	constexpr u32 Clock = 8000000;                                 // 8_MHz_XTAL
	constexpr unsigned CyclesPerSample = gew7_pcm::CLOCK_DIVIDER;  // 72
	constexpr double NativeRate = double(Clock) / CyclesPerSample; // 111 111 Hz
	constexpr unsigned RowCount = 19;                              // KEY0–KEY18
	constexpr unsigned BootMillis = 1500;
	constexpr unsigned EventStep = 32;
	// Střídavá vazba výstupu (FILTER_RC set_ac: RC = 10 kΩ · 1 µF, asi 16 Hz):
	// firmware v klidu záměrně drží stejnosměrný posun
	constexpr float DCCutoff = 16.0f;

	unsigned LowBit(unsigned nMask)
	{
		unsigned n = 0;
		while (nMask && !(nMask & 1))
		{
			nMask >>= 1;
			++n;
		}
		return n;
	}
}

class CGEW7Machine : public gew7_device, public CKeyMatrixMachine
{
public:
	CGEW7Machine(const TModelWiring& Wiring, const uint8_t* pRom, size_t nSize)
		: gew7_device(pRom, static_cast<u32>(nSize), Clock),
		  CKeyMatrixMachine(Wiring.nLowNote, Wiring.nHighNote, NativeRate),
		  m_Wiring(Wiring),
		  m_nKeySel(0),
		  m_nVoiceButton(-1)
	{
		memset(m_Rows, 0, sizeof(m_Rows));
		for (int i = 0; i < 10; ++i)
			m_DigitButton[i] = -1;
		for (int i = 0; i < 6; ++i)
		{
			m_PresetButton[i] = -1;
			port_force_bits(i, Wiring.ForceBits[i], Wiring.ForceMask[i]);
		}

		// tlačítka panelu: kód ButtonBase + pořadí v tabulce
		unsigned nButton = 0;
		for (unsigned i = 0; i < Wiring.nKeys; ++i)
		{
			const TKey& Key = Wiring.pKeys[i];
			if (!Key.pButton)
				continue;
			const int nCode = static_cast<int>(ButtonBase + nButton++);
			if (strncmp(Key.pButton, "Keypad ", 7) == 0 && Key.pButton[7] >= '0' && Key.pButton[7] <= '9')
				m_DigitButton[Key.pButton[7] - '0'] = nCode;
			else if (strcmp(Key.pButton, "Voice") == 0)
				m_nVoiceButton = nCode;
			else if (strncmp(Key.pButton, "Voice/Song ", 11) == 0 && Key.pButton[11] >= '1' && Key.pButton[11] <= '6')
				m_PresetButton[Key.pButton[11] - '1'] = nCode;
		}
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
			if (m_Wiring.nChannel == 0)
				nRight = nLeft;
			else if (m_Wiring.nChannel == 1)
				nLeft = nRight;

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
	// ioport_port::read(): vlastní pole nahradí své bity, pak XOR s defvalue
	u8 port_input(int nPort) override
	{
		if (!(m_Wiring.nReadPorts & (1 << nPort)))
			return 0xFF; // nezapojený vstup: m_in_cb(*this, 0xff)
		unsigned nValue = 0;
		for (unsigned i = 0; i < m_Wiring.nFields; ++i)
		{
			const TPortField& F = m_Wiring.pFields[i];
			if (F.nPort != nPort || F.bWrite)
				continue;
			unsigned nCustom = 0;
			switch (F.nKind)
			{
			case FieldKeysIn: nCustom = SelectedKeys() >> F.nParam1; break;
			case FieldSwitch: nCustom = 0x2; break; // "Voice Play"
			default: break;                         // otočný ovladač, LCD: 0
			}
			nValue = (nValue & ~F.nMask) | ((nCustom << LowBit(F.nMask)) & F.nMask);
		}
		return static_cast<u8>(nValue ^ m_Wiring.ReadDefault[nPort]);
	}

	// ioport_port::write() (přes port_pullup_w, kde je zapojený). Ioport dostává
	// celý latch dat včetně bitů nastavených jako vstup (maska DDR se neuplatní):
	// s maskou zůstával na PSR-180 vybraný sloupec displeje a firmware viděl
	// číslice jako bicí pady / Start (host test homekeys_test, 2026-12-15).
	void port_output(int nPort, u8 nData, u8 nDDR) override
	{
		if (!(m_Wiring.nWritePorts & (1 << nPort)))
			return;
		if (m_Wiring.Pullup[nPort])
			nData = static_cast<u8>((nData & nDDR) | (m_Wiring.Pullup[nPort] & ~nDDR));
		const unsigned nOut = nData ^ m_Wiring.WriteDefault[nPort];
		for (unsigned i = 0; i < m_Wiring.nFields; ++i)
		{
			const TPortField& F = m_Wiring.pFields[i];
			if (F.nPort != nPort || !F.bWrite)
				continue;
			const unsigned nState = (nOut & F.nMask) >> LowBit(F.nMask);
			if (F.nKind == FieldKeysOut)
				SetSel(F.nParam1, F.nParam2, nState);
			else if (F.nKind == FieldPwmCol)
				SetSel(11 + F.nParam1, 1, nState);
		}
	}

	// Program change: tlačítko „Voice“ (je-li) a dvě číslice 00–99, u PSS-12 /
	// PSS-6 jedno z tlačítek Voice/Song 1–6
	unsigned VoiceButtons(unsigned nPreset, unsigned* pButtons, unsigned nMax) const override
	{
		unsigned nCount = 0;
		if (m_PresetButton[0] >= 0)
		{
			const int nCode = m_PresetButton[nPreset % 6];
			if (nCode >= 0 && nMax >= 1)
				pButtons[nCount++] = static_cast<unsigned>(nCode);
			return nCount;
		}
		const unsigned nVoice = nPreset % 100;
		const int nTens = m_DigitButton[nVoice / 10], nOnes = m_DigitButton[nVoice % 10];
		if (nTens < 0 || nOnes < 0 || nMax < 3)
			return 0;
		if (m_nVoiceButton >= 0)
			pButtons[nCount++] = static_cast<unsigned>(m_nVoiceButton);
		pButtons[nCount++] = static_cast<unsigned>(nTens);
		pButtons[nCount++] = static_cast<unsigned>(nOnes);
		return nCount;
	}

private:
	static int16_t Clamp(float nValue)
	{
		return static_cast<int16_t>(nValue > 32767.0f ? 32767 : nValue < -32768.0f ? -32768 : static_cast<int>(nValue));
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
		memset(m_Rows, 0, sizeof(m_Rows));
		unsigned nButton = 0;
		for (unsigned i = 0; i < m_Wiring.nKeys; ++i)
		{
			const TKey& Key = m_Wiring.pKeys[i];
			const unsigned nCode = Key.pButton ? ButtonBase + nButton++ : Key.nNote;
			if (IsDown(nCode))
				m_Rows[Key.nRow] |= static_cast<uint16_t>(1u << Key.nBit);
		}
	}

	const TModelWiring& m_Wiring;
	uint32_t m_nKeySel;
	uint16_t m_Rows[RowCount];
	int m_DigitButton[10];
	int m_PresetButton[6];
	int m_nVoiceButton;
	float m_nDCIn[2] = {0, 0};
	float m_nDCOut[2] = {0, 0};
};

CHomeKeysMachine* CreateGEW7Machine(TModel Model, const uint8_t* pRom, size_t nSize)
{
	const TModelWiring* pWiring;
	switch (Model)
	{
	case TModel::PSR150: pWiring = &PSR150Wiring; break;
	case TModel::PSR110: pWiring = &PSR110Wiring; break;
	case TModel::PSR75:  pWiring = &PSR75Wiring; break;
	case TModel::PSR180: pWiring = &PSR180Wiring; break;
	case TModel::PSR76:  pWiring = &PSR76Wiring; break;
	case TModel::PSS12:  pWiring = &PSS12Wiring; break;
	case TModel::PSS6:   pWiring = &PSS6Wiring; break;
	case TModel::PSR190: pWiring = &PSR190Wiring; break;
	case TModel::PSR78:  pWiring = &PSR78Wiring; break;
	default: return nullptr;
	}
	// ROM: mocnina dvou, aspoň 32 KB (vektory v 0xc000–0xffff = prvních 16 KB ROM)
	if (nSize < 0x8000 || (nSize & (nSize - 1)))
		return nullptr;
	return new (std::nothrow) CGEW7Machine(*pWiring, pRom, nSize);
}
