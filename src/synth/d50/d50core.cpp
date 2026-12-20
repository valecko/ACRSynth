//
// d50core.cpp
//
// ACRSynth: Roland D-50 core (PicoFaceD5 LA engine), see d50core.h.
//
// Obsluha enginu je převzatá z PicoFaceD5 (D5_Bridge.cpp, D5_Midi.cpp,
// tools/d5_extract/d5_rom.py a d5_syx_to_patches.py; GPL-3.0-or-later, Michi71):
// výběr patche, hlasitosti, sustain, počítání hlasů, SysEx DT1 do dočasné oblasti
// a do paměti patchů. Navíc: ROM a banky se načítají za běhu, převzorkování
// 32 kHz -> výstup, knoby cutoff / resonance (ne originál D-50).
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//

#include "synth/d50/d50core.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "d5_engine/d5_patch.h"
#include "d5_engine/d5_patch_map.h"
#include "d5_presets.h"

// Engine PicoFaceD5: hraný patch a jeho výchozí parametry (před knoby)
class CD50Engine
{
public:
	d5::Patch Patch;
	d5::PatchSpec Spec;
};

namespace
{
	constexpr uint32_t PcmACrc = 0x1461C0FB;
	constexpr uint32_t PcmBCrc = 0xE50599BF;
	constexpr uint32_t PcmCombinedCrc = 0xE2AED2D9;

	// SysEx Roland D-50: F0 41 <dev> 14 <cmd> aa bb cc ... sum F7
	constexpr uint8_t RolandID = 0x41;
	constexpr uint8_t D50ID = 0x14;
	constexpr uint8_t DT1 = 0x12;
	constexpr uint32_t TempBase = 0x000000;
	constexpr uint32_t PatchBase = 0x008000; // 02-00-00
	constexpr size_t Block = 64;

	// Znaková sada panelu D-50 (názvy patchů)
	constexpr char NameChars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-";

	const char* const StructureNames[7] = {"S+S", "S*S", "P+S", "P*S", "S*P", "P+P", "P*P"};

	// Kontrola rozsahů jako d5_syx_to_patches.py: špatné rozložení bloků je hned vidět
	struct TCheck
	{
		size_t nBlock, nOffset;
		uint8_t nMax;
	};
	constexpr TCheck Checks[] = {
		{2, 10, 6},  // structure (upper)
		{5, 10, 6},  // structure (lower)
		{2, 42, 7},  // chorus type
		{6, 18, 8},  // key mode
		{6, 30, 31}, // reverb type
		{0, 7, 99},  // PCM wave number
		{0, 6, 1},   // waveform
		{0, 14, 30}, // TVF resonance
	};

	uint8_t RolandChecksum(uint32_t nAddress, const uint8_t* pData, size_t nSize)
	{
		uint32_t nSum = ((nAddress >> 14) & 0x7F) + ((nAddress >> 7) & 0x7F) + (nAddress & 0x7F);
		for (size_t i = 0; i < nSize; ++i)
			nSum += pData[i] & 0x7F;
		return static_cast<uint8_t>((128 - (nSum % 128)) % 128);
	}

	// 18 znaků názvu z bloku patche (bez mezer na konci)
	void PatchName(const uint8_t* pPatch, char* pOut)
	{
		size_t nEnd = 0;
		for (size_t k = 0; k < 18; ++k)
		{
			const unsigned v = pPatch[6 * Block + k] & 0x3F;
			pOut[k] = v < sizeof(NameChars) - 1 ? NameChars[v] : ' ';
			if (pOut[k] != ' ')
				nEnd = k + 1;
		}
		pOut[nEnd] = '\0';
	}

