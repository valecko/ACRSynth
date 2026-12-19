//
// awe32core.h
//
// ACRSynth: engine AWE32 – Creative Sound Blaster AWE32/AWE64, čip E-mu EMU8000
// (32 hlasů, filtr, 2 LFO, 2 obálky, chorus a reverb) z 86Boxu (snd_emu8k.c,
// původně PCem, GPL-2.0-or-later) a GM přehrávač ACRSynth.
//
// EMU8000 je jen generátor hlasů: General MIDI na kartě dělal ovladač, který
// do čipu nahrál banku SoundFont (preset → nástroj → vzorek). Totéž dělá tato
// třída: přečte SoundFont 2 (CSf2Bank) a pro každou notu zapíše registry hlasu
// přes porty čipu (emu8k_outw), jako to dělá ovladač (popis registrů
// v snd_emu8k.h a v ovladači Linuxu emu8000). Vzorky banky jsou buď v ROM karty
// (1 MB GM ROM AWE32.RAW, banka s vzorky typu ROM, např. SYNTHGM.SF2), nebo se
// nahrají do RAM čipu (SoundFont s vlastními vzorky, až 28 MB jako na kartě).
//
// Čip běží na 44,1 kHz, výstup se převzorkuje lineárně na nSampleRate.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _awe32core_h
#define _awe32core_h

#include <cstddef>
#include <cstdint>

#include "synth/awe32/sf2bank.h"

struct emu8k_t;

class CAwe32Core
{
public:
	static constexpr unsigned Voices = 32;
	static constexpr unsigned MIDIChannels = 16;
	static constexpr unsigned ProgramCount = 128;
	static constexpr unsigned ChipSampleRate = 44100;
	// GM ROM AWE32/AWE64: 1 MB = 512 K slov
	static constexpr size_t RomSize = 0x100000;
	// RAM čipu: nejvýš 28 MB (adresy 0x200000 .. 0xFFFFFF ve slovech)
	static constexpr size_t MaxRamBytes = 28u << 20;

	explicit CAwe32Core(unsigned nSampleRate);
	~CAwe32Core();

	CAwe32Core(const CAwe32Core&) = delete;
	CAwe32Core& operator=(const CAwe32Core&) = delete;

	// ROM AWE32.RAW (zkopíruje se). Přijme i výpis AWE-DUMP posunutý o 2 B
	// (1 048 574 B). false = špatná velikost nebo málo paměti.
	bool SetRom(const uint8_t* pRom, size_t nSize);
	bool HasRom() const { return m_pRom != nullptr; }

	// Nová banka: čip se znovu založí s RAM pro vzorky banky a vzorky se do ní
	// zkopírují (data souboru pak už nejsou potřeba). Banka patří volajícímu
	// a musí žít, dokud se nenastaví jiná. Volat pod zámkem. nullptr = OK.
	const char* SetBank(const CSf2Bank* pBank);

	// Kanálové zprávy (3 bajty v u32 jako v mt32-pi); 0xFF = reset kanálů
	void ShortMessage(uint32_t nMessage);
	// Celá zpráva F0 ... F7: GM reset, GS reset, master volume
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	// Prokládané stereo, přepíše buffer
	void Render(float* pOutBuffer, size_t nFrames);

	// Hlasy čipu, které hrají (klávesa nebo doznívání)
	unsigned GetActiveVoices() const;
	uint8_t GetProgram(uint8_t nChannel) const { return m_Channels[nChannel & 15].nProgram; }
	// Velikost RAM čipu v kB (0 = jen ROM)
	unsigned GetRamKB() const { return m_nRamKB; }

	// Reverb 0..7 (Room 1-3, Hall 1-2, Plate, Delay, Panning Delay) a chorus 0..7
	// (Chorus 1-4, Feedback, Flanger, Short Delay, Short Delay + FB) jako
	// v ovladači AWE32 (výchozí Hall 2 a Chorus 3)
	void SetReverbType(unsigned nType);
	void SetChorusType(unsigned nType);

	static const char* GetProgramName(unsigned nProgram);

private:
	struct TChannel
	{
		uint8_t nProgram;
		uint8_t nBank;
		uint8_t nVolume;
		uint8_t nExpression;
		uint8_t nPan;
		uint8_t nModulation;
		uint8_t nReverb;
		uint8_t nChorus;
		bool bSustain;
		uint16_t nPitchBend;
		uint8_t nBendRange;
		uint16_t nRPN;
		int nFineTune;   // RPN 1, centy
		int nCoarseTune; // RPN 2, půltóny
	};

	struct TVoice
	{
		bool bActive;
		bool bKeyDown;
		bool bSustained;
		bool bReleased;
		bool bLoop;        // vzorek se smyčkou (jinak konec na nEnd)
		uint8_t nChannel;
		uint8_t nNote;
		uint8_t nVelocity;
		uint8_t nExclusiveClass;
		uint32_t nAge;
		const TSf2Region* pRegion;
		uint32_t nEnd;     // adresa konce vzorku v čipu
		int nPitchCents;   // výška bez kanálových posunů (pitch bend, RPN)
		int nAttenuation;  // útlum oblasti a velocity v cB (bez CC 7/11)
		int nFilter;       // bajt filtru (horní bajt IFATN)
		int nPanGen;       // pan oblasti -500..500
		uint16_t nVolRelease;
		uint16_t nModRelease;
	};

	void ResetChannels();
	void ResetControllers(TChannel& Channel);
	void InitChip();
	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue);
	void StartRegion(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity, const TSf2Region& Region);
	TVoice* AllocateVoice();
	void ReleaseVoice(unsigned nVoice);
	void StopVoice(unsigned nVoice);
	void UpdatePitch(unsigned nVoice);
	void UpdateVolume(unsigned nVoice);
	void UpdatePan(unsigned nVoice);
	void UpdateVibrato(unsigned nVoice);
	void UpdateVoices();

	// Porty čipu (adresy jako na kartě s EMU8000 na 0x620)
	void WriteReg16(unsigned nReg, unsigned nVoice, unsigned nPort, uint16_t nValue);
	void WriteReg32(unsigned nReg, unsigned nVoice, unsigned nPort, uint32_t nValue);

	// Jeden blok čipu (44,1 kHz) do m_ChipBuffer
	void RenderChipBlock();

	unsigned m_nSampleRate;
	double m_nStep;     // ChipSampleRate / výstup
	double m_nPhase;    // pozice mezi m_Prev a m_Next
	float m_Prev[2];
	float m_Next[2];

	emu8k_t* m_pChip;
	int m_nClock;
	uint16_t* m_pRom;
	unsigned m_nRamKB;
	const CSf2Bank* m_pBank;
	unsigned m_nReverbType;
	unsigned m_nChorusType;

	static constexpr unsigned ChipBlock = 64;
	float m_ChipBuffer[ChipBlock * 2];
	unsigned m_nChipPos;

	float m_nMasterVolume;
	uint32_t m_nAgeCounter;
	TChannel m_Channels[MIDIChannels];
	TVoice m_Voices[Voices];
};

#endif
