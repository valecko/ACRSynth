//
// plaitscore.h
//
// ACRSynth: polyphonic MIDI wrapper around Plaits, the macro-oscillator of
// Mutable Instruments (https://github.com/pichenettes/eurorack, MIT licence).
// Each voice is a complete plaits::Voice (24 synthesis models). The MIDI gate
// drives the TRIG input, velocity drives the LEVEL input (low-pass gate / accent),
// so sustained sounds and the percussive models both work.
//
// Portable C++ without Circle dependencies (tests/plaits runs the same code).
// Plaits and stmlib are compiled with -DTEST (portable C instead of Cortex-M
// assembly, factory FM banks instead of the module's flash user data).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _plaitscore_h
#define _plaitscore_h

#include <cstddef>
#include <cstdint>

namespace plaits
{
	class Voice;
}

class CPlaitsCore
{
public:
	static constexpr unsigned SampleRate = 48000; // Plaits DSP is built for 48 kHz
	static constexpr unsigned MaxVoices = 8;
	static constexpr unsigned Engines = 24;

	CPlaitsCore();
	~CPlaitsCore();

	bool Initialize(unsigned nVoices);

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();
	void SetEngine(unsigned nEngine);

	// Interleaved stereo float output at SampleRate
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetEngine() const { return m_nEngine; }
	static const char* GetEngineName(unsigned nEngine);
	unsigned GetActiveVoices() const;

	void SetPitchBendRange(uint8_t nSemitones) { m_nPitchBendRange = nSemitones; }

private:
	struct TVoiceState
	{
		plaits::Voice* pVoice;
		char* pBuffer;
		uint8_t Note;   // MIDI note held by the gate (255 = none)
		float Pitch;    // note of the last note-on (kept for the release tail)
		float Level;    // velocity 0..1
		bool Gate;
		bool Sustained;
		bool Retrigger; // send one block with the gate low first
		bool Busy;      // sounding (gate on or release tail)
		unsigned SilentBlocks;
		uint32_t Age;
	};

	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nController, uint8_t nValue);
	void RenderBlock();

	TVoiceState m_Voices[MaxVoices];
	unsigned m_nVoices;
	uint32_t m_nAgeCounter;

	unsigned m_nEngine;
	float m_nHarmonics, m_nTimbre, m_nMorph, m_nDecay, m_nLPGColour;
	float m_nPitchBend; // semitones
	uint8_t m_nPitchBendRange;
	float m_nVolume, m_nExpression;
	bool m_bSustain;

	// Block buffer (Plaits renders kBlockSize = 12 frames at a time)
	static constexpr size_t BlockFrames = 12;
	float m_Block[BlockFrames * 2];
	size_t m_nBlockOffset;
};

#endif
