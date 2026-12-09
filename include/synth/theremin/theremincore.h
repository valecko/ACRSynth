//
// theremincore.h
//
// ACRSynth: monophonic theremin played from a MIDI keyboard. Own DSP (no ROM,
// no third-party code): a self-modulated sine oscillator that imitates the
// waveform of a heterodyne theremin (difference of two RF oscillators, one of
// them slightly distorted), always-on glide in the log-frequency domain,
// last-note priority with legato, delayed vibrato, formant filter, breath noise
// and pitch drift, and a light stereo echo.
//
// Models (variants): RCA (clean, almost sine), Etherwave (brighter, driven
// waveshaper) and Sci-Fi (detuned heterodyne beat). Presets (programs) select
// a model and the values of the knobs.
//
// Portable C++ without Circle dependencies (tests/theremin runs the same code).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _theremincore_h
#define _theremincore_h

#include <cstddef>
#include <cstdint>

class CThereminCore
{
public:
	static constexpr unsigned Models = 3;
	static constexpr unsigned Programs = 12;

	// Nativní CC enginu (README_ACRSynth.md, sekce Theremin)
	enum TControl : uint8_t
	{
		CCVibratoExtra = 1,   // mod wheel: přidá hloubku vibrata
		CCVolumeAntenna = 2,  // plynulá hlasitost (výchozí 127)
		CCGlide = 5,          // čas glissanda
		CCVolume = 7,
		CCExpression = 11,
		CCPitchAntenna = 16,  // jemná výška ±1 oktáva (64 = střed), LSB = CC 48
		CCNoise = 17,         // šum dechu a nestabilita výšky
		CCEchoTime = 18,
		CCEchoFeedback = 19,
		CCSustain = 64,
		CCWaveform = 70,      // tvar vlny: téměř sinus -> ostřejší
		CCResonance = 71,     // síla formantu
		CCFormant = 74,       // kmitočet formantu
		CCVibratoRate = 76,
		CCVibratoDepth = 77,
		CCVibratoDelay = 78,
		CCEchoMix = 91,
	};

	explicit CThereminCore(unsigned nSampleRate);
	~CThereminCore();

	// false = nedostatek paměti (linka echa)
	bool IsValid() const { return m_pEcho != nullptr; }

	void SetPitchBendRange(uint8_t nSemitones) { m_nBendRange = nSemitones; }

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();
	void ResetControllers();

	// Program = preset (model + hodnoty knobů); model lze pak změnit zvlášť
	void SetProgram(unsigned nProgram);
	void SetModel(unsigned nModel);

	// Interleaved stereo float output at the sample rate given to the constructor
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetProgram() const { return m_nProgram; }
	unsigned GetModel() const { return m_nModel; }
	static const char* GetProgramName(unsigned nProgram);
	static const char* GetModelName(unsigned nModel);

	// Stav pro displej a test
	bool IsSounding() const { return m_nEnv > 1.0e-4f || m_nEchoLevel > 1.0e-4f; }
	bool IsNoteHeld() const { return m_nHeld > 0 || m_bSustained; }
	int GetCurrentNote() const { return m_nHeld > 0 ? m_Held[m_nHeld - 1] : -1; }
	float GetPitch() const { return m_nPitch; } // aktuální výška v půltónech MIDI (s glissandem)
	float GetFrequency() const;

private:
	static constexpr unsigned MaxHeld = 16;
	static constexpr unsigned SineSize = 2048;
	static constexpr float MaxEchoSeconds = 0.65f;
	static constexpr unsigned ControlBlock = 16; // výška se počítá jednou za 16 vzorků

	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	void StartNote(uint8_t nNote, uint8_t nVelocity, bool bLegato);
	void GlideTo(uint8_t nNote);
	void UpdateCoefficients();

	float Sine(float nPhase) const; // nPhase v periodách (0..1)
	float Noise();

	unsigned m_nRate;
	float m_nInvRate;
	float m_SineTable[SineSize + 1];

	unsigned m_nProgram;
	unsigned m_nModel;
	uint8_t m_nBendRange;

	// Hodnoty knobů (CC 0-127)
	uint8_t m_nGlide, m_nVibRate, m_nVibDepth, m_nVibDelay, m_nWave, m_nFormant, m_nResonance, m_nNoise;
	uint8_t m_nEchoMix, m_nEchoTime, m_nEchoFeedback;
	int m_nOctave;     // posun presetu v oktávách
	float m_nAttack;   // s
	float m_nRelease;  // s

	// Ovládání z MIDI
	uint8_t m_nVolumeAntenna, m_nVolume, m_nExpression, m_nModWheel, m_nPressure;
	uint16_t m_nPitchAntenna; // 14 bitů, 8192 = střed
	int m_nBend;              // -8192..8191
	uint8_t m_nRPNMSB, m_nRPNLSB;
	bool m_bSustain, m_bSustained;

	// Držené klávesy (poslední vede)
	uint8_t m_Held[MaxHeld];
	uint8_t m_HeldVelocity[MaxHeld];
	unsigned m_nHeld;

	// Stav hlasu
	float m_nTargetNote, m_nGlideOffset; // cílová nota a odchylka glissanda (půltóny)
	float m_nAntenna;             // vyhlazená anténa výšky v půltónech
	float m_nPitch;
	float m_nPhase, m_nPhase2;
	float m_nInc, m_nIncStep;     // přírůstek fáze a jeho krok v bloku
	unsigned m_nControlCounter;
	float m_nGate, m_nEnv;
	float m_nVelocityLevel, m_nLevel; // cílová a vyhlazená hlasitost
	float m_nVibPhase, m_nVibAmount;  // náběh vibrata 0..1
	float m_nDrift, m_nDriftTarget, m_nFlutter, m_nFlutterTarget;
	unsigned m_nDriftCounter;
	uint32_t m_nRandom;

	// Odvozené koeficienty (UpdateCoefficients)
	float m_nGlideCoef, m_nAttackCoef, m_nReleaseCoef, m_nVibRateHz, m_nVibDepthCents, m_nVibDelayInc;
	float m_nShape, m_nDrive, m_nBeatMix, m_nToneCoef;
	float m_nSvfG, m_nSvfR, m_nFormantMix;
	float m_nNoiseLevel, m_nDriftCents, m_nFlutterDepth;
	float m_nEchoWet, m_nEchoFb, m_nEchoDelay;

	// Filtry
	float m_nTone;              // jednopólová dolní propust (jas modelu)
	float m_nSvfS1, m_nSvfS2;   // formant (TPT SVF)
	float m_nDCx, m_nDCy;       // odstranění DC
	float m_nSmooth;            // koeficient vyhlazení ovládání (~10 ms)

	// Echo
	float* m_pEcho;
	unsigned m_nEchoSize, m_nEchoPos;
	float m_nEchoDelaySmooth, m_nEchoLP, m_nEchoLevel;
};

#endif
