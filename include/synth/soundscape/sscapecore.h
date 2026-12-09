//
// sscapecore.h
//
// ACRSynth: Ensoniq SoundScape S-2000 engine core. The board emulation (ES5706
// "ODIE" gate array, 68EC000 on-board processor, ES5506 "OTTO" wavetable chip,
// 2 MB sample ROM, 64K words of DRAM) is adapted from 86Box src/sound/snd_sscape.c
// (GPL-2.0-or-later); the 68000 is Musashi and the OTTO the 86Box port of MAME's
// es5506 (both used unchanged from 86Box, see src/synth/soundscape/sscapeemu_*.c).
// The host driver part (firmware upload over DMA, host commands, MPU-401 MIDI)
// follows the Linux ALSA driver sound/isa/sscape.c (GPL-2.0-or-later).
//
// The card plays only with the original firmware: the sample ROM (ensoniq.2m) and
// the on-board processor code from the Ensoniq driver (scope.cod + sndscape.co?,
// or sndscape.cod), which the user has to provide. The OTTO output (about 31 kHz,
// depends on the voice count set by the firmware) is resampled to the output rate.
// Portable C++ (tests/soundscape runs the same code).
//
// Musashi keeps the CPU state in globals: only one CSoundScapeCore may run at a time
// (Start() of a second one fails).
//
// This file is part of ACRSynth (mt32-pi fork).
//

#ifndef _sscapecore_h
#define _sscapecore_h

#include <cstddef>
#include <cstdint>

class CSoundScapeCore
{
public:
	static constexpr size_t RomSize = 0x200000;
	static constexpr size_t ProgramCount = 128;

	// Výsledek Start() (text pro log viz GetStartError)
	enum class TStartResult
	{
		OK,
		Busy,          // jiná instance běží
		BadRom,        // ensoniq.2m chybí nebo nemá 2 MB
		NoCode,        // chybí kód procesoru (sndscape.co?)
		NoBootAck,     // firmware po nahrání neodpověděl
		NoVersion,     // bootblock nevrátil verzi
		NoMPU,         // port MPU-401 nepřešel do režimu MPU
	};

	// General MIDI název programu 0-127
	static const char* GetProgramName(unsigned nProgram);
	static const char* GetStartError(TStartResult Result);

	CSoundScapeCore(unsigned nOutputSampleRate);
	~CSoundScapeCore();

	// Nahraje firmware a nastartuje desku. pBoot = scope.cod (bootblock, může být
	// null), pCodes[0..4] = sndscape.co0..co4, pCodes[5] = sndscape.cod (null =
	// chybí). S bootblockem se vybere sndscape.co<verze> (náhradou sndscape.cod),
	// bez něj sndscape.cod nebo první nalezený sndscape.co?. ROM si jádro
	// zkopíruje, kód stačí platný během Start().
	static constexpr size_t CodeFileCount = 6;
	TStartResult Start(const uint8_t* pRom, size_t nRomSize, const uint8_t* pBoot, size_t nBootSize,
	                   const uint8_t* const pCodes[CodeFileCount], const size_t nCodeSizes[CodeFileCount]);
	void Stop();

	bool IsRunning() const { return m_bRunning; }
	int GetCodeVersion() const { return m_nCodeVersion; }      // -1 = bez bootblocku
	int GetCodeFile() const { return m_nCodeFile; }            // index v pCodes
	// Diagnostika startu: firmware přijal hostitelské příkazy (hlasitost MIDI) a
	// potvrdil příkazy MPU-401 reset / UART (obojí není pro hraní nutné)
	bool HostCommandsAccepted() const { return m_bHostCommandsOK; }
	bool MPUAcknowledged() const { return m_bMPUAck; }
	unsigned GetNativeSampleRate() const { return m_nOttoRate; }
	unsigned GetActiveVoices() const;
	// Hlasy OTTO, které právě hrají (bez bitů STOP, nenulová hlasitost)
	unsigned GetPlayingVoices() const;

	// MIDI do fronty pro port MPU-401 (firmware ji čte během Render)
	void ShortMessage(uint32_t nMessage);
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();

	// Prokládaný stereo float výstup na výstupní frekvenci
	void Render(float* pOutBuffer, size_t nFrames);

	// Emulovaný čas od Start (s)
	double GetEmulatedSeconds() const { return m_nOttoRate ? static_cast<double>(m_nTicks) / m_nOttoRate : 0.0; }

	// --- rozhraní pro emulaci (Musashi, OTTO); jen pro sscapecore.cpp ---
	struct TBoard;

private:
	// Hostitelská strana (jako ovladač ALSA)
	uint8_t HostIn(unsigned nPort);
	void HostOut(unsigned nPort, uint8_t nValue);
	uint8_t ReadODIE(uint8_t nReg) { HostOut(4, nReg); return HostIn(5); }
	void WriteODIE(uint8_t nReg, uint8_t nValue) { HostOut(4, nReg); HostOut(5, nValue); }
	int HostRead(unsigned nTimeoutTicks);
	bool HostWrite(uint8_t nValue, unsigned nTimeoutTicks);
	bool UploadDMA(const uint8_t* pData, size_t nSize);
	bool MPUCommand(uint8_t nCommand);

	// Jeden vzorek OTTO (68000, DMA, OTTO, časovače, fronta MIDI)
	void Tick();
	void RunTicks(unsigned nTicks) { while (nTicks--) Tick(); }
	void QueueMIDI(uint8_t nByte);
	void FeedMIDI();

	bool m_bRunning;
	TBoard* m_pBoard;
	unsigned m_nOutputSampleRate;
	unsigned m_nOttoRate;
	uint64_t m_nTicks;
	int m_nCodeVersion;
	int m_nCodeFile;
	bool m_bHostCommandsOK;
	bool m_bMPUAck;

	// Převzorkování (lineární) z frekvence OTTO na výstupní
	double m_nPhase;
	float m_Prev[2];
	float m_Next[2];

	// Fronta MIDI bajtů pro port MPU-401
	static constexpr size_t MIDIQueueSize = 8192;
	uint8_t m_MIDIQueue[MIDIQueueSize];
	size_t m_nMIDIRead;
	size_t m_nMIDIWrite;

	static bool s_bInstanceRunning;
};

#endif
