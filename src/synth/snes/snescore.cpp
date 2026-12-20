//
// snescore.cpp
//
// ACRSynth: engine SNES – MIDI přehrávač nad S-DSP, viz snescore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/snes/snescore.h"

#include <cmath>
#include <cstring>
#include <new>

#include "spc_dsp/SPC_DSP.h"

namespace
{
	// Registry DSP
	constexpr unsigned RegMainVolL = 0x0C, RegMainVolR = 0x1C, RegEchoVolL = 0x2C, RegEchoVolR = 0x3C;
	constexpr unsigned RegKon = 0x4C, RegKoff = 0x5C, RegFlg = 0x6C, RegEndx = 0x7C;
	constexpr unsigned RegEfb = 0x0D, RegPmon = 0x2D, RegNon = 0x3D, RegEon = 0x4D, RegDir = 0x5D, RegEsa = 0x6D, RegEdl = 0x7D;
	constexpr unsigned RegFir = 0x0F;
	constexpr unsigned VoiceVolL = 0, VoiceVolR = 1, VoicePitchL = 2, VoicePitchH = 3, VoiceSrcn = 4, VoiceAdsr1 = 5, VoiceAdsr2 = 6,
	                   VoiceGain = 7, VoiceEnvx = 8;

	// Nejvyšší hlasitost hlasu (VOL je se znaménkem, max. 127): součet hlasů
	// čip ořezává na 16 bitů ještě před hlavní hlasitostí
	constexpr double VoiceVolumeMax = 56.0;
	// Úroveň echa (EVOL) při CC 91 = 127
	constexpr double EchoVolumeMax = 80.0;

	// Filtry echa (FIR, 8 koeficientů) jako v ovladači N-SPC
	const struct
	{
		const char* pName;
		int8_t Coefficients[8];
	} FirPresets[CSnesCore::FirPresetCount] = {
		{"Flat", {127, 0, 0, 0, 0, 0, 0, 0}},
		{"Lowpass", {0x0C, 0x21, 0x2B, 0x2B, 0x13, -2, -13, -7}},
		{"Highpass", {0x58, -65, -37, -16, -2, 0x07, 0x0C, 0x0C}},
		{"Bandpass", {0x34, 0x33, 0x00, -39, -27, 0x01, -4, -21}},
	};

	constexpr double Pi = 3.14159265358979323846;
	constexpr double VibratoRate = 5.5; // Hz
	constexpr double VibratoDepth = 0.5; // půltónu při CC 1 = 127

	inline double Curve(unsigned nValue) { return (nValue / 127.0) * (nValue / 127.0); }
}

CSnesCore::CSnesCore(unsigned nSampleRate)
	: m_pDsp(new SPC_DSP()), // SPC_DSP má vlastní operator new (malloc)
	  m_pRam(new (std::nothrow) uint8_t[CSnesBank::RamSize]),
	  m_pBank(nullptr),
	  m_nSampleRate(nSampleRate ? nSampleRate : 48000),
	  m_nStep(static_cast<double>(DspRate) / m_nSampleRate),
	  m_BufferL{},
	  m_BufferR{},
	  m_nBufferCount(2),
	  m_nPosition(1.0),
	  m_DspOut{},
	  m_Voices{},
	  m_nAgeCounter(0),
	  m_nKon(0),
	  m_nKoff(0),
	  m_nNon(0),
	  m_nEon(0),
	  m_nMasterVolume(1.0f),
	  m_nVibratoPhase(0.0),
	  m_nEchoDelay(0),
	  m_nEchoFeedback(0x38),
	  m_nEchoFilter(1),
	  m_nEchoVolume(0)
{
	if (m_pRam)
		memset(m_pRam, 0, CSnesBank::RamSize);
	if (m_pDsp && m_pRam)
		m_pDsp->init(m_pRam);
	ResetChannels();
}

CSnesCore::~CSnesCore()
{
	delete m_pDsp;
	delete[] m_pRam;
}

const char* CSnesCore::GetFirName(unsigned nPreset)
{
	return nPreset < FirPresetCount ? FirPresets[nPreset].pName : "";
}

