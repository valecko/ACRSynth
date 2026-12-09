//
// sidcore.cpp
//
// ACRSynth: Commodore 64 SID as a MIDI synthesizer (MIDI layer over the SID
// registers, chip emulated by reSIDfp), see sidcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/sid/sidcore.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "SID.h"

namespace
{
	// Řídicí tik 200 Hz (vibrato, PWM, filtr, pitch bend), snímek C64 50 Hz
	// (kroky arpeggia a bicích) = každý 4. tik
	constexpr unsigned ControlRate = 200;
	constexpr unsigned TicksPerFrame = 4;
	constexpr float TickTime = 1.0f / ControlRate;

	// Po nastavení ADSR 0000 doběhne LFSR obálky nejvýš 32768 cyklů (33 ms),
	// pak hlas nabíhá bez zpoždění ("ADSR delay bug")
	constexpr unsigned RestartTicks = 8;

	// Doba release / decay z plné úrovně v ms (datasheet SID)
	constexpr unsigned ReleaseMs[16] = {6, 24, 48, 72, 114, 168, 204, 240, 300, 750, 1500, 2400, 3000, 9000, 15000, 24000};

	constexpr float Pi2 = 6.2831853f;

	// Registry hlasu (offset od 7 × hlas)
	enum
	{
		FreqLo = 0,
		FreqHi = 1,
		PwLo = 2,
		PwHi = 3,
		Control = 4,
		AttackDecay = 5,
		SustainRelease = 6,
	};
	enum
	{
		FcLo = 0x15,
		FcHi = 0x16,
		ResFilt = 0x17,
		ModeVol = 0x18,
	};

	constexpr uint8_t Gate = 0x01, Sync = 0x02, Ring = 0x04;
	constexpr uint8_t Tri = 0x10, Saw = 0x20, Pulse = 0x40, Noise = 0x80;
	constexpr uint8_t LP = 0x10, BP = 0x20, HP = 0x40, Voice3Off = 0x80;

	using TMode = CSidCore::TMode;
	using TWheel = CSidCore::TWheel;

	// Programy (zvuky typické pro C64)
	const CSidCore::TSound Sounds[CSidCore::Programs] = {
		// Name          Mode         Wave   AD    SR    Pulse  PWMd   PWMr  Filt Cut    Res Sweep SwT    FLFO FLFOr  Vib   VibR  VibD  Wheel           Ratio RatioE RatioT Arp
		{"Pulse Lead",   TMode::Poly,  Pulse, 0x09, 0xA6, 0x400, 0x300, 0.8f, 0,   0x400, 0,  0,    0.0f,  0,   0.0f,  0.15f, 5.5f, 0.35f, TWheel::Vibrato, 1.0f, 1.0f,  0.0f,  1},
		{"Saw Bass",     TMode::Poly,  Saw,   0x08, 0x64, 0x800, 0,     0.0f, LP,  0x0C0, 10, 900,  0.25f, 0,   0.0f,  0.0f,  5.0f, 0.0f,  TWheel::Vibrato, 1.0f, 1.0f,  0.0f,  1},
		{"Sync Lead",    TMode::Sync,  Saw,   0x08, 0xC6, 0x800, 0,     0.0f, 0,   0x400, 0,  0,    0.0f,  0,   0.0f,  0.2f,  5.5f, 0.4f,  TWheel::Vibrato, 3.0f, 1.3f,  0.8f,  1},
		{"Ring Bell",    TMode::Ring,  Tri,   0x0A, 0x0A, 0x800, 0,     0.0f, 0,   0x400, 0,  0,    0.0f,  0,   0.0f,  0.0f,  5.0f, 0.0f,  TWheel::Vibrato, 2.83f, 2.83f, 0.0f, 1},
		{"Filter Pad",   TMode::Poly,  Pulse, 0xA8, 0xCA, 0x800, 0x500, 0.4f, LP,  0x300, 12, 0,    0.0f,  250, 0.15f, 0.08f, 4.5f, 0.6f,  TWheel::PWM,     1.0f, 1.0f,  0.0f,  1},
		{"Drum Kit",     TMode::Drums, Noise, 0x08, 0x08, 0x800, 0,     0.0f, 0,   0x400, 0,  0,    0.0f,  0,   0.0f,  0.0f,  5.0f, 0.0f,  TWheel::Vibrato, 1.0f, 1.0f,  0.0f,  1},
		{"Arp Chords",   TMode::Arp,   Pulse, 0x00, 0xF4, 0x600, 0x200, 0.5f, 0,   0x400, 0,  0,    0.0f,  0,   0.0f,  0.0f,  5.0f, 0.0f,  TWheel::PWM,     1.0f, 1.0f,  0.0f,  1},
		{"Saw Brass",    TMode::Poly,  Saw,   0x56, 0xA6, 0x800, 0,     0.0f, LP,  0x200, 6,  700,  0.35f, 0,   0.0f,  0.12f, 5.0f, 0.4f,  TWheel::Vibrato, 1.0f, 1.0f,  0.0f,  1},
		{"Tri Flute",    TMode::Poly,  Tri,   0x68, 0xB5, 0x800, 0,     0.0f, 0,   0x400, 0,  0,    0.0f,  0,   0.0f,  0.18f, 5.0f, 0.25f, TWheel::Vibrato, 1.0f, 1.0f,  0.0f,  1},
	};

