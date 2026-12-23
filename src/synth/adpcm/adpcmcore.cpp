//
// adpcmcore.cpp
//
// ACRSynth: engine ADPCM – sady ROM, mapování not na fráze, hlasy nad
// instancemi čipů z MAME, převzorkování, bit crush a filtr. Viz adpcmcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/adpcm/adpcmcore.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace
{
	constexpr float Pi = 3.14159265358979f;

	// newlib v kernelu (C++14) nemá std::exp2
	inline float Exp2(float x) { return std::pow(2.0f, x); }

	// Výchozí hodnoty čipů (takt / kmitočet vzorků, šířka DAC, pořadí půlbajtů)
	struct TChipInfo
	{
		const char* pKey;
		const char* pName;
		uint32_t nClock;   // OKIM6295, uPD7759
		uint32_t nRate;    // čipy bez tabulky
		int nBits;
		bool bLowFirst;
	};

	const TChipInfo ChipInfo[] = {
		{"okim6295", "OKIM6295", 1000000, 0, 12, false},
		{"upd7759", "uPD7759", 640000, 0, 9, false},
		{"msm5205", "MSM5205", 384000, 8000, 10, false},
		{"msm6258", "MSM6258", 8000000, 15625, 12, true},
		{"ymz280b", "YMZ280B", 16934400, 16000, 16, false},
		{"k053260", "K053260", 3579545, 16000, 8, true},
		{"k053260pcm", "K053260 PCM", 3579545, 16000, 8, true},
		{"segapcm", "SegaPCM", 15625000, 15625, 8, false},
	};
	static_assert(sizeof(ChipInfo) / sizeof(ChipInfo[0]) == static_cast<size_t>(TAdpcmChip::Count), "ChipInfo");

	const TChipInfo& Info(TAdpcmChip Chip) { return ChipInfo[static_cast<unsigned>(Chip)]; }

	const char* const PresetNames[CAdpcmCore::NumPresets] = {"Phrases from C1", "Phrase = note", "Pitched phrase", "Sample map"};

	bool EqualsNoCase(const char* a, const char* b)
	{
		while (*a && *b)
			if (tolower(static_cast<unsigned char>(*a++)) != tolower(static_cast<unsigned char>(*b++)))
				return false;
		return *a == *b;
	}

	std::string Trim(const std::string& s)
	{
		size_t b = 0, e = s.size();
		while (b < e && isspace(static_cast<unsigned char>(s[b])))
			++b;
		while (e > b && isspace(static_cast<unsigned char>(s[e - 1])))
			--e;
		return s.substr(b, e - b);
	}

	// Číslo desítkově nebo 0x…; false při chybě
	bool ParseNumber(const std::string& s, uint32_t& nValue)
	{
		if (s.empty())
			return false;
		char* pEnd = nullptr;
		const unsigned long n = strtoul(s.c_str(), &pEnd, 0);
		if (!pEnd || *pEnd)
			return false;
		nValue = static_cast<uint32_t>(n);
		return true;
	}

	// Řádky textu bez komentářů (# nebo ;) a prázdných řádků
	std::vector<std::string> Lines(const char* pText)
	{
		std::vector<std::string> Result;
		if (!pText)
			return Result;
		std::string Line;
		for (const char* p = pText;; ++p)
		{
			if (*p == '\n' || *p == '\r' || !*p)
			{
				const size_t nComment = Line.find_first_of("#;");
				if (nComment != std::string::npos)
					Line.resize(nComment);
				Line = Trim(Line);
				if (!Line.empty())
					Result.push_back(Line);
				Line.clear();
				if (!*p)
					break;
			}
			else
				Line += *p;
		}
		return Result;
	}

	std::vector<std::string> Words(const std::string& Line)
	{
		std::vector<std::string> Result;
		size_t i = 0;
		while (i < Line.size())
		{
			while (i < Line.size() && isspace(static_cast<unsigned char>(Line[i])))
				++i;
			const size_t nStart = i;
			while (i < Line.size() && !isspace(static_cast<unsigned char>(Line[i])))
				++i;
			if (i > nStart)
				Result.push_back(Line.substr(nStart, i - nStart));
		}
		return Result;
	}

	CAdpcmStream::TFormat StreamFormat(TAdpcmChip Chip)
	{
		switch (Chip)
		{
			case TAdpcmChip::MSM6258: return CAdpcmStream::MSM6258;
			case TAdpcmChip::YMZ280B: return CAdpcmStream::YMZ280B;
			case TAdpcmChip::K053260: return CAdpcmStream::K053260;
			case TAdpcmChip::K053260PCM: return CAdpcmStream::K053260_PCM;
			case TAdpcmChip::SegaPCM: return CAdpcmStream::SEGAPCM;
			default: return CAdpcmStream::MSM5205;
		}
	}

	constexpr unsigned MaxSamples = 256;
	constexpr size_t PaddingRun = 256; // výplň mezi vzorky (stejné bajty)
	constexpr size_t MinSampleBytes = 32;
}

