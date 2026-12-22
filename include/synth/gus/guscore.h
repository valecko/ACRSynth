//
// guscore.h
//
// ACRSynth: engine GUS – Gravis UltraSound (čip GF1 z 86Boxu, snd_gus.c,
// původně PCem, GPL-2.0-or-later) a GM přehrávač ACRSynth.
//
// GF1 je jen generátor hlasů: 14–32 hlasů čte vzorky z RAM karty (1 MB jako
// GUS MAX), se smyčkou (i obousměrnou), hlasitostní rampou a panoramou. Čím
// víc aktivních hlasů, tím nižší vzorkovací kmitočet (14 = 44,1 kHz,
// 24 = 25,7 kHz, 32 = 19,3 kHz). General MIDI na kartě dělal ovladač Gravis
// (UltraMID): podle tabulky programů nahrál patche .pat do RAM a pro každou
// notu nastavil registry hlasu; obálku patche (6 bodů) provádí rampa čipu bod
// po bodu, vibrato a tremolo ovladač v čase. Totéž dělá tato třída: zapisuje
// registry přes porty čipu (gf1_write) a patche drží v RAM čipu podle
// potřeby (program change, nota), nejdéle nepoužité uvolní.
//
// Čip běží na svém kmitočtu, výstup se převzorkuje lineárně na nSampleRate.
//
// Režim InterWave (AMD AM78C201, Gravis UltraSound PnP, SetInterWave): stejný
// čip v rozšířeném režimu – vždy 32 hlasů při 44,1 kHz, RAM 8 MB s lineární
// adresou 16bitových vzorků, panorama útlumem L/P (12 bitů, plynulá změna) a
// vibrato / tremolo z LFO čipu (tabulka LFO v posledním 1 kB RAM).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _guscore_h
#define _guscore_h

#include <cstddef>
#include <cstdint>

#include "synth/gus/guspatch.h"

struct gf1_t;

class CGusCore
{
public:
	static constexpr unsigned MaxVoices = 32;
	static constexpr unsigned MinVoices = 14;
	static constexpr unsigned DefaultVoices = 24;
	static constexpr unsigned MIDIChannels = 16;
	static constexpr unsigned ProgramCount = 128;
	// RAM karty: 1 MB jako GUS MAX (GF1 víc neadresuje)
	static constexpr uint32_t RamSize = 0x100000;
	// InterWave: 8 MB (GUS PnP s rozšířením SIMM, čip adresuje až 16 MB);
	// poslední 1 kB = LFO 32 hlasů
	static constexpr uint32_t IwRamSize = 0x800000;
	static constexpr uint32_t IwLfoSize = 0x400;
	static constexpr unsigned MaxResident = 1024; // vzorků v RAM čipu

	explicit CGusCore(unsigned nSampleRate);
	~CGusCore();

	CGusCore(const CGusCore&) = delete;
	CGusCore& operator=(const CGusCore&) = delete;

	// RAM čipu; false = málo paměti
	bool Initialize();

	// Počet aktivních hlasů čipu 14..32 (polyfonie a vzorkovací kmitočet);
	// v režimu InterWave platí vždy 32
	void SetVoices(unsigned nVoices);
	unsigned GetVoices() const { return m_bInterWave ? MaxVoices : m_nVoices; }
	double GetChipRate() const;

	// Čip GF1 (false) nebo InterWave v rozšířeném režimu (true): RAM čipu se
	// vyprázdní, hlasy zastaví. Volat pod zámkem.
	void SetInterWave(bool bInterWave);
	bool IsInterWave() const { return m_bInterWave; }

	// Nová sada patchů (patří volajícímu, musí žít, dokud se nenastaví jiná);
	// RAM čipu se vyprázdní. Volat pod zámkem.
	void SetPatchSet(const CGusPatchSet* pSet);

	// Kanálové zprávy (3 bajty v u32 jako v mt32-pi); 0xFF = reset kanálů
	void ShortMessage(uint32_t nMessage);
	// Celá zpráva F0 ... F7: GM reset, GS reset, master volume
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	// Prokládané stereo, přepíše buffer
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetActiveVoices() const;
	uint8_t GetProgram(uint8_t nChannel) const { return m_Channels[nChannel & 15].nProgram; }
	// Obsazená RAM čipu v kB a počet vzorků v ní
	unsigned GetRamUsedKB() const;
	unsigned GetResidentSamples() const { return m_nResident; }

