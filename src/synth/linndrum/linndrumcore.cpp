//
// linndrumcore.cpp
//
// ACRSynth: engine LinnDrum – MIDI vrstva (kity, CC), viz linndrumcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/linndrum/linndrumcore.h"

namespace
{
	using A = CLinnDrumAudio;

	// Zápis do latche pro zvuk: jádro (mux hlas, virbl, tom) a data
	enum TCore
	{
		CoreMux,
		CoreSnare,
		CoreTom
	};

	struct TSoundDef
	{
		const char* pName;
		TCore Core;
		unsigned nMuxVoice;
		uint8_t nData;
	};

	// Data latche: bit 0 = hraj; mux bit 1 = plně, bit 2 = otevřený hi-hat;
	// virbl bit 1 = sidestick, bity 2/3 = Iref (bit 3 má větší váhu);
	// tom bity 1–3 = výška (viz CLinnDrumAudio::TomWrite)
	// Předpoklad: „1“ na panelu je hlasitější varianta (firmware se neemuluje).
	const TSoundDef Sounds[CLinnDrumCore::NumSounds] = {
		{"Bass 1", CoreMux, A::MuxBass, 0x03},
		{"Bass 2", CoreMux, A::MuxBass, 0x01},
		{"Snare 1", CoreSnare, 0, 0x0D},
		{"Snare 2", CoreSnare, 0, 0x09},
		{"Snare 3", CoreSnare, 0, 0x05},
		{"Sidestick", CoreSnare, 0, 0x0F},
		{"Hihat 1", CoreMux, A::MuxHat, 0x03},
		{"Hihat 2", CoreMux, A::MuxHat, 0x01},
		{"Hihat open", CoreMux, A::MuxHat, 0x07},
		{"Hi tom", CoreTom, 0, 0x0B},
		{"Mid tom", CoreTom, 0, 0x07},
		{"Lo tom", CoreTom, 0, 0x03},
		{"Ride 1", CoreMux, A::MuxRide, 0x03},
		{"Ride 2", CoreMux, A::MuxRide, 0x01},
		{"Crash", CoreMux, A::MuxCrash, 0x03},
		{"Cabasa 1", CoreMux, A::MuxCabasa, 0x03},
		{"Cabasa 2", CoreMux, A::MuxCabasa, 0x01},
		{"Tamb 1", CoreMux, A::MuxTambourine, 0x03},
		{"Tamb 2", CoreMux, A::MuxTambourine, 0x01},
		{"Hi conga", CoreTom, 0, 0x05},
		{"Lo conga", CoreTom, 0, 0x01},
		{"Cowbell", CoreMux, A::MuxCowbell, 0x03},
		{"Claps", CoreMux, A::MuxClap, 0x03},
	};

	using S = CLinnDrumCore::TSound;

	// GM mapa: nota → plná / tišší varianta (velocity < AccentVelocity)
	struct TGMNote
	{
		uint8_t nNote;
		S Loud;
		S Soft;
	};

	const TGMNote GMMap[] = {
		{35, S::SoundBass1, S::SoundBass2},       // Acoustic Bass Drum
		{36, S::SoundBass1, S::SoundBass2},       // Bass Drum 1
		{37, S::SoundSidestick, S::SoundSidestick}, // Side Stick
		{38, S::SoundSnare1, S::SoundSnare2},     // Acoustic Snare (3 úrovně, viz NoteToSound)
		{39, S::SoundClaps, S::SoundClaps},       // Hand Clap
		{40, S::SoundSnare1, S::SoundSnare2},     // Electric Snare
		{41, S::SoundLoTom, S::SoundLoTom},       // Low Floor Tom
		{42, S::SoundHihat1, S::SoundHihat2},     // Closed Hi-Hat
		{43, S::SoundLoTom, S::SoundLoTom},       // High Floor Tom
		{44, S::SoundHihat2, S::SoundHihat2},     // Pedal Hi-Hat
		{45, S::SoundMidTom, S::SoundMidTom},     // Low Tom
		{46, S::SoundHihatOpen, S::SoundHihatOpen}, // Open Hi-Hat
		{47, S::SoundMidTom, S::SoundMidTom},     // Low-Mid Tom
		{48, S::SoundHiTom, S::SoundHiTom},       // Hi-Mid Tom
		{49, S::SoundCrash, S::SoundCrash},       // Crash Cymbal 1
		{50, S::SoundHiTom, S::SoundHiTom},       // High Tom
		{51, S::SoundRide1, S::SoundRide2},       // Ride Cymbal 1
		{52, S::SoundCrash, S::SoundCrash},       // Chinese Cymbal
		{53, S::SoundRide1, S::SoundRide2},       // Ride Bell
		{54, S::SoundTamb1, S::SoundTamb2},       // Tambourine
		{55, S::SoundCrash, S::SoundCrash},       // Splash Cymbal
		{56, S::SoundCowbell, S::SoundCowbell},   // Cowbell
		{57, S::SoundCrash, S::SoundCrash},       // Crash Cymbal 2
		{59, S::SoundRide1, S::SoundRide2},       // Ride Cymbal 2
		{62, S::SoundHiConga, S::SoundHiConga},   // Mute Hi Conga
		{63, S::SoundHiConga, S::SoundHiConga},   // Open Hi Conga
		{64, S::SoundLoConga, S::SoundLoConga},   // Low Conga
		{69, S::SoundCabasa1, S::SoundCabasa2},   // Cabasa
		{70, S::SoundCabasa2, S::SoundCabasa2},   // Maracas
	};

