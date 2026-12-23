//
// picosynth.h
//
// ACRSynth: Pico engine – the instruments of PicoVintageSynthCollection (Michi71,
// GPL-3.0-or-later) as one engine: Roland D-50, Korg M1, ARP Solina (later
// Prophet VS). Only the selected instrument is created and initialized (RAM and
// CPU of the Pi 3); switching the variant to another instrument frees the old
// one first. Variant = instrument (the selected one expanded to its own banks /
// modes), preset = program of the selected instrument.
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

#ifndef _picosynth_h
#define _picosynth_h

#include <circle/types.h>

#include "synth/picoinstrument.h"
#include "synth/synthbase.h"

// Rozhraní nástroje: nástroj je obyčejný CSynthBase (vlastní Initialize, MIDI,
// Render, varianty a presety). Pico ho jen vytvoří, přepíná a předává mu vše.
struct TPicoInstrumentInfo
{
	const char* pName; // název na OLED a v názvu varianty ("D-50")
	const char* pKey;  // hodnota [pico] instrument a default_synth ("d50")
	const char* pNeed; // co nahrát a kam, max. 21 znaků ("PCM ROMs -> d50/"); nullptr = bez dat
	CSynthBase* (*pCreate)(unsigned nSampleRate);
};

// Tabulka nástrojů (src/synth/picoinstruments.cpp), pořadí = TPicoInstrument
extern const TPicoInstrumentInfo PicoInstruments[PicoInstrumentCount];

class CPicoSynth : public CSynthBase
{
public:
	// Nástroje z tabulky PicoInstruments, výchozí nástroj z [pico] instrument
	// (definováno v picoinstruments.cpp)
	CPicoSynth(unsigned nSampleRate);
	// Vlastní tabulka (host test); pDefaultKey = klíč nástroje po startu
	CPicoSynth(unsigned nSampleRate, const TPicoInstrumentInfo* pInstruments, size_t nInstruments, const char* pDefaultKey);
	virtual ~CPicoSynth() override;

	// CSynthBase
	virtual bool Initialize() override;
	virtual void HandleMIDIShortMessage(u32 nMessage) override;
	virtual void HandleMIDISysExMessage(const u8* pData, size_t nSize) override;
	virtual bool IsActive() override;
	virtual void AllSoundOff() override;
	virtual void SetMasterVolume(u8 nVolume) override;
	virtual size_t Render(s16* pOutBuffer, size_t nFrames) override;
	virtual size_t Render(float* pOutBuffer, size_t nFrames) override;
	virtual void ReportStatus() const override;
	virtual void UpdateLCD(CLCD& LCD, unsigned int nTicks) override;

	// Varianty: nástroje v pořadí tabulky, vybraný nástroj rozvinutý do svých
	// variant (banky D-50 / M1, režimy Soliny)
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Profil knobů a táhel = vybraný nástroj (CControllerMap)
	virtual int GetControllerProfile() const override { return static_cast<int>(m_nInstrument); }

	// Nástroj bez svých dat (ROM, pásky): důvod a co nahrát a kam (OLED, info displej)
	virtual const char* GetOptionalRomNote(const char*& pNeed) const override;

	// Vybraný nástroj (index v tabulce) a jestli běží (false = chybí ROM apod.)
	size_t GetInstrument() const { return m_nInstrument; }
	bool IsInstrumentReady() const { return m_pInstrument != nullptr; }
	bool SelectInstrument(size_t nIndex);

private:
	// Rezerva nad PicoInstrumentCount (dřív 8 – nástroje od 9. dál nebyly v menu)
	static constexpr size_t MaxInstruments = 16;
	static_assert(PicoInstrumentCount <= MaxInstruments, "MaxInstruments too small");

	struct TState
	{
		const char* pError; // proč nástroj naposledy selhal; nullptr = neselhal
		bool bSaved;        // varianta a preset po posledním opuštění nástroje
		size_t nVariant;
		size_t nPreset;
	};

	size_t FindInstrument(const char* pKey) const;
	size_t GetSubVariantCount() const;
	const char* GetNeed() const;
	void Decode(size_t nIndex, size_t& nInstrument, size_t& nSubVariant) const;
	void LockConst() const { const_cast<CSpinLock&>(m_Lock).Acquire(); }
	void UnlockConst() const { const_cast<CSpinLock&>(m_Lock).Release(); }

	const TPicoInstrumentInfo* m_pInstruments;
	size_t m_nInstruments;
	const char* m_pDefaultKey;

	// Vybraný nástroj; ukazatel mění jen SelectInstrument() pod m_Lock, ostatní
	// vlákna (zvuk, UI, MIDI) ho používají jen pod m_Lock
	CSynthBase* volatile m_pInstrument;
	volatile size_t m_nInstrument;
	TState m_States[MaxInstruments];
	u8 m_nMasterVolume;
};

#endif
