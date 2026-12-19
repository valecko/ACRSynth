//
// guscore.cpp
//
// ACRSynth: engine GUS – ovladač čipu GF1 a GM přehrávač, viz guscore.h.
//
// Registry hlasu GF1 (gf1.c, jak je vykládá 86Box):
//   0x00  řízení hlasu: bit 0 stop (čip ho nastaví na konci vzorku bez smyčky),
//         bit 1 stop, 0x04 16 bitů, 0x08 smyčka, 0x10 obousměrná, 0x40 dozadu
//   0x01  kmitočet FC: krok adresy = FC / 1024 vzorku na vzorek čipu (int16)
//   0x02/0x03, 0x04/0x05, 0x0A/0x0B  začátek smyčky, konec, aktuální adresa:
//         (adresa << 9) | zlomek; 16bitová data mají adresu ve vzorcích
//         uvnitř banky 256 kB ((B & 0xC0000) | ((B & 0x3FFFF) >> 1))
//   0x06  rychlost rampy: bity 5-0 krok, bity 7-6 měřítko (/1, /8, /64, /512)
//   0x07/0x08  začátek a konec rampy (horních 8 bitů hlasitosti)
//   0x09  aktuální hlasitost (12 bitů v bitech 15-4, 0,0235 dB na krok)
//   0x0C  panorama 0..15, 0x0D řízení rampy (bit 0 stop, 0x40 dolů)
//   0x0E  počet aktivních hlasů - 1 (| 0xC0), 0x4C reset (3 = běh)
// Rampa ani vzorek nevyvolávají přerušení: přehrávač stav čte každých
// ControlBlock vzorků čipu (jako ovladač v obsluze přerušení).
//
// Obálka, vibrato a tremolo patche se vykládají jako v TiMidity 0.2i:
// body 0-2 náběh až sustain (bod 2 se drží, pokud má vzorek Sustain), uvolnění
// = body 3-5; kmitočet LFO = rate / 38 Hz, sweep = sweep / 38 s, vibrato
// depth · 1,5625 centu, tremolo útlum až (1 + sin) · depth / 1024.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/gus/guscore.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

extern "C"
{
#include "gf1/gf1.h"
}

namespace
{
	// Porty čipu (karta na 0x240 → GF1 page 0x342 atd.; gf1.c bere jen spodní bity)
	constexpr uint16_t PortVoice = 0x302;
	constexpr uint16_t PortRegister = 0x303;
	constexpr uint16_t PortDataLow = 0x304;
	constexpr uint16_t PortDataHigh = 0x305;

	enum TRegister : uint8_t
	{
		RegControl = 0x00,
		RegFrequency = 0x01,
		RegStartHigh = 0x02,
		RegEndHigh = 0x04,
		RegRampRate = 0x06,
		RegRampStart = 0x07,
		RegRampEnd = 0x08,
		RegVolume = 0x09,
		RegCurrentHigh = 0x0A,
		RegPan = 0x0C,
		RegRampControl = 0x0D,
		RegActiveVoices = 0x0E,
		RegReset = 0x4C,
		RegRead = 0x80,
	};

	constexpr uint8_t ControlStop = 0x03;
	constexpr uint8_t Control16Bit = 0x04;
	constexpr uint8_t ControlLoop = 0x08;
	constexpr uint8_t ControlBidirectional = 0x10;
	constexpr uint8_t ControlBackward = 0x40;
	constexpr uint8_t RampDown = 0x40;

	constexpr uint8_t DrumChannel = 9;
	constexpr unsigned ControlBlock = 32;

	// Rychlá rampa (změna hlasitosti kanálu, náběh bez obálky): 63 kroků za vzorek
	constexpr uint8_t FastRamp = 0x3F;
	constexpr uint8_t FullLevel = 0xFF;

	// Hlasitost GF1: 0,0235 dB na krok, 4095 = 0 dB
	constexpr float DBPerStep = 0.02350f;
	// Rezerva pro patche se ziskem (amp=, normalizace TiMidity), viz Level()
	constexpr float HeadroomDB = 6.0f;

	// Výstup čipu (16 bitů, hlas při plné hlasitosti ±3072) → float, +12 dB
	constexpr float OutputScale = 4.0f / 32768.0f;

	constexpr float TwoPi = 6.28318531f;
	// TiMidity: kmitočet LFO = rate / 38 Hz, sweep do plné hloubky za sweep / 38 s
	constexpr float LfoTuning = 38.0f;
	constexpr float VibratoCentsPerStep = 1.5625f;
	// Modulační kolečko (CC 1): vibrato až ±50 centů, 5,5 Hz bez vibrata patche
	constexpr float ModulationCents = 50.0f;
	constexpr float ModulationRate = 5.5f;

