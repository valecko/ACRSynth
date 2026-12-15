//
// ensoniqsynth.h
//
// ACRSynth: engine Ensoniq – VFX / VFX-SD / SD-1 / SD-1 32 (68000 + ES5505 OTIS +
// ES5510 ESP s původním firmwarem, port z MAME, BSD-3). ROM dodává uživatel do
// složek ensoniq/vfx, ensoniq/vfxsd, ensoniq/sd1, ensoniq/sd132 na SD.
// Varianta = model (jen ten, jehož ROM jsou na SD), preset = program INT0–INT9
// (60, názvy přečtené z VFD firmwaru).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _ensoniqsynth_h
#define _ensoniqsynth_h

#include <circle/types.h>

#include "synth/ensoniq/ensoniqcore.h"
#include "synth/synthbase.h"

class CEnsoniqSynth : public CSynthBase
{
public:
	CEnsoniqSynth(unsigned nSampleRate);
	virtual ~CEnsoniqSynth() override;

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

	// CSynthBase: varianta = model s ROM na SD
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	// CSynthBase: preset = program (MIDI program change na kanálu firmwaru)
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	// ROM modelu načtené z SD (firmware + vzorky)
	struct TRomSet
	{
		u8* pData[7] = {};
		size_t nSize[7] = {};
		~TRomSet();
	};
	bool HasRoms(CEnsoniqCore::TModel Model) const;
	bool LoadRoms(CEnsoniqCore::TModel Model, TRomSet& Set, CEnsoniqCore::TRoms& Roms);
	bool StartModel(CEnsoniqCore::TModel Model);

	CEnsoniqCore* m_pCore;

	// Modely, které mají ROM na SD (pořadí variant)
	CEnsoniqCore::TModel m_Models[CEnsoniqCore::ModelCount];
	unsigned m_nModels;
	unsigned m_nModelIndex;

	float m_nGain;
	float m_nVolume;
	bool m_bEffects;
	int m_nChannel; // 0 = všechny kanály, 1–16 = jen tento (předá se jako kanál 1)
	unsigned int m_nSilentFrames;

	volatile u8 m_nProgram;

	// Zátěž: doba Render() za 10 s výstupu, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
};

#endif