	// Slovo PCM ROM: bity přeházené zapojením desky, znaménko + 15bitový log2 modul
	// (d5_rom.py, _reorder_bits / _build_lut)
	int16_t DecodePcmWord(unsigned nRaw)
	{
		unsigned o = nRaw & 0x8000;
		o |= (nRaw << 8) & 0x4000;
		o |= (nRaw >> 1) & 0x3F80;
		o |= (nRaw << 1) & 0x007E;
		o |= (nRaw >> 7) & 0x0001;
		const double nAmp = std::pow(2.0, (static_cast<double>(o & 0x7FFF) - 32767.0) / 2048.0);
		// int(v * 32767) jako v Pythonu: ořez k nule, omezení na ±32767
		int nValue = static_cast<int>((o & 0x8000 ? -nAmp : nAmp) * 32767.0);
		if (nValue > 32767)
			nValue = 32767;
		if (nValue < -32767)
			nValue = -32767;
		return static_cast<int16_t>(nValue);
	}

	inline int Clamp(int n, int nMin, int nMax) { return n < nMin ? nMin : (n > nMax ? nMax : n); }
	inline float Clamp01(float n) { return n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n); }

	inline float Hermite(float y0, float y1, float y2, float y3, float t)
	{
		const float c1 = 0.5f * (y2 - y0);
		const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
		const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
		return ((c3 * t + c2) * t + c1) * t + y1;
	}
}

