//
// tx81zcore.cpp
//
// ACRSynth: engine TX81Z – MIDI vrstva nad registry YM2414 (OPZ) / YM2164 (OPP)
// emulovanými knihovnou ymfm (external/ymfm, Aaron Giles, BSD-3) a převzorkování
// z nativního kmitočtu čipu (popis v tx81zcore.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/tx81z/tx81zcore.h"

#include <math.h>
#include <new>
#include <string.h>

#include "ymfm_opm.h"
#include "ymfm_opz.h"

// Rozhraní emulovaného čipu
class CTX81ZChipEmu
{
public:
	virtual ~CTX81ZChipEmu() {}
	virtual void Write(uint8_t nAddr, uint8_t nData) = 0;
	virtual void Generate(float& l, float& r) = 0;
	virtual unsigned SampleRate() const = 0;
};

namespace
{
	constexpr uint32_t ClockOPZ = 3579545; // TX81Z, DX11
	constexpr uint32_t ClockOPP = 4000000; // FB-01

	template <typename T>
	class TTX81ZEmu : public CTX81ZChipEmu, public ymfm::ymfm_interface
	{
	public:
		TTX81ZEmu(uint32_t nClock) : m_Chip(*this), m_nRate(0)
		{
			m_Chip.reset();
			m_nRate = m_Chip.sample_rate(nClock);
		}

		virtual void Write(uint8_t nAddr, uint8_t nData) override
		{
			m_Chip.write(0, nAddr);
			m_Chip.write(1, nData);
		}

		virtual void Generate(float& l, float& r) override
		{
			m_Chip.generate(&m_Out, 1);
			constexpr float Scale = 1.0f / 32768.0f;
			l = static_cast<float>(m_Out.data[0]) * Scale;
			r = static_cast<float>(m_Out.data[1]) * Scale;
		}

		virtual unsigned SampleRate() const override { return m_nRate; }

	private:
		T m_Chip;
		typename T::output_data m_Out;
		unsigned m_nRate;
	};

	template <typename T> inline T Clamp(T n, T nMin, T nMax) { return n < nMin ? nMin : n > nMax ? nMax : n; }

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
	constexpr double CutoffFactor = 0.43; // střed přechodu = 0,43 × menší z kmitočtů (20,6 kHz při 48 kHz)
}

CTX81ZCore::CTX81ZCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_Chip(TTX81ZChip::OPZ),
	  m_pEmu(nullptr),
	  m_nNativeRate(0),
	  m_nTune(0.0f),
	  m_nAge(0),
	  m_nHeldMono(0),
	  m_nBend(0),
	  m_nVolume(100),
	  m_nExpression(127),
	  m_nModWheel(0),
	  m_bSustain(false),
	  m_nKnobAlg(64),
	  m_nKnobFB(64),
	  m_nKnobMod(64),
	  m_nKnobAttack(64),
	  m_nKnobDecay(64),
	  m_nKnobRelease(64),
	  m_nKnobLFORate(64),
	  m_nKnobLFODepth(64),
	  m_nFill(0),
	  m_nPos(0),
	  m_nStep(0),
	  m_nFifoRead(0),
	  m_nFifoCount(0)
{
	memset(m_Notes, 0, sizeof(m_Notes));
	TX81ZBank::GetBuiltin(TTX81ZChip::OPZ, 0, m_Voice);
}

CTX81ZCore::~CTX81ZCore()
{
	delete m_pEmu;
}

bool CTX81ZCore::SetChip(TTX81ZChip Chip)
{
	delete m_pEmu;
	m_pEmu = nullptr;
	m_Chip = Chip;

	if (Chip == TTX81ZChip::OPZ)
	{
		m_pEmu = new (std::nothrow) TTX81ZEmu<ymfm::ym2414>(ClockOPZ);
		m_nTune = 0.0f;
	}
	else
	{
		m_pEmu = new (std::nothrow) TTX81ZEmu<ymfm::ym2164>(ClockOPP);
		// tabulka kódů not OPM platí pro 3,579545 MHz; 4 MHz hraje o ~1,92 půltónu výš
		m_nTune = static_cast<float>(-12.0 * log(static_cast<double>(ClockOPP) / ClockOPZ) / log(2.0));
	}
	if (!m_pEmu)
		return false;

	m_nNativeRate = m_pEmu->SampleRate();
	InitResampler();

	memset(m_Notes, 0, sizeof(m_Notes));
	m_nHeldMono = 0;
	// výstup čipu: šum vypnutý, druhé LFO OPZ nepoužité
	Write(0x0F, 0x00);
	if (Chip == TTX81ZChip::OPZ)
	{
		Write(0x16, 0x00);
		Write(0x17, 0x00);
		Write(0x17, 0x80);
	}
	SetVoice(m_Voice);
	return true;
}