	template <typename T> inline T Clamp(T nValue, T nMin, T nMax)
	{
		return nValue < nMin ? nMin : nValue > nMax ? nMax : nValue;
	}

	// Útlum MIDI hodnoty 0..127 v dB (GM: 40 · log10(x / 127))
	inline float CurveDB(unsigned nValue)
	{
		return nValue ? 40.0f * std::log10(nValue / 127.0f) : -200.0f;
	}

	inline double NoteFrequency(double nNote) { return 440.0 * std::pow(2.0, (nNote - 69.0) / 12.0); }

	// Názvy programů General MIDI (pro OLED a menu presetů)
	const char* const GMProgramNames[CGusCore::ProgramCount] = {
		"Acoustic Grand", "Bright Acoustic", "Electric Grand", "Honky-tonk", "E.Piano 1", "E.Piano 2", "Harpsichord", "Clavi",
		"Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
		"Drawbar Organ", "Perc. Organ", "Rock Organ", "Church Organ", "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
		"Nylon Guitar", "Steel Guitar", "Jazz Guitar", "Clean Guitar", "Muted Guitar", "Overdrive Guitar", "Distortion Gtr", "Gtr Harmonics",
		"Acoustic Bass", "Finger Bass", "Pick Bass", "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
		"Violin", "Viola", "Cello", "Contrabass", "Tremolo Strings", "Pizzicato Str.", "Orchestral Harp", "Timpani",
		"String Ens. 1", "String Ens. 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
		"Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
		"Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon", "Clarinet",
		"Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
		"Square Lead", "Saw Lead", "Calliope Lead", "Chiff Lead", "Charang Lead", "Voice Lead", "Fifths Lead", "Bass + Lead",
		"New Age Pad", "Warm Pad", "Polysynth Pad", "Choir Pad", "Bowed Pad", "Metallic Pad", "Halo Pad", "Sweep Pad",
		"Rain", "Soundtrack", "Crystal", "Atmosphere", "Brightness", "Goblins", "Echoes", "Sci-fi",
		"Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shanai",
		"Tinkle Bell", "Agogo", "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
		"Gtr Fret Noise", "Breath Noise", "Seashore", "Bird Tweet", "Telephone Ring", "Helicopter", "Applause", "Gunshot",
	};
}

CGusCore::CGusCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : 44100),
	  m_nVoices(DefaultVoices),
	  m_nStep(1.0),
	  m_nPhase(1.0),
	  m_Prev{},
	  m_Next{},
	  m_nControlCount(0),
	  m_pChip(nullptr),
	  m_pRam(nullptr),
	  m_pSet(nullptr),
	  m_Resident{},
	  m_nResident(0),
	  m_nUseCounter(0),
	  m_nMasterVolume(1.0f),
	  m_nAgeCounter(0)
{
	memset(m_Voices, 0, sizeof(m_Voices));
	ResetChannels();
}

CGusCore::~CGusCore()
{
	delete m_pChip;
	delete[] m_pRam;
}

const char* CGusCore::GetProgramName(unsigned nProgram)
{
	return nProgram < ProgramCount ? GMProgramNames[nProgram] : "";
}

bool CGusCore::Initialize()
{
	m_pChip = new (std::nothrow) gf1_t;
	m_pRam = new (std::nothrow) uint8_t[RamSize];
	if (!m_pChip || !m_pRam)
		return false;
	InitChip();
	return true;
}

void CGusCore::InitChip()
{
	gf1_init(m_pChip, m_pRam, RamSize);
	memset(m_Voices, 0, sizeof(m_Voices));
	m_nResident = 0;
	// Běh čipu a výstup DAC, pak počet aktivních hlasů (kmitočet čipu)
	WriteReg8(RegReset, 0x03);
	SetVoices(m_nVoices);
}

void CGusCore::SetVoices(unsigned nVoices)
{
	m_nVoices = Clamp(nVoices, MinVoices, MaxVoices);
	if (!m_pChip)
		return;
	AllSoundOff();
	WriteReg8(RegActiveVoices, static_cast<uint8_t>(0xC0 | (m_nVoices - 1)));
	m_nStep = GetChipRate() / m_nSampleRate;
}

double CGusCore::GetChipRate() const
{
	return m_pChip ? gf1_samp_rate(m_pChip) : 44100.0;
}