CD50Core::CD50Core(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_pEngine(nullptr),
	  m_pPcm(nullptr),
	  m_nBank(0),
	  m_nPatch(0),
	  m_PatchName{},
	  m_nStructure(1),
	  m_nChannel(-1),
	  m_nBankSelect(0),
	  m_nRpnMsb(127),
	  m_nRpnLsb(127),
	  m_nBaseVolume(1.0f),
	  m_nVolume(100),
	  m_nExpression(127),
	  m_nReverb(30),
	  m_nChorus(50),
	  m_nToneBalance(-1),
	  m_nChorusRate(-1),
	  m_nBendRange(2),
	  m_bPortaSwitch(false),
	  m_nPortaTime(0),
	  m_nCutoff(64),
	  m_nResonance(64),
	  m_Held{},
	  m_Sustained{},
	  m_bSustain(false),
	  m_nActiveNotes(0),
	  m_nMaxNotes(16),
	  m_bWholeMode(true),
	  m_Temp{},
	  m_nStep(static_cast<double>(EngineRate) / (nSampleRate ? nSampleRate : EngineRate)),
	  m_nPhase(1.0),
	  m_History{}
{
}

CD50Core::~CD50Core()
{
	delete m_pEngine;
	delete[] m_pPcm;
}

bool CD50Core::Initialize()
{
	if (!m_pEngine)
		m_pEngine = new (std::nothrow) CD50Engine();
	if (!m_pEngine)
		return false;
	m_nBank = 0;
	m_nPatch = 0;
	ApplyPatch();
	return true;
}

uint32_t CD50Core::Crc32(const uint8_t* pData, size_t nSize)
{
	static uint32_t Table[256];
	static bool bTable = false;
	if (!bTable)
	{
		for (uint32_t i = 0; i < 256; ++i)
		{
			uint32_t c = i;
			for (int k = 0; k < 8; ++k)
				c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			Table[i] = c;
		}
		bTable = true;
	}
	uint32_t nCrc = 0xFFFFFFFFu;
	for (size_t i = 0; i < nSize; ++i)
		nCrc = Table[(nCrc ^ pData[i]) & 0xFF] ^ (nCrc >> 8);
	return nCrc ^ 0xFFFFFFFFu;
}

CD50Core::TRomKind CD50Core::IdentifyRom(const uint8_t* pData, size_t& nSize)
{
	// Zdvojený výpis (256 KB čip přečtený jako 512 KB) se složí na jednu kopii
	while (nSize >= 2 && !(nSize & 1) && std::memcmp(pData, pData + nSize / 2, nSize / 2) == 0)
		nSize /= 2;

	if (nSize != PcmChipBytes && nSize != 2 * PcmChipBytes)
		return TRomKind::Unknown;
	const uint32_t nCrc = Crc32(pData, nSize);
	if (nCrc == PcmACrc)
		return TRomKind::PcmA;
	if (nCrc == PcmBCrc)
		return TRomKind::PcmB;
	if (nCrc == PcmCombinedCrc)
		return TRomKind::PcmCombined;
	return TRomKind::Unknown;
}

bool CD50Core::LoadPcm(const uint8_t* pChipA, const uint8_t* pChipB)
{
	constexpr size_t Words = PcmChipBytes; // 2 čipy po 128K slovech
	int16_t* pPcm = new (std::nothrow) int16_t[Words];
	if (!pPcm)
		return false;

	// Slova big-endian, nejdřív čip A (IC30), pak čip B (IC29)
	for (size_t i = 0; i < Words / 2; ++i)
	{
		pPcm[i] = DecodePcmWord(pChipA[2 * i] << 8 | pChipA[2 * i + 1]);
		pPcm[Words / 2 + i] = DecodePcmWord(pChipB[2 * i] << 8 | pChipB[2 * i + 1]);
	}
	static_assert(Words == d5::kPcmWords, "PCM space size");

	delete[] m_pPcm;
	m_pPcm = pPcm;
	if (m_pEngine)
		ApplyPatch();
	return true;
}

const char* CD50Core::ParseBank(const uint8_t* pData, size_t nSize, TBank& Bank)
{
	constexpr size_t Area = BankPatches * PatchBytes;
	std::vector<int16_t> Memory(Area, -1);
	unsigned nMessages = 0;

	size_t i = 0;
	while (i < nSize)
	{
		const uint8_t* pStart = static_cast<const uint8_t*>(std::memchr(pData + i, 0xF0, nSize - i));
		if (!pStart)
			break;
		const size_t a = pStart - pData;
		const uint8_t* pEnd = static_cast<const uint8_t*>(std::memchr(pData + a, 0xF7, nSize - a));
		if (!pEnd)
			break;
		const size_t b = pEnd - pData;
		i = b + 1;
		const uint8_t* m = pData + a;
		const size_t nLength = b - a + 1;
		if (nLength < 10 || m[1] != RolandID || m[3] != D50ID || m[4] != DT1)
			continue;

		const uint32_t nAddress = (m[5] & 0x7F) * 16384u + (m[6] & 0x7F) * 128u + (m[7] & 0x7F);
		const uint8_t* pBody = m + 8;
		const size_t nBody = nLength - 10;
		if (RolandChecksum(nAddress, pBody, nBody) != m[nLength - 2])
			return "Checksum error";
		for (size_t k = 0; k < nBody; ++k)
			if (nAddress + k >= PatchBase && nAddress + k < PatchBase + Area)
				Memory[nAddress + k - PatchBase] = pBody[k];
		++nMessages;
	}
	if (!nMessages)
		return "No D-50 data";

	// Patche od slotu 0, dokud je celý slot (jako d5_syx_to_patches.py: poslední bajt)
	size_t nPatches = 0;
	while (nPatches < BankPatches && Memory[nPatches * PatchBytes + PatchBytes - 1] >= 0)
		++nPatches;
	if (!nPatches)
		return "No patches at 02-00-00";

	Bank.Data.assign(nPatches * PatchBytes, 0);
	for (size_t k = 0; k < nPatches * PatchBytes; ++k)
		Bank.Data[k] = Memory[k] < 0 ? 0 : static_cast<uint8_t>(Memory[k] & 0x7F);

	for (const TCheck& Check : Checks)
		for (size_t p = 0; p < nPatches; ++p)
			if (Bank.Data[p * PatchBytes + Check.nBlock * Block + Check.nOffset] > Check.nMax)
				return "Parameter out of range";

	Bank.Names.clear();
	for (size_t p = 0; p < nPatches; ++p)
	{
		char Name[20];
		PatchName(&Bank.Data[p * PatchBytes], Name);
		Bank.Names.push_back(Name);
	}
	return nullptr;
}

void CD50Core::AddBank(TBank&& Bank)
{
	m_Banks.push_back(std::move(Bank));
	// První banka nahradí vestavěné presety
	if (m_Banks.size() == 1 && m_pEngine)
	{
		m_nBank = 0;
		m_nPatch = 0;
		AllSoundOff();
		ApplyPatch();
	}
}

size_t CD50Core::GetBankCount() const
{
	return m_Banks.empty() ? 1 : m_Banks.size();
}

const char* CD50Core::GetBankName() const
{
	return m_Banks.empty() ? "Presets" : m_Banks[m_nBank].Name.c_str();
}

bool CD50Core::SelectBank(size_t nBank)
{
	if (nBank >= GetBankCount())
		return false;
	if (nBank == m_nBank)
		return true;
	AllSoundOff();
	m_nBank = nBank;
	if (m_nPatch >= GetPatchCount())
		m_nPatch = 0;
	ApplyPatch();
	return true;
}

size_t CD50Core::GetPatchCount() const
{
	return m_Banks.empty() ? static_cast<size_t>(d5::kPresetCount) : m_Banks[m_nBank].Names.size();
}

const char* CD50Core::GetStructureName() const
{
	return StructureNames[Clamp(m_nStructure, 1, 7) - 1];
}

bool CD50Core::SelectPatch(size_t nPatch)
{
	if (nPatch >= GetPatchCount())
		return false;
	if (nPatch == m_nPatch)
		return true;
	AllSoundOff();
	m_nPatch = nPatch;
	ApplyPatch();
	return true;
}

void CD50Core::ApplyPatch()
{
	if (!m_pEngine)
		return;

	d5::PatchSpec Spec;
	if (!m_Banks.empty())
	{
		// Do dočasné oblasti a odtud: odtud hraje D-50 a sem míří editace SysEx
		const TBank& Bank = m_Banks[m_nBank];
		std::memcpy(m_Temp, &Bank.Data[m_nPatch * PatchBytes], PatchBytes);
		Spec = d5::patch_from_bytes(m_Temp, m_pPcm);
		std::snprintf(m_PatchName, sizeof(m_PatchName), "%s", Bank.Names[m_nPatch].c_str());

		// Reverb a chorus balance jsou parametry patche (PicoFaceD5 applyPatch)
		const uint8_t* pb = d5::patch_block(m_Temp, d5::kBlkPatch);
		const uint8_t* uc = d5::patch_block(m_Temp, d5::kBlkUpperCommon);
		m_nReverb = pb[31] > 100 ? 100 : pb[31];
		m_nChorus = uc[45] > 100 ? 100 : uc[45];
	}
	else
	{
		d5::Preset Preset = d5::preset(static_cast<int>(m_nPatch) % d5::kPresetCount);
		d5::preset_bind(Preset.spec, m_pPcm, Preset.pcm1, Preset.pcm2);
		Spec = Preset.spec;
		std::snprintf(m_PatchName, sizeof(m_PatchName), "%s", Preset.name);
		std::memset(m_Temp, 0, sizeof(m_Temp));
		m_nReverb = 30;
		m_nChorus = 50;
	}

	m_nBaseVolume = Spec.volume;
	m_bWholeMode = Spec.key_mode == d5::KeyMode::kWhole;
	// Změna patche ruší přepsání z CC 65/5 a RPN 0 (jako D-50)
	m_bPortaSwitch = Spec.upper.voice.porta_switch;
	m_nPortaTime = Spec.upper.voice.porta_time;
	m_nBendRange = Spec.bend_range;
	m_nToneBalance = -1;
	m_nChorusRate = -1;
	m_nStructure = Spec.upper.voice.structure;

	m_pEngine->Spec = Spec;
	m_pEngine->Patch.configure(Spec, static_cast<float>(EngineRate));
	ApplyTweaks();
}

// Knoby cutoff / resonance: posun TVF všech syntetických partials obou tónů
// (PCM partials D-50 TVF nemají). Živá editace jako SysEx, efekty se nečistí.
void CD50Core::ApplyTweaks()
{
	d5::PatchSpec Spec = m_pEngine->Spec;
	const float nCutoff = (m_nCutoff - 64) / 64.0f;
	const float nResonance = (m_nResonance - 64) / 64.0f;
	if (m_nCutoff != 64 || m_nResonance != 64)
	{
		d5::ToneSpec* const Tones[2] = {&Spec.upper, &Spec.lower};
		for (d5::ToneSpec* pTone : Tones)
			for (d5::SynthSpec& Synth : pTone->voice.synth)
			{
				Synth.cutoff = Clamp01(Synth.cutoff + nCutoff);
				Synth.resonance = Clamp01(Synth.resonance + nResonance);
			}
	}
	m_pEngine->Patch.reconfigure(Spec);
	ApplyLevels();
}

void CD50Core::ApplyLevels()
{
	d5::Patch& Patch = m_pEngine->Patch;
	Patch.set_volume(m_nBaseVolume * m_nVolume * 0.01f * m_nExpression / 127.0f);
	Patch.set_reverb_balance(m_nReverb * 0.01f);
	Patch.set_chorus_balance(m_nChorus * 0.01f);
	Patch.set_master_cents(0.0f);
	if (m_nToneBalance >= 0)
		Patch.set_tone_balance(m_nToneBalance * 0.01f);
	if (m_nChorusRate >= 0)
		Patch.set_chorus_rate(m_nChorusRate * 0.01f);
	Patch.set_porta(m_bPortaSwitch, m_nPortaTime);
}

void CD50Core::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	if (nNote > 127 || !m_pEngine)
		return;
	// Limit hlasů jako D5_Bridge: WHOLE 16, jinak 8 na tón (voices v mt32-pi.cfg)
	const int nLimit = m_bWholeMode ? m_nMaxNotes : (m_nMaxNotes + 1) / 2;
	if (m_nActiveNotes >= nLimit && !m_Held[nNote])
	{
		for (int n = 0; n < 128; ++n)
			if (m_Held[n])
			{
				m_pEngine->Patch.note_off(n);
				m_Held[n] = 0;
				--m_nActiveNotes;
				break;
			}
	}
	m_pEngine->Patch.note_on(nNote, nVelocity * (1.0f / 127.0f));
	if (!m_Held[nNote])
		++m_nActiveNotes;
	m_Held[nNote] = 1;
	m_Sustained[nNote] = 0;
}