uint8_t CSnesCore::ReadRegister(unsigned nAddress) const
{
	return m_pDsp ? static_cast<uint8_t>(m_pDsp->read(static_cast<int>(nAddress & 0x7F))) : 0;
}

void CSnesCore::Write(unsigned nAddress, unsigned nValue)
{
	m_pDsp->write(static_cast<int>(nAddress), static_cast<int>(nValue & 0xFF));
}

void CSnesCore::ResetChannels()
{
	for (unsigned i = 0; i < ChannelCount; ++i)
	{
		TChannel& Channel = m_Channels[i];
		Channel.nProgram = 0;
		Channel.nVolume = 100;
		Channel.nExpression = 127;
		Channel.nPan = 64;
		Channel.nModulation = 0;
		Channel.nEchoSend = 40;
		Channel.bSustain = false;
		Channel.nPitchBend = 8192;
		Channel.nBendRange = 2;
		Channel.nFineTune = 0;
		Channel.nCoarseTune = 0;
		Channel.nRPN = 0x3FFF;
	}
	if (IsReady())
		UpdateEchoSends();
}

void CSnesCore::ResetDsp()
{
	if (m_pBank)
		memcpy(m_pRam, m_pBank->GetRam(), CSnesBank::RamSize);
	else
		memset(m_pRam, 0, CSnesBank::RamSize);

	// Všechny registry od nuly (výchozí stav SPC_DSP po resetu má náhodné KON)
	uint8_t Regs[SPC_DSP::register_count] = {};
	Regs[RegMainVolL] = 127;
	Regs[RegMainVolR] = 127;
	Regs[RegDir] = CSnesBank::DirAddress >> 8;
	const unsigned nEchoAddress = m_pBank ? m_pBank->GetEchoAddress() : CSnesBank::RamSize - 0x100;
	Regs[RegEsa] = static_cast<uint8_t>(nEchoAddress >> 8);
	Regs[RegFlg] = 0x00; // bez resetu a ztlumení, echo zapisuje (buffer je vynulovaný)
	m_pDsp->load(Regs);

	for (unsigned i = 0; i < Voices; ++i)
		m_Voices[i].bActive = false;
	m_nKon = m_nKoff = m_nNon = m_nEon = 0;

	m_nEchoDelay = m_pBank ? m_pBank->GetEchoDelay() : 0;
	WriteEcho();
	UpdateEchoSends();
}

void CSnesCore::SetBank(const CSnesBank* pBank)
{
	if (!IsReady())
		return;
	m_pBank = pBank;
	ResetDsp();
}

void CSnesCore::SetEchoFeedback(int nFeedback)
{
	m_nEchoFeedback = nFeedback < -128 ? -128 : nFeedback > 127 ? 127 : nFeedback;
	if (IsReady())
		WriteEcho();
}

void CSnesCore::SetEchoFilter(unsigned nPreset)
{
	m_nEchoFilter = nPreset < FirPresetCount ? nPreset : 0;
	if (IsReady())
		WriteEcho();
}

void CSnesCore::WriteEcho()
{
	Write(RegEdl, m_nEchoDelay);
	Write(RegEfb, static_cast<unsigned>(m_nEchoFeedback));
	for (unsigned i = 0; i < 8; ++i)
		Write(RegFir + i * 0x10, static_cast<unsigned>(FirPresets[m_nEchoFilter].Coefficients[i]));
}

void CSnesCore::UpdateEchoSends()
{
	// Úroveň echa = nejvyšší poslání ze všech kanálů, echo jen pro kanály s posláním
	unsigned nSend = 0;
	for (unsigned i = 0; i < ChannelCount; ++i)
		nSend = m_Channels[i].nEchoSend > nSend ? m_Channels[i].nEchoSend : nSend;
	m_nEchoVolume = static_cast<unsigned>(EchoVolumeMax * nSend / 127.0 + 0.5);
	Write(RegEchoVolL, m_nEchoVolume);
	Write(RegEchoVolR, m_nEchoVolume);

	m_nEon = 0;
	for (unsigned i = 0; i < Voices; ++i)
		if (m_Voices[i].bActive && m_Channels[m_Voices[i].nChannel].nEchoSend)
			m_nEon |= 1 << i;
	Write(RegEon, m_nEon);
}