	// Bicí: kroky po snímcích 50 Hz (vlna + nota), po posledním kroku gate off
	struct TDrumStep
	{
		uint8_t Wave;
		int8_t Note; // absolutní nota, u Relative posun od hrané noty
	};

	struct TDrum
	{
		uint8_t AD, SR;
		bool Relative;
		uint8_t Count;
		TDrumStep Steps[8];
	};

	const TDrum Kick = {0x08, 0x08, false, 7, {{Noise, 96}, {Pulse, 50}, {Pulse, 45}, {Pulse, 41}, {Pulse, 38}, {Pulse, 36}, {Pulse, 35}}};
	const TDrum Snare = {0x08, 0x08, false, 6, {{Pulse, 57}, {Noise, 92}, {Noise, 90}, {Noise, 88}, {Noise, 87}, {Noise, 86}}};
	const TDrum Clap = {0x07, 0x07, false, 3, {{Noise, 96}, {Noise, 94}, {Noise, 95}}};
	const TDrum ClosedHat = {0x03, 0x03, false, 2, {{Noise, 108}, {Noise, 108}}};
	const TDrum OpenHat = {0x08, 0x08, false, 6, {{Noise, 108}, {Noise, 108}, {Noise, 108}, {Noise, 108}, {Noise, 108}, {Noise, 108}}};
	const TDrum Cymbal = {0x0A, 0x0A, false, 8, {{Noise, 104}, {Noise, 104}, {Noise, 104}, {Noise, 104}, {Noise, 104}, {Noise, 104}, {Noise, 104}, {Noise, 104}}};
	const TDrum Tom = {0x08, 0x08, true, 7, {{Noise, 24}, {Pulse, 0}, {Pulse, -1}, {Pulse, -2}, {Pulse, -3}, {Pulse, -4}, {Pulse, -5}}};
	const TDrum Blip = {0x06, 0x06, true, 2, {{Pulse, 0}, {Pulse, 0}}};

	// Rozložení jako GM bicí (kanál nehraje roli)
	const TDrum& DrumForNote(uint8_t nNote)
	{
		switch (nNote)
		{
			case 35: case 36: return Kick;
			case 37: case 38: case 40: return Snare;
			case 39: return Clap;
			case 42: case 44: return ClosedHat;
			case 46: return OpenHat;
			case 49: case 51: case 52: case 53: case 55: case 57: case 59: return Cymbal;
			case 41: case 43: case 45: case 47: case 48: case 50: return Tom;
			default: return Blip;
		}
	}

	uint8_t ScaleSustain(uint8_t nSR, uint8_t nVelocity)
	{
		const unsigned nSustain = nSR >> 4;
		if (!nSustain)
			return nSR;
		const float nFactor = 0.3f + 0.7f * nVelocity / 127.0f;
		const unsigned nScaled = std::max(1u, static_cast<unsigned>(nSustain * nFactor + 0.5f));
		return static_cast<uint8_t>((nScaled << 4) | (nSR & 0x0F));
	}

	inline float Triangle(float nPhase)
	{
		// 0..1 -> -1..1..-1
		return nPhase < 0.5f ? 4.0f * nPhase - 1.0f : 3.0f - 4.0f * nPhase;
	}

