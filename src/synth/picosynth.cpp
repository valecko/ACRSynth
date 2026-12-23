//
// picosynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Pico engine (see picosynth.h). The instrument table and the
// constructor reading mt32-pi.cfg are in picoinstruments.cpp, so this file has
// no dependency on the instruments (host test tests/pico).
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

#include <circle/logger.h>

#include <cstdio>
#include <cstring>
#include <new>
#include <strings.h>

#include "lcd/ui.h"
#include "synth/picosynth.h"

LOGMODULE("pico");

CPicoSynth::CPicoSynth(unsigned nSampleRate, const TPicoInstrumentInfo* pInstruments, size_t nInstruments, const char* pDefaultKey)
	: CSynthBase(nSampleRate),
	  m_pInstruments(pInstruments),
	  m_nInstruments(nInstruments < MaxInstruments ? nInstruments : MaxInstruments),
	  m_pDefaultKey(pDefaultKey),
	  m_pInstrument(nullptr),
	  m_nInstrument(0),
	  m_States{},
	  m_nMasterVolume(100)
{
}

CPicoSynth::~CPicoSynth()
{
	delete m_pInstrument;
}

size_t CPicoSynth::FindInstrument(const char* pKey) const
{
	for (size_t i = 0; pKey && i < m_nInstruments; ++i)
		if (!strcasecmp(pKey, m_pInstruments[i].pKey))
			return i;
	return m_nInstruments;
}

bool CPicoSynth::Initialize()
{
	if (m_nInstruments == 0)
	{
		m_pInitError = "No instruments";
		return false;
	}

	size_t nWanted = FindInstrument(m_pDefaultKey);
	if (nWanted >= m_nInstruments)
	{
		LOGWARN("Unknown instrument '%s'", m_pDefaultKey ? m_pDefaultKey : "");
		nWanted = m_nInstruments;
	}

	// Pořadí pokusů: nástroj z konfigurace, nástroje bez dat na SD kartě
	// (Solina, hraje vždy), nakonec ostatní
	for (int nPass = 0; nPass < 3; ++nPass)
		for (size_t i = 0; i < m_nInstruments; ++i)
		{
			const bool bNoData = m_pInstruments[i].pNeed == nullptr;
			if ((nPass == 0 && i != nWanted) || (nPass == 1 && (i == nWanted || !bNoData)) ||
			    (nPass == 2 && (i == nWanted || bNoData)))
				continue;
			if (SelectInstrument(i))
			{
				if (i != nWanted && nWanted < m_nInstruments)
					LOGWARN("%s not available (%s), playing %s", m_pInstruments[nWanted].pName,
					        m_States[nWanted].pError, m_pInstruments[i].pName);
				return true;
			}
		}

	// Nehraje žádný nástroj: důvod podle nástroje z konfigurace
	m_pInitError = m_States[nWanted < m_nInstruments ? nWanted : 0].pError;
	return false;
}

bool CPicoSynth::SelectInstrument(size_t nIndex)
{
	if (nIndex >= m_nInstruments)
		return false;

	// Starý nástroj nejdřív uvolnit (RAM), zvuk a UI mezitím vidí „žádný nástroj“
	m_Lock.Acquire();
	CSynthBase* const pOld = m_pInstrument;
	const size_t nOld = m_nInstrument;
	m_pInstrument = nullptr;
	m_nInstrument = nIndex;
	m_Lock.Release();

	if (pOld)
	{
		TState& Old = m_States[nOld];
		Old.bSaved = true;
		Old.nVariant = pOld->GetVariantIndex();
		Old.nPreset = pOld->GetPresetIndex();
		pOld->AllSoundOff();
		delete pOld;
	}

	const TPicoInstrumentInfo& Info = m_pInstruments[nIndex];
	TState& State = m_States[nIndex];
	CSynthBase* const pNew = Info.pCreate(m_nSampleRate);
	if (!pNew || !pNew->Initialize())
	{
		State.pError = pNew && pNew->GetInitError() ? pNew->GetInitError() : "Init failed";
		LOGWARN("%s: %s", Info.pName, State.pError);
		delete pNew;
		return false;
	}

	// Návrat k nástroji: poslední banka / režim a preset
	State.pError = nullptr;
	pNew->SetUserInterface(m_pUI);
	pNew->SetMasterVolume(m_nMasterVolume);
	if (State.bSaved)
	{
		if (State.nVariant != pNew->GetVariantIndex())
			pNew->SetVariant(State.nVariant);
		pNew->SetPreset(State.nPreset);
	}

	m_Lock.Acquire();
	m_pInstrument = pNew;
	m_Lock.Release();

	LOGNOTE("Instrument %s", Info.pName);
	return true;
}

