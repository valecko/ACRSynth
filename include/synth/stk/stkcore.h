//
// stkcore.h
//
// ACRSynth: STK engine core. A set of instruments from the Synthesis ToolKit in
// C++ (STK, Perry R. Cook and Gary P. Scavone, https://github.com/thestk/stk,
// MIT-like licence) selected by program change; polyphony from several
// instances of the current instrument with an own voice allocator.
//
// STK sources are used unchanged except two files replaced by ACRSynth:
//   src/synth/stk/stkbase.cpp      instead of STK src/Stk.cpp (no exceptions)
//   src/synth/stk/stkfileread.cpp  instead of STK src/FileRead.cpp (rawwaves
//                                  embedded in the program, see stkrawwaves.cpp)
//
// Portable C++ without Circle dependencies (tests/stk runs the same code).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _stkcore_h
#define _stkcore_h

#include <cstddef>
#include <cstdint>

namespace stk
{
	class Instrmnt;
}

class CStkCore
{
public:
	static constexpr unsigned MaxVoices = 16;

	explicit CStkCore(unsigned nSampleRate);
	~CStkCore();

	// Creates the voices of the current instrument; false on an STK error
	bool SetPolyphony(unsigned nVoices);
	void SetPitchBendRange(uint8_t nSemitones) { m_nPitchBendRange = nSemitones; }

	void ShortMessage(uint32_t nMessage);
	// Cuts all sound immediately (voices are created again)
	void AllSoundOff();
	bool SetProgram(unsigned nProgram);

	// Interleaved stereo float output (the same mono signal on both channels)
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetProgram() const { return m_nProgram; }
	static unsigned GetProgramCount();
	static const char* GetProgramName(unsigned nProgram);
	// Does the instrument have a stable pitch (used by the host test)
	static bool IsHarmonic(unsigned nProgram);
	unsigned GetActiveVoices() const;

	// Number of errors reported by STK (Stk::handleError) since start
	static unsigned GetErrorCount();

private:
	struct TVoice
	{
		stk::Instrmnt* pInstrument;
		int Note;        // -1 = free
		bool Gate;       // key held
		bool Sustained;  // released while the sustain pedal was down
		unsigned SilentBlocks;
		uint32_t Age;
		float BaseFrequency;
		float Fade; // release fade-out gain (TProgram::ReleaseTime)
	};

	bool CreateVoices();
	void DeleteVoices();
	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ReleaseVoice(TVoice& Voice);
	float PlayFrequency(float nFrequency) const;
	void ControlChange(uint8_t nController, uint8_t nValue);
	void SendControl(int nSTKNumber, uint8_t nValue, bool bOnlyGated);
	void UpdatePitchBend();

	unsigned m_nSampleRate;
	unsigned m_nProgram;
	unsigned m_nVoices;
	TVoice m_Voices[MaxVoices];
	uint32_t m_nAgeCounter;

	bool m_bSustain;
	float m_nVolume, m_nExpression; // CC 7, CC 11 (0..1)
	float m_nGain;                  // smoothed output gain
	float m_nPitchBend;             // -1..1
	uint8_t m_nPitchBendRange;

	// Last value of each mapped controller (-1 = not received), applied again to
	// new voices after a program change. Indexes: see ControllerMap in stkcore.cpp.
	int m_ControllerValues[5];
};

#endif
