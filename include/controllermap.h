//
// controllermap.h
//
// ACRSynth: přiřazení knobů a táhel MIDI klávesnice k parametrům enginů.
//
// Klávesnice posílá 8 knobů (výchozí CC 20-27, hex 14-1B) a 9 táhel (výchozí
// CC 70-78, hex 46-4E). Pro každý engine je tabulka, na který „nativní“ CC
// enginu (případně na jaký MIDI kanál) se knob / táhlo převede. Nepřiřazený
// knob nebo táhlo se zahodí, aby nezměnil nečekaný parametr. Ostatní zprávy
// projdou beze změny. Nový engine musí do tabulky v controllermap.cpp přidat
// svůj řádek (viz CLAUDE.md).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _controllermap_h
#define _controllermap_h

#include <circle/types.h>

#include "synth/synth.h"

class CControllerMap
{
public:
	static constexpr unsigned KnobCount = 8;
	static constexpr unsigned FaderCount = 9;

	// Cíl jednoho knobu / táhla
	struct TTarget
	{
		u8 nCC;           // nativní CC enginu; 0xFF = nepřiřazeno (zpráva se zahodí)
		u8 nChannel;      // 0xFF = kanál zprávy, jinak pevný kanál 0-15
		bool bInvert;     // hodnota 127 - v (např. táhla Hammondu: nahoře = naplno)
		const char* pName; // krátký popis pro displej a dokumentaci
	};

	struct TProfile
	{
		TSynth Engine;
		TTarget Knobs[KnobCount];
		TTarget Faders[FaderCount];
		int nVariant = -1; // >= 0: profil části enginu (Pico: TPicoInstrument)
	};

	CControllerMap();

	// nFirstKnobCC / nFirstFaderCC z mt32-pi.cfg ([midi] controller_knobs / controller_faders)
	void Configure(bool bEnabled, u8 nFirstKnobCC, u8 nFirstFaderCC);

	// Převede zprávu pro daný engine; false = zprávu zahodit. nVariant =
	// CSynthBase::GetControllerProfile() (Pico: nástroj), -1 = profil enginu
	bool Translate(TSynth Engine, u32& nMessage, int nVariant = -1) const;

	// Popis posledního převodu (pro informační displej); nullptr = žádný
	const char* LastDescription() const { return m_pLastName; }
	int LastControl() const { return m_nLastControl; }
	u8 LastValue() const { return m_nLastValue; }

	// Profil části enginu (nVariant >= 0), jinak profil enginu
	static const TProfile* GetProfile(TSynth Engine, int nVariant = -1);

private:
	bool m_bEnabled;
	u8 m_nFirstKnobCC;
	u8 m_nFirstFaderCC;

	// Jen pro zobrazení (zápis z MIDI vlákna, čtení z UI)
	mutable const char* volatile m_pLastName;
	mutable volatile int m_nLastControl; // 0-7 knob, 8-16 táhlo
	mutable volatile u8 m_nLastValue;
};

#endif
