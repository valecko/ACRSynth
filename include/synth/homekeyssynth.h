//
// homekeyssynth.h
//
// ACRSynth: engine Home Keys – levné domácí klávesy Casio s CPU GT913 (CTK-551,
// CTK-601, CTK-630, CTK-530, Celviano AP-10), emulace z MAME (BSD-3). ROM dodává
// uživatel do složky homekeys na SD (názvy souborů jako v MAME).
// Varianta = model, pro který je na SD ROM; preset = hlas (tone) na kanálu 1.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _homekeyssynth_h
#define _homekeyssynth_h

#include <circle/types.h>

#include "synth/homekeys/homekeyscore.h"
#include "synth/synthbase.h"

class CHomeKeysSynth : public CSynthBase
{
public:
	CHomeKeysSynth(unsigned nSampleRate);
	virtual ~CHomeKeysSynth() override;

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

	// CSynthBase: varianta = model, preset = hlas na kanálu 1
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	using TModel = CHomeKeysCore::TModel;
	static constexpr size_t ModelCount = CHomeKeysCore::ModelCount;

	bool StartModel(TModel Model);
	unsigned PresetCount() const;

	CHomeKeysCore* m_pCore;

	float m_nGain;
	float m_nVolume;
	int m_nChannel; // [homekeys] channel: 0 = všechny kanály beze změny, 1–16 = jen ten (na kanál 1)
	unsigned int m_nSilentFrames;

	char m_RomPath[96];
	TModel m_Models[ModelCount]; // modely s ROM na SD
	size_t m_nModels;
	volatile size_t m_nModelIndex;

	// Hlas na kanálu 1 (sledovaný z MIDI)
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
