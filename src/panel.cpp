//
// panel.cpp
//
// ACRSynth: ovládání tlačítky hatu a hlavní stránky OLED (viz panel.h).
//
// Grafický OLED 128x32 (malé písmo 6x8, 21 znaků na řádek):
//   stránka Engine/preset   řádek 0  engine  varianta  (vybírané pole inverzně)
//                           8-23     číslo a název presetu dvojnásobnou výškou
//                           24-31    co mění tlačítka 3/4 a pozice „12/32“
//   stránka Player          řádek 0  složka, při ovládání stav a čas
//   (tlačítko 2)            8-23     MIDI soubor dvojnásobnou výškou
//                           24-31    co dělají tlačítka 3/4
//                           5 s po spuštění: řádek 0 soubor, pod ním sloupce 16 kanálů
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <stdio.h>
#include <string.h>

#include <circle/timer.h>

#include "lcd/font6x8.h"
#include "midiplayer.h"
#include "panel.h"
#include "synth/synthbase.h"
#include "utility.h"

namespace
{
	// Za jak dlouho po spuštění (nebo stisku při hraní) nahradí stránku přehrávače sloupce
	constexpr unsigned PlayerChannelsDelayMillis = 5000;

	// Zástupce nedostupného enginu: jde vybrat, hraje ticho, MIDI jen do monitoru
	class CUnavailableSynth : public CSynthBase
	{
	public:
		CUnavailableSynth() : CSynthBase(0) {}

		virtual bool Initialize() override { return true; }
		virtual void HandleMIDISysExMessage(const u8* pData, size_t nSize) override { (void)pData, (void)nSize; }
		virtual bool IsActive() override { return false; }
		virtual void SetMasterVolume(u8 nVolume) override { (void)nVolume; }
		virtual size_t Render(s16* pOutBuffer, size_t nFrames) override
		{
			memset(pOutBuffer, 0, nFrames * 2 * sizeof(*pOutBuffer));
			return nFrames;
		}
		virtual size_t Render(float* pOutBuffer, size_t nFrames) override
		{
			memset(pOutBuffer, 0, nFrames * 2 * sizeof(*pOutBuffer));
			return nFrames;
		}
		virtual void ReportStatus() const override {}
		virtual void UpdateLCD(CLCD& LCD, unsigned int nTicks) override { (void)LCD, (void)nTicks; }
		virtual bool IsUnavailable() const override { return true; }
	};
}

CPanel::CPanel()
	: m_pHost(nullptr),
	  m_Engines{},
	  m_nEngines(0),
	  m_InitErrors{},
	  m_InitNeeds{},
	  m_SelectMode(TSelectMode::Preset),
	  m_DisplayMode(TDisplayMode::EnginePreset),
	  m_pPlayer(nullptr),
	  m_PlayerField(TPlayerField::Folder),
	  m_nPlayerTicks(0),
	  m_bPlayerChannels(false)
{
}

CPanel::~CPanel()
{
	for (unsigned i = 0; i < m_nEngines; ++i)
		if (m_Engines[i].bPlaceholder)
			delete m_Engines[i].pSynth;
}

void CPanel::SetInitError(TSynth Synth, const char* pReason, const char* pNeed)
{
	const unsigned nIndex = static_cast<unsigned>(Synth);
	if (nIndex < MaxEngines)
	{
		m_InitErrors[nIndex] = pReason ? pReason : "Init failed";
		m_InitNeeds[nIndex] = pNeed;
	}
}

