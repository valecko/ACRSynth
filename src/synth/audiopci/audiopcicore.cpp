//
// audiopcicore.cpp
//
// ACRSynth: engine AudioPCI – GM přehrávač bank ECW, viz audiopcicore.h.
//
// Výška tónu (ověřeno na ~240 programech tří bank, tests/audiopci/ecw_tune.py):
//   půltóny vůči přehrání 1:1 při 44,1 kHz =
//     nota + root/256 - 128 + coarse + fine/256 - RootConstant
//   root = (coarse << 8) | fine hlavičky vzorku, coarse/fine = vrstva nástroje.
//   Pevná výška (scale 1) hraje jako nota 60, scale 2 = čtvrttóny kolem noty 60.
//   V bicí sadě vzorek s flag 0 ignoruje notu i ladění nástroje (jako nota 60).
// Obálky, vibrato a obálka výšky: jednotky ECW nejsou popsané, převody níže jsou
// odhad z charakteru nástrojů GM (TODO_AUDIOPCI.md: srovnat s ovladačem).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/audiopci/audiopcicore.h"

#include <cmath>
#include <cstring>

namespace
{
	// Půltóny: kořen vzorků bank (medián měření 134,80 až 134,82)
	constexpr float RootConstant = 134.81f;

	// Úroveň obálky 0..127: krok 0,75 dB (127 = 0 dB, 0 = ticho) – odhad
	constexpr float LevelStepDB = 0.75f;
	// Čas obálky 0..127: 12 ms · 2^(t/8) (0 = okamžitě) – odhad (hi-hat ~70 ms,
	// činel ~1,5 s, release varhan ~80 ms, pianových strun ~300 ms)
	constexpr float TimeBaseMs = 12.0f;
	constexpr float TimeStepsPerOctave = 8.0f;
	// Vliv noty na časy: hodnota 32 = poloviční časy o oktávu výš
	constexpr float KeyScalingUnit = 32.0f;
	// Obálka výšky: hloubka · úroveň / 127 / 4 půltónů (max. ~ ±16 půltónů)
	constexpr float PitchEnvDivisor = 4.0f;
	// Vibrato: hloubka v centech, kolečko modulace přidá citlivost · 5 centů
	constexpr float ModWheelCents = 5.0f;
	constexpr float VibratoHzPerStep = 0.1f;

	// Řízení obálek a výšky po blocích (plynulá rampa hlasitosti uvnitř bloku)
	constexpr unsigned ControlFrames = 16;
	// Rychlé utlumení hlasu (exkluzivní skupiny, hi-hat)
	constexpr float FastReleaseSeconds = 0.003f;

	constexpr uint8_t DrumChannel = 9;

	enum : unsigned
	{
		StageDelay,
		StageAttack,
		StageDecay,
		StageSustainSegment,
		StageSustain,
		StageRelease,
		StageDone,
	};

	inline float LevelToGain(float nLevel)
	{
		if (nLevel <= 0.0f)
			return 0.0f;
		return std::pow(10.0f, (nLevel - 127.0f) * LevelStepDB / 20.0f);
	}

	inline float DBToGain(float nDB) { return std::pow(10.0f, nDB / 20.0f); }

	// Názvy programů General MIDI (pro OLED a menu presetů)
	const char* const GMProgramNames[CAudioPCICore::ProgramCount] = {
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

CAudioPCICore::CAudioPCICore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : NativeSampleRate),
	  m_nRateRatio(static_cast<float>(NativeSampleRate) / m_nSampleRate),
	  m_pBank(nullptr),
	  m_nMasterVolume(1.0f),
	  m_nAgeCounter(0)
{
	memset(m_Voices, 0, sizeof(m_Voices));
	ResetChannels();
}

const char* CAudioPCICore::GetProgramName(unsigned nProgram)
{
	return nProgram < ProgramCount ? GMProgramNames[nProgram] : "";
}

void CAudioPCICore::SetBank(const CEcwBank* pBank)
{
	AllSoundOff();
	m_pBank = pBank;
}

void CAudioPCICore::ResetControllers(TChannel& Channel)
{
	Channel.nModulation = 0;
	Channel.nExpression = 127;
	Channel.bSustain = false;
	Channel.nPitchBend = 8192;
	Channel.nRPN = 0x3FFF;
}

void CAudioPCICore::ResetChannels()
{
	for (TChannel& Channel : m_Channels)
	{
		Channel.nProgram = 0;
		Channel.nBank = 0;
		Channel.nVolume = 100;
		Channel.nPan = 64;
		Channel.nBendRange = 2;
		Channel.nFineTune = 0;
		Channel.nCoarseTune = 0;
		ResetControllers(Channel);
	}
	m_nMasterVolume = 1.0f;
}

void CAudioPCICore::AllSoundOff()
{
	for (TVoice& Voice : m_Voices)
		Voice.bActive = false;
}

unsigned CAudioPCICore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (const TVoice& Voice : m_Voices)
		nCount += Voice.bActive;
	return nCount;
}

