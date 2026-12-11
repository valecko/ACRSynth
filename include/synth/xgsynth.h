//
// xgsynth.h
//
// ACRSynth: engine XG – GM/XG moduly Yamaha DB50XG, MU10 a MU50 (H8/300H + SWP00,
// port z MAME, BSD-3). Firmware a vlnovou ROM dodává uživatel do složky xg na SD.
// Varianta = model, pro který je na SD firmware (vlnová ROM je u všech stejná);
// preset = GM program na kanálu 1 (128).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _xgsynth_h
#define _xgsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"
#include "synth/xg/xgcore.h"

class CXGSynth : public CSynthBase
{
public:
	CXGSynth(unsigned nSampleRate);
	virtual ~CXGSynth() override;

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

	// CSynthBase: varianta = model, preset = GM program na kanálu 1
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	using TModel = CXGCore::TModel;
	static constexpr size_t ModelCount = static_cast<size_t>(TModel::Count);

	bool StartModel(TModel Model);
	u8* LoadWave();

	CXGCore* m_pCore;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	char m_RomPath[96];
	TModel m_Models[ModelCount]; // modely s firmwarem na SD
	size_t m_nModels;
	volatile size_t m_nModelIndex;

	// Program na kanálu 1 (sledovaný z MIDI)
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