unsigned CSnesCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < Voices; ++i)
		nCount += m_Voices[i].bActive ? 1 : 0;
	return nCount;
}

void CSnesCore::ShortMessage(uint32_t nMessage)
{
	if (!IsReady())
		return;
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;
	const uint8_t nChannel = nStatus & 0x0F;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}

	switch (nStatus & 0xF0)
	{
		case 0x80: NoteOff(nChannel, nData1); break;
		case 0x90:
			if (nData2)
				NoteOn(nChannel, nData1, nData2);
			else
				NoteOff(nChannel, nData1);
			break;
		case 0xB0: ControlChange(nChannel, nData1, nData2); break;
		case 0xC0: m_Channels[nChannel].nProgram = nData1; break;
		case 0xE0:
			m_Channels[nChannel].nPitchBend = static_cast<uint16_t>(nData1 | (nData2 << 7));
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePitch(i);
			break;
		default: break;
	}
}

void CSnesCore::SysEx(const uint8_t* pData, size_t nSize)
{
	if (!IsReady())
		return;
	// GM System On: F0 7E <dev> 09 01 F7; GS reset: F0 41 <dev> 42 12 40 00 7F 00 41 F7
	if ((nSize >= 6 && pData[1] == 0x7E && pData[3] == 0x09 && pData[4] == 0x01) ||
	    (nSize >= 11 && pData[1] == 0x41 && pData[3] == 0x42 && pData[4] == 0x12 && pData[5] == 0x40 && pData[6] == 0x00 &&
	     pData[7] == 0x7F))
	{
		AllSoundOff();
		ResetChannels();
		return;
	}
	// Master volume: F0 7F <dev> 04 01 <lsb> <msb> F7
	if (nSize >= 8 && pData[1] == 0x7F && pData[3] == 0x04 && pData[4] == 0x01)
	{
		m_nMasterVolume = ((pData[5] & 0x7F) | ((pData[6] & 0x7F) << 7)) / 16383.0f;
		for (unsigned i = 0; i < Voices; ++i)
			if (m_Voices[i].bActive)
				UpdateVolume(i);
	}
}

void CSnesCore::AllSoundOff()
{
	if (!IsReady())
		return;
	for (unsigned i = 0; i < Voices; ++i)
		if (m_Voices[i].bActive)
			KillVoice(i);
}

void CSnesCore::ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue)
{
	TChannel& Channel = m_Channels[nChannel];
	switch (nController)
	{
		case 1:
			Channel.nModulation = nValue;
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePitch(i);
			break;
		case 7:
		case 10:
		case 11:
			(nController == 7 ? Channel.nVolume : nController == 10 ? Channel.nPan : Channel.nExpression) = nValue;
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdateVolume(i);
			break;
		case 64:
			Channel.bSustain = nValue >= 64;
			if (!Channel.bSustain)
				for (unsigned i = 0; i < Voices; ++i)
					if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel && m_Voices[i].bSustained)
						ReleaseVoice(i);
			break;

		// Echo čipu
		case 91:
			Channel.nEchoSend = nValue;
			UpdateEchoSends();
			break;
		case 80:
		{
			const unsigned nMax = m_pBank ? m_pBank->GetEchoDelay() : 0;
			m_nEchoDelay = (nValue * nMax + 63) / 127;
			WriteEcho();
			break;
		}
		case 81: SetEchoFeedback(nValue * 0x70 / 127); break;
		case 82: SetEchoFilter(nValue * FirPresetCount / 128); break;

		// RPN: 0 = rozsah pitch bendu, 1 = jemné ladění, 2 = hrubé ladění
		case 101: Channel.nRPN = static_cast<uint16_t>((Channel.nRPN & 0x7F) | (nValue << 7)); break;
		case 100: Channel.nRPN = static_cast<uint16_t>((Channel.nRPN & 0x3F80) | nValue); break;
		case 98:
		case 99: Channel.nRPN = 0x3FFF; break;
		case 6:
			if (Channel.nRPN == 0)
				Channel.nBendRange = nValue > 24 ? 24 : nValue;
			else if (Channel.nRPN == 1)
				Channel.nFineTune = (static_cast<int>(nValue) - 64) * 100 / 64;
			else if (Channel.nRPN == 2)
				Channel.nCoarseTune = static_cast<int>(nValue) - 64;
			else
				break;
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePitch(i);
			break;

		case 120: // all sound off
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					KillVoice(i);
			break;
		case 121: // reset controllers
			Channel.nModulation = 0;
			Channel.nExpression = 127;
			Channel.nPitchBend = 8192;
			Channel.bSustain = false;
			Channel.nRPN = 0x3FFF;
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
				{
					if (m_Voices[i].bSustained)
						ReleaseVoice(i);
					UpdatePitch(i);
					UpdateVolume(i);
				}
			break;
		case 123: // all notes off
		case 124:
		case 125:
		case 126:
		case 127:
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel && !m_Voices[i].bReleased)
					ReleaseVoice(i);
			break;
		default: break;
	}
}

