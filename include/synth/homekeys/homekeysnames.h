//
// homekeysnames.h
//
// ACRSynth: engine Home Keys – názvy hlasů (tone) modelů pro OLED a menu presetů.
// Program change n vybírá hlas n (číslování hlasů na panelu kláves).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _homekeysnames_h
#define _homekeysnames_h

namespace HomeKeysNames
{
	// Počty hlasů, které firmware přijme přes MIDI (zjištěno host testem s
	// HOMEKEYS_PROBE=1: vyšší program change hraje poslední hlas / se ignoruje)
	constexpr unsigned CTK551Count = 100; // tone 00–99
	constexpr unsigned CTK601Count = 128; // GM 0–127 (další hlasy jen z panelu)
	constexpr unsigned CTK630Count = 100; // tone 00–99 (sonda: PC 99+ zní jako 98)
	constexpr unsigned CTK530Count = 64;  // PC 64+ = hlas 63
	constexpr unsigned AP10Count = 5;     // PC 5+ = hlas 4
	// Yamaha bez MIDI: program change = stisky tlačítek panelu, vyšší číslo
	// se bere modulo počet hlasů
	constexpr unsigned PSR11Count = 16;   // 16 tlačítek hlasů
	constexpr unsigned PSS170Count = 100; // číslice 00–99
	constexpr unsigned PSR150Count = 100; // číselník 00–99
	constexpr unsigned PSR110Count = 100; // číselník 00–99 (počet hlasů neověřen)
	constexpr unsigned PSR75Count = 100;
	constexpr unsigned PSR180Count = 100; // tlačítko Voice + číselník
	constexpr unsigned PSR76Count = 100;
	constexpr unsigned PSS12Count = 6;    // tlačítka Voice/Song 1–6
	constexpr unsigned PSS6Count = 6;
	constexpr unsigned PSR190Count = 100;
	constexpr unsigned PSR78Count = 100;

	// nModel = CHomeKeysCore::TModel; "" = mimo rozsah
	const char* Get(unsigned nModel, unsigned nPreset);
}

#endif
