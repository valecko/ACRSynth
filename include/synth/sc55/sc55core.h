//
// sc55core.h
//
// ACRSynth: Roland SC-55 family engine core around the Nuked-SC55 emulator
// (https://github.com/nukeykt/Nuked-SC55, GPL-2.0-or-later since f6e5022; ACRSynth
// uses 0410d61). The emulator runs the unit's own firmware (H8/532 CPU, sub-MCU,
// PCM chip) from the original ROMs, which the user has to provide; MIDI goes in
// through the emulated serial port. The native output (64 000 or 66 207 Hz) is
// resampled here to the output rate. Portable C++ (tests/sc55 runs the same code).
//
// The emulator state is global (namespace NukedSC55): only one CNukedSC55Core may
// run at a time (Start() of a second one fails). Another model = Stop() + Start()
// with its ROMs (the emulator is completely reset).
//
// This file is part of ACRSynth (mt32-pi fork).
//

#ifndef _sc55core_h
#define _sc55core_h

#include <cstddef>
#include <cstdint>

class CNukedSC55Core
{
public:
	// Same order as the upstream ROM sets (ROM_SET_*)
	enum class TModel
	{
		SC55mk2,
		SC55st,
		SC55mk1,
		CM300,
		JV880,
		SCB55,
		RLP3237,
		SC155,
		SC155mk2,
		Count
	};

	static constexpr size_t RomFileCount = 6;
	static constexpr size_t NVRamSize = 0x8000;
	static constexpr size_t ProgramCount = 128;

	// Display name ("SC-55mk2", ...) and ROM file names as in the upstream README
	// (Install section); an empty name = not used by the model. bRequired is false
	// for the optional JV-880 expansion / PCM card ROMs.
	static const char* GetModelName(TModel Model);
	static const char* GetRomFileName(TModel Model, size_t nFile, bool* pRequired = nullptr);

	// General MIDI / GS capital tone name of program 0-127 (SC-55 names)
	static const char* GetProgramName(unsigned nProgram);

	CNukedSC55Core(unsigned nOutputSampleRate);
	~CNukedSC55Core();

	// Starts the emulator with the ROM images (file order of GetRomFileName, null =
	// absent). pNVRam: JV-880 battery-backed RAM (NVRamSize) or null – then the JV-880
	// runs Utility -> Factory preset (see WasFactoryPresetRun). Lets the firmware
	// boot; the JV-880 ends in patch mode.
	bool Start(TModel Model, const uint8_t* const pRoms[RomFileCount], const size_t nSizes[RomFileCount],
	           const uint8_t* pNVRam);
	void Stop();

	bool IsRunning() const { return m_bRunning; }
	TModel GetModel() const { return m_Model; }
	bool WasFactoryPresetRun() const { return m_bFactoryPreset; }
	unsigned GetNativeSampleRate() const;

	// JV-880 battery-backed RAM (NVRamSize bytes), e.g. to save the initialised state
	const uint8_t* GetNVRam() const;

	void ShortMessage(uint32_t nMessage);
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();
	void GSReset();

	// Interleaved stereo float output at the output sample rate
	void Render(float* pOutBuffer, size_t nFrames);

	// Text of the emulated front panel display (empty when the model has none):
	// SC-55 line 0 = part + instrument, line 1 = level / pan / reverb / chorus /
	// key shift / MIDI channel; JV-880 = the two 24 character lines
	bool HasLCD() const;
	const char* GetLCDLine(unsigned nLine) const;

	// JV-880 front panel
	bool IsPerformMode() const;
	void TogglePatchPerform();

	// Emulated time since Start (s)
	double GetEmulatedSeconds() const;

private:
	void NextSample();
	void RunSilent(float nSeconds);
	void PressButton(unsigned nButton);
	void TurnEncoder(int nDirection);
	bool LineContains(unsigned nLine, const char* pText) const;
	bool JV880FactoryPreset();

	bool m_bRunning;
	TModel m_Model;
	bool m_bFactoryPreset;
	unsigned m_nOutputSampleRate;
	double m_nStep;
	double m_nPhase;
	float m_Prev[2];
	float m_Next[2];

	// DC blocker (the chip output has an offset, e.g. 1/64 of full scale on the
	// SC-55mk1 / CM-300; the real units have an output capacitor)
	float m_nDCCoeff;
	float m_DCIn[2];
	float m_DCOut[2];
	bool m_bDCPrimed;

	static constexpr size_t ChunkFrames = 64;
	int16_t m_Chunk[ChunkFrames * 2];
	size_t m_nChunkPos;

	mutable char m_LCDLines[2][41];

	static bool s_bInstanceRunning;
};

#endif