void CAudioPCICore::ShortMessage(uint32_t nMessage)
{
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
		case 0xE0: m_Channels[nChannel].nPitchBend = static_cast<uint16_t>(nData1 | (nData2 << 7)); break;
		default: break;
	}
}

void CAudioPCICore::SysEx(const uint8_t* pData, size_t nSize)
{
	// GM System On: F0 7E <dev> 09 01 F7
	if (nSize >= 6 && pData[1] == 0x7E && pData[3] == 0x09 && pData[4] == 0x01)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}
	// GS reset: F0 41 <dev> 42 12 40 00 7F 00 41 F7
	if (nSize >= 11 && pData[1] == 0x41 && pData[3] == 0x42 && pData[4] == 0x12 && pData[5] == 0x40 && pData[6] == 0x00 &&
	    pData[7] == 0x7F)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}
	// Master volume: F0 7F <dev> 04 01 <lsb> <msb> F7
	if (nSize >= 8 && pData[1] == 0x7F && pData[3] == 0x04 && pData[4] == 0x01)
	{
		const unsigned nValue = (pData[5] & 0x7F) | ((pData[6] & 0x7F) << 7);
		m_nMasterVolume = nValue / 16383.0f;
	}
}

void CAudioPCICore::ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue)
{
	TChannel& Channel = m_Channels[nChannel];
	switch (nController)
	{
		case 0: Channel.nBank = nValue; break;
		case 1: Channel.nModulation = nValue; break;
		case 7: Channel.nVolume = nValue; break;
		case 11: Channel.nExpression = nValue; break;
		case 10:
			Channel.nPan = nValue;
			for (TVoice& Voice : m_Voices)
				if (Voice.bActive && Voice.nChannel == nChannel)
					UpdatePan(Voice);
			break;

		case 64:
			Channel.bSustain = nValue >= 64;
			if (!Channel.bSustain)
				for (TVoice& Voice : m_Voices)
					if (Voice.bActive && Voice.nChannel == nChannel && Voice.bSustained)
					{
						Voice.bSustained = false;
						ReleaseVoice(Voice);
					}
			break;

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
			break;

		case 120: // All sound off
			for (TVoice& Voice : m_Voices)
				if (Voice.nChannel == nChannel)
					Voice.bActive = false;
			break;
		case 121: ResetControllers(Channel); break;
		case 123: // All notes off
			for (TVoice& Voice : m_Voices)
				if (Voice.bActive && Voice.nChannel == nChannel && (Voice.bKeyDown || Voice.bSustained))
				{
					Voice.bSustained = false;
					ReleaseVoice(Voice);
				}
			break;

		// CC 91 / 93 (efekty ovladače) zatím bez účinku, viz TODO_AUDIOPCI.md
		default: break;
	}
}

void CAudioPCICore::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	if (!m_pBank)
		return;

	const bool bDrum = nChannel == DrumChannel;
	const TChannel& Channel = m_Channels[nChannel];
	TEcwNote Note;
	const bool bFound = bDrum ? m_pBank->FindDrum(Channel.nProgram, nNote, Note)
	                          : m_pBank->FindMelodic(Channel.nBank, Channel.nProgram, nNote, Note);
	if (!bFound)
		return;

	++m_nAgeCounter;
	for (unsigned i = 0; i < Note.nLayers; ++i)
		StartLayer(nChannel, nNote, nVelocity, bDrum, Note.Layers[i]);
}

void CAudioPCICore::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	const bool bSustain = m_Channels[nChannel].bSustain;
	for (TVoice& Voice : m_Voices)
		if (Voice.bActive && Voice.bKeyDown && Voice.nChannel == nChannel && Voice.nNote == nNote)
		{
			if (bSustain)
			{
				Voice.bKeyDown = false;
				Voice.bSustained = true;
			}
			else
				ReleaseVoice(Voice);
		}
}

