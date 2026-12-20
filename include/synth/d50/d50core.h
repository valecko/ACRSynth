//
// d50core.h
//
// ACRSynth: Roland D-50 core – the PicoFaceD5 LA engine (PicoVintageSynthCollection,
// Michi71, GPL-3.0-or-later) driven from MIDI, without Circle (shared by the kernel,
// Windows and host tests). Adapted from PicoFaceD5's D5_Bridge.cpp / D5_Midi.cpp:
// the PCM ROMs are decoded at run time (port of tools/d5_extract/d5_rom.py) and the
// patch banks come from SysEx bulk dumps loaded at run time instead of being
// compiled in.
//
// The engine runs at the D-50's native 32 kHz; the output is resampled to the
// requested rate (the reverb and chorus delay lines are sized for 32 kHz).
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//

#ifndef _d50core_h
#define _d50core_h

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class CD50Engine;

class CD50Core
{
public:
	static constexpr size_t PatchBytes = 448;
	static constexpr size_t BankPatches = 64;
	static constexpr size_t PcmChipBytes = 256 * 1024;
	static constexpr unsigned EngineRate = 32000;

	enum class TRomKind
	{
		Unknown,
		PcmA,        // IC30 (TC532000P-7469), CRC32 1461C0FB
		PcmB,        // IC29 (TC532000P-7470), CRC32 E50599BF
		PcmCombined, // IC30 on late boards (TC534000P-7477), CRC32 E2AED2D9
	};

	// Banka patchů (jeden bulk dump = až 64 patchů po 448 bajtech)
	struct TBank
	{
		std::string Name;
		std::vector<uint8_t> Data;      // nPatches * 448
		std::vector<std::string> Names; // názvy patchů (18 znaků, bez mezer na konci)
	};

	explicit CD50Core(unsigned nSampleRate);
	~CD50Core();

	CD50Core(const CD50Core&) = delete;
	CD50Core& operator=(const CD50Core&) = delete;

	bool Initialize();

	// --- ROM ------------------------------------------------------------
	static uint32_t Crc32(const uint8_t* pData, size_t nSize);
	// Pozná obraz podle CRC32; zdvojený výpis (obě poloviny stejné) se nejdřív složí
	// (nSize se zmenší).
	static TRomKind IdentifyRom(const uint8_t* pData, size_t& nSize);
	// Dekóduje obě PCM ROM (každá 256 KB) do 262144 vzorků 16 bit. false = málo paměti.
	bool LoadPcm(const uint8_t* pChipA, const uint8_t* pChipB);
	bool HasPcm() const { return m_pPcm != nullptr; }
	const int16_t* GetPcm() const { return m_pPcm; }

	// --- Banky ----------------------------------------------------------
	// Rozebere bulk dump D-50 (DT1 od 02-00-00, kontrolní součty, rozsahy parametrů).
	// Vrací chybu (nullptr = OK); Bank.Data a Bank.Names se naplní.
	static const char* ParseBank(const uint8_t* pData, size_t nSize, TBank& Bank);
	void AddBank(TBank&& Bank);
	size_t GetBankCount() const;      // 0 banek = jedna "banka" vestavěných presetů
	size_t GetBank() const { return m_nBank; }
	const char* GetBankName() const;
	bool SelectBank(size_t nBank);

	size_t GetPatchCount() const;
	size_t GetPatch() const { return m_nPatch; }
	const char* GetPatchName() const { return m_PatchName; }
	const char* GetStructureName() const;
	bool SelectPatch(size_t nPatch);
	bool HasBanks() const { return !m_Banks.empty(); }

	// --- MIDI -----------------------------------------------------------
	void SetChannel(int nChannel) { m_nChannel = nChannel; } // 0-15, -1 = omni
	void ShortMessage(uint32_t nMessage);
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	// Prokládané stereo float (−1..1) na výstupní frekvenci
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetMaxVoices() const { return static_cast<unsigned>(m_nMaxNotes); }
	// Limit not: WHOLE = nVoices, ostatní režimy kláves nVoices / 2 na tón (1-16)
	void SetMaxVoices(int nVoices);
	// Přetížení CPU: ukončí nejdéle doznívající hlas (ne držený), true = nějaký byl
	bool ShedVoice();
	int GetReverbType() const;

	// Přímé ovládání (testy; z MIDI přes CC)
	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);

private:
	void ApplyPatch();
	void ApplyLevels();
	void ApplyTweaks();
	void SetSustain(bool bOn);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	void WriteTemp(size_t nOffset, const uint8_t* pData, size_t nSize);
	void WriteStored(uint32_t nOffset, const uint8_t* pData, size_t nSize);

	unsigned m_nSampleRate;
	CD50Engine* m_pEngine;
	int16_t* m_pPcm;

	std::vector<TBank> m_Banks;
	size_t m_nBank;
	size_t m_nPatch;
	char m_PatchName[20];
	int m_nStructure;

	int m_nChannel;
	uint8_t m_nBankSelect;
	uint8_t m_nRpnMsb, m_nRpnLsb;

	// Hlasitosti a efekty (0..100, jako panel PicoFaceD5)
	float m_nBaseVolume;
	int m_nVolume, m_nExpression;
	int m_nReverb, m_nChorus, m_nToneBalance;
	int m_nChorusRate;
	int m_nBendRange;
	bool m_bPortaSwitch;
	int m_nPortaTime;
	// Knoby navíc (ne originál D-50): posun cutoff / resonance syntetických partials
	int m_nCutoff, m_nResonance; // 64 = beze změny

	// Hlasy: počítání jako D5_Bridge (limit podle režimu kláves)
	uint8_t m_Held[128];
	uint8_t m_Sustained[128];
	bool m_bSustain;
	int m_nActiveNotes;
	int m_nMaxNotes;
	bool m_bWholeMode;

	uint8_t m_Temp[PatchBytes]; // dočasná oblast D-50 (hraný patch)

	// Převzorkování 32 kHz -> výstup (Hermite)
	double m_nStep;
	double m_nPhase;
	float m_History[4][2];
};

#endif
