//
// panel.cpp
//
// ACRSynth: ovládání tlačítky hatu a hlavní stránky OLED (viz panel.h).
//
// Grafický OLED 128x32 (malé písmo 6x8, 21 znaků na řádek):
//   stránka Engine/preset   řádek 0  engine  varianta  (vybírané pole inverzně)
//                           8-23     číslo a název presetu dvojnásobnou výškou
//                           24-31    co mění tlačítka 3/4 a pozice „12/32“
//   stránka Channels        řádek 0  preset, pod ním sloupce 16 MIDI kanálů
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <stdio.h>
#include <string.h>

#include "lcd/font6x8.h"
#include "panel.h"
#include "synth/synthbase.h"
#include "utility.h"

CPanel::CPanel()
	: m_pHost(nullptr),
	  m_Engines{},
	  m_nEngines(0),
	  m_SelectMode(TSelectMode::Preset),
	  m_DisplayMode(TDisplayMode::EnginePreset)
{
}

void CPanel::AddEngine(TSynth Synth, CSynthBase* pSynth, const char* pName)
{
	if (m_nEngines < MaxEngines)
		m_Engines[m_nEngines++] = {Synth, pSynth, pName};
}

int CPanel::FindEngine(const CSynthBase* pCurrent) const
{
	for (unsigned i = 0; i < m_nEngines; ++i)
		if (m_Engines[i].pSynth && m_Engines[i].pSynth == pCurrent)
			return static_cast<int>(i);
	return -1;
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
			m_pHost->PanelSwitchSynth(m_Engines[nNext].Synth);
			return;
		}
	}
}

void CPanel::Button(unsigned nIndex, bool bRepeat, CSynthBase* pCurrent)
{
	if (!pCurrent)
		return;

	switch (nIndex)
	{
		case 0:
		{
			// Co se vybírá: engine -> varianta -> preset (bez těch, které engine nemá)
			if (bRepeat)
				return;
			for (int i = 0; i < 3; ++i)
			{
				m_SelectMode = m_SelectMode == TSelectMode::Engine    ? TSelectMode::Variant
				               : m_SelectMode == TSelectMode::Variant ? TSelectMode::Preset
				                                                      : TSelectMode::Engine;
				if (m_SelectMode == TSelectMode::Engine ||
				    (m_SelectMode == TSelectMode::Variant && pCurrent->GetVariantCount() > 1) ||
				    (m_SelectMode == TSelectMode::Preset && pCurrent->GetPresetCount() > 0))
					break;
			}
			return;
		}

		case 1:
			if (!bRepeat)
				m_DisplayMode = m_DisplayMode == TDisplayMode::EnginePreset ? TDisplayMode::Channels : TDisplayMode::EnginePreset;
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

void CPanel::DrawEnginePresetPage(CLCD& LCD, CSynthBase* pCurrent)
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
		unsigned nAvailable = 0, nPosition = 0;
		for (unsigned i = 0; i < m_nEngines; ++i)
			if (m_Engines[i].pSynth)
			{
				++nAvailable;
				if (m_Engines[i].pSynth == pCurrent)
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
	if (LCD.Height() >= 32)
		DrawText(LCD, 1, 24, Buffer, false);
}

void CPanel::DrawChannelsPage(CLCD& LCD, CSynthBase* pCurrent, unsigned nTicks)
{
	char Buffer[48];
	FormatPreset(Buffer, sizeof(Buffer), pCurrent);
	DrawText(LCD, 1, 0, Buffer, false);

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

	if (LCD.GetType() == CLCD::TType::Character)
		DrawCharacterLCD(LCD, pCurrent);
	else if (m_DisplayMode == TDisplayMode::Channels)
		DrawChannelsPage(LCD, pCurrent, nTicks);
	else
		DrawEnginePresetPage(LCD, pCurrent);
}
