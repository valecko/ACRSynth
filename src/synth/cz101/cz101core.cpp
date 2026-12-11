//
// cz101core.cpp
//
// ACRSynth: engine CZ-101 – MIDI vrstva nad čipem uPD933 (port z MAME, Devin Acker,
// BSD-3) místo firmwaru CZ a převzorkování 40 kHz → výstupní kmitočet (popis
// v cz101core.h).
//
// Obálky: firmware CZ zapisuje do čipu vždy jeden krok (rychlost, cílová úroveň,
// směr, příznak výdrže); po dosažení cíle bez příznaku výdrže čip vyvolá přerušení
// a firmware zapíše další krok. Tady přerušení nahrazuje upd933_device::env_done().
// Krok výdrže se zapíše s příznakem (drží do uvolnění klíče), poslední krok také
// (obálka skončí). Uvolnění klíče skočí na krok za výdrží; tón bez kroku po výdrži
// utlumí DCA rychlostí posledního kroku. Poslední krok DCA po uvolnění končí na 0.
//
// Odhady (bez firmwaru, ověřit poslechem proti CZ): klávesová odezva DCA / DCW,
// kmitočet a zpoždění vibrata (viz TODO_CZ101.md).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/cz101/cz101core.h"

#include <math.h>
#include <string.h>

namespace
{
	template <typename T> inline T Clamp(T n, T nMin, T nMax) { return n < nMin ? nMin : n > nMax ? nMax : n; }

	constexpr uint8_t NoSustain = 0xFF;

	// Strmost klávesové odezvy 0–9 (bajty MAMV / MWMV tónu CZ, Edisyn)
	const int DCAKeyFollow[10] = {0x00, 0x08, 0x11, 0x1A, 0x24, 0x2F, 0x3A, 0x45, 0x52, 0x5F};
	const int DCWKeyFollow[10] = {0x00, 0x1F, 0x2C, 0x39, 0x46, 0x53, 0x60, 0x6E, 0x92, 0xFF};

	// Dvojice hlasů čipu: linka 1 lichý hlas, linka 2 sudý (pořadí výpočtu uPD933)
	const uint8_t PairLine1[4] = {5, 7, 1, 3};
	const uint8_t PairLine2[4] = {0, 2, 4, 6};

	constexpr float OutScale = 2.0f / 32768.0f; // 1 hlas ≈ -12 dBFS
	constexpr float DCPole = 0.99869f;          // ~10 Hz při 48 kHz

	// Besselova funkce I0 (Kaiserovo okno)
	double BesselI0(double x)
	{
		double nSum = 1.0, nTerm = 1.0;
		for (int k = 1; k < 30; ++k)
		{
			nTerm *= (x / (2.0 * k)) * (x / (2.0 * k));
			nSum += nTerm;
		}
		return nSum;
	}

	constexpr double Pi = 3.14159265358979323846;
	constexpr double KaiserBeta = 7.0;
	constexpr double CutoffFactor = 0.43; // střed přechodu = 0,43 × menší z kmitočtů
}

