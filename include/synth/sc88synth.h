//
// sc88synth.h
//
// ACRSynth: engine SC-88 – Roland Sound Canvas SC-88 a SC-88Pro (H8/510 + XP
// + LSP s původním firmwarem, port z MAME, BSD-3). ROM ze sad MAME sc88 /
// sc88pro dodává uživatel do složky sc88 na SD (poznají se podle CRC32).
// Varianta = model (podle ROM na SD), preset = GM program na kanálu 1.
// Na Raspberry Pi 3 se nespouští (emulace potřebuje víc než celé jádro,
// README_SC88.md), jen ve Windows.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _sc88synth_h
#define _sc88synth_h

#include <circle/types.h>

#include "synth/sc88/sc88core.h"
#include "synth/synthbase.h"

class CSC88Synth : public CSynthBase
{
public:
	CSC88Synth(unsigned nSampleRate);
	virtual ~CSC88Synth() override;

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
	using TModel = CSC88Core::TModel;
	static constexpr size_t ModelCount = CSC88Core::ModelCount;
	static constexpr size_t MaxRoms = 16;

	void ScanRoms();
	bool HasModel(TModel Model) const;
	bool StartModel(TModel Model);
	bool ReadFile(const char* pName, u8* pBuffer, size_t nSize) const;

	CSC88Core* m_pCore;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	// Nalezené ROM: položka tabulky CSC88Core::GetRomTable() -> název souboru
	char m_RomPath[96];
	char m_RomFiles[MaxRoms][64];
	TModel m_Models[ModelCount]; // modely s úplnou sadou ROM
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
