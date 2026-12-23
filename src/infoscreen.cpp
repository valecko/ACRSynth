//
// infoscreen.cpp
//
// ACRSynth: velký informační displej 320 x 240 (RGB565), viz infoscreen.h.
//
// Rozvržení:
//   0- 17  hlavička: číslo a název enginu, zátěž CPU
//  20- 89  zrcadlo OLED (2x) + stereo výstupní úroveň
//  94-147  aktivita 16 MIDI kanálů
// 152-177  klávesnice A0-C8 se znějícími notami (barva = kanál)
// 183-227  posledních 5 MIDI zpráv
// 230-239  patička: vzorkovací kmitočet, hlasitost, zprávy/s, doba běhu
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <circle/timer.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "infoscreen.h"
#include "lcd/font6x8.h"
#include "utility.h"

namespace
{
	constexpr u16 ColorBackground = CInfoScreen::RGB(12, 14, 24);
	constexpr u16 ColorPanel = CInfoScreen::RGB(26, 30, 46);
	constexpr u16 ColorFrame = CInfoScreen::RGB(70, 78, 110);
	constexpr u16 ColorText = CInfoScreen::RGB(230, 232, 240);
	constexpr u16 ColorDim = CInfoScreen::RGB(130, 136, 160);
	constexpr u16 ColorAccent = CInfoScreen::RGB(255, 176, 48);
	constexpr u16 ColorOLEDOn = CInfoScreen::RGB(120, 200, 255);
	constexpr u16 ColorOLEDOff = CInfoScreen::RGB(8, 16, 28);
	constexpr u16 ColorGood = CInfoScreen::RGB(70, 210, 110);
	constexpr u16 ColorWarn = CInfoScreen::RGB(240, 200, 60);
	constexpr u16 ColorBad = CInfoScreen::RGB(240, 70, 60);
	constexpr u16 ColorWhiteKey = CInfoScreen::RGB(220, 222, 228);
	constexpr u16 ColorBlackKey = CInfoScreen::RGB(20, 20, 26);

	// Barva kanálu 1-16 (kruh odstínů, kanál 10 = bicí červeně)
	constexpr u16 ChannelColors[16] = {
		CInfoScreen::RGB(80, 170, 255), CInfoScreen::RGB(90, 220, 200), CInfoScreen::RGB(110, 230, 110), CInfoScreen::RGB(190, 230, 80),
		CInfoScreen::RGB(250, 220, 70), CInfoScreen::RGB(255, 170, 60), CInfoScreen::RGB(255, 130, 90), CInfoScreen::RGB(250, 110, 150),
		CInfoScreen::RGB(220, 110, 230), CInfoScreen::RGB(255, 60, 60), CInfoScreen::RGB(160, 120, 255), CInfoScreen::RGB(120, 140, 255),
		CInfoScreen::RGB(70, 200, 240), CInfoScreen::RGB(150, 240, 170), CInfoScreen::RGB(240, 240, 150), CInfoScreen::RGB(200, 200, 200)};

	const char* const NoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

	constexpr u8 FirstKey = 21;  // A0
	constexpr u8 LastKey = 108;  // C8

	inline bool IsBlackKey(unsigned nNote)
	{
		const unsigned n = nNote % 12;
		return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
	}

	inline unsigned MillisSince(unsigned nTicks, unsigned nThen) { return Utility::TicksToMillis(nTicks - nThen); }

	// Úroveň 0-1 -> zlomek délky měřáku v dB (-48 až 0 dB)
	inline float LevelToMeter(float nLevel)
	{
		if (nLevel <= 0.0f)
			return 0.0f;
		const float nDB = 20.0f * log10f(nLevel);
		return Utility::Clamp((nDB + 48.0f) / 48.0f, 0.0f, 1.0f);
	}
}