CCZ101Core::CCZ101Core(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_nTune(0),
	  m_nAge(0),
	  m_nBend(0),
	  m_nBendRange(2),
	  m_nVolume(100),
	  m_nExpression(127),
	  m_nModWheel(0),
	  m_bSustain(false),
	  m_nKnobDCW(64),
	  m_nKnobDCWRate(64),
	  m_nKnobAttack(64),
	  m_nKnobRelease(64),
	  m_nKnobDetune(64),
	  m_nKnobVibRate(64),
	  m_nKnobVibDepth(64),
	  m_nKnobVelocity(0),
	  m_nTickCount(0),
	  m_nLFOPhase(0),
	  m_nGain(0.0f),
	  m_nDCIn(0.0f),
	  m_nDCOut(0.0f),
	  m_nFill(0),
	  m_nPos(0),
	  m_nStep(0)
{
	// čip ladí A4 = 442 Hz; posun na 440 Hz v jednotkách 1/512 půltónu (≈ -40)
	m_nTune = static_cast<int>(floor(512.0 * 12.0 * log(440.0 / 442.0) / log(2.0) + 0.5));

	memset(m_Voices, 0, sizeof(m_Voices));
	memset(m_Notes, 0, sizeof(m_Notes));
	ControlChange(7, m_nVolume); // zesílení

	InitResampler();
	TCZ101Tone Tone;
	CZ101Tone::GetInit(Tone);
	SetTone(Tone);
}

void CCZ101Core::SetTone(const TCZ101Tone& Tone)
{
	m_Tone = Tone;
	SilenceVoices();

	// linka každého hlasu čipu podle režimu a registry vln (sudé nesou i modulaci)
	for (unsigned v = 0; v < ChipVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (IsDouble())
			Voice.nLine = (v & 1) ? 0 : (m_Tone.nLineSelect == 3 ? 1 : 0);
		else
			Voice.nLine = m_Tone.nLineSelect == 1 ? 1 : 0;
	}
	for (unsigned v = 0; v < ChipVoices; ++v)
		m_Chip.write(static_cast<uint8_t>(0x68 + v), WaveRegister(v));
}

unsigned CCZ101Core::VoiceOf(unsigned nSlot, unsigned nLine) const
{
	if (!IsDouble())
		return nSlot;
	return nLine ? PairLine2[nSlot & 3] : PairLine1[nSlot & 3];
}

uint16_t CCZ101Core::WaveRegister(unsigned nVoice) const
{
	uint16_t nBits = static_cast<uint16_t>(LineOf(nVoice).nWave & ~CZ101Tone::ModMask);
	// bity modulace v registru sudého hlasu n platí pro hlas n-2 (linku 2 jiné dvojice);
	// modulace je v celém tónu stejná, proto ji nesou všechny sudé registry
	if (!(nVoice & 1) && IsDouble())
		nBits |= m_Tone.Line[0].nWave & CZ101Tone::ModMask;
	return nBits;
}

const TCZ101Env& CCZ101Core::EnvOf(unsigned nVoice, unsigned nEnv) const
{
	const TCZ101Line& Line = LineOf(nVoice);
	return nEnv == EnvDCA ? Line.DCA : nEnv == EnvDCW ? Line.DCW : Line.DCO;
}

// --- MIDI ------------------------------------------------------------------

void CCZ101Core::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
		case 0x80:
			NoteOff(nData1);
			break;
		case 0x90:
			if (nData2)
				NoteOn(nData1, nData2);
			else
				NoteOff(nData1);
			break;
		case 0xB0:
			ControlChange(nData1, nData2);
			break;
		case 0xE0:
			m_nBend = static_cast<int>(nData1 | (nData2 << 7)) - 8192;
			break;
		default:
			break;
	}
}

void CCZ101Core::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	// stejná nota znovu: tentýž slot, jinak volný nebo nejstarší
	const unsigned nPoly = GetPolyphony();
	for (unsigned s = 0; s < nPoly; ++s)
		if (m_Notes[s].bUsed && m_Notes[s].nNote == nNote)
		{
			StartNote(s, nNote, nVelocity);
			return;
		}
	StartNote(AllocateSlot(), nNote, nVelocity);
}

void CCZ101Core::NoteOff(uint8_t nNote)
{
	for (unsigned s = 0; s < GetPolyphony(); ++s)
	{
		TNote& Note = m_Notes[s];
		if (!Note.bKeyOn || Note.nNote != nNote || Note.bSustained)
			continue;
		if (m_bSustain)
			Note.bSustained = true;
		else
			ReleaseNote(s);
	}
}

unsigned CCZ101Core::AllocateSlot()
{
	// tichý slot, jinak uvolněný nejdřív (dozvuk nejtišší), jinak nejstarší znějící
	const unsigned nPoly = GetPolyphony();
	int nSilent = -1, nFree = -1;
	unsigned nOldest = 0;
	for (unsigned s = 0; s < nPoly; ++s)
	{
		const TNote& Note = m_Notes[s];
		if (!Note.bUsed)
		{
			if (nSilent < 0 || Note.nAge < m_Notes[nSilent].nAge)
				nSilent = static_cast<int>(s);
		}
		else if (!Note.bKeyOn && !Note.bSustained)
		{
			if (nFree < 0 || Note.nAge < m_Notes[nFree].nAge)
				nFree = static_cast<int>(s);
		}
		if (Note.nAge < m_Notes[nOldest].nAge)
			nOldest = s;
	}
	if (nSilent >= 0)
		return static_cast<unsigned>(nSilent);
	return nFree >= 0 ? static_cast<unsigned>(nFree) : nOldest;
}

