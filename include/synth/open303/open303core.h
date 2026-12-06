//
// open303core.h
//
// ACRSynth: TB-303 style bass line engine based on Open303 by Robin Schmidt
// (https://github.com/RobinSchmidt/Open303, MIT licence). Monophonic: overlapping
// notes slide (legato), velocity >= 100 plays an accent. Portable C++ without
// Circle dependencies (tests/open303 runs the same code on the host).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _open303core_h
#define _open303core_h

#include <cstddef>
#include <cstdint>

namespace rosic
{
	class Open303;
}

class COpen303Core
{
public:
	struct TPreset
	{
		const char* Name;
		float Waveform;  // 0 = saw, 1 = square
		float Cutoff;    // Hz (314-2394 on the knob)
		float Resonance; // %
		float EnvMod;    // %
		float Decay;     // ms (200-2000 on the knob)
		float Accent;    // %
		int FilterMode;  // rosic::TeeBeeFilter mode
		float Level;     // dB, evens out loudness between presets
	};

	static const TPreset Presets[];
	static const unsigned PresetCount;

	COpen303Core(unsigned nSampleRate);
	~COpen303Core();

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();
	void SelectPreset(unsigned nPreset);

	// Interleaved stereo float output (mono engine, same on both channels)
	void Render(float* pOutBuffer, size_t nFrames);

	bool IsPlaying() const;
	unsigned GetPreset() const { return m_nPreset; }
	const char* GetPresetName() const { return Presets[m_nPreset].Name; }
	float GetCutoff() const;
	float GetResonance() const;

	void SetPitchBendRange(uint8_t nSemitones) { m_nPitchBendRange = nSemitones; }

private:
	void ControlChange(uint8_t nController, uint8_t nValue);

	rosic::Open303* m_pSynth;
	unsigned m_nPreset;
	uint8_t m_nPitchBendRange;
	float m_nVolume;     // CC 7
	float m_nExpression; // CC 11
	bool m_bSustain;
	uint8_t m_SustainedNotes[128];
	uint8_t m_HeldNotes[128]; // keys currently down (or held by sustain)
};

#endif