unsigned CSnesCore::AllocateVoice(uint8_t nChannel, uint8_t nNote, uint8_t nExclusive)
{
	// Stejná nota na kanálu, nebo stejná skupina bicích (hi-hat)
	for (unsigned i = 0; i < Voices; ++i)
		if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel &&
		    (m_Voices[i].nNote == nNote || (nExclusive && m_Voices[i].Inst.nExclusive == nExclusive)))
			return i;

	for (unsigned i = 0; i < Voices; ++i)
		if (!m_Voices[i].bActive)
			return i;

	// Uvolněný hlas s nejnižší obálkou, jinak nejstarší
	int nBest = -1;
	unsigned nBestEnv = 256;
	for (unsigned i = 0; i < Voices; ++i)
		if (m_Voices[i].bReleased)
		{
			const unsigned nEnv = ReadRegister(i * 0x10 + VoiceEnvx);
			if (nEnv < nBestEnv)
			{
				nBestEnv = nEnv;
				nBest = static_cast<int>(i);
			}
		}
	if (nBest >= 0)
		return static_cast<unsigned>(nBest);

	unsigned nOldest = 0;
	for (unsigned i = 1; i < Voices; ++i)
		if (m_Voices[i].nAge < m_Voices[nOldest].nAge)
			nOldest = i;
	return nOldest;
}

void CSnesCore::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	if (!m_pBank)
		return;
	const TSnesInstrument& Inst =
		nChannel == DrumChannel ? m_pBank->GetDrum(nNote) : m_pBank->GetProgram(m_Channels[nChannel].nProgram);
	if (Inst.nSource == CSnesBank::NoSource)
		return;

	const unsigned nVoice = AllocateVoice(nChannel, nNote, nChannel == DrumChannel ? Inst.nExclusive : 0);
	TVoice& Voice = m_Voices[nVoice];
	Voice.bActive = true;
	Voice.bReleased = false;
	Voice.bSustained = false;
	Voice.bReleasePending = false;
	Voice.nChannel = nChannel;
	Voice.nNote = nNote;
	Voice.nVelocity = nVelocity;
	Voice.nAge = ++m_nAgeCounter;
	Voice.nSamples = 0;
	Voice.Inst = Inst;

	const unsigned nBase = nVoice * 0x10;
	const uint8_t nBit = static_cast<uint8_t>(1 << nVoice);
	Write(nBase + VoiceSrcn, Inst.nSource);
	Write(nBase + VoiceAdsr1, Inst.nAdsr1);
	Write(nBase + VoiceAdsr2, Inst.nAdsr2);
	Write(nBase + VoiceGain, 0);
	UpdatePitch(nVoice);
	UpdateVolume(nVoice);

	// Šum čipu: výška šumu (společná pro všechny hlasy) podle noty
	m_nNon = Inst.bNoise ? (m_nNon | nBit) : (m_nNon & ~nBit);
	Write(RegNon, m_nNon);
	if (Inst.bNoise)
	{
		int nRate = (static_cast<int>(nNote) - 20) / 3;
		nRate = nRate < 1 ? 1 : nRate > 31 ? 31 : nRate;
		Write(RegFlg, (ReadRegister(RegFlg) & 0xE0) | static_cast<unsigned>(nRate));
	}

	m_nEon = m_Channels[nChannel].nEchoSend ? (m_nEon | nBit) : (m_nEon & ~nBit);
	Write(RegEon, m_nEon);

	m_nKoff &= ~nBit;
	Write(RegKoff, m_nKoff);
	m_nKon |= nBit;
	Write(RegKon, m_nKon);
}

