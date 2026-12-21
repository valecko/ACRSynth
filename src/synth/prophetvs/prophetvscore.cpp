//
// prophetvscore.cpp
//
// ACRSynth: Prophet VS – jádro nástroje společného enginu „Pico“, obsluha enginu
// PicoFaceVS – viz prophetvscore.h. Překládá se s -std=gnu++17 (hlavičky PicoFaceVS jsou C++17).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/prophetvs/prophetvscore.h"

#include <cstdio>
#include <cstring>
#include <new>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

#include "provs/engine.h"
#include "provs/fw_tables.h"

namespace
{
	using provs::Engine;

	// Pole programu VS (provs/preset_map.h), jeden bajt na pole
	enum : uint8_t
	{
		WaveA = 0, WaveB, WaveC, WaveD,
		CoarseA = 4, CoarseB, CoarseC, CoarseD,
		FineA = 8, FineB, FineC, FineD,
		Cutoff = 12, Resonance = 13, FEnvAmount = 14,
		Lfo1Shape = 15, Lfo2Shape = 16, Lfo1Rate = 17, Lfo2Rate = 18,
		AmpR1 = 19, AmpR2, AmpR3, AmpR4, AmpR4A,
		AmpL0 = 24, AmpL1, AmpL2, AmpL3,
		FltR1 = 30, FltR2, FltR3, FltR4, FltR4A,
		FltL0 = 35, FltL1, FltL2, FltL3, FltL4,
		MixR1 = 42, MixR2, MixR3, MixR4, MixR4A,
		MixX0 = 47, MixY0, MixX1, MixY1, MixX2, MixY2, MixX3, MixY3, MixX4, MixY4,
		MixLoop = 57, MixRepeat = 58,
		Unison = 64, Glide = 65,
		ChorusOn = 66, ChorusRate = 67, ChorusDepth = 68,
		VcaLevel = 69, Pan1 = 70,
		Name = 78,
		Lfo1Amount = 96, Lfo2Amount = 97,
		VelAmount = 99, KeyAmount = 100,
		Lfo1DestLo = 103, Lfo2DestLo = 105,
		VelDest = 109, KeyDest = 111,
		WheelDest = 115,
		End = 0xFF
	};

	constexpr uint8_t S7(int v) { return static_cast<uint8_t>(v & 127); }   // 7 bitů se znaménkem
	constexpr uint8_t LfoMixAC = 0x20, LfoMixBD = 0x40, LfoFilter = 0x10;
	constexpr uint8_t VelFilterEnv = 1, VelAmp = 8;

	// Vlastní programy ACRSynth: změny proti init programu enginu (kInitProgram:
	// vlny 32-35, cutoff 99, varhanní obálka, kolečko = vibrato LFO 1).
	// Vlny: 32 sinus, 33 pila, 34 obdélník, ostatní podle tests/prophetvs/vs_wave_survey.py.
	// Pan = true: hlasy 1-8 rozprostřené do sterea.
	struct TProgram
	{
		const char* pName;
		bool bSpread;
		uint8_t Edits[96];
	};

