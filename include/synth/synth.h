//
// synth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// mt32-pi is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
// FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
// details.
//
// You should have received a copy of the GNU General Public License along with
// mt32-pi. If not, see <http://www.gnu.org/licenses/>.
//

#ifndef _synth_h
#define _synth_h

// ACRSynth: hodnota = číslo enginu v menu a v SysEx F0 7D 03 xx F7. Pořadí enginů v menu
// se řídí jen tímto výčtem (CPanel řadí podle něj); při přečíslování přeskládej výčet
// a ENUM_SYSTEMDEFAULTSYNTH v config.h (hlídá to static_assert v config.cpp).
enum class TSynth
{
	MT32,      // 0
	SoundFont, // 1
	AudioPCI,  // 2
	GZ70SP,    // 3
	OPL4,      // 4
	SC55,      // 5
	SC88,      // 6
	SoundScape,// 7
	TG100,     // 8
	XG,        // 9
	Ensoniq,   // 10
	HomeKeys,  // 11
	JV880,     // 12 // only built with JV880=1 (ACRSYNTH_JV880)
	EPiano,    // 13
	Piano,     // 14
	Aeolus,    // 15
	Combo,     // 16
	Hammond,   // 17
	Bristol,   // 18
	CZ101,     // 19
	JX10,      // 20
	MiniSynth, // 21
	Obxd,      // 22
	Open303,   // 23
	Vector,    // 24
	Dexed,     // 25
	FMChips,   // 26
	Imfc,      // 27
	OPL3,      // 28
	TX81Z,     // 29
	Chips,     // 30
	SID,       // 31
	Faust,     // 32
	Guitar,    // 33
	Physical,  // 34
	Stk,       // 35
	Amy,       // 36
	Plaits,    // 37
	Granular,  // 38
	Sampler,   // 39
	Tape,      // 40
	Theremin,  // 41
	Csound,    // 42
	Pd,        // 43
	AWE32,     // 44
	GUS,       // 45
	Paula,     // 46
	LinnDrum,  // 47
	DMX,       // 48
	Speech,    // 49
	SNES,      // 50
	Pico,      // 51 // D-50, M1, Solina (PicoVintageSynthCollection)
	TR707,     // 52
	RZ1,       // 53
	MKS20,     // 54
	MIDIverb,  // 55
	Prophet5,  // 56 // Prophet-5 a Six-Trak (MAME)
	Geonkick,  // 57 // perkusní syntéza Geonkick
	Adpcm,     // 58 // ADPCM/PCM čipy z MAME (57 = Geonkick, jiná větev)
	Demoscene, // 59 // WaveSabre Falcon / Slaughter a Tunefish 4
};

// ACRSynth: poslední engine (počet enginů = LastSynth + 1)
constexpr TSynth LastSynth = TSynth::Demoscene;

#endif
