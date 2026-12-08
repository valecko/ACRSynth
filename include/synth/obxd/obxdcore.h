//
// obxdcore.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Oberheim OB-X / OB-Xa polysynth engine on the OB-Xd 2.10 DSP
// (Filatov Vadim "2DaT", discoDSP, GPLv3), with programs converted from the
// OB-Xf factory patches (Surge Synth Team, CC0).
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// mt32-pi is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
// FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
// details.
//
// You should have received a copy of the GNU General Public License along with
// mt32-pi. If not, see <http://www.gnu.org/licenses/>.
//

#ifndef _obxdcore_h
#define _obxdcore_h

#include <cstddef>
#include <cstdint>

// OB-Xd engine (Source/Engine/SynthEngine.h); only obxdcore.cpp sees its headers
class SynthEngine;

// Portable OB-Xd core (no Circle dependencies, also used by tests/obxd and win/)
class CObxdCore
{
public:
	static constexpr unsigned MaxVoices = 8;
	static constexpr unsigned Programs = 64;
	static constexpr unsigned Parameters = 80; // OB-Xd ObxdParameters (ParamsEnum.h)

	struct TProgram
	{
		const char* pName;
		uint8_t nVoices; // voices of the original patch (1 = mono)
		float nLevel;    // output trim: chord peaks alike (measured by tests/obxd)
		float Values[Parameters];
	};

	explicit CObxdCore(unsigned nSampleRate);
	~CObxdCore();

	CObxdCore(const CObxdCore&) = delete;
	CObxdCore& operator=(const CObxdCore&) = delete;

	void SetPolyphony(unsigned nVoices);
	void SetPitchBendRange(uint8_t nSemitones);

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();
	void AllSoundOff();
	void SetProgram(unsigned nProgram);

	// Interleaved stereo float output at the sample rate given to the constructor
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetProgram() const { return m_nProgram; }
	static const char* GetProgramName(unsigned nProgram);
	static const TProgram& GetProgramData(unsigned nProgram) { return ProgramTable[nProgram % Programs]; }
	unsigned GetVoices() const { return m_nVoices; }
	// Keys held or sustained (sounding voices up to the polyphony)
	unsigned GetActiveVoices() const;

private:
	void SetParameter(unsigned nIndex, float nValue);
	void ApplyVoiceCount();
	void ControlChange(uint8_t nController, uint8_t nValue);
	void SetPitchBend(int nValue);

	static const TProgram ProgramTable[Programs];

	SynthEngine* m_pEngine;

	unsigned m_nProgram;
	unsigned m_nPolyphony; // from mt32-pi.cfg
	unsigned m_nVoices;    // in use: min(polyphony, voices of the program)
	float m_Values[Parameters];

	uint8_t m_nPitchBendRange;
	int m_nPitchBendValue;
	float m_nOutVolume, m_nExpression;
	float m_nGain; // smoothed m_nOutVolume * m_nExpression
	bool m_bSustain;
	bool m_KeyDown[128];
	bool m_KeySustained[128];
};

#endif
