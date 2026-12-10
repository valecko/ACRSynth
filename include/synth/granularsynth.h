//
// granularsynth.h
//
// ACRSynth: engine Granular – granulární syntéza z bloků Mutable Instruments Beads
// (https://github.com/pichenettes/eurorack, MIT), jádro CGranularCore.
// Varianta = zdroj zrn (vestavěné zdroje a soubory WAV z [granular] path),
// preset = sada nastavení (hustota, velikost, pozice, rozptyl, …).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _granularsynth_h
#define _granularsynth_h

#include <circle/types.h>

#include <string>
#include <vector>

#include "synth/synthbase.h"

class CGranularCore;

class CGranularSynth : public CSynthBase
{
public:
	CGranularSynth(unsigned nSampleRate);
	virtual ~CGranularSynth() override;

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

	// CSynthBase: varianta = zdroj zrn, preset = sada nastavení
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	void ScanFiles();
	bool LoadVariant(size_t nIndex);

	CGranularCore* m_pCore;
	std::string m_Directory;          // "SD:granular"
	std::vector<std::string> m_Files; // soubory WAV (varianty za vestavěnými zdroji)
	size_t m_nVariant;
	const char* m_pLoadError;         // poslední chyba načtení WAV (OLED řádek 2)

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
