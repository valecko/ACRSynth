//
// fmchipscore.h
//
// ACRSynth: engine FM Chips – FM čipy Yamaha (YM2612 / YM3438, YM2151, YM2413,
// YM2203, YM2608, Y8950, YM2610, YM3526) emulované knihovnou ymfm (external/ymfm, BSD-3) a YMF271
// (OPX, port z MAME, ymf271.cpp, BSD-3) s MIDI
// vrstvou nad registry: alokace not na FM kanály, nástroj na každém MIDI kanálu,
// velocity a hlasitost → total level nosičů, pitch bend, softwarové vibrato,
// sustain, pan a bicí z kanálu 10 (rytmus YM2413 / Y8950 / YM3526, u YM2608 s ROM
// rytmu a u YM2610 se sadou vzorků ADPCM-A čipu, jinak FM bicí a u OPN / OPNA /
// OPNB šum SSG; YMF271 jen FM bicí).
//
// Obal čipu vychází z FmChip v ACRComp (src/sound/ChipFm.cpp, vlastní kód
// uživatele). Jádro nezávisí na Circle (host test tests/fmchips); zámky, zátěž
// a LCD řeší obal CFMChipsSynth (src/synth/fmchipssynth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _fmchipscore_h
#define _fmchipscore_h

#include <stddef.h>
#include <stdint.h>

class CFMChipEmu;
struct TFMChipsPreset;

class CFMChipsCore
{
public:
	// Varianty enginu (pořadí = index varianty v menu)
	enum TChip : unsigned
	{
		YM2612,
		YM3438,
		YM2151,
		YM2413,
		YM2203,
		YM2608,
		Y8950,
		YM2610,
		YM3526,
		YMF271,
		ChipCount
	};

	static constexpr unsigned MaxFMVoices = 12; // YMF271: 12 skupin po 4 slotech
	static constexpr unsigned MaxSSGVoices = 3;
	static constexpr unsigned MaxVoices = MaxFMVoices + MaxSSGVoices;
	static constexpr unsigned MaxPresets = 16;
	static constexpr unsigned ControlRate = 240; // takty MIDI vrstvy za sekundu

	// Vnitřní ROM rytmu YM2608 (ADPCM-A: BD, SD, TOP, HH, TOM, RIM), soubor
	// ym2608_adpcm_rom.bin; CRC32 dumpu podle MAME (jiný dump se jen zaloguje)
	static constexpr size_t RhythmRomSize = 8192;
	static constexpr uint32_t RhythmRomCrc = 0x23C9E0D8;
	static uint32_t Crc32(const uint8_t* pData, size_t nSize);

	// Paměť vzorků ADPCM-A YM2610 (bicí BD, SD, TOP, HH, TOM, RIM): vlastní sada ze
	// souboru ym2610_adpcma.bin (tests/fmchips/wav2adpcma.py), jinak převedená ROM
	// rytmu YM2608. Formát sady: blok 0 (256 B) = hlavička "ACRADPA1" a 6× (začátek,
	// konec) uint16 LE v blocích po 256 B (konec včetně), vzorky v dalších blocích.
	static constexpr size_t AdpcmABlock = 256;
	static constexpr size_t AdpcmAMaxSize = 1024 * 1024; // YM2610 porovnává jen 20 bitů adresy
	static constexpr unsigned AdpcmARate = 8000000 / 432; // Hz při taktu YM2610 8 MHz
	// Kodér ADPCM-A (obraz dekodéru ymfm): 12bit vzorky se znaménkem → nSamples/2 bajtů
	static void EncodeAdpcmA(const int16_t* pSamples, size_t nSamples, uint8_t* pOut);
	static void DecodeAdpcmA(const uint8_t* pData, size_t nBytes, int16_t* pOut);

	CFMChipsCore(unsigned nSampleRate);
	~CFMChipsCore();