	const TProgram Programs[] = {
		{"VS BRASS", false,
		 {WaveA, 33, WaveB, 36, WaveC, 38, WaveD, 33, CoarseD, 12, FineB, 6,
		  MixX0, S7(40), MixX1, 0, MixX2, S7(-20), MixX3, S7(-20), MixY3, S7(10), MixR1, 25, MixR2, 40, MixR3, 50,
		  Cutoff, 35, Resonance, 15, FEnvAmount, 55,
		  FltL0, 0, FltL1, 99, FltL2, 55, FltL3, 45, FltL4, 0, FltR1, 18, FltR2, 35, FltR3, 50, FltR4, 45,
		  AmpL0, 0, AmpL1, 99, AmpL2, 85, AmpL3, 80, AmpR1, 14, AmpR2, 40, AmpR3, 50, AmpR4, 45,
		  VelAmount, 40, VelDest, VelFilterEnv, ChorusOn, 3, ChorusRate, 30, ChorusDepth, 35, End}},
		{"VECTPAD", true,
		 {WaveA, 34, WaveB, 40, WaveC, 72, WaveD, 60, FineB, 5, FineD, 9,
		  MixX0, S7(-64), MixY0, 0, MixX1, 0, MixY1, S7(-64), MixX2, 63, MixY2, 0, MixX3, 0, MixY3, 63,
		  MixR1, 58, MixR2, 58, MixR3, 58, MixR4, 60, MixLoop, 4,
		  Cutoff, 60, AmpL0, 0, AmpL1, 99, AmpL2, 90, AmpL3, 90, AmpR1, 55, AmpR2, 50, AmpR3, 50, AmpR4, 62,
		  ChorusOn, 3, ChorusRate, 25, ChorusDepth, 60, End}},
		{"GLASS", true,
		 {WaveA, 32, WaveB, 47, WaveC, 93, WaveD, 102, CoarseB, 12, CoarseC, 19, CoarseD, 24,
		  MixX0, 63, MixY0, S7(-30), MixX1, S7(-64), MixY1, 0, MixX2, S7(-64), MixX3, S7(-64),
		  MixR1, 45, MixR2, 30, MixR3, 30,
		  Cutoff, 80, AmpL0, 99, AmpL1, 99, AmpL2, 50, AmpL3, 0, AmpR1, 0, AmpR2, 55, AmpR3, 65, AmpR4, 55,
		  VcaLevel, 60, VelAmount, 40, VelDest, VelAmp, ChorusOn, 3, ChorusDepth, 40, End}},
		{"SYNBASS", false,
		 {WaveA, 33, WaveB, 34, WaveC, 33, WaveD, 48, FineC, 7,
		  Cutoff, 22, Resonance, 35, FEnvAmount, 60,
		  FltL0, 99, FltL1, 99, FltL2, 15, FltL3, 15, FltL4, 0, FltR1, 0, FltR2, 28, FltR3, 0, FltR4, 30,
		  AmpR4, 25, VelAmount, 50, VelDest, VelFilterEnv, End}},
		{"STRINGS", true,
		 {WaveA, 33, WaveB, 33, WaveC, 36, WaveD, 33, FineB, 8, FineC, 4, FineD, 15, CoarseD, 12,
		  MixX0, S7(-20), MixY0, S7(20), MixX1, S7(-20), MixY1, S7(20), MixX2, S7(-20), MixY2, S7(20),
		  MixX3, S7(-20), MixY3, S7(20), MixX4, S7(-20), MixY4, S7(20),
		  Cutoff, 55, Resonance, 5, FEnvAmount, 20,
		  FltL0, 0, FltL1, 99, FltL2, 70, FltL3, 70, FltR1, 45, FltR2, 50, FltR4, 55,
		  AmpL0, 0, AmpL1, 99, AmpL2, 95, AmpL3, 95, AmpR1, 42, AmpR2, 40, AmpR4, 58,
		  Lfo1Rate, 62, Lfo1Amount, 3, ChorusOn, 3, ChorusRate, 35, ChorusDepth, 70, End}},
		{"ORGAN", false,
		 {WaveA, 32, WaveB, 32, WaveC, 32, WaveD, 34, CoarseB, 12, CoarseC, 19, CoarseD, 24,
		  Cutoff, 70, AmpR4, 20, ChorusOn, 3, ChorusRate, 60, ChorusDepth, 50, End}},
		{"E PIANO", true,
		 {WaveA, 32, WaveB, 117, WaveC, 37, WaveD, 99, CoarseB, 12,
		  MixX0, S7(40), MixX1, S7(-30), MixX2, S7(-40), MixX3, S7(-40), MixR1, 35, MixR2, 50, MixR3, 50,
		  Cutoff, 50, FEnvAmount, 30, FltL0, 99, FltL1, 99, FltL2, 40, FltL3, 20, FltR1, 0, FltR2, 45, FltR3, 60,
		  AmpL0, 99, AmpL1, 99, AmpL2, 55, AmpL3, 0, AmpR1, 0, AmpR2, 50, AmpR3, 68, AmpR4, 45,
		  VcaLevel, 55, VelAmount, 45, VelDest, VelAmp | VelFilterEnv,
		  ChorusOn, 3, ChorusRate, 40, ChorusDepth, 45, End}},
		{"SWEEPER", true,
		 {WaveA, 45, WaveB, 85, WaveC, 102, WaveD, 41, Cutoff, 65, Resonance, 45,
		  Lfo1Rate, 25, Lfo1Amount, 99, Lfo1DestLo, LfoMixAC, Lfo2Rate, 17, Lfo2Amount, 99, Lfo2DestLo, LfoMixBD,
		  WheelDest, 0, AmpL0, 0, AmpL1, 99, AmpL2, 90, AmpL3, 90, AmpR1, 30, AmpR2, 30, AmpR4, 55,
		  ChorusOn, 3, ChorusDepth, 50, End}},
		{"CHOIR", true,
		 {WaveA, 50, WaveB, 69, WaveC, 75, WaveD, 123,
		  MixX0, S7(-30), MixY0, S7(30), MixX1, S7(20), MixY1, S7(-20), MixX2, S7(20), MixY2, S7(-20),
		  MixX3, S7(20), MixY3, S7(-20), MixR1, 60,
		  Cutoff, 50, AmpL0, 0, AmpL1, 99, AmpL2, 95, AmpL3, 95, AmpR1, 48, AmpR2, 40, AmpR4, 58,
		  Lfo1Rate, 55, Lfo1Amount, 4, ChorusOn, 3, ChorusDepth, 75, End}},
		{"PLUCK", false,
		 {WaveA, 33, WaveB, 40, WaveC, 59, WaveD, 63,
		  MixX0, 63, MixX1, S7(-64), MixX2, S7(-64), MixX3, S7(-64), MixR1, 25,
		  Cutoff, 20, Resonance, 25, FEnvAmount, 65,
		  FltL0, 99, FltL1, 99, FltL2, 0, FltL3, 0, FltR1, 0, FltR2, 32,
		  AmpL0, 99, AmpL1, 99, AmpL2, 0, AmpL3, 0, AmpR1, 0, AmpR2, 52, AmpR4, 40,
		  VelAmount, 50, VelDest, VelFilterEnv, ChorusOn, 3, ChorusDepth, 30, End}},
		{"SOLOLEAD", false,
		 {WaveA, 33, WaveB, 34, WaveC, 33, WaveD, 34, FineB, 6, CoarseC, 12, FineD, 10,
		  Unison, 4, Glide, 30, Lfo1Rate, 65,
		  Cutoff, 55, Resonance, 25, FEnvAmount, 30, FltL0, 99, FltL1, 99, FltL2, 40, FltL3, 40, FltR2, 40,
		  AmpL0, 0, AmpL1, 99, AmpL2, 90, AmpL3, 90, AmpR1, 5, AmpR2, 30, AmpR4, 35, End}},
		{"WAVESEQ", false,
		 {WaveA, 38, WaveB, 41, WaveC, 54, WaveD, 86,
		  MixX0, S7(-64), MixY0, 0, MixX1, 0, MixY1, S7(-64), MixX2, 63, MixY2, 0, MixX3, 0, MixY3, 63,
		  MixR1, 12, MixR2, 12, MixR3, 12, MixLoop, 1,
		  Cutoff, 60, Resonance, 30, AmpR4, 45, End}},
		{"TUBEBELL", true,
		 {WaveA, 32, WaveB, 32, WaveC, 32, WaveD, 101, CoarseB, 12, FineB, 2, CoarseC, 19, FineC, 4,
		  MixX0, S7(30), MixY0, S7(30), MixX1, S7(-40), MixY1, S7(-40), MixX2, S7(-40), MixY2, S7(-40),
		  MixX3, S7(-40), MixY3, S7(-40), MixR1, 50,
		  AmpL0, 99, AmpL1, 99, AmpL2, 30, AmpL3, 0, AmpR1, 0, AmpR2, 62, AmpR3, 75, AmpR4, 65,
		  VcaLevel, 60, VelAmount, 40, VelDest, VelAmp, End}},
		{"WIND", true,
		 {WaveA, 127, WaveB, 32, WaveC, 127, WaveD, 47, MixX0, S7(-40), MixX1, S7(-40), MixX2, S7(-40), MixX3, S7(-40),
		  Cutoff, 45, Resonance, 80, Lfo1Rate, 12, Lfo1Amount, 70, Lfo1DestLo, LfoFilter, WheelDest, 0,
		  AmpL0, 0, AmpL1, 99, AmpL2, 99, AmpL3, 99, AmpR1, 55, AmpR2, 0, AmpR4, 65, End}},
		{"HARPSI", false,
		 {WaveA, 45, WaveB, 46, WaveC, 33, WaveD, 34, Cutoff, 70,
		  AmpL0, 99, AmpL1, 99, AmpL2, 40, AmpL3, 0, AmpR1, 0, AmpR2, 45, AmpR3, 60, AmpR4, 25,
		  VcaLevel, 70, VelAmount, 30, VelDest, VelAmp, End}},
		{"INIT", false, {End}},
	};