// ---------------------------------------------------------------------------
// CAdpcmRomSet
// ---------------------------------------------------------------------------

CAdpcmRomSet::CAdpcmRomSet()
	: m_Chip(TAdpcmChip::OKIM6295),
	  m_bChipSet(false),
	  m_nClock(0),
	  m_bPin7High(true),
	  m_nRate(0),
	  m_nBits(0),
	  m_bLowNibbleFirst(false),
	  m_bNibbleSet(false),
	  m_nBanks(1),
	  m_bNoteMap(false)
{
}

const char* CAdpcmRomSet::GetChipName(TAdpcmChip Chip)
{
	return Chip < TAdpcmChip::Count ? Info(Chip).pName : "";
}

bool CAdpcmRomSet::ParseChipName(const char* pName, TAdpcmChip& Chip)
{
	for (unsigned i = 0; i < static_cast<unsigned>(TAdpcmChip::Count); ++i)
		if (EqualsNoCase(pName, ChipInfo[i].pKey) || EqualsNoCase(pName, ChipInfo[i].pName))
		{
			Chip = static_cast<TAdpcmChip>(i);
			return true;
		}
	// Aliasy: MSM6585 se dekóduje jako MSM5205, YMZ280B-F apod.
	if (EqualsNoCase(pName, "msm6585"))
	{
		Chip = TAdpcmChip::MSM5205;
		return true;
	}
	return false;
}

bool CAdpcmRomSet::ParseSetText(const char* pText, std::string& Error)
{
	for (const std::string& Line : Lines(pText))
	{
		const size_t nEq = Line.find('=');
		if (nEq == std::string::npos)
		{
			Error = "set.txt: expected key=value: " + Line;
			return false;
		}
		const std::string Key = Trim(Line.substr(0, nEq));
		const std::string Value = Trim(Line.substr(nEq + 1));
		uint32_t n = 0;

		if (EqualsNoCase(Key.c_str(), "chip"))
		{
			if (!ParseChipName(Value.c_str(), m_Chip))
			{
				Error = "set.txt: unknown chip " + Value;
				return false;
			}
			m_bChipSet = true;
		}
		else if (EqualsNoCase(Key.c_str(), "name"))
			m_Name = Value;
		else if (EqualsNoCase(Key.c_str(), "rom"))
			m_RomFiles.push_back(Value);
		else if (EqualsNoCase(Key.c_str(), "nibble"))
		{
			m_bLowNibbleFirst = EqualsNoCase(Value.c_str(), "low");
			m_bNibbleSet = true;
		}
		else if (EqualsNoCase(Key.c_str(), "pin7"))
			m_bPin7High = !(EqualsNoCase(Value.c_str(), "low") || Value == "0");
		else if (ParseNumber(Value, n))
		{
			if (EqualsNoCase(Key.c_str(), "clock"))
				m_nClock = n;
			else if (EqualsNoCase(Key.c_str(), "rate"))
				m_nRate = n;
			else if (EqualsNoCase(Key.c_str(), "bits"))
				m_nBits = static_cast<int>(n);
			// neznámé klíče se přeskočí (budoucí rozšíření)
		}
	}
	return true;
}

