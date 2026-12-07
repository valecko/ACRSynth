//
// ringspart.h
//
// ACRSynth: thin wrapper around rings::Part for CPhysicalCore. Kept in its own
// translation unit: the Elements and Rings resource headers define the same
// LUT_* macros with different values and cannot be included together.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _ringspart_h
#define _ringspart_h

#include <cstddef>
#include <cstdint>

namespace rings
{
	class Part;
}

class CRingsPart
{
public:
	static constexpr size_t BlockFrames = 24; // rings::kMaxBlockSize
	static constexpr unsigned MaxPolyphony = 4;

	// Same order as rings::ResonatorModel
	enum TModel
	{
		Modal,
		SympatheticString,
		String,
		FMVoice,
		SympatheticStringQuantized,
		StringAndReverb,
	};

	CRingsPart();
	~CRingsPart();

	bool Initialize(unsigned nPolyphony);
	void SetModel(TModel Model);
	unsigned GetPolyphony() const;

	// Renders BlockFrames frames. bStrum plucks the next string at nNote (MIDI);
	// nFM = pitch offset in semitones; parameters 0..1.
	void Process(bool bStrum, float nNote, float nFM, int nChord, float nStructure, float nBrightness, float nDamping,
	             float nPosition, float* pOut, float* pAux);

private:
	rings::Part* m_pPart;
	uint16_t* m_pReverbBuffer;
};

#endif