	constexpr unsigned FactoryCount = sizeof(Programs) / sizeof(Programs[0]);

	void BuildProgram(const TProgram& Program, uint8_t* pFields)
	{
		memcpy(pFields, provs::kInitProgram, Engine::kVsFields);
		for (unsigned i = 0; Program.Edits[i] != End && i + 1 < sizeof(Program.Edits); i += 2)
			pFields[Program.Edits[i]] = Program.Edits[i + 1];
		if (Program.bSpread)
		{
			const int Pans[8] = {-24, 24, -12, 12, -24, 24, -12, 12};
			for (int i = 0; i < 8; ++i)
				pFields[Pan1 + i] = S7(Pans[i]);
		}
		// Název: znaková sada VS (A-Z, 1-5, mezera), 5 bitů na znak
		for (int i = 0; i < 8; ++i)
		{
			const char c = i < static_cast<int>(strlen(Program.pName)) ? Program.pName[i] : ' ';
			const char* p = c ? strchr(provs::kNameChars, c) : nullptr;
			pFields[Name + i] = static_cast<uint8_t>(p ? p - provs::kNameChars : 31);
		}
	}

	// Filtry a obálky doznívají do denormálních čísel (PLUCK na x86 2,5x pomalejší),
	// Circle nechává FPCR.FZ vypnuté – flush-to-zero na vlákně / jádru renderu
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