void CTX81ZCore::SetVoice(const TTX81ZVoice& Voice)
{
	m_Voice = Voice;
	if (!m_pEmu)
		return;

	// znějící noty utlumit, nový hlas do všech kanálů
	for (unsigned ch = 0; ch < Channels; ++ch)
	{
		if (m_Notes[ch].bKeyOn)
			KeyOn(ch, false);
		m_Notes[ch].bKeyOn = m_Notes[ch].bSustained = false;
		for (unsigned s = 0; s < 4; ++s)
			Write(static_cast<uint8_t>(0x60 + ch + 8 * s), 127);
	}
	m_nHeldMono = 0;
	WriteGlobals();
	for (unsigned ch = 0; ch < Channels; ++ch)
		LoadPatch(ch);
}

// --- MIDI ------------------------------------------------------------------

void CTX81ZCore::ShortMessage(uint32_t nMessage)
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
			for (unsigned ch = 0; ch < Channels; ++ch)
				if (m_Notes[ch].bUsed)
					UpdatePitch(ch);
			break;
		default:
			break;
	}
}

void CTX81ZCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	if (m_Voice.nMono)
	{
		// mono: poslední nota má přednost, předchozí drží zásobník
		unsigned j = 0;
		for (unsigned i = 0; i < m_nHeldMono; ++i)
			if (m_HeldMono[i] != nNote)
				m_HeldMono[j++] = m_HeldMono[i];
		m_nHeldMono = j;
		if (m_nHeldMono == sizeof(m_HeldMono))
		{
			memmove(m_HeldMono, m_HeldMono + 1, sizeof(m_HeldMono) - 1);
			--m_nHeldMono;
		}
		m_HeldMono[m_nHeldMono++] = nNote;
		StartNote(0, nNote, nVelocity);
		return;
	}

	// stejná nota znovu: tentýž kanál, jinak volný nebo nejstarší
	int nCh = -1;
	for (unsigned ch = 0; ch < Channels; ++ch)
		if (m_Notes[ch].bUsed && m_Notes[ch].nNote == nNote)
			nCh = static_cast<int>(ch);
	if (nCh < 0)
		nCh = AllocateChannel();
	StartNote(static_cast<unsigned>(nCh), nNote, nVelocity);
}

void CTX81ZCore::NoteOff(uint8_t nNote)
{
	if (m_Voice.nMono)
	{
		unsigned j = 0;
		for (unsigned i = 0; i < m_nHeldMono; ++i)
			if (m_HeldMono[i] != nNote)
				m_HeldMono[j++] = m_HeldMono[i];
		m_nHeldMono = j;

		TNote& Note = m_Notes[0];
		if (!Note.bKeyOn || Note.nNote != nNote)
			return;
		if (m_nHeldMono)
		{
			// návrat na drženou notu bez nového úhozu (legato)
			Note.nNote = m_HeldMono[m_nHeldMono - 1];
			UpdatePitch(0);
			UpdateLevels(0);
		}
		else if (m_bSustain)
			Note.bSustained = true;
		else
			ReleaseNote(0);
		return;
	}

	for (unsigned ch = 0; ch < Channels; ++ch)
	{
		TNote& Note = m_Notes[ch];
		if (!Note.bKeyOn || Note.nNote != nNote || Note.bSustained)
			continue;
		if (m_bSustain)
			Note.bSustained = true;
		else
			ReleaseNote(ch);
	}
}

