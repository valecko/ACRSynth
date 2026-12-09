//
// samplercore.h
//
// ACRSynth: engine Sampler – přehrávač načteného programu (TSamplerProgram):
// 32 hlasů jako Akai S3000, 8bodová okénková sinc interpolace podle čipu
// Akai L7A1045 (MAME src/devices/sound/l7a1045_l6028_dsp_a.cpp, BSD-3-Clause,
// R. Belmont, O. Galibert), obálky, filtr (Chamberlinův stavový filtr čipu,
// tři jednopólové stupně S1000), LFO, smyčky a velocity vrstvy.
// Bez Circle (host test tests/sampler).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _samplercore_h
#define _samplercore_h

#include <cstddef>
#include <cstdint>

#include "synth/sampler/samplerprogram.h"

class CSamplerCore
{
public:
	static constexpr unsigned MaxVoices = 32;

	explicit CSamplerCore(unsigned nSampleRate);

	// Program patří volajícímu; nastavení zastaví všechny hlasy (volat pod zámkem)
	void SetProgram(const TSamplerProgram* pProgram);
	const TSamplerProgram* GetProgram() const { return m_pProgram; }

	// 0 = omni, 1..16 = jen tento kanál
	void SetChannel(unsigned nChannel) { m_nChannel = nChannel; }

	// Note on/off, CC, pitch bend (program change řeší wrapper)
	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();
	void ResetControllers();

	// Stereo prokládaně, přepíše buffer
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetActiveVoices() const;

private:
	struct TEnvState
	{
		unsigned nStage;
		float nLevel;
		float nStart;    // úroveň na začátku úseku
		float nElapsed;  // s od začátku úseku (obálky s dobou úseku)
		bool bDone;
	};

	struct TVoice
	{
		bool bActive;
		bool bReleased;
		bool bSustained; // note off přišel při stisknutém pedálu
		uint8_t nNote, nVelocity, nChannel;
		uint32_t nAge;
		const TSamplerZone* pZone;
		const TSamplerSample* pSample;
		const TSamplerVoiceParams* pParams;

		uint64_t nPos;        // 32.32 vzorků
		uint64_t nLoopStart;  // 32.32
		uint64_t nLoopEnd;    // 32.32
		uint32_t nLoopLength; // celé vzorky (pro mapování odboček interpolace)
		bool bLooping;
		bool bWrapped;

		float nBaseSemis;   // výška bez modulací (půltóny proti původní)
		float nRateRatio;   // vzorkovací kmitočet vzorku / výstupu
		float nBaseGainDB;
		float nBasePan;
		float nBaseCutoffOct; // log2(Hz)
		float nTimeScale[3];  // attack, decay, release

		TEnvState Amp, Mod, Aux;
		float LfoPhase[2];
		float LfoRandom[2];
		float nLfoTime;      // s od stisku (zpoždění LFO)

		float nGainL, nGainR; // aktuální zisk (interpolace po blocích)
		float nFilter[6];     // stav filtru
	};

	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nChannel, uint8_t nCC, uint8_t nValue);
	void ReleaseVoice(TVoice& Voice);
	TVoice* AllocateVoice();
	void StartEnvelope(TEnvState& State, const TSamplerEnvelope& Envelope);
	void AdvanceEnvelope(TEnvState& State, const TSamplerEnvelope& Envelope, const TVoice& Voice, float nSeconds) const;
	static float EnvelopeGain(const TEnvState& State, const TSamplerEnvelope& Envelope);
	float LfoValue(TVoice& Voice, unsigned nLfo) const;
	void RenderVoice(TVoice& Voice, float* pOut, size_t nFrames);
	inline float Interpolate(const TVoice& Voice) const;

	const unsigned m_nSampleRate;
	const TSamplerProgram* m_pProgram;
	unsigned m_nChannel;
	TVoice m_Voices[MaxVoices];
	uint32_t m_nAgeCounter;
	uint32_t m_nRandom;
	float m_LfoPhase[2]; // společná fáze LFO (bez key sync)

	// Ovladače (omni: společné pro všechny kanály)
	float m_nBend;       // -1..1
	float m_nWheel;      // 0..1
	float m_nVolume;     // CC 7 0..1
	float m_nExpression; // CC 11 0..1
	float m_nPanOffset;  // CC 10 -1..1
	bool m_bSustain;     // CC 64
	float m_nCutoffOffset;   // CC 74 okt.
	float m_nResonanceOffset;// CC 71
	float m_nFilterEnvScale; // CC 79
	float m_nAttackScale, m_nDecayScale, m_nReleaseScale; // CC 73, 75, 72
	float m_nLfoRateScale;   // CC 76
	float m_nLfoDepthScale;  // CC 77
};

#endif
