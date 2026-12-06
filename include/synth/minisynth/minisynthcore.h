//
// minisynthcore.h
//
// ACRSynth: polyphonic virtual analog engine built from the synthesis modules of
// MiniSynth Pi by Rene Stange (https://github.com/rsta2/minisynth, GPLv3):
// CVoice (VCO/VCF/VCA with LFOs and envelopes), CPatch and CReverbModule are used
// unchanged. The voice manager is our own: MiniSynth spreads its voices over all
// four cores, while mt32-pi renders audio on a single core.
//
// Only Circle types, CString and the Properties addon are needed, so the same
// code runs in the host test (tests/minisynth) with small stand-in headers.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _minisynthcore_h
#define _minisynthcore_h

#include <cstddef>
#include <cstdint>

class CVoice;
class CPatch;
class CReverbModule;

class CMiniSynthCore
{
public:
	static constexpr unsigned SampleRate = 48000; // MiniSynth modules use a fixed rate
	static constexpr unsigned Patches = 48;
	static constexpr unsigned MaxVoices = 32;

	CMiniSynthCore();
	~CMiniSynthCore();

	// Allocates voices and loads patch0.txt..patch47.txt from pPatchDirectory
	// (missing files keep MiniSynth's default parameters). Returns number of patch files found.
	bool Initialize(unsigned nVoices, const char* pPatchDirectory, unsigned* pPatchesFound);

	void NoteOn(uint8_t nKey, uint8_t nVelocity);
	void NoteOff(uint8_t nKey);
	void ControlChange(uint8_t nController, uint8_t nValue);
	void ProgramChange(uint8_t nProgram);
	void AllNotesOff();

	// Interleaved stereo float output at SampleRate
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetPatchNumber() const { return m_nPatch; }
	const char* GetPatchName() const;

private:
	void ApplyPatch();

	CVoice** m_ppVoices;
	unsigned m_nVoices;
	uint32_t* m_pVoiceAge;
	uint8_t* m_pVoiceKey; // key held by each voice (255 = none)
	bool* m_pVoiceSustained;
	uint32_t m_nAgeCounter;

	CPatch* m_pPatch[Patches];
	unsigned m_nPatch;

	CReverbModule* m_pReverb;
	float m_nPatchVolume;
	bool m_bSustain;
};

#endif
