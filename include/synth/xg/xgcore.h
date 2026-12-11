//
// xgcore.h
//
// ACRSynth: engine XG – GM/XG moduly Yamaha DB50XG, MU10 a MU50 (1995). Emuluje se
// celý stroj: CPU H8/3002 nebo H8/3003 (jádro H8/300H, časovače, sériové porty,
// A/D) s firmwarem a zvukový čip SWP00 (32 hlasů AWM2 + efekty MEG), port z MAME
// (BSD-3, include/synth/xg/xgemu.h a swp00.h). Firmware a vlnová ROM nejsou
// volně šiřitelné, načítají se ze SD karty (xg/).
//
// MIDI jde jako na originálu do sériového vstupu (DB50XG SCI0, MU10 a MU50 SCI1,
// po bajtech s rozestupem 320 µs). Firmware si GM/XG zprávy zpracuje sám.
//
// SWP00 dává 44 100 Hz stereo (18 bitů), na výstupní kmitočet se převádí
// polyfázovým filtrem windowed-sinc (64 odboček, Kaiser, jako GZ-70SP).
//
// Nezávisí na Circle (host test tests/xg); zámky a zátěž řeší obal CXGSynth
// (src/synth/xgsynth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _xgcore_h
#define _xgcore_h

#include <stddef.h>
#include <stdint.h>

namespace XGEmu
{
	class xg_device;
}

class CXGCore
{
public:
	enum class TModel
	{
		DB50XG,
		MU10,
		MU50,
		Count
	};

	static constexpr size_t FirmwareSize = 0x80000;
	static constexpr size_t WaveSize = 0x400000;
	static constexpr unsigned ProgramCount = 128;
	static constexpr double NativeRate = 44100.0;

	CXGCore(unsigned nSampleRate);
	~CXGCore();

	// Firmware je výpis EPROM (ROM_LOAD16_WORD_SWAP, při načtení se prohodí bajty
	// slov), vlnová ROM 4 MB (obě 2MB poloviny za sebou). Obě se zkopírují.
	// false = špatná velikost, nedostatek paměti nebo firmware nezapnul příjem MIDI.
	bool Start(TModel Model, const uint8_t* pFirmware, size_t nFirmwareSize, const uint8_t* pWave, size_t nWaveSize);
	bool IsRunning() const { return m_pCPU != nullptr; }
	TModel GetModel() const { return m_Model; }

	// Doba náběhu firmwaru v emulovaném čase (ms) při posledním Start()
	unsigned GetBootMillis() const { return m_nBootMillis; }

	// MIDI do sériového vstupu (bajty čekají ve frontě, false = fronta plná)
	bool ShortMessage(uint32_t nMessage);
	bool SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();

	// Stereo float (L, P prokládaně), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetPendingMIDIBytes() const;
	unsigned GetMIDIOverruns() const; // bajty ztracené přetečením přijímače SCI
	bool HasCrashed() const; // neplatná instrukce (špatná ROM)
	unsigned GetUnmappedAccesses() const;
	uint32_t GetLastUnmappedAddress() const;
	unsigned GetDMAWrites() const;
	const char* GetLCDLine(unsigned nLine) const; // jen MU50, jinak ""

	static const char* GetModelName(TModel Model);
	static unsigned GetCPUClock(TModel Model);
	static const char* GetProgramName(unsigned nProgram);
	static uint32_t CRC32(const uint8_t* pData, size_t nSize);

private:
	bool QueueByte(uint8_t nByte);
	void FillInput();

	unsigned m_nSampleRate;
	TModel m_Model;
	uint8_t* m_pFirmware;
	uint8_t* m_pWave;
	XGEmu::xg_device* m_pCPU;
	unsigned m_nBootMillis;

	// Převzorkovač: polyfázový windowed-sinc (stereo)
	static constexpr unsigned Taps = 64;
	static constexpr unsigned Phases = 128;
	static constexpr unsigned InCap = 4096;
	static constexpr unsigned RunSamples = 64; // nativní vzorky na jeden běh CPU
	void InitResampler();
	float m_Coef[Phases + 1][Taps];
	float m_In[2][InCap];
	unsigned m_nFill;
	uint64_t m_nPos;  // pozice výstupu ve vstupních vzorcích, 32.32
	uint64_t m_nStep; // vstupní vzorky na výstupní, 32.32
	float m_nDCIn[2], m_nDCOut[2];
};

#endif
