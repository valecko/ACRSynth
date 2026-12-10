//
// faustsynth.h
//
// ACRSynth: engine Faust – fyzikální modely nástrojů (smyčce, flétna, klarinet,
// žestě, zvony, hrací strojek a paličkové nástroje, kytary a harfa) napsané ve Faustu
// (physmodels.lib, GRAME / CCRMA) a předgenerované do C++ (tests/faust/generate.sh);
// jádro CFaustCore. Varianta = nástroj, preset = sada parametrů modelu s názvem.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _faustsynth_h
#define _faustsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CFaustCore;

class CFaustSynth : public CSynthBase
{
public:
	CFaustSynth(unsigned nSampleRate);
	virtual ~CFaustSynth() override;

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

	// CSynthBase: varianta = nástroj, preset = sada parametrů
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	CFaustCore* m_pCore;

	float m_nGain;
	float m_nVolume;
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
