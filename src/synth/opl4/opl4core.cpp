//
// opl4core.cpp
//
// ACRSynth: Yamaha OPL4 (YMF278B + YRW801) General MIDI module. See opl4core.h.
//
// The GM player is a C++ port of 86Box src/sound/midi_opl4.c (commit 397e850f,
// GPL-2.0-or-later; "Based off ROBOPLAY's OPL4 MID player code"). Changes
// against 86Box:
//  - no 86Box device / timer / sound plumbing: MIDI arrives between Render()
//    calls, the block is rendered in one go (render_elapsed() not needed)
//  - the chip is ymfm::ymf278b driven directly (port 0x380/0x381 = offset 4/5,
//    0x389/0x38A = offset 1/2), output DO2 (data[4], data[5]) as in 86Box
//    snd_opl_ymfm.cpp, linear resampling 44.1 kHz -> output rate
//  - frame counters run at the output rate instead of the fixed FREQ_48000
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/opl4/opl4core.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "86box/opl4_defines.h"

extern "C" {
#include "yrw801.h"
}

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

#define NR_OF_MIDI_CHANNELS 16
#define NR_OF_WAVE_CHANNELS 24
#define DRUM_CHANNEL        9
#define KEY_OFF_FRAMES      3
#define PAN_MUTE            0x08

struct COPL4Core::TVoice
{
	bool is_active;
	bool held;
	bool key_on_pending;
	bool key_off_pending;
	uint64_t key_change_frame;
	uint64_t activated;
	uint64_t released_frame;
	bool has_release_tail;
	uint8_t release_rate;
	uint8_t attenuation;

	uint8_t number;
	TChannel* midi_channel;
	uint8_t note;
	uint8_t velocity;
	const YRW801_WAVE_DATA* wave_data;
	const YRW801_WAVE_DATA* pending_wave;
	int8_t panpot;
	uint8_t reg_f_number;
	uint8_t reg_misc;
	uint8_t reg_lfo_vibrato;
};

namespace
{
	// Nativní vzorkovací kmitočet čipu (clock / 768)
	constexpr uint32_t ChipRate = COPL4Core::ChipClock / 768;

	// Denormální čísla jsou na x86 velmi pomalá (Circle nechává FPCR.FZ vypnuté)
	inline void EnableFlushToZero()
	{
#if defined(__aarch64__)
		uint64_t nFPCR;
		asm volatile("mrs %0, fpcr" : "=r"(nFPCR));
		if (!(nFPCR & (1u << 24)))
			asm volatile("msr fpcr, %0" : : "r"(nFPCR | (1u << 24)));
#elif defined(__SSE__) || defined(__x86_64__)
		const unsigned nCSR = _mm_getcsr();
		if ((nCSR & 0x8040) != 0x8040)
			_mm_setcsr(nCSR | 0x8040); // FTZ | DAZ
#endif
	}

	// --- Tables of 86Box midi_opl4.c (unchanged) ---

	const int16_t g_wave_pitch_map[0x600] = {
#include "opl4pitchmap.inc"
	};

	/*
	 * Attenuation according to GM recommendations, in -0.375 dB units.
	 * table[v] = 40 * log(v / 127) / -0.375
	 */
	const uint8_t g_volume_table[128] = {
		255, 224, 192, 173, 160, 150, 141, 134,
		128, 122, 117, 113, 109, 105, 102, 99,
		96, 93, 90, 88, 85, 83, 81, 79,
		77, 75, 73, 71, 70, 68, 67, 65,
		64, 62, 61, 59, 58, 57, 56, 54,
		53, 52, 51, 50, 49, 48, 47, 46,
		45, 44, 43, 42, 41, 40, 39, 39,
		38, 37, 36, 35, 34, 34, 33, 32,
		31, 31, 30, 29, 29, 28, 27, 27,
		26, 25, 25, 24, 24, 23, 22, 22,
		21, 21, 20, 19, 19, 18, 18, 17,
		17, 16, 16, 15, 15, 14, 14, 13,
		13, 12, 12, 11, 11, 10, 10, 9,
		9, 9, 8, 8, 7, 7, 6, 6,
		6, 5, 5, 4, 4, 4, 3, 3,
		2, 2, 2, 1, 1, 0, 0, 0
	};