CAudioPCICore::TVoice* CAudioPCICore::AllocateVoice()
{
	for (TVoice& Voice : m_Voices)
		if (!Voice.bActive)
			return &Voice;

	// Krádež: nejtišší uvolněný hlas, jinak nejstarší
	TVoice* pBest = nullptr;
	for (TVoice& Voice : m_Voices)
		if (!Voice.bKeyDown && !Voice.bSustained && (!pBest || Voice.nCurrentGain < pBest->nCurrentGain))
			pBest = &Voice;
	if (pBest)
		return pBest;
	for (TVoice& Voice : m_Voices)
		if (!pBest || static_cast<int32_t>(Voice.nAge - pBest->nAge) < 0)
			pBest = &Voice;
	return pBest;
}

void CAudioPCICore::StartLayer(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity, bool bDrum, const TEcwLayer& Layer)
{
	const TEcwPatch& Patch = m_pBank->GetPatch(Layer.nPatch);
	if (Patch.nFirstSample == NoSample)
		return;
	const TEcwSample& Sample = m_pBank->GetSample(Patch, nNote + Patch.nSplitShift);

	// Exkluzivní skupina (hi-hat, triangl): ostatní hlasy skupiny na kanálu rychle ztlumit
	if (Layer.nExclusiveGroup)
		for (TVoice& Other : m_Voices)
			if (Other.bActive && Other.nChannel == nChannel && Other.nExclusiveGroup == Layer.nExclusiveGroup &&
			    Other.nAge != m_nAgeCounter)
			{
				Other.AmpEnv.nStage = StageRelease;
				Other.AmpEnv.nStart = Other.AmpEnv.nLevel;
				Other.AmpEnv.nTarget = 0.0f;
				Other.AmpEnv.nFrames = static_cast<uint32_t>(FastReleaseSeconds * m_nSampleRate) + 1;
				Other.AmpEnv.nElapsed = 0;
				Other.bKeyDown = Other.bSustained = Other.bNoteOff = false;
			}

	TVoice* pVoice = AllocateVoice();
	TVoice& Voice = *pVoice;
	memset(&Voice, 0, sizeof(Voice));

	Voice.nChannel = nChannel;
	Voice.nNote = nNote;
	Voice.nExclusiveGroup = Layer.nExclusiveGroup;
	Voice.nAge = m_nAgeCounter;
	Voice.bKeyDown = true;
	Voice.pPatch = &Patch;
	Voice.pWave = m_pBank->GetWave();
	Voice.nLastIndex = m_pBank->GetWaveSamples() - 1;

	// Pozice v 1/16 vzorku -> 32.32
	Voice.nPos = static_cast<uint64_t>(Sample.nStart) << 28;
	Voice.nEnd = static_cast<uint64_t>(Sample.nLoopEnd) << 28;
	Voice.nLoopLength = Sample.nFlags >= 2 ? static_cast<uint64_t>(Sample.nLoopEnd - Sample.nLoopStart) << 28 : 0;

	// Výška tónu (viz hlavička souboru)
	const float nRoot = Sample.nRoot / 256.0f - 128.0f;
	if (bDrum && Sample.nFlags == 0)
		Voice.nBaseSemitones = 60.0f + nRoot - RootConstant;
	else
	{
		const float nKey = Patch.nScale == 1 ? 60.0f : Patch.nScale == 2 ? 60.0f + (nNote - 60) * 0.5f : nNote;
		Voice.nBaseSemitones = nKey + nRoot + Layer.nCoarse + Layer.nFine / 256.0f - RootConstant;
	}

	// Hlasitost vrstvy a velocity (citlivost 40 = 40·log10 jako GM)
	const float nVelocityDB = Patch.AmpEnv.nVelocity / 40.0f * 20.0f * std::log10(nVelocity / 127.0f);
	Voice.nGain = DBToGain(Layer.nLevel * LevelStepDB + nVelocityDB);
	Voice.nLayerPan = Layer.nPan;
	UpdatePan(Voice);

	Voice.nTimeScale = std::exp2(-(nNote - 60) / 12.0f * Patch.AmpEnv.nKeyScaling / KeyScalingUnit);
	Voice.nWaitFrames = static_cast<uint32_t>(static_cast<uint64_t>(Layer.nDelay) * m_nSampleRate / 1000);

	Voice.AmpEnv.nLevel = Patch.AmpEnv.nInitLevel;
	EnterStage(Voice.AmpEnv, Patch.AmpEnv, StageDelay, Voice.nTimeScale);
	Voice.PitchEnv.nLevel = Patch.PitchEnv.nInitLevel;
	EnterStage(Voice.PitchEnv, Patch.PitchEnv, StageDelay, 1.0f);

	Voice.bActive = true;
}