// Co je potřeba, aby engine šel (max. 21 znaků = řádek OLED); složky jsou
// na SD kartě, ve Windows vedle ACRSynth.exe
const char* CPanel::NeedFor(TSynth Synth)
{
	switch (Synth)
	{
		case TSynth::MT32: return "ROMs -> mt32/";
		case TSynth::SoundFont: return ".sf2 -> soundfonts/";
		case TSynth::JV880: return "ROMs -> jv880/";
		case TSynth::SC55: return "ROMs -> sc55/";
		case TSynth::SoundScape: return "ROM -> soundscape/";
		case TSynth::OPL4: return "yrw801.rom -> opl4/";
		case TSynth::Sampler: return ".iso -> sampler/";
		case TSynth::AudioPCI: return ".ecw -> audiopci/";
		case TSynth::Tape: return "WAV -> tape/<set>/";
		case TSynth::GZ70SP: return "romsxgm.bin -> gz70sp/";
		case TSynth::XG: return "XG ROMs -> xg/";
		case TSynth::TG100: return "TG100 ROMs -> tg100/";
		case TSynth::Pd: return ".pd patches -> pd/<bank>/";
		case TSynth::HomeKeys: return "ROMs -> homekeys/";
		case TSynth::Ensoniq: return "ROMs -> ensoniq/<mod>/";
		case TSynth::SC88: return "SC-88 ROMs -> sc88/";
		case TSynth::AWE32: return ".sf2/ROM -> awe32/";
		case TSynth::GUS: return ".pat+cfg -> gus/";
		case TSynth::Paula: return ".mod -> paula/<dir>/";
		case TSynth::LinnDrum: return "EPROMs -> linndrum/";
		case TSynth::DMX: return "EPROMs -> dmx/";
		case TSynth::Pico: return "ROMs -> d50/ or m1/"; // jen když nehraje žádný nástroj
		case TSynth::TR707: return "ROMs -> tr707/";
		case TSynth::RZ1: return "ROMs -> rz1/";
		case TSynth::MKS20: return "MKS-20 ROMs -> mks20/";
		case TSynth::MIDIverb: return "u51 ROM -> midiverb/";
		case TSynth::Adpcm: return "ROM -> adpcm/<set>/";
		case TSynth::Speech: return "ROMs -> speech/";
		case TSynth::SNES: return ".sf2 -> snes/";
		default: return "See log for details";
	}
}

void CPanel::AddEngine(TSynth Synth, CSynthBase* pSynth, const char* pName, int nGroup)
{
	if (m_nEngines >= MaxEngines)
		return;

	TEngine Engine = {Synth, pSynth, pName, false, nullptr, nullptr, pSynth ? nGroup : -1};
	if (!pSynth)
	{
		const unsigned nIndex = static_cast<unsigned>(Synth);
		const char* pError = nIndex < MaxEngines ? m_InitErrors[nIndex] : nullptr;
		const char* pNeed = nIndex < MaxEngines ? m_InitNeeds[nIndex] : nullptr;
		Engine.pSynth = new CUnavailableSynth();
		Engine.bPlaceholder = true;
		// Bez chyby z Initialize() engine v tomto buildu vůbec není
		Engine.pReason = pError ? pError : "Not in this build";
		Engine.pNeed = pNeed ? pNeed : pError ? NeedFor(Synth) : "Needs another build";
	}
	// Menu je seřazené podle TSynth (pořadí volání AddEngine nehraje roli)
	unsigned nPos = m_nEngines;
	while (nPos > 0 && m_Engines[nPos - 1].Synth > Synth)
	{
		m_Engines[nPos] = m_Engines[nPos - 1];
		--nPos;
	}
	m_Engines[nPos] = Engine;
	++m_nEngines;
}

void CPanel::AddPlannedEngines()
{
	// Pořadí podle rešerše (B2, C2); co je potřeba max. 21 znaků
	static const struct
	{
		const char* pName;
		const char* pNeed;
	} Planned[] = {
		{nullptr, nullptr}, // zarážka, aby pole nebylo prázdné (všechny plánované enginy jsou hotové)
	};

	for (const auto& Engine : Planned)
	{
		if (!Engine.pName)
			continue;
		if (m_nEngines >= MaxEngines)
			return;
		m_Engines[m_nEngines++] = {PlannedSynth, new CUnavailableSynth(), Engine.pName, true, "Not implemented yet", Engine.pNeed, -1};
	}
}

CSynthBase* CPanel::GetEngine(TSynth Synth) const
{
	for (unsigned i = 0; i < m_nEngines; ++i)
		if (m_Engines[i].Synth == Synth)
			return m_Engines[i].pSynth;
	return nullptr;
}

bool CPanel::GetUnavailable(const CSynthBase* pCurrent, const char*& pReason, const char*& pNeed) const
{
	const int nIndex = FindEngine(pCurrent);
	if (nIndex < 0 || !m_Engines[nIndex].bPlaceholder)
		return false;
	pReason = m_Engines[nIndex].pReason;
	pNeed = m_Engines[nIndex].pNeed;
	return true;
}

int CPanel::FindEngine(const CSynthBase* pCurrent) const
{
	// Engine se skupinami: položka aktuální skupiny, jinak první položka enginu
	int nFirst = -1;
	for (unsigned i = 0; i < m_nEngines; ++i)
		if (m_Engines[i].pSynth && m_Engines[i].pSynth == pCurrent)
		{
			if (m_Engines[i].nGroup < 0 || m_Engines[i].nGroup == pCurrent->GetGroupIndex())
				return static_cast<int>(i);
			if (nFirst < 0)
				nFirst = static_cast<int>(i);
		}
	return nFirst;
}

