//
// oplmidi.h
//
// ACRSynth: General MIDI player for a Yamaha YMF262 (OPL3), emulated by ymfm
// (https://github.com/aaronsgiles/ymfm), or by one of the OPL3-compatible clones
// Creative CQM (Nuked CQM) and ESS ESFM in OPL3 mode (ESFMu), both LGPL-2.1+ cores
// copied from 86Box (src/synth/opl3/cqm, src/synth/opl3/esfmu). Instruments come
// from a DMX GENMIDI (.op2) bank. Portable C++ without Circle dependencies, so the same code runs
// in the host test (tests/opl3).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _oplmidi_h
#define _oplmidi_h

#include <cstddef>
#include <cstdint>

#include "ymfm_opl.h"

class COPLMidi : public ymfm::ymfm_interface
{
public:
	// Emulated chip under the GM player (all run at OPLClock / 288 = 49716 Hz)
	enum class TChip : uint8_t
	{
		YMF262, // Yamaha OPL3, ymfm
		CQM,    // Creative CQM (CT1747 and later Vibra chips), Nuked CQM
		ESFM,   // ESS ESFM in OPL3 compatible mode, ESFMu
	};
	static constexpr unsigned ChipCount = 3;
	static const char* GetChipName(TChip Chip);

	COPLMidi(unsigned nOutputSampleRate);
	~COPLMidi();
	COPLMidi(const COPLMidi&) = delete;
	COPLMidi& operator=(const COPLMidi&) = delete;

	// Switch the chip: all voices stop, MIDI channel state (programs, controllers) stays.
	// Returns false if the chip cannot be allocated (the current chip stays).
	bool SetChip(TChip Chip);
	TChip GetChip() const { return m_Chip; }

	// Load a DMX GENMIDI bank (#OPL_II#, 175 instruments); returns false if invalid
	bool LoadBank(const uint8_t* pData, size_t nSize);

	void Reset();
	void ShortMessage(uint32_t nMessage);
	void AllNotesOff(bool bImmediate);

	// Interleaved stereo float output at the output sample rate
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetActiveVoices() const;
	const char* GetProgramName(uint8_t nChannel) const;
	uint8_t GetProgram(uint8_t nChannel) const { return m_Channels[nChannel].Program; }

	void SetDefaultPitchBendRange(uint8_t nSemitones) { m_nPitchBendRange = nSemitones; }

	static constexpr unsigned OPLClock = 14318180;
	static constexpr unsigned Voices = 18; // OPL3 2-operator channels

private:
	// DMX GENMIDI format (all fields little-endian)
	struct TOperator
	{
		uint8_t Tremolo;  // reg 0x20: AM/VIB/EG type/KSR/MULT
		uint8_t Attack;   // reg 0x60: AR/DR
		uint8_t Sustain;  // reg 0x80: SL/RR
		uint8_t Waveform; // reg 0xE0
		uint8_t Scale;    // reg 0x40 high bits: KSL
		uint8_t Level;    // reg 0x40 low bits: total level (attenuation)
	};

	struct TVoiceData
	{
		TOperator Modulator;
		uint8_t Feedback; // reg 0xC0: feedback / connection
		TOperator Carrier;
		uint8_t Unused;
		int16_t BaseNoteOffset;
	};

	struct TInstrument
	{
		uint16_t Flags; // bit 0: fixed pitch, bit 2: double voice
		uint8_t FineTune;
		uint8_t FixedNote;
		TVoiceData Voice[2];
		char Name[33];
	};

	static constexpr size_t BankInstruments = 175;

	struct TChannel
	{
		uint8_t Program;
		uint8_t Volume;
		uint8_t Expression;
		uint8_t Pan;
		bool Sustain;
		int16_t PitchBend; // -8192..8191
		uint8_t RPNMSB, RPNLSB;
		uint8_t BendRange; // semitones (RPN 0)
	};

	struct TVoice
	{
		bool Active;     // key on (or held by sustain)
		bool Releasing;  // key off sent
		bool Sustained;  // note off received while sustain pedal down
		uint8_t Channel;
		uint8_t Note;     // MIDI note as played
		uint8_t Velocity;
		const TInstrument* pInstrument;
		uint8_t InstrumentVoice; // 0 or 1 (double voice)
		uint32_t Age;
		uint8_t BlockFnumHi; // last value of reg 0xB0 without key-on bit
	};

	struct TCQM;
	struct TESFM;

	void ResetChip();
	void GenerateSample(int32_t* pSample);
	void WriteReg(unsigned nReg, uint8_t nValue);
	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue);
	int AllocateVoice();
	void ReleaseVoice(TVoice& Voice, unsigned nIndex);
	void ProgramVoice(unsigned nIndex);
	void UpdateVolume(unsigned nIndex);
	void UpdatePitch(unsigned nIndex, bool bKeyOn);
	void UpdatePan(unsigned nIndex);
	const TInstrument* GetInstrument(uint8_t nChannel, uint8_t nNote) const;

	TChip m_Chip;
	ymfm::ymf262 m_YMF262;
	TCQM* m_pCQM;   // allocated on first use
	TESFM* m_pESFM; // allocated on first use
	TInstrument m_Bank[BankInstruments];
	bool m_bBankLoaded;

	TChannel m_Channels[16];
	TVoice m_Voices[Voices];
	uint32_t m_nAgeCounter;
	uint8_t m_nPitchBendRange;

	// Resampling from the OPL3 rate (OPLClock / 288 = 49716 Hz) to the output rate
	double m_nStep;
	double m_nPhase;
	float m_PrevSample[2];
	float m_NextSample[2];
};

#endif
