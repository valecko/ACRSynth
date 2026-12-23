//
// infoscreen.h
//
// ACRSynth: velký informační displej (320 x 240, RGB565).
// Na Raspberry Pi se kreslí do framebufferu video výstupu (HDMI / kompozit,
// GPU obraz zvětší na nativní rozlišení malého LCD), ve Windows verzi do okna.
// Renderer nezávisí na platformě: dostává MIDI, zvuk a stav zařízení a kreslí
// do paměti pixelů.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _infoscreen_h
#define _infoscreen_h

#include <circle/types.h>

#include "midimonitor.h"

class CInfoScreen
{
public:
	static constexpr unsigned Width = 320;
	static constexpr unsigned Height = 240;

	// Stav zařízení pro jeden snímek (vyplňuje volající v UI vlákně)
	struct TStatus
	{
		const char* pEngineName = "";
		unsigned nEngineNumber = 0;      // číslo enginu (TSynth), jen pro zobrazení
		unsigned nSampleRate = 48000;
		int nMasterVolume = 100;         // 0-100
		const u8* pOLED = nullptr;       // obsah OLED ve formátu SSD1306 (stránky po 8 řádcích), nebo nullptr
		unsigned nOLEDWidth = 128;
		unsigned nOLEDHeight = 32;
		bool bOLEDOn = true;
		const char* pVersion = "";
		int nTemperature = -1;           // °C, -1 = neznámá
		const char* pControlName = nullptr; // poslední knob / táhlo (CControllerMap)
		int nControl = -1;               // 0-7 knob, 8-16 táhlo
		u8 nControlValue = 0;
		const char* pVariant = "";       // varianta (banka, SoundFont, ROM), "" = žádná
		const char* pPreset = "";        // „12 Název“ presetu
		int nVariantIndex = -1;          // změna indexu / enginu vynuluje maximum úrovně
		int nPresetIndex = -1;
		const char* pUnavailableReason = nullptr; // nedostupný engine (CPanel): důvod
		const char* pUnavailableNeed = nullptr;   // a co je potřeba
		const char* pOptionalRomNote = nullptr;   // chybí volitelná ROM (CSynthBase::GetOptionalRomNote)
		const char* pOptionalRomNeed = nullptr;   // a co kam nahrát
	};

	CInfoScreen();

	// Libovolné vlákno: příchozí MIDI (před rozdělením na enginy)
	void OnShortMessage(u32 nMessage);
	void OnSysExMessage(const u8* pData, size_t nSize);

	// Audio vlákno: vyrenderovaný zvuk (prokládané stereo) a zátěž (doba renderu / doba bufferu)
	void OnAudio(const float* pSamples, size_t nFrames);
	void SetRenderLoad(float nLoad);

	// UI vlákno: nakreslí celý snímek; nPitch = počet pixelů na řádek
	void Render(u16* pPixels, unsigned nPitch, const TStatus& Status, unsigned nTicks);

	static constexpr u16 RGB(unsigned r, unsigned g, unsigned b) { return static_cast<u16>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }

private:
	struct TLogEntry
	{
		unsigned nTicks;
		u32 nMessage;      // krátká zpráva, nebo délka SysEx
		u8 nSysExHeader[4];
		bool bSysEx;
	};

	static constexpr unsigned LogSize = 16;
	static constexpr unsigned LogLines = 5;

	void PushLog(const TLogEntry& Entry);

	// Kreslení
	void FillRect(int nX, int nY, int nW, int nH, u16 nColor);
	void FrameRect(int nX, int nY, int nW, int nH, u16 nColor);
	void DrawText(int nX, int nY, const char* pText, u16 nColor, unsigned nScale = 1);
	void DrawHeader(const TStatus& Status);
	void DrawOLED(const TStatus& Status);
	void DrawOutputMeters(unsigned nTicks);
	void DrawChannels(unsigned nTicks);
	void DrawUnavailable(const TStatus& Status);
	void DrawOptionalRom(const TStatus& Status);
	void DrawKeyboard();
	void DrawLog(unsigned nTicks);
	void DrawFooter(const TStatus& Status, unsigned nTicks);
	void DrawControl(const TStatus& Status, unsigned nTicks);
	void DrawMaxLevel();
	static void FormatLogEntry(char* pBuffer, size_t nSize, const TLogEntry& Entry);

	u16* m_pPixels;
	unsigned m_nPitch;

	CMIDIMonitor m_MIDIMonitor;

	// Znějící noty: bit kanálu pro každou notu (zápis z MIDI vlákna)
	volatile u16 m_NoteChannels[128];

	TLogEntry m_Log[LogSize];
	volatile unsigned m_nLogWrite;

	volatile unsigned m_nMessageCount;
	unsigned m_nRateCount;
	unsigned m_nRateTicks;
	unsigned m_nMessagesPerSecond;

	// Výstupní úroveň (audio vlákno zapisuje maximum, UI vlákno čte a nuluje)
	volatile float m_nPendingPeak[2];
	float m_nLevel[2];
	float m_nPeakHold[2];
	unsigned m_nPeakHoldTicks[2];
	unsigned m_nLevelTicks;
	volatile float m_nRenderLoad;
	float m_nShownLoad;
	unsigned m_nClipTicks;
	unsigned m_nStartTicks;

	// Naposledy zobrazený knob / táhlo
	const char* m_pShownControl;
	int m_nShownControl;
	u8 m_nShownControlValue;
	unsigned m_nControlTicks;

	// Maximální úroveň od poslední změny enginu / varianty / presetu / program change
	float m_nMaxLevel[2];
	volatile bool m_bResetMax;
	unsigned m_nLastEngine;
	int m_nLastVariant;
	int m_nLastPreset;
};

#endif