void CSnesCore::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	// Bicí dohrají celý vzorek (jako GM)
	if (nChannel == DrumChannel)
		return;
	for (unsigned i = 0; i < Voices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (!Voice.bActive || Voice.bReleased || Voice.nChannel != nChannel || Voice.nNote != nNote)
			continue;
		if (m_Channels[nChannel].bSustain)
			Voice.bSustained = true;
		else
			ReleaseVoice(i);
	}
}

void CSnesCore::ReleaseVoice(unsigned nVoice)
{
	TVoice& Voice = m_Voices[nVoice];
	Voice.bReleased = true;
	Voice.bSustained = false;
	const uint8_t nBit = static_cast<uint8_t>(1 << nVoice);
	// KON ještě čip nezpracoval (note off ve stejném bloku): uvolnit až po běhu
	// čipu, jinak by se KON a KOFF potkaly a nota by vůbec nezazněla
	Voice.bReleasePending = (m_nKon & nBit) != 0;
	if (Voice.bReleasePending)
		return;
	if (Voice.Inst.nReleaseGain)
	{
		// Delší uvolnění: obálka přejde z ADSR na GAIN (exponenciální pokles)
		Write(nVoice * 0x10 + VoiceGain, Voice.Inst.nReleaseGain);
		Write(nVoice * 0x10 + VoiceAdsr1, Voice.Inst.nAdsr1 & 0x7F);
	}
	else
	{
		m_nKoff |= nBit;
		Write(RegKoff, m_nKoff);
	}
}

void CSnesCore::KillVoice(unsigned nVoice)
{
	const uint8_t nBit = static_cast<uint8_t>(1 << nVoice);
	m_Voices[nVoice].bActive = false;
	m_nKon &= ~nBit;
	Write(RegKon, m_nKon);
	m_nKoff |= nBit;
	Write(RegKoff, m_nKoff);
}

void CSnesCore::UpdatePitch(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TChannel& Channel = m_Channels[Voice.nChannel];
	double nNote = Voice.Inst.nPlayNote != 0xFF ? Voice.Inst.nPlayNote : Voice.nNote;
	nNote += (static_cast<int>(Channel.nPitchBend) - 8192) / 8192.0 * Channel.nBendRange;
	nNote += Channel.nCoarseTune + Channel.nFineTune / 100.0;
	if (Channel.nModulation)
		nNote += std::sin(m_nVibratoPhase) * VibratoDepth * Channel.nModulation / 127.0;

	double nPitch = 4096.0 * std::pow(2.0, (nNote - Voice.Inst.nBaseNote) / 12.0);
	// Registr má 14 bitů (nejvýš 4 x 32 kHz): výš se hraje o oktávu níž
	while (nPitch > 0x3FFF)
		nPitch *= 0.5;
	unsigned nValue = static_cast<unsigned>(nPitch + 0.5);
	nValue = nValue < 1 ? 1 : nValue > 0x3FFF ? 0x3FFF : nValue;
	Write(nVoice * 0x10 + VoicePitchL, nValue & 0xFF);
	Write(nVoice * 0x10 + VoicePitchH, nValue >> 8);
}

