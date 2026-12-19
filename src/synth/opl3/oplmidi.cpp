//
// oplmidi.cpp
//
// ACRSynth: General MIDI player for a Yamaha YMF262 (OPL3), emulated by ymfm,
// Nuked CQM or ESFMu. See oplmidi.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/opl3/oplmidi.h"

#include <cmath>
#include <cstring>

#include "cqm/snd_cqm_nuked.h"
#include "esfmu/esfm.h"

// Chip state of the OPL3 clones (C structs, allocated only when the chip is selected)
struct COPLMidi::TCQM
{
	cqm_t Chip;
};

struct COPLMidi::TESFM
{
	esfm_chip Chip;
};

namespace
{
	// Modulator operator offset of each 2-op channel within a register bank
	const uint8_t ModulatorOffset[9] = {0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12};

	constexpr unsigned PercussionChannel = 9;
	constexpr uint8_t FirstPercussionNote = 35;
	constexpr uint8_t LastPercussionNote = 81;

	constexpr uint16_t FlagFixedPitch = 0x0001;
	constexpr uint16_t FlagDoubleVoice = 0x0004;

	inline unsigned RegBank(unsigned nVoice) { return nVoice < 9 ? 0x000 : 0x100; }
	inline unsigned RegChannel(unsigned nVoice) { return nVoice % 9; }
	inline unsigned RegModulator(unsigned nVoice) { return RegBank(nVoice) | ModulatorOffset[nVoice % 9]; }
	inline unsigned RegCarrier(unsigned nVoice) { return RegModulator(nVoice) + 3; }

	inline uint16_t ReadU16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

	constexpr unsigned ChipSampleRate = COPLMidi::OPLClock / 288;
}

const char* COPLMidi::GetChipName(TChip Chip)
{
	switch (Chip)
	{
		case TChip::CQM:
			return "CQM";
		case TChip::ESFM:
			return "ESFM";
		default:
			return "OPL3";
	}
}

COPLMidi::COPLMidi(unsigned nOutputSampleRate)
	: m_Chip(TChip::YMF262),
	  m_YMF262(*this),
	  m_pCQM(nullptr),
	  m_pESFM(nullptr),
	  m_Bank{},
	  m_bBankLoaded(false),
	  m_Channels{},
	  m_Voices{},
	  m_nAgeCounter(0),
	  m_nPitchBendRange(2),
	  m_nStep(static_cast<double>(OPLClock) / 288.0 / nOutputSampleRate),
	  m_nPhase(1.0),
	  m_PrevSample{0.0f, 0.0f},
	  m_NextSample{0.0f, 0.0f}
{
	Reset();
}

COPLMidi::~COPLMidi()
{
	delete m_pCQM;
	delete m_pESFM;
}

bool COPLMidi::SetChip(TChip Chip)
{
	// Allocate the clone's state on first use (CQM ~33 KB with its write buffer)
	if (Chip == TChip::CQM && !m_pCQM)
		m_pCQM = new TCQM;
	else if (Chip == TChip::ESFM && !m_pESFM)
		m_pESFM = new TESFM;

	if ((Chip == TChip::CQM && !m_pCQM) || (Chip == TChip::ESFM && !m_pESFM))
		return false;

	m_Chip = Chip;
	ResetChip();
	return true;
}

bool COPLMidi::LoadBank(const uint8_t* pData, size_t nSize)
{
	constexpr size_t InstrumentSize = 36;
	constexpr size_t NameSize = 32;
	constexpr size_t HeaderSize = 8;

	if (nSize < HeaderSize + BankInstruments * (InstrumentSize + NameSize) || memcmp(pData, "#OPL_II#", HeaderSize) != 0)
		return false;

	for (size_t i = 0; i < BankInstruments; ++i)
	{
		const uint8_t* p = pData + HeaderSize + i * InstrumentSize;
		TInstrument& Instrument = m_Bank[i];

		Instrument.Flags = ReadU16(p);
		Instrument.FineTune = p[2];
		Instrument.FixedNote = p[3];

		for (unsigned v = 0; v < 2; ++v)
		{
			const uint8_t* q = p + 4 + v * 16;
			TVoiceData& Voice = Instrument.Voice[v];
			Voice.Modulator = {q[0], q[1], q[2], q[3], q[4], q[5]};
			Voice.Feedback = q[6];
			Voice.Carrier = {q[7], q[8], q[9], q[10], q[11], q[12]};
			Voice.Unused = q[13];
			Voice.BaseNoteOffset = static_cast<int16_t>(ReadU16(q + 14));
		}

		const char* pName = reinterpret_cast<const char*>(pData + HeaderSize + BankInstruments * InstrumentSize + i * NameSize);
		memcpy(Instrument.Name, pName, NameSize);
		Instrument.Name[NameSize] = '\0';
	}

	m_bBankLoaded = true;
	return true;
}