CInfoScreen::CInfoScreen()
	: m_pPixels(nullptr),
	  m_nPitch(Width),
	  m_NoteChannels{0},
	  m_Log{},
	  m_nLogWrite(0),
	  m_nMessageCount(0),
	  m_nRateCount(0),
	  m_nRateTicks(0),
	  m_nMessagesPerSecond(0),
	  m_nPendingPeak{0.0f, 0.0f},
	  m_nLevel{0.0f, 0.0f},
	  m_nPeakHold{0.0f, 0.0f},
	  m_nPeakHoldTicks{0, 0},
	  m_nLevelTicks(0),
	  m_nRenderLoad(0.0f),
	  m_nShownLoad(0.0f),
	  m_nClipTicks(0),
	  m_nStartTicks(CTimer::GetClockTicks()),
	  m_pShownControl(nullptr),
	  m_nShownControl(-1),
	  m_nShownControlValue(0),
	  m_nControlTicks(0),
	  m_nMaxLevel{0.0f, 0.0f},
	  m_bResetMax(false),
	  m_nLastEngine(~0u),
	  m_nLastVariant(-1),
	  m_nLastPreset(-1)
{
}

void CInfoScreen::PushLog(const TLogEntry& Entry)
{
	const unsigned nIndex = m_nLogWrite;
	m_Log[nIndex % LogSize] = Entry;
	m_nLogWrite = nIndex + 1;
}

void CInfoScreen::OnShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	// Real-time zprávy (clock, active sensing) nezahlcují výpis
	if (nStatus >= 0xF8)
		return;

	m_MIDIMonitor.OnShortMessage(nMessage);
	m_nMessageCount = m_nMessageCount + 1;

	const u8 nChannel = nStatus & 0x0F;
	const u8 nData1 = (nMessage >> 8) & 0x7F;
	const u8 nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus & 0xF0)
	{
		case 0x80:
		case 0x90:
			// Note on s velocity 0 = note off
			if ((nStatus & 0xF0) == 0x90 && nData2)
				m_NoteChannels[nData1] = m_NoteChannels[nData1] | (1 << nChannel);
			else
				m_NoteChannels[nData1] = m_NoteChannels[nData1] & ~(1 << nChannel);
			break;

		case 0xC0:
			// Program change: nové měření maximální úrovně
			m_bResetMax = true;
			break;

		case 0xB0:
			// All sound off / all notes off (sustain pedál ignorujeme, ukazujeme stisknuté klávesy)
			if (nData1 == 120 || nData1 == 123)
				for (unsigned i = 0; i < 128; ++i)
					m_NoteChannels[i] = m_NoteChannels[i] & ~(1 << nChannel);
			break;

		default:
			break;
	}

	TLogEntry Entry{};
	Entry.nTicks = CTimer::GetClockTicks();
	Entry.nMessage = nMessage;
	Entry.bSysEx = false;
	PushLog(Entry);
}

void CInfoScreen::OnSysExMessage(const u8* pData, size_t nSize)
{
	m_nMessageCount = m_nMessageCount + 1;

	TLogEntry Entry{};
	Entry.nTicks = CTimer::GetClockTicks();
	Entry.nMessage = static_cast<u32>(nSize);
	Entry.bSysEx = true;
	for (size_t i = 0; i < sizeof(Entry.nSysExHeader); ++i)
		Entry.nSysExHeader[i] = i + 1 < nSize ? pData[i + 1] : 0;
	PushLog(Entry);
}

void CInfoScreen::OnAudio(const float* pSamples, size_t nFrames)
{
	float nPeakL = m_nPendingPeak[0], nPeakR = m_nPendingPeak[1];
	for (size_t i = 0; i < nFrames; ++i)
	{
		nPeakL = Utility::Max(nPeakL, fabsf(pSamples[i * 2]));
		nPeakR = Utility::Max(nPeakR, fabsf(pSamples[i * 2 + 1]));
	}
	m_nPendingPeak[0] = nPeakL;
	m_nPendingPeak[1] = nPeakR;
}

