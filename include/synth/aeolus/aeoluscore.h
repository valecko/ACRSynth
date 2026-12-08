//
// aeoluscore.h
//
// ACRSynth: Aeolus engine core, a synthesised pipe organ after Aeolus by Fons
// Adriaensen (https://kokkinizita.linuxaudio.org/linuxaudio/aeolus/, GPLv3+).
// One manual and a pedal with 18 stops taken from the Aeolus "stops" data
// (GPLv2+, embedded, see aeolusstops.cpp), registrations selected by program
// change, stops switched by CC, swell, tremulant, coupler and the Aeolus room
// simulation (spatial section and reverb).
//
// The Aeolus sources are used unchanged (addsynth, rankwave, division, asection,
// reverb, rngen, scales, exp2ap from external/aeolus/source). The parts with
// threads, JACK / ALSA, X11 and file access (model, audio, slave, the user
// interfaces) are replaced by this class: the stop files are read from memory
// and the pipe waves are generated once in Initialize() (no *.ae1 cache).
//
// The Aeolus headers define macros (PERIOD, NKEYBD, WR2...), so they are only
// included by aeoluscore.cpp, never by this header.
//
// Portable C++ without Circle dependencies (tests/aeolus runs the same code).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _aeoluscore_h
#define _aeoluscore_h

#include <cstddef>
#include <cstdint>

class Asection;
class Division;
class Rankwave;
class Reverb;

class CAeolusCore
{
public:
	static constexpr unsigned Stops = 18;
	static constexpr unsigned ManualStops = 14; // stops 0..13 manual, 14..17 pedal
	static constexpr unsigned Registrations = 11;
	static constexpr unsigned Temperaments = 11;
	static constexpr unsigned DefaultTemperament = 5; // Equally Tempered
	static constexpr uint8_t FirstStopCC = 102;     // CC 102..119 = stops 1..18

	// MIDI note range of the keyboards (Aeolus: C2..C7, pedal C2..G4)
	static constexpr int LowestNote = 36;
	static constexpr int HighestNote = 96;
	static constexpr int HighestPedalNote = 67;

	enum class TKeyboard
	{
		Manual,
		Pedal,
	};

	explicit CAeolusCore(unsigned nSampleRate);
	~CAeolusCore();

	// Generates the pipe waves of all stops (slow: seconds on the Pi 3)
	bool Initialize(unsigned nTemperament);

	// MIDI channel voice message for one keyboard (the caller routes channels)
	void ShortMessage(uint32_t nMessage, TKeyboard Keyboard);
	void AllNotesOff();

	void SetRegistration(unsigned nRegistration);
	void SetStop(unsigned nStop, bool bOn);

	unsigned GetRegistration() const { return m_nRegistration; }
	static const char* GetRegistrationName(unsigned nRegistration);
	static const char* GetStopName(unsigned nStop);
	static const char* GetTemperamentName(unsigned nTemperament);
	bool GetStop(unsigned nStop) const { return m_bStops[nStop]; }
	unsigned GetActiveStops() const;
	// Pipes started by held keys (keys x stops, couplers included)
	unsigned GetActivePipes() const;
	// Any pipe still sounding (attack, sustain or release), reverb tail excluded
	bool IsSounding() const { return m_bSounding; }
	bool GetTremulant() const { return m_bTremulant; }

	// Interleaved stereo float output at the sample rate given to the constructor
	void Render(float* pOutBuffer, size_t nFrames);

private:
	static constexpr unsigned Period = 64; // Aeolus PERIOD
	static constexpr unsigned Keys = HighestNote - LowestNote + 1;

	void ControlChange(uint8_t nController, uint8_t nValue);
	void KeyOn(int nKey, TKeyboard Keyboard);
	void KeyOff(int nKey, TKeyboard Keyboard);
	void UpdateKey(int nKey);
	void UpdateAllKeys();
	void SetCoupler(bool bOn);
	void SetTremulant(bool bOn);
	void SetSwell(uint8_t nValue);
	void SetReverb(uint8_t nValue);
	void ProcessPeriod();

	float m_nSampleRate;

	Rankwave* m_pRanks[Stops];
	Division* m_pDivisions[2];
	Asection* m_pSections[2];
	Reverb* m_pReverb;

	bool m_bStops[Stops];
	unsigned m_nRegistration;
	bool m_bCoupler;
	bool m_bTremulant;
	bool m_bSustain;

	// Aeolus key map: bit 0 manual, bit 1 pedal (held or sustained)
	uint16_t m_Keys[Keys];
	uint8_t m_Held[Keys];
	uint8_t m_Sustained[Keys];

	float m_nVolume;     // CC 7
	float m_nRegGain;    // level of the current registration
	float m_nOutputGain; // smoothed m_nVolume * m_nRegGain

	float m_Block[Period * 2];
	unsigned m_nBlockPos;
	bool m_bSounding;
};

#endif