void CD50Core::NoteOff(uint8_t nNote)
{
	if (nNote > 127 || !m_pEngine)
		return;
	// Při drženém pedálu se uvolnění klávesy jen zapamatuje
	if (m_bSustain && m_Held[nNote])
	{
		m_Sustained[nNote] = 1;
		return;
	}
	m_pEngine->Patch.note_off(nNote);
	if (m_Held[nNote])
	{
		m_Held[nNote] = 0;
		if (m_nActiveNotes > 0)
			--m_nActiveNotes;
	}
}

void CD50Core::SetSustain(bool bOn)
{
	if (m_bSustain == bOn)
		return;
	m_bSustain = bOn;
	if (bOn)
		return;
	for (int n = 0; n < 128; ++n)
	{
		if (!m_Sustained[n])
			continue;
		m_Sustained[n] = 0;
		m_pEngine->Patch.note_off(n);
		if (m_Held[n])
		{
			m_Held[n] = 0;
			if (m_nActiveNotes > 0)
				--m_nActiveNotes;
		}
	}
}

void CD50Core::AllSoundOff()
{
	if (!m_pEngine)
		return;
	m_bSustain = false;
	for (int n = 0; n < 128; ++n)
	{
		m_Sustained[n] = 0;
		if (m_Held[n])
		{
			m_pEngine->Patch.note_off(n);
			m_Held[n] = 0;
		}
	}
	m_nActiveNotes = 0;
}

