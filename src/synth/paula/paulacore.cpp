//
// paulacore.cpp
//
// ACRSynth: MIDI přehrávač vzorků MOD na čipu Paula, popis v paulacore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/paula/paulacore.h"

#include <math.h>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double A500Cutoff = 4420.0; // RC dolní propust Amigy 500 (Hz)
	constexpr double LedCutoff = 3275.0;  // filtr LED (Butterworth 2. řádu)
	// Výstup čipu: jeden kanál naplno = 127 × 64; dva kanály jedné strany = 1,0
	constexpr float OutputScale = 1.0f / 16384.0f;

	enum TSide
	{
		SideAny,
		SideLeft,
		SideRight
	};

	TSide PanSide(uint8_t nPan)
	{
		return nPan < 43 ? SideLeft : nPan > 85 ? SideRight : SideAny;
	}
}

CPaulaCore::CPaulaCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : 48000),
	  m_nChips(1),
	  m_nBaseNote(60),
	  m_pBank(nullptr),
	  m_Channels{},
	  m_Voices{},
	  m_nAgeCounter(0),
	  m_bLedFilter(false),
	  m_RcState{},
	  m_LedState{}
{
	for (CPaulaChip& Chip : m_Chips)
		Chip.SetRate(m_nSampleRate);

	m_nRcCoeff = static_cast<float>(1.0 - exp(-2.0 * Pi * A500Cutoff / m_nSampleRate));

	// RBJ lowpass, Q = 1/sqrt(2)
	const double w0 = 2.0 * Pi * LedCutoff / m_nSampleRate;
	const double nAlpha = sin(w0) / (2.0 * 0.7071067811865476);
	const double nCos = cos(w0);
	const double a0 = 1.0 + nAlpha;
	m_LedB0 = static_cast<float>((1.0 - nCos) / 2.0 / a0);
	m_LedB1 = static_cast<float>((1.0 - nCos) / a0);
	m_LedB2 = m_LedB0;
	m_LedA1 = static_cast<float>(-2.0 * nCos / a0);
	m_LedA2 = static_cast<float>((1.0 - nAlpha) / a0);

	ResetChannels();
}

void CPaulaCore::SetChips(unsigned nChips)
{
	AllSoundOff();
	m_nChips = nChips < 1 ? 1 : nChips > MaxChips ? MaxChips : nChips;
}

void CPaulaCore::SetBank(const CModBank* pBank)
{
	AllSoundOff();
	m_pBank = pBank;
	for (CPaulaChip& Chip : m_Chips)
	{
		Chip.Reset();
		if (pBank)
			Chip.SetRam(pBank->GetRam(), pBank->GetRamSize());
		else
			Chip.SetRam(nullptr, 0);
	}
}

void CPaulaCore::ResetChannels()
{
	for (TChannel& Channel : m_Channels)
	{
		Channel = TChannel{};
		Channel.nVolume = 100;
		Channel.nExpression = 127;
		Channel.nPan = 64;
		Channel.nBendRange = 2;
		Channel.nRpnMsb = Channel.nRpnLsb = 127;
	}
}

size_t CPaulaCore::GetChannelSample(uint8_t nChannel) const
{
	const TChannel& Channel = m_Channels[nChannel & 15];
	return static_cast<size_t>(Channel.nBank) * 128 + Channel.nProgram;
}

uint16_t CPaulaCore::GetVoicePeriod(unsigned nVoice) const
{
	return nVoice < MaxVoices ? m_Chips[nVoice / 4].GetPeriod(nVoice % 4) : 0;
}

unsigned CPaulaCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < GetVoices(); ++i)
		nCount += m_Voices[i].bActive;
	return nCount;
}

void CPaulaCore::WriteVoice(unsigned nVoice, uint32_t nOffset, uint16_t nValue)
{
	m_Chips[nVoice / 4].WriteWord(0xA0 + 16 * (nVoice % 4) + nOffset, nValue);
}

void CPaulaCore::StopVoice(unsigned nVoice)
{
	m_Chips[nVoice / 4].WriteWord(0x96, static_cast<uint16_t>(1 << (nVoice % 4))); // DMACON clear
	m_Voices[nVoice].bActive = false;
}

void CPaulaCore::AllSoundOff()
{
	for (unsigned i = 0; i < MaxVoices; ++i)
		StopVoice(i);
}

