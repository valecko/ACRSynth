//
// chipscore.h
//
// ACRSynth: engine Chips – zvukové čipy 8bitových počítačů a konzolí (emulace
// z projektu ACRComp, src/synth/chips/Chip*.cpp) s MIDI vrstvou nad registry:
// alokace not na kanály čipu, bicí na kanál šumu / DMC, softwarová obálka,
// vibrato, arpeggio, echo a pitch bend.
//
// Jádro nezávisí na Circle (host test tests/chips); zámky, zátěž a LCD řeší
// obal CChipsSynth (src/synth/chipssynth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _chipscore_h
#define _chipscore_h

#include <stddef.h>
#include <stdint.h>

namespace acr { namespace sound { class SoundChip; } }

class CChipsCore
{
public:
	// Varianty enginu (pořadí = index varianty v menu)
	enum TChip : unsigned
	{
		AY8910,
		YM2149,
		SN76489,
		SAA1099,
		Pokey,
		NesApu,
		GameBoy,
		SCC,
		HuC6280,
		NesVrc6,    // NES APU + Konami VRC6
		NesN163,    // NES APU + Namco 163
		NesFds,     // NES APU + Famicom Disk System
		NesMmc5,    // NES APU + MMC5
		WonderSwan,
		VirtualBoy,
		Lynx,
		Msm5232,    // OKI MSM5232 (arkády Taito)
		X1010,      // Seta X1-010
		Es5503,     // Ensoniq ES5503 DOC (Apple IIGS)
		Rf5c164,    // Ricoh RF5C164 / RF5C68 (Mega-CD, FM Towns)
		K005289,    // Konami 005289 (Bubble System)
		ChipCount
	};

	static constexpr unsigned MaxChannels = 16;
	static constexpr unsigned MaxPresets = 36;
	static constexpr unsigned ControlRate = 240; // takty MIDI vrstvy za sekundu

	struct TPreset;

	CChipsCore(unsigned nSampleRate);
	~CChipsCore();

	// Nový čip (smaže starý, zastaví noty); false = nedostatek paměti
	bool SetChip(unsigned nChip);
	unsigned GetChip() const { return m_nChip; }
	static const char* GetChipName(unsigned nChip);
	// Čip podle klíče v mt32-pi.cfg ("ay8910", "nes" …); -1 = neznámý
	static int FindChip(const char* pKey);

	// Presety (nástroje) platné pro aktuální čip
	unsigned GetPresetCount() const { return m_nPresetCount; }
	const char* GetPresetName(unsigned nIndex) const;
	unsigned GetProgram(unsigned nChannel) const { return m_Program[nChannel & 15]; }
	void SetProgram(unsigned nChannel, unsigned nIndex);

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	// Stereo float (L, R prokládaně), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	unsigned GetChannelCount() const;
	unsigned GetActiveChannels() const;

private:
	// Výstup MIDI vrstvy pro kanál čipu v jednom taktu (ovladač čipu ho převede na registry)
	struct TOut
	{
		bool bOn;
		bool bTrigger;    // nový tón: restart fáze / hardwarové obálky
		bool bRelease;    // začátek uvolnění (Game Boy: hardwarová obálka dolů)
		bool bKick;       // bicí: kopák (NES: vzorek DMC)
		uint8_t nTimbre;
		float nFreq;      // Hz, 0 = bez tónu
		bool bNoise;
		float nNoise;     // výška šumu 0..1
		float nLevel;     // 0..1 (lineárně)
		float nPan;       // 0 vlevo .. 1 vpravo
		float nDecayMs;   // hardwarová obálka (Game Boy)
		float nSustain;
		float nReleaseMs;
		bool bReleased;   // tón se uvolňuje (obálka čipu přechází na softwarovou)
		float nHwEnvMs;   // doba obálky čipu (AY, SAA, NES): náběh nebo pokles
	};

	enum TStage : uint8_t
	{
		Idle,
		Delay,
		Attack,
		Decay,
		Sustain,
		Release
	};

	struct TVoice
	{
		TStage Stage;
		bool bDrum;
		bool bEcho;
		bool bSustained;  // uvolněná pedálem CC 64 držená
		bool bChordArp;   // hraje držené noty MIDI kanálu (arpeggio akordu)
		bool bTrigger;
		bool bReleaseStart;
		uint8_t nMidiChannel;
		uint8_t nNote;
		uint8_t nVelocity;
		uint8_t nDrum;    // index v sadě bicích
		const TPreset* pPreset;
		unsigned nAge;    // pořadí přidělení (nejstarší se krade první)
		unsigned nTicks;  // takty od začátku tónu
		unsigned nDelayTicks;
		unsigned nReleaseAt; // takt začátku uvolnění (echo), 0 = žádný
		float nEnv;
		float nReleaseFrom;
	};