void COPLMidi::WriteReg(unsigned nReg, uint8_t nValue)
{
	switch (m_Chip)
	{
		case TChip::CQM:
			CQM_WriteReg(&m_pCQM->Chip, static_cast<uint16_t>(nReg), nValue);
			return;

		case TChip::ESFM:
			// OPL3 compatible ("emulation") mode: same 0x000-0x1FF register map
			ESFM_write_reg(&m_pESFM->Chip, static_cast<uint16_t>(nReg), nValue);
			return;

		default:
			break;
	}

	if (nReg & 0x100)
	{
		m_YMF262.write(2, nReg & 0xFF);
		m_YMF262.write(3, nValue);
	}
	else
	{
		m_YMF262.write(0, nReg & 0xFF);
		m_YMF262.write(1, nValue);
	}
}

void COPLMidi::GenerateSample(int32_t* pSample)
{
	switch (m_Chip)
	{
		case TChip::CQM:
			CQM_Generate(&m_pCQM->Chip, pSample);
			return;

		case TChip::ESFM:
			ESFM_generate(&m_pESFM->Chip, pSample);
			return;

		default:
		{
			ymfm::ymf262::output_data Output;
			m_YMF262.generate(&Output);
			pSample[0] = Output.data[0];
			pSample[1] = Output.data[1];
			return;
		}
	}
}

void COPLMidi::ResetChip()
{
	switch (m_Chip)
	{
		case TChip::CQM:
			CQM_Reset(&m_pCQM->Chip, ChipSampleRate, ChipSampleRate);
			break;

		case TChip::ESFM:
			// ES1688/ES1788/ES1868 revision: proper sample clipping
			ESFM_init_with_rev(&m_pESFM->Chip, ESFM_REV_ES16XX_ES17XX_ES1868);
			break;

		default:
			m_YMF262.reset();
			break;
	}

	WriteReg(0x105, 0x01); // OPL3 mode (all 8 waveforms, stereo, 18 channels)
	WriteReg(0x104, 0x00); // no 4-operator channels
	WriteReg(0x0BD, 0x00); // melodic mode, no deep AM/vibrato
	WriteReg(0x008, 0x00);

	for (unsigned i = 0; i < Voices; ++i)
	{
		// Silence every operator (maximum attenuation, fastest release)
		WriteReg(RegModulator(i) + 0x40, 0x3F);
		WriteReg(RegCarrier(i) + 0x40, 0x3F);
		WriteReg(RegModulator(i) + 0x80, 0x0F);
		WriteReg(RegCarrier(i) + 0x80, 0x0F);
		WriteReg(RegBank(i) + 0xB0 + RegChannel(i), 0x00);
		m_Voices[i] = TVoice{};
	}

	m_PrevSample[0] = m_PrevSample[1] = m_NextSample[0] = m_NextSample[1] = 0.0f;
}

void COPLMidi::Reset()
{
	ResetChip();

	for (TChannel& Channel : m_Channels)
	{
		Channel = TChannel{};
		Channel.Volume = 100;
		Channel.Expression = 127;
		Channel.Pan = 64;
		Channel.RPNMSB = Channel.RPNLSB = 0x7F;
		Channel.BendRange = m_nPitchBendRange;
	}
}

const COPLMidi::TInstrument* COPLMidi::GetInstrument(uint8_t nChannel, uint8_t nNote) const
{
	if (!m_bBankLoaded)
		return nullptr;

	if (nChannel == PercussionChannel)
	{
		if (nNote < FirstPercussionNote || nNote > LastPercussionNote)
			return nullptr;
		return &m_Bank[128 + nNote - FirstPercussionNote];
	}

	return &m_Bank[m_Channels[nChannel].Program & 0x7F];
}