void CAudioPCICore::ReleaseVoice(TVoice& Voice)
{
	Voice.bKeyDown = false;
	const TEcwPatch& Patch = *Voice.pPatch;
	if (Patch.AmpEnv.bNoRelease)
		Voice.bNoteOff = true;
	else if (Voice.AmpEnv.nStage < StageRelease)
		EnterStage(Voice.AmpEnv, Patch.AmpEnv, StageRelease, Voice.nTimeScale);

	if (!Patch.PitchEnv.bNoRelease && Voice.PitchEnv.nStage < StageRelease)
		EnterStage(Voice.PitchEnv, Patch.PitchEnv, StageRelease, 1.0f);
}

void CAudioPCICore::UpdatePan(TVoice& Voice)
{
	int nPan = Voice.nLayerPan + static_cast<int>(m_Channels[Voice.nChannel].nPan) - 64;
	nPan = nPan < -64 ? -64 : nPan > 63 ? 63 : nPan;
	const float nAngle = (nPan + 64) / 127.0f * 1.5707963f;
	Voice.nPanLeft = std::cos(nAngle);
	Voice.nPanRight = std::sin(nAngle);
}

uint32_t CAudioPCICore::TimeToFrames(uint8_t nTime, float nTimeScale) const
{
	if (!nTime)
		return 0;
	const float nMs = TimeBaseMs * std::exp2(nTime / TimeStepsPerOctave) * nTimeScale;
	return static_cast<uint32_t>(nMs * 0.001f * m_nSampleRate);
}

void CAudioPCICore::EnterStage(TEnvState& Env, const TEcwEnvelope& Data, unsigned nStage, float nTimeScale)
{
	Env.nStage = nStage;
	Env.nStart = Env.nLevel;
	Env.nElapsed = 0;
	switch (nStage)
	{
		case StageDelay:
			Env.nTarget = Env.nLevel;
			Env.nFrames = TimeToFrames(Data.nDelay, nTimeScale);
			break;
		case StageAttack:
			Env.nTarget = Data.nAttackLevel;
			Env.nFrames = TimeToFrames(Data.nAttackTime, nTimeScale);
			break;
		case StageDecay:
			Env.nTarget = Data.nDecayLevel;
			Env.nFrames = TimeToFrames(Data.nDecayTime, nTimeScale);
			break;
		case StageSustainSegment:
			Env.nTarget = Data.nSustainLevel;
			Env.nFrames = TimeToFrames(Data.nSustainTime, nTimeScale);
			break;
		case StageRelease:
			Env.nTarget = static_cast<int8_t>(Data.nReleaseLevel) > 0 ? Data.nReleaseLevel : 0;
			Env.nFrames = TimeToFrames(Data.nReleaseTime, nTimeScale);
			break;
		default: // StageSustain, StageDone: drží úroveň
			Env.nTarget = Env.nLevel;
			Env.nFrames = 0;
			break;
	}
}

void CAudioPCICore::AdvanceEnvelope(TEnvState& Env, const TEcwEnvelope& Data, float nTimeScale, uint32_t nFrames)
{
	while (Env.nStage != StageSustain && Env.nStage != StageDone)
	{
		const uint32_t nRemaining = Env.nFrames - Env.nElapsed;
		if (nFrames < nRemaining)
		{
			Env.nElapsed += nFrames;
			Env.nLevel = Env.nStart + (Env.nTarget - Env.nStart) * (static_cast<float>(Env.nElapsed) / Env.nFrames);
			return;
		}
		nFrames -= nRemaining;
		Env.nLevel = Env.nTarget;
		EnterStage(Env, Data, Env.nStage == StageRelease ? StageDone : Env.nStage + 1, nTimeScale);
	}
}

void CAudioPCICore::Render(float* pOutBuffer, size_t nFrames)
{
	memset(pOutBuffer, 0, nFrames * 2 * sizeof(float));

	for (size_t nDone = 0; nDone < nFrames;)
	{
		const size_t nCount = nFrames - nDone < ControlFrames ? nFrames - nDone : ControlFrames;
		for (TVoice& Voice : m_Voices)
			if (Voice.bActive)
				RenderVoice(Voice, pOutBuffer + nDone * 2, nCount);
		nDone += nCount;
	}
}

