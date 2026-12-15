//
// homekeysmachine.h
//
// ACRSynth: engine Home Keys – vnitřní rozhraní emulovaného stroje. CHomeKeysCore
// (homekeyscore.h) drží jeden stroj, převzorkuje jeho výstup a předává mu MIDI.
//
// Stroje:
//   - Casio s GT913 (homekeysgt913.cpp): MIDI jde do sériového vstupu jako na
//     originálu.
//   - Yamaha bez MIDI (PSR-11, PSS-170 s HD6301Y0 + OPL2 / OPLL,
//     homekeyshd6301.cpp; PSR-150 s GEW7, homekeysgew7.cpp): CKeyMatrixMachine
//     převádí MIDI na stisky emulované klávesové matice a tlačítek panelu.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _homekeysmachine_h
#define _homekeysmachine_h

#include <stddef.h>
#include <stdint.h>

#include "synth/homekeys/homekeyscore.h"

class CHomeKeysMachine
{
public:
	virtual ~CHomeKeysMachine() {}

	// Náběh firmwaru po zapnutí; false = nenaběhl (špatná ROM, pád)
	virtual bool Boot(unsigned& nBootMillis) = 0;

	// Nativní kmitočet výstupu (stereo vzorky za sekundu)
	virtual double GetNativeRate() const = 0;

	// Emulace nSamples nativních vzorků, výstup stereo int16 (L, P prokládaně);
	// vrací počet zapsaných vzorků (nejvýš nSamples)
	virtual unsigned Run(int16_t* pOut, unsigned nSamples) = 0;

	virtual bool ShortMessage(uint32_t nMessage) = 0;
	virtual bool SysEx(const uint8_t* pData, size_t nSize) = 0;
	virtual void AllNotesOff() = 0;

	virtual unsigned GetActiveVoices() const = 0;
	virtual unsigned GetPendingMIDIBytes() const = 0;
	virtual bool HasCrashed() const = 0;
};

// Výrobní funkce strojů (pRom: ROM v pořadí ze souboru, zůstává platná po
// celou dobu života stroje; nullptr = nedostatek paměti)
CHomeKeysMachine* CreateGT913Machine(CHomeKeysCore::TModel Model, const uint8_t* pRom, size_t nSize);
CHomeKeysMachine* CreateHD6301Machine(CHomeKeysCore::TModel Model, const uint8_t* pRom, size_t nSize);
CHomeKeysMachine* CreateGEW7Machine(CHomeKeysCore::TModel Model, const uint8_t* pRom, size_t nSize);

// Stroj bez MIDI: noty a program change jako stisky kláves a tlačítek panelu.
//
// Klávesy nemají dynamiku (velocity se ignoruje). Firmware čte matici
// periodicky, proto každý stisk i uvolnění trvá nejméně HoldMillis
// (opakovaná nota = uvolnění a nový stisk). Noty mimo rozsah klaviatury se
// přenesou o celé oktávy dovnitř. Polyfonii omezuje firmware sám (víc
// stisknutých kláves, než má hlasů, prostě nezní).
//
// Program change = posloupnost stisků tlačítek, kterou dodá odvozený stroj
// (VoiceButtons): např. tlačítko hlasu nebo dvě číslice.
class CKeyMatrixMachine : public CHomeKeysMachine
{
public:
	virtual bool ShortMessage(uint32_t nMessage) override;
	virtual bool SysEx(const uint8_t* pData, size_t nSize) override;
	virtual void AllNotesOff() override;
	virtual unsigned GetPendingMIDIBytes() const override;

protected:
	// Kód vstupu: 0–127 klávesa podle čísla noty MIDI, 128+ tlačítko panelu
	static constexpr unsigned ButtonBase = 128;
	static constexpr unsigned InputCount = 256;

	CKeyMatrixMachine(unsigned nLowNote, unsigned nHighNote, double nNativeRate);

	// Je vstup právě stisknutý (čte odvozený stroj při čtení matice)
	bool IsDown(unsigned nCode) const { return nCode < InputCount && m_bDown[nCode]; }

	// Posloupnost tlačítek pro hlas nPreset (kódy ButtonBase + n), vrací počet
	virtual unsigned VoiceButtons(unsigned nPreset, unsigned* pButtons, unsigned nMax) const = 0;

	// Před během bloku: provede události, jejichž čas nastal (čas = nativní vzorky)
	void ProcessEvents(uint64_t nNow);
	uint64_t m_nTime; // čas emulace v nativních vzorcích

private:
	static constexpr unsigned QueueSize = 256;
	struct TEvent
	{
		uint64_t nTime;
		uint8_t nCode;
		bool bDown;
	};

	bool Schedule(unsigned nCode, bool bDown, uint64_t nEarliest);
	unsigned FoldNote(unsigned nNote) const;

	unsigned m_nLowNote, m_nHighNote;
	uint64_t m_nHold;              // HoldMillis v nativních vzorcích
	bool m_bDown[InputCount];      // stav matice
	bool m_bPlanned[InputCount];   // stav po provedení všech událostí ve frontě
	uint64_t m_nFree[InputCount];  // nejbližší čas další změny vstupu
	uint64_t m_nPanelFree;         // konec poslední naplánované sekvence tlačítek
	TEvent m_Queue[QueueSize];
	unsigned m_nQueued;
};

#endif
