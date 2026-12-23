//
// refacedxcore.h
//
// ACRSynth: reface DX instrument of the Pico engine – Yamaha reface DX (2015,
// 4-operator FM, 12 algorithms, feedback on every operator: positive = saw,
// negative = square, 8 voices, 2 effect slots) by the engine PicoFaceDX of
// Michi71 (ported from copych/RDX-Reface-DX-emu). The core owns the engine and
// its effects, parses reface DX voice .syx files, dispatches MIDI and resamples
// the native 44.1 kHz to the output rate. No Circle dependency (host tests).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _refacedxcore_h
#define _refacedxcore_h

#include <cstddef>
#include <cstdint>

class RDX_Synth;
class DX_FXHost;
struct RDX_Patch;

class CRefaceDXCore
{
public:
	static constexpr unsigned NativeRate = 44100;
	static constexpr unsigned Voices = 8;
	static constexpr unsigned FactoryCount = 32; // tovární banka reface DX (PC 0-31)
	static constexpr unsigned MaxBankVoices = 128;

	CRefaceDXCore(unsigned nSampleRate);
	~CRefaceDXCore();

	// nullptr = OK, jinak krátký důvod (max. 21 znaků); nahraje tovární banku
	const char* Initialize();

	// Banka = tovární hlasy, nebo hlasy ze souboru .syx (jeden nebo víc hlasů
	// reface DX: hlavička, common, 4 operátory, patička); vybere první hlas
	void LoadFactory();
	const char* LoadBank(const uint8_t* pData, size_t nSize);
	// Počet hlasů v datech .syx (0 = žádný platný), pro host test
	static unsigned CountVoices(const uint8_t* pData, size_t nSize);

	unsigned GetPresetCount() const { return m_nBankSize; }
	unsigned GetPreset() const { return m_nPreset; }
	// "1-1 DigiChord" (banka-číslo jako na reface DX)
	void GetPresetName(unsigned nIndex, char* pBuffer, size_t nSize) const;
	void SelectPreset(unsigned nIndex);

	// Všechny kanály (omni): noty, pitch bend (rozsah z hlasu), program change
	// (hlas banky), CC podle reface DX (1, 5, 7, 11, 64, 65, 80 algoritmus,
	// 85-90 / 102-119 parametry operátorů, 120, 121, 123) a CC ACRSynth pro
	// knoby: 12-15 zpětná vazba OP1-4 ± (64 = 0, nahoru pila, dolů obdélník),
	// 16-19 hrubé ladění OP1-4 (0-127 -> poměr 0-31, platí od další noty)
	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	unsigned GetActiveVoices() const;
	unsigned GetAlgorithm() const;

	// Stereo float (L, P prokládaně) na výstupním kmitočtu, přepíše buffer
	void Render(float* pOut, size_t nFrames);

private:
	static constexpr unsigned Taps = 32;
	static constexpr unsigned Phases = 256;
	static constexpr unsigned NativeBlock = 64; // DMA_BUFFER_LEN enginu (LFO po blocích)
	static constexpr unsigned InCap = 128;

	void ControlChange(uint8_t nController, uint8_t nValue);
	void InitResampler();
	void RenderNative();

	unsigned m_nSampleRate;
	RDX_Synth* m_pSynth;
	DX_FXHost* m_pFX;

	RDX_Patch* m_pBank; // MaxBankVoices hlasů
	unsigned m_nBankSize;
	unsigned m_nPreset;

	// Převzorkování 44,1 kHz -> výstup (okno Kaiser, jako jádro JV-880 Pico)
	float m_Coef[Phases + 1][Taps];
	float m_InL[InCap], m_InR[InCap];
	unsigned m_nFill;
	uint64_t m_nPos;
	uint64_t m_nStep;
	float m_NativeL[NativeBlock], m_NativeR[NativeBlock];
	unsigned m_nNativePos;
};

#endif
