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
	constexpr unsigned CTK630Count = 100; // neověřeno (ROM není v sadě MAME 0.264)
	constexpr unsigned CTK530Count = 64;  // PC 64+ = hlas 63
	constexpr unsigned AP10Count = 5;     // PC 5+ = hlas 4

	// nModel = CHomeKeysCore::TModel; "" = mimo rozsah
	const char* Get(unsigned nModel, unsigned nPreset);
}

#endif