void CGusCore::SetPatchSet(const CGusPatchSet* pSet)
{
	AllSoundOff();
	m_nResident = 0;
	m_pSet = pSet;
}

// --- Porty čipu ------------------------------------------------------------

void CGusCore::SelectVoice(unsigned nVoice)
{
	gf1_write(m_pChip, PortVoice, static_cast<uint8_t>(nVoice));
}

void CGusCore::WriteReg8(uint8_t nReg, uint8_t nValue)
{
	gf1_write(m_pChip, PortRegister, nReg);
	gf1_write(m_pChip, PortDataHigh, nValue);
}

void CGusCore::WriteReg16(uint8_t nReg, uint16_t nValue)
{
	gf1_write(m_pChip, PortRegister, nReg);
	gf1_write(m_pChip, PortDataLow, static_cast<uint8_t>(nValue & 0xFF));
	gf1_write(m_pChip, PortDataHigh, static_cast<uint8_t>(nValue >> 8));
}

uint8_t CGusCore::ReadReg8(uint8_t nReg)
{
	gf1_write(m_pChip, PortRegister, static_cast<uint8_t>(nReg | RegRead));
	return gf1_read(m_pChip, PortDataHigh);
}

// Adresa (vysoký a nízký registr za sebou): (adresa << 9) | zlomek
void CGusCore::WriteAddress(uint8_t nRegHigh, uint32_t nValue)
{
	WriteReg16(nRegHigh, static_cast<uint16_t>(nValue >> 16));
	WriteReg16(static_cast<uint8_t>(nRegHigh + 1), static_cast<uint16_t>(nValue & 0xFFFF));
}

uint32_t CGusCore::SampleAddress(const TVoice& Voice, uint32_t nIndex, uint8_t nFraction) const
{
	uint32_t nAddress = Voice.nAddress + nIndex;
	if (Voice.pSample->Is16Bit())
		nAddress = (Voice.nAddress & 0xC0000) | (((Voice.nAddress & 0x3FFFF) >> 1) + nIndex);
	return (nAddress << 9) | ((nFraction & 0x0F) << 5);
}

// --- RAM čipu -------------------------------------------------------------

bool CGusCore::IsPatchPlaying(const TGusPatch* pPatch) const
{
	for (const TVoice& Voice : m_Voices)
		if (Voice.bActive && Voice.pPatch == pPatch)
			return true;
	return false;
}

int64_t CGusCore::MakeResident(const TGusPatch* pPatch)
{
	for (unsigned i = 0; i < m_nResident; ++i)
		if (m_Resident[i].pPatch == pPatch)
		{
			m_Resident[i].nUsed = ++m_nUseCounter;
			return m_Resident[i].nAddress;
		}
	if (pPatch->nBytes > RamSize || m_nResident >= sizeof(m_Resident) / sizeof(m_Resident[0]))
		return -1;

	for (;;)
	{
		// První mezera, kam se patch vejde; 16bitový vzorek nesmí přes
		// hranici banky 256 kB (posun začátku na další banku)
		for (unsigned nGap = 0; nGap <= m_nResident; ++nGap)
		{
			uint32_t nStart = nGap ? m_Resident[nGap - 1].nAddress + m_Resident[nGap - 1].nSize : 0;
			const uint32_t nEnd = nGap < m_nResident ? m_Resident[nGap].nAddress : RamSize;
			bool bFits = false;
			while (nStart + pPatch->nBytes <= nEnd)
			{
				bFits = true;
				for (unsigned s = 0; s < pPatch->nSamples; ++s)
				{
					const TGusSample& Sample = pPatch->pSamples[s];
					if (!Sample.Is16Bit())
						continue;
					const uint32_t nOffset = static_cast<uint32_t>(Sample.pData - pPatch->pData);
					const uint32_t nFirst = nStart + nOffset;
					const uint32_t nLast = nFirst + Sample.GetBytes() - 1;
					if ((nFirst >> 18) != (nLast >> 18))
					{
						nStart = (((nFirst >> 18) + 1) << 18) - nOffset;
						bFits = false;
						break;
					}
				}
				if (bFits)
					break;
			}
			if (!bFits)
				continue;

			for (unsigned i = m_nResident; i > nGap; --i)
				m_Resident[i] = m_Resident[i - 1];
			m_Resident[nGap] = {pPatch, nStart, pPatch->nBytes, ++m_nUseCounter};
			++m_nResident;
			memcpy(m_pRam + nStart, pPatch->pData, pPatch->nBytes);
			return nStart;
		}

		// Nevejde se: uvolní se nejdéle nepoužitý patch, který nehraje
		int nOldest = -1;
		for (unsigned i = 0; i < m_nResident; ++i)
			if (!IsPatchPlaying(m_Resident[i].pPatch) &&
			    (nOldest < 0 || static_cast<int32_t>(m_Resident[i].nUsed - m_Resident[nOldest].nUsed) < 0))
				nOldest = static_cast<int>(i);
		if (nOldest < 0)
			return -1;
		for (unsigned i = static_cast<unsigned>(nOldest); i + 1 < m_nResident; ++i)
			m_Resident[i] = m_Resident[i + 1];
		--m_nResident;
	}
}

