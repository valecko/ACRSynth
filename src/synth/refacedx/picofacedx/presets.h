// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71

// include/presets.h
//
// Built-in DX preset table: the 32 real Yamaha reface DX factory-bank
// voices (Program Change 0-31, Bank1-1..8/Bank2-1..8/Bank3-1..8/Bank4-1..8,
// confirmed against the official Yamaha Data List), parsed byte-exact from
// the official .syx factory dumps shipped with the ESP32 reference project
// this codebase's FM engine was ported from
// (tools/refacedx/RDX-Reface-DX-emu/RDX/data/patches/*.syx) via a one-time
// host tool (see src/presets.cpp for provenance). Array order is deliberate
// and matches the real Program Change mapping exactly -- do not reorder.
#pragma once
#include "dx_engine/RDX_Types.h"

#define DX_NPRESETS 32

struct DxPreset {
    const char* name;
    RDX_Patch patch;
};

extern const DxPreset dxPresets[DX_NPRESETS];

// ACRSynth: the preset_* IPC functions of the RP2350 firmware are removed.