	/* PLAYMIDI channel-volume attenuation, indexed by CC 7. */
	const uint8_t channel_attenuation[128] = {
		127, 127, 127, 127, 127, 127, 127, 127, 127, 122, 117, 113, 109, 105, 102,  98,
		 95,  93,  90,  88,  85,  83,  81,  79,  77,  75,  73,  71,  70,  68,  66,  65,
		 63,  62,  61,  59,  58,  57,  55,  54,  53,  52,  51,  50,  49,  48,  47,  46,
		 45,  44,  43,  42,  41,  40,  39,  38,  37,  37,  36,  35,  34,  33,  33,  32,
		 31,  31,  30,  29,  28,  28,  27,  26,  26,  25,  25,  24,  23,  23,  22,  21,
		 21,  20,  20,  19,  19,  18,  18,  17,  16,  16,  15,  15,  14,  14,  13,  13,
		 12,  12,  12,  11,  11,  10,  10,   9,   9,   8,   8,   7,   7,   7,   6,   6,
		  5,   5,   5,   4,   4,   3,   3,   3,   2,   2,   1,   1,   1,   0,   0,   0,
	};

	int key_level_adjustment(const YRW801_WAVE_DATA* wave, uint8_t note)
	{
		const uint8_t* curve = snd_yrw801_key_level_curves[wave->key_level_curve];

		if (note < curve[0])
			return curve[4] - 128;

		for (int segment = 0; segment < 3; segment++)
		{
			if (note < curve[segment + 1])
			{
				const int width = curve[segment + 1] - curve[segment];
				const int rise = curve[segment + 5] - curve[segment + 4];
				return curve[segment + 4] - 128 + (note - curve[segment]) * rise / width;
			}
		}
		return curve[7] - 128;
	}

