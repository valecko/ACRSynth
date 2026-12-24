//
// panel.h
//
// ACRSynth: ovládání tlačítky hatu a hlavní stránky OLED.
//
//   Tlačítko 1  co se vybírá: engine -> varianta -> preset -> engine
//               (varianta / preset se přeskočí, když je engine nemá)
//   Tlačítko 2  přehrávač MIDI souborů: složka -> soubor -> spustit / pauza -> složka
//               (tlačítko 1 se z něj vrátí k enginům, skladba hraje dál)
//   Tlačítko 3  o položku dolů (předchozí), tlačítko 4 nahoru (další)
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

class CMIDIPlayer;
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
		Player, // přehrávač MIDI souborů; při hraní po 5 s sloupce kanálů
	};

	// Co mění tlačítka 3/4 na stránce přehrávače (tlačítko 2 dokola)
	enum class TPlayerField
	{
		Folder,
		File,
		Playback, // 3 = spustit, 4 = pauza (podruhé na začátek)
	};

	// Vlastník panelu (CMT32Pi, CHat) přepíná engine sám (AllSoundOff, ukazatel)
	class IHost
	{
	public:
		virtual ~IHost() = default;
		// pSynth = vybraný engine nebo zástupce (plánované enginy mají stejné TSynth)
		virtual void PanelSwitchSynth(TSynth Synth, CSynthBase* pSynth) = 0;
	};

	// Rezerva nad počtem TSynth (hodnoty TSynth slouží i jako index) a pro
	// položky skupin (skupiny SoundFontů). Při 64 se 60 enginů a 7 skupin
	// nevešlo a poslední volání AddEngine se tiše zahodila (Speech, SNES).
	static constexpr unsigned MaxEngines = 128;
	static_assert(static_cast<unsigned>(LastSynth) + 1 + 32 <= MaxEngines, "MaxEngines: room for SoundFont groups");

	CPanel();
	~CPanel();

	void SetHost(IHost* pHost) { m_pHost = pHost; }

	// Přehrávač MIDI souborů (vlastní ho CMT32Pi / CHat); nullptr = tlačítko 2 nic nedělá
	void SetPlayer(CMIDIPlayer* pPlayer) { m_pPlayer = pPlayer; }

	// Posune přehrávání; volat co nejčastěji ze stejného vlákna jako Button()
	void UpdatePlayer(CSynthBase* pCurrent, unsigned nTicks);

	// Důvod, proč engine selhal v Initialize() (CSynthBase::GetInitError(),
	// nullptr = neznámý) a případně co je potřeba (nullptr = podle enginu);
	// volat před AddEngine. Také pro engine, který v buildu není.
	void SetInitError(TSynth Synth, const char* pReason, const char* pNeed = nullptr);

	// Enginy v pořadí výběru. nullptr = nedostupný: panel místo něj vytvoří
	// tichý zástupný engine, který jde vybrat a OLED u něj ukáže důvod
	// (SetInitError, jinak „Not in this build“) a co je potřeba.
	// nGroup >= 0: položka je skupina enginu (CSynthBase::SetGroup), víc položek
	// pak sdílí jeden pSynth a liší se skupinou (skupiny SoundFontů).
	void AddEngine(TSynth Synth, CSynthBase* pSynth, const char* pName, int nGroup = -1);

	// Plánované enginy z rešerše (docs/RESERSE_PIANO_GM_MODULY.md) na konec
	// seznamu jako nedostupné: „Not implemented yet“ a co je potřeba. Nemají
	// číslo TSynth (PlannedSynth), SysEx je nevybere.
	static constexpr TSynth PlannedSynth = static_cast<TSynth>(0xFF);
	void AddPlannedEngines();

	// Engine nebo jeho zástupce (nullptr = není v seznamu)
	CSynthBase* GetEngine(TSynth Synth) const;

	// Důvod a co je potřeba, když je pCurrent zástupce nedostupného enginu
	bool GetUnavailable(const CSynthBase* pCurrent, const char*& pReason, const char*& pNeed) const;

	// Tlačítko 0-3 (stisk / automatické opakování při držení);
	// 4 = tlačítko 1 opačným směrem (jen Windows: šipka vlevo)
	void Button(unsigned nIndex, bool bRepeat, CSynthBase* pCurrent);

	// Všechny příchozí MIDI zprávy (sloupce kanálů při přehrávání)
	void OnShortMessage(u32 nMessage) { m_MIDIMonitor.OnShortMessage(nMessage); }

	// Nakreslí hlavní stránku na OLED / znakový LCD (volá CUserInterface)
	void Draw(CLCD& LCD, CSynthBase* pCurrent, unsigned nTicks);

	TSelectMode GetSelectMode() const { return m_SelectMode; }
	void SetSelectMode(TSelectMode Mode) { m_SelectMode = Mode; } // selftest
	TDisplayMode GetDisplayMode() const { return m_DisplayMode; }
	TPlayerField GetPlayerField() const { return m_PlayerField; }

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
		bool bPlaceholder;   // pSynth patří panelu (nedostupný engine)
		const char* pReason; // jen u zástupce
		const char* pNeed;
		int nGroup; // -1 = engine bez skupin
	};

	static const char* NeedFor(TSynth Synth);
	static bool IsSinglePart(TSynth Synth);
	void PlayerButton(unsigned nIndex, bool bRepeat);
	bool ShowPlayerChannels(unsigned nTicks);
	void DrawUnavailablePage(CLCD& LCD, const TEngine& Engine);

	int FindEngine(const CSynthBase* pCurrent) const;
	void StepEngine(int nDelta, CSynthBase* pCurrent);
	static void Step(size_t nCount, size_t nIndex, int nDelta, size_t& nOut);

	// Kreslení malým písmem 6x8 (graficky) a stránky
	static void DrawText(CLCD& LCD, int nX, int nY, const char* pText, bool bInverted, unsigned nScaleY = 1, int nMaxX = 128);
	void DrawEnginePresetPage(CLCD& LCD, CSynthBase* pCurrent, unsigned nTicks);
	void DrawPlayerPage(CLCD& LCD, unsigned nTicks);
	void DrawPlayerCharacterLCD(CLCD& LCD);
	void FormatPlayback(char* pBuffer, size_t nSize) const;
	void DrawChannelsPage(CLCD& LCD, unsigned nTicks);
	void DrawCharacterLCD(CLCD& LCD, CSynthBase* pCurrent);

	IHost* m_pHost;
	TEngine m_Engines[MaxEngines];
	unsigned m_nEngines;
	const char* m_InitErrors[MaxEngines]; // podle TSynth, nullptr = engine neselhal
	const char* m_InitNeeds[MaxEngines];
	TSelectMode m_SelectMode;
	TDisplayMode m_DisplayMode;
	CMIDIPlayer* m_pPlayer;
	TPlayerField m_PlayerField;
	volatile unsigned m_nPlayerTicks; // poslední stisk na stránce přehrávače
	volatile bool m_bPlayerChannels;  // sloupce kanálů už svítí
	CMIDIMonitor m_MIDIMonitor;
};

#endif
