//
// tr707core.cpp
//
// ACRSynth: engine TR707 – MIDI vrstva (kity, CC), viz tr707core.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/tr707/tr707core.h"

namespace
{
	using A = CTR707Audio;
	using S = CTR707Core::TSound;

	// Zvuk: bit spouštění (hlas), bity voice_select_w (maska, hodnota)
	struct TSoundDef
	{
		const char* pName;
		unsigned nVoice;
		uint8_t nSelectMask;
		uint8_t nSelect;
	};

	const TSoundDef Sounds[CTR707Core::NumSounds] = {
		{"Bass Drum 1", A::MuxBass, 0x01, 0x00},
		{"Bass Drum 2", A::MuxBass, 0x01, 0x01},
		{"Snare Drum 1", A::MuxSnare, 0x02, 0x00},
		{"Snare Drum 2", A::MuxSnare, 0x02, 0x02},
		{"Low Tom", A::MuxLowTom, 0, 0},
		{"Mid Tom", A::MuxMidTom, 0, 0},
		{"Hi Tom", A::MuxHiTom, 0, 0},
		{"Rimshot", A::MuxRimshot, 0x40, 0x00},
		{"Cowbell", A::MuxRimshot, 0x40, 0x40},
		{"Handclap", A::MuxHandclap, 0x80, 0x00},
		{"Tambourine", A::MuxHandclap, 0x80, 0x80},
		{"Closed Hi Hat", A::MuxHiHat, 0x20, 0x20},
		{"Open Hi Hat", A::MuxHiHat, 0x20, 0x00},
		{"Crash Cymbal", A::NumMuxVoices + A::CymbalCrash, 0, 0},
		{"Ride Cymbal", A::NumMuxVoices + A::CymbalRide, 0, 0},
	};

	// GM mapa bicích
	struct TGMNote
	{
		uint8_t nNote;
		S Sound;
	};
	const TGMNote GMMap[] = {
		{35, S::SoundBass2},      // Acoustic Bass Drum
		{36, S::SoundBass1},      // Bass Drum 1
		{37, S::SoundRimshot},    // Side Stick
		{38, S::SoundSnare1},     // Acoustic Snare
		{39, S::SoundHandclap},   // Hand Clap
		{40, S::SoundSnare2},     // Electric Snare
		{41, S::SoundLowTom},     // Low Floor Tom
		{42, S::SoundClosedHat},  // Closed Hi-Hat
		{43, S::SoundLowTom},     // High Floor Tom
		{44, S::SoundClosedHat},  // Pedal Hi-Hat
		{45, S::SoundMidTom},     // Low Tom
		{46, S::SoundOpenHat},    // Open Hi-Hat
		{47, S::SoundMidTom},     // Low-Mid Tom
		{48, S::SoundHiTom},      // Hi-Mid Tom
		{49, S::SoundCrash},      // Crash Cymbal 1
		{50, S::SoundHiTom},      // High Tom
		{51, S::SoundRide},       // Ride Cymbal 1
		{52, S::SoundCrash},      // Chinese Cymbal
		{53, S::SoundRide},       // Ride Bell
		{54, S::SoundTambourine}, // Tambourine
		{55, S::SoundCrash},      // Splash Cymbal
		{56, S::SoundCowbell},    // Cowbell
		{57, S::SoundCrash},      // Crash Cymbal 2
		{59, S::SoundRide},       // Ride Cymbal 2
	};

	// Pady 1–16 (pad 12 a 13 = Closed Hi Hat)
	const S Pads[CTR707Core::NumPads] = {
		S::SoundBass1, S::SoundBass2, S::SoundSnare1, S::SoundSnare2, S::SoundLowTom, S::SoundMidTom,
		S::SoundHiTom, S::SoundRimshot, S::SoundCowbell, S::SoundHandclap, S::SoundTambourine,
		S::SoundClosedHat, S::SoundClosedHat, S::SoundOpenHat, S::SoundCrash, S::SoundRide,
	};

	const char* const KitNames[CTR707Core::NumKits] = {"GM kit", "GM mono kit", "TR-707 pads"};

