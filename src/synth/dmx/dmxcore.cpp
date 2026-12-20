//
// dmxcore.cpp
//
// ACRSynth: engine DMX – MIDI vrstva (kity, CC), viz dmxcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/dmx/dmxcore.h"

namespace
{
	using A = CDmxAudio;

	struct TSoundDef
	{
		const char* pName;
		A::TVoice Voice;
		uint8_t nMode; // 1 = TR0, 2 = TR1, 3 = TR0 + TR1
	};

	// Tlačítko N = režim N (firmware se neemuluje): u basu a virblu 3 = plný Iref,
	// hi-hat 1 = krátké doznění, 2 = pozdní doznění, 3 = bez doznění; tomy 1 =
	// nejvyšší, 3 = nejnižší; perkuse a činel 1/2 = druhá polovina EPROM
	// (tamburína, shaker, ride), 3 = první polovina (rimshot, tleskání, crash).
	const TSoundDef Sounds[CDmxCore::NumSounds] = {
		{"Bass 1", A::VoiceBass, 1},
		{"Bass 2", A::VoiceBass, 2},
		{"Bass 3", A::VoiceBass, 3},
		{"Snare 1", A::VoiceSnare, 1},
		{"Snare 2", A::VoiceSnare, 2},
		{"Snare 3", A::VoiceSnare, 3},
		{"Hihat closed", A::VoiceHihat, 1},
		{"Hihat accent", A::VoiceHihat, 2},
		{"Hihat open", A::VoiceHihat, 3},
		{"Tom 1", A::VoiceSmallToms, 1},
		{"Tom 2", A::VoiceSmallToms, 2},
		{"Tom 3", A::VoiceSmallToms, 3},
		{"Tom 4", A::VoiceLargeToms, 1},
		{"Tom 5", A::VoiceLargeToms, 2},
		{"Tom 6", A::VoiceLargeToms, 3},
		{"Ride 1", A::VoiceCymbal, 1},
		{"Ride 2", A::VoiceCymbal, 2},
		{"Crash", A::VoiceCymbal, 3},
		{"Tamb 1", A::VoicePerc1, 1},
		{"Tamb 2", A::VoicePerc1, 2},
		{"Rimshot", A::VoicePerc1, 3},
		{"Shake 1", A::VoicePerc2, 1},
		{"Shake 2", A::VoicePerc2, 2},
		{"Claps", A::VoicePerc2, 3},
	};

	using S = CDmxCore::TSound;

	// Varianta podle velocity: tři úrovně (bas, virbl) nebo dvě (měkká / tvrdá)
	enum TVelocity
	{
		Fixed,    // vždy Sound
		TwoLevel, // velocity >= 64 → Loud, jinak Sound
		ThreeLevel // >= 96 → Sound + 2, >= 48 → Sound + 1, jinak Sound
	};

	struct TGMNote
	{
		uint8_t nNote;
		S Sound;
		TVelocity Velocity;
		S Loud;
	};

	const TGMNote GMMap[] = {
		{35, S::SoundBass1, ThreeLevel, S::SoundNone},        // Acoustic Bass Drum
		{36, S::SoundBass1, ThreeLevel, S::SoundNone},        // Bass Drum 1
		{37, S::SoundRimshot, Fixed, S::SoundNone},           // Side Stick
		{38, S::SoundSnare1, ThreeLevel, S::SoundNone},       // Acoustic Snare
		{39, S::SoundClaps, Fixed, S::SoundNone},             // Hand Clap
		{40, S::SoundSnare1, ThreeLevel, S::SoundNone},       // Electric Snare
		{41, S::SoundTom6, Fixed, S::SoundNone},              // Low Floor Tom
		{42, S::SoundHihatClosed, TwoLevel, S::SoundHihatAccent}, // Closed Hi-Hat (>= 96 accent, viz NoteToSound)
		{43, S::SoundTom5, Fixed, S::SoundNone},              // High Floor Tom
		{44, S::SoundHihatClosed, Fixed, S::SoundNone},       // Pedal Hi-Hat
		{45, S::SoundTom4, Fixed, S::SoundNone},              // Low Tom
		{46, S::SoundHihatOpen, Fixed, S::SoundNone},         // Open Hi-Hat
		{47, S::SoundTom3, Fixed, S::SoundNone},              // Low-Mid Tom
		{48, S::SoundTom2, Fixed, S::SoundNone},              // Hi-Mid Tom
		{49, S::SoundCrash, Fixed, S::SoundNone},             // Crash Cymbal 1
		{50, S::SoundTom1, Fixed, S::SoundNone},              // High Tom
		{51, S::SoundRide1, TwoLevel, S::SoundRide2},         // Ride Cymbal 1
		{52, S::SoundCrash, Fixed, S::SoundNone},             // Chinese Cymbal
		{53, S::SoundRide2, Fixed, S::SoundNone},             // Ride Bell
		{54, S::SoundTamb1, TwoLevel, S::SoundTamb2},         // Tambourine
		{55, S::SoundCrash, Fixed, S::SoundNone},             // Splash Cymbal
		{57, S::SoundCrash, Fixed, S::SoundNone},             // Crash Cymbal 2
		{59, S::SoundRide1, TwoLevel, S::SoundRide2},         // Ride Cymbal 2
		{69, S::SoundShake1, TwoLevel, S::SoundShake2},       // Cabasa
		{70, S::SoundShake1, TwoLevel, S::SoundShake2},       // Maracas
		{82, S::SoundShake1, TwoLevel, S::SoundShake2},       // Shaker
	};

	// Kit 2: tlačítka panelu po sobě od noty 36
	constexpr uint8_t PanelBaseNote = 36;

	const char* const KitNames[CDmxCore::NumKits] = {"GM kit", "GM stereo kit", "DMX keys"};

