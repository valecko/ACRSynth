//
// rz1audio.h
//
// ACRSynth: engine RZ1 – zvuková část vzorkovacího bicího automatu Casio RZ-1
// (1986): dva generátory NEC uPD934G, port `upd934g_device` z MAME
// (src/devices/sound/upd934g.cpp, BSD-3-Clause, copyright-holders: Dirk Best;
// commit 148ff819) a zapojení z `rz1.cpp` (týž autor) bez frameworku MAME a bez
// CPU uPD7811 / firmwaru.
//
// Hardware (podle MAME):
//   - uPD934G má 16 adres začátků vzorků (zapisuje firmware) a 4 kanály.
//     Příkaz „hraj“ (registr 0) nese číslo vzorku, kanál a efekt; vzorek hraje
//     od své adresy do adresy dalšího vzorku − 1. PCM 8 bitů se znaménkem,
//     20 kHz. Efekt: 2 = normál (× 0,4), 3 = akcent (× 1,0), 1 = „muted“ (× 0,7).
//   - Čip C (pg0, 1,333 MHz): ROM B (sound_b.cm6, 32 KB) + vzorková RAM
//     2 × 8 KB na 0x8000–0xBFFF. Kanály: 0 tleskání / ride, 1 zvon / crash,
//     2 vzorky 1 a 2, 3 vzorky 3 a 4.
//   - Čip B (pg1, 1,28 MHz): ROM A (sound_a.cm5, 32 KB). Kanály: 0 tom 1 / tom 2,
//     1 tom 3 / basový buben, 2 rimshot / virbl, 3 hi-hat (zavřený / otevřený).
//     Zvuky jednoho kanálu se navzájem přerušují.
//
// Bez firmwaru (vlastní řízení čipu):
//   - Adresy začátků vzorků ROM (zapisuje je firmware, v MAME nejsou) jsou
//     z publikovaného rozložení zvukových ROM (R-Massive, „Casio RZ-1 PCM Sound
//     ROM Hacking“), viz Samples v .cpp; ověřit s firmwarem, až budou ROM.
//   - Vzorky 1–4 (sampling) se nenahrávají ze vstupu, ale načítají z WAV
//     souborů (CRZ1Core::DecodeWav); každý má 4096 bajtů (0,2 s) RAM.
//
// Odchylky od MAME: převzorkování lineární interpolací, oba čipy 20 kHz jako
// MAME (pg0 má v originále takt 1,333 MHz, tj. možná ~20,8 kHz), ladění a
// hlasitost / panorama každého zvuku (MIDI vrstva, originál je nemá).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _rz1audio_h
#define _rz1audio_h

#include <cstddef>
#include <cstdint>

class CRZ1Audio
{
public:
	enum TSound
	{
		Tom1 = 0,
		Tom2,
		Tom3,
		BassDrum,
		Rimshot,
		SnareDrum,
		ClosedHiHat,
		OpenHiHat,
		Claps,
		Ride,
		Cowbell,
		Crash,
		Sample1,
		Sample2,
		Sample3,
		Sample4,
		NumSounds
	};

	enum TChip
	{
		ChipB = 0, // pg1, ROM A
		ChipC,     // pg0, ROM B + vzorková RAM
		NumChips
	};
	static constexpr unsigned NumChannels = 4;

	enum TRom
	{
		RomA = 0, // sound_a.cm5 (pg1)
		RomB,     // sound_b.cm6 (pg0)
		NumRoms
	};
	static constexpr size_t RomSize = 0x8000;
	static constexpr unsigned NumUserSamples = 4;
	static constexpr size_t UserSampleSize = 0x1000;
	static constexpr float SampleRate = 20000.0f;

	// Efekty příkazu „hraj“ (bity 7–6)
	enum TEffect
	{
		EffectMuted = 1,
		EffectNormal = 2,
		EffectAccent = 3
	};

	static constexpr float DefaultMasterVolume = 80.0f;

	explicit CRZ1Audio(unsigned nSampleRate);

	CRZ1Audio(const CRZ1Audio&) = delete;
	CRZ1Audio& operator=(const CRZ1Audio&) = delete;

	// ROM (RomSize bajtů, patří volajícímu a musí žít); nullptr = ticho
	void SetRom(TRom Rom, const uint8_t* pData) { m_pRom[Rom] = pData; }
	// Vzorek 1–4 do RAM (PCM 8 bitů se znaménkem, 20 kHz, max. UserSampleSize)
	void SetUserSample(unsigned nIndex, const int8_t* pData, size_t nLength);
	size_t GetUserSampleLength(unsigned nIndex) const { return nIndex < NumUserSamples ? m_nUserLength[nIndex] : 0; }

	void Reset();

	// Příkaz „hraj“ pro zvuk (čip, kanál a adresy podle zapojení RZ-1)
	void Play(TSound Sound, TEffect Effect);

	// Ladění zvuku v půltónech (−24..24), hlasitost a panorama 0–100 %
	void SetTune(TSound Sound, float nSemitones);
	void SetVolume(TSound Sound, float nPercent);
	void SetPan(TSound Sound, float nPercent);
	void SetMasterVolume(float nPercent);
	float GetVolume(TSound Sound) const { return Sound < NumSounds ? m_nVolume[Sound] : 0.0f; }

	void Render(float* pOut, size_t nFrames);

	// Počet hrajících kanálů (0–8)
	unsigned GetActiveVoices() const;
	// Začátek a délka zvuku v bajtech (adresa čipu, konec = další začátek − 1)
	static uint32_t GetSoundStart(TSound Sound);
	uint32_t GetSoundLength(TSound Sound) const;
	static TChip GetSoundChip(TSound Sound);
	static unsigned GetSoundChannel(TSound Sound);
	// Efektivní takt zvuku v Hz (pro testy)
	float GetSoundRate(TSound Sound) const { return Sound < NumSounds ? m_nRate[Sound] : 0.0f; }

private:
	struct TChannel
	{
		int nSound = -1;    // hrající zvuk, −1 = ticho
		uint32_t nPos = 0;  // adresa čipu
		uint32_t nEnd = 0;  // konec (adresa dalšího vzorku − 1, nehraje se)
		float nGain = 0.0f; // efekt
		float nPhase = 0.0f;
		float nPrev = 0.0f;
		float nCur = 0.0f;
	};

	float ReadSample(TChip Chip, uint32_t nAddress) const;
	void UpdateGain(unsigned nSound);
	void Step(TChannel& Channel, TChip Chip);

	const float m_nSampleRate;
	const uint8_t* m_pRom[NumRoms];
	int8_t m_UserRam[NumUserSamples * UserSampleSize];
	size_t m_nUserLength[NumUserSamples];

	TChannel m_Channel[NumChips][NumChannels];
	float m_nRate[NumSounds];
	float m_nTune[NumSounds];
	float m_nVolume[NumSounds];
	float m_nPan[NumSounds];
	float m_nGainLeft[NumSounds];
	float m_nGainRight[NumSounds];
	float m_nMaster;
};

#endif