void CAudioPCICore::RenderVoice(TVoice& Voice, float* pOut, size_t nFrames)
{
	// Zpoždění nástupu vrstvy
	if (Voice.nWaitFrames)
	{
		if (Voice.nWaitFrames >= nFrames)
		{
			Voice.nWaitFrames -= static_cast<uint32_t>(nFrames);
			return;
		}
		pOut += Voice.nWaitFrames * 2;
		nFrames -= Voice.nWaitFrames;
		Voice.nWaitFrames = 0;
	}

	const TEcwPatch& Patch = *Voice.pPatch;
	const TChannel& Channel = m_Channels[Voice.nChannel];

	// Obálky
	AdvanceEnvelope(Voice.AmpEnv, Patch.AmpEnv, Voice.nTimeScale, static_cast<uint32_t>(nFrames));
	if (Patch.PitchEnv.nInitLevel || Patch.nPitchEnvDepth)
		AdvanceEnvelope(Voice.PitchEnv, Patch.PitchEnv, 1.0f, static_cast<uint32_t>(nFrames));

	// Obálka bez uvolnění: po note off se uvolní až na trvalé úrovni
	if (Voice.bNoteOff && Voice.AmpEnv.nStage == StageSustain && Voice.AmpEnv.nLevel > 0.0f)
	{
		Voice.bNoteOff = false;
		EnterStage(Voice.AmpEnv, Patch.AmpEnv, StageRelease, Voice.nTimeScale);
	}
	if (Voice.AmpEnv.nStage == StageDone || (Voice.AmpEnv.nStage == StageSustain && Voice.AmpEnv.nLevel < 1.0f))
	{
		Voice.bActive = false;
		return;
	}

	// Výška: pitch bend, ladění kanálu (RPN), vibrato, obálka výšky
	float nSemitones = Voice.nBaseSemitones + Channel.nCoarseTune + Channel.nFineTune * 0.01f +
	                   (static_cast<int>(Channel.nPitchBend) - 8192) / 8192.0f * Channel.nBendRange;
	if (Patch.nPitchEnvDepth)
		nSemitones += Patch.nPitchEnvDepth * Voice.PitchEnv.nLevel / (127.0f * PitchEnvDivisor);

	const float nVibratoCents = Patch.nVibratoDepth + Patch.nModSensitivity * ModWheelCents * Channel.nModulation / 127.0f;
	if (nVibratoCents > 0.0f)
	{
		const uint32_t nDelayFrames = TimeToFrames(Patch.nVibratoDelay, 1.0f);
		const float nFade = Voice.nLfoFrames >= nDelayFrames ? 1.0f : static_cast<float>(Voice.nLfoFrames) / nDelayFrames;
		nSemitones += nVibratoCents * 0.01f * nFade * std::sin(Voice.nLfoPhase);
		Voice.nLfoPhase += 6.2831853f * Patch.nVibratoSpeed * VibratoHzPerStep * nFrames / m_nSampleRate;
		if (Voice.nLfoPhase > 6.2831853f)
			Voice.nLfoPhase -= 6.2831853f;
	}
	Voice.nLfoFrames += static_cast<uint32_t>(nFrames);

	const double nIncrement = std::exp2(nSemitones / 12.0f) * m_nRateRatio;
	const uint64_t nStep = static_cast<uint64_t>(nIncrement * 4294967296.0);

	// Hlasitost: obálka, vrstva + velocity, kanál (GM: (CC/127)^2), master
	const float nVolume = Channel.nVolume / 127.0f, nExpression = Channel.nExpression / 127.0f;
	const float nTargetGain = LevelToGain(Voice.AmpEnv.nLevel) * Voice.nGain * nVolume * nVolume * nExpression *
	                          nExpression * m_nMasterVolume * (1.0f / 32768.0f);
	float nGain = Voice.nCurrentGain;
	const float nGainStep = (nTargetGain - nGain) / nFrames;

	const int16_t* const pWave = Voice.pWave;
	const float nLeft = Voice.nPanLeft, nRight = Voice.nPanRight;
	uint64_t nPos = Voice.nPos;
	for (size_t i = 0; i < nFrames; ++i)
	{
		if (nPos >= Voice.nEnd)
		{
			if (!Voice.nLoopLength)
			{
				Voice.bActive = false;
				break;
			}
			do
				nPos -= Voice.nLoopLength;
			while (nPos >= Voice.nEnd);
		}

		const uint32_t nIndex = static_cast<uint32_t>(nPos >> 32);
		const float nFrac = static_cast<uint32_t>(nPos) * (1.0f / 4294967296.0f);
		const float nA = pWave[nIndex];
		const float nB = pWave[nIndex < Voice.nLastIndex ? nIndex + 1 : nIndex];
		const float nSample = (nA + (nB - nA) * nFrac) * nGain;
		pOut[i * 2] += nSample * nLeft;
		pOut[i * 2 + 1] += nSample * nRight;

		nGain += nGainStep;
		nPos += nStep;
	}
	Voice.nPos = nPos;
	Voice.nCurrentGain = nTargetGain;
}