	struct TMidiChannel
	{
		uint8_t nVolume, nExpression, nPan, nModulation;
		bool bSustain;
		int nBend;        // -8192..8191
		uint8_t Held[8];  // držené noty (pro arpeggio akordu)
		uint8_t nHeld;
	};

	void ResetChannels();
	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nChannel, uint8_t nCC, uint8_t nValue);
	void DrumOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void ReleaseVoice(TVoice& Voice);
	int AllocateVoice(uint8_t nTimbre, bool bForEcho);
	void StartVoice(unsigned nIndex, uint8_t nChannel, uint8_t nNote, uint8_t nVelocity, const TPreset* pPreset);
	bool Supports(unsigned nChannel, uint8_t nTimbre) const;
	unsigned DrumChannel() const;
	const TPreset* PresetFor(uint8_t nChannel) const;

	void ControlTick();
	void TickVoice(unsigned nIndex, TOut& Out);

	// Ovladače čipů: init a převod TOut na registry
	void ChipInit();
	void Apply(unsigned nChannel, const TOut& Out);
	void ApplyAY(unsigned nChannel, const TOut& Out);
	void ApplySN(unsigned nChannel, const TOut& Out);
	void ApplySAA(unsigned nChannel, const TOut& Out);
	void ApplyPokey(unsigned nChannel, const TOut& Out);
	void ApplyNes(unsigned nChannel, const TOut& Out);
	void ApplyGB(unsigned nChannel, const TOut& Out);
	void ApplySCC(unsigned nChannel, const TOut& Out);
	void ApplyHuC(unsigned nChannel, const TOut& Out);
	void ApplyVrc6(unsigned nChannel, const TOut& Out);
	void ApplyN163(unsigned nChannel, const TOut& Out);
	void ApplyFds(const TOut& Out);
	void ApplyMmc5(unsigned nChannel, const TOut& Out);
	void ApplyWS(unsigned nChannel, const TOut& Out);
	void ApplyVsu(unsigned nChannel, const TOut& Out);
	void ApplyLynx(unsigned nChannel, const TOut& Out);
	void ApplyMsm(unsigned nChannel, const TOut& Out);
	void ApplyX1010(unsigned nChannel, const TOut& Out);
	void ApplyEs5503(unsigned nChannel, const TOut& Out);
	void ApplyRf5c(unsigned nChannel, const TOut& Out);
	void ApplyK005289(unsigned nChannel, const TOut& Out);
	bool IsNes() const { return m_nChip == NesApu || (m_nChip >= NesVrc6 && m_nChip <= NesMmc5); }
	void Write(uint32_t nReg, uint8_t nValue);
	void WriteIfChanged(uint32_t nReg, uint8_t nValue);
	void LoadWave(unsigned nChannel, uint8_t nTimbre);

	unsigned m_nSampleRate;
	unsigned m_nChip;
	acr::sound::SoundChip* m_pChip;
	uint32_t m_nClock;

	const TPreset* m_Presets[MaxPresets];
	unsigned m_nPresetCount;
	unsigned m_Program[16];

	TVoice m_Voices[MaxChannels];
	TMidiChannel m_Channels[16];
	unsigned m_nAge;

	// stav ovladačů
	static constexpr unsigned ShadowSize = 0x500;
	uint16_t m_Shadow[ShadowSize]; // poslední zapsané hodnoty (0xFFFF = neznámá)
	uint8_t m_WaveTimbre[MaxChannels]; // nahraná vlna kanálu (0xFF = žádná)
	bool m_bWasOn[MaxChannels];
	uint8_t m_nMixer;  // AY R7 / SAA povolení tónu a šumu
	uint8_t m_nNoiseMask;
	uint32_t m_nNoiseLfsr;

	// takt MIDI vrstvy v pevné řádové čárce (vzorky na takt × 256)
	uint32_t m_nTickStep;
	uint32_t m_nTickLeft;

	// odstranění stejnosměrné složky (AY je unipolární)
	float m_nDcX[2], m_nDcY[2], m_nDcR;
	float m_nScale;
	int32_t m_Buffer[2 * 256];
};

#endif