	// Kit 2: tlačítka panelu po sobě od noty 36
	constexpr uint8_t PanelBaseNote = 36;

	// Panorama kanálů mixu (0 = vlevo, 100 = vpravo) pro „GM stereo kit“,
	// sada z pohledu hráče (hi-hat vlevo, nízký tom a ride vpravo)
	const float StereoPan[A::NumMixChannels] = {
		50, // bass
		50, // snare
		55, // sidestick
		35, // hihat
		42, // hi toms
		55, // mid toms
		68, // lo toms
		70, // ride
		30, // crash
		62, // cabasa
		38, // tamb
		60, // hi congas
		70, // lo congas
		45, // cowbell
		50, // claps
	};

	const char* const KitNames[CLinnDrumCore::NumKits] = {"GM kit", "GM stereo kit", "LinnDrum keys"};

	// Skupiny táhel (CC 110–117) → kanály mixu
	struct TFaderGroup
	{
		A::TMix Channels[4];
		unsigned nCount;
	};
	const TFaderGroup FaderGroups[8] = {
		{{A::MixBass}, 1},
		{{A::MixSnare}, 1},
		{{A::MixSidestick}, 1},
		{{A::MixHihat}, 1},
		{{A::MixHiToms, A::MixMidToms, A::MixLoToms}, 3},
		{{A::MixRide, A::MixCrash}, 2},
		{{A::MixHiCongas, A::MixLoCongas}, 2},
		{{A::MixCabasa, A::MixTamb, A::MixCowbell, A::MixClaps}, 4},
	};

	inline float CCToPercent(uint8_t nValue) { return nValue * 100.0f / 127.0f; }
}

// Vzorkové EPROM 2732 podle ROM_START(linndrum) v MAME (firmware Z80 ld_2.1_a/b se nepoužívá)
const CLinnDrumCore::TRomFile CLinnDrumCore::RomFiles[NumRomFiles] = {
	{"tamb1.tamb.u25", A::RomTambourine, 0x0000, 0x0309eba3},
	{"cbsa.u26", A::RomCabasa, 0x0000, 0},
	{"clps.u27", A::RomClap, 0x0000, 0},
	{"cwbl1.cwbl.u28", A::RomCowbell, 0x0000, 0x819d4a2c},
	{"bass.u29", A::RomBass, 0x0000, 0},
	{"hat1a.hat1.u30", A::RomHat, 0x0000, 0x20b35416},
	{"hat1b.hat2.u31", A::RomHat, 0x1000, 0xfb4b3bac},
	{"hat1c.hat3.u32", A::RomHat, 0x2000, 0x62d1e667},
	{"hat1d.hat4.u33", A::RomHat, 0x3000, 0x01819ab1},
	{"ride1a.rid1.u9", A::RomRide, 0x0000, 0x3d0a852f},
	{"ride1b.rid2.u10", A::RomRide, 0x1000, 0x5bb0e082},
	{"ride1c.rid3.u8", A::RomRide, 0x2000, 0xfa48f0e3},
	{"ride1d.rid4.u7", A::RomRide, 0x3000, 0x3a8b4133},
	{"ride1e.rid5.u6", A::RomRide, 0x4000, 0xe30dc9a2},
	{"ride1f.rid6.u5", A::RomRide, 0x5000, 0xba63cc66},
	{"ride1g.rid7.u4", A::RomRide, 0x6000, 0xd5e24b3e},
	{"ride1h.rid8.u3", A::RomRide, 0x7000, 0x4ac922bb},
	{"crsh1a.crs1.u14", A::RomCrash, 0x0000, 0x85ce8dc5},
	{"crsh1b.crs2.u13", A::RomCrash, 0x1000, 0x3681d6f0},
	{"crsh1c.crs3.u12", A::RomCrash, 0x2000, 0xff1a4d87},
	{"crsh1d.crs4.u15", A::RomCrash, 0x3000, 0x7f623944},
	{"crsh1e.crs5.u16", A::RomCrash, 0x4000, 0x851c306a},
	{"crsh1f.crs6.u17", A::RomCrash, 0x5000, 0x2fee35fe},
	{"crsh1g.crs7.u18", A::RomCrash, 0x6000, 0x53f939bb},
	{"crsh1h.crs8.u11", A::RomCrash, 0x7000, 0x7b9f55c2},
	{"sstk1.sstk.u78", A::RomSidestick, 0x0000, 0x61af39e3},
	{"snar9.snar.u79", A::RomSnare, 0x0000, 0x83478583},
	{"cnga1a.cga1.u66", A::RomConga, 0x0000, 0x1a579539},
	{"cnga1b.cga2.u67", A::RomConga, 0x1000, 0x02434d69},
	{"tom6a.tom1.u68", A::RomTom, 0x0000, 0x75f83e43},
	{"tom6b.tom2.u69", A::RomTom, 0x1000, 0xc7633ca4},
};

