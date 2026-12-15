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

enum class TSynth
{
	MT32,
	SoundFont,
	Hammond,
	Dexed,
	OPL3,
	MiniSynth,
	Open303,
	Plaits,
	Amy,
	JV880, // only built with JV880=1 (ACRSYNTH_JV880)
	Physical,
	EPiano,
	Stk,
	Aeolus,
	JX10,
	Obxd,
	Piano,
	Imfc,
	SC55,
	SoundScape,
	OPL4,
	SID,
	Chips,
	Theremin, // 23
	Sampler,  // 24
	AudioPCI, // 25
	FMChips,  // 26
	Granular, // 27
	Vector,   // 28
	Faust,    // 29
	Tape,     // 30
	Bristol,  // 31
	TX81Z,    // 32
	CZ101,    // 33
	GZ70SP,   // 34
	XG,       // 35
	TG100,    // 36
	Pd,       // 37
	Combo,    // 38
	HomeKeys, // 39
	Ensoniq,  // 40
	SC88,     // 41 (engine SC-88 je ve vlastní větvi; tady jen zástupce čísla)
	Guitar,   // 42
};

#endif