	inline float Wrap(float nPhase)
	{
		return nPhase >= 1.0f ? nPhase - std::floor(nPhase) : nPhase;
	}
}

CSidCore::CSidCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_pSid(nullptr),
	  m_Model(TModel::MOS6581),
	  m_nProgram(0),
	  m_Sound(Sounds[0]),
	  m_Voices{},
	  m_nAge(0),
	  m_Held{},
	  m_nHeld(0),
	  m_nMonoNote(-1),
	  m_nArpStep(0),
	  m_nArpCounter(0),
	  m_bSustain(false),
	  m_nPitchBend(0),
	  m_nPitchBendRange(2),
	  m_nModWheel(0),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nLFORateScale(1.0f),
	  m_nSweep(0.0f),
	  m_nSweepStep(0.0f),
	  m_nFilterLFOPhase(0.0f),
	  m_nVibratoPhase(0.0f),
	  m_nCutoffReg(0xFFFF),
	  m_nResFiltReg(0),
	  m_nModeVolReg(0),
	  m_nTickSamples(std::max(1u, nSampleRate / ControlRate)),
	  m_nTickCountdown(0),
	  m_nFrameCounter(0),
	  m_nDCCoef(1.0f - Pi2 * 5.0f / static_cast<float>(nSampleRate)),
	  m_nDCIn(0.0f),
	  m_nDCOut(0.0f),
	  m_Buffer{}
{
}

CSidCore::~CSidCore()
{
	delete m_pSid;
}

bool CSidCore::Start(TModel Model)
{
	m_pSid = new (std::nothrow) reSIDfp::SID();
	if (!m_pSid)
		return false;

	m_pSid->setSamplingParameters(ClockHz, reSIDfp::DECIMATE, m_nSampleRate);
	SetModel(Model);
	return true;
}

void CSidCore::SetModel(TModel Model)
{
	m_Model = Model;
	m_pSid->setChipModel(Model == TModel::MOS6581 ? reSIDfp::MOS6581 : reSIDfp::CSG8580);
	m_pSid->reset();
	ApplySound();
}

const char* CSidCore::GetProgramName(unsigned nProgram)
{
	return nProgram < Programs ? Sounds[nProgram].Name : "";
}

void CSidCore::SetProgram(unsigned nProgram)
{
	m_nProgram = nProgram % Programs;
	m_Sound = Sounds[m_nProgram];
	ApplySound();
}

void CSidCore::Write(unsigned nRegister, uint8_t nValue)
{
	m_pSid->write(static_cast<int>(nRegister), nValue);
}

// Nový program nebo model: ticho, hlasy do stavu "hard restart", registry filtru
void CSidCore::ApplySound()
{
	for (unsigned v = 0; v < Voices; ++v)
	{
		TVoice& V = m_Voices[v];
		const unsigned r = v * 7;
		Write(r + Control, 0);
		Write(r + AttackDecay, 0);
		Write(r + SustainRelease, 0);
		V = TVoice{};
		V.Note = -1;
		V.RestartTicks = RestartTicks;
		V.LFOPhase = v / 3.0f;
		V.Freq = 0xFFFF;
		V.PulseReg = 0xFFFF;
	}

	m_nHeld = 0;
	m_nMonoNote = -1;
	m_nArpStep = 0;
	m_nArpCounter = 0;
	m_nSweep = 0.0f;
	m_nSweepStep = 0.0f;
	m_nCutoffReg = 0xFFFF;
	UpdateFilterRegisters();
}

void CSidCore::UpdateFilterRegisters()
{
	const bool bMono = m_Sound.Mode == TMode::Sync || m_Sound.Mode == TMode::Ring || m_Sound.Mode == TMode::Arp;
	const uint8_t nRouting = m_Sound.Filter ? (bMono ? 0x01 : 0x07) : 0x00;

	// Sync / Ring: hlas 3 je jen modulátor (3OFF, mimo filtr)
	const bool bPaired = m_Sound.Mode == TMode::Sync || m_Sound.Mode == TMode::Ring;

	m_nResFiltReg = static_cast<uint8_t>((m_Sound.Resonance & 0x0F) << 4 | nRouting);
	m_nModeVolReg = static_cast<uint8_t>((m_Sound.Filter & 0x70) | (bPaired ? Voice3Off : 0) | 0x0F);
	Write(ResFilt, m_nResFiltReg);
	Write(ModeVol, m_nModeVolReg);
}