	// Nový čip (smaže starý, zastaví noty); false = nedostatek paměti
	bool SetChip(unsigned nChip);
	unsigned GetChip() const { return m_nChip; }
	static const char* GetChipName(unsigned nChip);
	// Čip podle klíče v mt32-pi.cfg ("ym2612", "ym2413" …); -1 = neznámý
	static int FindChip(const char* pKey);

	// ROM rytmu YM2608 (zkopíruje se); false = špatná velikost, rytmus zůstane FM + SSG.
	// Bez ROM hraje YM2608 bicí jako ostatní OPN (FM + šum SSG).
	bool LoadRhythmRom(const uint8_t* pRom, size_t nSize);
	bool HasRhythmRom() const { return m_bRhythmRom; }

	// Vlastní sada vzorků ADPCM-A pro YM2610 (zkopíruje se); false = neplatná
	// hlavička nebo velikost. Má přednost před převedenou ROM rytmu YM2608.
	bool LoadAdpcmASet(const uint8_t* pData, size_t nSize);
	// YM2610 má bicí ADPCM-A (vlastní sada nebo ROM rytmu YM2608)
	bool HasAdpcmASet() const { return m_pAdpcmA != nullptr; }
	bool HasCustomAdpcmASet() const { return m_bAdpcmACustom; }

	// Presety (nástroje) platné pro aktuální čip
	unsigned GetPresetCount() const { return m_nPresetCount; }
	const char* GetPresetName(unsigned nIndex) const;
	unsigned GetProgram(unsigned nChannel) const { return m_Program[nChannel & 15]; }
	void SetProgram(unsigned nChannel, unsigned nIndex);

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	// Stereo float (L, R prokládaně), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	unsigned GetChannelCount() const { return m_nFMVoices + m_nSSGVoices; }
	unsigned GetActiveChannels() const;

private:
	enum TFamily : uint8_t
	{
		FamOPN2, // YM2612 / YM3438: 6 FM
		FamOPM,  // YM2151: 8 FM
		FamOPLL, // YM2413: 6 FM + rytmus
		FamOPN,  // YM2203: 3 FM + 3 SSG
		FamOPNA, // YM2608: 6 FM + 3 SSG; YM2610: 4 FM + 3 SSG (ChipChannel)
		FamOPL,  // Y8950, YM3526: 6 FM + rytmus
		FamOPX   // YMF271: 12 FM 4op (skupiny), banky S1-S4 = porty 0-3, sync = port 6
	};

	struct TVoice
	{
		bool bUsed;        // hraje (klíč stisknutý nebo dozvuk)
		bool bKeyOn;       // klíč v čipu stisknutý
		bool bSustained;   // uvolněná pedálem CC 64 držená
		bool bPendingOn;   // klíč čeká na takt čipu po vypnutí (nový úhoz)
		bool bDrum;
		uint8_t nMidiChannel;
		uint8_t nNote;
		uint8_t nVelocity; // bicí: nNote = GM nota
		const TFMChipsPreset* pPreset;
		unsigned nAge;     // pořadí přidělení (nejstarší se krade první)
		unsigned nTicks;   // takty od začátku tónu
		float nEnv;        // SSG: softwarová obálka 0..1
		bool bReleased;    // SSG: fáze uvolnění
	};

	struct TMidiChannel
	{
		uint8_t nVolume, nExpression, nPan, nModulation;
		uint8_t nModIndex, nFeedback, nAlgorithm, nAttack, nDecay, nRelease, nVibRate;
		bool bSustain;
		int nBend; // -8192..8191
	};