void CInfoScreen::SetRenderLoad(float nLoad)
{
	m_nRenderLoad = nLoad;
}

// ---------------------------------------------------------------------------
// Kreslení
// ---------------------------------------------------------------------------

void CInfoScreen::FillRect(int nX, int nY, int nW, int nH, u16 nColor)
{
	const int nX1 = Utility::Max(nX, 0), nY1 = Utility::Max(nY, 0);
	const int nX2 = Utility::Min(nX + nW, static_cast<int>(Width)), nY2 = Utility::Min(nY + nH, static_cast<int>(Height));
	for (int y = nY1; y < nY2; ++y)
	{
		u16* pRow = m_pPixels + y * m_nPitch;
		for (int x = nX1; x < nX2; ++x)
			pRow[x] = nColor;
	}
}

void CInfoScreen::FrameRect(int nX, int nY, int nW, int nH, u16 nColor)
{
	FillRect(nX, nY, nW, 1, nColor);
	FillRect(nX, nY + nH - 1, nW, 1, nColor);
	FillRect(nX, nY, 1, nH, nColor);
	FillRect(nX + nW - 1, nY, 1, nH, nColor);
}

void CInfoScreen::DrawText(int nX, int nY, const char* pText, u16 nColor, unsigned nScale)
{
	for (; *pText; ++pText, nX += 6 * nScale)
	{
		unsigned char c = static_cast<unsigned char>(*pText);
		if (c < ' ' || c > '~')
			c = '?';
		const u8* pGlyph = Font6x8[c - ' '];
		for (unsigned y = 0; y < 8; ++y)
			for (unsigned x = 0; x < 6; ++x)
				if (pGlyph[y] & (0x20 >> x))
					FillRect(nX + x * nScale, nY + y * nScale, nScale, nScale, nColor);
	}
}

void CInfoScreen::DrawHeader(const TStatus& Status)
{
	FillRect(0, 0, Width, 18, ColorPanel);
	DrawText(4, 5, "ACRSynth", ColorDim);

	char Buffer[40];
	// Plánovaný engine nemá číslo TSynth (CPanel::PlannedSynth)
	if (Status.nEngineNumber < 0x80)
		snprintf(Buffer, sizeof(Buffer), "%u", Status.nEngineNumber);
	else
		snprintf(Buffer, sizeof(Buffer), "-");
	DrawText(62, 1, Buffer, ColorAccent, 2);
	const int nNameX = 62 + 12 * static_cast<int>(strlen(Buffer)) + 6;
	DrawText(nNameX, 1, Status.pEngineName, ColorText, 2);

	// Varianta a preset malým písmem mezi názvem enginu a zátěží CPU
	const int nInfoX = nNameX + 12 * static_cast<int>(strlen(Status.pEngineName)) + 8;
	const int nInfoChars = (static_cast<int>(Width) - 56 - nInfoX) / 6;
	if (nInfoChars > 3)
	{
		char Line[48];
		snprintf(Line, sizeof(Line), "%.*s", nInfoChars, Status.pPreset ? Status.pPreset : "");
		DrawText(nInfoX, 1, Line, ColorAccent);
		snprintf(Line, sizeof(Line), "%.*s", nInfoChars, Status.pVariant ? Status.pVariant : "");
		DrawText(nInfoX, 9, Line, ColorDim);
	}

	// Zátěž renderu (vyhlazená)
	const float nLoad = m_nRenderLoad;
	m_nShownLoad = m_nShownLoad * 0.8f + nLoad * 0.2f;
	const unsigned nPercent = static_cast<unsigned>(m_nShownLoad * 100.0f + 0.5f);
	const u16 nColor = m_nShownLoad < 0.6f ? ColorGood : m_nShownLoad < 0.85f ? ColorWarn : ColorBad;
	snprintf(Buffer, sizeof(Buffer), "CPU %3u%%", nPercent);
	DrawText(Width - 4 - 6 * 8, 1, Buffer, nColor);
	FillRect(Width - 52, 11, 48, 4, ColorBackground);
	FillRect(Width - 52, 11, Utility::Min(48, static_cast<int>(m_nShownLoad * 48.0f)), 4, nColor);
}

