//
// rz1core.cpp
//
// ACRSynth: engine RZ1 – MIDI vrstva (kity, CC, WAV vzorky), viz rz1core.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/rz1/rz1core.h"

namespace
{
	using A = CRZ1Audio;

	const char* const SoundNames[A::NumSounds] = {"Tom 1", "Tom 2", "Tom 3", "Bass Drum", "Rim Shot", "Snare Drum",
	                                              "Closed HH", "Open HH", "Claps", "Ride", "Cowbell", "Crash",
	                                              "Sample 1", "Sample 2", "Sample 3", "Sample 4"};

	struct TGMNote
	{
		uint8_t nNote;
		A::TSound Sound;
	};
	const TGMNote GMMap[] = {
		{35, A::BassDrum},    // Acoustic Bass Drum
		{36, A::BassDrum},    // Bass Drum 1
		{37, A::Rimshot},     // Side Stick
		{38, A::SnareDrum},   // Acoustic Snare
		{39, A::Claps},       // Hand Clap
		{40, A::SnareDrum},   // Electric Snare
		{41, A::Tom3},        // Low Floor Tom
		{42, A::ClosedHiHat}, // Closed Hi-Hat
		{43, A::Tom3},        // High Floor Tom
		{44, A::ClosedHiHat}, // Pedal Hi-Hat
		{45, A::Tom2},        // Low Tom
		{46, A::OpenHiHat},   // Open Hi-Hat
		{47, A::Tom2},        // Low-Mid Tom
		{48, A::Tom1},        // Hi-Mid Tom
		{49, A::Crash},       // Crash Cymbal 1
		{50, A::Tom1},        // High Tom
		{51, A::Ride},        // Ride Cymbal 1
		{52, A::Crash},       // Chinese Cymbal
		{53, A::Ride},        // Ride Bell
		{55, A::Crash},       // Splash Cymbal
		{56, A::Cowbell},     // Cowbell
		{57, A::Crash},       // Crash Cymbal 2
		{59, A::Ride},        // Ride Cymbal 2
	};

	// Tlačítka zvuků v pořadí panelu (TOM1–3, B D, RIM, S D, hi-hat, CLAPS, RIDE,
	// COWBELL, CRASH, SAMPLE 1–4) – pořadí enumu TSound
	const char* const KitNames[CRZ1Core::NumKits] = {"GM kit", "GM stereo kit", "RZ-1 pads"};

	// Panorama pro „GM stereo kit“ (0 = vlevo, 100 = vpravo), z pohledu hráče
	const float StereoPan[A::NumSounds] = {
		42, 55, 68, // tomy
		50,         // basový buben
		55, 50,     // rimshot, virbl
		35, 35,     // hi-hat
		58, 70,     // tleskání, ride
		45, 30,     // zvon, crash
		40, 60, 40, 60, // vzorky
	};

	struct TGroup
	{
		A::TSound Items[4];
		unsigned nCount;
	};
	const TGroup KnobGroups[8] = {
		{{A::BassDrum}, 1},
		{{A::SnareDrum}, 1},
		{{A::Rimshot}, 1},
		{{A::Tom1, A::Tom2, A::Tom3}, 3},
		{{A::ClosedHiHat, A::OpenHiHat}, 2},
		{{A::Claps}, 1},
		{{A::Cowbell}, 1},
		{{A::Ride, A::Crash}, 2},
	};
	const TGroup FaderGroups[8] = {
		{{A::BassDrum}, 1},
		{{A::SnareDrum}, 1},
		{{A::Rimshot}, 1},
		{{A::Tom1, A::Tom2, A::Tom3}, 3},
		{{A::ClosedHiHat, A::OpenHiHat}, 2},
		{{A::Claps, A::Cowbell}, 2},
		{{A::Ride, A::Crash}, 2},
		{{A::Sample1, A::Sample2, A::Sample3, A::Sample4}, 4},
	};