void CD50Core::ControlChange(uint8_t nCC, uint8_t nValue)
{
	d5::Patch& Patch = m_pEngine->Patch;
	switch (nCC)
	{
		// Vlastní CC D-50 (tabulka v EPROM 0x4E33): 1, 5, 6, 7, 64, 65, 100, 101
		case 1:
			Patch.set_mod_wheel(nValue * (1.0f / 127.0f));
			break;
		case 5:
			m_nPortaTime = nValue * 100 / 127;
			Patch.set_porta(m_bPortaSwitch, m_nPortaTime);
			break;
		case 6:
			// RPN 0 = rozsah ohybu, jen MSB, nejvýš 12 půltónů (EPROM 0x4E72)
			if (m_nRpnMsb == 0 && m_nRpnLsb == 0)
				m_nBendRange = nValue > 12 ? 12 : nValue;
			break;
		case 7:
			m_nVolume = nValue * 100 / 127;
			ApplyLevels();
			break;
		case 64:
			SetSustain(nValue >= 64);
			break;
		case 65:
			m_bPortaSwitch = nValue >= 64;
			Patch.set_porta(m_bPortaSwitch, m_nPortaTime);
			break;
		case 100:
			m_nRpnLsb = nValue;
			break;
		case 101:
			m_nRpnMsb = nValue;
			break;

		// Navíc (ne originál D-50): bank select, expression, balance, efekty, TVF
		case 0:
			m_nBankSelect = nValue;
			break;
		case 8:
			m_nToneBalance = nValue * 100 / 127;
			Patch.set_tone_balance(m_nToneBalance * 0.01f);
			break;
		case 11:
			m_nExpression = nValue;
			ApplyLevels();
			break;
		case 12:
			Patch.set_reverb_type(nValue * 32 / 128);
			break;
		case 71:
			m_nResonance = nValue;
			ApplyTweaks();
			break;
		case 74:
			m_nCutoff = nValue;
			ApplyTweaks();
			break;
		case 76:
			m_nChorusRate = nValue * 100 / 127;
			Patch.set_chorus_rate(m_nChorusRate * 0.01f);
			break;
		case 91:
			m_nReverb = nValue * 100 / 127;
			ApplyLevels();
			break;
		case 93:
			m_nChorus = nValue * 100 / 127;
			ApplyLevels();
			break;
		case 120:
		case 123:
			AllSoundOff();
			break;
		case 121:
			m_nVolume = 100;
			m_nExpression = 127;
			m_nCutoff = m_nResonance = 64;
			Patch.set_mod_wheel(0.0f);
			Patch.set_aftertouch(0.0f);
			Patch.set_bend_semis(0.0f);
			SetSustain(false);
			ApplyTweaks();
			break;
		default:
			break;
	}
}

