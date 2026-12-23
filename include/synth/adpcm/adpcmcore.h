//
// adpcmcore.h
//
// ACRSynth: engine ADPCM – „arkádový lo-fi sampler“ nad ADPCM/PCM čipy
// z MAME (adpcmchips.h): OKI MSM6295, NEC uPD7759, OKI MSM5205 / MSM6258,
// Yamaha YMZ280B, Konami K053260 a Sega PCM. Jádro je bez Circle, ROM sadu
// dostává v paměti (načítá ji adpcmsynth.cpp ze SD karty).
//
//   Sada ROM = složka adpcm/<sada>/ s ROM soubory (spojí se podle abecedy,
//   nebo podle řádků rom= v set.txt), volitelně set.txt (čip, takt) a
//   samples.txt (seznam vzorků pro čipy bez tabulky).
//
//   Čipy s tabulkou v ROM (OKI MSM6295: 8 B na frázi, uPD7759: hlavička
//   "nn 5A A5 69 55" + offsety) hrají fráze přes vlastní rozhraní čipu
//   (příkazy jako od CPU hry). Polyfonie = víc instancí čipu: MSM6295 má
//   4 hlasy na čip, uPD7759 jeden hlas. Čipy bez tabulky (MSM5205 a další)
//   hrají úseky ROM ze samples.txt, nebo úseky nalezené podle výplně
//   (běh >= 256 stejných bajtů).
//
//   Výstup: každý hlas převzorkuje výstup čipu na výstupní kmitočet držením
//   vzorku (bez interpolace = aliasing jako DAC bez filtru), volitelně
//   lineárně. Za mixem bit crush a volitelný filtr (2 póly).
//
//   MIDI (kanál podle [adpcm] channel, 0 = všechny):
//     Note On = fráze podle presetu, velocity = hlasitost (MSM6295 útlum
//     čipu po 3 dB, ostatní čipy zesílení), Note Off jen s release > 0
//     nebo v presetu Pitched
//     Program Change = preset, pitch bend +-2 půltóny (mění takt čipu)
//     7 hlasitost, 11 expression, 72 release (0 = one-shot), 73 attack,
//     74 filtr (127 = vypnutý), 76 takt čipu (64 = originál, +-1 oktáva),
//     77 bit crush, 102 posun frází (64 = 0), 103 banka ROM,
//     104 fráze pro preset Pitched, 120 / 123 vypnutí, 121 reset ovladačů
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _adpcmcore_h
#define _adpcmcore_h

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "synth/adpcm/adpcmchips.h"

// Typ čipu sady
enum class TAdpcmChip
{
	OKIM6295,
	UPD7759,
	MSM5205,
	MSM6258,
	YMZ280B,
	K053260,
	K053260PCM,
	SegaPCM,
	Count
};

// Sada ROM: data, čip a seznam frází / vzorků
class CAdpcmRomSet
{
public:
	struct TSample
	{
		uint32_t nStart;  // bajty, [nStart, nEnd)
		uint32_t nEnd;
		int nNote;        // -1 = bez noty (mapa podle pořadí)
		uint32_t nRate;   // 0 = výchozí kmitočet sady
		std::string Name;
	};

	CAdpcmRomSet();

	// 1. set.txt (může být prázdný), 2. data ROM, 3. samples.txt (může být prázdný).
	// Bez set.txt se čip pozná z ROM: hlavička uPD7759, samples.txt = MSM5205,
	// platná tabulka frází = MSM6295, jinak MSM5205 s úseky podle výplně.
	bool ParseSetText(const char* pText, std::string& Error);
	void SetRom(std::vector<uint8_t>&& Rom) { m_Rom = std::move(Rom); }
	bool Finalize(const char* pSamplesText, std::string& Error);

	// Soubory ROM uvedené v set.txt (rom=), jinak prázdné
	const std::vector<std::string>& GetRomFiles() const { return m_RomFiles; }

	TAdpcmChip GetChip() const { return m_Chip; }
	static const char* GetChipName(TAdpcmChip Chip);
	static bool ParseChipName(const char* pName, TAdpcmChip& Chip);
	bool HasTable() const { return m_Chip == TAdpcmChip::OKIM6295 || m_Chip == TAdpcmChip::UPD7759; }

	const uint8_t* GetRom() const { return m_Rom.data(); }
	size_t GetRomSize() const { return m_Rom.size(); }

	// Kmitočet vzorků čipu (Hz): OKIM6295 takt / 132 nebo 165, uPD7759 takt
	// (rychlost určují hlavičky bloků), ostatní [rate]
	double GetChipRate() const;
	uint32_t GetClock() const { return m_nClock; }
	int GetBits() const { return m_nBits; }
	bool GetLowNibbleFirst() const { return m_bLowNibbleFirst; }

	// Banky (okno adres MSM6295 256 KB, uPD7759 128 KB; čipy bez tabulky 1)
	unsigned GetBankCount() const { return m_nBanks; }
	size_t GetBankOffset(unsigned nBank) const;