void CSidCore::WriteControl(unsigned nVoice, uint8_t nControl)
{
	Write(nVoice * 7 + Control, nControl);
}

void CSidCore::SetFrequency(unsigned nVoice, float nNote)
{
	const float nHz = 440.0f * std::pow(2.0f, (nNote - 69.0f) / 12.0f);
	const float nReg = nHz * (16777216.0f / static_cast<float>(ClockHz));
	const uint16_t nFreq = static_cast<uint16_t>(std::min(65535.0f, std::max(0.0f, nReg + 0.5f)));

	TVoice& V = m_Voices[nVoice];
	if (nFreq == V.Freq)
		return;
	V.Freq = nFreq;
	Write(nVoice * 7 + FreqLo, nFreq & 0xFF);
	Write(nVoice * 7 + FreqHi, nFreq >> 8);
}

void CSidCore::GateOn(unsigned nVoice, uint8_t nNote, uint8_t nVelocity, uint8_t nControl, uint8_t nAD, uint8_t nSR)
{
	TVoice& V = m_Voices[nVoice];
	const bool bWasGated = V.Gate;
	const unsigned r = nVoice * 7;

	V.Note = nNote;
	V.Velocity = nVelocity;
	V.Control = nControl;
	V.Release = nSR & 0x0F;
	V.Gate = true;
	V.Sustained = false;
	V.Ready = false;
	V.ReleaseTicks = 0;
	V.RestartTicks = 0;
	V.Age = ++m_nAge;
	V.Time = 0.0f;

	const uint16_t nPulse = m_Sound.Mode == TMode::Drums ? 0x800 : m_Sound.Pulse;
	V.PulseReg = nPulse;
	Write(r + PwLo, nPulse & 0xFF);
	Write(r + PwHi, nPulse >> 8);
	Write(r + AttackDecay, nAD);
	Write(r + SustainRelease, nSR);

	// Přidělený znějící hlas: nový náběh (gate 1 -> 0 -> 1)
	if (bWasGated)
		WriteControl(nVoice, nControl);
	WriteControl(nVoice, nControl | Gate);
}

void CSidCore::GateOff(unsigned nVoice)
{
	TVoice& V = m_Voices[nVoice];
	if (!V.Gate)
		return;

	V.Gate = false;
	V.Sustained = false;
	V.ReleaseTicks = ReleaseMs[V.Release] * ControlRate / 1000 + 2;
	WriteControl(nVoice, V.Control);
}

// Poly / bicí: hlas připravený (ADSR 0000) -> doznívající nejblíž připravenosti
// -> krádež nejstaršího
unsigned CSidCore::AllocateVoice(uint8_t nNote)
{
	for (unsigned v = 0; v < Voices; ++v)
		if (m_Voices[v].Gate && m_Voices[v].Note == nNote)
			return v;

	int nBest = -1;
	for (unsigned v = 0; v < Voices; ++v)
		if (m_Voices[v].Ready && (nBest < 0 || m_Voices[v].Age < m_Voices[nBest].Age))
			nBest = v;
	if (nBest >= 0)
		return nBest;

	for (unsigned v = 0; v < Voices; ++v)
	{
		const TVoice& V = m_Voices[v];
		if (V.Gate)
			continue;
		if (nBest < 0)
			nBest = v;
		else
		{
			const TVoice& B = m_Voices[nBest];
			if (V.ReleaseTicks + V.RestartTicks < B.ReleaseTicks + B.RestartTicks)
				nBest = v;
		}
	}
	if (nBest >= 0)
		return nBest;

	for (unsigned v = 0; v < Voices; ++v)
		if (nBest < 0 || m_Voices[v].Age < m_Voices[nBest].Age)
			nBest = v;
	return nBest;
}

void CSidCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	switch (m_Sound.Mode)
	{
		case TMode::Poly:
		{
			const unsigned v = AllocateVoice(nNote);
			GateOn(v, nNote, nVelocity, m_Sound.Wave, m_Sound.AD, ScaleSustain(m_Sound.SR, nVelocity));

			// Filtr je společný: posun cutoff začíná s každou notou
			m_nSweep = m_Sound.Sweep * nVelocity / 127.0f;
			m_nSweepStep = m_Sound.SweepTime > 0.0f ? std::fabs(m_nSweep) * TickTime / m_Sound.SweepTime : std::fabs(m_nSweep);
			break;
		}

		case TMode::Drums:
		{
			const TDrum& Drum = DrumForNote(nNote);
			const unsigned v = AllocateVoice(nNote);
			GateOn(v, nNote, nVelocity, Drum.Steps[0].Wave, Drum.AD, ScaleSustain(Drum.SR, nVelocity));
			m_Voices[v].pDrum = &Drum;
			m_Voices[v].DrumStep = 0;
			DrumStep(v);
			break;
		}

		default:
			HeldAdd(nNote, nVelocity);
			MonoUpdate();
			break;
	}
}

void CSidCore::NoteOff(uint8_t nNote)
{
	switch (m_Sound.Mode)
	{
		case TMode::Poly:
			for (unsigned v = 0; v < Voices; ++v)
			{
				TVoice& V = m_Voices[v];
				if (!V.Gate || V.Note != nNote || V.Sustained)
					continue;
				if (m_bSustain)
					V.Sustained = true;
				else
					GateOff(v);
			}
			break;

		case TMode::Drums:
			// Bicí doznívají samy (kroky po snímcích)
			break;

		default:
			if (m_bSustain)
			{
				for (unsigned i = 0; i < m_nHeld; ++i)
					if (m_Held[i].Note == nNote)
						m_Held[i].KeyDown = false;
			}
			else
				HeldRemove(nNote);
			MonoUpdate();
			break;
	}
}

void CSidCore::HeldAdd(uint8_t nNote, uint8_t nVelocity)
{
	HeldRemove(nNote);
	if (m_nHeld == MaxHeld)
		HeldRemove(m_Held[0].Note);
	m_Held[m_nHeld++] = {nNote, nVelocity, true};
}

void CSidCore::HeldRemove(uint8_t nNote)
{
	for (unsigned i = 0; i < m_nHeld; ++i)
		if (m_Held[i].Note == nNote)
		{
			std::memmove(&m_Held[i], &m_Held[i + 1], (m_nHeld - i - 1) * sizeof(THeld));
			--m_nHeld;
			return;
		}
}

// Mono režimy: hlas 1 hraje poslední drženou notu (Sync, Ring) nebo arpeggio
// držených not (Arp). Nový náběh jen z ticha, jinak legato (bez nového gate
// nehrozí zpoždění náběhu obálky).
void CSidCore::MonoUpdate()
{
	TVoice& V = m_Voices[0];
	if (m_nHeld == 0)
	{
		GateOff(0);
		return;
	}

	const THeld& Last = m_Held[m_nHeld - 1];
	if (m_Sound.Mode == TMode::Arp)
	{
		if (!V.Gate)
		{
			m_nArpStep = 0;
			m_nArpCounter = 0;
			uint8_t nLowest = 127;
			for (unsigned i = 0; i < m_nHeld; ++i)
				nLowest = std::min(nLowest, m_Held[i].Note);
			m_nMonoNote = nLowest;
			GateOn(0, nLowest, Last.Velocity, m_Sound.Wave, m_Sound.AD, ScaleSustain(m_Sound.SR, Last.Velocity));
		}
		return;
	}

	m_nMonoNote = Last.Note;
	if (!V.Gate)
	{
		const uint8_t nControl = m_Sound.Wave | (m_Sound.Mode == TMode::Sync ? Sync : Ring);
		GateOn(0, Last.Note, Last.Velocity, nControl, m_Sound.AD, ScaleSustain(m_Sound.SR, Last.Velocity));
	}
	else
		V.Note = Last.Note;
}

void CSidCore::SetSustain(bool bOn)
{
	m_bSustain = bOn;
	if (bOn)
		return;

	if (m_Sound.Mode == TMode::Poly)
	{
		for (unsigned v = 0; v < Voices; ++v)
			if (m_Voices[v].Sustained)
				GateOff(v);
	}
	else if (m_Sound.Mode != TMode::Drums)
	{
		for (unsigned i = 0; i < m_nHeld;)
			if (!m_Held[i].KeyDown)
				HeldRemove(m_Held[i].Note);
			else
				++i;
		MonoUpdate();
	}
}

void CSidCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	switch (nController)
	{
		case 1: m_nModWheel = nValue; break;
		case 7: m_nVolume = (nValue / 127.0f) * (nValue / 127.0f); break;
		case 11: m_nExpression = (nValue / 127.0f) * (nValue / 127.0f); break;
		case 64: SetSustain(nValue >= 64); break;

		// Knoby: přímo parametry programu (program change je vrátí)
		case 74: m_Sound.Cutoff = static_cast<uint16_t>(nValue * 2047 / 127); break;
		case 71:
			m_Sound.Resonance = nValue >> 3;
			UpdateFilterRegisters();
			break;
		case 70: m_Sound.Pulse = static_cast<uint16_t>(std::max(16, std::min(4080, nValue * 4095 / 127))); break;
		case 80:
		{
			static const uint8_t Types[5] = {0, LP, BP, HP, LP | HP};
			m_Sound.Filter = Types[nValue * 5 / 128];
			UpdateFilterRegisters();
			break;
		}
		case 73:
		case 75:
		case 79:
		case 72:
		{
			const uint8_t n = nValue >> 3;
			if (nController == 73)
				m_Sound.AD = static_cast<uint8_t>((n << 4) | (m_Sound.AD & 0x0F));
			else if (nController == 75)
				m_Sound.AD = static_cast<uint8_t>((m_Sound.AD & 0xF0) | n);
			else if (nController == 79)
				m_Sound.SR = static_cast<uint8_t>((n << 4) | (m_Sound.SR & 0x0F));
			else
				m_Sound.SR = static_cast<uint8_t>((m_Sound.SR & 0xF0) | n);

			// Znějící hlasy hned (bicí mají vlastní obálky); volné hlasy drží
			// ADSR 0000 kvůli okamžitému náběhu
			if (m_Sound.Mode == TMode::Drums)
				break;
			for (unsigned v = 0; v < Voices; ++v)
			{
				TVoice& V = m_Voices[v];
				if (!V.Gate)
					continue;
				V.Release = m_Sound.SR & 0x0F;
				Write(v * 7 + AttackDecay, m_Sound.AD);
				Write(v * 7 + SustainRelease, ScaleSustain(m_Sound.SR, V.Velocity));
			}
			break;
		}
		case 76: m_nLFORateScale = std::pow(2.0f, (nValue - 64) / 32.0f); break;
		case 77: m_Sound.PWMDepth = static_cast<uint16_t>(nValue * 2047 / 127); break;
		case 78: m_Sound.ArpFrames = static_cast<uint8_t>(1 + (127 - nValue) / 16); break;

		case 120: AllSoundOff(); break;
		case 121:
			m_nModWheel = 0;
			m_nPitchBend = 0;
			m_nExpression = 1.0f;
			SetSustain(false);
			break;
		case 123:
			m_bSustain = false;
			m_nHeld = 0;
			for (unsigned v = 0; v < Voices; ++v)
				GateOff(v);
			break;

		default:
			break;
	}
}

void CSidCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
		case 0x80: NoteOff(nData1); break;
		case 0x90:
			if (nData2)
				NoteOn(nData1, nData2);
			else
				NoteOff(nData1);
			break;
		case 0xB0: ControlChange(nData1, nData2); break;
		case 0xC0: SetProgram(nData1 % Programs); break;
		case 0xE0: m_nPitchBend = static_cast<int>((nData2 << 7) | nData1) - 8192; break;
		default: break;
	}
}

void CSidCore::AllSoundOff()
{
	// Rychlý release (6 ms) a příprava hlasů na další náběh
	m_bSustain = false;
	m_nHeld = 0;
	for (unsigned v = 0; v < Voices; ++v)
	{
		TVoice& V = m_Voices[v];
		const unsigned r = v * 7;
		Write(r + Control, V.Control);
		Write(r + AttackDecay, 0);
		Write(r + SustainRelease, 0);
		V.Gate = false;
		V.Sustained = false;
		V.Ready = false;
		V.pDrum = nullptr;
		V.ReleaseTicks = 0;
		V.RestartTicks = RestartTicks;
	}
}

void CSidCore::DrumStep(unsigned nVoice)
{
	TVoice& V = m_Voices[nVoice];
	const TDrum& Drum = *static_cast<const TDrum*>(V.pDrum);
	if (V.DrumStep >= Drum.Count)
	{
		GateOff(nVoice);
		V.pDrum = nullptr;
		return;
	}

	const TDrumStep& Step = Drum.Steps[V.DrumStep++];
	V.DrumPitch = Drum.Relative ? V.Note + Step.Note : Step.Note;
	if (Step.Wave != V.Control)
	{
		V.Control = Step.Wave;
		WriteControl(nVoice, Step.Wave | (V.Gate ? Gate : 0));
	}
	SetFrequency(nVoice, V.DrumPitch);
}