const char* CPanel::GetEngineName(const CSynthBase* pCurrent) const
{
	const int nIndex = FindEngine(pCurrent);
	return nIndex >= 0 ? m_Engines[nIndex].pName : "?";
}

TSynth CPanel::GetEngineID(const CSynthBase* pCurrent) const
{
	const int nIndex = FindEngine(pCurrent);
	return nIndex >= 0 ? m_Engines[nIndex].Synth : TSynth::MT32;
}

void CPanel::Step(size_t nCount, size_t nIndex, int nDelta, size_t& nOut)
{
	// Krok s přetečením na druhý konec seznamu
	const int nNew = (static_cast<int>(nIndex) + nDelta) % static_cast<int>(nCount);
	nOut = static_cast<size_t>(nNew < 0 ? nNew + static_cast<int>(nCount) : nNew);
}

void CPanel::StepEngine(int nDelta, CSynthBase* pCurrent)
{
	if (!m_pHost || m_nEngines == 0)
		return;

	const int nCurrent = Utility::Max(FindEngine(pCurrent), 0);
	for (unsigned i = 1; i < m_nEngines; ++i)
	{
		const int nNext = ((nCurrent + nDelta * static_cast<int>(i)) % static_cast<int>(m_nEngines) + static_cast<int>(m_nEngines)) %
		                  static_cast<int>(m_nEngines);
		if (m_Engines[nNext].pSynth)
		{
			// Jiná skupina téhož enginu se jen přepne, engine zůstává
			if (m_Engines[nNext].pSynth != pCurrent)
				m_pHost->PanelSwitchSynth(m_Engines[nNext].Synth, m_Engines[nNext].pSynth);
			if (m_Engines[nNext].nGroup >= 0)
			{
				m_Engines[nNext].pSynth->SetGroup(static_cast<size_t>(m_Engines[nNext].nGroup));
				if (m_pPlayer)
					m_pPlayer->RequestChase();
			}
			return;
		}
	}
}

void CPanel::Button(unsigned nIndex, bool bRepeat, CSynthBase* pCurrent)
{
	if (!pCurrent)
		return;

	if (m_DisplayMode == TDisplayMode::Player)
	{
		PlayerButton(nIndex, bRepeat);
		return;
	}

	switch (nIndex)
	{
		case 0:
		case 4:
		{
			// Co se vybírá: engine -> varianta -> preset (bez těch, které engine nemá);
			// 4 = opačným směrem (jen Windows, šipka vlevo)
			if (bRepeat)
				return;
			for (int i = 0; i < 3; ++i)
			{
				if (nIndex == 0)
					m_SelectMode = m_SelectMode == TSelectMode::Engine    ? TSelectMode::Variant
					               : m_SelectMode == TSelectMode::Variant ? TSelectMode::Preset
					                                                      : TSelectMode::Engine;
				else
					m_SelectMode = m_SelectMode == TSelectMode::Engine    ? TSelectMode::Preset
					               : m_SelectMode == TSelectMode::Preset  ? TSelectMode::Variant
					                                                      : TSelectMode::Engine;
				if (m_SelectMode == TSelectMode::Engine ||
				    (m_SelectMode == TSelectMode::Variant && pCurrent->GetVariantCount() > 1) ||
				    (m_SelectMode == TSelectMode::Preset && pCurrent->GetPresetCount() > 0))
					break;
			}
			return;
		}

		case 1:
			// Přehrávač MIDI souborů: začíná výběrem složky
			if (!bRepeat && m_pPlayer)
			{
				m_pPlayer->Scan();
				m_PlayerField = TPlayerField::Folder;
				m_nPlayerTicks = CTimer::GetClockTicks();
				m_bPlayerChannels = false;
				m_DisplayMode = TDisplayMode::Player;
			}
			return;

		case 2:
		case 3:
		{
			const int nDelta = nIndex == 2 ? -1 : 1;
			size_t nNew;

			// Engine a varianta (načítání bank, SoundFontů) bez opakování při držení
			if (m_SelectMode == TSelectMode::Engine)
			{
				if (!bRepeat)
					StepEngine(nDelta, pCurrent);
			}
			else if (m_SelectMode == TSelectMode::Variant)
			{
				const size_t nCount = pCurrent->GetVariantCount();
				if (!bRepeat && nCount > 1)
				{
					Step(nCount, pCurrent->GetVariantIndex(), nDelta, nNew);
					pCurrent->SetVariant(nNew);
					if (m_pPlayer)
						m_pPlayer->RequestChase();
				}
			}
			else
			{
				const size_t nCount = pCurrent->GetPresetCount();
				if (nCount > 0)
				{
					Step(nCount, pCurrent->GetPresetIndex(), nDelta, nNew);
					pCurrent->SetPreset(nNew);
				}
			}
			return;
		}

		default:
			return;
	}
}