int COPLMidi::AllocateVoice()
{
	// 1. A voice that is fully idle, 2. the oldest released voice, 3. steal the oldest playing voice
	int nBest = -1;
	for (unsigned i = 0; i < Voices; ++i)
		if (!m_Voices[i].Active && !m_Voices[i].Releasing)
			return i;

	uint32_t nOldest = UINT32_MAX;
	for (unsigned i = 0; i < Voices; ++i)
	{
		if (m_Voices[i].Releasing && m_Voices[i].Age < nOldest)
		{
			nOldest = m_Voices[i].Age;
			nBest = i;
		}
	}
	if (nBest >= 0)
		return nBest;

	for (unsigned i = 0; i < Voices; ++i)
	{
		if (m_Voices[i].Age < nOldest)
		{
			nOldest = m_Voices[i].Age;
			nBest = i;
		}
	}

	// Key off the stolen voice before reprogramming it
	WriteReg(RegBank(nBest) + 0xB0 + RegChannel(nBest), m_Voices[nBest].BlockFnumHi);
	return nBest;
}

void COPLMidi::ProgramVoice(unsigned nIndex)
{
	const TVoice& Voice = m_Voices[nIndex];
	const TVoiceData& Data = Voice.pInstrument->Voice[Voice.InstrumentVoice];
	const unsigned nMod = RegModulator(nIndex);
	const unsigned nCar = RegCarrier(nIndex);

	WriteReg(nMod + 0x20, Data.Modulator.Tremolo);
	WriteReg(nMod + 0x60, Data.Modulator.Attack);
	WriteReg(nMod + 0x80, Data.Modulator.Sustain);
	WriteReg(nMod + 0xE0, Data.Modulator.Waveform & 0x07);
	WriteReg(nCar + 0x20, Data.Carrier.Tremolo);
	WriteReg(nCar + 0x60, Data.Carrier.Attack);
	WriteReg(nCar + 0x80, Data.Carrier.Sustain);
	WriteReg(nCar + 0xE0, Data.Carrier.Waveform & 0x07);

	UpdatePan(nIndex);
	UpdateVolume(nIndex);
}

void COPLMidi::UpdatePan(unsigned nIndex)
{
	const TVoice& Voice = m_Voices[nIndex];
	const TVoiceData& Data = Voice.pInstrument->Voice[Voice.InstrumentVoice];

	// OPL3 can only route a channel to left, right or both
	const uint8_t nPan = m_Channels[Voice.Channel].Pan;
	const uint8_t nOutput = nPan < 32 ? 0x10 : nPan > 96 ? 0x20 : 0x30;

	WriteReg(RegBank(nIndex) + 0xC0 + RegChannel(nIndex), (Data.Feedback & 0x0F) | nOutput);
}

void COPLMidi::UpdateVolume(unsigned nIndex)
{
	const TVoice& Voice = m_Voices[nIndex];
	const TVoiceData& Data = Voice.pInstrument->Voice[Voice.InstrumentVoice];
	const TChannel& Channel = m_Channels[Voice.Channel];

	// GM volume curve: 40 * log10(velocity * volume * expression), OPL step = 0.75 dB
	const float nGain = (Voice.Velocity / 127.0f) * (Channel.Volume / 127.0f) * (Channel.Expression / 127.0f);
	unsigned nAttenuation = 63;
	if (nGain > 0.0f)
	{
		const float nSteps = -40.0f * std::log10(nGain) / 0.75f;
		nAttenuation = nSteps >= 63.0f ? 63 : static_cast<unsigned>(nSteps + 0.5f);
	}

	auto Attenuate = [nAttenuation](const TOperator& Op) -> uint8_t {
		const unsigned nLevel = (Op.Level & 0x3F) + nAttenuation;
		return static_cast<uint8_t>((Op.Scale & 0xC0) | (nLevel > 63 ? 63 : nLevel));
	};

	// Carrier always follows the volume; the modulator only in additive (AM) mode
	WriteReg(RegCarrier(nIndex) + 0x40, Attenuate(Data.Carrier));
	if (Data.Feedback & 0x01)
		WriteReg(RegModulator(nIndex) + 0x40, Attenuate(Data.Modulator));
	else
		WriteReg(RegModulator(nIndex) + 0x40, (Data.Modulator.Scale & 0xC0) | (Data.Modulator.Level & 0x3F));
}

