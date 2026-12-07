//
// physicalcore.h
//
// ACRSynth: physical modelling engine built from two modules by Mutable
// Instruments (https://github.com/pichenettes/eurorack, MIT licence):
// - Elements: exciters (bow, blow + tube, strike) into a modal / string resonator.
//   Monophonic on the module; here one elements::Voice per MIDI note with a
//   shared reverb. Its DSP runs at 32 kHz and is resampled to 48 kHz.
// - Rings: modal / sympathetic string / inharmonic string / FM resonator with its
//   own polyphony (1-4 strings, each note-on "strums" the next one), 48 kHz.
// Models 1-6 are Elements presets, 7-12 the Rings resonator models.
//
// Portable C++ without Circle dependencies (tests/physical runs the same code).
// The eurorack sources are compiled with -DTEST, as for Plaits.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _physicalcore_h
#define _physicalcore_h

#include <cstddef>
#include <cstdint>

namespace elements
{
	class Voice;
	class Reverb;
	struct Patch;
}

class CRingsPart;

class CPhysicalCore
{
public:
	static constexpr unsigned SampleRate = 48000;
	static constexpr unsigned MaxElementsVoices = 8;
	static constexpr unsigned MaxRingsPolyphony = 4;
	static constexpr unsigned Models = 12;
	static constexpr unsigned FirstRingsModel = 6;

	CPhysicalCore();
	~CPhysicalCore();

	bool Initialize(unsigned nElementsVoices, unsigned nRingsPolyphony);

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();
	void SetModel(unsigned nModel);

	// Interleaved stereo float output at SampleRate
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetModel() const { return m_nModel; }
	static const char* GetModelName(unsigned nModel);
	unsigned GetActiveVoices() const;

	void SetPitchBendRange(uint8_t nSemitones) { m_nPitchBendRange = nSemitones; }

private:
	// Sound parameters 0..1, set from the model preset and overridden by CC
	struct TParameters
	{
		float Geometry;   // Elements geometry / Rings structure  (CC 71)
		float Brightness; // (CC 74)
		float Damping;    // (CC 72)
		float Position;   // (CC 70)
		float Timbre;     // Elements exciter timbre               (CC 73)
		float Space;      // Elements stereo width + reverb        (CC 91)
	};

	struct TElementsVoice
	{
		elements::Voice* pVoice;
		uint8_t Note; // MIDI note held by the gate (255 = none)
		float Pitch;
		float Strength;
		bool Gate;
		bool Sustained;
		bool Retrigger;
		bool Busy;
		unsigned SilentBlocks;
		uint32_t Age;
	};

	bool IsRingsModel() const { return m_nModel >= FirstRingsModel; }

	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nController, uint8_t nValue);
	void ReleaseSustained();

	float GetModulation(size_t nFrames);

	void RenderElementsBlock(float* pLeft, float* pRight);
	void RenderRingsBlock();
	void RenderElements48k(float* pOutBuffer, size_t nFrames);

	unsigned m_nModel;
	TParameters m_Parameters;

	float m_nPitchBend; // semitones
	uint8_t m_nPitchBendRange;
	float m_nVibratoDepth; // semitones (mod wheel)
	float m_nVibratoPhase;
	float m_nExciterLevel; // breath controller (CC 2), 1 = preset level
	float m_nVolume, m_nExpression;
	bool m_bSustain;

	// Elements
	elements::Patch* m_pElementsPatch;
	elements::Reverb* m_pElementsReverb;
	uint16_t* m_pElementsReverbBuffer;
	TElementsVoice m_ElementsVoices[MaxElementsVoices];
	unsigned m_nElementsVoices;
	uint32_t m_nAgeCounter;

	// 32 kHz -> 48 kHz (cubic Hermite); history of the last 4 input frames
	static constexpr size_t ElementsBlockFrames = 16;
	float m_ElementsIn[ElementsBlockFrames * 2];
	size_t m_nElementsInOffset;
	float m_History[4][2];
	float m_nResamplePhase; // 0..1 between history[1] and history[2]

	// Rings
	CRingsPart* m_pRingsPart;
	static constexpr size_t RingsBlockFrames = 24;
	float m_RingsOut[RingsBlockFrames * 2];
	size_t m_nRingsOffset;
	uint8_t m_PendingNotes[16]; // note-ons waiting for their strum (one per block)
	unsigned m_nPendingNotes;
	uint8_t m_nRingsNote;
	unsigned m_nRingsSilentBlocks;
};

#endif
