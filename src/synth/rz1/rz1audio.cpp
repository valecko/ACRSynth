//
// rz1audio.cpp
//
// ACRSynth: engine RZ1 – dva uPD934G Casio RZ-1, port upd934g_device a zapojení
// z rz1.cpp (MAME, BSD-3-Clause, Dirk Best), viz rz1audio.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/rz1/rz1audio.h"

#include <math.h>
#include <string.h>

namespace
{
	using A = CRZ1Audio;

	inline float Clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

	// Zvuk: čip, kanál, začátek a začátek dalšího vzorku (konec = další − 1).
	// Rozložení ROM podle R-Massive „Casio RZ-1 PCM Sound ROM Hacking“ (délky
	// zvuků ve vzorcích); v ROM A je za otevřeným hi-hatem ještě klik metronomu
	// (31108–31615) a prázdné místo, v ROM B končí crash na konci ROM (další
	// adresa = začátek vzorkové RAM 0x8000).
	struct TSampleDef
	{
		A::TChip Chip;
		unsigned nChannel;
		uint32_t nStart;
		uint32_t nNext;
	};
	const TSampleDef Samples[A::NumSounds] = {
		{A::ChipB, 0, 0, 3791},        // Tom 1
		{A::ChipB, 0, 3791, 7635},     // Tom 2
		{A::ChipB, 1, 7635, 11722},    // Tom 3
		{A::ChipB, 1, 11722, 13349},   // Bass drum
		{A::ChipB, 2, 16573, 17876},   // Rimshot
		{A::ChipB, 2, 13349, 16573},   // Snare drum
		{A::ChipB, 3, 17876, 19099},   // Closed hi-hat
		{A::ChipB, 3, 19099, 31108},   // Open hi-hat
		{A::ChipC, 0, 0, 2511},        // Claps
		{A::ChipC, 0, 2511, 16446},    // Ride
		{A::ChipC, 1, 16446, 18397},   // Cowbell
		{A::ChipC, 1, 18397, 0x8000},  // Crash
		{A::ChipC, 2, 0x8000, 0x9000}, // Sample 1 (RAM „sample1“)
		{A::ChipC, 2, 0x9000, 0xA000}, // Sample 2
		{A::ChipC, 3, 0xA000, 0xB000}, // Sample 3 (RAM „sample2“)
		{A::ChipC, 3, 0xB000, 0xC000}, // Sample 4
	};

	// Efekt → zisk (adjust[] v upd934g_device::sound_stream_update)
	constexpr float EffectGain[4] = {0.4f, 0.7f, 0.4f, 1.0f};

	// int8 × 4 / (32768 / 64) = int8 / 128; výstup sníží na rezervu pro více zvuků
	constexpr float OutputScale = 0.625f;
}

CRZ1Audio::CRZ1Audio(unsigned nSampleRate)
	: m_nSampleRate(static_cast<float>(nSampleRate)),
	  m_pRom{},
	  m_nUserLength{},
	  m_nMaster(0.0f)
{
	memset(m_UserRam, 0, sizeof(m_UserRam));
	for (unsigned s = 0; s < NumSounds; ++s)
	{
		m_nTune[s] = 0.0f;
		m_nRate[s] = SampleRate;
		m_nVolume[s] = 100.0f;
		m_nPan[s] = 50.0f;
		UpdateGain(s);
	}
	SetMasterVolume(DefaultMasterVolume);
}

void CRZ1Audio::SetUserSample(unsigned nIndex, const int8_t* pData, size_t nLength)
{
	if (nIndex >= NumUserSamples)
		return;
	if (nLength > UserSampleSize)
		nLength = UserSampleSize;
	int8_t* pRam = m_UserRam + nIndex * UserSampleSize;
	memset(pRam, 0, UserSampleSize);
	if (pData && nLength)
		memcpy(pRam, pData, nLength);
	m_nUserLength[nIndex] = pData ? nLength : 0;
}

void CRZ1Audio::Reset()
{
	for (auto& Chip : m_Channel)
		for (TChannel& Channel : Chip)
			Channel = TChannel();
}

uint32_t CRZ1Audio::GetSoundStart(TSound Sound)
{
	return Sound < NumSounds ? Samples[Sound].nStart : 0;
}

uint32_t CRZ1Audio::GetSoundLength(TSound Sound) const
{
	if (Sound >= NumSounds)
		return 0;
	if (Sound >= Sample1)
		return static_cast<uint32_t>(m_nUserLength[Sound - Sample1]);
	// Hraje se od začátku do adresy dalšího vzorku − 1 (bez ní)
	return Samples[Sound].nNext - 1 - Samples[Sound].nStart;
}

CRZ1Audio::TChip CRZ1Audio::GetSoundChip(TSound Sound)
{
	return Sound < NumSounds ? Samples[Sound].Chip : ChipB;
}

unsigned CRZ1Audio::GetSoundChannel(TSound Sound)
{
	return Sound < NumSounds ? Samples[Sound].nChannel : 0;
}