void COPLMidi::UpdatePitch(unsigned nIndex, bool bKeyOn)
{
	TVoice& Voice = m_Voices[nIndex];
	const TInstrument& Instrument = *Voice.pInstrument;
	const TVoiceData& Data = Instrument.Voice[Voice.InstrumentVoice];
	const TChannel& Channel = m_Channels[Voice.Channel];

	int nNote = (Instrument.Flags & FlagFixedPitch) ? Instrument.FixedNote : Voice.Note;
	nNote += Data.BaseNoteOffset;

	float nSemitones = static_cast<float>(nNote) + Channel.PitchBend * Channel.BendRange / 8192.0f;

	// Second voice of a double-voice instrument is detuned (DMX: 1/32 semitone units)
	if (Voice.InstrumentVoice == 1)
		nSemitones += (Instrument.FineTune / 2 - 64) / 32.0f;

	const float nFrequency = 440.0f * std::pow(2.0f, (nSemitones - 69.0f) / 12.0f);
	const float nOPLRate = static_cast<float>(OPLClock) / 288.0f;

	// F-number = f * 2^(20 - block) / fs; use the lowest block that keeps it below 1024
	unsigned nBlock = 0;
	float nFnum = nFrequency * 1048576.0f / nOPLRate;
	while (nFnum >= 1024.0f && nBlock < 7)
	{
		++nBlock;
		nFnum *= 0.5f;
	}
	unsigned nFnumInt = nFnum >= 1023.0f ? 1023 : static_cast<unsigned>(nFnum + 0.5f);

	Voice.BlockFnumHi = static_cast<uint8_t>((nBlock << 2) | (nFnumInt >> 8));
	WriteReg(RegBank(nIndex) + 0xA0 + RegChannel(nIndex), nFnumInt & 0xFF);
	WriteReg(RegBank(nIndex) + 0xB0 + RegChannel(nIndex), Voice.BlockFnumHi | (bKeyOn ? 0x20 : 0x00));
}

void COPLMidi::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	const TInstrument* pInstrument = GetInstrument(nChannel, nNote);
	if (!pInstrument)
		return;

	// Retrigger: release a voice already playing this note on this channel
	NoteOff(nChannel, nNote);

	const unsigned nVoiceCount = (pInstrument->Flags & FlagDoubleVoice) ? 2 : 1;
	for (unsigned v = 0; v < nVoiceCount; ++v)
	{
		const int nIndex = AllocateVoice();
		TVoice& Voice = m_Voices[nIndex];
		Voice.Active = true;
		Voice.Releasing = false;
		Voice.Sustained = false;
		Voice.Channel = nChannel;
		Voice.Note = nNote;
		Voice.Velocity = nVelocity;
		Voice.pInstrument = pInstrument;
		Voice.InstrumentVoice = v;
		Voice.Age = m_nAgeCounter++;

		ProgramVoice(nIndex);
		UpdatePitch(nIndex, true);
	}
}

void COPLMidi::ReleaseVoice(TVoice& Voice, unsigned nIndex)
{
	WriteReg(RegBank(nIndex) + 0xB0 + RegChannel(nIndex), Voice.BlockFnumHi);
	Voice.Active = false;
	Voice.Sustained = false;
	Voice.Releasing = true;
	Voice.Age = m_nAgeCounter++;
}

void COPLMidi::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	for (unsigned i = 0; i < Voices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (!Voice.Active || Voice.Channel != nChannel || Voice.Note != nNote)
			continue;

		if (m_Channels[nChannel].Sustain)
			Voice.Sustained = true;
		else
			ReleaseVoice(Voice, i);
	}
}

void COPLMidi::AllNotesOff(bool bImmediate)
{
	for (unsigned i = 0; i < Voices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (Voice.Active)
			ReleaseVoice(Voice, i);

		if (bImmediate && Voice.pInstrument)
		{
			// Cut the release tail too: maximum attenuation, fastest release
			WriteReg(RegModulator(i) + 0x40, 0x3F);
			WriteReg(RegCarrier(i) + 0x40, 0x3F);
			WriteReg(RegModulator(i) + 0x80, 0x0F);
			WriteReg(RegCarrier(i) + 0x80, 0x0F);
			Voice.Releasing = false;
		}
	}

	for (TChannel& Channel : m_Channels)
		Channel.Sustain = false;
}