	void ResetChannels();
	static void ResetChannel(TMidiChannel& Channel);
	void ChipInit();
	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nChannel, uint8_t nCC, uint8_t nValue);
	void DrumOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void ReleaseVoice(unsigned nVoice);
	int AllocateVoice(bool bSSG);
	void StartVoice(unsigned nVoice, uint8_t nChannel, uint8_t nNote, uint8_t nVelocity, const TFMChipsPreset* pPreset,
	                bool bDrum);
	const TFMChipsPreset* PresetFor(uint8_t nChannel) const;
	bool IsSSG(unsigned nVoice) const { return nVoice >= m_nFMVoices; }
	// Kanál čipu pro FM hlas (YM2610 nemá kanály 0 a 3 OPNA)
	unsigned ChipChannel(unsigned nVoice) const;
	void FreeAdpcmA();
	bool BuildAdpcmAFromRhythmRom();
	// připojí paměť ADPCM-A k čipu (YM2608 ROM rytmu, YM2610 sada) a nastaví m_bAdpcmDrums
	void AttachAdpcm();

	void ControlTick();
	float VoicePitch(const TVoice& Voice) const;
	int Attenuation(const TVoice& Voice) const; // 0,75 dB kroky (velocity, CC 7, CC 11)

	// Ovladače registrů
	void LoadPatch(unsigned nVoice);
	void UpdateLevel(unsigned nVoice);
	void UpdatePitch(unsigned nVoice);
	void KeyOn(unsigned nVoice, bool bOn);
	void LoadPatch4(unsigned nVoice);
	void LoadPatchOPL(unsigned nVoice);
	void LoadPatchOPX(unsigned nVoice);
	void SetFrequency(unsigned nVoice, float nHz, float nNote);
	void SSGUpdate(unsigned nVoice);
	void RhythmHit(uint8_t nBit, uint8_t nAtten, uint8_t nNote);
	void AdpcmRhythmHit(uint8_t nInstrument, uint8_t nAtten, uint8_t nPan);
	void RemoveDC(float* pOut, size_t nFrames);
	void Write(unsigned nPort, uint8_t nAddr, uint8_t nValue);
	void WriteIfChanged(unsigned nPort, uint8_t nAddr, uint8_t nValue);

	unsigned m_nSampleRate;
	unsigned m_nChip;
	TFamily m_Family;
	uint32_t m_nClock;
	CFMChipEmu* m_pEmu;
	float m_nGain;

	unsigned m_nFMVoices;
	unsigned m_nSSGVoices;
	bool m_bRhythm;

	const TFMChipsPreset* m_Presets[MaxPresets];
	unsigned m_nPresetCount;
	unsigned m_Program[16];

	TVoice m_Voices[MaxVoices];
	TMidiChannel m_Channels[16];
	unsigned m_nAge;

	// rytmus (YM2413 0x0E, Y8950 0xBD): stisknuté bity a bity čekající na takt čipu
	uint8_t m_nRhythmKeys;
	uint8_t m_nRhythmPending;
	bool m_bPending;

	uint8_t m_nSSGMixer;

	// ROM rytmu YM2608 (čte ji ymfm přes ymfm_external_read, ACCESS_ADPCM_A)
	uint8_t m_RhythmRom[RhythmRomSize];
	bool m_bRhythmRom;

	// paměť ADPCM-A YM2610 (nullptr = bez bicích vzorků), oblasti nástrojů v blocích
	uint8_t* m_pAdpcmA;
	size_t m_nAdpcmASize;
	bool m_bAdpcmACustom;
	uint16_t m_AdpcmAStart[6], m_AdpcmAEnd[6];
	// bicí kanálu 10 z ADPCM-A (YM2608 s ROM, YM2610 se sadou) a jeho registry
	bool m_bAdpcmDrums;
	uint8_t m_nAdpcmPort, m_nAdpcmBase;

	// poslední zapsané hodnoty (0xFFFF = neznámá); porty 0-1, YMF271 banky 0-3 a 6
	static constexpr unsigned ShadowPorts = 8;
	uint16_t m_Shadow[ShadowPorts][256];

	// odstranění stejnosměrné složky
	float m_nDcX[2], m_nDcY[2], m_nDcR;

	// takt MIDI vrstvy v pevné řádové čárce (vzorky na takt × 256)
	uint32_t m_nTickStep;
	uint32_t m_nTickLeft;
};

#endif
