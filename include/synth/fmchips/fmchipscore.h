//
// fmchipscore.h
//
// ACRSynth: engine FM Chips – FM čipy Yamaha (YM2612 / YM3438, YM2151, YM2413,
// YM2203, YM2608, Y8950) emulované knihovnou ymfm (external/ymfm, BSD-3) s MIDI
// vrstvou nad registry: alokace not na FM kanály, nástroj na každém MIDI kanálu,
// velocity a hlasitost → total level nosičů, pitch bend, softwarové vibrato,
// sustain, pan a bicí z kanálu 10 (rytmus YM2413 / Y8950, u YM2608 s ROM rytmu
// ADPCM-A čipu, jinak FM bicí a u OPN / OPNA šum SSG).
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
		ChipCount
	};

	static constexpr unsigned MaxFMVoices = 8;
	static constexpr unsigned MaxSSGVoices = 3;
	static constexpr unsigned MaxVoices = MaxFMVoices + MaxSSGVoices;
	static constexpr unsigned MaxPresets = 16;
	static constexpr unsigned ControlRate = 240; // takty MIDI vrstvy za sekundu

	// Vnitřní ROM rytmu YM2608 (ADPCM-A: BD, SD, TOP, HH, TOM, RIM), soubor
	// ym2608_adpcm_rom.bin; CRC32 dumpu podle MAME (jiný dump se jen zaloguje)
	static constexpr size_t RhythmRomSize = 8192;
	static constexpr uint32_t RhythmRomCrc = 0x23C9E0D8;
	static uint32_t Crc32(const uint8_t* pData, size_t nSize);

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
		FamOPNA, // YM2608: 6 FM + 3 SSG
		FamOPL   // Y8950: 6 FM + rytmus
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

	uint16_t m_Shadow[2][256]; // poslední zapsané hodnoty (0xFFFF = neznámá)

	// odstranění stejnosměrné složky
	float m_nDcX[2], m_nDcY[2], m_nDcR;

	// takt MIDI vrstvy v pevné řádové čárce (vzorky na takt × 256)
	uint32_t m_nTickStep;
	uint32_t m_nTickLeft;
};

#endif