unsigned CGusCore::GetRamUsedKB() const
{
	uint32_t nBytes = 0;
	for (unsigned i = 0; i < m_nResident; ++i)
		nBytes += m_Resident[i].nSize;
	return (nBytes + 1023) >> 10;
}

// --- MIDI -----------------------------------------------------------------

void CGusCore::ResetControllers(TChannel& Channel)
{
	Channel.nModulation = 0;
	Channel.nExpression = 127;
	Channel.bSustain = false;
	Channel.nPitchBend = 8192;
	Channel.nRPN = 0x3FFF;
}

void CGusCore::ResetChannels()
{
	for (TChannel& Channel : m_Channels)
	{
		Channel.nProgram = 0;
		Channel.nVolume = 100;
		Channel.nPan = -1;
		Channel.nBendRange = 2;
		Channel.nFineTune = 0;
		Channel.nCoarseTune = 0;
		ResetControllers(Channel);
	}
	m_nMasterVolume = 1.0f;
}

void CGusCore::AllSoundOff()
{
	if (!m_pChip)
		return;
	for (unsigned i = 0; i < MaxVoices; ++i)
		if (m_Voices[i].bActive)
			StopVoice(i);
}

unsigned CGusCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (const TVoice& Voice : m_Voices)
		nCount += Voice.bActive;
	return nCount;
}

void CGusCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;
	const uint8_t nChannel = nStatus & 0x0F;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}
	if (!m_pChip)
		return;

	switch (nStatus & 0xF0)
	{
		case 0x80: NoteOff(nChannel, nData1); break;
		case 0x90:
			if (nData2)
				NoteOn(nChannel, nData1, nData2);
			else
				NoteOff(nChannel, nData1);
			break;
		case 0xB0: ControlChange(nChannel, nData1, nData2); break;
		case 0xC0:
			m_Channels[nChannel].nProgram = nData1;
			// Ovladač nahrával patch do RAM karty při změně programu
			if (nChannel != DrumChannel && m_pSet)
				if (const TGusPatch* pPatch = m_pSet->GetMelodic(nData1))
					MakeResident(pPatch);
			break;
		case 0xE0:
			m_Channels[nChannel].nPitchBend = static_cast<uint16_t>(nData1 | (nData2 << 7));
			for (unsigned i = 0; i < MaxVoices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePitch(i);
			break;
		default: break;
	}
}

void CGusCore::SysEx(const uint8_t* pData, size_t nSize)
{
	// GM System On: F0 7E <dev> 09 01 F7
	if (nSize >= 6 && pData[1] == 0x7E && pData[3] == 0x09 && pData[4] == 0x01)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}
	// GS reset: F0 41 <dev> 42 12 40 00 7F 00 41 F7
	if (nSize >= 11 && pData[1] == 0x41 && pData[3] == 0x42 && pData[4] == 0x12 && pData[5] == 0x40 && pData[6] == 0x00 &&
	    pData[7] == 0x7F)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}
	// Master volume: F0 7F <dev> 04 01 <lsb> <msb> F7
	if (nSize >= 8 && pData[1] == 0x7F && pData[3] == 0x04 && pData[4] == 0x01)
	{
		const unsigned nValue = (pData[5] & 0x7F) | ((pData[6] & 0x7F) << 7);
		m_nMasterVolume = nValue / 16383.0f;
		for (unsigned i = 0; i < MaxVoices; ++i)
			if (m_Voices[i].bActive)
				UpdateVolume(i);
	}
}