int CTX81ZCore::AllocateChannel()
{
	// volný = uvolněný nejdřív (dozvuk nejtišší), jinak nejstarší znějící
	int nFree = -1, nOldest = 0;
	for (unsigned ch = 0; ch < Channels; ++ch)
	{
		const TNote& Note = m_Notes[ch];
		if (!Note.bKeyOn && !Note.bSustained)
		{
			if (nFree < 0 || Note.nAge < m_Notes[nFree].nAge)
				nFree = static_cast<int>(ch);
		}
		if (Note.nAge < m_Notes[nOldest].nAge)
			nOldest = static_cast<int>(ch);
	}
	return nFree >= 0 ? nFree : nOldest;
}

void CTX81ZCore::StartNote(unsigned nCh, uint8_t nNote, uint8_t nVelocity)
{
	TNote& Note = m_Notes[nCh];
	if (Note.bKeyOn)
	{
		// opakovaný úhoz: čip musí vidět vypnutý klíč aspoň jeden vzorek
		KeyOn(nCh, false);
		StepChip(2);
	}
	Note.bUsed = true;
	Note.bSustained = false;
	Note.nNote = nNote;
	Note.nVelocity = nVelocity;
	Note.nAge = ++m_nAge;
	UpdatePitch(nCh);
	UpdateLevels(nCh);
	KeyOn(nCh, true);
}

void CTX81ZCore::ReleaseNote(unsigned nCh)
{
	TNote& Note = m_Notes[nCh];
	Note.bSustained = false;
	Note.nAge = ++m_nAge;
	KeyOn(nCh, false);
}

void CTX81ZCore::ControlChange(uint8_t nCC, uint8_t nValue)
{
	bool bPatch = false, bLevels = false, bGlobals = false;
	switch (nCC)
	{
		case 1: m_nModWheel = nValue; bGlobals = true; break;
		case 7: m_nVolume = nValue; bLevels = true; break;
		case 11: m_nExpression = nValue; bLevels = true; break;
		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				for (unsigned ch = 0; ch < Channels; ++ch)
					if (m_Notes[ch].bSustained)
						ReleaseNote(ch);
			break;
		case 70: m_nKnobAlg = nValue; bPatch = true; break;
		case 71: m_nKnobFB = nValue; bPatch = true; break;
		case 72: m_nKnobRelease = nValue; bPatch = true; break;
		case 73: m_nKnobAttack = nValue; bPatch = true; break;
		case 74: m_nKnobMod = nValue; bLevels = true; break;
		case 75: m_nKnobDecay = nValue; bPatch = true; break;
		case 76: m_nKnobLFORate = nValue; bGlobals = true; break;
		case 77: m_nKnobLFODepth = nValue; bGlobals = true; break;
		case 120: // all sound off
		case 123: // all notes off
			if (nCC == 120)
				AllSoundOff();
			else
			{
				m_bSustain = false;
				m_nHeldMono = 0;
				for (unsigned ch = 0; ch < Channels; ++ch)
					if (m_Notes[ch].bKeyOn)
						ReleaseNote(ch);
			}
			break;
		case 121: // reset controllers
			m_nBend = 0;
			m_nModWheel = 0;
			m_nExpression = 127;
			m_bSustain = false;
			for (unsigned ch = 0; ch < Channels; ++ch)
			{
				if (m_Notes[ch].bSustained)
					ReleaseNote(ch);
				if (m_Notes[ch].bUsed)
					UpdatePitch(ch);
			}
			bLevels = bGlobals = true;
			break;
		default:
			break;
	}

	if (bGlobals)
		WriteGlobals();
	if (bPatch)
		for (unsigned ch = 0; ch < Channels; ++ch)
			LoadPatch(ch);
	if (bPatch || bLevels)
		for (unsigned ch = 0; ch < Channels; ++ch)
			if (m_Notes[ch].bUsed)
				UpdateLevels(ch);
}

void CTX81ZCore::AllSoundOff()
{
	m_bSustain = false;
	m_nHeldMono = 0;
	if (!m_pEmu)
		return;
	for (unsigned ch = 0; ch < Channels; ++ch)
	{
		if (m_Notes[ch].bKeyOn)
			KeyOn(ch, false);
		m_Notes[ch].bUsed = m_Notes[ch].bKeyOn = m_Notes[ch].bSustained = false;
		for (unsigned s = 0; s < 4; ++s)
			Write(static_cast<uint8_t>(0x60 + ch + 8 * s), 127);
	}
	// i dozvuk v historii převzorkovače (16 vstupních vzorků)
	memset(m_In, 0, sizeof(m_In));
	m_nFifoRead = m_nFifoCount = 0;
}

