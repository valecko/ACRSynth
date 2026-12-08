//
// pianocore.h
//
// ACRSynth: acoustic piano after mda Piano by Paul Kellett (Maxim Digital
// Audio, 1999-2000), from the GPLv3+ LV2 port mda-lv2 by David Robillard
// (https://gitlab.com/drobilla/mda-lv2). The DSP follows mdaPiano.cpp (15
// keygroups, velocity to hardness / muffling, decay / release envelopes, stretch
// and random tuning, comb stereo simulator); the LV2 / VST layer is replaced by
// plain MIDI.
// Additions: polyphony up to 64, damper / sostenuto / soft pedals with proper
// key state (a key struck again under the pedal fades its previous voice),
// pitch bend, master tuning, expression, more CC, two extra programs.
//
// The sample data (mdaPianoData.h, 586 348 x 16 bit, played at 22 050 Hz at the
// root key) comes unchanged from mda-lv2; it is only included by pianocore.cpp.
//
// Portable C++ without Circle dependencies (tests/piano runs the same code).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _pianocore_h
#define _pianocore_h

#include <cstddef>
#include <cstdint>

class CPianoCore
{
public:
	static constexpr unsigned MaxVoices = 64;
	static constexpr unsigned DefaultVoices = 32;
	static constexpr unsigned Programs = 10;
	static constexpr unsigned Parameters = 12;

	enum TParameter
	{
		EnvelopeDecay,
		EnvelopeRelease,
		Hardness,
		VelocityToHardness,
		Muffle, // 1 = open (bright), 0 = muffled
		VelocityToMuffle,
		VelocityCurve,
		StereoWidth,
		Polyphony, // ignored: the voice count comes from mt32-pi.cfg
		FineTuning,
		RandomTuning,
		StretchTuning,
	};

	explicit CPianoCore(unsigned nSampleRate);

	void SetPolyphony(unsigned nVoices);
	unsigned GetPolyphony() const { return static_cast<unsigned>(m_nPoly); }
	void SetPitchBendRange(uint8_t nSemitones) { m_nPitchBendRange = nSemitones; }

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();
	void SetProgram(unsigned nProgram);

	// Interleaved stereo float output at the sample rate given to the constructor
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetProgram() const { return m_nProgram; }
	static const char* GetProgramName(unsigned nProgram);
	unsigned GetActiveVoices() const { return static_cast<unsigned>(m_nActiveVoices); }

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
		float F0, F1, FF; // first-order low pass (muffle)
		float OutL, OutR;
		int32_t Note;
		bool bKeyDown;   // the key that started the voice is still held
		bool bSostenuto; // held by the sostenuto pedal
		bool bReleased;  // damper down (release envelope running)
	};

	struct TKeyGroup
	{
		int32_t Root, High, Pos, End, Loop;
	};

	void Update();
	void NoteOn(int32_t nNote, int32_t nVelocity);
	void NoteOff(int32_t nNote);
	void Release(TVoice& Voice);
	void ReleaseUnheld();
	void ControlChange(uint8_t nController, uint8_t nValue);
	void SetParameter(TParameter Parameter, float nValue);

	float m_nSampleRate, m_nInvSampleRate;

	unsigned m_nProgram;
	float m_Parameters[Parameters];

	TKeyGroup m_KeyGroups[15];
	TVoice m_Voices[MaxVoices];
	int32_t m_nActiveVoices, m_nPoly;
	bool m_bSustain, m_bSostenuto;

	// Comb filter stereo simulator
	float m_Comb[256];
	int32_t m_nCombPos, m_nCombMask;

	// Values derived from the parameters (mdaPiano::update)
	int32_t m_nSize;
	float m_nSizeVel, m_nMuffVel, m_nVelSens;
	float m_nFine, m_nRandom, m_nStretch;
	float m_nCombDepth, m_nTrim, m_nWidth;

	float m_nMuff; // soft pedal (160 = up)
	float m_nVolume, m_nExpression;
	float m_nPitchBend; // semitones
	float m_nMasterTune; // semitones
	uint8_t m_nPitchBendRange;
};

#endif