uint32_t CLinnDrumCore::CRC32(const uint8_t* pData, size_t nSize)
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

CLinnDrumCore::CLinnDrumCore(unsigned nSampleRate)
	: m_Audio(nSampleRate),
	  m_nChannel(10),
	  m_nKit(0),
	  m_LastSound(SoundNone)
{
	ApplyKitPan();
}

const char* CLinnDrumCore::GetKitName(unsigned nKit)
{
	return nKit < NumKits ? KitNames[nKit] : "";
}

const char* CLinnDrumCore::GetSoundName(TSound Sound)
{
	return Sound >= 0 && Sound < NumSounds ? Sounds[Sound].pName : "";
}

void CLinnDrumCore::SetKit(unsigned nKit)
{
	if (nKit >= NumKits)
		return;
	m_nKit = nKit;
	ApplyKitPan();
}

void CLinnDrumCore::ApplyKitPan()
{
	for (unsigned c = 0; c < A::NumMixChannels; ++c)
		m_Audio.SetPan(static_cast<A::TMix>(c), m_nKit == 1 ? StereoPan[c] : 50.0f);
}

void CLinnDrumCore::ResetControls()
{
	for (unsigned k = 0; k < A::NumKnobs; ++k)
		m_Audio.SetKnob(static_cast<A::TKnob>(k), A::DefaultKnob[k]);
	for (unsigned c = 0; c < A::NumMixChannels; ++c)
		m_Audio.SetVolume(static_cast<A::TMix>(c), 100.0f);
	m_Audio.SetMasterVolume(A::DefaultMasterVolume);
	ApplyKitPan();
}

CLinnDrumCore::TSound CLinnDrumCore::NoteToSound(unsigned nKit, uint8_t nNote, uint8_t nVelocity) const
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
		// Virbl má tři úrovně (SNARE 1–3)
		if (Entry.Loud == SoundSnare1)
			return nVelocity >= 96 ? SoundSnare1 : nVelocity >= 48 ? SoundSnare2 : SoundSnare3;
		return nVelocity >= AccentVelocity ? Entry.Loud : Entry.Soft;
	}
	return SoundNone;
}

void CLinnDrumCore::Trigger(TSound Sound)
{
	if (Sound < 0 || Sound >= NumSounds)
		return;
	const TSoundDef& Def = Sounds[Sound];

	// Nový úder: latch nejdřív vynulovat (zastaví hlas a vynuluje čítač), pak strobe
	switch (Def.Core)
	{
		case CoreMux:
			m_Audio.MuxDrumWrite(Def.nMuxVoice, 0, false);
			m_Audio.MuxDrumWrite(Def.nMuxVoice, Def.nData, true);
			break;
		case CoreSnare:
			m_Audio.SnareWrite(0);
			m_Audio.SnareWrite(Def.nData);
			break;
		case CoreTom:
			m_Audio.TomWrite(0, false);
			m_Audio.TomWrite(Def.nData, true);
			break;
	}
	m_LastSound = Sound;
}

void CLinnDrumCore::ShortMessage(uint32_t nMessage)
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
		if (nData1 >= KnobBaseCC && nData1 < KnobBaseCC + A::NumKnobs)
			m_Audio.SetKnob(static_cast<A::TKnob>(nData1 - KnobBaseCC), CCToPercent(nData2));
		else if (nData1 >= FaderBaseCC && nData1 < FaderBaseCC + 8)
		{
			const TFaderGroup& Group = FaderGroups[nData1 - FaderBaseCC];
			for (unsigned i = 0; i < Group.nCount; ++i)
				m_Audio.SetVolume(Group.Channels[i], CCToPercent(nData2));
		}
		else if (nData1 == MasterVolumeCC || (nData1 == 7 && bNoteChannel))
			m_Audio.SetMasterVolume(CCToPercent(nData2));
		else if (nData1 == 120 && bNoteChannel)
			m_Audio.Reset();
	}
}
