//
// opl4core.h
//
// ACRSynth: Yamaha OPL4 (YMF278B) General MIDI module with the YRW801 wavetable
// ROM, as on the SW20 / SoundMan Wave / OPL4-ML daughterboards.
//  - GM player: port of 86Box src/sound/midi_opl4.c (GPL-2.0-or-later, based
//    on the RoboPlay OPL4 MID player, Simplified BSD License)
//  - instrument tables: 86Box src/sound/midi_opl4_yrw801.c compiled unchanged
//    (from Linux sound/drivers/opl4/yrw801.c, checked against Mediatrix PLAYMIDI)
//  - chip: YMF278B emulated by ymfm (BSD-3-Clause)
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _opl4core_h
#define _opl4core_h

#include <cstddef>
#include <cstdint>

#include "ymfm_opl.h"

class COPL4Core : public ymfm::ymfm_interface
{
public:
	// Krystal OPL4 (33,8688 MHz) -> nativní výstup clock/768 = 44,1 kHz
	static constexpr uint32_t ChipClock = 33868800;
	// GM ROM YRW801: přesně 2 MB
	static constexpr size_t RomSize = 0x200000;
	static constexpr size_t ProgramCount = 128;
	static constexpr unsigned Voices = 24;
	static constexpr unsigned MIDIChannels = 16;

	explicit COPL4Core(unsigned nSampleRate);
	virtual ~COPL4Core() override;

	COPL4Core(const COPL4Core&) = delete;
	COPL4Core& operator=(const COPL4Core&) = delete;

	// ROM YRW801 (zkopíruje se, nSize musí být RomSize); false = špatná velikost
	// nebo málo paměti
	bool Start(const uint8_t* pRom, size_t nSize);

	// Kanálové zprávy (3 bajty v u32 jako v mt32-pi); 0xFF = reset kanálů
	void ShortMessage(uint32_t nMessage);
	// Celá zpráva F0 ... F7: GM reset, XG system on, master volume, XG master tune
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	// Prokládané stereo, přepíše buffer
	void Render(float* pOutBuffer, size_t nFrames);

	// Hlasy čipu se stisknutou klávesou
	unsigned GetActiveVoices() const;
	uint8_t GetProgram(uint8_t nChannel) const { return m_Channels[nChannel & 15].instrument; }

	static const char* GetProgramName(unsigned nProgram);

private:
	struct TChannel;
	// Hlas čipu: definice v opl4core.cpp (ukazuje na tabulky z yrw801.h 86Boxu)
	struct TVoice;

	// ymfm::ymfm_interface
	virtual uint8_t ymfm_external_read(ymfm::access_class Type, uint32_t nAddress) override;

	// Přehrávač podle midi_opl4.c (názvy funkcí ponechány kvůli srovnání)
	void WriteWaveRegister(uint8_t nRegister, uint8_t nValue);
	uint32_t ReleaseAttenuation(const TVoice& Voice) const;
	TVoice* GetVoice(const void* pWaveData, uint32_t nReserved);
	bool VoiceIsMuted(const TVoice& Voice) const;
	void UpdatePan(TVoice& Voice);
	void UpdatePitch(TVoice& Voice);
	void UpdateVolume(TVoice& Voice, bool bDirect);
	void ReleaseVoice(TVoice& Voice);
	void QueueKeyOff(TVoice& Voice);
	void NoteOff(uint8_t nNote, TChannel& Channel);
	void NoteOn(uint8_t nNote, uint8_t nVelocity, TChannel& Channel);
	void UpdateVibratoDepth(TVoice& Voice);
	void ProgramVoice(TVoice& Voice);
	void StartVoice(TVoice& Voice);
	void SilenceVoice(TVoice& Voice);
	void UpdateChannelPitch(TChannel& Channel);
	void DataEntry(TChannel& Channel, uint8_t nId, uint8_t nValue);
	void ControlChange(TChannel& Channel, uint8_t nId, uint8_t nValue);
	void ResetChannels();

	// Jeden vzorek čipu (44,1 kHz) do m_NextSample
	void ClockChip();

	struct TChannel
	{
		uint8_t instrument;
		int8_t panpot;
		uint8_t vibrato;
		uint8_t volume;
		uint8_t expression;
		uint8_t rpn_msb;
		uint8_t rpn_lsb;
		uint8_t bend_semitones;
		uint8_t bend_cents;
		int16_t pitch_bend;
		int16_t fine_tuning;
		int8_t coarse_tuning;
		bool sustain;
		bool reverb;
		bool drum_channel;
	};


	unsigned m_nSampleRate;
	uint8_t* m_pRom;
	ymfm::ymf278b m_Chip;
	ymfm::ymf278b::output_data m_Output;

	TChannel m_Channels[MIDIChannels];
	TVoice* m_pVoices; // Voices položek
	uint64_t m_nRenderedFrames; // ve výstupních vzorcích (jako v 86Boxu)
	uint64_t m_nNoteSequence;
	uint8_t m_nMasterAttenuation;
	int16_t m_nMasterTuning; // 1/128 půltónu, přežije GM reset

	// Lineární interpolace 44,1 kHz -> výstup
	double m_nStep;
	double m_nPhase;
	float m_PrevSample[2];
	float m_NextSample[2];
};

#endif