	// Názvy programů General MIDI (pro OLED a menu presetů)
	const char* const GMProgramNames[COPL4Core::ProgramCount] = {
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

COPL4Core::COPL4Core(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_pRom(nullptr),
	  m_Chip(*this),
	  m_pVoices(new TVoice[Voices]()),
	  m_nRenderedFrames(0),
	  m_nNoteSequence(0),
	  m_nMasterAttenuation(0),
	  m_nMasterTuning(0),
	  m_nStep(static_cast<double>(ChipRate) / nSampleRate),
	  m_nPhase(1.0),
	  m_PrevSample{0.0f, 0.0f},
	  m_NextSample{0.0f, 0.0f}
{
	std::memset(m_Channels, 0, sizeof(m_Channels));
	for (uint8_t i = 0; i < Voices; ++i)
		m_pVoices[i].number = i;
}

COPL4Core::~COPL4Core()
{
	delete[] m_pVoices;
	delete[] m_pRom;
}

bool COPL4Core::Start(const uint8_t* pRom, size_t nSize)
{
	if (!pRom || nSize != RomSize)
		return false;

	m_pRom = new (std::nothrow) uint8_t[RomSize];
	if (!m_pRom)
		return false;
	std::memcpy(m_pRom, pRom, RomSize);

	m_Chip.reset();

	// opl4_init(): NEW2 = 1 (OPL4 mód, přístup k registrům PCM): registr 0x105 = 3
	m_Chip.write(2, 0x05);
	m_Chip.write(1, 0x03);

	ResetChannels();
	return true;
}

uint8_t COPL4Core::ymfm_external_read(ymfm::access_class Type, uint32_t nAddress)
{
	if (Type == ymfm::ACCESS_PCM && nAddress < RomSize && m_pRom)
		return m_pRom[nAddress];
	return 0xFF;
}

const char* COPL4Core::GetProgramName(unsigned nProgram)
{
	return nProgram < ProgramCount ? GMProgramNames[nProgram] : "";
}

unsigned COPL4Core::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < Voices; ++i)
		nCount += m_pVoices[i].is_active;
	return nCount;
}

// ---------------------------------------------------------------------------
// GM player (86Box midi_opl4.c)
// ---------------------------------------------------------------------------

void COPL4Core::WriteWaveRegister(uint8_t nRegister, uint8_t nValue)
{
	m_Chip.write(4, nRegister);
	m_Chip.write(5, nValue);
}

uint32_t COPL4Core::ReleaseAttenuation(const TVoice& Voice) const
{
	if (!Voice.has_release_tail)
		return 0x200;

	/* Estimate the tail from the programmed level and time since key-off,
	   assuming the envelope started at full level. */
	uint32_t attenuation = Voice.attenuation * 4;
	if (Voice.release_rate >= 2)
	{
		const unsigned int rate_group = Voice.release_rate / 4;
		const unsigned int shift = rate_group < 11 ? 11 - rate_group : 0;
		const unsigned int step = rate_group > 12 ? 1U << (rate_group - 12) : 1;
		const uint64_t elapsed = m_nRenderedFrames - Voice.released_frame;
		/* Convert output frames to native envelope clocks (one per two chip ticks). */
		const uint64_t clocks = elapsed * ChipRate / (m_nSampleRate * 2ULL);
		const uint64_t decay = (clocks >> shift) * step;
		attenuation += decay > 0x200 ? 0x200 : static_cast<uint32_t>(decay);
	}
	return attenuation;
}

COPL4Core::TVoice* COPL4Core::GetVoice(const void* pWaveData, uint32_t nReserved)
{
	TVoice* silent = nullptr;
	TVoice* quietest = nullptr;
	TVoice* waiting = nullptr;
	TVoice* oldest = nullptr;
	uint32_t quietest_attenuation = 0;

	for (uint8_t i = 0; i < NR_OF_WAVE_CHANNELS; i++)
	{
		if (nReserved & (1U << i))
			continue;

		TVoice* voice = &m_pVoices[i];
		if (voice->is_active)
		{
			if (!oldest || voice->activated < oldest->activated)
				oldest = voice;
			continue;
		}

		if (voice->key_change_frame > m_nRenderedFrames)
		{
			if (!waiting || voice->key_change_frame < waiting->key_change_frame)
				waiting = voice;
			continue;
		}

		const uint32_t attenuation = ReleaseAttenuation(*voice);
		if (attenuation >= 0x200)
		{
			if (voice->wave_data == pWaveData)
				return voice;
			if (!silent)
				silent = voice;
		}
		else if (!quietest || attenuation > quietest_attenuation)
		{
			quietest = voice;
			quietest_attenuation = attenuation;
		}
	}

	if (silent)
		return silent;
	if (quietest)
		return quietest;
	if (waiting)
		return waiting;
	return oldest;
}

bool COPL4Core::VoiceIsMuted(const TVoice& Voice) const
{
	return !Voice.midi_channel->volume || !Voice.midi_channel->expression || m_nMasterAttenuation == UINT8_MAX;
}

void COPL4Core::UpdatePan(TVoice& Voice)
{
	const uint8_t pan_code = VoiceIsMuted(Voice) ? PAN_MUTE : Voice.panpot & OPL4_PAN_POT_MASK;
	Voice.reg_misc = (Voice.reg_misc & ~OPL4_PAN_POT_MASK) | pan_code;
	WriteWaveRegister(OPL4_REG_MISC + Voice.number, Voice.reg_misc);
}

void COPL4Core::UpdatePitch(TVoice& Voice)
{
	const TChannel* channel = Voice.midi_channel;
	const int note = channel->drum_channel ? 60 : Voice.note;
	const int key_center = 60 + Voice.wave_data->key_center_offset;
	int32_t pitch = (note - key_center) * 128;
	pitch = pitch * static_cast<int>(Voice.wave_data->key_scaling) / 100;
	pitch = pitch + 7680;
	pitch += Voice.wave_data->pitch_offset;
	if (!channel->drum_channel)
	{
		const int range = channel->bend_semitones * 100 + channel->bend_cents;
		pitch += static_cast<int64_t>(channel->pitch_bend) * range / (64 * 100);
		pitch += channel->fine_tuning * 128 / 8192 + channel->coarse_tuning * 128;
		pitch += m_nMasterTuning;
	}
	/* Yamaha reserves octave code 8. The lowest playable octave is -7. */
	if (pitch < 0x600)
		pitch = 0x600;
	else if (pitch > 0x5FFF)
		pitch = 0x5FFF;

	const int8_t octave = pitch / 0x600 - 8;
	const uint16_t fnumber = g_wave_pitch_map[pitch % 0x600];

	const uint8_t release = Voice.wave_data->reg_release_correction & 0x0F;
	const uint8_t correction = Voice.wave_data->reg_release_correction >> 4;
	int rate = release * 4;
	if (release == 15)
		rate = 63;
	else if (release && correction != 15)
		rate += (octave + correction) * 2 + (fnumber >> 9);
	Voice.release_rate = rate < 0 ? 0 : (rate > 63 ? 63 : rate);

	const uint8_t reverb = channel->reverb ? OPL4_PSEUDO_REVERB_BIT : 0;
	WriteWaveRegister(OPL4_REG_OCTAVE + Voice.number, ((octave & 0x0F) << 4) | reverb | (fnumber >> 7));
	Voice.reg_f_number = (Voice.reg_f_number & OPL4_TONE_NUMBER_BIT8) | ((fnumber << 1) & OPL4_F_NUMBER_LOW_MASK);
	WriteWaveRegister(OPL4_REG_F_NUMBER + Voice.number, Voice.reg_f_number);
}

void COPL4Core::UpdateVolume(TVoice& Voice, bool bDirect)
{
	const TChannel* channel = Voice.midi_channel;
	const YRW801_WAVE_DATA* wave = Voice.wave_data;
	int velocity_attenuation = snd_yrw801_velocity_curves[wave->velocity_curve][Voice.velocity];
	int gain = wave->volume_factor / 2;
	if (!channel->drum_channel)
	{
		velocity_attenuation += wave->tone_attenuate;
		gain += key_level_adjustment(wave, Voice.note);
	}
	gain = std::max(1, std::min(127, gain));
	int level = (127 - std::min(126, velocity_attenuation)) * gain / 127;
	level = level * (127 - channel_attenuation[channel->volume]) / 127;

	int att = 127 - level + (channel->drum_channel ? 18 : 0);
	att = std::min(126, att);
	att += g_volume_table[channel->expression] + m_nMasterAttenuation;
	att = std::min(0x7F, att);

	WriteWaveRegister(OPL4_REG_LEVEL + Voice.number, (att << 1) | (bDirect ? OPL4_LEVEL_DIRECT_BIT : 0));
	Voice.attenuation = att;

	/* Even maximum total-level attenuation remains audible. */
	if (((Voice.reg_misc & OPL4_PAN_POT_MASK) == PAN_MUTE) != VoiceIsMuted(Voice))
		UpdatePan(Voice);
}

void COPL4Core::ReleaseVoice(TVoice& Voice)
{
	Voice.is_active = false;
	Voice.held = false;
	Voice.has_release_tail = true;
	Voice.released_frame = m_nRenderedFrames;
	Voice.key_off_pending = false;
	Voice.key_change_frame = m_nRenderedFrames + KEY_OFF_FRAMES;
	Voice.reg_misc &= ~OPL4_KEY_ON_BIT;
	WriteWaveRegister(OPL4_REG_MISC + Voice.number, Voice.reg_misc);
}

void COPL4Core::QueueKeyOff(TVoice& Voice)
{
	if (Voice.key_on_pending || Voice.key_change_frame > m_nRenderedFrames)
		Voice.key_off_pending = true;
	else
		ReleaseVoice(Voice);
}

void COPL4Core::NoteOff(uint8_t nNote, TChannel& Channel)
{
	uint64_t oldest = UINT64_MAX;
	for (uint8_t i = 0; i < NR_OF_WAVE_CHANNELS; i++)
	{
		const TVoice& voice = m_pVoices[i];
		if (voice.held && voice.midi_channel == &Channel && voice.note == nNote)
			oldest = std::min(oldest, voice.activated);
	}
	for (uint8_t i = 0; i < NR_OF_WAVE_CHANNELS; i++)
	{
		TVoice& voice = m_pVoices[i];
		if (voice.held && voice.activated == oldest)
		{
			voice.held = false;
			if (!Channel.sustain)
				QueueKeyOff(voice);
		}
	}
}

void COPL4Core::UpdateVibratoDepth(TVoice& Voice)
{
	uint16_t depth = Voice.reg_lfo_vibrato & OPL4_VIBRATO_DEPTH_MASK;

	if (!Voice.midi_channel->drum_channel)
	{
		depth = Voice.wave_data->reg_lfo_vibrato & OPL4_VIBRATO_DEPTH_MASK;
		depth += (7 - depth) * Voice.midi_channel->vibrato / 127;
	}
	Voice.reg_lfo_vibrato &= ~OPL4_VIBRATO_DEPTH_MASK;
	Voice.reg_lfo_vibrato |= depth & OPL4_VIBRATO_DEPTH_MASK;
	WriteWaveRegister(OPL4_REG_LFO_VIBRATO + Voice.number, Voice.reg_lfo_vibrato);
}

void COPL4Core::NoteOn(uint8_t nNote, uint8_t nVelocity, TChannel& Channel)
{
	const YRW801_REGION_DATA_PTR* instrument = &snd_yrw801_regions[Channel.drum_channel ? 0x80 : Channel.instrument];
	const YRW801_WAVE_DATA* wave_data[2];
	TVoice* voice[2];
	int i = 0;
	uint8_t voices = 0;

	/* The percussion table also uses key ranges, with gaps for unmapped notes. */
	for (i = 0; i < instrument->count; i++)
	{
		const YRW801_REGION_DATA* region = &instrument->regions[i];
		if (nNote >= region->key_min && nNote <= region->key_max)
		{
			wave_data[voices++] = &region->wave_data;
			if (voices == 2)
				break;
		}
	}

	uint32_t reserved = 0;
	const uint64_t sequence = ++m_nNoteSequence;
	for (i = 0; i < voices; i++)
	{
		voice[i] = GetVoice(wave_data[i], reserved);
		reserved |= 1U << voice[i]->number;
	}

	for (i = 0; i < voices; i++)
	{
		TVoice* slot = voice[i];
		if (slot->is_active && !slot->key_on_pending)
			ReleaseVoice(*slot);

		slot->is_active = true;
		slot->held = true;
		slot->activated = sequence;
		slot->key_off_pending = false;
		slot->pending_wave = wave_data[i];
		slot->midi_channel = &Channel;
		slot->note = nNote;
		slot->velocity = nVelocity & 0x7F;

		/* A recent key-off must reach the chip before reusing this slot. */
		if (slot->key_change_frame > m_nRenderedFrames)
			slot->key_on_pending = true;
		else
			StartVoice(*slot);
	}
}

void COPL4Core::ProgramVoice(TVoice& Voice)
{
	const YRW801_WAVE_DATA* wave = Voice.pending_wave;
	const bool new_wave = Voice.wave_data != wave;

	Voice.reg_f_number = (wave->tone >> 8) & OPL4_TONE_NUMBER_BIT8;
	WriteWaveRegister(OPL4_REG_F_NUMBER + Voice.number, Voice.reg_f_number);
	if (new_wave)
		WriteWaveRegister(OPL4_REG_TONE_NUMBER + Voice.number, wave->tone & 0xFF);

	Voice.wave_data = wave;
	Voice.reg_misc = OPL4_LFO_RESET_BIT;
	Voice.panpot = wave->panpot;
	if (!Voice.panpot && !Voice.midi_channel->drum_channel)
		Voice.panpot = Voice.midi_channel->panpot;
	UpdatePan(Voice);
	UpdatePitch(Voice);
	UpdateVolume(Voice, true);

	if (new_wave)
	{
		WriteWaveRegister(OPL4_REG_ATTACK_DECAY1 + Voice.number, wave->reg_attack_decay1);
		WriteWaveRegister(OPL4_REG_LEVEL_DECAY2 + Voice.number, wave->reg_level_decay2);
		WriteWaveRegister(OPL4_REG_RELEASE_CORRECTION + Voice.number, wave->reg_release_correction);
		WriteWaveRegister(OPL4_REG_TREMOLO + Voice.number, wave->reg_tremolo);
	}
	Voice.reg_lfo_vibrato = wave->reg_lfo_vibrato;
	UpdateVibratoDepth(Voice);
}

void COPL4Core::StartVoice(TVoice& Voice)
{
	ProgramVoice(Voice);
	Voice.key_on_pending = false;
	Voice.has_release_tail = false;
	Voice.reg_misc = (Voice.reg_misc & ~OPL4_LFO_RESET_BIT) | OPL4_KEY_ON_BIT;
	WriteWaveRegister(OPL4_REG_MISC + Voice.number, Voice.reg_misc);
	/* Let the chip clock the key-on before applying an early key-off. */
	Voice.key_change_frame = m_nRenderedFrames + KEY_OFF_FRAMES;
}

void COPL4Core::SilenceVoice(TVoice& Voice)
{
	if (Voice.reg_misc & OPL4_KEY_ON_BIT)
		Voice.key_change_frame = m_nRenderedFrames + KEY_OFF_FRAMES;
	Voice.is_active = false;
	Voice.held = false;
	Voice.key_on_pending = false;
	Voice.key_off_pending = false;
	Voice.has_release_tail = false;
	Voice.reg_misc = OPL4_DAMP_BIT | PAN_MUTE;
	WriteWaveRegister(OPL4_REG_MISC + Voice.number, Voice.reg_misc);
}

void COPL4Core::UpdateChannelPitch(TChannel& Channel)
{
	for (uint8_t i = 0; i < NR_OF_WAVE_CHANNELS; i++)
	{
		TVoice& voice = m_pVoices[i];
		if (voice.is_active && !voice.key_on_pending && voice.midi_channel == &Channel)
			UpdatePitch(voice);
	}
}

void COPL4Core::DataEntry(TChannel& Channel, uint8_t nId, uint8_t nValue)
{
	if (Channel.rpn_msb != 0)
		return;

	switch (Channel.rpn_lsb)
	{
		case 0: /* Pitch bend sensitivity */
			if (nId == 6)
				Channel.bend_semitones = nValue;
			else
				Channel.bend_cents = std::min<uint8_t>(nValue, 99);
			break;
		case 1: /* Channel fine tuning */
		{
			int tuning = Channel.fine_tuning + 8192;
			tuning = nId == 6 ? (nValue << 7) | (tuning & 0x7f) : (tuning & 0x3f80) | nValue;
			Channel.fine_tuning = tuning - 8192;
			break;
		}
		case 2: /* Channel coarse tuning */
			if (nId == 6)
				Channel.coarse_tuning = nValue - 64;
			break;
		default:
			return;
	}
	UpdateChannelPitch(Channel);
}

void COPL4Core::ControlChange(TChannel& Channel, uint8_t nId, uint8_t nValue)
{
	switch (nId)
	{
		case 1:
			Channel.vibrato = nValue;
			break;
		case 6:
		case 38:
			DataEntry(Channel, nId, nValue);
			return;
		case 7:
			Channel.volume = nValue;
			break;
		case 10:
			if (Channel.drum_channel)
				return;
			Channel.panpot = (nValue >> 3) - 8;
			if (Channel.panpot < 0)
				Channel.panpot++;
			break;
		case 11:
			Channel.expression = nValue;
			break;
		case 64:
			Channel.sustain = nValue >= 64;
			break;
		case 91:
			Channel.reverb = nValue >= 64;
			UpdateChannelPitch(Channel);
			return;
		case 98:
		case 99: /* NRPN selection cancels the RPN selection. */
			Channel.rpn_msb = Channel.rpn_lsb = 127;
			return;
		case 100:
			Channel.rpn_lsb = nValue;
			return;
		case 101:
			Channel.rpn_msb = nValue;
			return;
		case 121:
			Channel.sustain = false;
			Channel.vibrato = 0;
			Channel.expression = 127;
			Channel.pitch_bend = 0;
			Channel.rpn_msb = Channel.rpn_lsb = 127;
			break;
		case 120:
		case 123:
		case 124:
		case 125:
		case 126:
		case 127:
			break;
		default:
			return;
	}

	for (uint8_t i = 0; i < NR_OF_WAVE_CHANNELS; i++)
	{
		TVoice& voice = m_pVoices[i];
		if (voice.midi_channel != &Channel)
			continue;
		if (nId == 120 && (voice.is_active || voice.has_release_tail))
		{
			SilenceVoice(voice);
			continue;
		}
		if (!voice.is_active)
		{
			if (voice.has_release_tail && (nId == 7 || nId == 11 || nId == 121))
				UpdateVolume(voice, nId == 7);
			continue;
		}
		if (nId >= 123)
			voice.held = false;
		if (nId >= 121 || nId == 64)
		{
			if (!voice.held && !Channel.sustain && !voice.key_off_pending)
				QueueKeyOff(voice);
		}
		if (voice.key_on_pending)
			continue;
		if (nId == 1 || nId == 121)
			UpdateVibratoDepth(voice);
		if (nId == 7 || nId == 11 || nId == 121)
			UpdateVolume(voice, nId == 7);
		if (nId == 10)
		{
			voice.panpot = Channel.panpot;
			UpdatePan(voice);
		}
		if (nId == 121)
			UpdatePitch(voice);
	}
}

void COPL4Core::ResetChannels()
{
	for (uint8_t i = 0; i < NR_OF_WAVE_CHANNELS; i++)
	{
		TVoice& voice = m_pVoices[i];
		if (voice.is_active || voice.has_release_tail)
			SilenceVoice(voice);
	}
	for (uint8_t i = 0; i < NR_OF_MIDI_CHANNELS; i++)
	{
		TChannel& Channel = m_Channels[i];
		std::memset(&Channel, 0, sizeof(Channel));
		Channel.volume = 100;
		Channel.expression = 127;
		Channel.rpn_msb = 127;
		Channel.rpn_lsb = 127;
		Channel.bend_semitones = 2;
		Channel.drum_channel = i == DRUM_CHANNEL;
	}
	m_nMasterAttenuation = 0;
}

void COPL4Core::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t midi_command = nStatus >> 4;

