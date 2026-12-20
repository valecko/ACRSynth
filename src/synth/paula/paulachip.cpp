//
// paulachip.cpp
//
// ACRSynth: Amiga Paula (z ACRComp ChipPaula), popis v paulachip.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/paula/paulachip.h"

CPaulaChip::CPaulaChip()
	: m_Channels{},
	  m_nDmaCon(0),
	  m_pRam(nullptr),
	  m_nRamSize(0),
	  m_nTickStep(0),
	  m_nTickFrac(0)
{
	Reset();
	SetRate(48000);
}

void CPaulaChip::SetRam(const int8_t* pRam, uint32_t nSize)
{
	// Kanály se zastaví, stará paměť už nemusí existovat
	for (TChannel& Channel : m_Channels)
		Channel.bOn = false;
	m_pRam = pRam;
	m_nRamSize = pRam ? nSize : 0;
}

void CPaulaChip::SetRate(unsigned nSampleRate)
{
	if (!nSampleRate)
		nSampleRate = 48000;
	m_nTickStep = static_cast<uint32_t>((static_cast<uint64_t>(PalClock) << 16) / nSampleRate);
	m_nTickFrac = 0;
}

void CPaulaChip::Reset()
{
	for (TChannel& Channel : m_Channels)
		Channel = TChannel{};
	m_nDmaCon = 0x0200;
	m_nTickFrac = 0;
}

void CPaulaChip::StartDma(TChannel& Channel)
{
	Channel.bOn = true;
	Channel.nReloads = 0;
	Channel.nPtr = Channel.nLC & ~1u;
	Channel.nLeft = (Channel.nLen ? Channel.nLen : 0x10000u) * 2u;
	Channel.nSample = ReadRam(Channel.nPtr++);
	Channel.nTick = Period(Channel);
}

void CPaulaChip::NextByte(TChannel& Channel)
{
	// Konec bloku: znovu LC a LEN z registrů
	if (--Channel.nLeft == 0)
	{
		Channel.nPtr = Channel.nLC & ~1u;
		Channel.nLeft = (Channel.nLen ? Channel.nLen : 0x10000u) * 2u;
		++Channel.nReloads;
	}
	Channel.nSample = ReadRam(Channel.nPtr++);
}

void CPaulaChip::WriteWord(uint32_t nReg, uint16_t nValue)
{
	if (nReg == 0x96)
	{
		const uint16_t nOld = m_nDmaCon;
		if (nValue & 0x8000)
			m_nDmaCon |= nValue & 0x7FFF;
		else
			m_nDmaCon &= ~nValue;
		for (unsigned i = 0; i < Channels; ++i)
		{
			const bool bWas = (nOld & 0x200) && (nOld & (1 << i));
			const bool bNow = (m_nDmaCon & 0x200) && (m_nDmaCon & (1 << i));
			if (bNow && !bWas)
				StartDma(m_Channels[i]);
			else if (!bNow)
				m_Channels[i].bOn = false;
		}
		return;
	}
	if (nReg < 0xA0 || nReg >= 0xE0)
		return;

	TChannel& Channel = m_Channels[(nReg - 0xA0) >> 4];
	switch (nReg & 0x0F)
	{
		case 0x0: Channel.nLC = (Channel.nLC & 0xFFFF) | (static_cast<uint32_t>(nValue & 0xFF) << 16); break; // LCH
		case 0x2: Channel.nLC = (Channel.nLC & 0xFFFF0000u) | (nValue & 0xFFFE); break;                       // LCL
		case 0x4: Channel.nLen = nValue; break;
		case 0x6: Channel.nPer = nValue; break;
		case 0x8: Channel.nVol = static_cast<uint8_t>((nValue & 0x40) ? 64 : (nValue & 0x3F)); break;
		default: break;
	}
}

void CPaulaChip::Render(float* pOut, size_t nFrames)
{
	bool bAny = false;
	for (const TChannel& Channel : m_Channels)
		bAny |= Channel.bOn;

	for (size_t f = 0; f < nFrames; ++f)
	{
		m_nTickFrac += m_nTickStep;
		const uint32_t nTicks = m_nTickFrac >> 16;
		m_nTickFrac &= 0xFFFF;
		if (!bAny || !nTicks)
			continue;

		int32_t Acc[2] = {0, 0};
		for (unsigned i = 0; i < Channels; ++i)
		{
			TChannel& Channel = m_Channels[i];
			if (!Channel.bOn)
				continue;
			const uint32_t nPer = Period(Channel);
			int32_t nSum = 0;
			uint32_t t = nTicks;
			// Bajty vzorku vážené dobou, po kterou v tomto vzorku výstupu zněly
			while (t)
			{
				const uint32_t d = Channel.nTick < t ? Channel.nTick : t;
				nSum += Channel.nSample * static_cast<int32_t>(d);
				Channel.nTick -= d;
				t -= d;
				if (!Channel.nTick)
				{
					NextByte(Channel);
					Channel.nTick = nPer;
				}
			}
			Acc[IsRight(i) ? 1 : 0] += nSum * Channel.nVol;
		}
		const float nScale = 1.0f / nTicks;
		pOut[2 * f] += Acc[0] * nScale;
		pOut[2 * f + 1] += Acc[1] * nScale;
	}
}