// Tlačítka na stránce přehrávače: 1 zpět k enginům (hraje dál), 2 další pole,
// 3/4 krok v seznamu, u přehrávání 3 = spustit, 4 = pauza
void CPanel::PlayerButton(unsigned nIndex, bool bRepeat)
{
	const bool bStep = nIndex == 2 || nIndex == 3;
	if (bRepeat && !(bStep && m_PlayerField != TPlayerField::Playback))
		return;

	if (nIndex == 0 || nIndex == 4)
		m_DisplayMode = TDisplayMode::EnginePreset;
	else if (nIndex == 1)
		m_PlayerField = m_PlayerField == TPlayerField::Folder ? TPlayerField::File
		                : m_PlayerField == TPlayerField::File ? TPlayerField::Playback
		                                                      : TPlayerField::Folder;
	else if (bStep)
	{
		const int nDelta = nIndex == 2 ? -1 : 1;
		if (m_PlayerField == TPlayerField::Folder)
			m_pPlayer->StepFolder(nDelta);
		else if (m_PlayerField == TPlayerField::File)
			m_pPlayer->StepFile(nDelta);
		else if (nIndex == 2)
			m_pPlayer->Play();
		else
			m_pPlayer->Pause();
	}

	m_nPlayerTicks = CTimer::GetClockTicks();
	m_bPlayerChannels = false;
}

void CPanel::UpdatePlayer(CSynthBase* pCurrent, unsigned nTicks)
{
	if (m_pPlayer && pCurrent)
		m_pPlayer->Update(nTicks, pCurrent, IsSinglePart(GetEngineID(pCurrent)));
}

// Sloupce kanálů: pole Playback, hraje se a od posledního stisku uběhlo 5 s
bool CPanel::ShowPlayerChannels(unsigned nTicks)
{
	if (m_PlayerField != TPlayerField::Playback || m_pPlayer->GetState() != CMIDIPlayer::TState::Playing)
	{
		m_bPlayerChannels = false;
		return false;
	}
	// Rozdíl se znaménkem: stisk na jiném jádru může být novější než nTicks
	if (!m_bPlayerChannels && static_cast<int>(nTicks - m_nPlayerTicks) >= static_cast<int>(Utility::MillisToTicks(PlayerChannelsDelayMillis)))
		m_bPlayerChannels = true;
	return m_bPlayerChannels;
}

// Engine s jedním zvukem pro všechny MIDI kanály: přehrávač mu neposílá bicí,
// program change ani hlasitosti kanálů (CMIDIPlayer::Update). Nový engine sem
// patří, když nemá program na každém kanálu zvlášť.
bool CPanel::IsSinglePart(TSynth Synth)
{
	switch (Synth)
	{
		case TSynth::Ensoniq:
		case TSynth::EPiano:
		case TSynth::Piano:
		case TSynth::Aeolus:
		case TSynth::Combo:
		case TSynth::Hammond:
		case TSynth::Bristol:
		case TSynth::CZ101:
		case TSynth::JX10:
		case TSynth::MiniSynth:
		case TSynth::Obxd:
		case TSynth::Open303:
		case TSynth::Vector:
		case TSynth::Dexed:
		case TSynth::TX81Z:
		case TSynth::Faust:
		case TSynth::Guitar:
		case TSynth::Physical:
		case TSynth::Stk:
		case TSynth::Plaits:
		case TSynth::Granular:
		case TSynth::Sampler:
		case TSynth::Tape:
		case TSynth::Theremin:
		case TSynth::Csound:
		case TSynth::Pd:
		case TSynth::Speech:
		case TSynth::Pico:
		case TSynth::MKS20:
		case TSynth::MIDIverb:
		case TSynth::Prophet5:
		case TSynth::Demoscene:
			return true;
		default:
			return false;
	}
}