bool CAdpcmRomSet::Finalize(const char* pSamplesText, std::string& Error)
{
	if (m_Rom.empty())
	{
		Error = "no ROM data";
		return false;
	}

	const bool bSamples = pSamplesText && !Lines(pSamplesText).empty();
	if (!m_bChipSet)
	{
		// Bez set.txt: hlavička uPD7759, samples.txt = MSM5205, tabulka MSM6295
		CUpd7759 Upd;
		Upd.set_rom(m_Rom.data(), m_Rom.size(), 0);
		if (Upd.last_sample() >= 0)
			m_Chip = TAdpcmChip::UPD7759;
		else if (bSamples)
			m_Chip = TAdpcmChip::MSM5205;
		else
		{
			// Tabulka MSM6295: aspoň polovina nenulových položek platná
			COkim6295 Oki;
			Oki.set_rom(m_Rom.data(), m_Rom.size(), 0);
			const size_t nWindow = m_Rom.size() < COkim6295::ADDRESS_SPACE ? m_Rom.size() : COkim6295::ADDRESS_SPACE;
			unsigned nValid = 0, nUsed = 0;
			for (int i = 0; i < 128; ++i)
			{
				uint32_t nStart, nStop;
				const bool bValid = Oki.phrase(i, nStart, nStop);
				bool bZero = true;
				for (unsigned b = 0; b < 6 && 8u * i + b < m_Rom.size(); ++b)
					bZero = bZero && m_Rom[8 * i + b] == 0;
				if (bZero)
					continue;
				++nUsed;
				if (bValid && nStart >= 0x400 && nStop < nWindow)
					++nValid;
			}
			m_Chip = nValid > 0 && 2 * nValid >= nUsed ? TAdpcmChip::OKIM6295 : TAdpcmChip::MSM5205;
		}
	}

	const TChipInfo& Chip = Info(m_Chip);
	if (!m_nClock)
		m_nClock = Chip.nClock;
	if (!m_nRate)
		m_nRate = Chip.nRate;
	if (!m_nBits)
		m_nBits = Chip.nBits;
	if (!m_bNibbleSet || m_Chip == TAdpcmChip::K053260)
		m_bLowNibbleFirst = Chip.bLowFirst;
	if (m_Chip == TAdpcmChip::MSM5205 && (m_nBits < 4 || m_nBits > 12))
		m_nBits = 10;
	if (m_Chip == TAdpcmChip::MSM6258 && m_nBits != 10)
		m_nBits = 12;

	m_Samples.clear();
	m_bNoteMap = false;
	if (HasTable())
		return ScanTables() || (Error = m_Chip == TAdpcmChip::UPD7759 ? "no uPD7759 header" : "no OKIM6295 phrases", false);

	if (bSamples)
	{
		if (!ParseSamples(pSamplesText, Error))
			return false;
	}
	else
		AutoSplit();
	if (m_Samples.empty())
	{
		Error = "no samples found";
		return false;
	}

	m_nBanks = 1;
	m_Phrases.assign(1, std::vector<uint8_t>());
	for (unsigned i = 0; i < m_Samples.size(); ++i)
		m_Phrases[0].push_back(static_cast<uint8_t>(i));
	return true;
}

bool CAdpcmRomSet::ScanTables()
{
	const size_t nWindow = m_Chip == TAdpcmChip::UPD7759 ? CUpd7759::ADDRESS_SPACE : COkim6295::ADDRESS_SPACE;
	m_nBanks = static_cast<unsigned>((m_Rom.size() + nWindow - 1) / nWindow);
	if (m_nBanks < 1)
		m_nBanks = 1;
	m_Phrases.assign(m_nBanks, std::vector<uint8_t>());

	unsigned nTotal = 0;
	for (unsigned b = 0; b < m_nBanks; ++b)
	{
		const size_t nOffset = GetBankOffset(b);
		if (m_Chip == TAdpcmChip::UPD7759)
		{
			CUpd7759 Upd;
			Upd.set_rom(m_Rom.data(), m_Rom.size(), nOffset);
			const int nLast = Upd.last_sample();
			for (int i = 0; i <= nLast; ++i)
				m_Phrases[b].push_back(static_cast<uint8_t>(i));
		}
		else
		{
			COkim6295 Oki;
			Oki.set_rom(m_Rom.data(), m_Rom.size(), nOffset);
			for (int i = 0; i < 128; ++i)
			{
				uint32_t nStart, nStop;
				if (Oki.phrase(i, nStart, nStop) && nOffset + nStop < m_Rom.size())
					m_Phrases[b].push_back(static_cast<uint8_t>(i));
			}
		}
		nTotal += static_cast<unsigned>(m_Phrases[b].size());
	}
	return nTotal > 0;
}

size_t CAdpcmRomSet::GetBankOffset(unsigned nBank) const
{
	if (nBank >= m_nBanks)
		nBank = 0;
	const size_t nWindow = m_Chip == TAdpcmChip::UPD7759 ? CUpd7759::ADDRESS_SPACE : COkim6295::ADDRESS_SPACE;
	return HasTable() ? nBank * nWindow : 0;
}