	inline float CCToPercent(uint8_t nValue) { return nValue * 100.0f / 127.0f; }
	inline float CCToSemitones(uint8_t nValue) { return (static_cast<int>(nValue) - 64) * 12.0f / 63.0f; }

	inline uint32_t Le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
	inline uint16_t Le16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
}

const CRZ1Core::TRomFile CRZ1Core::RomFiles[NumRomFiles] = {
	{"sound_a.cm5", A::RomA, 0xc643ff24},
	{"sound_b.cm6", A::RomB, 0xee5b703e},
};

const char* const CRZ1Core::SampleFiles[A::NumUserSamples] = {"sample1.wav", "sample2.wav", "sample3.wav", "sample4.wav"};

uint32_t CRZ1Core::CRC32(const uint8_t* pData, size_t nSize)
{
	uint32_t nCRC = 0xFFFFFFFFu;
	for (size_t i = 0; i < nSize; ++i)
	{
		nCRC ^= pData[i];
		for (int b = 0; b < 8; ++b)
			nCRC = (nCRC >> 1) ^ (0xEDB88320u & (0u - (nCRC & 1u)));
	}
	return ~nCRC;
}

size_t CRZ1Core::DecodeWav(const uint8_t* pData, size_t nSize, int8_t* pOut, size_t nMax)
{
	if (!pData || nSize < 12 || Le32(pData) != 0x46464952u || Le32(pData + 8) != 0x45564157u) // RIFF, WAVE
		return 0;

	unsigned nChannels = 0, nBits = 0;
	uint32_t nRate = 0;
	const uint8_t* pSamples = nullptr;
	size_t nBytes = 0;
	for (size_t nPos = 12; nPos + 8 <= nSize;)
	{
		const uint32_t nId = Le32(pData + nPos);
		size_t nLen = Le32(pData + nPos + 4);
		const uint8_t* pChunk = pData + nPos + 8;
		if (nLen > nSize - nPos - 8)
			nLen = nSize - nPos - 8;
		if (nId == 0x20746D66u && nLen >= 16) // "fmt "
		{
			if (Le16(pChunk) != 1) // jen PCM
				return 0;
			nChannels = Le16(pChunk + 2);
			nRate = Le32(pChunk + 4);
			nBits = Le16(pChunk + 14);
		}
		else if (nId == 0x61746164u) // "data"
		{
			pSamples = pChunk;
			nBytes = nLen;
		}
		nPos += 8 + nLen + (nLen & 1);
	}
	if (!pSamples || !nRate || (nChannels != 1 && nChannels != 2) || (nBits != 8 && nBits != 16))
		return 0;

	const size_t nFrameBytes = nChannels * nBits / 8;
	const size_t nFrames = nBytes / nFrameBytes;
	if (!nFrames)
		return 0;

	// Vzorek vstupu jako −1..1 (stereo průměrem)
	auto Input = [&](size_t i) -> float {
		const uint8_t* p = pSamples + i * nFrameBytes;
		float x = 0.0f;
		for (unsigned c = 0; c < nChannels; ++c)
			x += nBits == 8 ? (p[c] - 128) / 128.0f : static_cast<int16_t>(Le16(p + 2 * c)) / 32768.0f;
		return x / nChannels;
	};

	// Převzorkování na 20 kHz lineární interpolací
	const double nStep = static_cast<double>(nRate) / CRZ1Audio::SampleRate;
	size_t nOut = 0;
	for (double t = 0.0; nOut < nMax; t += nStep)
	{
		const size_t i = static_cast<size_t>(t);
		if (i >= nFrames)
			break;
		const float f = static_cast<float>(t - i);
		const float a = Input(i);
		const float b = i + 1 < nFrames ? Input(i + 1) : a;
		float x = (a + (b - a) * f) * 128.0f;
		x = x > 127.0f ? 127.0f : (x < -128.0f ? -128.0f : x);
		pOut[nOut++] = static_cast<int8_t>(x < 0.0f ? x - 0.5f : x + 0.5f);
	}
	return nOut;
}