	static const char* GetProgramName(unsigned nProgram);

private:
	struct TChannel
	{
		uint8_t nProgram;
		uint8_t nVolume;
		uint8_t nExpression;
		int nPan;          // -1 = podle patche (TiMidity: bez CC 10)
		uint8_t nModulation;
		bool bSustain;
		uint16_t nPitchBend;
		uint8_t nBendRange;
		uint16_t nRPN;
		int nFineTune;     // RPN 1, centy
		int nCoarseTune;   // RPN 2, půltóny
	};

	struct TVoice
	{
		bool bActive;
		bool bKeyDown;
		bool bSustained;
		bool bReleased;
		bool bEnvelope;
		uint8_t nChannel;
		uint8_t nNote;
		uint8_t nVelocity;
		uint8_t nStage;    // bod obálky, ke kterému běží rampa (0..5)
		uint8_t nPan;      // 0..15
		uint32_t nAge;
		const TGusPatch* pPatch;
		const TGusSample* pSample;
		uint32_t nAddress;  // bajtová adresa vzorku v RAM čipu
		double nFrequency;  // kmitočet noty v Hz (bez kanálových posunů)
		uint32_t nTime;     // vzorků čipu od začátku noty (sweep vibrata a tremola)
		float nVibratoPhase;
		float nTremoloPhase;
		float nVibratoCents;
	};

	struct TResident
	{
		const TGusSample* pSample;
		uint32_t nAddress;
		uint32_t nSize;
		uint32_t nUsed;     // čítač posledního použití
	};

	void ResetChannels();
	void ResetControllers(TChannel& Channel);
	void InitChip();
	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue);
	unsigned AllocateVoice();
	void ReleaseVoice(unsigned nVoice);
	void StopVoice(unsigned nVoice);
	void UpdatePitch(unsigned nVoice, bool bStart = false);
	void UpdateVolume(unsigned nVoice);
	void UpdatePan(unsigned nVoice, bool bImmediate = false);
	void ControlUpdate();

	// InterWave: LFO hlasu v RAM čipu (vibrato, tremolo); bStart = nová nota
	void UpdateLfo(unsigned nVoice, uint16_t nFC, bool bStart);
	void WriteLfo(unsigned nVoice, unsigned nMode, float nRate, float nDepth, float nSweep, bool bStart);

	// Hlasitost GF1 (12 bitů, 4095 = 0 dB) pro bod obálky s útlumem kanálu
	int Level(const TVoice& Voice, unsigned nOffset) const;
	void StartRamp(unsigned nVoice, int nTarget, uint8_t nRate);

	// RAM čipu: adresa vzorku (nahraje ho, případně uvolní jiné); -1 = nevejde se
	int64_t MakeResident(const TGusSample* pSample);
	bool IsSamplePlaying(const TGusSample* pSample) const;

	// Registry hlasu přes porty čipu
	void SelectVoice(unsigned nVoice);
	void WriteReg8(uint8_t nReg, uint8_t nValue);
	void WriteReg16(uint8_t nReg, uint16_t nValue);
	uint8_t ReadReg8(uint8_t nReg);
	void WriteAddress(uint8_t nRegHigh, uint32_t nValue);
	uint32_t SampleAddress(const TVoice& Voice, uint32_t nIndex, uint8_t nFraction) const;
	uint32_t RamLimit() const { return m_bInterWave ? IwRamSize - IwLfoSize : RamSize; }

	float ChipSample(float& nRight);

	unsigned m_nSampleRate;
	unsigned m_nVoices;
	bool m_bInterWave;
	double m_nStep;     // kmitočet čipu / výstup
	double m_nPhase;
	float m_Prev[2];
	float m_Next[2];
	unsigned m_nControlCount;

	gf1_t* m_pChip;
	uint8_t* m_pRam;
	const CGusPatchSet* m_pSet;

	TResident m_Resident[MaxResident];
	unsigned m_nResident;
	uint32_t m_nUseCounter;

	float m_nMasterVolume;
	uint32_t m_nAgeCounter;
	TChannel m_Channels[MIDIChannels];
	TVoice m_Voices[MaxVoices];
};

#endif