void COPLMidi::ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue)
{
	TChannel& Channel = m_Channels[nChannel];

	switch (nController)
	{
		case 6: // Data entry MSB
			if (Channel.RPNMSB == 0 && Channel.RPNLSB == 0)
				Channel.BendRange = nValue > 24 ? 24 : nValue;
			return;

		case 7:
			Channel.Volume = nValue;
			break;

		case 10:
			Channel.Pan = nValue;
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].Active && m_Voices[i].Channel == nChannel)
					UpdatePan(i);
			return;

		case 11:
			Channel.Expression = nValue;
			break;

		case 64:
			Channel.Sustain = nValue >= 64;
			if (!Channel.Sustain)
			{
				for (unsigned i = 0; i < Voices; ++i)
					if (m_Voices[i].Active && m_Voices[i].Sustained && m_Voices[i].Channel == nChannel)
						ReleaseVoice(m_Voices[i], i);
			}
			return;

		case 100:
			Channel.RPNLSB = nValue;
			return;

		case 101:
			Channel.RPNMSB = nValue;
			return;

		case 120: // All sound off
		case 123: // All notes off
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].Active && m_Voices[i].Channel == nChannel)
					ReleaseVoice(m_Voices[i], i);
			return;

		case 121: // Reset all controllers
			Channel.Expression = 127;
			Channel.PitchBend = 0;
			Channel.Sustain = false;
			Channel.RPNMSB = Channel.RPNLSB = 0x7F;
			break;

		default:
			return;
	}

	// Volume, expression or controller reset: update playing voices
	for (unsigned i = 0; i < Voices; ++i)
	{
		if (m_Voices[i].Active && m_Voices[i].Channel == nChannel)
		{
			UpdateVolume(i);
			UpdatePitch(i, true);
		}
	}
}

void COPLMidi::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nChannel = nStatus & 0x0F;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus & 0xF0)
	{
		case 0x80:
			NoteOff(nChannel, nData1);
			break;

		case 0x90:
			if (nData2)
				NoteOn(nChannel, nData1, nData2);
			else
				NoteOff(nChannel, nData1);
			break;

		case 0xB0:
			ControlChange(nChannel, nData1, nData2);
			break;

		case 0xC0:
			m_Channels[nChannel].Program = nData1;
			break;

		case 0xE0:
			m_Channels[nChannel].PitchBend = static_cast<int16_t>(((nData2 << 7) | nData1) - 8192);
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].Active && m_Voices[i].Channel == nChannel)
					UpdatePitch(i, true);
			break;

		default:
			break;
	}
}

void COPLMidi::Render(float* pOutBuffer, size_t nFrames)
{
	int32_t Sample[2];

	// Nuked CQM and ESFMu output about half the level of ymfm with the same registers
	// (host test tests/opl3): +6 dB so that switching the chip keeps the loudness
	const float nScale = (m_Chip == TChip::YMF262 ? 1.0f : 2.0f) / 32768.0f;

	for (size_t i = 0; i < nFrames; ++i)
	{
		// Linear interpolation from the OPL3 rate (~49716 Hz) to the output rate
		while (m_nPhase >= 1.0)
		{
			GenerateSample(Sample);
			m_PrevSample[0] = m_NextSample[0];
			m_PrevSample[1] = m_NextSample[1];
			m_NextSample[0] = Sample[0] * nScale;
			m_NextSample[1] = Sample[1] * nScale;
			m_nPhase -= 1.0;
		}

		const float nFrac = static_cast<float>(m_nPhase);
		pOutBuffer[i * 2] = m_PrevSample[0] + (m_NextSample[0] - m_PrevSample[0]) * nFrac;
		pOutBuffer[i * 2 + 1] = m_PrevSample[1] + (m_NextSample[1] - m_PrevSample[1]) * nFrac;
		m_nPhase += m_nStep;
	}
}

unsigned COPLMidi::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (const TVoice& Voice : m_Voices)
		if (Voice.Active)
			++nCount;
	return nCount;
}

const char* COPLMidi::GetProgramName(uint8_t nChannel) const
{
	if (nChannel == PercussionChannel)
		return "Drums";
	return m_bBankLoaded ? m_Bank[m_Channels[nChannel].Program & 0x7F].Name : "";
}
