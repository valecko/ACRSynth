//
// tx81zcore.h
//
// ACRSynth: engine TX81Z – 4-operátorová FM Yamaha. Čip emuluje ymfm (external/ymfm,
// Aaron Giles, BSD-3): YM2414 (OPZ, TX81Z / DX11, takt 3,579545 MHz, ~55,9 kHz) nebo
// YM2164 (OPP, FB-01, takt 4 MHz, 62,5 kHz). Nad registry je MIDI vrstva jednoho
// hlasu (monotimbrálně, 8 kanálů čipu = 8 not): alokace not, velocity, pitch bend
// podle hlasu, mod wheel (LFO), sustain, hlasitost a expression; knoby relativně
// k hlasu (64 = hodnota hlasu).
//
// Nativní kmitočet čipu se převádí na výstupní polyfázovým filtrem windowed-sinc
// (32 odboček, Kaiser).
//
// Nezávisí na Circle (host test tests/tx81z); zámky, LCD a zátěž řeší obal
// CTX81ZSynth (src/synth/tx81zsynth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _tx81zcore_h
#define _tx81zcore_h

#include <stddef.h>
#include <stdint.h>

#include "synth/tx81z/tx81zvoice.h"

class CTX81ZChipEmu;

class CTX81ZCore
{
public:
	static constexpr unsigned Channels = 8;

	CTX81ZCore(unsigned nSampleRate);
	~CTX81ZCore();

	// Nový čip (smaže starý, zastaví noty); false = nedostatek paměti
	bool SetChip(TTX81ZChip Chip);
	TTX81ZChip GetChip() const { return m_Chip; }
	unsigned GetNativeRate() const { return m_nNativeRate; }

	// Hlas pro všechny noty (nahraje se do čipu, znějící noty se utlumí)
	void SetVoice(const TTX81ZVoice& Voice);
	const TTX81ZVoice& GetVoice() const { return m_Voice; }

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	// Stereo float (L, P prokládaně), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;

private:
	struct TNote
	{
		bool bUsed;      // hraje (klíč nebo dozvuk)
		bool bKeyOn;     // klíč v čipu stisknutý
		bool bSustained; // uvolněná pedálem držená
		uint8_t nNote;
		uint8_t nVelocity;
		unsigned nAge;
	};

	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	int AllocateChannel();
	void StartNote(unsigned nCh, uint8_t nNote, uint8_t nVelocity);
	void ReleaseNote(unsigned nCh);

	// Registry
	void Write(uint8_t nAddr, uint8_t nData);
	void WriteGlobals();
	void LoadPatch(unsigned nCh);
	void UpdateLevels(unsigned nCh);
	void UpdatePitch(unsigned nCh);
	void KeyOn(unsigned nCh, bool bOn);
	void WriteE0(unsigned nCh, unsigned nSlot, uint8_t nE0);
	uint8_t Reg20(unsigned nCh) const;
	int EffectiveAlgorithm() const;
	int EffectiveFeedback() const;

	// Převzorkování
	void InitResampler();
	void NextInput(float& l, float& r);
	void StepChip(unsigned nSamples);

	unsigned m_nSampleRate;
	TTX81ZChip m_Chip;
	CTX81ZChipEmu* m_pEmu;
	unsigned m_nNativeRate;
	float m_nTune; // korekce ladění v půltónech (takt 4 MHz u OPP)

	TTX81ZVoice m_Voice;
	TNote m_Notes[Channels];
	unsigned m_nAge;
	uint8_t m_HeldMono[16]; // mono: zásobník držených not
	unsigned m_nHeldMono;

	// MIDI stav
	int m_nBend; // -8192..8191
	uint8_t m_nVolume, m_nExpression, m_nModWheel;
	bool m_bSustain;
	// knoby (64 = hodnota hlasu)
	uint8_t m_nKnobAlg, m_nKnobFB, m_nKnobMod, m_nKnobAttack, m_nKnobDecay, m_nKnobRelease, m_nKnobLFORate,
		m_nKnobLFODepth;

	// Převzorkovač: polyfázový windowed-sinc
	static constexpr unsigned Taps = 32;
	static constexpr unsigned Phases = 128;
	static constexpr unsigned InCap = 4096;
	float m_Coef[Phases + 1][Taps];
	float m_In[2][InCap];
	unsigned m_nFill;
	uint64_t m_nPos;  // pozice výstupu ve vstupních vzorcích, 32.32
	uint64_t m_nStep; // vstupní vzorky na výstupní, 32.32
	// vzorky čipu vygenerované mimo převzorkovač (krok čipu při opakovaném úhozu)
	static constexpr unsigned FifoCap = 64;
	float m_Fifo[FifoCap][2];
	unsigned m_nFifoRead, m_nFifoCount;
};

#endif