void CGusCore::ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue)
{
	TChannel& Channel = m_Channels[nChannel];
	switch (nController)
	{
		case 1: Channel.nModulation = nValue; break; // vibrato: ControlUpdate
		case 7:
		case 11:
			(nController == 7 ? Channel.nVolume : Channel.nExpression) = nValue;
			for (unsigned i = 0; i < MaxVoices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdateVolume(i);
			break;
		case 10:
			Channel.nPan = nValue;
			for (unsigned i = 0; i < MaxVoices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePan(i);
			break;

		case 64:
			Channel.bSustain = nValue >= 64;
			if (!Channel.bSustain)
				for (unsigned i = 0; i < MaxVoices; ++i)
					if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel && m_Voices[i].bSustained)
						ReleaseVoice(i);
			break;

		// RPN: 0 = rozsah pitch bendu, 1 = jemné ladění, 2 = hrubé ladění
		case 101: Channel.nRPN = static_cast<uint16_t>((Channel.nRPN & 0x7F) | (nValue << 7)); break;
		case 100: Channel.nRPN = static_cast<uint16_t>((Channel.nRPN & 0x3F80) | nValue); break;
		case 98:
		case 99: Channel.nRPN = 0x3FFF; break;
		case 6:
			if (Channel.nRPN == 0)
				Channel.nBendRange = nValue > 24 ? 24 : nValue;
			else if (Channel.nRPN == 1)
				Channel.nFineTune = (static_cast<int>(nValue) - 64) * 100 / 64;
			else if (Channel.nRPN == 2)
				Channel.nCoarseTune = static_cast<int>(nValue) - 64;
			else
				break;
			for (unsigned i = 0; i < MaxVoices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePitch(i);
			break;

		case 120: // All sound off
			for (unsigned i = 0; i < MaxVoices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					StopVoice(i);
			break;
		case 121: ResetControllers(Channel); break;
		case 123: // All notes off
			for (unsigned i = 0; i < MaxVoices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel && (m_Voices[i].bKeyDown || m_Voices[i].bSustained))
					ReleaseVoice(i);
			break;

		default: break;
	}
}

void CGusCore::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	if (!m_pSet)
		return;

	const bool bDrum = nChannel == DrumChannel;
	const TGusPatch* pPatch = bDrum ? m_pSet->GetDrum(nNote) : m_pSet->GetMelodic(m_Channels[nChannel].nProgram);
	if (!pPatch)
		return;

	// Kmitočet noty: bicí na kořeni vzorku (nebo note= z konfigurace),
	// melodické podle noty a nScaleFactor (1024 = půltón na notu)
	const int nPlayNote = pPatch->nNote >= 0 ? pPatch->nNote : nNote;
	double nFrequency = NoteFrequency(nPlayNote);

	// Vzorek podle rozsahu kmitočtů, jinak nejbližší kořen
	const TGusSample* pSample = &pPatch->pSamples[0];
	const uint32_t nMilliHz = static_cast<uint32_t>(nFrequency * 1000.0);
	if (pPatch->nSamples > 1)
	{
		const TGusSample* pNearest = nullptr;
		double nNearest = 1e30;
		pSample = nullptr;
		for (unsigned i = 0; i < pPatch->nSamples && !pSample; ++i)
		{
			const TGusSample& Sample = pPatch->pSamples[i];
			if (nMilliHz >= Sample.nLowFreq && nMilliHz <= Sample.nHighFreq)
				pSample = &Sample;
			const double nDistance = std::fabs(std::log(static_cast<double>(Sample.nRootFreq) / nMilliHz));
			if (nDistance < nNearest)
			{
				nNearest = nDistance;
				pNearest = &Sample;
			}
		}
		if (!pSample)
			pSample = pNearest;
	}

	if (bDrum && pPatch->nNote < 0)
		nFrequency = pSample->nRootFreq / 1000.0;
	else if (pSample->nScaleFactor != 1024 && pSample->nScaleFreq < 128)
		nFrequency = NoteFrequency(pSample->nScaleFreq +
		                           (nPlayNote - static_cast<int>(pSample->nScaleFreq)) * pSample->nScaleFactor / 1024.0);

	const int64_t nAddress = MakeResident(pPatch);
	if (nAddress < 0)
		return;

	// Stejná nota na kanálu se uvolní (TiMidity)
	for (unsigned i = 0; i < MaxVoices; ++i)
		if (m_Voices[i].bActive && !m_Voices[i].bReleased && m_Voices[i].nChannel == nChannel && m_Voices[i].nNote == nNote)
			ReleaseVoice(i);

	const unsigned nVoice = AllocateVoice();
	if (m_Voices[nVoice].bActive)
		StopVoice(nVoice);

	TVoice& Voice = m_Voices[nVoice];
	memset(&Voice, 0, sizeof(Voice));
	Voice.bActive = true;
	Voice.bKeyDown = true;
	Voice.bEnvelope = (pSample->nModes & GusModeEnvelope) != 0;
	Voice.nChannel = nChannel;
	Voice.nNote = nNote;
	Voice.nVelocity = nVelocity;
	Voice.nAge = ++m_nAgeCounter;
	Voice.pPatch = pPatch;
	Voice.pSample = pSample;
	Voice.nAddress = static_cast<uint32_t>(nAddress) + static_cast<uint32_t>(pSample->pData - pPatch->pData);
	Voice.nFrequency = nFrequency;

	// Hlas se zastaví, nastaví a nakonec zápis řízení hlasu ho spustí
	SelectVoice(nVoice);
	WriteReg8(RegControl, ControlStop);
	WriteReg8(RegRampControl, ControlStop);
	WriteReg16(RegVolume, 0);

	uint8_t nControl = pSample->Is16Bit() ? Control16Bit : 0;
	if (pSample->nModes & GusModeLoop)
	{
		nControl |= ControlLoop | ((pSample->nModes & GusModePingPong) ? ControlBidirectional : 0);
		WriteAddress(RegStartHigh, SampleAddress(Voice, pSample->nLoopStart, pSample->nLoopStartFrac));
		WriteAddress(RegEndHigh, SampleAddress(Voice, pSample->nLoopEnd, pSample->nLoopEndFrac));
	}
	else
	{
		WriteAddress(RegStartHigh, SampleAddress(Voice, 0, 0));
		WriteAddress(RegEndHigh, SampleAddress(Voice, pSample->nLength - 1, 0));
	}
	WriteAddress(RegCurrentHigh, SampleAddress(Voice, 0, 0));
	UpdatePan(nVoice);
	UpdatePitch(nVoice);

	if (Voice.bEnvelope)
		StartRamp(nVoice, Level(Voice, pSample->EnvOffset[0]), pSample->EnvRate[0]);
	else
		StartRamp(nVoice, Level(Voice, FullLevel), FastRamp);

	SelectVoice(nVoice);
	WriteReg8(RegControl, nControl);
}

void CGusCore::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	const bool bSustain = m_Channels[nChannel].bSustain;
	for (unsigned i = 0; i < MaxVoices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (Voice.bActive && Voice.bKeyDown && Voice.nChannel == nChannel && Voice.nNote == nNote)
		{
			if (bSustain)
			{
				Voice.bKeyDown = false;
				Voice.bSustained = true;
			}
			else
				ReleaseVoice(i);
		}
	}
}

unsigned CGusCore::AllocateVoice()
{
	for (unsigned i = 0; i < m_nVoices; ++i)
		if (!m_Voices[i].bActive)
			return i;

	// Krádež: nejtišší uvolněný hlas, jinak nejtišší, při shodě nejstarší
	int nBest = -1;
	int nBestVolume = 0;
	bool bBestReleased = false;
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		const TVoice& Voice = m_Voices[i];
		const int nVolume = m_pChip->rcur[i] >> 10;
		bool bBetter = nBest < 0;
		if (!bBetter && Voice.bReleased != bBestReleased)
			bBetter = Voice.bReleased;
		else if (!bBetter)
			bBetter = nVolume < nBestVolume ||
			          (nVolume == nBestVolume && static_cast<int32_t>(Voice.nAge - m_Voices[nBest].nAge) < 0);
		if (bBetter)
		{
			nBest = static_cast<int>(i);
			nBestVolume = nVolume;
			bBestReleased = Voice.bReleased;
		}
	}
	return static_cast<unsigned>(nBest);
}

