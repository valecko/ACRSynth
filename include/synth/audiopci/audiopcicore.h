//
// audiopcicore.h
//
// ACRSynth: engine AudioPCI – GM přehrávač bank ECW (softwarový wavetable
// syntezátor ovladače Ensoniq AudioPCI / Creative SB PCI64 / SB128): 32 hlasů,
// 16 kanálů GM, bicí na kanálu 10, lineární interpolace, obálky amplitudy a
// výšky tónu z banky, vibrato, pitch bend (RPN 0), CC 1/7/10/11/64, GM / GS reset.
// Bez Circle (host test tests/audiopci).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _audiopcicore_h
#define _audiopcicore_h

#include <cstddef>
#include <cstdint>

#include "synth/audiopci/ecwbank.h"

class CAudioPCICore
{
public:
	static constexpr unsigned Voices = 32;
	static constexpr unsigned MIDIChannels = 16;
	static constexpr unsigned ProgramCount = 128;
	// Rychlost, na kterou je naladěná banka (ověřeno měřením vzorků)
	static constexpr unsigned NativeSampleRate = 44100;

	explicit CAudioPCICore(unsigned nSampleRate);

	// Banka patří volajícímu; nastavení zastaví všechny hlasy (volat pod zámkem)
	void SetBank(const CEcwBank* pBank);

	// Kanálové zprávy (3 bajty v u32 jako v mt32-pi); 0xFF = reset kanálů
	void ShortMessage(uint32_t nMessage);
	// Celá zpráva F0 ... F7: GM reset, GS reset, master volume
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	// Stereo prokládaně, přepíše buffer
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetActiveVoices() const;
	uint8_t GetProgram(uint8_t nChannel) const { return m_Channels[nChannel & 15].nProgram; }

	static const char* GetProgramName(unsigned nProgram);

private:
	// Úsek obálky: lineárně v krocích úrovně (0,75 dB) za daný počet vzorků
	struct TEnvState
	{
		unsigned nStage;
		float nLevel;
		float nStart;
		float nTarget;
		uint32_t nFrames;
		uint32_t nElapsed;
	};

	struct TVoice
	{
		bool bActive;
		bool bKeyDown;    // klávesa držená (note off ještě nepřišel)
		bool bSustained;  // note off přišel při stisknutém pedálu
		bool bNoteOff;    // note off přišel u obálky bez uvolnění (bicí)
		uint8_t nChannel;
		uint8_t nNote;
		uint8_t nExclusiveGroup;
		uint32_t nAge;

		const TEcwPatch* pPatch;
		const int16_t* pWave;
		uint64_t nPos;        // 32.32 ve vzorcích
		uint64_t nEnd;        // konec smyčky / vzorku
		uint64_t nLoopLength; // 0 = bez smyčky
		uint32_t nLastIndex;  // poslední platný index (interpolace)
		uint32_t nWaitFrames; // zpoždění nástupu

		float nBaseSemitones; // výška bez pitch bendu a modulací vůči rychlosti 1:1
		float nTimeScale;     // vliv noty na časy obálek
		float nGain;          // úroveň vrstvy a velocity (lineárně)
		float nPanLeft, nPanRight;
		int8_t nLayerPan;
		float nCurrentGain;   // pro plynulou rampu mezi bloky

		TEnvState AmpEnv;
		TEnvState PitchEnv;
		float nLfoPhase;
		uint32_t nLfoFrames;  // vzorky od nástupu (zpoždění vibrata)
	};

	struct TChannel
	{
		uint8_t nProgram;
		uint8_t nBank;
		uint8_t nVolume;
		uint8_t nExpression;
		uint8_t nPan;
		uint8_t nModulation;
		bool bSustain;
		uint16_t nPitchBend;
		uint8_t nBendRange;
		uint16_t nRPN;
		int nFineTune;   // RPN 1, centy
		int nCoarseTune; // RPN 2, půltóny
	};

	void ResetChannels();
	void ResetControllers(TChannel& Channel);
	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue);
	void StartLayer(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity, bool bDrum, const TEcwLayer& Layer);
	TVoice* AllocateVoice();
	void ReleaseVoice(TVoice& Voice);
	void UpdatePan(TVoice& Voice);

	void EnterStage(TEnvState& Env, const TEcwEnvelope& Data, unsigned nStage, float nTimeScale);
	void AdvanceEnvelope(TEnvState& Env, const TEcwEnvelope& Data, float nTimeScale, uint32_t nFrames);
	uint32_t TimeToFrames(uint8_t nTime, float nTimeScale) const;

	void RenderVoice(TVoice& Voice, float* pOut, size_t nFrames);

	unsigned m_nSampleRate;
	float m_nRateRatio; // NativeSampleRate / výstup
	const CEcwBank* m_pBank;
	float m_nMasterVolume;
	uint32_t m_nAgeCounter;

	TChannel m_Channels[MIDIChannels];
	TVoice m_Voices[Voices];
};

#endif