unsigned CTX81ZCore::GetActiveVoices() const
{
	unsigned n = 0;
	for (unsigned ch = 0; ch < Channels; ++ch)
		if (m_Notes[ch].bKeyOn || m_Notes[ch].bSustained)
			++n;
	return n;
}

// --- Registry --------------------------------------------------------------

void CTX81ZCore::Write(uint8_t nAddr, uint8_t nData)
{
	m_pEmu->Write(nAddr, nData);
}

int CTX81ZCore::EffectiveAlgorithm() const
{
	return Clamp(m_Voice.nAlgorithm + (m_nKnobAlg - 64) / 16, 0, 7);
}

int CTX81ZCore::EffectiveFeedback() const
{
	return Clamp(m_Voice.nFeedback + (m_nKnobFB - 64) / 16, 0, 7);
}

uint8_t CTX81ZCore::Reg20(unsigned nCh) const
{
	const uint8_t nConnect = static_cast<uint8_t>(EffectiveFeedback() << 3 | EffectiveAlgorithm());
	if (m_Chip == TTX81ZChip::OPZ)
		// bit 7 = pravý výstup, bit 6 = klíč (ymfm: 1 = stisknutý)
		return static_cast<uint8_t>(0x80 | (m_Notes[nCh].bKeyOn ? 0x40 : 0x00) | nConnect);
	return static_cast<uint8_t>(0xC0 | nConnect); // OPM: L + P
}

void CTX81ZCore::WriteGlobals()
{
	if (!m_pEmu)
		return;
	const int nSpeed = Clamp(m_Voice.nLFOSpeed + (m_nKnobLFORate - 64) * 2, 0, 255);
	const int nPMD = Clamp(m_Voice.nPMD + (m_nKnobLFODepth - 64) * 2 + m_Voice.nMWPitch * m_nModWheel / 127, 0, 127);
	const int nAMD = Clamp(m_Voice.nAMD + m_Voice.nMWAmp * m_nModWheel / 127, 0, 127);
	Write(0x18, static_cast<uint8_t>(nSpeed));
	Write(0x19, static_cast<uint8_t>(nAMD));
	Write(0x19, static_cast<uint8_t>(0x80 | nPMD));
	if (m_Chip == TTX81ZChip::OPZ)
		Write(0x1B, static_cast<uint8_t>((m_Voice.nLFOSync & 1) << 4 | (m_Voice.nLFOWave & 3)));
	else
		Write(0x1B, static_cast<uint8_t>(m_Voice.nLFOWave & 3));
}

void CTX81ZCore::LoadPatch(unsigned nCh)
{
	const bool bOPZ = m_Chip == TTX81ZChip::OPZ;
	const int nAttack = (m_nKnobAttack - 64) / 4;
	const int nDecay = (m_nKnobDecay - 64) / 4;
	const int nRelease = (m_nKnobRelease - 64) / 8;

	for (unsigned s = 0; s < 4; ++s)
	{
		const TTX81ZOperator& Op = m_Voice.Op[s];
		const uint8_t r = static_cast<uint8_t>(nCh + 8 * s);
		const bool bFix = bOPZ && Op.nFix;

		Write(0x40 + r, static_cast<uint8_t>(bFix ? (Op.nFixRange << 4 | Op.nFixFreq) : (Op.nDT1 << 4 | Op.nMul)));
		Write(0x80 + r, static_cast<uint8_t>(Op.nKSR << 6 | (bFix ? 0x20 : 0) | Clamp(Op.nAR - nAttack, 0, 31)));
		Write(0xA0 + r, static_cast<uint8_t>(Op.nAME << 7 | Clamp(Op.nD1R - nDecay, 0, 31)));
		Write(0xC0 + r, static_cast<uint8_t>(Op.nDT2 << 6 | Clamp(Op.nD2R - nDecay, 0, 31)));
		WriteE0(nCh, s, static_cast<uint8_t>(Op.nSL << 4 | Clamp(Op.nRR - nRelease, 0, 15)));
	}
	Write(static_cast<uint8_t>(0x20 + nCh), Reg20(nCh));
	Write(static_cast<uint8_t>(0x38 + nCh), static_cast<uint8_t>((m_Voice.nPMS & 7) << 4 | (m_Voice.nAMS & 3)));
	UpdatePitch(nCh);
}

