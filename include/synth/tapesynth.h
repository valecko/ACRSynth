//
// tapesynth.h
//
// ACRSynth: engine Tape – emulace Mellotronu / Chamberlinu (vlastní kód) nad vzorky
// uživatele ze složky [tape] path (tape/<sada>/*.wav), jádro CTapeCore.
// Varianta = sada pásků (podsložka), preset = charakter pásku (wow, flutter, délka, …).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _tapesynth_h
#define _tapesynth_h

#include <circle/types.h>

#include <string>
#include <vector>

#include "synth/synthbase.h"

class CTapeCore;
class CTapeSet;

class CTapeSynth : public CSynthBase
{
public:
	CTapeSynth(unsigned nSampleRate);
	virtual ~CTapeSynth() override;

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

	// CSynthBase: varianta = sada pásků, preset = charakter pásku
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	void ScanSets();
	bool LoadSet(size_t nIndex);

	CTapeCore* m_pCore;
	CTapeSet* m_pSet;
	std::string m_Directory;
	std::vector<std::string> m_Sets;
	size_t m_nVariant;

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
