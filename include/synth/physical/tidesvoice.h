//
// tidesvoice.h
//
// ACRSynth: one playable voice built from tides::PolySlopeGenerator (Mutable
// Instruments Tides 2, https://github.com/pichenettes/eurorack, MIT licence) for
// CPhysicalCore. Kept in its own translation unit: the Tides resource header
// defines LUT_* macros that clash with Elements / Rings / Warps.
//
// Two slope generators per voice, as two Tides patched together:
// - the oscillator: looping ramp, audio range, frequency from the MIDI note; its
//   4 outputs (output mode: gates / amplitude / slope-phase / frequency ratios)
//   are mixed to stereo,
// - the envelope (VCA): a second generator in AD (one-shot), AR or looping mode,
//   control range, run at 1/8 of the sample rate.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _tidesvoice_h
#define _tidesvoice_h

#include <cstddef>
#include <cstdint>

namespace tides
{
	class PolySlopeGenerator;
}

class CTidesVoice
{
public:
	static constexpr size_t BlockFrames = 32;
	static constexpr size_t EnvelopeDecimation = 8;

	static constexpr int OutputModes = 4; // tides::OutputMode: gates, amplitude, slope/phase, frequency
	enum TEnvelopeMode
	{
		EnvelopeAD,   // one-shot: note-on triggers attack + decay
		EnvelopeAR,   // gate: attack, hold while the key is down, release
		EnvelopeLoop, // looping (tremolo) while the key is down
		EnvelopeModes
	};

	struct TParameters
	{
		float Shape;      // 0..1 oscillator wave shape
		float Slope;      // 0..1 ramp / triangle / saw
		float Smoothness; // 0..0.5 low-pass, 0.5..1 wavefolder
		float Shift;      // 0..1 level / panning / phase / ratio set (by output mode)
		int OutputMode;   // 0..3
		int EnvelopeMode; // TEnvelopeMode
		float EnvelopeTime;  // seconds: AD / AR cycle, loop period
		float EnvelopeSlope; // 0..1 attack vs decay
		float EnvelopeShape; // 0..1 curve of the envelope
		float Width;      // 0..1 stereo spread of the 4 outputs
	};

	CTidesVoice();
	~CTidesVoice();

	bool Initialize(float nSampleRate);

	void NoteOn(float nVelocity);
	void NoteOff();
	void Kill();

	bool IsBusy() const { return m_bBusy; }
	bool IsGate() const { return m_bGate; }

	// Adds BlockFrames stereo frames at nFrequency (Hz) to pLeft / pRight
	void Process(const TParameters& Parameters, float nFrequency, float nGain, float* pLeft, float* pRight);

private:
	tides::PolySlopeGenerator* m_pOscillator;
	tides::PolySlopeGenerator* m_pEnvelope;
	void* m_pMemory;
	float m_nSampleRate;

	float m_nVelocity;
	float m_nEnvelopeLevel;  // last envelope value 0..1
	float m_nReleaseGain;    // fade after note-off in loop mode
	bool m_bGate;            // key held
	bool m_bEnvelopeGate;    // gate seen by the envelope (AR: held until the attack completes)
	bool m_bTrigger;         // note-on pending (rising edge)
	bool m_bPeakReached;
	bool m_bBusy;
	int m_nLastOutputMode;
	unsigned m_nBlocks;      // since note-on
};

#endif