void CGusCore::ReleaseVoice(unsigned nVoice)
{
	TVoice& Voice = m_Voices[nVoice];
	if (!Voice.bActive || Voice.bReleased)
		return;
	Voice.bReleased = true;
	Voice.bKeyDown = false;
	Voice.bSustained = false;

	const TGusSample& Sample = *Voice.pSample;
	if (Voice.bEnvelope)
	{
		// Uvolnění = body 3-5 obálky
		if (Voice.nStage < 3)
		{
			Voice.nStage = 3;
			StartRamp(nVoice, Level(Voice, Sample.EnvOffset[3]), Sample.EnvRate[3]);
		}
	}
	else if (Sample.nModes & GusModeLoop)
	{
		// Bez obálky: smyčka skončí a vzorek dohraje do konce (TiMidity)
		SelectVoice(nVoice);
		WriteAddress(RegEndHigh, SampleAddress(Voice, Sample.nLength - 1, 0));
		const uint8_t nControl = ReadReg8(RegControl);
		WriteReg8(RegControl, static_cast<uint8_t>(nControl & ~(ControlLoop | ControlBidirectional)));
	}
}

void CGusCore::StopVoice(unsigned nVoice)
{
	SelectVoice(nVoice);
	WriteReg8(RegControl, ControlStop);
	WriteReg8(RegRampControl, ControlStop);
	WriteReg16(RegVolume, 0);
	m_Voices[nVoice].bActive = false;
}