// Snímek 50 Hz: kroky arpeggia a bicích
void CSidCore::FrameTick()
{
	if (m_Sound.Mode == TMode::Arp && m_nHeld && m_Voices[0].Gate)
	{
		if (++m_nArpCounter >= m_Sound.ArpFrames)
		{
			m_nArpCounter = 0;
			++m_nArpStep;
		}

		// n-tá nejnižší držená nota
		uint8_t Sorted[MaxHeld];
		for (unsigned i = 0; i < m_nHeld; ++i)
			Sorted[i] = m_Held[i].Note;
		std::sort(Sorted, Sorted + m_nHeld);
		m_nMonoNote = Sorted[m_nArpStep % m_nHeld];
		m_Voices[0].Note = m_nMonoNote;
	}

	if (m_Sound.Mode == TMode::Drums)
		for (unsigned v = 0; v < Voices; ++v)
			if (m_Voices[v].pDrum)
				DrumStep(v);
}

// Řídicí tik 200 Hz
void CSidCore::ControlTick()
{
	if (++m_nFrameCounter >= TicksPerFrame)
	{
		m_nFrameCounter = 0;
		FrameTick();
	}

	const float nBend = m_nPitchBendRange * m_nPitchBend / 8192.0f;
	m_nVibratoPhase = Wrap(m_nVibratoPhase + m_Sound.VibratoRate * m_nLFORateScale * TickTime);
	const float nVibratoSine = std::sin(Pi2 * m_nVibratoPhase);
	const float nWheel = m_nModWheel / 127.0f;
	const float nPWMDepth = m_Sound.PWMDepth + (m_Sound.Wheel == TWheel::PWM ? nWheel * 1800.0f : 0.0f);
	const bool bMono = m_Sound.Mode == TMode::Sync || m_Sound.Mode == TMode::Ring || m_Sound.Mode == TMode::Arp;
	const bool bPaired = m_Sound.Mode == TMode::Sync || m_Sound.Mode == TMode::Ring;

	for (unsigned v = 0; v < Voices; ++v)
	{
		TVoice& V = m_Voices[v];

		// Po release ADSR 0000, po 33 ms připravený hlas
		if (!V.Gate)
		{
			if (V.ReleaseTicks && --V.ReleaseTicks == 0)
			{
				Write(v * 7 + AttackDecay, 0);
				Write(v * 7 + SustainRelease, 0);
				V.RestartTicks = RestartTicks;
			}
			else if (!V.ReleaseTicks && V.RestartTicks && --V.RestartTicks == 0)
			{
				// Bez vlny a zastavený oscilátor: při nulové obálce nic neprosakuje
				// do výstupu (u Sync / Ring zastaví i modulátor, hlas 3)
				V.Ready = true;
				V.Note = -1;
				V.Control = 0;
				WriteControl(v, 0);
				SetFrequency(v, -1000.0f);
				if (v == 0 && (m_Sound.Mode == TMode::Sync || m_Sound.Mode == TMode::Ring))
					SetFrequency(2, -1000.0f);
			}
		}

		const bool bSounding = V.Gate || V.ReleaseTicks;
		if (!bSounding || (bMono && v != 0))
			continue;

		V.Time += TickTime;

		// Výška
		if (V.pDrum)
			SetFrequency(v, V.DrumPitch + nBend);
		else if (m_Sound.Mode != TMode::Drums && V.Note >= 0)
		{
			float nVibrato = m_Sound.VibratoDepth;
			if (m_Sound.VibratoDelay > 0.0f && V.Time < m_Sound.VibratoDelay)
				nVibrato *= V.Time / m_Sound.VibratoDelay;
			if (m_Sound.Wheel == TWheel::Vibrato)
				nVibrato += nWheel * 0.5f;
			const float nNote = V.Note + nBend + nVibrato * nVibratoSine;

			if (bPaired)
			{
				float nRatio = m_Sound.Ratio;
				if (m_Sound.RatioTime > 0.0f)
					nRatio += (m_Sound.RatioEnd - m_Sound.Ratio) * std::min(1.0f, V.Time / m_Sound.RatioTime);
				const float nInterval = 12.0f * std::log(nRatio) / 0.69314718f; // log2 (ve freestanding Circle chybí std::log2)
				if (m_Sound.Mode == TMode::Sync)
				{
					SetFrequency(0, nNote + nInterval); // slave (slyšet)
					SetFrequency(2, nNote);             // master = výška
				}
				else
				{
					SetFrequency(0, nNote);
					SetFrequency(2, nNote + nInterval); // modulátor
				}
			}
			else
				SetFrequency(v, nNote);
		}

		// PWM (každý hlas s posunutou fází)
		if (m_Sound.Mode != TMode::Drums && nPWMDepth > 0.0f)
		{
			V.LFOPhase = Wrap(V.LFOPhase + m_Sound.PWMRate * m_nLFORateScale * TickTime);
			const int nPulse = static_cast<int>(m_Sound.Pulse + nPWMDepth * Triangle(V.LFOPhase));
			const uint16_t nReg = static_cast<uint16_t>(std::max(16, std::min(4080, nPulse)));
			if (nReg != V.PulseReg)
			{
				V.PulseReg = nReg;
				Write(v * 7 + PwLo, nReg & 0xFF);
				Write(v * 7 + PwHi, nReg >> 8);
			}
		}
		else if (m_Sound.Mode != TMode::Drums && V.PulseReg != m_Sound.Pulse)
		{
			V.PulseReg = m_Sound.Pulse;
			Write(v * 7 + PwLo, m_Sound.Pulse & 0xFF);
			Write(v * 7 + PwHi, m_Sound.Pulse >> 8);
		}
	}

	// Filtr: cutoff + posun od náběhu + LFO
	if (m_nSweep > 0.0f)
		m_nSweep = std::max(0.0f, m_nSweep - m_nSweepStep);
	else if (m_nSweep < 0.0f)
		m_nSweep = std::min(0.0f, m_nSweep + m_nSweepStep);
	m_nFilterLFOPhase = Wrap(m_nFilterLFOPhase + m_Sound.FilterLFORate * m_nLFORateScale * TickTime);
	const float nCutoff = m_Sound.Cutoff + m_nSweep + m_Sound.FilterLFO * std::sin(Pi2 * m_nFilterLFOPhase);
	const uint16_t nCutoffReg = static_cast<uint16_t>(std::max(0.0f, std::min(2047.0f, nCutoff)));
	if (nCutoffReg != m_nCutoffReg)
	{
		m_nCutoffReg = nCutoffReg;
		Write(FcLo, nCutoffReg & 0x07);
		Write(FcHi, static_cast<uint8_t>(nCutoffReg >> 3));
	}
}