	int Clamp99(int n) { return n < 0 ? 0 : (n > 99 ? 99 : n); }
	// Knob 0..127, 64 = beze změny -> posun -99..+99
	int KnobDelta(uint8_t nValue) { return (static_cast<int>(nValue) - 64) * 99 / 63; }
}

CProphetVSCore::CProphetVSCore()
	: m_pEngine(nullptr),
	  m_nPreset(0),
	  m_nVolume(100.0f / 127.0f),
	  m_nJoyX(0.0f),
	  m_nJoyY(0.0f)
{
	memset(m_Knob, 64, sizeof(m_Knob));
}

CProphetVSCore::~CProphetVSCore()
{
	delete m_pEngine;
}

unsigned CProphetVSCore::GetFactoryCount()
{
	return FactoryCount;
}

const char* CProphetVSCore::Initialize(unsigned nSampleRate)
{
	if (!m_pEngine)
		m_pEngine = new (std::nothrow) Engine;
	if (!m_pEngine)
		return "Out of memory";
	m_pEngine->init(nSampleRate);
	LoadFactory();
	return nullptr;
}

void CProphetVSCore::LoadFactory()
{
	m_pEngine->allNotesOff();
	Engine::resetVsBank();
	Engine::clearUserWaves();
	uint8_t Fields[Engine::kVsFields];
	for (unsigned i = 0; i < FactoryCount; ++i)
	{
		BuildProgram(Programs[i], Fields);
		Engine::storeVsProgram(static_cast<int>(i), Fields);
	}
	Engine::setVsBankCount(FactoryCount);
	SelectPreset(0);
}

const char* CProphetVSCore::LoadBank(const uint8_t* pData, size_t nSize)
{
	m_pEngine->allNotesOff();
	Engine::resetVsBank();
	Engine::clearUserWaves();
	const int nPrograms = Engine::loadVsSysex(pData, nSize);
	// Uživatelské vlny (F0 01 0A 7F ...) mohou být ve stejném souboru
	for (size_t i = 0; i + 4 <= nSize; ++i)
		if (pData[i] == 0xF0 && pData[i + 1] == 0x01 && pData[i + 2] == 0x0A && pData[i + 3] == 0x7F)
			ReceiveWaves(pData + i, nSize - i);
	if (nPrograms <= 0)
	{
		LoadFactory();
		return "No Prophet VS programs";
	}
	SelectPreset(0);
	return nullptr;
}

