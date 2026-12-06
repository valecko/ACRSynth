//
// amycore.h
//
// ACRSynth: engine core around AMY (https://github.com/shorepine/amy, MIT).
// AMY runs its own multitimbral setup: Juno-6 patches on MIDI channel 1, DX7
// patches on channel 2 and GM drums on channel 10; program change selects the
// patch. AMY renders at its fixed rate (44.1 kHz); this core resamples to the
// output rate with linear interpolation. Portable C++ (tests/amy).
//
// AMY uses global state, so only one CAmyCore may exist at a time.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _amycore_h
#define _amycore_h

#include <cstddef>
#include <cstdint>

class CAmyCore
{
public:
	CAmyCore(unsigned nOutputSampleRate);
	~CAmyCore();

	bool Initialize(unsigned nJunoVoices, unsigned nDX7Voices);

	void ShortMessage(uint32_t nMessage);
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();

	// Interleaved stereo float output at the output sample rate
	void Render(float* pOutBuffer, size_t nFrames);

	uint8_t GetProgram(uint8_t nChannel) const { return m_Programs[nChannel & 15]; }

private:
	void NextSample();

	bool m_bStarted;
	double m_nStep;
	double m_nPhase;
	float m_Prev[2];
	float m_Next[2];

	const int16_t* m_pBlock;
	size_t m_nBlockFrames;
	size_t m_nBlockPos;

	uint8_t m_Programs[16];
};

#endif