void CCZ101Core::StartNote(unsigned nSlot, uint8_t nNote, uint8_t nVelocity)
{
	TNote& Note = m_Notes[nSlot];
	Note.bUsed = true;
	Note.bKeyOn = true;
	Note.bSustained = false;
	Note.nNote = nNote;
	Note.nVelocity = nVelocity;
	Note.nAge = ++m_nAge;
	Note.nTicks = 0;

	StartVoice(VoiceOf(nSlot, 0), nSlot);
	if (IsDouble())
		StartVoice(VoiceOf(nSlot, 1), nSlot);
}

void CCZ101Core::ReleaseNote(unsigned nSlot)
{
	TNote& Note = m_Notes[nSlot];
	Note.bKeyOn = false;
	Note.bSustained = false;
	Note.nAge = ++m_nAge;

	ReleaseVoice(VoiceOf(nSlot, 0));
	if (IsDouble())
		ReleaseVoice(VoiceOf(nSlot, 1));
}

void CCZ101Core::ControlChange(uint8_t nCC, uint8_t nValue)
{
	switch (nCC)
	{
		case 1: m_nModWheel = nValue; break;
		case 7: m_nVolume = nValue; break;
		case 11: m_nExpression = nValue; break;
		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				for (unsigned s = 0; s < ChipVoices; ++s)
					if (m_Notes[s].bSustained)
						ReleaseNote(s);
			break;
		case 70: m_nKnobVelocity = nValue; break;
		case 71: m_nKnobDCWRate = nValue; break;
		case 72: m_nKnobRelease = nValue; break;
		case 73: m_nKnobAttack = nValue; break;
		case 74: m_nKnobDCW = nValue; break;
		case 76: m_nKnobVibRate = nValue; break;
		case 77: m_nKnobVibDepth = nValue; break;
		case 94: m_nKnobDetune = nValue; break;
		case 120: // all sound off
			AllSoundOff();
			break;
		case 123: // all notes off
			m_bSustain = false;
			for (unsigned s = 0; s < ChipVoices; ++s)
				if (m_Notes[s].bKeyOn)
					ReleaseNote(s);
			break;
		case 121: // reset controllers
			m_nBend = 0;
			m_nModWheel = 0;
			m_nExpression = 127;
			m_bSustain = false;
			for (unsigned s = 0; s < ChipVoices; ++s)
				if (m_Notes[s].bSustained)
					ReleaseNote(s);
			break;
		default:
			break;
	}

	// hlasitost a expression: 40·log10 (GM)
	const float g = static_cast<float>(m_nVolume * m_nExpression) / (127.0f * 127.0f);
	m_nGain = g * g * OutScale;
}

void CCZ101Core::SilenceVoices()
{
	// DCA nejvyšší rychlostí na 0 (asi 2 ms), noty pryč
	for (unsigned v = 0; v < ChipVoices; ++v)
	{
		m_Chip.write(static_cast<uint8_t>(0x00 + v), 0x8000 | 0x7F00 | 0x80);
		m_Voices[v].bActive = false;
	}
	memset(m_Notes, 0, sizeof(m_Notes));
	m_bSustain = false;
}

void CCZ101Core::AllSoundOff()
{
	SilenceVoices();
	// i dozvuk v historii převzorkovače
	memset(m_In, 0, sizeof(m_In));
}

unsigned CCZ101Core::GetActiveVoices() const
{
	unsigned n = 0;
	for (unsigned v = 0; v < ChipVoices; ++v)
		if (m_Voices[v].bActive)
			++n;
	return n;
}

// --- Obálky (náhrada firmwaru) -----------------------------------------------

void CCZ101Core::StartVoice(unsigned nVoice, unsigned nSlot)
{
	TVoice& Voice = m_Voices[nVoice];
	const TNote& Note = m_Notes[nSlot];
	Voice.bActive = true;
	Voice.bReleased = false;
	Voice.nSlot = static_cast<uint8_t>(nSlot);
	Voice.nNote = Note.nNote;
	Voice.nVelocity = Note.nVelocity;

	m_Chip.write(static_cast<uint8_t>(0x68 + nVoice), WaveRegister(nVoice));
	Voice.nPitchReg = VoicePitch(nVoice, 0);
	m_Chip.write(static_cast<uint8_t>(0x60 + nVoice), Voice.nPitchReg);
	m_Chip.write(static_cast<uint8_t>(0x98 + nVoice), 0); // fáze od začátku (jako CZ-101)
	for (unsigned e = 0; e < EnvCount; ++e)
		WriteStep(nVoice, e, 0);
}