void CSnesCore::UpdateVolume(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TChannel& Channel = m_Channels[Voice.nChannel];
	const double nVolume = VoiceVolumeMax * Voice.Inst.nGain * m_nMasterVolume * Curve(Voice.nVelocity) *
	                       Curve(Channel.nVolume) * Curve(Channel.nExpression);
	double nPan = Channel.nPan / 127.0 + Voice.Inst.nPan;
	nPan = nPan < 0.0 ? 0.0 : nPan > 1.0 ? 1.0 : nPan;
	// Lineární panorama, ve středu oba kanály naplno
	const double nLeft = nVolume * (nPan < 0.5 ? 1.0 : 2.0 * (1.0 - nPan));
	const double nRight = nVolume * (nPan > 0.5 ? 1.0 : 2.0 * nPan);
	Write(nVoice * 0x10 + VoiceVolL, static_cast<unsigned>(nLeft + 0.5));
	Write(nVoice * 0x10 + VoiceVolR, static_cast<unsigned>(nRight + 0.5));
}

void CSnesCore::Generate()
{
	// Nový KON se zapíše jednou za běh (čip ho přečte každý druhý vzorek)
	m_pDsp->set_output(m_DspOut, ChunkSamples * 2);
	m_pDsp->run(static_cast<int>(ChunkSamples * 32));
	m_nKon = 0;
	for (unsigned i = 0; i < Voices; ++i)
		if (m_Voices[i].bActive && m_Voices[i].bReleasePending)
			ReleaseVoice(i);

	for (unsigned i = 0; i < ChunkSamples; ++i)
	{
		m_BufferL[m_nBufferCount + i] = m_DspOut[i * 2] / 32768.0f;
		m_BufferR[m_nBufferCount + i] = m_DspOut[i * 2 + 1] / 32768.0f;
	}
	m_nBufferCount += ChunkSamples;

	// Konec hlasů: obálka na nule po uvolnění nebo po konci vzorku (ENDX)
	const uint8_t nEndx = ReadRegister(RegEndx);
	for (unsigned i = 0; i < Voices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (!Voice.bActive)
			continue;
		Voice.nSamples += ChunkSamples;
		if (Voice.nSamples > 2 * ChunkSamples && ReadRegister(i * 0x10 + VoiceEnvx) == 0 &&
		    (Voice.bReleased || (nEndx & (1 << i))))
			Voice.bActive = false;
	}

	// Vibrato (modulační kolečko)
	m_nVibratoPhase += 2.0 * Pi * VibratoRate * ChunkSamples / DspRate;
	if (m_nVibratoPhase > 2.0 * Pi)
		m_nVibratoPhase -= 2.0 * Pi;
	for (unsigned i = 0; i < Voices; ++i)
		if (m_Voices[i].bActive && m_Channels[m_Voices[i].nChannel].nModulation)
			UpdatePitch(i);
}

void CSnesCore::Render(float* pOut, size_t nFrames)
{
	if (!IsReady())
	{
		memset(pOut, 0, nFrames * 2 * sizeof(float));
		return;
	}

	for (size_t n = 0; n < nFrames; ++n)
	{
		unsigned i = static_cast<unsigned>(m_nPosition);
		while (i + 2 >= m_nBufferCount)
		{
			// Ponechat vzorky od i-1 (Hermite potřebuje i-1 .. i+2)
			const unsigned nDrop = i - 1;
			const unsigned nKeep = m_nBufferCount - nDrop;
			memmove(m_BufferL, m_BufferL + nDrop, nKeep * sizeof(float));
			memmove(m_BufferR, m_BufferR + nDrop, nKeep * sizeof(float));
			m_nBufferCount = nKeep;
			m_nPosition -= nDrop;
			i -= nDrop;
			Generate();
		}

		const float f = static_cast<float>(m_nPosition - i);
		for (unsigned c = 0; c < 2; ++c)
		{
			const float* p = (c ? m_BufferR : m_BufferL) + i;
			const float xm1 = p[-1], x0 = p[0], x1 = p[1], x2 = p[2];
			const float c1 = 0.5f * (x1 - xm1);
			const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
			const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
			pOut[n * 2 + c] = ((c3 * f + c2) * f + c1) * f + x0;
		}
		m_nPosition += m_nStep;
	}
}