void CPanel::FormatPreset(char* pBuffer, size_t nSize, CSynthBase* pCurrent) const
{
	char Name[48];
	if (pCurrent && pCurrent->GetPresetCount() > 0)
	{
		pCurrent->GetPresetName(Name, sizeof(Name));
		snprintf(pBuffer, nSize, "%u %s", static_cast<unsigned>(pCurrent->GetPresetIndex() + 1), Name);
	}
	else if (pCurrent && pCurrent->GetVariantCount() > 0)
		pCurrent->GetVariantName(pBuffer, nSize);
	else
		snprintf(pBuffer, nSize, "%s", GetEngineName(pCurrent));
}

// ---------------------------------------------------------------------------
// Kreslení
// ---------------------------------------------------------------------------

void CPanel::DrawText(CLCD& LCD, int nX, int nY, const char* pText, bool bInverted, unsigned nScaleY, int nMaxX)
{
	const int nHeight = LCD.Height();
	for (; *pText && nX + 6 <= nMaxX; ++pText, nX += 6)
	{
		unsigned char c = static_cast<unsigned char>(*pText);
		if (c < ' ' || c > '~')
			c = '?';
		const u8* pGlyph = Font6x8[c - ' '];
		for (unsigned y = 0; y < 8 * nScaleY; ++y)
		{
			const int nPixelY = nY + static_cast<int>(y);
			if (nPixelY < 0 || nPixelY >= nHeight)
				continue;
			const u8 nRow = pGlyph[y / nScaleY];
			for (unsigned x = 0; x < 6; ++x)
			{
				const bool bOn = ((nRow & (0x20 >> x)) != 0) != bInverted;
				if (bOn)
					LCD.SetPixel(static_cast<u8>(nX + x), static_cast<u8>(nPixelY));
				else if (bInverted)
					LCD.ClearPixel(static_cast<u8>(nX + x), static_cast<u8>(nPixelY));
			}
		}
	}
}

void CPanel::DrawEnginePresetPage(CLCD& LCD, CSynthBase* pCurrent, unsigned nTicks)
{
	const int nWidth = LCD.Width();
	char Buffer[48];

	// Řádek 0: engine a varianta
	const char* pEngine = GetEngineName(pCurrent);
	const bool bEngineSelected = m_SelectMode == TSelectMode::Engine;
	if (bEngineSelected)
		LCD.DrawFilledRect(0, 0, static_cast<u8>(Utility::Min(static_cast<int>(strlen(pEngine)) * 6 + 1, nWidth - 1)), 7);
	DrawText(LCD, 1, 0, pEngine, bEngineSelected);

	const size_t nVariants = pCurrent->GetVariantCount();
	if (nVariants > 0)
	{
		pCurrent->GetVariantName(Buffer, sizeof(Buffer));
		const int nX = static_cast<int>(strlen(pEngine)) * 6 + 8;
		const bool bSelected = m_SelectMode == TSelectMode::Variant;
		if (bSelected && nX < nWidth - 2)
			LCD.DrawFilledRect(static_cast<u8>(nX - 1), 0,
			                   static_cast<u8>(Utility::Min(nX + static_cast<int>(strlen(Buffer)) * 6, nWidth - 1)), 7);
		DrawText(LCD, nX, 0, Buffer, bSelected, 1, nWidth);
	}

	// Řádky 8-23: preset dvojnásobnou výškou
	FormatPreset(Buffer, sizeof(Buffer), pCurrent);
	const bool bPresetSelected = m_SelectMode == TSelectMode::Preset && pCurrent->GetPresetCount() > 0;
	if (bPresetSelected)
		LCD.DrawFilledRect(0, 8, static_cast<u8>(Utility::Min(static_cast<int>(strlen(Buffer)) * 6 + 1, nWidth - 1)), 23);
	DrawText(LCD, 1, 8, Buffer, bPresetSelected, 2);

	// Řádek 24: co mění tlačítka 3/4 a pozice
	const char* pLabel;
	size_t nIndex, nCount;
	if (m_SelectMode == TSelectMode::Engine)
	{
		pLabel = "Engine";
		const int nCurrent = FindEngine(pCurrent);
		unsigned nAvailable = 0, nPosition = 0;
		for (unsigned i = 0; i < m_nEngines; ++i)
			if (m_Engines[i].pSynth)
			{
				++nAvailable;
				if (static_cast<int>(i) == nCurrent)
					nPosition = nAvailable;
			}
		nIndex = nPosition ? nPosition - 1 : 0;
		nCount = nAvailable;
	}
	else if (m_SelectMode == TSelectMode::Variant)
	{
		pLabel = "Variant";
		nIndex = pCurrent->GetVariantIndex();
		nCount = nVariants;
	}
	else
	{
		pLabel = "Preset";
		nIndex = pCurrent->GetPresetIndex();
		nCount = pCurrent->GetPresetCount();
	}

	if (nCount > 0)
		snprintf(Buffer, sizeof(Buffer), "3/4: %s %u/%u", pLabel, static_cast<unsigned>(nIndex + 1), static_cast<unsigned>(nCount));
	else
		snprintf(Buffer, sizeof(Buffer), "3/4: %s", pLabel);

	// Chybí volitelná ROM: spodní řádek se po 2 s střídá – pozice, poznámka
	// (inverzně, aby byla vidět) a co kam nahrát
	const char* pNeed = nullptr;
	const char* pNote = pCurrent->GetOptionalRomNote(pNeed);
	const unsigned nPhase = pNote ? (nTicks / Utility::MillisToTicks(2000)) % (pNeed ? 3 : 2) : 0;
	if (LCD.Height() >= 32)
	{
		if (nPhase == 1)
		{
			LCD.DrawFilledRect(0, 24, static_cast<u8>(Utility::Min(static_cast<int>(strlen(pNote)) * 6 + 1, nWidth - 1)), 31);
			DrawText(LCD, 1, 24, pNote, true, 1, nWidth);
		}
		else
			DrawText(LCD, 1, 24, nPhase == 2 ? pNeed : Buffer, false, 1, nWidth);
	}
}