void CD50Core::ShortMessage(uint32_t nMessage)
{
	if (!m_pEngine)
		return;
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		ControlChange(121, 0);
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;
	if (m_nChannel >= 0 && (nStatus & 0x0F) != m_nChannel)
		return;

	switch (nStatus & 0xF0)
	{
		case 0x80:
			NoteOff(nData1);
			break;
		case 0x90:
			if (nData2)
				NoteOn(nData1, nData2);
			else
				NoteOff(nData1);
			break;
		case 0xB0:
			ControlChange(nData1, nData2);
			break;
		case 0xC0:
			// Bank select (CC 0) vybere banku = soubor .syx, program patch 1-64
			if (m_nBankSelect < GetBankCount())
				SelectBank(m_nBankSelect);
			SelectPatch(nData1);
			break;
		case 0xD0:
			m_pEngine->Patch.set_aftertouch(nData1 * (1.0f / 127.0f));
			break;
		case 0xE0:
		{
			const int nBend = (nData1 | nData2 << 7) - 8192;
			m_pEngine->Patch.set_bend_semis(nBend / 8192.0f * m_nBendRange);
			break;
		}
		default:
			break;
	}
}

void CD50Core::WriteTemp(size_t nOffset, const uint8_t* pData, size_t nSize)
{
	if (nOffset >= PatchBytes || !nSize)
		return;
	if (nOffset + nSize > PatchBytes)
		nSize = PatchBytes - nOffset;
	for (size_t k = 0; k < nSize; ++k)
		m_Temp[nOffset + k] = pData[k] & 0x7F;

	const d5::PatchSpec Spec = d5::patch_from_bytes(m_Temp, m_pPcm);
	const uint8_t* pb = d5::patch_block(m_Temp, d5::kBlkPatch);
	const uint8_t* uc = d5::patch_block(m_Temp, d5::kBlkUpperCommon);
	m_nReverb = pb[31] > 100 ? 100 : pb[31];
	m_nChorus = uc[45] > 100 ? 100 : uc[45];
	m_nBaseVolume = Spec.volume;
	m_bWholeMode = Spec.key_mode == d5::KeyMode::kWhole;
	m_nBendRange = Spec.bend_range;
	m_nStructure = Spec.upper.voice.structure;
	// Zápis do názvu (blok patche, bajty 0-17) přejmenuje hraný patch
	if (nOffset < 6 * Block + 18 && nOffset + nSize > 6 * Block)
		PatchName(m_Temp, m_PatchName);

	m_pEngine->Spec = Spec;
	ApplyTweaks();
}