void CCZ101Core::ReleaseVoice(unsigned nVoice)
{
	TVoice& Voice = m_Voices[nVoice];
	if (!Voice.bActive || Voice.bReleased)
		return;
	Voice.bReleased = true;

	for (unsigned e = 0; e < EnvCount; ++e)
	{
		const TCZ101Env& Env = EnvOf(nVoice, e);
		const TEnvState& State = Voice.Env[e];
		if (Env.nSustain != NoSustain && Env.nSustain < Env.nEnd)
		{
			// skok na krok za výdrží (i před jejím dosažením)
			if (State.nStep <= Env.nSustain)
				WriteStep(nVoice, e, static_cast<uint8_t>(Env.nSustain + 1));
		}
		else if (e == EnvDCA)
			WriteStep(nVoice, e, StepRelease);
	}
}

void CCZ101Core::WriteStep(unsigned nVoice, unsigned nEnv, uint8_t nStep)
{
	TVoice& Voice = m_Voices[nVoice];
	const TCZ101Env& Env = EnvOf(nVoice, nEnv);
	const TCZ101Line& Line = LineOf(nVoice);
	TEnvState& State = Voice.Env[nEnv];
	const bool bRelease = nStep == StepRelease;
	const uint8_t nEnd = Env.nEnd & 7;
	if (!bRelease && nStep > nEnd)
		nStep = static_cast<uint8_t>(nEnd);
	State.nStep = nStep;

	int nRate = bRelease ? Env.Rate[nEnd] : Env.Rate[nStep];
	int nLevel = bRelease ? 0 : Env.Level[nStep];
	const bool bAfterSustain = bRelease || (Env.nSustain != NoSustain && nStep > Env.nSustain);
	const int nKey = static_cast<int>(Voice.nNote) - 36; // od C2

	if (nEnv == EnvDCA)
	{
		const int nSlope = DCAKeyFollow[Line.nKeyFollowDCA > 9 ? 9 : Line.nKeyFollowDCA];
		nRate += nSlope * nKey / 192;
		nRate += ((bAfterSustain ? 64 - m_nKnobRelease : 64 - m_nKnobAttack)) / 2;
		if (Voice.bReleased && nStep == nEnd)
			nLevel = 0; // poslední krok po uvolnění končí v tichu
		else if (nLevel > 0)
		{
			if (nKey > 0)
				nLevel -= nSlope * nKey / 384;
			// velocity: citlivost 127 = až 40 kroků (asi 24 dB); knob, nebo citlivost
			// DCA z tónu CZ-1 (0–15), platí větší z nich
			const int nTone = Line.nVelocityDCA * 127 / 15;
			const int nSense = m_nKnobVelocity > nTone ? m_nKnobVelocity : nTone;
			nLevel -= nSense * (127 - Voice.nVelocity) * 40 / (127 * 127);
			nLevel = Clamp(nLevel, 1, 127);
		}
	}
	else if (nEnv == EnvDCW)
	{
		const int nSlope = DCWKeyFollow[Line.nKeyFollowDCW > 9 ? 9 : Line.nKeyFollowDCW];
		// strmost 255 = DCW na nule o 4 oktávy nad C2, pod C2 až 1,25×
		const int nScale = Clamp(256 * 48 - nSlope * nKey, 0, 256 * 60);
		nLevel = nLevel * nScale / (256 * 48);
		nLevel = nLevel * m_nKnobDCW / 64;
		nRate += (m_nKnobDCWRate - 64) / 2;
	}
	nRate = Clamp(nRate, 0, 127);
	nLevel = Clamp(nLevel, 0, 127);

	const bool bLast = bRelease || nStep >= nEnd;
	const bool bHold = bLast || (nStep == Env.nSustain && !Voice.bReleased);
	State.bStopped = bLast;

	uint32_t nTarget;
	uint8_t nReg;
	if (nEnv == EnvDCA)
	{
		nTarget = static_cast<uint32_t>(nLevel) << 18;
		nReg = 0x00;
	}
	else if (nEnv == EnvDCW)
	{
		nTarget = static_cast<uint32_t>(nLevel) << 19;
		nReg = 0x20;
	}
	else
	{
		// DCO: bit 6 = jednotky 2 půltóny, jinak 6,25 centu
		nTarget = static_cast<uint32_t>(nLevel & 0x3F) << ((nLevel & 0x40) ? 21 : 16);
		nReg = 0x10;
	}
	const bool bDown = nTarget < m_Chip.env_current(static_cast<int>(nEnv), static_cast<int>(nVoice));

	const uint16_t nValue =
		static_cast<uint16_t>((bDown ? 0x8000 : 0) | nRate << 8 | (bHold ? 0x80 : 0) | nLevel);
	m_Chip.write(static_cast<uint8_t>(nReg + nVoice), nValue);
}