void CInfoScreen::DrawOLED(const TStatus& Status)
{
	constexpr int nX0 = 6, nY0 = 22;
	const unsigned nW = Utility::Min(Status.nOLEDWidth, 132u), nH = Utility::Min(Status.nOLEDHeight, 64u);
	const unsigned nScale = nH > 32 ? 1 : 2;
	const int nBoxW = 128 * 2 + 8, nBoxH = 32 * 2 + 6;

	FillRect(nX0, nY0, nBoxW, nBoxH, ColorOLEDOff);
	FrameRect(nX0 - 1, nY0 - 1, nBoxW + 2, nBoxH + 2, ColorFrame);

	if (!Status.pOLED || !Status.bOLEDOn)
	{
		const char* pText = Status.pOLED ? "(display off)" : "(no OLED)";
		DrawText(nX0 + (nBoxW - 6 * static_cast<int>(strlen(pText))) / 2, nY0 + nBoxH / 2 - 4, pText, ColorDim);
		return;
	}

	const int nOffsetX = nX0 + (nBoxW - static_cast<int>(nW * nScale)) / 2;
	const int nOffsetY = nY0 + (nBoxH - static_cast<int>(nH * nScale)) / 2;
	for (unsigned y = 0; y < nH; ++y)
		for (unsigned x = 0; x < nW; ++x)
			if (Status.pOLED[(y / 8) * nW + x] & (1 << (y & 7)))
				FillRect(nOffsetX + x * nScale, nOffsetY + y * nScale, nScale, nScale, ColorOLEDOn);
}

void CInfoScreen::DrawOutputMeters(unsigned nTicks)
{
	// Převzetí špičky z audio vlákna, pád úrovně ~20 dB/s
	const float nElapsed = Utility::Min(MillisSince(nTicks, m_nLevelTicks), 500u) / 1000.0f;
	m_nLevelTicks = nTicks;
	const float nFall = powf(10.0f, -nElapsed);

	for (unsigned i = 0; i < 2; ++i)
	{
		const float nPeak = m_nPendingPeak[i];
		m_nPendingPeak[i] = 0.0f;
		m_nLevel[i] = Utility::Max(nPeak, m_nLevel[i] * nFall);
		if (nPeak >= m_nPeakHold[i] || MillisSince(nTicks, m_nPeakHoldTicks[i]) > 1500)
		{
			m_nPeakHold[i] = nPeak;
			m_nPeakHoldTicks[i] = nTicks;
		}
		if (nPeak >= 0.999f)
			m_nClipTicks = nTicks;
		m_nMaxLevel[i] = Utility::Max(m_nMaxLevel[i], nPeak);
	}

	constexpr int nX0 = 280, nY0 = 22, nBarH = 64, nBarW = 12;
	DrawText(nX0 - 2, nY0 + nBarH + 1, "L", ColorDim);
	DrawText(nX0 + 18, nY0 + nBarH + 1, "R", ColorDim);
	for (unsigned i = 0; i < 2; ++i)
	{
		const int nX = nX0 + static_cast<int>(i) * 18;
		FillRect(nX, nY0, nBarW, nBarH, ColorPanel);
		const int nFill = static_cast<int>(LevelToMeter(m_nLevel[i]) * nBarH);
		for (int y = 0; y < nFill; ++y)
		{
			const float nPos = static_cast<float>(y) / nBarH;
			FillRect(nX, nY0 + nBarH - 1 - y, nBarW, 1, nPos > 0.875f ? ColorBad : nPos > 0.75f ? ColorWarn : ColorGood);
		}
		const int nHold = static_cast<int>(LevelToMeter(m_nPeakHold[i]) * nBarH);
		if (nHold > 0)
			FillRect(nX, nY0 + nBarH - nHold, nBarW, 1, ColorText);
	}

	// -6, -12, -24 dB značky
	static const float Marks[] = {-6.0f, -12.0f, -24.0f};
	for (const float nDB : Marks)
		FillRect(nX0 + nBarW + 1, nY0 + nBarH - static_cast<int>((nDB + 48.0f) / 48.0f * nBarH), 4, 1, ColorFrame);

	if (MillisSince(nTicks, m_nClipTicks) < 1000)
		DrawText(nX0 - 1, nY0 - 1, "CLIP", ColorBad);
}