// Počet variant vybraného nástroje (nedostupný nebo bez variant = 1)
size_t CPicoSynth::GetSubVariantCount() const
{
	const size_t nCount = m_pInstrument ? m_pInstrument->GetVariantCount() : 0;
	return nCount > 1 ? nCount : 1;
}

// Index varianty Pico -> nástroj a jeho varianta (jiný nástroj = varianta 0)
void CPicoSynth::Decode(size_t nIndex, size_t& nInstrument, size_t& nSubVariant) const
{
	const size_t nCurrent = m_nInstrument;
	const size_t nSub = GetSubVariantCount();
	nSubVariant = 0;
	if (nIndex < nCurrent)
		nInstrument = nIndex;
	else if (nIndex < nCurrent + nSub)
	{
		nInstrument = nCurrent;
		nSubVariant = nIndex - nCurrent;
	}
	else
		nInstrument = nIndex - nSub + 1;
}

size_t CPicoSynth::GetVariantCount() const
{
	LockConst();
	const size_t nCount = m_nInstruments - 1 + GetSubVariantCount();
	UnlockConst();
	return nCount;
}

size_t CPicoSynth::GetVariantIndex() const
{
	LockConst();
	const size_t nIndex = m_nInstrument + (m_pInstrument && GetSubVariantCount() > 1 ? m_pInstrument->GetVariantIndex() : 0);
	UnlockConst();
	return nIndex;
}

void CPicoSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;

	LockConst();
	const TPicoInstrumentInfo& Info = m_pInstruments[m_nInstrument];
	if (!m_pInstrument)
		snprintf(pBuffer, nSize, "%s N/A", Info.pName);
	else if (m_pInstrument->GetVariantCount() == 0)
		snprintf(pBuffer, nSize, "%s", Info.pName);
	else
	{
		// „D-50 Presets“, „M1 Factory“; „Solina Phaser“ bez zdvojeného názvu
		char Sub[48];
		m_pInstrument->GetVariantName(Sub, sizeof(Sub));
		if (!strncmp(Sub, Info.pName, strlen(Info.pName)))
			snprintf(pBuffer, nSize, "%s", Sub);
		else
			snprintf(pBuffer, nSize, "%s %s", Info.pName, Sub);
	}
	UnlockConst();
}

bool CPicoSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;

	size_t nInstrument, nSubVariant;
	Decode(nIndex, nInstrument, nSubVariant);
	if (nInstrument != m_nInstrument)
		return SelectInstrument(nInstrument);

	// Nedostupný nástroj: znovu zkusit (data mohla přibýt, ve Windows)
	if (!m_pInstrument)
		return SelectInstrument(nInstrument);

	// Varianta téhož nástroje; ukazatel mění jen toto vlákno, zámek není potřeba
	return m_pInstrument->GetVariantCount() > 1 ? m_pInstrument->SetVariant(nSubVariant) : true;
}

// Co nahrát a kam (nástroj s daty), jinak proč selhal
const char* CPicoSynth::GetNeed() const
{
	const char* pNeed = m_pInstruments[m_nInstrument].pNeed;
	const char* pError = m_States[m_nInstrument].pError;
	return pNeed ? pNeed : pError ? pError : "Not available";
}

