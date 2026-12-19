//
// sf2bank.h
//
// ACRSynth: engine AWE32 – čtení SoundFontu 2 (.sf2) pro ovladač čipu EMU8000.
//
// Načte hlavičky presetů, nástrojů a vzorků (pdta) a každou zónu presetu
// rozloží na oblasti (TSf2Region): rozsah not a velocity, vzorek a všech
// 61 generátorů s hodnotami podle specifikace SoundFont 2.01 (výchozí hodnoty,
// globální zóny, generátory presetu přičtené k nástroji). Modulátory souboru se
// nečtou, výchozí modulátory (velocity, CC 1/7/10/11, pitch bend) řeší ovladač.
//
// Vzorky v souboru (16bitové, vložené v bloku smpl) nahraje ovladač do RAM čipu;
// vzorky s příznakem ROM (sampleType 0x8000) jsou adresy v ROM AWE32 (1 MB GM).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _sf2bank_h
#define _sf2bank_h

#include <cstddef>
#include <cstdint>
#include <vector>

// Generátory SoundFont 2.01 (číslování podle specifikace, kap. 8.1.2)
enum TSf2Gen : uint8_t
{
	GenStartAddrsOffset = 0,
	GenEndAddrsOffset = 1,
	GenStartloopAddrsOffset = 2,
	GenEndloopAddrsOffset = 3,
	GenStartAddrsCoarseOffset = 4,
	GenModLfoToPitch = 5,
	GenVibLfoToPitch = 6,
	GenModEnvToPitch = 7,
	GenInitialFilterFc = 8,
	GenInitialFilterQ = 9,
	GenModLfoToFilterFc = 10,
	GenModEnvToFilterFc = 11,
	GenEndAddrsCoarseOffset = 12,
	GenModLfoToVolume = 13,
	GenChorusEffectsSend = 15,
	GenReverbEffectsSend = 16,
	GenPan = 17,
	GenDelayModLFO = 21,
	GenFreqModLFO = 22,
	GenDelayVibLFO = 23,
	GenFreqVibLFO = 24,
	GenDelayModEnv = 25,
	GenAttackModEnv = 26,
	GenHoldModEnv = 27,
	GenDecayModEnv = 28,
	GenSustainModEnv = 29,
	GenReleaseModEnv = 30,
	GenKeynumToModEnvHold = 31,
	GenKeynumToModEnvDecay = 32,
	GenDelayVolEnv = 33,
	GenAttackVolEnv = 34,
	GenHoldVolEnv = 35,
	GenDecayVolEnv = 36,
	GenSustainVolEnv = 37,
	GenReleaseVolEnv = 38,
	GenKeynumToVolEnvHold = 39,
	GenKeynumToVolEnvDecay = 40,
	GenInstrument = 41,
	GenKeyRange = 43,
	GenVelRange = 44,
	GenStartloopAddrsCoarseOffset = 45,
	GenKeynum = 46,
	GenVelocity = 47,
	GenInitialAttenuation = 48,
	GenEndloopAddrsCoarseOffset = 50,
	GenCoarseTune = 51,
	GenFineTune = 52,
	GenSampleID = 53,
	GenSampleModes = 54,
	GenScaleTuning = 56,
	GenExclusiveClass = 57,
	GenOverridingRootKey = 58,
	GenCount = 61,
};

struct TSf2Sample
{
	char Name[21];
	uint32_t nStart; // ve vzorcích (slovech) od začátku bloku smpl, u ROM od začátku ROM
	uint32_t nEnd;
	uint32_t nLoopStart;
	uint32_t nLoopEnd;
	uint32_t nSampleRate;
	uint8_t nOriginalPitch;
	int8_t nPitchCorrection; // centy
	bool bRom;
};

struct TSf2Region
{
	uint16_t nSample;
	uint8_t nKeyLo, nKeyHi;
	uint8_t nVelLo, nVelHi;
	int16_t Gen[GenCount];
};

struct TSf2Preset
{
	char Name[21];
	uint16_t nBank;
	uint16_t nProgram;
	uint32_t nFirstRegion;
	uint32_t nRegions;
};

class CSf2Bank
{
public:
	CSf2Bank();

	// Rozebere celý soubor v paměti (data patří volajícímu a stačí po dobu
	// volání: vzorky si ovladač zkopíruje do RAM čipu). nullptr = OK, jinak důvod.
	const char* Load(const uint8_t* pData, size_t nSize);

	const char* GetName() const { return m_Name; }

	size_t GetPresetCount() const { return m_Presets.size(); }
	const TSf2Preset& GetPreset(size_t nIndex) const { return m_Presets[nIndex]; }
	// Přesná shoda banky a programu, jinak nullptr
	const TSf2Preset* FindPreset(uint16_t nBank, uint8_t nProgram) const;

	const TSf2Region& GetRegion(size_t nIndex) const { return m_Regions[nIndex]; }
	size_t GetSampleCount() const { return m_Samples.size(); }
	const TSf2Sample& GetSample(size_t nIndex) const { return m_Samples[nIndex]; }

	// Vložené vzorky (blok smpl): ukazatel do dat z Load(), počet 16bitových slov
	const uint8_t* GetSampleData() const { return m_pSampleData; }
	size_t GetSampleWords() const { return m_nSampleWords; }

	// Banka obsahuje vzorky z ROM (potřebuje AWE32.RAW) / vzorky v souboru
	bool UsesRom() const { return m_bUsesRom; }
	bool UsesRam() const { return m_bUsesRam; }

private:
	char m_Name[64];
	std::vector<TSf2Preset> m_Presets;
	std::vector<TSf2Region> m_Regions;
	std::vector<TSf2Sample> m_Samples;
	const uint8_t* m_pSampleData;
	size_t m_nSampleWords;
	bool m_bUsesRom;
	bool m_bUsesRam;
};

#endif
