//
// pdsynth.h
//
// ACRSynth: engine Pd – Pure Data (libpd, BSD-3-Clause) hraje patche .pd ze SD karty
// ([pd] path, výchozí pd/). Varianta = banka (podsložka), preset = patch (soubor .pd;
// soubory začínající "_" jsou abstrakce, ne presety). Složka pd/lib je sdílená
// cesta k abstrakcím (např. rev3~.pd). Jádro CPdCore (synth/pd/pdcore.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _pdsynth_h
#define _pdsynth_h

#include <circle/types.h>

#include <string>
#include <vector>

#include "synth/synthbase.h"

class CPdCore;

class CPdSynth : public CSynthBase
{
public:
	CPdSynth(unsigned nSampleRate);
	virtual ~CPdSynth() override;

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

	// CSynthBase: varianta = banka (podsložka), preset = patch
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	std::vector<std::string> ListPatches(size_t nBank) const;
	bool LoadPatch(size_t nBank, const std::vector<std::string>& Patches, size_t nIndex);
	void FlushLog();

	CPdCore* m_pCore;
	std::string m_Directory;
	std::vector<std::string> m_Banks;
	std::vector<std::string> m_Patches; // patche aktuální banky
	size_t m_nBank;
	size_t m_nPatch;
	bool m_bLoaded;

	float m_nGain;
	float m_nVolume;
	float m_nCCVolume;
	unsigned m_nSilentFrames;

	// Zátěž: doba Render() za 10 s hry, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
};

#endif