void CD50Core::WriteStored(uint32_t nOffset, const uint8_t* pData, size_t nSize)
{
	// Paměť patchů = RAM kopie hrané banky (nepřežije restart); bez banky se ignoruje
	if (m_Banks.empty())
		return;
	TBank& Bank = m_Banks[m_nBank];
	while (nSize > 0)
	{
		const size_t nSlot = nOffset / PatchBytes;
		const size_t nInSlot = nOffset % PatchBytes;
		if (nSlot >= Bank.Names.size())
			return;
		size_t n = PatchBytes - nInSlot;
		if (n > nSize)
			n = nSize;
		for (size_t k = 0; k < n; ++k)
			Bank.Data[nSlot * PatchBytes + nInSlot + k] = pData[k] & 0x7F;
		char Name[20];
		PatchName(&Bank.Data[nSlot * PatchBytes], Name);
		Bank.Names[nSlot] = Name;
		if (nSlot == m_nPatch)
			WriteTemp(nInSlot, pData, n);
		nOffset += n;
		pData += n;
		nSize -= n;
	}
}

void CD50Core::SysEx(const uint8_t* pData, size_t nSize)
{
	if (!m_pEngine || nSize < 10 || pData[0] != 0xF0 || pData[nSize - 1] != 0xF7)
		return;
	if (pData[1] != RolandID || pData[3] != D50ID || pData[4] != DT1)
		return;
	const uint32_t nAddress = (pData[5] & 0x7F) << 14 | (pData[6] & 0x7F) << 7 | (pData[7] & 0x7F);
	const size_t nBody = nSize - 10;
	if (RolandChecksum(nAddress, pData + 8, nBody) != pData[nSize - 2])
		return;
	if (nAddress < TempBase + PatchBytes)
		WriteTemp(nAddress - TempBase, pData + 8, nBody);
	else if (nAddress >= PatchBase)
		WriteStored(nAddress - PatchBase, pData + 8, nBody);
}

void CD50Core::Render(float* pOut, size_t nFrames)
{
	if (!m_pEngine)
	{
		std::memset(pOut, 0, nFrames * 2 * sizeof(float));
		return;
	}
	d5::Patch& Patch = m_pEngine->Patch;
	for (size_t i = 0; i < nFrames; ++i)
	{
		// Nové vzorky enginu (32 kHz) podle fáze převzorkování
		while (m_nPhase >= 1.0)
		{
			m_nPhase -= 1.0;
			for (int k = 0; k < 3; ++k)
			{
				m_History[k][0] = m_History[k + 1][0];
				m_History[k][1] = m_History[k + 1][1];
			}
			Patch.next_stereo(m_History[3][0], m_History[3][1]);
		}
		const float t = static_cast<float>(m_nPhase);
		pOut[2 * i] = Hermite(m_History[0][0], m_History[1][0], m_History[2][0], m_History[3][0], t);
		pOut[2 * i + 1] = Hermite(m_History[0][1], m_History[1][1], m_History[2][1], m_History[3][1], t);
		m_nPhase += m_nStep;
	}
}

unsigned CD50Core::GetActiveVoices() const
{
	return m_pEngine ? static_cast<unsigned>(m_pEngine->Patch.voices_sounding()) : 0;
}

void CD50Core::SetMaxVoices(int nVoices)
{
	m_nMaxNotes = Clamp(nVoices, 1, 16);
}

bool CD50Core::ShedVoice()
{
	return m_pEngine && m_pEngine->Patch.shed_voice();
}

int CD50Core::GetReverbType() const
{
	return m_pEngine ? m_pEngine->Patch.reverb_type() : 0;
}
