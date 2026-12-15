//
// sc88core.h
//
// ACRSynth: engine SC-88 – Roland Sound Canvas SC-88 (1994) a SC-88Pro (1996).
// Emuluje se celý stroj: CPU HD6415108 (H8/510, jádro H8/500, 10 MHz) s
// firmwarem, PCM čip „XP“ MBCS30109 (64 hlasů + efektový DSP), na Pro i
// inzertní efektový procesor LSP MB87837; port z MAME (BSD-3,
// include/synth/sc88/sc88emu.h, roland_xp.h, roland_lsp.h, jádro a periferie
// H8/500 sdílené s TG100 v include/synth/h8500/). Sub-CPU M38881M2 není
// vyčtený, MAME (a tedy i my) má jeho HLE: MIDI jde po bajtech s rozestupem
// 320 µs do HLE, které zprávy předá firmwaru přes dual-port RAM.
//
// Firmware a vlnové ROM nejsou volně šiřitelné, načítají se ze SD karty
// (sc88/), poznají se podle CRC32 (tabulka GetRomTable()).
//
// Nativní kmitočet: rámec XP = 64 hlasů × 4 cykly 8,192 MHz = 32 kHz stereo;
// převádí se na výstupní polyfázovým filtrem windowed-sinc (64 odboček,
// Kaiser, jako TG100, XG a GZ-70SP).
//
// Nezávisí na Circle (host test tests/sc88); zámky a zátěž řeší obal
// CSC88Synth (src/synth/sc88synth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _sc88core_h
#define _sc88core_h

#include <stddef.h>
#include <stdint.h>

namespace SC88Emu
{
	class sc88_device;
}

class CSC88Core
{
public:
	enum class TModel
	{
		SC88,
		SC88Pro,
	};
	static constexpr unsigned ModelCount = 2;

	// Soubor ROM ze sady MAME (sc88, sc88pro)
	struct TRomInfo
	{
		const char* pName;   // název v sadě MAME
		uint32_t nCRC32;
		uint32_t nSize;
		TModel Model;
		int nChip;           // -1 = firmware, jinak pořadí vlnové ROM
		bool bWordSwap;      // firmware s prohozenými bajty slov (ROM_LOAD16_WORD_SWAP)
		const char* pVersion;
	};

	static constexpr unsigned ProgramCount = 128;
	static constexpr uint64_t CPUClock = 10000000;
	static constexpr double NativeRate = 32000.0;

	CSC88Core(unsigned nSampleRate);
	~CSC88Core();

	static const TRomInfo* GetRomTable(size_t& nCount);
	static const TRomInfo* FindRom(uint32_t nCRC32, size_t nSize);
	static size_t GetProgramSize(TModel Model);
	static size_t GetWaveChipSize(TModel Model);
	static unsigned GetWaveChipCount(TModel Model);
	static const char* GetModelName(TModel Model);
	static uint32_t CRC32(const uint8_t* pData, size_t nSize);

	// Buffer vlnové ROM daného modelu (čipy za sebou v pořadí nChip, tak jak
	// jsou v souborech); volající ho naplní a pak zavolá Start(). nullptr =
	// nedostatek paměti.
	uint8_t* PrepareWave(TModel Model);

	// Firmware se zkopíruje (případně prohodí bajty), vlnová ROM se v bufferu
	// z PrepareWave() rozprostře (init_sc88) a firmware naběhne.
	// false = špatná velikost, chybí vlny, nedostatek paměti nebo pád firmwaru.
	bool Start(TModel Model, const uint8_t* pProgram, size_t nProgramSize, bool bWordSwap);
	bool IsRunning() const { return m_pCPU != nullptr; }
	TModel GetModel() const { return m_Model; }

	// Doba náběhu v emulovaném čase (ms) a zda firmware obsloužil sub-CPU
	unsigned GetBootMillis() const { return m_nBootMillis; }
	bool IsHostReady() const;

	// MIDI do sub-CPU (bajty čekají ve frontě, false = fronta plná)
	bool ShortMessage(uint32_t nMessage);
	bool SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();

	// Stereo float (L, P prokládaně), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetPendingMIDIBytes() const;
	bool HasCrashed() const;
	unsigned GetUnmappedAccesses() const;
	uint32_t GetLastUnmappedAddress() const;
	unsigned GetDroppedMessages() const; // fronta HLE sub-CPU plná
	const char* GetLCDLine(unsigned nLine) const; // 2 × 40 znaků

	// Název nástroje z LCD (řádek 1, pozice 4-19, bez mezer na konci)
	void GetLCDInstrument(char* pBuffer, size_t nSize) const;

	static const char* GetProgramName(unsigned nProgram);

private:
	bool QueueByte(uint8_t nByte);
	void FillInput();

	unsigned m_nSampleRate;
	TModel m_Model;
	uint8_t* m_pProgram;
	uint8_t* m_pWave;
	TModel m_WaveModel;
	SC88Emu::sc88_device* m_pCPU;
	unsigned m_nBootMillis;

	// Převzorkovač: polyfázový windowed-sinc (stereo)
	static constexpr unsigned Taps = 64;
	static constexpr unsigned Phases = 128;
	static constexpr unsigned InCap = 4096;
	static constexpr unsigned RunSamples = 32; // nativní vzorky na jeden běh CPU
	void InitResampler();
	float m_Coef[Phases + 1][Taps];
	float m_In[2][InCap];
	unsigned m_nFill;
	uint64_t m_nPos;  // pozice výstupu ve vstupních vzorcích, 32.32
	uint64_t m_nStep; // vstupní vzorky na výstupní, 32.32
	float m_nDCIn[2], m_nDCOut[2];
};

#endif