CRZ1Core::CRZ1Core(unsigned nSampleRate)
	: m_Audio(nSampleRate),
	  m_nChannel(10),
	  m_nKit(0),
	  m_nLastSound(-1)
{
	ApplyKitPan();
}

const char* CRZ1Core::GetKitName(unsigned nKit)
{
	return nKit < NumKits ? KitNames[nKit] : "";
}

const char* CRZ1Core::GetSoundName(int nSound)
{
	return nSound >= 0 && nSound < A::NumSounds ? SoundNames[nSound] : "";
}

void CRZ1Core::SetKit(unsigned nKit)
{
	if (nKit >= NumKits)
		return;
	m_nKit = nKit;
	ApplyKitPan();
}

void CRZ1Core::ApplyKitPan()
{
	for (unsigned s = 0; s < A::NumSounds; ++s)
		m_Audio.SetPan(static_cast<A::TSound>(s), m_nKit == 1 ? StereoPan[s] : 50.0f);
}

void CRZ1Core::ResetControls()
{
	for (unsigned s = 0; s < A::NumSounds; ++s)
	{
		m_Audio.SetTune(static_cast<A::TSound>(s), 0.0f);
		m_Audio.SetVolume(static_cast<A::TSound>(s), 100.0f);
	}
	m_Audio.SetMasterVolume(A::DefaultMasterVolume);
	ApplyKitPan();
}

int CRZ1Core::NoteToSound(unsigned nKit, uint8_t nNote) const
{
	if (nKit == 2)
		return nNote >= PadBaseNote && nNote < PadBaseNote + A::NumSounds ? nNote - PadBaseNote : -1;

	if (nNote >= SampleBaseNote && nNote < SampleBaseNote + A::NumUserSamples)
		return A::Sample1 + (nNote - SampleBaseNote);
	for (const TGMNote& Entry : GMMap)
		if (Entry.nNote == nNote)
			return Entry.Sound;
	return -1;
}

void CRZ1Core::Trigger(int nSound, uint8_t nVelocity)
{
	if (nSound < 0 || nSound >= A::NumSounds)
		return;
	m_Audio.Play(static_cast<A::TSound>(nSound), nVelocity >= AccentVelocity ? A::EffectAccent : A::EffectNormal);
	m_nLastSound = nSound;
}

void CRZ1Core::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	if (nStatus == 0xFF)
	{
		m_Audio.Reset();
		ResetControls();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const uint8_t nType = nStatus & 0xF0;
	const bool bNoteChannel = m_nChannel == 0 || (nStatus & 0x0F) == m_nChannel - 1;

	if (nType == 0x90 && nData2 > 0)
	{
		if (bNoteChannel)
			Trigger(NoteToSound(m_nKit, nData1), nData2);
	}
	else if (nType == 0xC0)
	{
		if (bNoteChannel)
			SetKit(nData1 % NumKits);
	}
	else if (nType == 0xB0)
	{
		if (nData1 >= KnobBaseCC && nData1 < KnobBaseCC + 8)
		{
			const TGroup& Group = KnobGroups[nData1 - KnobBaseCC];
			for (unsigned i = 0; i < Group.nCount; ++i)
				m_Audio.SetTune(Group.Items[i], CCToSemitones(nData2));
		}
		else if (nData1 >= FaderBaseCC && nData1 < FaderBaseCC + 8)
		{
			const TGroup& Group = FaderGroups[nData1 - FaderBaseCC];
			for (unsigned i = 0; i < Group.nCount; ++i)
				m_Audio.SetVolume(Group.Items[i], CCToPercent(nData2));
		}
		else if (nData1 == MasterVolumeCC || (nData1 == 7 && bNoteChannel))
			m_Audio.SetMasterVolume(CCToPercent(nData2));
		else if (nData1 == 120 && bNoteChannel)
			m_Audio.Reset();
	}
}
