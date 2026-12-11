//
// tg100synth.h
//
// ACRSynth: engine TG100 – GM modul Yamaha TG100 (H8/520 + GEW8 + YM3413, port
// z MAME, BSD-3). ROM xk731c0.ic4 (firmware) a xk992a0.ic6 (vzorky) dodává
// uživatel do složky tg100 na SD. Preset = GM program na kanálu 1 (128),
// varianty nejsou.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _tg100synth_h
#define _tg100synth_h

#include <circle/types.h>

#include "synth/tg100/tg100core.h"
#include "synth/synthbase.h"

class CTG100Synth : public CSynthBase
{
public:
	CTG100Synth(unsigned nSampleRate);
	virtual ~CTG100Synth() override;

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

	// CSynthBase: preset = GM program na kanálu 1
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	u8* LoadRom(const char* pName, size_t nSize, u32 nCRC);

	CTG100Core* m_pCore;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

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
