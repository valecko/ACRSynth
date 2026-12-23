//
// jvpicocore.h
//
// ACRSynth: JV-880 instrument of the Pico engine – native engine PicoFaceJV by
// Michi71 (GPL-3.0+) over the user's JV-880 ROMs (jv880_rom2.bin, waveroms):
// own voice chain over the original PCM, not an emulation of the CPU. The core
// owns the ROM images, descrambles the wave ROMs, dispatches MIDI and resamples
// the native 32 kHz to the output rate. No Circle dependency (host tests).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _jvpicocore_h
#define _jvpicocore_h

#include <cstddef>
#include <cstdint>

namespace jv
{
	class Engine;
}

class CJVPicoCore
{
public:
	static constexpr unsigned NativeRate = 32000;
	static constexpr size_t Rom2Size = 0x40000;    // jv880_rom2.bin (tabulky, patche)
	static constexpr size_t WaveRomSize = 0x200000; // jv880_waverom1/2.bin
	// Banky v pořadí variant: Preset A, Preset B, Internal (tovární obsah
	// vnitřní paměti z rom2); 64 patchů v každé
	static constexpr unsigned Banks = 3;
	static constexpr unsigned Patches = 64;
	static constexpr unsigned MaxVoices = 28; // jako JV-880 (PicoFaceJV na RP2350 24)

	CJVPicoCore(unsigned nSampleRate);
	~CJVPicoCore();

	// rom2 se zkopíruje; nullptr = OK, jinak krátký důvod (max. 21 znaků)
	const char* Initialize(const uint8_t* pRom2);
	// Zašifrovaný obsah jv880_waverom1.bin (0) / jv880_waverom2.bin (1),
	// WaveRomSize bajtů; rozšifruje se do vlastní paměti (pak lze uvolnit)
	bool LoadWaveRom(unsigned nIndex, const uint8_t* pScrambled);

	// Všechny kanály (omni): noty, pitch bend (rozsah z patche, RPN 0), aftertouch,
	// program change (CC 0 = 80 vnitřní banka, jinak presety: 0-63 A, 64-127 B),
	// CC 1 modulace, 5 / 65 portamento, 7 hlasitost, 10 panorama, 11 expression,
	// 64 sustain, 91 / 93 dozvuk / chorus (podíl z patche), RPN 0-2; knoby =
	// posun parametrů všech tónů patche kolem jeho hodnoty (64 = beze změny,
	// platí od další noty): 74 cutoff, 71 rezonance, 73 / 75 / 72 náběh / pokles /
	// doznění TVA
	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	// nBank = varianta (0 A, 1 B, 2 Internal)
	void SelectPatch(unsigned nBank, unsigned nPatch);
	unsigned GetBank() const { return m_nBank; }
	unsigned GetPatch() const { return m_nPatch; }
	// "A11 A.Piano 1" (skupina a číslo jako na JV-880)
	void GetPatchName(unsigned nBank, unsigned nPatch, char* pBuffer, size_t nSize) const;
	static const char* GetBankName(unsigned nBank);

	void SetVoices(unsigned nVoices);
	unsigned GetVoices() const;
	unsigned GetActiveVoices() const;

	// Stereo float (L, P prokládaně) na výstupním kmitočtu, přepíše buffer
	void Render(float* pOut, size_t nFrames);

private:
	static constexpr unsigned Taps = 32;
	static constexpr unsigned Phases = 256;
	static constexpr unsigned NativeBlock = 64;
	static constexpr unsigned InCap = 128;
	static constexpr size_t PatchSize = 362;

	uint8_t* PatchData(unsigned nBank, unsigned nPatch) const;
	void RestorePatch();
	void ApplyKnobs();
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nController, uint8_t nValue);
	void UpdatePitch();
	void ResetControllers();
	void InitResampler();
	void RenderNative();

	unsigned m_nSampleRate;
	jv::Engine* m_pEngine;
	uint8_t* m_pRom2;
	uint8_t* m_pWave;

	unsigned m_nBank;
	unsigned m_nPatch;
	// Knoby přepisují tóny patche přímo v kopii rom2 (engine čte patch odtud při
	// note-on); m_PatchOrig = původní obsah, vrací se při změně patche
	uint8_t m_PatchOrig[PatchSize];
	uint8_t m_Knob[5]; // 74, 71, 73, 75, 72 (64 = beze změny)

	uint8_t m_nBankMsb;
	bool m_bSustain;
	uint32_t m_PedalHeld[4];
	uint8_t m_nRpnMsb, m_nRpnLsb;
	int m_nBendOverride; // -1 = rozsah z patche
	int m_nBend;         // -8192..8191
	float m_nRpnCents;
	float m_nFineCents, m_nCoarseCents;
	float m_nRevScale, m_nChoScale;
	float m_nMidiGain, m_nPanL, m_nPanR;

	// Převzorkování 32 kHz -> výstup (okno Kaiser, jako jádro M1)
	float m_Coef[Phases + 1][Taps];
	float m_InL[InCap], m_InR[InCap];
	unsigned m_nFill;
	uint64_t m_nPos;
	uint64_t m_nStep;
	float m_NativeL[NativeBlock], m_NativeR[NativeBlock];
	unsigned m_nNativePos;
};

#endif