	inline float CCToPercent(uint8_t nValue) { return nValue * 100.0f / 127.0f; }
}

// Vzorkové EPROM 2732 podle ROM_START(obdmx) v MAME (firmware Z80 dmx_*.u17/u18 se nepoužívá)
const CDmxCore::TRomFile CDmxCore::RomFiles[NumRomFiles] = {
	{"21kick.u7", A::VoiceBass, 0x0000, 0x3ab63275},
	{"snare6.u7", A::VoiceSnare, 0x0000, 0xeca57ad7},
	{"hat1a.u7", A::VoiceHihat, 0x0000, 0x36e934f9},
	{"stom5.u7", A::VoiceSmallToms, 0x0000, 0xe8022d72},
	{"sfltom2.u7", A::VoiceLargeToms, 0x0000, 0xf5b48db0},
	{"stik.u7", A::VoicePerc1, 0x0000, 0x61af39e3},
	{"shake6.u7", A::VoicePerc2, 0x0000, 0x00549f07},
	{"crash1.u12", A::VoiceCymbal, 0x0000, 0x40d584af},
	{"crash2.u11", A::VoiceCymbal, 0x1000, 0x8daf2447},
	{"crash3.u10", A::VoiceCymbal, 0x2000, 0x4a41c86d},
	{"crash4.u9", A::VoiceCymbal, 0x3000, 0xb30876a9},
	{"ride2a1.u8", A::VoiceCymbal, 0x4000, 0x17c960e8},
	{"ride2a2.u7", A::VoiceCymbal, 0x5000, 0x5b2198d0},
	{"ride2a3.u6", A::VoiceCymbal, 0x6000, 0x4f67cacb},
	{"ride2a4.u5", A::VoiceCymbal, 0x7000, 0x25656751},
};

CDmxCore::CDmxCore(unsigned nSampleRate)
	: m_Audio(nSampleRate),
	  m_nChannel(10),
	  m_nKit(0),
	  m_LastSound(SoundNone)
{
	SetKit(0);
}

const char* CDmxCore::GetKitName(unsigned nKit)
{
	return nKit < NumKits ? KitNames[nKit] : "";
}

const char* CDmxCore::GetSoundName(TSound Sound)
{
	return Sound >= 0 && Sound < NumSounds ? Sounds[Sound].pName : "";
}

void CDmxCore::GetSoundTrigger(TSound Sound, unsigned& nVoice, unsigned& nMode)
{
	nVoice = nMode = 0;
	if (Sound < 0 || Sound >= NumSounds)
		return;
	nVoice = Sounds[Sound].Voice;
	nMode = Sounds[Sound].nMode;
}

void CDmxCore::SetKit(unsigned nKit)
{
	if (nKit >= NumKits)
		return;
	m_nKit = nKit;
	// Kit 0 = mono výstup, ostatní stereo (pevné panorama karet)
	m_Audio.SetStereo(nKit != 0);
}

void CDmxCore::ResetControls()
{
	for (unsigned f = 0; f < A::NumFaders; ++f)
	{
		m_Audio.SetPitch(static_cast<A::TFader>(f), A::DefaultPitch);
		m_Audio.SetVolume(static_cast<A::TFader>(f), A::DefaultVolume);
	}
	m_Audio.SetMasterVolume(A::DefaultMasterVolume);
	SetKit(m_nKit);
}

CDmxCore::TSound CDmxCore::NoteToSound(unsigned nKit, uint8_t nNote, uint8_t nVelocity) const
{
	if (nKit == 2)
	{
		if (nNote >= PanelBaseNote && nNote < PanelBaseNote + NumSounds)
			return static_cast<TSound>(nNote - PanelBaseNote);
		return SoundNone;
	}

	for (const TGMNote& Entry : GMMap)
	{
		if (Entry.nNote != nNote)
			continue;
		switch (Entry.Velocity)
		{
			case Fixed:
				return Entry.Sound;
			case TwoLevel:
				// Zavřený hi-hat: accent až od 96 (accent = delší doznění)
				return nVelocity >= (Entry.Sound == SoundHihatClosed ? 96 : 64) ? Entry.Loud : Entry.Sound;
			case ThreeLevel:
				return static_cast<TSound>(Entry.Sound + (nVelocity >= 96 ? 2 : nVelocity >= 48 ? 1 : 0));
		}
	}
	return SoundNone;
}

void CDmxCore::Trigger(TSound Sound)
{
	if (Sound < 0 || Sound >= NumSounds)
		return;
	const TSoundDef& Def = Sounds[Sound];
	m_Audio.Trigger(Def.Voice, Def.nMode & 1, Def.nMode & 2);
	m_LastSound = Sound;
}

void CDmxCore::ShortMessage(uint32_t nMessage)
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
			Trigger(NoteToSound(m_nKit, nData1, nData2));
	}
	else if (nType == 0xC0)
	{
		if (bNoteChannel)
			SetKit(nData1 % NumKits);
	}
	else if (nType == 0xB0)
	{
		if (nData1 >= PitchBaseCC && nData1 < PitchBaseCC + A::NumFaders)
			m_Audio.SetPitch(static_cast<A::TFader>(nData1 - PitchBaseCC), CCToPercent(nData2));
		else if (nData1 >= FaderBaseCC && nData1 < FaderBaseCC + A::NumFaders)
			m_Audio.SetVolume(static_cast<A::TFader>(nData1 - FaderBaseCC), CCToPercent(nData2));
		else if (nData1 == MasterVolumeCC || (nData1 == 7 && bNoteChannel))
			m_Audio.SetMasterVolume(CCToPercent(nData2));
		else if (nData1 == 120 && bNoteChannel)
			m_Audio.Reset();
	}
}