float CRZ1Audio::ReadSample(TChip Chip, uint32_t nAddress) const
{
	int8_t nValue = 0;
	if (nAddress < RomSize)
	{
		const uint8_t* pRom = m_pRom[Chip == ChipB ? RomA : RomB];
		nValue = pRom ? static_cast<int8_t>(pRom[nAddress]) : 0;
	}
	else if (Chip == ChipC && nAddress < 0xC000)
		nValue = m_UserRam[nAddress - RomSize];
	return static_cast<float>(nValue) / 128.0f;
}

void CRZ1Audio::Play(TSound Sound, TEffect Effect)
{
	if (Sound >= NumSounds)
		return;
	const TSampleDef& Def = Samples[Sound];
	const uint32_t nLength = GetSoundLength(Sound);
	if (!nLength)
		return; // prázdný vzorek: firmware by ho nespustil

	// write(0): kanál přejde na nový vzorek od jeho začátku
	TChannel& Channel = m_Channel[Def.Chip][Def.nChannel];
	Channel.nSound = Sound;
	Channel.nPos = Def.nStart;
	Channel.nEnd = Sound >= Sample1 ? Def.nStart + nLength : Def.nNext - 1;
	Channel.nGain = EffectGain[Effect & 3];
	Channel.nPhase = 0.0f;
	Channel.nPrev = Channel.nCur;
	Channel.nCur = ReadSample(Def.Chip, Channel.nPos) * Channel.nGain;
}

void CRZ1Audio::SetTune(TSound Sound, float nSemitones)
{
	if (Sound >= NumSounds)
		return;
	m_nTune[Sound] = Clamp(nSemitones, -24.0f, 24.0f);
	m_nRate[Sound] = SampleRate * powf(2.0f, m_nTune[Sound] / 12.0f);
}

void CRZ1Audio::SetVolume(TSound Sound, float nPercent)
{
	if (Sound >= NumSounds)
		return;
	m_nVolume[Sound] = Clamp(nPercent, 0.0f, 100.0f);
	UpdateGain(Sound);
}

void CRZ1Audio::SetPan(TSound Sound, float nPercent)
{
	if (Sound >= NumSounds)
		return;
	m_nPan[Sound] = Clamp(nPercent, 0.0f, 100.0f);
	UpdateGain(Sound);
}

void CRZ1Audio::SetMasterVolume(float nPercent)
{
	m_nMaster = Clamp(nPercent, 0.0f, 100.0f) / 100.0f * OutputScale;
}

void CRZ1Audio::UpdateGain(unsigned nSound)
{
	// Vyvážení: uprostřed oba kanály plně, ke kraji se druhý ztlumí
	const float nVolume = m_nVolume[nSound] / 100.0f;
	m_nGainLeft[nSound] = nVolume * Clamp((100.0f - m_nPan[nSound]) / 50.0f, 0.0f, 1.0f);
	m_nGainRight[nSound] = nVolume * Clamp(m_nPan[nSound] / 50.0f, 0.0f, 1.0f);
}

void CRZ1Audio::Step(TChannel& Channel, TChip Chip)
{
	Channel.nPrev = Channel.nCur;
	if (Channel.nSound < 0)
		return;
	// sound_stream_update: po vzorku ++pos, při pos >= end konec
	if (++Channel.nPos >= Channel.nEnd)
	{
		Channel.nSound = -1;
		Channel.nCur = 0.0f;
		return;
	}
	Channel.nCur = ReadSample(Chip, Channel.nPos) * Channel.nGain;
}

unsigned CRZ1Audio::GetActiveVoices() const
{
	unsigned n = 0;
	for (const auto& Chip : m_Channel)
		for (const TChannel& Channel : Chip)
			n += Channel.nSound >= 0 ? 1 : 0;
	return n;
}

void CRZ1Audio::Render(float* pOut, size_t nFrames)
{
	for (size_t n = 0; n < nFrames; ++n)
	{
		float nLeft = 0.0f, nRight = 0.0f;
		for (unsigned c = 0; c < NumChips; ++c)
		{
			for (TChannel& Channel : m_Channel[c])
			{
				if (Channel.nSound < 0 && Channel.nPrev == 0.0f)
					continue;
				// Zvuk pro panorama: hrající, nebo dozvuk posledního kroku interpolace
				const int nSound = Channel.nSound;
				if (nSound >= 0)
				{
					Channel.nPhase += m_nRate[nSound] / m_nSampleRate;
					while (Channel.nPhase >= 1.0f && Channel.nSound >= 0)
					{
						Channel.nPhase -= 1.0f;
						Step(Channel, static_cast<TChip>(c));
					}
				}
				const float x = Channel.nPrev + (Channel.nCur - Channel.nPrev) * Channel.nPhase;
				if (Channel.nSound < 0)
				{
					// Konec vzorku: poslední krok interpolace k nule a ticho
					Channel.nPrev = 0.0f;
					Channel.nPhase = 0.0f;
				}
				if (nSound >= 0)
				{
					nLeft += x * m_nGainLeft[nSound];
					nRight += x * m_nGainRight[nSound];
				}
			}
		}
		pOut[2 * n] = nLeft * m_nMaster;
		pOut[2 * n + 1] = nRight * m_nMaster;
	}
}
