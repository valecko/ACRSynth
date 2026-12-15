//
// csoundsynth.h
//
// ACRSynth: engine Csound – Csound 7 (LGPL 2.1+) hraje soubory .csd ze SD karty
// ([csound] path, výchozí csound/). Varianta = banka (podsložka), preset = soubor .csd.
// Knoby CC 20-27 a táhla CC 70-77 nastavují řídicí kanály k1-k8 a f1-f8 (0-1),
// CC 7 hlasitost enginu (kanál f9). Jádro CCsoundCore (synth/csound/csoundcore.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _csoundsynth_h
#define _csoundsynth_h

#include <circle/types.h>

#include <string>
#include <vector>

#include "synth/synthbase.h"

class CCsoundCore;

class CCsoundSynth : public CSynthBase
{
public:
	CCsoundSynth(unsigned nSampleRate);
	virtual ~CCsoundSynth() override;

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

	// CSynthBase: varianta = banka (podsložka), preset = soubor .csd
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Počet znějících hlasů (kanál "voices" v .csd)
	unsigned GetVoices() const { return m_nVoices; }

private:
	static constexpr unsigned KnobChannels = 17; // k1-k8, f1-f9

	std::vector<std::string> ListPresets(size_t nBank) const;
	bool LoadPreset(size_t nBank, const std::vector<std::string>& Presets, size_t nIndex);
	void ApplyChannels();
	void FlushLog();

	CCsoundCore* m_pCore;
	std::string m_Directory;
	std::vector<std::string> m_Banks;
	std::vector<std::string> m_Presets; // soubory .csd aktuální banky
	size_t m_nBank;
	size_t m_nPreset;
	bool m_bLoaded;

	// Poslední hodnoty knobů / táhel (< 0 = nepohnuto): po načtení jiného .csd se
	// nastaví znovu, jinak platí výchozí hodnoty z .csd (chn_k)
	float m_Channels[KnobChannels];

	float m_nGain;
	float m_nVolume;
	float m_nCCVolume;
	unsigned m_nSilentFrames;
	volatile unsigned m_nVoices;

	// Zátěž: doba Render() za 10 s hry, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
};

#endif