// Místo sloupců kanálů: proč engine nejde a co je potřeba
void CInfoScreen::DrawUnavailable(const TStatus& Status)
{
	constexpr int nX0 = 6, nY0 = 94, nW = Width - 12, nH = 52;
	FillRect(nX0, nY0, nW, nH, ColorPanel);
	FrameRect(nX0, nY0, nW, nH, ColorBad);
	DrawText(nX0 + 8, nY0 + 6, "ENGINE NOT AVAILABLE", ColorBad, 2);
	char Line[64];
	snprintf(Line, sizeof(Line), "Reason: %s", Status.pUnavailableReason);
	DrawText(nX0 + 8, nY0 + 26, Line, ColorText);
	snprintf(Line, sizeof(Line), "Needed: %s", Status.pUnavailableNeed ? Status.pUnavailableNeed : "-");
	DrawText(nX0 + 8, nY0 + 38, Line, ColorWarn);
}

// Pruh přes horní okraj sloupců kanálů: engine hraje, ale chybí mu volitelná ROM
void CInfoScreen::DrawOptionalRom(const TStatus& Status)
{
	constexpr int nX0 = 6, nY0 = 94, nW = Width - 12, nH = 11;
	FillRect(nX0, nY0, nW, nH, ColorPanel);
	FrameRect(nX0, nY0, nW, nH, ColorWarn);
	char Line[64];
	snprintf(Line, sizeof(Line), "ROM optional: %s%s%s", Status.pOptionalRomNote, Status.pOptionalRomNeed ? ", " : "",
	         Status.pOptionalRomNeed ? Status.pOptionalRomNeed : "");
	DrawText(nX0 + 3, nY0 + 2, Line, ColorWarn);
}

void CInfoScreen::DrawChannels(unsigned nTicks)
{
	float Levels[16], Peaks[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, Levels, Peaks);

	constexpr int nX0 = 6, nY0 = 94, nBarH = 44, nStep = 19, nBarW = 15;
	for (unsigned i = 0; i < 16; ++i)
	{
		const int nX = nX0 + static_cast<int>(i) * nStep;
		FillRect(nX, nY0, nBarW, nBarH, ColorPanel);
		const int nFill = static_cast<int>(Utility::Clamp(Levels[i], 0.0f, 1.0f) * nBarH);
		FillRect(nX, nY0 + nBarH - nFill, nBarW, nFill, ChannelColors[i]);
		const int nPeak = static_cast<int>(Utility::Clamp(Peaks[i], 0.0f, 1.0f) * nBarH);
		if (nPeak > 0)
			FillRect(nX, nY0 + nBarH - nPeak, nBarW, 1, ColorText);

		char Buffer[4];
		snprintf(Buffer, sizeof(Buffer), "%u", i + 1);
		DrawText(nX + (nBarW - 6 * static_cast<int>(strlen(Buffer))) / 2 + 1, nY0 + nBarH + 2, Buffer, i == 9 ? ChannelColors[9] : ColorDim);
	}
}