void CPaulaCore::UpdatePeriod(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TChannel& Channel = m_Channels[Voice.nChannel];
	const CModBank::TSample& Sample = m_pBank->GetSample(Voice.nSample);

	// Bicí hrají nativní výšku (perioda 428), ostatní podle noty a ohybu
	double nSemitones = Sample.nFinetune / 8.0;
	if (Voice.nChannel != DrumChannel)
		nSemitones += (static_cast<int>(Voice.nNote) - m_nBaseNote) + Channel.nBend * Channel.nBendRange / 8192.0;
	double nPeriod = floor(BasePeriod * pow(2.0, -nSemitones / 12.0) + 0.5);
	nPeriod = nPeriod < 1.0 ? 1.0 : nPeriod > 65535.0 ? 65535.0 : nPeriod;
	WriteVoice(nVoice, 6, static_cast<uint16_t>(nPeriod));
}

void CPaulaCore::UpdateVolume(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TChannel& Channel = m_Channels[Voice.nChannel];
	const CModBank::TSample& Sample = m_pBank->GetSample(Voice.nSample);
	const unsigned nScale = static_cast<unsigned>(Voice.nVelocity) * Channel.nVolume * Channel.nExpression;
	const unsigned nVol = (Sample.nVolume * nScale + 127 * 127 * 127 / 2) / (127 * 127 * 127);
	WriteVoice(nVoice, 8, static_cast<uint16_t>(nVol));
}

unsigned CPaulaCore::AllocateVoice(uint8_t nChannel, uint8_t nNote)
{
	const unsigned nVoices = GetVoices();

	// Stejná nota na stejném kanálu: znovu spustit tentýž hlas (jako tracker)
	for (unsigned i = 0; i < nVoices; ++i)
		if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel && m_Voices[i].nNote == nNote)
			return i;

	const TSide Side = PanSide(m_Channels[nChannel].nPan);
	auto Matches = [Side](unsigned nVoice) {
		return Side == SideAny || CPaulaChip::IsRight(nVoice % 4) == (Side == SideRight);
	};

	for (unsigned i = 0; i < nVoices; ++i)
		if (!m_Voices[i].bActive && Matches(i))
			return i;

	// Krádež nejstaršího (uvolněné noty přednostně)
	unsigned nBest = 0;
	bool bFound = false;
	for (unsigned i = 0; i < nVoices; ++i)
	{
		if (!Matches(i))
			continue;
		if (!bFound || m_Voices[i].bReleased > m_Voices[nBest].bReleased ||
		    (m_Voices[i].bReleased == m_Voices[nBest].bReleased && m_Voices[i].nAge < m_Voices[nBest].nAge))
			nBest = i;
		bFound = true;
	}
	return nBest;
}

void CPaulaCore::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	if (!m_pBank || !m_pBank->GetSampleCount())
		return;

	size_t nSample = GetChannelSample(nChannel);
	if (nChannel == DrumChannel)
	{
		if (nNote < DrumBaseNote)
			return;
		nSample += nNote - DrumBaseNote;
	}
	if (nSample >= m_pBank->GetSampleCount())
		return;

	const unsigned nVoice = AllocateVoice(nChannel, nNote);
	StopVoice(nVoice);

	const CModBank::TSample& Sample = m_pBank->GetSample(nSample);
	TVoice& Voice = m_Voices[nVoice];
	Voice.bActive = true;
	Voice.bReleased = false;
	Voice.bOneShot = Sample.nLoopLength == 0;
	Voice.nChannel = nChannel;
	Voice.nNote = nNote;
	Voice.nVelocity = nVelocity;
	Voice.nSample = static_cast<uint32_t>(nSample);
	Voice.nAge = ++m_nAgeCounter;

	// Jako přehrávač ProTrackeru: vzorek od začátku, perioda, hlasitost, DMA
	WriteVoice(nVoice, 0, static_cast<uint16_t>(Sample.nAddress >> 16));
	WriteVoice(nVoice, 2, static_cast<uint16_t>(Sample.nAddress & 0xFFFF));
	WriteVoice(nVoice, 4, static_cast<uint16_t>(Sample.nLength / 2));
	UpdatePeriod(nVoice);
	UpdateVolume(nVoice);
	m_Chips[nVoice / 4].WriteWord(0x96, static_cast<uint16_t>(0x8000 | (1 << (nVoice % 4))));

	// ... a hned LC/LEN na smyčku (Paula je načte po dohrání vzorku), nebo na ticho
	const uint32_t nLoop = Sample.nLoopLength ? Sample.nAddress + Sample.nLoopStart : CModBank::SilenceAddress;
	WriteVoice(nVoice, 0, static_cast<uint16_t>(nLoop >> 16));
	WriteVoice(nVoice, 2, static_cast<uint16_t>(nLoop & 0xFFFF));
	WriteVoice(nVoice, 4, static_cast<uint16_t>(Sample.nLoopLength ? Sample.nLoopLength / 2 : 1));
}