	if (nStatus == 0xff)
	{
		ResetChannels();
		return;
	}

	if (midi_command < 0x8 || midi_command > 0xE || midi_command == 0xA || midi_command == 0xD)
		return;

	TChannel& Channel = m_Channels[nStatus & 0x0f];
	const uint8_t data_byte_2 = (nMessage >> 8) & 0x7f;
	const uint8_t data_byte_3 = (nMessage >> 16) & 0x7f;

	switch (midi_command)
	{
		case 0x8: // Note OFF
			NoteOff(data_byte_2, Channel);
			break;
		case 0x9: // Note ON
			if (data_byte_3)
				NoteOn(data_byte_2, data_byte_3, Channel);
			else
				NoteOff(data_byte_2, Channel);
			break;
		case 0xB: // Control change
			ControlChange(Channel, data_byte_2, data_byte_3);
			break;
		case 0xC: // Program change
			Channel.instrument = data_byte_2;
			break;
		case 0xE: // Pitch wheel
			Channel.pitch_bend = ((data_byte_3 << 7) | data_byte_2) - 8192;
			UpdateChannelPitch(Channel);
			break;
	}
}

void COPL4Core::SysEx(const uint8_t* data, size_t len)
{
	static const uint8_t xg_system_on[] = {0x4c, 0x00, 0x00, 0x7e, 0x00};
	static const uint8_t master_tuning_address[] = {0x27, 0x30, 0x00, 0x00};

	if (len < 6 || len > 11 || data[0] != 0xf0 || data[len - 1] != 0xf7)
		return;
	for (size_t i = 1; i < len - 1; i++)
	{
		if (data[i] & 0x80)
			return;
	}

	const bool yamaha_parameter_change = data[1] == 0x43 && (data[2] & 0xf0) == 0x10;
	if ((len == 6 && data[1] == 0x7e && data[3] == 0x09 && data[4] == 0x01) ||
	    (len == 9 && yamaha_parameter_change && !std::memcmp(data + 3, xg_system_on, sizeof(xg_system_on))))
	{
		ResetChannels();
	}
	else if (len == 8 && data[1] == 0x7f && data[3] == 0x04 && data[4] == 0x01)
	{
		/* The YMF721 uses only the most significant byte. */
		const unsigned int level = data[6];
		/* Convert the master level to the chip's 0.375 dB steps. */
		m_nMasterAttenuation = level ? std::min(127L, std::lround(-40.0 * std::log10(level / 127.0) / 0.375)) : UINT8_MAX;
		for (uint8_t i = 0; i < NR_OF_WAVE_CHANNELS; i++)
		{
			TVoice& voice = m_pVoices[i];
			if ((voice.is_active || voice.has_release_tail) && !voice.key_on_pending)
				UpdateVolume(voice, false);
		}
	}
	else if (len == 11 && yamaha_parameter_change && !std::memcmp(data + 3, master_tuning_address, sizeof(master_tuning_address)))
	{
		/* The low nibble of each byte carries tuning data. The trailing data byte is ignored. */
		const int cents = (((data[7] & 0x0f) << 4) | (data[8] & 0x0f)) - 128;
		m_nMasterTuning = std::lround(cents * 128.0 / 100.0);
		for (uint8_t i = 0; i < NR_OF_WAVE_CHANNELS; i++)
		{
			TVoice& voice = m_pVoices[i];
			if ((voice.is_active || voice.has_release_tail) && !voice.key_on_pending && !voice.midi_channel->drum_channel)
				UpdatePitch(voice);
		}
	}
}

