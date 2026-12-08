//
// epianocore.h
//
// ACRSynth: electric piano (Fender Rhodes samples) after mda ePiano by Paul
// Kellett (Maxim Digital Audio, 1999-2000), from the GPLv3+ LV2 port mda-lv2 by
// David Robillard (https://gitlab.com/drobilla/mda-lv2). The DSP follows
// mdaEPiano.cpp (keygroups, velocity layers, envelopes, treble boost, tremolo /
// autopan LFO, overdrive); the LV2 / VST layer is replaced by plain MIDI.
// Additions: pitch bend, expression, more CC, three extra programs.
//
// The sample data (mdaEPianoData.h, 422 414 x 16 bit at 32 kHz) comes unchanged
// from mda-lv2; it is only included by epianocore.cpp.
//
// Portable C++ without Circle dependencies (tests/epiano runs the same code).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _epianocore_h
#define _epianocore_h

#include <cstddef>
#include <cstdint>

class CEPianoCore
{
public:
	static constexpr unsigned MaxVoices = 32;
	static constexpr unsigned Programs = 8;
	static constexpr unsigned Parameters = 12;

	enum TParameter
	{
		EnvelopeDecay,
		EnvelopeRelease,
		Hardness,
		TrebleBoost,
		Modulation, // < 0.5 autopan, > 0.5 tremolo
		LFORate,
		VelocitySense,
		StereoWidth,
		Polyphony,
		FineTuning,
		RandomTuning,
		Overdrive,
	};

	explicit CEPianoCore(unsigned nSampleRate);

	void SetPolyphony(unsigned nVoices);
	void SetPitchBendRange(uint8_t nSemitones) { m_nPitchBendRange = nSemitones; }

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();
	void SetProgram(unsigned nProgram);

	// Interleaved stereo float output at the sample rate given to the constructor
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetProgram() const { return m_nProgram; }
	static const char* GetProgramName(unsigned nProgram);
	unsigned GetActiveVoices() const { return m_nActiveVoices; }

private:
	struct TVoice
	{
		float Delta; // playback increment at 0 pitch bend (16.16 fixed point as float)
		int32_t Frac;
		int32_t Pos;
		int32_t End;
		int32_t Loop;
		float Env;
		float Dec;
		float OutL, OutR;
		int32_t Note;
	};

	struct TKeyGroup
	{
		int32_t Root, High, Pos, End, Loop;
	};

	void Update();
	void NoteOn(int32_t nNote, int32_t nVelocity);
	void ControlChange(uint8_t nController, uint8_t nValue);
	void SetParameter(TParameter Parameter, float nValue);

	float m_nSampleRate, m_nInvSampleRate;

	unsigned m_nProgram;
	float m_Parameters[Parameters];

	TKeyGroup m_KeyGroups[34];
	TVoice m_Voices[MaxVoices];
	int32_t m_nActiveVoices, m_nPoly, m_nMaxPoly;
	bool m_bSustain;

	// Values derived from the parameters (mdaEPiano::update)
	int32_t m_nSize;
	float m_nWidth;
	float m_nLFO0, m_nLFO1, m_nLFODelta, m_nLMod, m_nRMod;
	float m_nTreble, m_nTrebleFreq, m_nTrebleL, m_nTrebleR;
	float m_nFine, m_nRandom, m_nOverdrive;
	float m_nVelSens, m_nVolume, m_nExpression;

	float m_nPitchBend; // semitones
	uint8_t m_nPitchBendRange;
};

#endif