void CPanel::DrawUnavailablePage(CLCD& LCD, const TEngine& Engine)
{
	// Řádek 0: engine (vybraný) a „N/A“, 8: důvod, 16: co je potřeba, 24: pozice
	const int nWidth = LCD.Width();
	const int nNameWidth = static_cast<int>(strlen(Engine.pName)) * 6;
	LCD.DrawFilledRect(0, 0, static_cast<u8>(Utility::Min(nNameWidth + 1, nWidth - 1)), 7);
	DrawText(LCD, 1, 0, Engine.pName, true);
	DrawText(LCD, nNameWidth + 8, 0, "N/A", false, 1, nWidth);

	DrawText(LCD, 1, 8, Engine.pReason, false, 1, nWidth);
	DrawText(LCD, 1, 16, Engine.pNeed, false, 1, nWidth);

	if (LCD.Height() >= 32)
	{
		unsigned nPosition = 0;
		for (unsigned i = 0; i < m_nEngines; ++i)
			if (&m_Engines[i] == &Engine)
				nPosition = i + 1;
		char Buffer[32];
		snprintf(Buffer, sizeof(Buffer), "3/4: Engine %u/%u", nPosition, m_nEngines);
		DrawText(LCD, 1, 24, Buffer, false);
	}
}

// Text delší než řádek po chvíli odjede doleva a zase se vrátí
static const char* ScrollText(const char* pText, size_t nChars, unsigned nElapsed)
{
	const size_t nLength = strlen(pText);
	if (nLength <= nChars)
		return pText;
	constexpr unsigned HoldSteps = 6; // 250 ms na znak, 1,5 s stojí na obou koncích
	const unsigned nExtra = static_cast<unsigned>(nLength - nChars);
	const unsigned nStep = (nElapsed / Utility::MillisToTicks(250)) % (nExtra + 2 * HoldSteps);
	return pText + (nStep < HoldSteps ? 0 : Utility::Min(nStep - HoldSteps, nExtra));
}

// Jméno souboru bez přípony
static void FormatFileName(char* pBuffer, size_t nSize, const char* pName)
{
	snprintf(pBuffer, nSize, "%s", pName);
	if (char* const pDot = strrchr(pBuffer, '.'))
		*pDot = '\0';
}

// Stav a čas „Playing 1:23/3:45“, případně chyba
void CPanel::FormatPlayback(char* pBuffer, size_t nSize) const
{
	if (const char* const pError = m_pPlayer->GetError())
	{
		snprintf(pBuffer, nSize, "%s", pError);
		return;
	}

	// Vybraný jiný soubor, než je načtený: 3 = spustit vybraný
	const CMIDIPlayer::TState State = m_pPlayer->IsSelectedLoaded() ? m_pPlayer->GetState() : CMIDIPlayer::TState::Stopped;
	const char* const pState = State == CMIDIPlayer::TState::Playing ? "Playing" : State == CMIDIPlayer::TState::Paused ? "Paused" : "Stopped";
	if (State == CMIDIPlayer::TState::Stopped)
		snprintf(pBuffer, nSize, "%s", pState);
	else
	{
		const unsigned nPosition = m_pPlayer->GetPositionSeconds(), nLength = m_pPlayer->GetLengthSeconds();
		snprintf(pBuffer, nSize, "%s %u:%02u/%u:%02u", pState, nPosition / 60, nPosition % 60, nLength / 60, nLength % 60);
	}
}