unsigned CAdpcmRomSet::GetPhraseCount() const
{
	unsigned n = 0;
	for (const auto& Bank : m_Phrases)
		n += static_cast<unsigned>(Bank.size());
	return n;
}

double CAdpcmRomSet::GetChipRate() const
{
	if (m_Chip == TAdpcmChip::OKIM6295)
		return COkim6295::sample_rate(m_nClock, m_bPin7High);
	if (m_Chip == TAdpcmChip::UPD7759)
		return m_nClock;
	return m_nRate;
}

bool CAdpcmRomSet::ParseSamples(const char* pText, std::string& Error)
{
	// offset délka [nota|-] [kmitočet|-] [název…]
	for (const std::string& Line : Lines(pText))
	{
		const std::vector<std::string> W = Words(Line);
		uint32_t nOffset = 0, nLength = 0, nValue = 0;
		if (W.size() < 2 || !ParseNumber(W[0], nOffset) || !ParseNumber(W[1], nLength))
		{
			Error = "samples.txt: expected offset and length: " + Line;
			return false;
		}
		if (nOffset >= m_Rom.size() || nLength == 0)
			continue;
		TSample Sample = {nOffset, nOffset + nLength, -1, 0, std::string()};
		if (Sample.nEnd > m_Rom.size())
			Sample.nEnd = static_cast<uint32_t>(m_Rom.size());
		if (W.size() > 2 && W[2] != "-" && ParseNumber(W[2], nValue) && nValue < 128)
		{
			Sample.nNote = static_cast<int>(nValue);
			m_bNoteMap = true;
		}
		if (W.size() > 3 && W[3] != "-" && ParseNumber(W[3], nValue))
			Sample.nRate = nValue;
		for (size_t i = 4; i < W.size(); ++i)
			Sample.Name += (i > 4 ? " " : "") + W[i];
		m_Samples.push_back(Sample);
		if (m_Samples.size() >= MaxSamples)
			break;
	}
	return true;
}

void CAdpcmRomSet::AutoSplit()
{
	// Úseky mezi výplní: běh >= PaddingRun stejných bajtů (0x00, 0x80, 0x88, 0xFF…)
	const size_t nSize = m_Rom.size();
	size_t nStart = 0, i = 0;
	while (i < nSize && m_Samples.size() < MaxSamples)
	{
		size_t nRun = 1;
		while (i + nRun < nSize && m_Rom[i + nRun] == m_Rom[i])
			++nRun;
		if (nRun >= PaddingRun || i + nRun >= nSize)
		{
			const size_t nEnd = nRun >= PaddingRun ? i : nSize;
			if (nEnd > nStart + MinSampleBytes)
				m_Samples.push_back({static_cast<uint32_t>(nStart), static_cast<uint32_t>(nEnd), -1, 0, std::string()});
			nStart = i + nRun;
		}
		i += nRun;
	}
}

// ---------------------------------------------------------------------------
// CAdpcmCore
// ---------------------------------------------------------------------------

CAdpcmCore::CAdpcmCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_nVoices(8),
	  m_pSet(nullptr),
	  m_nChannel(0),
	  m_bLinear(false),
	  m_Voices(),
	  m_nAgeCounter(0),
	  m_nPreset(PresetFromC1),
	  m_nBank(0),
	  m_nPhraseShift(0),
	  m_nPitchedPhrase(0),
	  m_nLastPhrase(-1),
	  m_fVolume(1.0f),
	  m_fExpression(1.0f),
	  m_fPitchBend(0.0f),
	  m_fRate(0.0f),
	  m_nCrushBits(0),
	  m_nAttack(0),
	  m_nRelease(0),
	  m_nDefaultRelease(0),
	  m_nCutoff(127),
	  m_nDefaultCutoff(127),
	  m_bFilter(false),
	  m_fFilterF(0.0f),
	  m_fFilterQ(1.0f),
	  m_fLow(0.0f),
	  m_fBand(0.0f)
{
}

bool CAdpcmCore::Initialize(unsigned nVoices)
{
	m_nVoices = nVoices < 1 ? 1 : nVoices > MaxVoices ? MaxVoices : nVoices;
	AllSoundOff();
	ResetControllers();
	return true;
}

