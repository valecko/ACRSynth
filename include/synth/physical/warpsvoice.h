//
// warpsvoice.h
//
// ACRSynth: one playable voice built around warps::Modulator (Mutable
// Instruments Warps meta-modulator, https://github.com/pichenettes/eurorack, MIT
// licence) for CPhysicalCore. Kept in its own translation unit: the Warps
// resource header defines LUT_* macros that clash with Elements / Rings / Tides.
//
// The module processes two audio inputs. Here they come from two oscillators
// of the voice: the carrier (Warps' internal oscillator tuned to the note, or an
// own oscillator fed into input 1) and the modulator (own oscillator or noise,
// transposed against the note) into input 2. An ADSR envelope works as the VCA.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _warpsvoice_h
#define _warpsvoice_h

#include <cstddef>
#include <cstdint>

namespace warps
{
	class Modulator;
}

class CWarpsVoice
{
public:
	// Multiple of 12 (Warps' vocoder decimates by 3 and 4), <= warps::kMaxBlockSize
	static constexpr size_t BlockFrames = 48;

	enum TWave
	{
		WaveSine,
		WaveTriangle,
		WaveSaw,
		WaveSquare,
		WaveNoise,
		WaveCount
	};

	// Carrier: 0 = own oscillator (saw) into input 1, 1-3 = Warps' internal
	// oscillator (cross-modulation: sine / triangle / saw; vocoder: saw / pulse / noise)
	static constexpr int CarrierShapes = 4;

	struct TParameters
	{
		float Algorithm;   // 0..1: xfade, fold, analog ring, digital ring, xor, comparator, vocoder
		float Timbre;      // 0..1: algorithm parameter (vocoder: formant shift)
		float Level1;      // 0..1: own carrier drive / FM depth of the internal carrier
		float Level2;      // 0..1: modulator drive
		int CarrierShape;  // 0..3, see above
		int ModulatorWave; // TWave
		float ModulatorTranspose; // semitones (with detune)
		float Attack, Decay, Sustain, Release; // seconds, sustain 0..1
	};

	CWarpsVoice();
	~CWarpsVoice();

	bool Initialize(float nSampleRate);

	void NoteOn(float nVelocity);
	void NoteOff();
	void Kill();

	bool IsBusy() const { return m_bBusy; }
	bool IsGate() const { return m_bGate; }

	// Adds BlockFrames frames of the voice (mono) at MIDI pitch nNote to pOut
	void Process(const TParameters& Parameters, float nNote, float nGain, float* pOut);

private:
	float RenderWave(int nWave, float nIncrement, float& nPhase, float& nNext);
	void ResetModulator(int nCarrierShape);

	warps::Modulator* m_pModulator;
	void* m_pModulatorMemory;
	float m_nSampleRate;
	float m_nNoteOffset; // semitones: Warps tables are computed for 96 kHz
	int m_nCarrierShape; // carrier shape the modulator state belongs to

	// Own oscillators: carrier (input 1) and modulator (input 2); polyBLEP with one
	// sample of delay (nNext = correction for the next sample)
	float m_nCarrierPhase, m_nCarrierNext;
	float m_nModulatorPhase, m_nModulatorNext;
	float m_nNoiseLP;

	// ADSR
	enum class TStage { Idle, Attack, Decay, Sustain, Release };
	TStage m_Stage;
	float m_nEnvelope;
	float m_nVelocity;
	bool m_bGate;
	bool m_bBusy;
};

#endif
