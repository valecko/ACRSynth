//
// cz101core.h
//
// ACRSynth: engine CZ-101 – fázové zkreslení Casio. Čip uPD933 emuluje port z MAME
// (Devin Acker, BSD-3, include/synth/cz101/upd933.h), takt 4,48 MHz / 112 = 40 kHz.
// Firmware CZ (uPD7810) se neemuluje: tuto vrstvu nahrazuje vlastní MIDI vrstva
// (alokace hlasů, krokování 8bodových obálek DCA / DCW / DCO po přerušení čipu,
// výdrž a uvolnění, ladění, pitch bend, vibrato, klávesová odezva, knoby).
//
// Režimy linek tónu: „1“ a „2“ = 8 hlasů po jedné lince, „1+1'“ a „1+2'“ = 4 hlasy po
// dvou linkách (dvojice hlasů čipu, linka 2 může být ring / šumově modulovaná).
// Knoby relativně k tónu (64 = hodnota tónu), citlivost na velocity absolutně
// (výchozí 0 jako CZ-101).
//
// Nativní kmitočet 40 kHz se převádí na výstupní polyfázovým filtrem windowed-sinc
// (32 odboček, Kaiser, jako TX81Z), výstup mono zdvojený do L a P.
//
// Nezávisí na Circle (host test tests/cz101); zámky, LCD a zátěž řeší obal
// CCZ101Synth (src/synth/cz101synth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _cz101core_h
#define _cz101core_h

#include <stddef.h>
#include <stdint.h>

#include "synth/cz101/cz101voice.h"
#include "synth/cz101/upd933.h"

class CCZ101Core
{
public:
	static constexpr unsigned ChipVoices = 8;
	static constexpr unsigned NativeRate = 40000; // 8,96 MHz / 2 / 112

	CCZ101Core(unsigned nSampleRate);

	// Tón pro všechny noty (znějící noty se utlumí)
	void SetTone(const TCZ101Tone& Tone);
	const TCZ101Tone& GetTone() const { return m_Tone; }

	void SetPitchBendRange(unsigned nSemitones) { m_nBendRange = nSemitones > 24 ? 24 : nSemitones; }

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	// Stereo float (L, P prokládaně), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetPolyphony() const { return IsDouble() ? ChipVoices / 2 : ChipVoices; }

private:
	enum { EnvDCA = 0, EnvDCW = 1, EnvDCO = 2, EnvCount = 3 };
	static constexpr uint8_t StepRelease = 8; // uvolnění DCA bez kroku po výdrži

	struct TEnvState
	{
		uint8_t nStep;
		bool bStopped; // poslední krok zapsán s příznakem výdrže
	};

	struct TVoice // hlas čipu
	{
		bool bActive;
		uint8_t nLine; // linka tónu 0 / 1
		uint8_t nSlot; // nota (m_Notes)
		uint8_t nNote, nVelocity;
		bool bReleased;
		TEnvState Env[EnvCount];
		uint16_t nPitchReg;
	};

	struct TNote // nota (1 hlas čipu, ve dvojitém režimu 2)
	{
		bool bUsed;      // zní (klíč, pedál nebo dozvuk)
		bool bKeyOn;
		bool bSustained; // uvolněná, drží ji pedál
		uint8_t nNote;
		uint8_t nVelocity;
		unsigned nAge;
		unsigned nTicks; // od úhozu (zpoždění vibrata)
	};

	bool IsDouble() const { return m_Tone.nLineSelect >= 2; }
	unsigned VoiceOf(unsigned nSlot, unsigned nLine) const;

	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	unsigned AllocateSlot();
	void StartNote(unsigned nSlot, uint8_t nNote, uint8_t nVelocity);
	void ReleaseNote(unsigned nSlot);

	// Obálky (náhrada firmwaru)
	const TCZ101Line& LineOf(unsigned nVoice) const { return m_Tone.Line[m_Voices[nVoice].nLine]; }
	const TCZ101Env& EnvOf(unsigned nVoice, unsigned nEnv) const;
	void StartVoice(unsigned nVoice, unsigned nSlot);
	void ReleaseVoice(unsigned nVoice);
	void WriteStep(unsigned nVoice, unsigned nEnv, uint8_t nStep);
	void PollEnvelopes();
	uint16_t WaveRegister(unsigned nVoice) const;

	// Ladění a vibrato
	void ControlTick();
	void SilenceVoices();
	uint16_t VoicePitch(unsigned nVoice, int nVibrato) const;

	// Převzorkování
	void InitResampler();
	float NextInput();

	unsigned m_nSampleRate;
	upd933_device m_Chip;
	int m_nTune; // 440 Hz místo 442 Hz čipu (jednotky 1/512 půltónu)

	TCZ101Tone m_Tone;
	TVoice m_Voices[ChipVoices];
	TNote m_Notes[ChipVoices];
	unsigned m_nAge;

	// MIDI stav
	int m_nBend; // -8192..8191
	unsigned m_nBendRange;
	uint8_t m_nVolume, m_nExpression, m_nModWheel;
	bool m_bSustain;
	// knoby (64 = hodnota tónu), velocity absolutně
	uint8_t m_nKnobDCW, m_nKnobDCWRate, m_nKnobAttack, m_nKnobRelease, m_nKnobDetune, m_nKnobVibRate,
		m_nKnobVibDepth, m_nKnobVelocity;

	// vibrato a řídicí takt (každých TickSamples vzorků čipu)
	static constexpr unsigned TickSamples = 32;
	unsigned m_nTickCount;
	uint32_t m_nLFOPhase;

	// výstup
	float m_nGain;
	float m_nDCIn, m_nDCOut; // potlačení stejnosměrné složky (výstup CZ je střídavě vázaný)

	// Převzorkovač: polyfázový windowed-sinc (mono)
	static constexpr unsigned Taps = 32;
	static constexpr unsigned Phases = 128;
	static constexpr unsigned InCap = 4096;
	float m_Coef[Phases + 1][Taps];
	float m_In[InCap];
	unsigned m_nFill;
	uint64_t m_nPos;  // pozice výstupu ve vstupních vzorcích, 32.32
	uint64_t m_nStep; // vstupní vzorky na výstupní, 32.32
};

#endif