int CGusCore::Level(const TVoice& Voice, unsigned nOffset) const
{
	const TChannel& Channel = m_Channels[Voice.nChannel];
	if (!Voice.nVelocity || !Channel.nVolume || !Channel.nExpression || m_nMasterVolume <= 0.0f)
		return 0;
	const float nDB = Voice.pSample->nGainDB - HeadroomDB + CurveDB(Voice.nVelocity) + CurveDB(Channel.nVolume) +
	                  CurveDB(Channel.nExpression) + 20.0f * std::log10(m_nMasterVolume);
	const int nLevel = static_cast<int>(nOffset) * 16 + static_cast<int>(lroundf(nDB / DBPerStep));
	return Clamp(nLevel, 0, 4095);
}

void CGusCore::StartRamp(unsigned nVoice, int nTarget, uint8_t nRate)
{
	SelectVoice(nVoice);
	WriteReg8(RegRampControl, ControlStop);

	const int nCurrent = m_pChip->rcur[nVoice] >> 10;
	const int nTarget8 = nTarget >> 4;
	const int nCurrent8 = nCurrent >> 4;
	// Rampa s nulovým krokem by neskončila: cíl se nastaví hned
	if (nTarget8 == nCurrent8 || !(nRate & 0x3F))
	{
		WriteReg16(RegVolume, static_cast<uint16_t>(nTarget << 4));
		return;
	}
	WriteReg8(RegRampRate, nRate);
	if (nTarget8 > nCurrent8)
	{
		WriteReg8(RegRampStart, static_cast<uint8_t>(nCurrent8));
		WriteReg8(RegRampEnd, static_cast<uint8_t>(nTarget8));
		WriteReg8(RegRampControl, 0);
	}
	else
	{
		WriteReg8(RegRampStart, static_cast<uint8_t>(nTarget8));
		WriteReg8(RegRampEnd, static_cast<uint8_t>(nCurrent8));
		WriteReg8(RegRampControl, RampDown);
	}
}

void CGusCore::UpdatePitch(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TChannel& Channel = m_Channels[Voice.nChannel];
	const TGusSample& Sample = *Voice.pSample;

	const double nCents = (static_cast<int>(Channel.nPitchBend) - 8192) * Channel.nBendRange * 100.0 / 8192.0 +
	                      Channel.nFineTune + Channel.nCoarseTune * 100.0 + Voice.nVibratoCents;
	const double nRatio = Sample.nSampleRate / GetChipRate() * Voice.nFrequency / (Sample.nRootFreq / 1000.0) *
	                      std::pow(2.0, nCents / 1200.0);
	// gf1.c čte FC jako int16_t: krok nejvýš 32 vzorků
	const long nFC = Clamp(lround(nRatio * 1024.0), 1L, 32767L);
	SelectVoice(nVoice);
	WriteReg16(RegFrequency, static_cast<uint16_t>(nFC));
}

void CGusCore::UpdateVolume(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	if (!Voice.bEnvelope)
	{
		StartRamp(nVoice, Level(Voice, FullLevel), FastRamp);
		return;
	}
	// Držený sustain: hned na novou úroveň, jinak ji použije další bod obálky
	SelectVoice(nVoice);
	if (Voice.nStage == 2 && (ReadReg8(RegRampControl) & 1))
		StartRamp(nVoice, Level(Voice, Voice.pSample->EnvOffset[2]), FastRamp);
}

void CGusCore::UpdatePan(unsigned nVoice)
{
	TVoice& Voice = m_Voices[nVoice];
	const int nChannelPan = m_Channels[Voice.nChannel].nPan;
	const int nPan = nChannelPan >= 0 ? nChannelPan : Voice.pPatch->nPan;
	Voice.nPan = nPan >= 0 ? static_cast<uint8_t>((nPan * 15 + 63) / 127) : Voice.pSample->nBalance;
	SelectVoice(nVoice);
	WriteReg8(RegPan, Voice.nPan);
}