void COPL4Core::AllSoundOff()
{
	// Jako CC 120 (All Sound Off) a vypnutý sustain na všech kanálech
	for (TChannel& Channel : m_Channels)
	{
		ControlChange(Channel, 120, 0);
		Channel.sustain = false;
	}
}

// ---------------------------------------------------------------------------
// Rendering (opl4_render() of midi_opl4.c + resampling of snd_opl_ymfm.cpp)
// ---------------------------------------------------------------------------

void COPL4Core::ClockChip()
{
	m_Chip.generate(&m_Output);
	m_PrevSample[0] = m_NextSample[0];
	m_PrevSample[1] = m_NextSample[1];
	// DO2 = smíchané FM + wavetable kanály 0/1 (16 bitů)
	m_NextSample[0] = m_Output.data[4] * (1.0f / 32768.0f);
	m_NextSample[1] = m_Output.data[5] * (1.0f / 32768.0f);
}

void COPL4Core::Render(float* pOutBuffer, size_t nFrames)
{
	EnableFlushToZero();

	size_t nDone = 0;
	while (nDone < nFrames)
	{
		// Odložené key on / key off (KEY_OFF_FRAMES): blok se dělí na jejich hranicích
		const uint64_t now = m_nRenderedFrames;
		uint64_t next = now + (nFrames - nDone);

		for (uint8_t i = 0; i < NR_OF_WAVE_CHANNELS; i++)
		{
			TVoice& voice = m_pVoices[i];
			if (voice.key_on_pending && voice.key_change_frame <= now)
				StartVoice(voice);
			else if (voice.key_off_pending && voice.key_change_frame <= now)
				ReleaseVoice(voice);
			if ((voice.key_on_pending || voice.key_off_pending) && voice.key_change_frame < next)
				next = voice.key_change_frame;
		}

		const size_t nCount = static_cast<size_t>(next - now);
		float* pOut = pOutBuffer + nDone * 2;
		for (size_t i = 0; i < nCount; ++i)
		{
			while (m_nPhase >= 1.0)
			{
				ClockChip();
				m_nPhase -= 1.0;
			}

			const float nFrac = static_cast<float>(m_nPhase);
			pOut[i * 2] = m_PrevSample[0] + (m_NextSample[0] - m_PrevSample[0]) * nFrac;
			pOut[i * 2 + 1] = m_PrevSample[1] + (m_NextSample[1] - m_PrevSample[1]) * nFrac;
			m_nPhase += m_nStep;
		}

		m_nRenderedFrames = next;
		nDone += nCount;
	}
}
