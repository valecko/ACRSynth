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
	Sid,      // 21: SID engine (separate session; placeholder here)
	Chips,    // 22: Chips engine (separate session; placeholder here)
	Theremin, // 23: Theremin engine (separate session; placeholder here)
	Sampler,  // 24
};

#endif