void CSidCore::Render(float* pOutBuffer, size_t nFrames)
{
	// 8580 hraje ve reSIDfp asi o 4,5 dB tišeji než 6581 (tests/sid): srovnání hlasitosti variant
	const float nModelGain = m_Model == TModel::CSG8580 ? 1.7f : 1.0f;
	const float nGain = nModelGain * m_nVolume * m_nExpression / 32768.0f;
	while (nFrames)
	{
		if (m_nTickCountdown == 0)
		{
			ControlTick();
			m_nTickCountdown = m_nTickSamples;
		}

		const size_t nCount = std::min(std::min(nFrames, static_cast<size_t>(m_nTickCountdown)), BufferFrames);
		m_pSid->clock(m_Buffer, static_cast<int>(nCount));
		for (size_t i = 0; i < nCount; ++i)
		{
			// DC blocker: reSIDfp nechává stejnosměrnou složku (např. po filtru)
			const float nIn = m_Buffer[i] * nGain;
			const float nSample = nIn - m_nDCIn + m_nDCCoef * m_nDCOut;
			m_nDCIn = nIn;
			m_nDCOut = nSample;
			pOutBuffer[2 * i] = nSample;
			pOutBuffer[2 * i + 1] = nSample;
		}

		pOutBuffer += nCount * 2;
		nFrames -= nCount;
		m_nTickCountdown -= static_cast<unsigned>(nCount);
	}
}

unsigned CSidCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (const TVoice& V : m_Voices)
		if (V.Gate || V.ReleaseTicks)
			++nCount;
	return nCount;
}
