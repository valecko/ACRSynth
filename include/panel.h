//
// panel.h
//
// ACRSynth: ovládání tlačítky hatu a hlavní stránky OLED.
//
//   Tlačítko 1  co se vybírá: engine -> varianta -> preset -> engine
//               (varianta / preset se přeskočí, když je engine nemá)
//   Tlačítko 2  stránka OLED: engine + preset / MIDI kanály
//   Tlačítko 3  o položku nahoru (předchozí), tlačítko 4 dolů (další)
//
// Varianta = banka, SoundFont, sada ROM nebo režim enginu, preset = program
// (CSynthBase::GetVariant... / GetPreset...). Název presetu je vidět vždy.
// Stejný kód používá kernel (CMT32Pi) i Windows verze (win/hat.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _panel_h
#define _panel_h

#include <circle/types.h>

#include "lcd/lcd.h"
#include "midimonitor.h"
#include "synth/synth.h"

class CSynthBase;

class CPanel
{
public:
	enum class TSelectMode
	{
		Engine,
		Variant,
		Preset,
	};

	enum class TDisplayMode
	{
		EnginePreset,
		Channels,
	};

	// Vlastník panelu (CMT32Pi, CHat) přepíná engine sám (AllSoundOff, ukazatel)
	class IHost
	{
	public:
		virtual ~IHost() = default;
		virtual void PanelSwitchSynth(TSynth Synth) = 0;
	};

	static constexpr unsigned MaxEngines = 20;

	CPanel();

	void SetHost(IHost* pHost) { m_pHost = pHost; }

	// Enginy v pořadí výběru (nullptr = nedostupný, přeskočí se)
	void AddEngine(TSynth Synth, CSynthBase* pSynth, const char* pName);

	// Tlačítko 0-3 (stisk / automatické opakování při držení)
	void Button(unsigned nIndex, bool bRepeat, CSynthBase* pCurrent);

	// Všechny příchozí MIDI zprávy (aktivita kanálů na stránce Channels)
	void OnShortMessage(u32 nMessage) { m_MIDIMonitor.OnShortMessage(nMessage); }

	// Nakreslí hlavní stránku na OLED / znakový LCD (volá CUserInterface)
	void Draw(CLCD& LCD, CSynthBase* pCurrent, unsigned nTicks);

	TSelectMode GetSelectMode() const { return m_SelectMode; }
	void SetSelectMode(TSelectMode Mode) { m_SelectMode = Mode; } // selftest
	TDisplayMode GetDisplayMode() const { return m_DisplayMode; }

	// Název a pořadí aktuálního enginu v seznamu (0 = nenalezen)
	const char* GetEngineName(const CSynthBase* pCurrent) const;
	TSynth GetEngineID(const CSynthBase* pCurrent) const;

	// Text presetu „12 Name“, případně varianta nebo název enginu
	void FormatPreset(char* pBuffer, size_t nSize, CSynthBase* pCurrent) const;

private:
	struct TEngine
	{
		TSynth Synth;
		CSynthBase* pSynth;
		const char* pName;
	};

	int FindEngine(const CSynthBase* pCurrent) const;
	void StepEngine(int nDelta, CSynthBase* pCurrent);
	static void Step(size_t nCount, size_t nIndex, int nDelta, size_t& nOut);

	// Kreslení malým písmem 6x8 (graficky) a stránky
	static void DrawText(CLCD& LCD, int nX, int nY, const char* pText, bool bInverted, unsigned nScaleY = 1, int nMaxX = 128);
	void DrawEnginePresetPage(CLCD& LCD, CSynthBase* pCurrent);
	void DrawChannelsPage(CLCD& LCD, CSynthBase* pCurrent, unsigned nTicks);
	void DrawCharacterLCD(CLCD& LCD, CSynthBase* pCurrent);

	IHost* m_pHost;
	TEngine m_Engines[MaxEngines];
	unsigned m_nEngines;
	TSelectMode m_SelectMode;
	TDisplayMode m_DisplayMode;
	CMIDIMonitor m_MIDIMonitor;
};

#endif