void CTX81ZCore::WriteE0(unsigned nCh, unsigned nSlot, uint8_t nE0)
{
	const uint8_t r = static_cast<uint8_t>(nCh + 8 * nSlot);
	if (m_Chip == TTX81ZChip::OPZ)
	{
		// OPZ (ymfm): zápis 0x08 (výběr kanálu pro klíč) obnoví SL/RR a EG shift /
		// reverb z „presetové“ paměti čipu; ta se plní zápisy E0 a C0 (bit 5) po
		// alternativním zápisu 0x40 (bit 7 = vlna + fine). Proto vždy tato trojice.
		const TTX81ZOperator& Op = m_Voice.Op[nSlot];
		const uint8_t nFine = (Op.nFix && Op.nFixFreq == 0) ? (Op.nFine & 7) : Op.nFine;
		Write(0x40 + r, static_cast<uint8_t>(0x80 | (Op.nWave & 7) << 4 | nFine));
		Write(0xC0 + r, static_cast<uint8_t>((Op.nEGShift & 3) << 6 | 0x20 | (m_Voice.nReverb & 7)));
	}
	Write(0xE0 + r, nE0);
}

void CTX81ZCore::UpdateLevels(unsigned nCh)
{
	const TNote& Note = m_Notes[nCh];
	const uint8_t nCarriers = TX81ZBank::CarrierMask(static_cast<uint8_t>(EffectiveAlgorithm()));

	// hlasitost a expression: 40·log10 (GM) v krocích TL 0,75 dB
	int nVolumeTL = 127;
	const int nGain = m_nVolume * m_nExpression;
	if (nGain > 0)
		nVolumeTL = Clamp(static_cast<int>(-40.0f * log10f(nGain / (127.0f * 127.0f)) / 0.75f + 0.5f), 0, 127);
	const int nModOffset = (64 - m_nKnobMod) / 2;

	for (unsigned s = 0; s < 4; ++s)
	{
		const TTX81ZOperator& Op = m_Voice.Op[s];
		int nTL = Op.nTL;
		// velocity: citlivost 7 = až 36 kroků (27 dB)
		nTL += Op.nVelSens * (127 - Note.nVelocity) * 36 / (7 * 127);
		// útlum k vyšším tónům od C2: hloubka 99 = 40 kroků na C8
		if (Note.nNote > 36)
			nTL += Op.nLevelScale * (Note.nNote - 36) * 40 / (99 * 72);
		if (Op.nTL >= 127)
			nTL = 127; // vypnutý operátor
		else if (nCarriers & (1 << s))
			nTL += nVolumeTL;
		else
			nTL += nModOffset;
		Write(static_cast<uint8_t>(0x60 + nCh + 8 * s), static_cast<uint8_t>(Clamp(nTL, 0, 127)));
	}
}

void CTX81ZCore::UpdatePitch(unsigned nCh)
{
	const TNote& Note = m_Notes[nCh];
	// u = půltóny od C#0 kódu not OPM; MIDI 69 (A4) = oktáva 4, A = 440 Hz při 3,579545 MHz
	const float nPitch = Note.nNote + m_Voice.nTranspose + m_nBend * m_Voice.nPBRange / 8192.0f + m_nTune;
	const float u = Clamp(nPitch - 13.0f, 0.0f, 95.99f);
	const int nSemi = static_cast<int>(u);
	const int nOct = nSemi / 12, nNote = nSemi % 12;
	const int nKF = static_cast<int>((u - nSemi) * 64.0f);
	const uint8_t nKC = static_cast<uint8_t>(nOct << 4 | (nNote + nNote / 3));
	Write(static_cast<uint8_t>(0x28 + nCh), nKC);
	Write(static_cast<uint8_t>(0x30 + nCh), static_cast<uint8_t>(nKF << 2 | (m_Chip == TTX81ZChip::OPZ ? 1 : 0)));
}

