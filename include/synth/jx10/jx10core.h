//
// jx10core.h
//
// ACRSynth: virtual analog polysynth after mda JX10 by Paul Kellett (Maxim
// Digital Audio, 1999-2000), from the GPLv3+ LV2 port mda-lv2 by David Robillard
// (https://gitlab.com/drobilla/mda-lv2). The DSP follows mdaJX10.cpp (two
// sinc-loop oscillators per voice, noise, resonant state-variable filter with its
// own envelope, amplitude envelope, LFO, glide and mono / legato modes) with its
// 52 original programs; the LV2 / VST layer is replaced by plain MIDI.
// Additions: configurable polyphony (up to 16) and pitch bend range, expression,
// more CC, flush-to-zero.
//
// Portable C++ without Circle dependencies (tests/jx10 runs the same code).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _jx10core_h
#define _jx10core_h

#include <cstddef>
#include <cstdint>

class CJX10Core
{
public:
	static constexpr unsigned MaxVoices = 16;
	static constexpr unsigned Programs = 52;
	static constexpr unsigned Parameters = 24;

	enum TParameter
	{
		OscMix,
		OscTune,
		OscFine,
		GlideMode,
		GlideRate,
		GlideBend,
		FilterFreq,
		FilterReso,
		FilterEnv,
		FilterLFO,
		FilterVel,
		FilterAttack,
		FilterDecay,
		FilterSustain,
		FilterRelease,
		EnvAttack,
		EnvDecay,
		EnvSustain,
		EnvRelease,
		LFORate,
		Vibrato, // < 0.5 PWM, > 0.5 vibrato
		Noise,
		Octave,
		Tuning,
	};

	explicit CJX10Core(unsigned nSampleRate);

	void SetPolyphony(unsigned nVoices);
	void SetPitchBendRange(uint8_t nSemitones);

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();
	void SetProgram(unsigned nProgram);

	// Interleaved stereo float output (the synth is mono) at the sample rate
	// given to the constructor
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetProgram() const { return m_nProgram; }
	static const char* GetProgramName(unsigned nProgram);
	unsigned GetActiveVoices() const;

private:
	struct TVoice
	{
		float Period;
		float P, PMax, DP, Sin0, Sin1, SinX, DC; // oscillator 1 (sinc loop)
		float Detune;
		float P2, PMax2, DP2, Sin02, Sin12, SinX2, DC2; // oscillator 2
		float FC, FF, F0, F1, F2; // filter cutoff root / cutoff / state
		float Saw;
		float Env, EnvD, EnvL;
		float FEnv, FEnvD, FEnvL;
		float Lev, Lev2;
		float Target;
		int32_t Note;
	};

	void Update();
	void NoteOn(int32_t nNote, int32_t nVelocity);
	void ControlChange(uint8_t nController, uint8_t nValue);
	void SetParameter(TParameter Parameter, float nValue);
	void SetPitchBend(int nValue);

	float m_nSampleRate;

	unsigned m_nProgram;
	float m_Parameters[Parameters];

	TVoice m_Voices[MaxVoices];
	int32_t m_nVoices;
	int32_t m_nActiveVoices;
	int32_t m_nSustain;

	// Values derived from the parameters (mdaJX10::update)
	float m_nSemi, m_nCent;
	float m_nTune, m_nDetune;
	float m_nFiltF, m_nFZip, m_nFiltQ, m_nFiltLFO, m_nFiltEnv, m_nFiltVel, m_nFiltWhl;
	float m_nOscMix, m_nNoiseMix;
	float m_nAtt, m_nDec, m_nSus, m_nRel, m_nFAtt, m_nFDec, m_nFSus, m_nFRel;
	float m_nLFO, m_nDLFO, m_nModWhl, m_nPress, m_nPBend, m_nIPBend, m_nRezWhl;
	float m_nVolume, m_nVolTrim;
	float m_nVibrato, m_nPWMDep, m_nLFOHz, m_nGlide, m_nGlideDisp;
	int32_t m_nK, m_nLastNote, m_nVelOff, m_nMode;
	uint32_t m_nNoise;

	// ACRSynth additions
	float m_nOutVolume, m_nExpression;
	int m_nPitchBendValue;
	uint8_t m_nPitchBendRange;
};

#endif
