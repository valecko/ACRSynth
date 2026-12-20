//
// snescore.h
//
// ACRSynth: engine SNES – MIDI přehrávač nad emulací čipu S-DSP (blargg
// snes_spc 0.9.0, SPC_DSP). Bez procesoru SPC700: registry DSP zapisuje
// přímo MIDI vrstva, 64 KB ARAM obsahuje adresář, vzorky BRR a echo
// (CSnesBank).
//
// 8 hlasů čipu je rozdělených dynamicky mezi 16 kanálů MIDI (kradení
// nejtiššího uvolněného, pak nejstaršího hlasu), kanál 10 jsou bicí.
// Výška = registr PITCH (0x1000 = 32 kHz), vibrato modulačním kolečkem
// přepočtem výšky po 1 ms. Uvolnění: KOFF čipu (8 ms), nebo pro delší
// uvolnění přepnutí obálky na GAIN s exponenciálním poklesem.
// Echo čipu: CC 91 = poslat kanál do echa (EON) a úroveň (EVOL), CC 80 =
// zpoždění (EDL), CC 81 = zpětná vazba (EFB), CC 82 = filtr FIR (4 předvolby).
// Čip běží na 32 kHz, výstup se převzorkuje (Hermite) na kmitočet výstupu.
//
// Kód je nezávislý na Circle (host testy v tests/snes).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _snes_snescore_h
#define _snes_snescore_h

#include <cstddef>
#include <cstdint>

#include "synth/snes/snesbank.h"

class SPC_DSP;

class CSnesCore
{
public:
	static constexpr unsigned Voices = 8;
	static constexpr unsigned DspRate = 32000;
	static constexpr unsigned ChannelCount = 16;
	static constexpr uint8_t DrumChannel = 9;
	static constexpr unsigned FirPresetCount = 4;

	CSnesCore(unsigned nSampleRate);
	~CSnesCore();

	bool IsReady() const { return m_pDsp && m_pRam; }

	// Nová banka: obsah ARAM se zkopíruje, čip se resetuje, kanály zůstanou.
	// Banka musí žít, dokud ji core používá (nástroje). nullptr = ticho.
	void SetBank(const CSnesBank* pBank);

	void ShortMessage(uint32_t nMessage);
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	// Stereo prokládaně, -1..1
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	uint8_t GetChannelProgram(uint8_t nChannel) const { return m_Channels[nChannel & 0x0F].nProgram; }

	// Echo (výchozí hodnoty z konfigurace; za běhu CC 80-82)
	void SetEchoFeedback(int nFeedback);
	void SetEchoFilter(unsigned nPreset);
	unsigned GetEchoDelay() const { return m_nEchoDelay; } // EDL (x 16 ms)
	unsigned GetEchoLevel() const { return m_nEchoVolume; } // EVOL 0-127
	unsigned GetEchoFilter() const { return m_nEchoFilter; }
	static const char* GetFirName(unsigned nPreset);

	// Pro testy: registr DSP
	uint8_t ReadRegister(unsigned nAddress) const;

private:
	struct TChannel
	{
		uint8_t nProgram;
		uint8_t nVolume;
		uint8_t nExpression;
		uint8_t nPan;
		uint8_t nModulation;
		uint8_t nEchoSend;
		bool bSustain;
		uint16_t nPitchBend;
		uint8_t nBendRange;
		int nFineTune;   // centy
		int nCoarseTune; // půltóny
		uint16_t nRPN;
	};

	struct TVoice
	{
		bool bActive;
		bool bReleased;
		bool bSustained;
		bool bReleasePending; // note off před zpracováním KON
		uint8_t nChannel;
		uint8_t nNote;
		uint8_t nVelocity;
		unsigned nAge;     // pořadí spuštění (kradení nejstaršího)
		unsigned nSamples; // vzorky čipu od KON
		TSnesInstrument Inst;
	};

	void ResetChannels();
	void ResetDsp();
	void WriteEcho();
	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue);
	void ReleaseVoice(unsigned nVoice);
	void KillVoice(unsigned nVoice);
	unsigned AllocateVoice(uint8_t nChannel, uint8_t nNote, uint8_t nExclusive);
	void UpdatePitch(unsigned nVoice);
	void UpdateVolume(unsigned nVoice);
	void UpdateEchoSends();
	void Generate();
	void Write(unsigned nAddress, unsigned nValue);

	SPC_DSP* m_pDsp;
	uint8_t* m_pRam;
	const CSnesBank* m_pBank;

	unsigned m_nSampleRate;
	double m_nStep; // vzorky čipu na výstupní vzorek

	// Výstup čipu (32 kHz) pro převzorkování
	static constexpr unsigned ChunkSamples = 32;
	static constexpr unsigned BufferSize = ChunkSamples + 8;
	float m_BufferL[BufferSize];
	float m_BufferR[BufferSize];
	unsigned m_nBufferCount;
	double m_nPosition;
	int16_t m_DspOut[ChunkSamples * 2];

	TChannel m_Channels[ChannelCount];
	TVoice m_Voices[Voices];
	unsigned m_nAgeCounter;
	uint8_t m_nKon;  // KON od posledního běhu čipu
	uint8_t m_nKoff; // aktuální KOFF
	uint8_t m_nNon;
	uint8_t m_nEon;
	float m_nMasterVolume;
	double m_nVibratoPhase;

	unsigned m_nEchoDelay;
	int m_nEchoFeedback;
	unsigned m_nEchoFilter;
	unsigned m_nEchoVolume;
};

#endif