void CInfoScreen::DrawKeyboard()
{
	// 52 bílých kláves po 6 px = 312 px
	constexpr int nX0 = 4, nY0 = 152, nWhiteW = 6, nWhiteH = 26, nBlackW = 4, nBlackH = 16;

	auto ChannelColor = [](u16 nChannels) -> int {
		for (unsigned c = 0; c < 16; ++c)
			if (nChannels & (1 << c))
				return ChannelColors[c];
		return -1;
	};

	int nX = nX0;
	for (unsigned nNote = FirstKey; nNote <= LastKey; ++nNote)
	{
		if (IsBlackKey(nNote))
			continue;
		const int nColor = ChannelColor(m_NoteChannels[nNote]);
		FillRect(nX, nY0, nWhiteW - 1, nWhiteH, nColor >= 0 ? static_cast<u16>(nColor) : ColorWhiteKey);
		if (nNote % 12 == 0)
			FillRect(nX, nY0 + nWhiteH - 3, nWhiteW - 1, 2, nNote == 60 ? ColorAccent : ColorFrame);
		nX += nWhiteW;
	}

	nX = nX0;
	for (unsigned nNote = FirstKey; nNote <= LastKey; ++nNote)
	{
		if (!IsBlackKey(nNote))
		{
			nX += nWhiteW;
			continue;
		}
		const int nColor = ChannelColor(m_NoteChannels[nNote]);
		FillRect(nX - nBlackW / 2 - 1, nY0, nBlackW, nBlackH, nColor >= 0 ? static_cast<u16>(nColor) : ColorBlackKey);
	}
}

void CInfoScreen::FormatLogEntry(char* pBuffer, size_t nSize, const TLogEntry& Entry)
{
	if (Entry.bSysEx)
	{
		snprintf(pBuffer, nSize, "SysEx %u B  F0 %02X %02X %02X %02X", static_cast<unsigned>(Entry.nMessage), Entry.nSysExHeader[0],
		         Entry.nSysExHeader[1], Entry.nSysExHeader[2], Entry.nSysExHeader[3]);
		return;
	}

	const u8 nStatus = Entry.nMessage & 0xFF;
	const unsigned nChannel = (nStatus & 0x0F) + 1;
	const u8 nData1 = (Entry.nMessage >> 8) & 0x7F;
	const u8 nData2 = (Entry.nMessage >> 16) & 0x7F;

	switch (nStatus & 0xF0)
	{
		case 0x80:
			snprintf(pBuffer, nSize, "Ch%-2u Note off %s%d", nChannel, NoteNames[nData1 % 12], nData1 / 12 - 1);
			break;
		case 0x90:
			if (nData2)
				snprintf(pBuffer, nSize, "Ch%-2u Note on  %s%d vel %u", nChannel, NoteNames[nData1 % 12], nData1 / 12 - 1, nData2);
			else
				snprintf(pBuffer, nSize, "Ch%-2u Note off %s%d", nChannel, NoteNames[nData1 % 12], nData1 / 12 - 1);
			break;
		case 0xA0:
			snprintf(pBuffer, nSize, "Ch%-2u Poly AT %s%d %u", nChannel, NoteNames[nData1 % 12], nData1 / 12 - 1, nData2);
			break;
		case 0xB0:
			snprintf(pBuffer, nSize, "Ch%-2u CC %3u = %u", nChannel, nData1, nData2);
			break;
		case 0xC0:
			snprintf(pBuffer, nSize, "Ch%-2u Program %u", nChannel, nData1 + 1);
			break;
		case 0xD0:
			snprintf(pBuffer, nSize, "Ch%-2u Aftertouch %u", nChannel, nData1);
			break;
		case 0xE0:
			snprintf(pBuffer, nSize, "Ch%-2u Pitch bend %+d", nChannel, static_cast<int>((nData2 << 7) | nData1) - 8192);
			break;
		default:
			snprintf(pBuffer, nSize, "System %02X %02X %02X", nStatus, nData1, nData2);
			break;
	}
}