void CPanel::DrawPlayerPage(CLCD& LCD, unsigned nTicks)
{
	// Řádek 0 složka (při ovládání stav a čas), 8-23 soubor, 24 co dělají 3/4
	const int nWidth = LCD.Width();
	const size_t nChars = static_cast<size_t>((nWidth - 1) / 6);
	const unsigned nElapsed = nTicks - m_nPlayerTicks;
	char Buffer[256], Hint[32];

	const auto DrawField = [&](int nY, const char* pText, bool bSelected, unsigned nScaleY)
	{
		if (bSelected)
		{
			pText = ScrollText(pText, nChars, nElapsed);
			LCD.DrawFilledRect(0, static_cast<u8>(nY), static_cast<u8>(Utility::Min(static_cast<int>(strlen(pText)) * 6 + 1, nWidth - 1)),
			                   static_cast<u8>(nY + 8 * nScaleY - 1));
		}
		DrawText(LCD, 1, nY, pText, bSelected, nScaleY, nWidth);
	};

	if (m_pPlayer->GetFolderCount() == 0)
	{
		DrawField(0, "MIDI player", true, 1);
		DrawText(LCD, 1, 8, "No MIDI files", false, 1, nWidth);
		DrawText(LCD, 1, 16, ".mid -> midi/<dir>/", false, 1, nWidth);
		return;
	}

	const bool bPlayback = m_PlayerField == TPlayerField::Playback;
	if (bPlayback)
		FormatPlayback(Buffer, sizeof(Buffer));
	else
		snprintf(Buffer, sizeof(Buffer), "%s", m_pPlayer->GetFolderName());
	DrawField(0, Buffer, m_PlayerField != TPlayerField::File, 1);

	const unsigned nFiles = m_pPlayer->GetFileCount();
	if (nFiles)
		FormatFileName(Buffer, sizeof(Buffer), m_pPlayer->GetFileName());
	else
		snprintf(Buffer, sizeof(Buffer), "No MIDI files");
	DrawField(8, Buffer, m_PlayerField == TPlayerField::File, 2);

	if (LCD.Height() < 32)
		return;
	if (bPlayback)
		snprintf(Hint, sizeof(Hint), "3:Play  4:%s",
		         m_pPlayer->GetState() == CMIDIPlayer::TState::Paused && m_pPlayer->IsSelectedLoaded() ? "Rewind" : "Pause");
	else if (m_PlayerField == TPlayerField::Folder)
		snprintf(Hint, sizeof(Hint), "3/4: Folder %u/%u", m_pPlayer->GetFolderIndex() + 1, m_pPlayer->GetFolderCount());
	else
		snprintf(Hint, sizeof(Hint), "3/4: File %u/%u", nFiles ? m_pPlayer->GetFileIndex() + 1 : 0, nFiles);
	DrawText(LCD, 1, 24, Hint, false, 1, nWidth);
}

void CPanel::DrawPlayerCharacterLCD(CLCD& LCD)
{
	// Znakový LCD: řádek 0 složka nebo stav, řádek 1 soubor; '>' = vybírané pole
	char Name[256], Line[48];
	if (m_PlayerField == TPlayerField::Playback)
		FormatPlayback(Name, sizeof(Name));
	else
		snprintf(Name, sizeof(Name), "%s", m_pPlayer->GetFolderCount() ? m_pPlayer->GetFolderName() : "MIDI player");
	snprintf(Line, sizeof(Line), "%s%.40s", m_PlayerField != TPlayerField::File ? ">" : "", Name);
	LCD.Print(Line, 0, 0, true, false);

	if (LCD.Height() > 1)
	{
		if (m_pPlayer->GetFileCount())
			FormatFileName(Name, sizeof(Name), m_pPlayer->GetFileName());
		else
			snprintf(Name, sizeof(Name), "No MIDI files");
		snprintf(Line, sizeof(Line), "%s%.40s", m_PlayerField == TPlayerField::File ? ">" : "", Name);
		LCD.Print(Line, 0, 1, true, false);
	}
}