	// Knoby (CC 102–109) a táhla (CC 110–117) → hlasy / kanály mixu
	struct TGroup
	{
		unsigned Items[3];
		unsigned nCount;
	};
	const TGroup KnobGroups[8] = {
		{{A::MuxBass}, 1},
		{{A::MuxSnare}, 1},
		{{A::MuxLowTom, A::MuxMidTom, A::MuxHiTom}, 3},
		{{A::MuxRimshot}, 1},
		{{A::MuxHandclap}, 1},
		{{A::MuxHiHat}, 1},
		{{A::NumMuxVoices + A::CymbalCrash}, 1},
		{{A::NumMuxVoices + A::CymbalRide}, 1},
	};
	const TGroup FaderGroups[8] = {
		{{A::MixBass}, 1},
		{{A::MixSnare}, 1},
		{{A::MixLowTom, A::MixMidTom, A::MixHiTom}, 3},
		{{A::MixRimshot}, 1},
		{{A::MixHandclap}, 1},
		{{A::MixHiHat}, 1},
		{{A::MixCrash}, 1},
		{{A::MixRide}, 1},
	};

	inline float CCToPercent(uint8_t nValue) { return nValue * 100.0f / 127.0f; }
	// 0–127 → ±12 půltónů, 64 = originál
	inline float CCToSemitones(uint8_t nValue) { return (static_cast<int>(nValue) - 64) * 12.0f / 63.0f; }
}

// Vzorkové ROM podle ROM_START(tr707) v MAME (firmware os_rom_firmware.ic13 se nepoužívá)
const CTR707Core::TRomFile CTR707Core::RomFiles[NumRomFiles] = {
	{"hn61256p_c71_15179694.ic34", A::RomVoices, 0x0000, 0xa196489b},
	{"hn61256p_c72_15179695.ic35", A::RomVoices, 0x8000, 0xb05302e5},
	{"hn61256p_c73_15179696.ic19", A::RomCrash, 0x0000, 0xb0bea07f},
	{"hn61256p_c74_15179697.ic22", A::RomRide, 0x0000, 0x9411943a},
};

uint32_t CTR707Core::CRC32(const uint8_t* pData, size_t nSize)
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

CTR707Core::CTR707Core(unsigned nSampleRate)
	: m_Audio(nSampleRate),
	  m_nChannel(10),
	  m_nKit(0),
	  m_LastSound(SoundNone)
{
	SetKit(0);
}

const char* CTR707Core::GetKitName(unsigned nKit)
{
	return nKit < NumKits ? KitNames[nKit] : "";
}

const char* CTR707Core::GetSoundName(TSound Sound)
{
	return Sound >= 0 && Sound < NumSounds ? Sounds[Sound].pName : "";
}

void CTR707Core::SetKit(unsigned nKit)
{
	if (nKit >= NumKits)
		return;
	m_nKit = nKit;
	m_Audio.SetOriginalPan(nKit != 1);
}

void CTR707Core::ResetControls()
{
	for (unsigned v = 0; v < A::NumVoices; ++v)
		m_Audio.SetTune(v, 0.0f);
	for (unsigned c = 0; c < A::NumMixChannels; ++c)
		m_Audio.SetLevel(static_cast<A::TMix>(c), A::DefaultLevel);
	m_Audio.SetMasterVolume(A::DefaultMasterVolume);
	SetKit(m_nKit);
}

CTR707Core::TSound CTR707Core::NoteToSound(unsigned nKit, uint8_t nNote) const
{
	if (nKit == 2)
		return nNote >= PadBaseNote && nNote < PadBaseNote + NumPads ? Pads[nNote - PadBaseNote] : SoundNone;

	for (const TGMNote& Entry : GMMap)
		if (Entry.nNote == nNote)
			return Entry.Sound;
	return SoundNone;
}

uint8_t CTR707Core::VelocityToAccent(uint8_t nVelocity)
{
	if (nVelocity > 127)
		nVelocity = 127;
	return static_cast<uint8_t>(24 + (nVelocity * 39 + 63) / 127);
}

void CTR707Core::Trigger(TSound Sound, uint8_t nVelocity)
{
	if (Sound < 0 || Sound >= NumSounds)
		return;
	const TSoundDef& Def = Sounds[Sound];

	// Jako firmware: akcent, výběr variant, pak impuls spouštění
	m_Audio.AccentLevelWrite(VelocityToAccent(nVelocity));
	if (Def.nSelectMask)
		m_Audio.VoiceSelectWrite(static_cast<uint8_t>((m_Audio.GetVoiceSelect() & ~Def.nSelectMask) | Def.nSelect));
	m_Audio.Trigger(Def.nVoice);
	m_LastSound = Sound;
}

void CTR707Core::ShortMessage(uint32_t nMessage)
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
				m_Audio.SetLevel(static_cast<A::TMix>(Group.Items[i]), CCToPercent(nData2));
		}
		else if (nData1 == MasterVolumeCC || (nData1 == 7 && bNoteChannel))
			m_Audio.SetMasterVolume(CCToPercent(nData2));
		else if (nData1 == 120 && bNoteChannel)
			m_Audio.Reset();
	}
}