	// Fráze čipů s tabulkou: čísla platných frází v bance (MSM6295 1–127,
	// uPD7759 0–nn); čipy bez tabulky: vzorky 0..n-1
	const std::vector<uint8_t>& GetPhrases(unsigned nBank) const { return m_Phrases[nBank < m_nBanks ? nBank : 0]; }
	unsigned GetPhraseCount() const;
	const std::vector<TSample>& GetSamples() const { return m_Samples; }
	bool HasNoteMap() const { return m_bNoteMap; }

	const char* GetName() const { return m_Name.c_str(); }
	void SetName(const char* pName) { m_Name = pName; }

private:
	bool ScanTables();
	void AutoSplit();
	bool ParseSamples(const char* pText, std::string& Error);

	std::vector<uint8_t> m_Rom;
	std::vector<std::string> m_RomFiles;
	std::string m_Name;
	TAdpcmChip m_Chip;
	bool m_bChipSet;
	uint32_t m_nClock;
	bool m_bPin7High;
	uint32_t m_nRate;
	int m_nBits;
	bool m_bLowNibbleFirst;
	bool m_bNibbleSet;
	unsigned m_nBanks;
	std::vector<std::vector<uint8_t>> m_Phrases;
	std::vector<TSample> m_Samples;
	bool m_bNoteMap;
};

class CAdpcmCore
{
public:
	static constexpr unsigned MaxVoices = 32;

	enum TPreset
	{
		PresetFromC1,     // C1 (nota 24) = první fráze (MSM6295 1, uPD7759 0, vzorek 0)
		PresetNoteNumber, // číslo fráze = číslo noty
		PresetPitched,    // jedna fráze (CC 104) chromaticky, C4 = originál
		PresetSampleMap,  // noty ze samples.txt (jen když je tam mají)
		NumPresets
	};

	CAdpcmCore(unsigned nSampleRate);

	bool Initialize(unsigned nVoices);

	// Sada se předává hotová; jádro ji nevlastní (volá se pod zámkem audia)
	void SetRomSet(const CAdpcmRomSet* pSet);
	const CAdpcmRomSet* GetRomSet() const { return m_pSet; }

	void SetChannel(unsigned nChannel) { m_nChannel = nChannel; } // 0 = všechny
	void SetInterpolation(bool bLinear) { m_bLinear = bLinear; }
	void SetFilterHz(unsigned nHz);   // 0 = bez filtru (výchozí hodnota CC 74)
	void SetRelease(unsigned nValue); // výchozí hodnota CC 72

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();
	void ResetControllers();

	// Stereo prokládaně (oba kanály stejně, čipy jsou mono)
	void Render(float* pOut, size_t nFrames);

	size_t GetPresetCount() const;
	unsigned GetPreset() const { return m_nPreset; }
	bool SetPreset(unsigned nPreset);
	static const char* GetPresetName(unsigned nPreset);

	unsigned GetVoiceCount() const { return m_nVoices; }
	unsigned GetActiveVoices() const;
	int GetLastPhrase() const { return m_nLastPhrase; }
	unsigned GetBank() const { return m_nBank; }

private:
	struct TVoice
	{
		bool bActive;
		bool bReleasing;
		uint8_t nNote;
		uint8_t nChannel;
		uint32_t nAge;
		float fGain;        // velocity (u MSM6295 jen zbytek nad útlumem čipu)
		float fPitch;       // poměr kmitočtu noty (preset Pitched)
		float fEnv;
		float fEnvStep;     // attack (> 0) nebo release (< 0) za vzorek
		double fSrcRate;    // kmitočet vzorků čipu / vzorku (Hz)
		double fPhase;      // pozice mezi vzorky čipu (0..1)
		float fPrev, fCur;  // poslední dva vzorky čipu
		CAdpcmStream Stream;
	};

	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	int MapNote(uint8_t nNote, float& fPitch) const;
	bool StartVoice(unsigned nVoice, int nPhrase, uint8_t nVelocity);
	void StopVoice(unsigned nVoice);
	bool VoicePlaying(unsigned nVoice) const;
	float ClockVoice(unsigned nVoice, uint32_t nUpdStep);
	void ApplyBank();
	void UpdateFilter();
	float ReleaseStep() const;

	unsigned m_nSampleRate;
	unsigned m_nVoices;
	const CAdpcmRomSet* m_pSet;
	unsigned m_nChannel;
	bool m_bLinear;

	TVoice m_Voices[MaxVoices];
	COkim6295 m_Oki[MaxVoices / COkim6295::OKIM6295_VOICES];
	CUpd7759 m_Upd[MaxVoices];
	uint32_t m_nAgeCounter;

	unsigned m_nPreset;
	unsigned m_nBank;
	int m_nPhraseShift;
	unsigned m_nPitchedPhrase;
	int m_nLastPhrase;

	// Ovladače
	float m_fVolume, m_fExpression;
	float m_fPitchBend;    // půltóny
	float m_fRate;         // takt čipu (oktávy, CC 76)
	unsigned m_nCrushBits; // 0 = bez bit crush
	uint8_t m_nAttack, m_nRelease, m_nDefaultRelease;
	uint8_t m_nCutoff, m_nDefaultCutoff;

	// Filtr (SVF, 2 póly)
	bool m_bFilter;
	float m_fFilterF, m_fFilterQ;
	float m_fLow, m_fBand;
};

#endif