void CProphetVSCore::ReceiveWaves(const uint8_t* pData, size_t nSize)
{
	// F0 01 0A 7F, 32 záznamů po 192 bajtech jako nibbly, F7 (VS_Controller::receiveWaves)
	constexpr size_t Nibbles = 2 * Engine::kWaveRecordBytes;
	constexpr size_t Length = 4 + Engine::kUserWaves * Nibbles + 1;
	if (nSize < Length || pData[Length - 1] != 0xF7)
		return;
	for (size_t i = 4; i + 1 < Length; ++i)
		if (pData[i] > 15)
			return;
	for (int w = 0; w < Engine::kUserWaves; ++w)
	{
		const uint8_t* pNib = pData + 4 + static_cast<size_t>(w) * Nibbles;
		uint8_t Record[Engine::kWaveRecordBytes];
		for (int k = 0; k < Engine::kWaveRecordBytes; ++k)
			Record[k] = static_cast<uint8_t>((pNib[2 * k] << 4) | pNib[2 * k + 1]);
		int16_t Samples[Engine::kWaveSamples];
		Engine::unpackWave(Record, Samples);
		bool bAny = false;
		for (int16_t v : Samples)
			bAny |= v != 0;
		if (bAny)
			Engine::setUserWave(w, Samples);
		else
			Engine::clearUserWave(w);
	}
	// Pásmově omezené úrovně najednou (32 vln, jednotky ms)
	while (Engine::buildUserWaves(1000))
	{
	}
}

unsigned CProphetVSCore::GetActiveVoices() const
{
	return static_cast<unsigned>(m_pEngine->activeVoices());
}

unsigned CProphetVSCore::GetPresetCount() const
{
	return static_cast<unsigned>(Engine::presetCount());
}

void CProphetVSCore::SelectPreset(unsigned nPreset)
{
	if (nPreset >= GetPresetCount())
		return;
	m_nPreset = nPreset;
	// Knoby se po změně programu počítají znovu od jeho hodnot
	memset(m_Knob, 64, sizeof(m_Knob));
	ApplyEdit();
}

void CProphetVSCore::GetPresetName(unsigned nPreset, char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	char Name[9];
	Engine::presetName(static_cast<int>(nPreset), Name);
	// Mezery na konci pryč
	int nLength = 8;
	while (nLength > 0 && Name[nLength - 1] == ' ')
		--nLength;
	snprintf(pBuffer, nSize, "%02u %.*s", nPreset, nLength, Name);
}

void CProphetVSCore::ApplyEdit()
{
	uint8_t Fields[Engine::kVsFields];
	memcpy(Fields, Engine::vsProgram(static_cast<int>(m_nPreset)), sizeof(Fields));

	auto Shift = [&](unsigned nField, TKnob Knob) {
		Fields[nField] = static_cast<uint8_t>(Clamp99(Fields[nField] + KnobDelta(m_Knob[Knob])));
	};
	Shift(Cutoff, KnobCutoff);
	Shift(Resonance, KnobResonance);
	Shift(FEnvAmount, KnobFilterEnv);
	Shift(AmpR1, KnobAttack);
	Shift(AmpR4, KnobRelease);
	Shift(FltR4, KnobRelease);
	Shift(MixR1, KnobMixRate);
	Shift(MixR2, KnobMixRate);
	Shift(MixR3, KnobMixRate);
	Shift(Lfo1Rate, KnobLfoRate);
	Shift(Lfo2Rate, KnobLfoRate);
	Shift(Glide, KnobGlide);
	// Chorus: program bez chorusu ho knobem nad středem zapne (hloubka od 0)
	if (m_Knob[KnobChorus] > 64 && !(Fields[ChorusOn] & 3))
	{
		Fields[ChorusOn] = 3;
		Fields[ChorusDepth] = 0;
	}
	Shift(ChorusDepth, KnobChorus);

	m_pEngine->setVsProgram(Fields);
}

void CProphetVSCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	if (nVelocity)
		m_pEngine->noteOn(nNote, nVelocity);
	else
		m_pEngine->noteOff(nNote);
}

void CProphetVSCore::NoteOff(uint8_t nNote)
{
	m_pEngine->noteOff(nNote);
}

void CProphetVSCore::PitchBend(uint16_t nValue)
{
	m_pEngine->pitchBend((static_cast<int>(nValue & 0x3FFF) - 8192) / 8192.0f);
}

void CProphetVSCore::ChannelPressure(uint8_t nValue)
{
	m_pEngine->setPressure((nValue & 0x7F) / 127.0f);
}

void CProphetVSCore::ProgramChange(uint8_t nProgram)
{
	SelectPreset(nProgram);
}