void CAdpcmCore::SetRomSet(const CAdpcmRomSet* pSet)
{
	m_pSet = pSet;
	m_nBank = 0;
	m_nLastPhrase = -1;
	if (m_nPreset >= GetPresetCount())
		m_nPreset = PresetFromC1;
	ApplyBank();
	AllSoundOff();
}

void CAdpcmCore::ApplyBank()
{
	const uint8_t* pRom = m_pSet ? m_pSet->GetRom() : nullptr;
	const size_t nSize = m_pSet ? m_pSet->GetRomSize() : 0;
	const size_t nOffset = m_pSet ? m_pSet->GetBankOffset(m_nBank) : 0;
	for (COkim6295& Oki : m_Oki)
	{
		Oki.set_rom(pRom, nSize, nOffset);
		Oki.reset();
	}
	for (CUpd7759& Upd : m_Upd)
	{
		Upd.set_rom(pRom, nSize, nOffset);
		Upd.device_reset();
	}
}

void CAdpcmCore::SetFilterHz(unsigned nHz)
{
	// 0 = vypnuto (CC 74 = 127), jinak 100 Hz * 2^(v / 126 * 7,5)
	if (!nHz)
		m_nDefaultCutoff = 127;
	else
	{
		const float v = std::log(nHz / 100.0f) / std::log(2.0f) / 7.5f * 126.0f;
		m_nDefaultCutoff = static_cast<uint8_t>(v < 0.0f ? 0.0f : v > 126.0f ? 126.0f : v + 0.5f);
	}
	m_nCutoff = m_nDefaultCutoff;
	UpdateFilter();
}

void CAdpcmCore::SetRelease(unsigned nValue)
{
	m_nDefaultRelease = static_cast<uint8_t>(nValue > 127 ? 127 : nValue);
	m_nRelease = m_nDefaultRelease;
}

void CAdpcmCore::UpdateFilter()
{
	m_bFilter = m_nCutoff < 127;
	if (!m_bFilter)
	{
		m_fLow = m_fBand = 0.0f;
		return;
	}
	float fHz = 100.0f * Exp2(m_nCutoff / 126.0f * 7.5f);
	if (fHz > 0.45f * m_nSampleRate)
		fHz = 0.45f * m_nSampleRate;
	// SVF s lichoběžníkovou integrací (stabilní až k Nyquistovi), Q = 0,707
	m_fFilterF = std::tan(Pi * fHz / m_nSampleRate);
	m_fFilterQ = 1.41421356f;
}

void CAdpcmCore::ResetControllers()
{
	m_fVolume = 1.0f;
	m_fExpression = 1.0f;
	m_fPitchBend = 0.0f;
	m_fRate = 0.0f;
	m_nCrushBits = 0;
	m_nAttack = 0;
	m_nRelease = m_nDefaultRelease;
	m_nCutoff = m_nDefaultCutoff;
	m_nPhraseShift = 0;
	m_nPitchedPhrase = 0;
	UpdateFilter();
}

void CAdpcmCore::AllSoundOff()
{
	for (unsigned i = 0; i < MaxVoices; ++i)
	{
		if (m_Voices[i].bActive)
			StopVoice(i);
		m_Voices[i].bActive = false;
	}
	m_fLow = m_fBand = 0.0f;
}

size_t CAdpcmCore::GetPresetCount() const
{
	return m_pSet && m_pSet->HasNoteMap() ? NumPresets : NumPresets - 1;
}

bool CAdpcmCore::SetPreset(unsigned nPreset)
{
	if (nPreset >= GetPresetCount())
		return false;
	m_nPreset = nPreset;
	return true;
}

const char* CAdpcmCore::GetPresetName(unsigned nPreset)
{
	return nPreset < NumPresets ? PresetNames[nPreset] : "";
}

unsigned CAdpcmCore::GetActiveVoices() const
{
	unsigned n = 0;
	for (unsigned i = 0; i < m_nVoices; ++i)
		n += m_Voices[i].bActive;
	return n;
}

void CAdpcmCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	if (nStatus == 0xFF)
	{
		// reset (GM / GS reset ze SysEx)
		AllSoundOff();
		ResetControllers();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;
	const uint8_t nChannel = nStatus & 0x0F;
	if (m_nChannel >= 1 && m_nChannel <= 16 && nChannel != m_nChannel - 1)
		return;

	switch (nStatus & 0xF0)
	{
		case 0x90:
			// Note On s velocity 0 = Note Off
			if (nData2)
				NoteOn(nChannel, nData1, nData2);
			else
				NoteOff(nChannel, nData1);
			break;
		case 0x80:
			NoteOff(nChannel, nData1);
			break;
		case 0xB0:
			ControlChange(nData1, nData2);
			break;
		case 0xC0:
			SetPreset(static_cast<unsigned>(nData1 % GetPresetCount()));
			break;
		case 0xE0:
			m_fPitchBend = ((nData2 << 7 | nData1) - 8192) / 8192.0f * 2.0f;
			break;
		default:
			break;
	}
}

void CAdpcmCore::ControlChange(uint8_t nCC, uint8_t nValue)
{
	switch (nCC)
	{
		case 7: m_fVolume = (nValue / 127.0f) * (nValue / 127.0f); break;
		case 11: m_fExpression = (nValue / 127.0f) * (nValue / 127.0f); break;
		case 72: m_nRelease = nValue; break;
		case 73: m_nAttack = nValue; break;
		case 74:
			m_nCutoff = nValue;
			UpdateFilter();
			break;
		case 76: m_fRate = (nValue - 64) / 64.0f; break;
		case 77: m_nCrushBits = nValue ? 12 - nValue * 8 / 127 : 0; break;
		case 102: m_nPhraseShift = nValue - 64; break;
		case 103:
			if (m_pSet && m_pSet->GetBankCount() > 1)
			{
				const unsigned nBank = nValue % m_pSet->GetBankCount();
				if (nBank != m_nBank)
				{
					// Přepnutí banky zastaví hrající fráze (jako reset čipu po přepnutí ve hrách)
					AllSoundOff();
					m_nBank = nBank;
					ApplyBank();
				}
			}
			break;
		case 104: m_nPitchedPhrase = nValue; break;
		case 120:
		case 123:
			AllSoundOff();
			break;
		case 121: ResetControllers(); break;
		default: break;
	}
}

int CAdpcmCore::MapNote(uint8_t nNote, float& fPitch) const
{
	fPitch = 1.0f;
	if (!m_pSet)
		return -1;
	const std::vector<uint8_t>& Phrases = m_pSet->GetPhrases(m_nBank);
	if (Phrases.empty())
		return -1;

	if (m_nPreset == PresetPitched)
	{
		fPitch = Exp2((nNote - 60) / 12.0f);
		return Phrases[m_nPitchedPhrase % Phrases.size()];
	}
	if (m_nPreset == PresetSampleMap)
	{
		const auto& Samples = m_pSet->GetSamples();
		for (size_t i = 0; i < Samples.size(); ++i)
			if (Samples[i].nNote == nNote)
				return static_cast<int>(i);
		return -1;
	}

	// Čísla frází doslova: MSM6295 od 1 (fráze 0 bývá prázdná), ostatní od 0
	const int nBase = m_pSet->GetChip() == TAdpcmChip::OKIM6295 ? 1 : 0;
	const int nPhrase = (m_nPreset == PresetNoteNumber ? nNote : nBase + nNote - 24) + m_nPhraseShift;
	for (uint8_t n : Phrases)
		if (n == nPhrase)
			return nPhrase;
	return -1;
}

void CAdpcmCore::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	float fPitch;
	const int nPhrase = MapNote(nNote, fPitch);
	if (nPhrase < 0)
		return;

	// Stejná nota znovu = stejný hlas (retrigger), jinak volný, jinak nejstarší
	unsigned nVoice = m_nVoices;
	for (unsigned i = 0; i < m_nVoices && nVoice == m_nVoices; ++i)
		if (m_Voices[i].bActive && m_Voices[i].nNote == nNote && m_Voices[i].nChannel == nChannel)
			nVoice = i;
	for (unsigned i = 0; i < m_nVoices && nVoice == m_nVoices; ++i)
		if (!m_Voices[i].bActive)
			nVoice = i;
	if (nVoice == m_nVoices)
	{
		nVoice = 0;
		for (unsigned i = 1; i < m_nVoices; ++i)
			if (m_Voices[i].nAge < m_Voices[nVoice].nAge)
				nVoice = i;
	}

	TVoice& Voice = m_Voices[nVoice];
	if (Voice.bActive)
		StopVoice(nVoice);
	Voice.nNote = nNote;
	Voice.nChannel = nChannel;
	Voice.nAge = ++m_nAgeCounter;
	Voice.fPitch = fPitch;
	Voice.fPhase = 1.0; // první vzorek čipu hned
	Voice.fPrev = Voice.fCur = 0.0f;
	Voice.bReleasing = false;
	if (m_nAttack)
	{
		Voice.fEnv = 0.0f;
		Voice.fEnvStep = 1.0f / (0.001f * Exp2(m_nAttack / 127.0f * 10.0f) * m_nSampleRate);
	}
	else
	{
		Voice.fEnv = 1.0f;
		Voice.fEnvStep = 0.0f;
	}
	Voice.bActive = StartVoice(nVoice, nPhrase, nVelocity);
	m_nLastPhrase = nPhrase;
}