const char* CPicoSynth::GetOptionalRomNote(const char*& pNeed) const
{
	// Čte se bez zámku (UI jádro): jen index a ukazatel, texty jsou literály
	const size_t nInstrument = m_nInstrument;
	pNeed = nullptr;
	if (m_pInstrument)
		return nullptr;
	pNeed = m_pInstruments[nInstrument].pNeed;
	const char* pError = m_States[nInstrument].pError;
	return pError ? pError : "Instrument N/A";
}

// Nedostupný nástroj má jeden „preset“ s textem, co nahrát a kam (OLED)
size_t CPicoSynth::GetPresetCount() const
{
	LockConst();
	const size_t nCount = m_pInstrument ? m_pInstrument->GetPresetCount() : 1;
	UnlockConst();
	return nCount;
}

size_t CPicoSynth::GetPresetIndex() const
{
	LockConst();
	const size_t nIndex = m_pInstrument ? m_pInstrument->GetPresetIndex() : 0;
	UnlockConst();
	return nIndex;
}

void CPicoSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;

	LockConst();
	if (m_pInstrument)
		m_pInstrument->GetPresetName(pBuffer, nSize);
	else
		snprintf(pBuffer, nSize, "%s", GetNeed());
	UnlockConst();
}

bool CPicoSynth::SetPreset(size_t nIndex)
{
	return m_pInstrument ? m_pInstrument->SetPreset(nIndex) : nIndex == 0;
}

void CPicoSynth::HandleMIDIShortMessage(u32 nMessage)
{
	m_Lock.Acquire();
	if (m_pInstrument)
		m_pInstrument->HandleMIDIShortMessage(nMessage);
	m_Lock.Release();

	if ((nMessage & 0xFF) != 0xFF)
		CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CPicoSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	m_Lock.Acquire();
	if (m_pInstrument)
		m_pInstrument->HandleMIDISysExMessage(pData, nSize);
	m_Lock.Release();
}

bool CPicoSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pInstrument && m_pInstrument->IsActive();
	m_Lock.Release();
	return bActive;
}

void CPicoSynth::AllSoundOff()
{
	m_Lock.Acquire();
	if (m_pInstrument)
		m_pInstrument->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CPicoSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nMasterVolume = nVolume;
	if (m_pInstrument)
		m_pInstrument->SetMasterVolume(nVolume);
	m_Lock.Release();
}

size_t CPicoSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();
	if (m_pInstrument)
		m_pInstrument->Render(pOutBuffer, nFrames);
	else
		memset(pOutBuffer, 0, nFrames * 2 * sizeof(*pOutBuffer));
	m_Lock.Release();
	return nFrames;
}

size_t CPicoSynth::Render(s16* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();
	if (m_pInstrument)
		m_pInstrument->Render(pOutBuffer, nFrames);
	else
		memset(pOutBuffer, 0, nFrames * 2 * sizeof(*pOutBuffer));
	m_Lock.Release();
	return nFrames;
}

void CPicoSynth::ReportStatus() const
{
	LockConst();
	if (m_pInstrument)
	{
		// SetUserInterface() volá hostitel až po Initialize()
		m_pInstrument->SetUserInterface(m_pUI);
		m_pInstrument->ReportStatus();
	}
	else if (m_pUI)
	{
		char Text[32];
		snprintf(Text, sizeof(Text), "%s N/A", m_pInstruments[m_nInstrument].pName);
		m_pUI->ShowSystemMessage(Text);
	}
	UnlockConst();
}

void CPicoSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	m_Lock.Acquire();
	if (m_pInstrument)
		m_pInstrument->UpdateLCD(LCD, nTicks);
	else
	{
		char Text[32];
		snprintf(Text, sizeof(Text), "%s N/A", m_pInstruments[m_nInstrument].pName);
		LCD.Print(Text, 0, 0, true, false);
		if (LCD.Height() >= 2)
			LCD.Print(GetNeed(), 0, 1, true, false);
	}
	m_Lock.Release();
}