void CInfoScreen::DrawLog(unsigned nTicks)
{
	constexpr int nX0 = 6, nY0 = 183;
	FillRect(0, nY0 - 2, Width, LogLines * 8 + 4 + LogLines, ColorBackground);

	const unsigned nWrite = m_nLogWrite;
	for (unsigned i = 0; i < LogLines && i < nWrite && i < LogSize; ++i)
	{
		const TLogEntry& Entry = m_Log[(nWrite - 1 - i) % LogSize];
		char Buffer[52];
		FormatLogEntry(Buffer, sizeof(Buffer), Entry);
		Buffer[36] = '\0'; // vpravo je panel maximální úrovně

		// Novější zprávy jasněji, staré než 10 s tlumeně
		const bool bRecent = MillisSince(nTicks, Entry.nTicks) < 10000;
		const u16 nColor = Entry.bSysEx ? ColorAccent : ChannelColors[Entry.nMessage & 0x0F];
		FillRect(nX0, nY0 + static_cast<int>(i) * 9 + 2, 3, 3, bRecent ? nColor : ColorDim);
		DrawText(nX0 + 8, nY0 + static_cast<int>(i) * 9, Buffer, bRecent ? ColorText : ColorDim);
	}

	if (nWrite == 0)
		DrawText(nX0 + 8, nY0, "waiting for MIDI...", ColorDim);
}

void CInfoScreen::DrawFooter(const TStatus& Status, unsigned nTicks)
{
	// Zprávy za sekundu
	if (MillisSince(nTicks, m_nRateTicks) >= 1000)
	{
		const unsigned nCount = m_nMessageCount;
		m_nMessagesPerSecond = nCount - m_nRateCount;
		m_nRateCount = nCount;
		m_nRateTicks = nTicks;
	}

	const unsigned nUptime = MillisSince(nTicks, m_nStartTicks) / 1000;
	char Buffer[64];
	if (Status.nTemperature >= 0)
		snprintf(Buffer, sizeof(Buffer), "%u Hz  vol %d  MIDI %u/s  %dC  %u:%02u:%02u", Status.nSampleRate, Status.nMasterVolume,
		         m_nMessagesPerSecond, Status.nTemperature, nUptime / 3600, nUptime / 60 % 60, nUptime % 60);
	else
		snprintf(Buffer, sizeof(Buffer), "%u Hz  vol %d  MIDI %u/s  up %u:%02u:%02u", Status.nSampleRate, Status.nMasterVolume,
		         m_nMessagesPerSecond, nUptime / 3600, nUptime / 60 % 60, nUptime % 60);

	FillRect(0, Height - 10, Width, 10, ColorPanel);
	DrawText(4, Height - 9, Buffer, ColorDim);
	if (Status.pVersion && *Status.pVersion && 4 + 6 * (strlen(Buffer) + strlen(Status.pVersion) + 2) <= Width)
		DrawText(Width - 4 - 6 * static_cast<int>(strlen(Status.pVersion)), Height - 9, Status.pVersion, ColorFrame);
}

void CInfoScreen::DrawMaxLevel()
{
	// Panel vpravo vedle výpisu MIDI: maximum od poslední změny (ladění přebuzení a nízké hlasitosti)
	constexpr int nX0 = 238, nY0 = 183;
	FillRect(nX0 - 3, nY0 - 2, Width - nX0 + 3, 47, ColorPanel);
	DrawText(nX0, nY0, "MAX dBFS", ColorDim);

	const float nMax = Utility::Max(m_nMaxLevel[0], m_nMaxLevel[1]);
	for (unsigned i = 0; i < 2; ++i)
	{
		char Buffer[16];
		const float nLevel = m_nMaxLevel[i];
		if (nLevel > 0.00001f)
			snprintf(Buffer, sizeof(Buffer), "%s %6.1f", i ? "R" : "L", 20.0f * log10f(nLevel));
		else
			snprintf(Buffer, sizeof(Buffer), "%s   -inf", i ? "R" : "L");
		const u16 nColor = nLevel >= 0.989f ? ColorBad : nLevel < 0.126f ? ColorWarn : ColorGood;
		DrawText(nX0, nY0 + 10 + static_cast<int>(i) * 9, Buffer, nColor);
	}

	// Hodnocení: přebuzení (>= -0,1 dB), nízká hlasitost (< -18 dB)
	const char* pVerdict = nMax >= 0.989f ? "CLIP" : nMax <= 0.00001f ? "-" : nMax < 0.126f ? "LOW" : "OK";
	const u16 nColor = nMax >= 0.989f ? ColorBad : nMax < 0.126f ? ColorWarn : ColorGood;
	DrawText(nX0, nY0 + 30, pVerdict, nColor, 1);
}