void CProphetVSCore::ControlChange(uint8_t nCC, uint8_t nValue)
{
	nValue &= 0x7F;
	const float nNormal = nValue / 127.0f;
	switch (nCC)
	{
	case 1:
	case 4:
		m_pEngine->setModWheel(nNormal);
		break;
	case 2:
		m_pEngine->setPressure(nNormal);
		break;
	case 7:
		m_nVolume = nNormal;
		break;
	case 16:
	case 17:
	{
		// Joystick: 64 = střed, jako VS_Controller
		const float nJoy = nValue >= 127 ? 1.0f : (nValue - 64.0f) / 64.0f;
		(nCC == 16 ? m_nJoyX : m_nJoyY) = nJoy;
		m_pEngine->setJoystick(nCC - 16, nJoy);
		break;
	}
	// Sustain i hold drží noty; alternativní doznění (rate 4A) je na CC 69
	case 64:
	case 66:
		m_pEngine->setHold(nValue >= 64);
		break;
	case 69:
		m_pEngine->setAltRelease(nValue >= 64);
		break;

	// Knoby: posun parametru programu, 64 = jak v programu
	case 74: m_Knob[KnobCutoff] = nValue; ApplyEdit(); break;
	case 71: m_Knob[KnobResonance] = nValue; ApplyEdit(); break;
	case 79: m_Knob[KnobFilterEnv] = nValue; ApplyEdit(); break;
	case 73: m_Knob[KnobAttack] = nValue; ApplyEdit(); break;
	case 72: m_Knob[KnobRelease] = nValue; ApplyEdit(); break;
	case 18: m_Knob[KnobMixRate] = nValue; ApplyEdit(); break;
	case 76: m_Knob[KnobLfoRate] = nValue; ApplyEdit(); break;
	case 93: m_Knob[KnobChorus] = nValue; ApplyEdit(); break;
	case 5: m_Knob[KnobGlide] = nValue; ApplyEdit(); break;

	case 120:
	case 123:
		m_pEngine->allNotesOff();
		break;
	case 121:
		m_pEngine->pitchBend(0.0f);
		m_pEngine->setModWheel(0.0f);
		m_pEngine->setPressure(0.0f);
		m_pEngine->setJoystick(0, 0.0f);
		m_pEngine->setJoystick(1, 0.0f);
		m_pEngine->setHold(false);
		m_nJoyX = m_nJoyY = 0.0f;
		break;
	default:
		break;
	}
}

void CProphetVSCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	// Omni: všechny kanály hrají
	switch (nMessage & 0xF0)
	{
	case 0x80: NoteOff(nData1); break;
	case 0x90: NoteOn(nData1, nData2); break;
	case 0xB0: ControlChange(nData1, nData2); break;
	case 0xC0: ProgramChange(nData1); break;
	case 0xD0: ChannelPressure(nData1); break;
	case 0xE0: PitchBend(static_cast<uint16_t>((nData2 << 7) | nData1)); break;
	default: break;
	}
}

void CProphetVSCore::SysEx(const uint8_t* pData, size_t nSize)
{
	if (nSize < 5 || pData[0] != 0xF0 || pData[1] != 0x01 || pData[2] != 0x0A)
		return;
	if (pData[3] == 0x7F)
	{
		ReceiveWaves(pData, nSize);
		return;
	}
	// Program nebo celá banka do aktuální banky (RAM, do změny banky)
	if (Engine::loadVsSysex(pData, nSize) > 0)
		SelectPreset(m_nPreset < GetPresetCount() ? m_nPreset : 0);
}

void CProphetVSCore::AllSoundOff()
{
	m_pEngine->allNotesOff();
}

void CProphetVSCore::Render(float* pLeft, float* pRight, size_t nFrames)
{
	EnableFlushToZero();
	// Engine renderuje prokládané stereo – po blocích do pomocného bufferu
	while (nFrames)
	{
		const size_t n = nFrames < ChunkFrames ? nFrames : ChunkFrames;
		m_pEngine->render(m_Interleaved, static_cast<int>(n));
		for (size_t i = 0; i < n; ++i)
		{
			*pLeft++ = m_Interleaved[2 * i] * m_nVolume;
			*pRight++ = m_Interleaved[2 * i + 1] * m_nVolume;
		}
		nFrames -= n;
	}
}
