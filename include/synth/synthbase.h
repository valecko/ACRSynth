//
// synthbase.h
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

#ifndef _synthbase_h
#define _synthbase_h

#include <circle/spinlock.h>
#include <circle/types.h>

#include "lcd/lcd.h"
#include "lcd/ui.h"
#include "midimonitor.h"

class CSynthBase
{
public:
	CSynthBase(unsigned int nSampleRate)
		: m_Lock(TASK_LEVEL),
		  m_nSampleRate(nSampleRate),
		  m_pUI(nullptr)
	{
	}

	virtual ~CSynthBase() = default;

	virtual bool Initialize() = 0;
	virtual void HandleMIDIShortMessage(u32 nMessage) { m_MIDIMonitor.OnShortMessage(nMessage); };
	virtual void HandleMIDISysExMessage(const u8* pData, size_t nSize) = 0;
	virtual bool IsActive() = 0;
	virtual void AllSoundOff() { m_MIDIMonitor.AllNotesOff(); };
	virtual void SetMasterVolume(u8 nVolume) = 0;
	virtual size_t Render(s16* pOutBuffer, size_t nFrames) = 0;
	virtual size_t Render(float* pOutBuffer, size_t nFrames) = 0;
	virtual void ReportStatus() const = 0;
	virtual void UpdateLCD(CLCD& LCD, unsigned int nTicks) = 0;
	void SetUserInterface(CUserInterface* pUI) { m_pUI = pUI; }

	// ACRSynth: výběr tlačítky hatu a zobrazení na OLED (CPanel).
	// Varianta = banka, SoundFont, sada ROM nebo režim enginu; preset = program /
	// patch / registrace. Engine bez variant nebo presetů vrací počet 0.
	// Názvy jsou krátké (do ~20 znaků) a odpovídají aktuálnímu stavu, i když se
	// změnil MIDI zprávou (program change). Set...() nesmí ukazovat systémové
	// zprávy na LCD a vrací false, když index nelze použít. Volá se z hlavního
	// jádra (tlačítka), Get...() i z UI jádra: jen čtení stavu, bez zámků
	// blokujících audio.
	virtual size_t GetVariantCount() const { return 0; }
	virtual size_t GetVariantIndex() const { return 0; }
	virtual void GetVariantName(char* pBuffer, size_t nSize) const { if (nSize) pBuffer[0] = '\0'; }
	virtual bool SetVariant(size_t nIndex) { (void)nIndex; return false; }

	virtual size_t GetPresetCount() const { return 0; }
	virtual size_t GetPresetIndex() const { return 0; }
	virtual void GetPresetName(char* pBuffer, size_t nSize) const { if (nSize) pBuffer[0] = '\0'; }
	virtual bool SetPreset(size_t nIndex) { (void)nIndex; return false; }

	// ACRSynth: skupiny enginu jsou v menu samostatné položky (SoundFont:
	// podsložky soundfonts/), varianty jsou jen ze zvolené skupiny; -1 = bez skupin
	virtual int GetGroupIndex() const { return -1; }
	virtual bool SetGroup(size_t nGroup) { (void)nGroup; return false; }

	// ACRSynth: short reason (string literal, max. 21 chars for the OLED) why
	// Initialize() failed, e.g. "Missing yrw801.rom"; nullptr = unknown. Read by
	// the host before deleting the engine (CPanel::SetInitError).
	const char* GetInitError() const { return m_pInitError; }

	// ACRSynth: optional ROM that the engine's current part could use but did not
	// find (the engine plays without it). Returns a short note (string literal,
	// max. 21 chars for the OLED, e.g. "No YM2608 rhythm ROM") and sets pNeed to
	// what to copy where (e.g. "ROM -> fmchips/"); nullptr = nothing missing.
	// Shown by CPanel (OLED) and CInfoScreen; read from the UI core, no locks.
	virtual const char* GetOptionalRomNote(const char*& pNeed) const { pNeed = nullptr; return nullptr; }

	// ACRSynth: placeholder of an engine that is not available (CPanel)
	virtual bool IsUnavailable() const { return false; }

	// ACRSynth: knob/fader profile of the engine's current part (Pico: instrument)
	// for CControllerMap; -1 = the engine's own profile
	virtual int GetControllerProfile() const { return -1; }

	CSpinLock m_Lock;
	const char* m_pInitError = nullptr;
	unsigned int m_nSampleRate;
	CMIDIMonitor m_MIDIMonitor;
	CUserInterface* m_pUI;
};

#endif
