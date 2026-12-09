//
// sidcore.h
//
// ACRSynth: Commodore 64 SID (MOS 6581 / CSG 8580) as a MIDI synthesizer. The
// chip is emulated by reSIDfp (libresidfp 1.3.0 by Leandro Nini, Antti Lankila
// and Dag Lem, GPLv2+, src/synth/sid/residfp); this class is only the MIDI
// layer that writes the SID registers like a C64 music player: voice
// allocation, pitch bend, vibrato / PWM, filter, sustain and programs (C64
// style sounds: PWM lead, sync lead, ring modulation, drums, arpeggio).
//
// Portable C++ without Circle dependencies (tests/sid runs the same code).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _sidcore_h
#define _sidcore_h

#include <cstddef>
#include <cstdint>

namespace reSIDfp
{
	class SID;
}

class CSidCore
{
public:
	static constexpr unsigned Voices = 3;
	static constexpr unsigned Programs = 9;
	static constexpr double ClockHz = 985248.0; // PAL C64

	enum class TModel
	{
		MOS6581,
		CSG8580,
	};

	explicit CSidCore(unsigned nSampleRate);
	~CSidCore();

	// Vytvoří emulaci čipu (tabulky filtru 6581 a 8580 se počítají tady);
	// false = nedostatek paměti
	bool Start(TModel Model);

	void SetModel(TModel Model);
	TModel GetModel() const { return m_Model; }

	void SetPitchBendRange(uint8_t nSemitones) { m_nPitchBendRange = nSemitones; }

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();
	void SetProgram(unsigned nProgram);
	unsigned GetProgram() const { return m_nProgram; }
	static const char* GetProgramName(unsigned nProgram);

	// Interleaved stereo float output (the SID is mono)
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetActiveVoices() const;

	// Režim programu (veřejný kvůli tabulce presetů v sidcore.cpp)
	enum class TMode : uint8_t
	{
		Poly,  // 3 hlasy
		Sync,  // mono: hlas 1 synchronizovaný hlasem 3 (master = hraná nota)
		Ring,  // mono: trojúhelník hlasu 1 kruhově modulovaný hlasem 3
		Arp,   // mono: hlas 1 rychle střídá držené noty (akord jako v C64 hudbě)
		Drums, // bicí podle čísla noty (šum, pokles výšky), 3 hlasy
	};

	enum class TWheel : uint8_t
	{
		Vibrato,
		PWM,
	};

	// Program (zvuk); knoby přes CC mění jeho kopii m_Sound
	struct TSound
	{
		const char* Name;
		TMode Mode;
		uint8_t Wave;          // řídicí registr hlasu: 0x10 tri, 0x20 saw, 0x40 pulse, 0x80 noise
		uint8_t AD, SR;        // obálka
		uint16_t Pulse;        // šířka pulzu (12 bitů)
		uint16_t PWMDepth;     // amplituda PWM (12bitové jednotky)
		float PWMRate;         // Hz
		uint8_t Filter;        // 0 = bez filtru, jinak bity $D418: 0x10 LP, 0x20 BP, 0x40 HP
		uint16_t Cutoff;       // 11 bitů
		uint8_t Resonance;     // 0-15
		int16_t Sweep;         // posun cutoff při náběhu noty (klesá k 0), krát velocity
		float SweepTime;       // s
		uint16_t FilterLFO;    // amplituda LFO cutoff
		float FilterLFORate;   // Hz
		float VibratoDepth;    // půltóny (bez mod wheel)
		float VibratoRate;     // Hz
		float VibratoDelay;    // s
		TWheel Wheel;          // co ovládá mod wheel
		float Ratio;           // Sync: slave = nota × Ratio; Ring: modulátor = nota × Ratio
		float RatioEnd;        // Sync: Ratio se přelije na RatioEnd za RatioTime
		float RatioTime;       // s
		uint8_t ArpFrames;     // Arp: snímků 50 Hz na krok
	};

private:
	struct TVoice
	{
		int Note;              // -1 = volný
		uint8_t Velocity;
		uint8_t Control;       // řídicí registr bez bitu gate
		uint8_t Release;       // release (0-15) poslední noty
		bool Gate;
		bool Sustained;        // klávesa puštěná, drží pedál
		bool Ready;            // obálka doběhla, ADSR = 0000 (bez zpoždění náběhu)
		unsigned Age;          // pořadí přidělení
		unsigned ReleaseTicks; // řídicích tiků do konce release (odhad)
		unsigned RestartTicks; // tiků do Ready po nastavení ADSR 0000
		float Time;            // s od náběhu
		float LFOPhase;        // fáze PWM (každý hlas posunutý)
		uint16_t Freq;         // naposledy zapsané registry (zápis jen při změně)
		uint16_t PulseReg;
		// Bicí
		const void* pDrum;
		unsigned DrumStep;
		float DrumPitch;
	};

	void Write(unsigned nRegister, uint8_t nValue);
	void ApplySound();
	void UpdateFilterRegisters();

	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nController, uint8_t nValue);
	void SetSustain(bool bOn);

	unsigned AllocateVoice(uint8_t nNote);
	void GateOn(unsigned nVoice, uint8_t nNote, uint8_t nVelocity, uint8_t nControl, uint8_t nAD, uint8_t nSR);
	void GateOff(unsigned nVoice);
	void SetFrequency(unsigned nVoice, float nNote);
	void WriteControl(unsigned nVoice, uint8_t nControl);

	// Mono režimy (Sync, Ring, Arp): seznam držených not
	void HeldAdd(uint8_t nNote, uint8_t nVelocity);
	void HeldRemove(uint8_t nNote);
	void MonoUpdate();

	void ControlTick();
	void FrameTick();
	void DrumStep(unsigned nVoice);

	unsigned m_nSampleRate;
	reSIDfp::SID* m_pSid;
	TModel m_Model;

	unsigned m_nProgram;
	TSound m_Sound;

	TVoice m_Voices[Voices];
	unsigned m_nAge;

	// Držené klávesy (mono režimy)
	static constexpr unsigned MaxHeld = 16;
	struct THeld
	{
		uint8_t Note;
		uint8_t Velocity;
		bool KeyDown;
	};
	THeld m_Held[MaxHeld];
	unsigned m_nHeld;
	int m_nMonoNote;   // nota hlasu 1 v mono režimu (-1 = žádná)
	unsigned m_nArpStep;
	unsigned m_nArpCounter;

	// MIDI stav
	bool m_bSustain;
	int m_nPitchBend; // -8192..8191
	uint8_t m_nPitchBendRange;
	uint8_t m_nModWheel;
	float m_nVolume, m_nExpression;
	float m_nLFORateScale;

	// Filtr (společný pro čip)
	float m_nSweep;     // aktuální posun cutoff
	float m_nSweepStep; // za tik
	float m_nFilterLFOPhase;
	float m_nVibratoPhase;
	uint16_t m_nCutoffReg;
	uint8_t m_nResFiltReg, m_nModeVolReg;

	// Řídicí tik (200 Hz), snímek C64 (50 Hz) = každý 4. tik
	unsigned m_nTickSamples;
	unsigned m_nTickCountdown;
	unsigned m_nFrameCounter;

	// DC blocker výstupu (horní propust 5 Hz)
	float m_nDCCoef, m_nDCIn, m_nDCOut;

	static constexpr size_t BufferFrames = 256;
	int16_t m_Buffer[BufferFrames];
};

#endif