void CCZ101Core::PollEnvelopes()
{
	for (unsigned v = 0; v < ChipVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (!Voice.bActive)
			continue;
		for (unsigned e = 0; e < EnvCount; ++e)
		{
			if (!m_Chip.env_done(static_cast<int>(e), static_cast<int>(v)))
				continue;
			const TEnvState& State = Voice.Env[e];
			if (!State.bStopped)
				WriteStep(v, e, static_cast<uint8_t>(State.nStep + 1));
		}
	}
}

// --- Ladění a vibrato ----------------------------------------------------------

uint16_t CCZ101Core::VoicePitch(unsigned nVoice, int nVibrato) const
{
	const TVoice& Voice = m_Voices[nVoice];
	// MIDI 69 (A4) = nota čipu 62, jednotky 1/512 půltónu
	int nPitch = (static_cast<int>(Voice.nNote) + 12 * m_Tone.nOctave - 7) * 512 + m_nTune;
	if (IsDouble() && !(nVoice & 1))
		nPitch += m_Tone.nDetune * 512 + m_Tone.nFine * 8 + (m_nKnobDetune - 64) * 4;
	nPitch += m_nBend * static_cast<int>(m_nBendRange) * 512 / 8192;
	nPitch += nVibrato;
	return static_cast<uint16_t>(Clamp(nPitch, 1, 65535));
}

void CCZ101Core::ControlTick()
{
	// vibrato: kmitočet ≈ hodnota firmwaru · 5/1024 Hz, hloubka = hodnota v 1/512
	// půltónu, zpoždění ≈ 8 ms na jednotku (odhady, viz TODO_CZ101.md)
	const int nRateIndex = Clamp(m_Tone.nVibRate + m_nKnobVibRate - 64, 0, 99);
	const int nDepthIndex = m_Tone.nVibDepth + m_nKnobVibDepth - 64;
	int nDepth = nDepthIndex <= 0 ? 0 : CZ101Tone::VibratoDepth(static_cast<unsigned>(Clamp(nDepthIndex, 0, 99)));
	nDepth += m_nModWheel * 2; // kolečko: až půl půltónu
	const unsigned nDelayTicks =
		CZ101Tone::VibratoDelay(m_Tone.nVibDelay) * 8u * (NativeRate / 1000u) / TickSamples;

	const float nFreq = CZ101Tone::VibratoRate(static_cast<unsigned>(nRateIndex)) * (5.0f / 1024.0f);
	m_nLFOPhase += static_cast<uint32_t>(nFreq * (4294967296.0f * TickSamples / NativeRate));
	const float p = static_cast<float>(m_nLFOPhase) * (1.0f / 4294967296.0f);
	float nWave;
	switch (m_Tone.nVibWave & 3)
	{
		case 1: nWave = 2.0f * p - 1.0f; break;          // pila nahoru
		case 2: nWave = 1.0f - 2.0f * p; break;          // pila dolů
		case 3: nWave = p < 0.5f ? 1.0f : -1.0f; break;  // obdélník
		default: nWave = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break; // trojúhelník
	}
	const int nVibrato = static_cast<int>(nWave * static_cast<float>(nDepth));

	for (unsigned s = 0; s < ChipVoices; ++s)
		if (m_Notes[s].bUsed)
			++m_Notes[s].nTicks;

	for (unsigned v = 0; v < ChipVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (!Voice.bActive)
			continue;

		// konec dozvuku: DCA po uvolnění skončila na nule
		if (Voice.bReleased && Voice.Env[EnvDCA].bStopped && m_Chip.env_current(EnvDCA, static_cast<int>(v)) == 0)
		{
			Voice.bActive = false;
			continue;
		}

		const bool bVibrato = m_Notes[Voice.nSlot].nTicks >= nDelayTicks || m_nModWheel;
		const uint16_t nPitch = VoicePitch(v, bVibrato ? nVibrato : 0);
		if (nPitch != Voice.nPitchReg)
		{
			Voice.nPitchReg = nPitch;
			m_Chip.write(static_cast<uint8_t>(0x60 + v), nPitch);
		}
	}

	// nota bez znějících hlasů je volná
	for (unsigned s = 0; s < ChipVoices; ++s)
	{
		TNote& Note = m_Notes[s];
		if (!Note.bUsed || Note.bKeyOn)
			continue;
		const bool bLine2 = IsDouble();
		if (!m_Voices[VoiceOf(s, 0)].bActive && !(bLine2 && m_Voices[VoiceOf(s, 1)].bActive))
			Note.bUsed = false;
	}
}

