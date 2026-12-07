//
// jv880core.h
//
// ACRSynth: Roland JV-880 engine core around the Mini-JV880 emulator
// (https://github.com/giulioz/mini-jv880, based on Nuked-SC55 by nukeykt).
// The emulator runs the JV-880's own firmware (CPU H8/532 + PCM chip) from the
// original ROMs, which the user has to provide; MIDI goes in through the
// emulated serial port. Output is 32 kHz, resampled here to the output rate.
// Portable C++ (tests/jv880 runs the same code).
//
// LICENCE NOTE: the emulator is under the Nuked-SC55 licence (no sale, no
// commercial use), which is not compatible with the GPLv3 of mt32-pi. ACRSynth
// therefore builds this engine only on request (JV880=1, local builds) and a
// kernel that contains it must not be distributed.
//
// This file is part of ACRSynth (mt32-pi fork).
//

#ifndef _jv880core_h
#define _jv880core_h

#include <cstddef>
#include <cstdint>

struct MCU;

class CJV880Core
{
public:
	static constexpr size_t Rom1Size = 0x8000;
	static constexpr size_t Rom2Size = 0x40000;
	static constexpr size_t WaveRomSize = 0x200000;
	static constexpr size_t NVRamSize = 0x8000;
	static constexpr unsigned NativeSampleRate = 32000;

	CJV880Core(unsigned nOutputSampleRate);
	~CJV880Core();

	// pNVRam may be null: the memory is then cleared and FactoryPreset() is run
	// (the firmware reports "Internal RAM read error" and has no usable patches
	// and all MIDI receive switches off until it is initialised)
	bool Initialize(const uint8_t* pRom1, const uint8_t* pRom2, const uint8_t* pWaveRom1, const uint8_t* pWaveRom2,
	                const uint8_t* pNVRam);

	// Utility -> Factory preset on the emulated front panel, as on the real unit
	// (~5 s of emulated time); returns true when the firmware reports "Complete"
	bool FactoryPreset();

	// Front panel PATCH/PERFORM button: switches between patch and performance mode
	void TogglePatchPerform();

	// Battery-backed RAM (NVRAMSize bytes), e.g. to save the initialised state
	const uint8_t* GetNVRam() const;

	void ShortMessage(uint32_t nMessage);
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();

	// Interleaved stereo float output at the output sample rate
	void Render(float* pOutBuffer, size_t nFrames);

	// Emulated LCD (2 x 24 characters of the JV-880 front panel), if available
	const char* GetLCDLine(unsigned nLine) const;

private:
	void NextSample();
	void RunSilent(float nSeconds);
	void PressButton(unsigned nButton);
	void TurnEncoder(int nDirection);

	MCU* m_pMCU;
	double m_nStep;
	double m_nPhase;
	float m_Prev[2];
	float m_Next[2];

	static constexpr size_t ChunkFrames = 64;
	size_t m_nChunkPos;
	size_t m_nChunkFrames;
};

#endif