void CInfoScreen::DrawControl(const TStatus& Status, unsigned nTicks)
{
	// Změna knobu / táhla se ukáže na 2,5 s přes horní část sloupců kanálů
	if (Status.pControlName && (Status.pControlName != m_pShownControl || Status.nControl != m_nShownControl ||
	                            Status.nControlValue != m_nShownControlValue))
	{
		m_pShownControl = Status.pControlName;
		m_nShownControl = Status.nControl;
		m_nShownControlValue = Status.nControlValue;
		m_nControlTicks = nTicks;
	}
	if (!m_pShownControl || MillisSince(nTicks, m_nControlTicks) > 2500)
		return;

	constexpr int nX0 = 6, nY0 = 95, nW = 308, nH = 22;
	FillRect(nX0, nY0, nW, nH, ColorPanel);
	FrameRect(nX0, nY0, nW, nH, ColorAccent);

	char Buffer[48];
	const bool bKnob = m_nShownControl < 8;
	snprintf(Buffer, sizeof(Buffer), "%s%d", bKnob ? "K" : "F", bKnob ? m_nShownControl + 1 : m_nShownControl - 7);
	DrawText(nX0 + 4, nY0 + 3, Buffer, ColorAccent, 2);
	DrawText(nX0 + 34, nY0 + 7, m_pShownControl, ColorText);

	// Hodnota číslem a pruhem
	snprintf(Buffer, sizeof(Buffer), "%3u", m_nShownControlValue);
	DrawText(nX0 + nW - 4 - 18 - 104, nY0 + 7, Buffer, ColorText);
	FillRect(nX0 + nW - 4 - 100, nY0 + 8, 100, 6, ColorBackground);
	FillRect(nX0 + nW - 4 - 100, nY0 + 8, m_nShownControlValue * 100 / 127, 6, ColorAccent);
}

void CInfoScreen::Render(u16* pPixels, unsigned nPitch, const TStatus& Status, unsigned nTicks)
{
	m_pPixels = pPixels;
	m_nPitch = nPitch;

	// Nové měření maxima: jiný engine, varianta nebo preset, nebo program change
	if (Status.nEngineNumber != m_nLastEngine || Status.nVariantIndex != m_nLastVariant || Status.nPresetIndex != m_nLastPreset ||
	    m_bResetMax)
	{
		m_nLastEngine = Status.nEngineNumber;
		m_nLastVariant = Status.nVariantIndex;
		m_nLastPreset = Status.nPresetIndex;
		m_bResetMax = false;
		m_nMaxLevel[0] = m_nMaxLevel[1] = 0.0f;
	}

	FillRect(0, 0, Width, Height, ColorBackground);
	DrawHeader(Status);
	DrawOLED(Status);
	DrawOutputMeters(nTicks);
	if (Status.pUnavailableReason)
		DrawUnavailable(Status);
	else
		DrawChannels(nTicks);
	if (Status.pOptionalRomNote && !Status.pUnavailableReason)
		DrawOptionalRom(Status);
	DrawControl(Status, nTicks);
	DrawKeyboard();
	DrawLog(nTicks);
	DrawMaxLevel();
	DrawFooter(Status, nTicks);
}