// --- Převzorkování ---------------------------------------------------------

void CCZ101Core::InitResampler()
{
	const double nIn = NativeRate, nOut = m_nSampleRate;
	const double nCutoff = CutoffFactor * (nIn < nOut ? nIn : nOut) / nIn; // v násobcích vstupního kmitočtu
	const double nHalf = Taps / 2;
	const double nNorm = BesselI0(KaiserBeta);

	for (unsigned p = 0; p <= Phases; ++p)
	{
		const double f = static_cast<double>(p) / Phases;
		double nSum = 0.0;
		double Coef[Taps];
		for (unsigned k = 0; k < Taps; ++k)
		{
			// vzdálenost vzorku i-(H-1)+k od výstupního času i+f
			const double x = (static_cast<double>(k) - (nHalf - 1)) - f;
			const double a = 2.0 * nCutoff * x;
			const double nSinc = fabs(a) < 1e-9 ? 1.0 : sin(Pi * a) / (Pi * a);
			const double w = x / nHalf;
			const double nWin = fabs(w) >= 1.0 ? 0.0 : BesselI0(KaiserBeta * sqrt(1.0 - w * w)) / nNorm;
			Coef[k] = nSinc * nWin;
			nSum += Coef[k];
		}
		for (unsigned k = 0; k < Taps; ++k)
			m_Coef[p][k] = static_cast<float>(Coef[k] / nSum);
	}

	memset(m_In, 0, sizeof(m_In));
	m_nFill = Taps / 2 - 1;
	m_nPos = static_cast<uint64_t>(Taps / 2 - 1) << 32;
	m_nStep = (static_cast<uint64_t>(NativeRate) << 32) / m_nSampleRate;
}

float CCZ101Core::NextInput()
{
	const float nSample = static_cast<float>(m_Chip.generate()) * m_nGain;
	PollEnvelopes();
	if (++m_nTickCount >= TickSamples)
	{
		m_nTickCount = 0;
		ControlTick();
	}
	return nSample;
}

void CCZ101Core::Render(float* pOut, size_t nFrames)
{
	constexpr unsigned H = Taps / 2;
	constexpr size_t Chunk = 256;
	while (nFrames)
	{
		const size_t nCount = nFrames < Chunk ? nFrames : Chunk;
		for (size_t f = 0; f < nCount; ++f)
		{
			const unsigned i = static_cast<unsigned>(m_nPos >> 32);
			while (i + H >= m_nFill && m_nFill < InCap)
				m_In[m_nFill++] = NextInput();

			const uint32_t nFrac = static_cast<uint32_t>(m_nPos);
			const unsigned p = nFrac >> 25; // 7 bitů = 128 fází
			const float w = static_cast<float>((nFrac >> 9) & 0xFFFF) * (1.0f / 65536.0f);
			const float* c0 = m_Coef[p];
			const float* c1 = m_Coef[p + 1];
			const float* x = &m_In[i - (H - 1)];
			float y = 0.0f;
			for (unsigned k = 0; k < Taps; ++k)
				y += (c0[k] + w * (c1[k] - c0[k])) * x[k];

			// potlačení stejnosměrné složky (okna a pulsy CZ ji mají, výstup CZ je střídavý)
			const float nOut = y - m_nDCIn + DCPole * m_nDCOut;
			m_nDCIn = y;
			m_nDCOut = nOut;
			*pOut++ = nOut;
			*pOut++ = nOut;
			m_nPos += m_nStep;
		}
		nFrames -= nCount;

		// spotřebované vstupní vzorky pryč (zůstane historie H-1)
		const unsigned i = static_cast<unsigned>(m_nPos >> 32);
		if (i > H - 1)
		{
			const unsigned nDrop = i - (H - 1);
			const unsigned nKeep = m_nFill > nDrop ? m_nFill - nDrop : 0;
			memmove(m_In, m_In + nDrop, nKeep * sizeof(float));
			m_nFill = nKeep;
			m_nPos -= static_cast<uint64_t>(nDrop) << 32;
		}
	}
}
