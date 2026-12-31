// testsong.h – testovací skladba General MIDI pro host testy ACRMidiPlayeru
// (player_core_test, player_app_test). Skladba se skládá v paměti, žádný MIDI
// soubor není v repozitáři. Formát 1, 480 tiků na čtvrťovou notu, 120 BPM,
// délka 8 taktů = 16 s: klavír (akordy), basa, smyčce, flétna (s pitch bendem)
// a bicí; na začátku GM System On. Až 12 not najednou (zátěž enginů).
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace testsong
{
	using TBytes = std::string;

	inline TBytes BE32(size_t n)
	{
		return TBytes{char(n >> 24 & 255), char(n >> 16 & 255), char(n >> 8 & 255), char(n & 255)};
	}

	inline TBytes VarLen(uint32_t n)
	{
		TBytes s(1, char(n & 0x7F));
		while (n >>= 7)
			s.insert(s.begin(), char(0x80 | (n & 0x7F)));
		return s;
	}

	// Stopa z událostí s absolutním časem v ticích
	struct TTrackBuilder
	{
		struct TEvent
		{
			uint32_t nTick;
			unsigned nOrder;
			TBytes Data;
		};
		std::vector<TEvent> Events;

		void Add(uint32_t nTick, std::initializer_list<int> Bytes)
		{
			TBytes s;
			for (int n : Bytes)
				s += char(n);
			Events.push_back({nTick, unsigned(Events.size()), s});
		}
		void Note(uint32_t nTick, uint32_t nLength, int nChannel, int nNote, int nVelocity)
		{
			Add(nTick, {0x90 | nChannel, nNote, nVelocity});
			Add(nTick + nLength, {0x80 | nChannel, nNote, 0});
		}
		TBytes Build(uint32_t nEndTick)
		{
			std::stable_sort(Events.begin(), Events.end(), [](const TEvent& a, const TEvent& b) { return a.nTick < b.nTick; });
			TBytes Data;
			uint32_t nLast = 0;
			for (const TEvent& Event : Events)
			{
				Data += VarLen(Event.nTick - nLast) + Event.Data;
				nLast = Event.nTick;
			}
			Data += VarLen(nEndTick > nLast ? nEndTick - nLast : 0) + TBytes{char(0xFF), 0x2F, 0};
			return "MTrk" + BE32(Data.size()) + Data;
		}
	};

	constexpr uint32_t Division = 480;
	constexpr uint32_t Bar = 4 * Division;
	constexpr unsigned Bars = 8;
	constexpr uint64_t LengthMicros = 16000000; // 8 taktů při 120 BPM

	// Programy kanálů (kanál 0 = MIDI 1)
	constexpr int PianoProgram = 0, BassProgram = 33, StringsProgram = 48, FluteProgram = 73;

	inline TBytes Build()
	{
		TTrackBuilder Tempo, Piano, Bass, Strings, Flute, Drums;
		Tempo.Add(0, {0xFF, 0x51, 3, 0x07, 0xA1, 0x20});       // 500000 µs = 120 BPM
		Tempo.Add(0, {0xF0, 5, 0x7E, 0x7F, 0x09, 0x01, 0xF7}); // GM System On

		// Nastavení kanálů v tiku 10 (až po GM System On)
		const struct
		{
			TTrackBuilder* pTrack;
			int nChannel, nProgram, nVolume, nPan;
		} Setup[] = {{&Piano, 0, PianoProgram, 100, 64}, {&Bass, 1, BassProgram, 110, 64}, {&Strings, 2, StringsProgram, 80, 40}, {&Flute, 3, FluteProgram, 90, 90}};
		for (const auto& s : Setup)
		{
			s.pTrack->Add(10, {0xC0 | s.nChannel, s.nProgram});
			s.pTrack->Add(10, {0xB0 | s.nChannel, 7, s.nVolume});
			s.pTrack->Add(10, {0xB0 | s.nChannel, 10, s.nPan});
		}
		Drums.Add(10, {0xB9, 7, 100});

		// Akordy C - Am - F - G, dvakrát
		static const int Chords[4][4] = {{60, 64, 67, 72}, {57, 60, 64, 69}, {53, 57, 60, 65}, {55, 59, 62, 67}};
		static const int Melody[8] = {84, 79, 81, 76, 77, 81, 79, 83};
		for (unsigned nBar = 0; nBar < Bars; ++nBar)
		{
			const uint32_t t = Division + nBar * Bar; // první nota v čase 0,5 s
			const int* const pChord = Chords[nBar % 4];
			const bool bLast = nBar == Bars - 1;
			for (unsigned nBeat = 0; nBeat < (bLast ? 2u : 4u); ++nBeat)
			{
				for (int i = 0; i < 4; ++i)
					Piano.Note(t + nBeat * Division, Division - 40, 0, pChord[i], 90);
				Bass.Note(t + nBeat * Division, Division - 60, 1, pChord[0] - 24, 100);
				Drums.Note(t + nBeat * Division, 100, 9, nBeat % 2 ? 38 : 36, 110);
				Drums.Note(t + nBeat * Division, 60, 9, 42, 80);
				Drums.Note(t + nBeat * Division + Division / 2, 60, 9, 42, 60);
			}
			if (!bLast)
			{
				for (int i = 0; i < 4; ++i)
					Strings.Note(t, Bar - 60, 2, pChord[i] - 12, 70);
				Flute.Note(t, Bar - 120, 3, Melody[nBar], 95);
				// Pitch bend nahoru a zpět ve druhé polovině taktu
				Flute.Add(t + Bar / 2, {0xE3, 0, 0x50});
				Flute.Add(t + Bar / 2 + Division, {0xE3, 0, 0x40});
			}
		}

		const uint32_t nEnd = Bars * Bar;
		return "MThd" + BE32(6) + TBytes{0, 1, 0, 6, char(Division >> 8), char(Division & 255)} + Tempo.Build(nEnd) + Piano.Build(nEnd) +
		       Bass.Build(nEnd) + Strings.Build(nEnd) + Flute.Build(nEnd) + Drums.Build(nEnd);
	}
}