void CPaulaCore::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	for (unsigned i = 0; i < GetVoices(); ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (!Voice.bActive || Voice.nChannel != nChannel || Voice.nNote != nNote || Voice.bReleased)
			continue;
		// Bicí bez smyčky dohrají celé
		if (nChannel == DrumChannel && Voice.bOneShot)
			Voice.bReleased = true;
		else if (m_Channels[nChannel].bSustain)
			Voice.bReleased = true;
		else
			StopVoice(i);
	}
}

void CPaulaCore::ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue)
{
	TChannel& Channel = m_Channels[nChannel];
	switch (nController)
	{
		case 0: Channel.nBank = nValue; break;
		case 7:
		case 11:
			(nController == 7 ? Channel.nVolume : Channel.nExpression) = nValue;
			for (unsigned i = 0; i < GetVoices(); ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdateVolume(i);
			break;
		case 10: Channel.nPan = nValue; break;
		case 64:
			Channel.bSustain = nValue >= 64;
			if (!Channel.bSustain)
				for (unsigned i = 0; i < GetVoices(); ++i)
					if (m_Voices[i].bActive && m_Voices[i].bReleased && m_Voices[i].nChannel == nChannel &&
					    !(nChannel == DrumChannel && m_Voices[i].bOneShot))
						StopVoice(i);
			break;
		case LedFilterCC: m_bLedFilter = nValue >= 64; break;
		case 100: Channel.nRpnLsb = nValue; break;
		case 101: Channel.nRpnMsb = nValue; break;
		case 6:
			if (Channel.nRpnMsb == 0 && Channel.nRpnLsb == 0)
				Channel.nBendRange = nValue > 24 ? 24 : nValue;
			break;
		case 120:
		case 123:
			for (unsigned i = 0; i < GetVoices(); ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					StopVoice(i);
			break;
		case 121:
			Channel.nExpression = 127;
			Channel.bSustain = false;
			Channel.nBend = 0;
			Channel.nRpnMsb = Channel.nRpnLsb = 127;
			break;
		default: break;
	}
}

void CPaulaCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}

	const uint8_t nChannel = nStatus & 0x0F;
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
		case 0xC0: m_Channels[nChannel].nProgram = nData1; break;
		case 0xE0:
			m_Channels[nChannel].nBend = static_cast<int16_t>(((nData2 << 7) | nData1) - 8192);
			for (unsigned i = 0; i < GetVoices(); ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePeriod(i);
			break;
		default: break;
	}
}

void CPaulaCore::SysEx(const uint8_t* pData, size_t nSize)
{
	// GM System On: F0 7E xx 09 01 F7; GS reset: F0 41 xx 42 12 40 00 7F 00 41 F7
	const bool bGM = nSize >= 6 && pData[1] == 0x7E && pData[3] == 0x09 && pData[4] == 0x01;
	const bool bGS = nSize >= 11 && pData[1] == 0x41 && pData[3] == 0x42 && pData[4] == 0x12 && pData[5] == 0x40 &&
	                 pData[6] == 0x00 && pData[7] == 0x7F;
	if (bGM || bGS)
	{
		AllSoundOff();
		ResetChannels();
	}
}

void CPaulaCore::Render(float* pOutBuffer, size_t nFrames)
{
	// Dohrané hlasy uvolnit: vzorek bez smyčky skončil v tichu
	for (unsigned i = 0; i < GetVoices(); ++i)
	{
		TVoice& Voice = m_Voices[i];
		const CPaulaChip& Chip = m_Chips[i / 4];
		if (Voice.bActive && (!Chip.IsOn(i % 4) || (Voice.bOneShot && Chip.GetReloads(i % 4) > 0)))
			StopVoice(i);
	}

	for (size_t i = 0; i < nFrames * 2; ++i)
		pOutBuffer[i] = 0.0f;
	for (unsigned i = 0; i < m_nChips; ++i)
		m_Chips[i].Render(pOutBuffer, nFrames);

	for (size_t f = 0; f < nFrames; ++f)
	{
		for (unsigned c = 0; c < 2; ++c)
		{
			float& nSample = pOutBuffer[2 * f + c];
			// RC dolní propust A500 (vždy)
			m_RcState[c] += m_nRcCoeff * (nSample * OutputScale - m_RcState[c]);
			const float x = m_RcState[c];
			// Filtr LED (transponovaná přímá forma II, běží stále kvůli plynulému přepnutí)
			float* s = m_LedState[c];
			const float y = m_LedB0 * x + s[0];
			s[0] = m_LedB1 * x - m_LedA1 * y + s[1];
			s[1] = m_LedB2 * x - m_LedA2 * y;
			nSample = m_bLedFilter ? y : x;
		}
	}
}