void CTX81ZCore::KeyOn(unsigned nCh, bool bOn)
{
	m_Notes[nCh].bKeyOn = bOn;
	if (m_Chip == TTX81ZChip::OPZ)
	{
		// klíč OPZ: zápis 0x20+k platí jen pro kanál vybraný registrem 0x08
		Write(0x08, static_cast<uint8_t>(nCh));
		Write(static_cast<uint8_t>(0x20 + nCh), Reg20(nCh));
	}
	else
		Write(0x08, static_cast<uint8_t>((bOn ? 0x78 : 0x00) | nCh));
}

// --- Převzorkování ---------------------------------------------------------

void CTX81ZCore::InitResampler()
{
	const double nIn = m_nNativeRate, nOut = m_nSampleRate;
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
	m_nStep = (static_cast<uint64_t>(m_nNativeRate) << 32) / m_nSampleRate;
	m_nFifoRead = m_nFifoCount = 0;
}

void CTX81ZCore::StepChip(unsigned nSamples)
{
	for (unsigned i = 0; i < nSamples; ++i)
	{
		float l, r;
		m_pEmu->Generate(l, r);
		if (m_nFifoCount < FifoCap)
		{
			const unsigned n = (m_nFifoRead + m_nFifoCount) % FifoCap;
			m_Fifo[n][0] = l;
			m_Fifo[n][1] = r;
			++m_nFifoCount;
		}
	}
}

void CTX81ZCore::NextInput(float& l, float& r)
{
	if (m_nFifoCount)
	{
		l = m_Fifo[m_nFifoRead][0];
		r = m_Fifo[m_nFifoRead][1];
		m_nFifoRead = (m_nFifoRead + 1) % FifoCap;
		--m_nFifoCount;
		return;
	}
	m_pEmu->Generate(l, r);
}

void CTX81ZCore::Render(float* pOut, size_t nFrames)
{
	if (!m_pEmu)
	{
		memset(pOut, 0, nFrames * 2 * sizeof(float));
		return;
	}

	constexpr unsigned H = Taps / 2;
	constexpr size_t Chunk = 256;
	while (nFrames)
	{
		const size_t nCount = nFrames < Chunk ? nFrames : Chunk;
		for (size_t f = 0; f < nCount; ++f)
		{
			const unsigned i = static_cast<unsigned>(m_nPos >> 32);
			while (i + H >= m_nFill && m_nFill < InCap)
			{
				NextInput(m_In[0][m_nFill], m_In[1][m_nFill]);
				++m_nFill;
			}

			const uint32_t nFrac = static_cast<uint32_t>(m_nPos);
			const unsigned p = nFrac >> 25; // 7 bitů = 128 fází
			const float w = static_cast<float>((nFrac >> 9) & 0xFFFF) * (1.0f / 65536.0f);
			const float* c0 = m_Coef[p];
			const float* c1 = m_Coef[p + 1];
			const float* xl = &m_In[0][i - (H - 1)];
			const float* xr = &m_In[1][i - (H - 1)];
			float l = 0.0f, r = 0.0f;
			for (unsigned k = 0; k < Taps; ++k)
			{
				const float c = c0[k] + w * (c1[k] - c0[k]);
				l += c * xl[k];
				r += c * xr[k];
			}
			*pOut++ = l;
			*pOut++ = r;
			m_nPos += m_nStep;
		}
		nFrames -= nCount;

		// spotřebované vstupní vzorky pryč (zůstane historie H-1)
		const unsigned i = static_cast<unsigned>(m_nPos >> 32);
		if (i > H - 1)
		{
			const unsigned nDrop = i - (H - 1);
			const unsigned nKeep = m_nFill > nDrop ? m_nFill - nDrop : 0;
			memmove(m_In[0], m_In[0] + nDrop, nKeep * sizeof(float));
			memmove(m_In[1], m_In[1] + nDrop, nKeep * sizeof(float));
			m_nFill = nKeep;
			m_nPos -= static_cast<uint64_t>(nDrop) << 32;
		}
	}
}