void CPanel::DrawChannelsPage(CLCD& LCD, unsigned nTicks)
{
	// Řádek 0: hraný soubor
	char Buffer[256];
	FormatFileName(Buffer, sizeof(Buffer), m_pPlayer->GetPlayingName());
	DrawText(LCD, 1, 0, ScrollText(Buffer, static_cast<size_t>((LCD.Width() - 1) / 6), nTicks - m_nPlayerTicks), false, 1, LCD.Width());

	float Levels[16], Peaks[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, Levels, Peaks);

	// 16 sloupců po 6 px s mezerou 2 px pod řádkem s presetem
	const int nTop = 9, nBottom = LCD.Height() - 1, nHeight = nBottom - nTop;
	constexpr int nBarWidth = 6, nGap = 2;
	const int nOffsetX = (LCD.Width() - (16 * nBarWidth + 15 * nGap)) / 2;
	for (int i = 0; i < 16; ++i)
	{
		const int nX1 = nOffsetX + i * (nBarWidth + nGap), nX2 = nX1 + nBarWidth - 1;
		const int nLevel = static_cast<int>(Utility::Clamp(Levels[i], 0.0f, 1.0f) * nHeight);
		LCD.DrawFilledRect(static_cast<u8>(nX1), static_cast<u8>(nBottom - nLevel), static_cast<u8>(nX2), static_cast<u8>(nBottom));
		const int nPeak = static_cast<int>(Utility::Clamp(Peaks[i], 0.0f, 1.0f) * nHeight);
		if (nPeak > 0)
			LCD.DrawFilledRect(static_cast<u8>(nX1), static_cast<u8>(nBottom - nPeak), static_cast<u8>(nX2), static_cast<u8>(nBottom - nPeak));
	}
}

void CPanel::DrawCharacterLCD(CLCD& LCD, CSynthBase* pCurrent)
{
	// Znakový LCD (HD44780): řádek 0 engine a varianta, řádek 1 preset; '>' = vybírané pole
	char Variant[32], Line[48];
	pCurrent->GetVariantName(Variant, sizeof(Variant));
	snprintf(Line, sizeof(Line), "%s%s %s%s", m_SelectMode == TSelectMode::Engine ? ">" : "", GetEngineName(pCurrent),
	         m_SelectMode == TSelectMode::Variant ? ">" : "", pCurrent->GetVariantCount() > 0 ? Variant : "");
	LCD.Print(Line, 0, 0, true, false);

	char Preset[40];
	FormatPreset(Preset, sizeof(Preset), pCurrent);
	snprintf(Line, sizeof(Line), "%s%s", m_SelectMode == TSelectMode::Preset ? ">" : "", Preset);
	if (LCD.Height() > 1)
		LCD.Print(Line, 0, 1, true, false);
}

void CPanel::Draw(CLCD& LCD, CSynthBase* pCurrent, unsigned nTicks)
{
	if (!pCurrent)
		return;

	// Engine bez variant / presetů: výběr se vrátí na engine
	if ((m_SelectMode == TSelectMode::Variant && pCurrent->GetVariantCount() <= 1) ||
	    (m_SelectMode == TSelectMode::Preset && pCurrent->GetPresetCount() == 0))
	{
		if (pCurrent->GetPresetCount() > 0)
			m_SelectMode = TSelectMode::Preset;
		else
			m_SelectMode = TSelectMode::Engine;
	}

	const int nIndex = FindEngine(pCurrent);
	const bool bUnavailable = nIndex >= 0 && m_Engines[nIndex].bPlaceholder;

	if (m_DisplayMode == TDisplayMode::Player)
	{
		if (LCD.GetType() == CLCD::TType::Character)
			DrawPlayerCharacterLCD(LCD);
		else if (ShowPlayerChannels(nTicks))
			DrawChannelsPage(LCD, nTicks);
		else
			DrawPlayerPage(LCD, nTicks);
	}
	else if (LCD.GetType() == CLCD::TType::Character)
	{
		if (bUnavailable)
		{
			// Znakový LCD: engine a „N/A“, pod tím důvod
			char Line[48];
			snprintf(Line, sizeof(Line), ">%s N/A", m_Engines[nIndex].pName);
			LCD.Print(Line, 0, 0, true, false);
			if (LCD.Height() > 1)
				LCD.Print(m_Engines[nIndex].pReason, 0, 1, true, false);
		}
		else
			DrawCharacterLCD(LCD, pCurrent);
	}
	else if (bUnavailable)
		DrawUnavailablePage(LCD, m_Engines[nIndex]);
	else
		DrawEnginePresetPage(LCD, pCurrent, nTicks);
}