bool CAdpcmCore::StartVoice(unsigned nVoice, int nPhrase, uint8_t nVelocity)
{
	TVoice& Voice = m_Voices[nVoice];
	const float fVelocity = nVelocity / 127.0f;
	Voice.fGain = fVelocity * fVelocity;
	Voice.fSrcRate = m_pSet->GetChipRate();

	switch (m_pSet->GetChip())
	{
		case TAdpcmChip::OKIM6295:
		{
			// Útlum čipu po ~3 dB podle velocity (40 log10 v), zbytek je 1
			const float fdB = 40.0f * std::log10(fVelocity);
			int nAtt = static_cast<int>(-fdB / 3.0f + 0.5f);
			nAtt = nAtt < 0 ? 0 : nAtt > 8 ? 8 : nAtt;
			Voice.fGain = 1.0f;
			COkim6295& Oki = m_Oki[nVoice / COkim6295::OKIM6295_VOICES];
			const int v = nVoice % COkim6295::OKIM6295_VOICES;
			// Příkazy jako od CPU hry: stop hlasu, číslo fráze, hlas + útlum
			Oki.write(static_cast<uint8_t>((1 << v) << 3));
			Oki.write(static_cast<uint8_t>(0x80 | nPhrase));
			Oki.write(static_cast<uint8_t>((0x10 << v) | nAtt));
			return Oki.playing(v);
		}

		case TAdpcmChip::UPD7759:
		{
			CUpd7759& Upd = m_Upd[nVoice];
			Upd.reset_w(0);
			Upd.reset_w(1);
			Upd.port_w(static_cast<uint8_t>(nPhrase));
			Upd.start_w(0);
			Upd.start_w(1);
			return !Upd.busy_r();
		}

		default:
		{
			const CAdpcmRomSet::TSample& Sample = m_pSet->GetSamples()[nPhrase];
			if (Sample.nRate)
				Voice.fSrcRate = Sample.nRate;
			Voice.Stream.start(m_pSet->GetRom(), m_pSet->GetRomSize(), Sample.nStart, Sample.nEnd, StreamFormat(m_pSet->GetChip()),
			                   m_pSet->GetBits(), m_pSet->GetLowNibbleFirst());
			return Voice.Stream.playing();
		}
	}
}

void CAdpcmCore::StopVoice(unsigned nVoice)
{
	if (!m_pSet)
		return;
	switch (m_pSet->GetChip())
	{
		case TAdpcmChip::OKIM6295:
			m_Oki[nVoice / COkim6295::OKIM6295_VOICES].write(static_cast<uint8_t>((1 << (nVoice % COkim6295::OKIM6295_VOICES)) << 3));
			break;
		case TAdpcmChip::UPD7759:
			m_Upd[nVoice].reset_w(0);
			m_Upd[nVoice].reset_w(1);
			break;
		default:
			m_Voices[nVoice].Stream.stop();
			break;
	}
}

bool CAdpcmCore::VoicePlaying(unsigned nVoice) const
{
	switch (m_pSet->GetChip())
	{
		case TAdpcmChip::OKIM6295: return m_Oki[nVoice / COkim6295::OKIM6295_VOICES].playing(nVoice % COkim6295::OKIM6295_VOICES);
		case TAdpcmChip::UPD7759: return !m_Upd[nVoice].busy_r();
		default: return m_Voices[nVoice].Stream.playing();
	}
}

float CAdpcmCore::ReleaseStep() const
{
	// 0 = one-shot; v presetu Pitched aspoň 10 ms
	float fTime = 0.010f;
	if (m_nRelease)
		fTime = 0.005f * Exp2(m_nRelease / 127.0f * 9.0f);
	return -1.0f / (fTime * m_nSampleRate);
}