// Stav hlasů každých ControlBlock vzorků čipu: konec vzorku, další bod obálky,
// vibrato a tremolo (jako ovladač Gravis v přerušení časovače)
void CGusCore::ControlUpdate()
{
	const float nSeconds = static_cast<float>(ControlBlock / GetChipRate());
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (!Voice.bActive)
			continue;
		const TGusSample& Sample = *Voice.pSample;
		Voice.nTime += ControlBlock;
		const float nTime = static_cast<float>(Voice.nTime / GetChipRate());

		SelectVoice(i);
		if (ReadReg8(RegControl) & 1)
		{
			// Konec vzorku bez smyčky
			StopVoice(i);
			continue;
		}

		bool bRampStopped = (ReadReg8(RegRampControl) & 1) != 0;
		if (Voice.bEnvelope && bRampStopped)
		{
			const bool bHold = Voice.nStage == 2 && (Sample.nModes & GusModeSustain) && !Voice.bReleased;
			if (!bHold)
			{
				if (Voice.nStage >= 5)
				{
					StopVoice(i);
					continue;
				}
				++Voice.nStage;
				StartRamp(i, Level(Voice, Sample.EnvOffset[Voice.nStage]), Sample.EnvRate[Voice.nStage]);
				bRampStopped = false;
			}
		}

		// Vibrato patche (se sweepem) a modulační kolečko
		const uint8_t nModulation = m_Channels[Voice.nChannel].nModulation;
		if (Sample.nVibratoDepth || nModulation || Voice.nVibratoCents != 0.0f)
		{
			float nSweep = 1.0f;
			if (Sample.nVibratoSweep)
				nSweep = fminf(1.0f, nTime * LfoTuning / Sample.nVibratoSweep);
			const float nRate = Sample.nVibratoDepth && Sample.nVibratoRate ? Sample.nVibratoRate / LfoTuning : ModulationRate;
			Voice.nVibratoPhase = std::fmod(Voice.nVibratoPhase + TwoPi * nRate * nSeconds, TwoPi);
			const float nDepth = Sample.nVibratoDepth * VibratoCentsPerStep * nSweep + nModulation * ModulationCents / 127.0f;
			Voice.nVibratoCents = nDepth * std::sin(Voice.nVibratoPhase);
			UpdatePitch(i);
		}

		// Tremolo: jen když rampa stojí (držený sustain, hlas bez obálky)
		if (Sample.nTremoloDepth && Sample.nTremoloRate && bRampStopped && (!Voice.bEnvelope || Voice.nStage == 2))
		{
			float nSweep = 1.0f;
			if (Sample.nTremoloSweep)
				nSweep = fminf(1.0f, nTime * LfoTuning / Sample.nTremoloSweep);
			Voice.nTremoloPhase = std::fmod(Voice.nTremoloPhase + TwoPi * Sample.nTremoloRate / LfoTuning * nSeconds, TwoPi);
			const float nFactor = 1.0f - (1.0f + std::sin(Voice.nTremoloPhase)) * Sample.nTremoloDepth * nSweep / 1024.0f;
			const int nBase = Level(Voice, Voice.bEnvelope ? Sample.EnvOffset[2] : FullLevel);
			const int nLevel = Clamp(nBase + static_cast<int>(20.0f * std::log10(fmaxf(nFactor, 0.01f)) / DBPerStep), 0, 4095);
			SelectVoice(i);
			WriteReg16(RegVolume, static_cast<uint16_t>(nLevel << 4));
		}
	}
}

// --- Výstup ---------------------------------------------------------------

float CGusCore::ChipSample(float& nRight)
{
	if (m_nControlCount == 0)
	{
		ControlUpdate();
		m_nControlCount = ControlBlock;
	}
	--m_nControlCount;
	gf1_poll_wave(m_pChip);
	nRight = static_cast<float>(m_pChip->out_r) * OutputScale;
	return static_cast<float>(m_pChip->out_l) * OutputScale;
}

void CGusCore::Render(float* pOutBuffer, size_t nFrames)
{
	if (!m_pChip)
	{
		memset(pOutBuffer, 0, nFrames * 2 * sizeof(float));
		return;
	}

	// Lineární převzorkování z kmitočtu čipu
	for (size_t i = 0; i < nFrames; ++i)
	{
		while (m_nPhase >= 1.0)
		{
			m_Prev[0] = m_Next[0];
			m_Prev[1] = m_Next[1];
			m_Next[0] = ChipSample(m_Next[1]);
			m_nPhase -= 1.0;
		}
		const float nFraction = static_cast<float>(m_nPhase);
		pOutBuffer[i * 2] = m_Prev[0] + (m_Next[0] - m_Prev[0]) * nFraction;
		pOutBuffer[i * 2 + 1] = m_Prev[1] + (m_Next[1] - m_Prev[1]) * nFraction;
		m_nPhase += m_nStep;
	}
}