void CAdpcmCore::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	if (!m_nRelease && m_nPreset != PresetPitched)
		return; // one-shot jako u automatu: fráze dohraje
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (Voice.bActive && !Voice.bReleasing && Voice.nNote == nNote && Voice.nChannel == nChannel)
		{
			Voice.bReleasing = true;
			Voice.fEnvStep = ReleaseStep();
		}
	}
}

float CAdpcmCore::ClockVoice(unsigned nVoice, uint32_t nUpdStep)
{
	const TAdpcmChip Chip = m_pSet->GetChip();
	if (Chip == TAdpcmChip::UPD7759)
		return m_Upd[nVoice].render(nUpdStep);
	if (Chip == TAdpcmChip::OKIM6295)
		return m_Oki[nVoice / COkim6295::OKIM6295_VOICES].clock_voice(nVoice % COkim6295::OKIM6295_VOICES);
	return m_Voices[nVoice].Stream.clock();
}

void CAdpcmCore::Render(float* pOut, size_t nFrames)
{
	if (!m_pSet)
	{
		memset(pOut, 0, nFrames * 2 * sizeof(float));
		return;
	}

	const TAdpcmChip Chip = m_pSet->GetChip();
	const float fGlobal = Exp2(m_fPitchBend / 12.0f + m_fRate);
	const double fChipRate = m_pSet->GetChipRate();
	const float fMix = 0.5f * m_fVolume * m_fExpression;
	const float fCrush = m_nCrushBits ? static_cast<float>(1 << (m_nCrushBits - 1)) : 0.0f;

	// Výstup do levého kanálu, na konci kopie do pravého
	for (size_t n = 0; n < nFrames; ++n)
		pOut[2 * n] = 0.0f;

	for (unsigned v = 0; v < m_nVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (!Voice.bActive)
			continue;

		const float fRatio = fGlobal * Voice.fPitch;
		// Krok v taktech uPD7759 (FRAC_BITS) nebo ve vzorcích čipu
		uint32_t nUpdStep = 0;
		double fInc = 0.0;
		if (Chip == TAdpcmChip::UPD7759)
			nUpdStep = static_cast<uint32_t>(fChipRate * fRatio / m_nSampleRate * CUpd7759::FRAC_ONE);
		else
			fInc = Voice.fSrcRate * fRatio / m_nSampleRate;

		for (size_t n = 0; n < nFrames; ++n)
		{
			float fOut;
			if (Chip == TAdpcmChip::UPD7759)
				fOut = m_Upd[v].render(nUpdStep);
			else
			{
				Voice.fPhase += fInc;
				while (Voice.fPhase >= 1.0)
				{
					Voice.fPhase -= 1.0;
					Voice.fPrev = Voice.fCur;
					Voice.fCur = ClockVoice(v, 0);
				}
				fOut = m_bLinear ? Voice.fPrev + (Voice.fCur - Voice.fPrev) * static_cast<float>(Voice.fPhase) : Voice.fCur;
			}

			if (Voice.fEnvStep != 0.0f)
			{
				Voice.fEnv += Voice.fEnvStep;
				if (Voice.fEnv >= 1.0f)
				{
					Voice.fEnv = 1.0f;
					Voice.fEnvStep = 0.0f;
				}
				else if (Voice.fEnv <= 0.0f)
				{
					Voice.fEnv = 0.0f;
					StopVoice(v);
					break;
				}
			}
			pOut[2 * n] += fOut * Voice.fEnv * Voice.fGain;
		}

		// Konec fráze: čip přestal hrát (u držení vzorku dohraje poslední)
		if (!VoicePlaying(v) || Voice.fEnv <= 0.0f)
			Voice.bActive = false;
	}

	for (size_t n = 0; n < nFrames; ++n)
	{
		float x = pOut[2 * n] * fMix;
		if (fCrush > 0.0f)
			x = std::floor(x * fCrush + 0.5f) / fCrush;
		if (m_bFilter)
		{
			// SVF (Zavalishin), dolní propust
			const float g = m_fFilterF, k = m_fFilterQ;
			const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
			const float v3 = x - m_fLow;
			const float v1 = a1 * m_fBand + a2 * v3;
			const float v2 = m_fLow + a2 * m_fBand + a3 * v3;
			m_fBand = 2.0f * v1 - m_fBand;
			m_fLow = 2.0f * v2 - m_fLow;
			x = v2;
		}
		pOut[2 * n] = pOut[2 * n + 1] = x;
	}
}
