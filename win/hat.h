//
// hat.h – ACRSynth for Windows: the Raspberry Pi + MT32 hat as a software device.
//
// Plain C++ interface (no Circle or Windows types), so the Windows front end
// (win/main_win.cpp) and the engine side (win/hat.cpp, which uses the real
// mt32-pi / ACRSynth engine classes on the Circle stand-ins in win/shim) stay
// apart.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _acrsynth_win_hat_h
#define _acrsynth_win_hat_h

#include <cstddef>
#include <cstdint>

namespace Hat
{
	// Loads <root>\mt32-pi.cfg, creates the display and every available engine.
	// Returns false on a fatal error (no engine at all); see <root>\ACRSynth.log.
	bool Initialize(const char* pRootDirectory);
	void Shutdown();

	unsigned GetSampleRate();

	// Raw MIDI bytes (any mix of short messages and SysEx), as from the MIDI IN socket
	void ParseMIDIBytes(const uint8_t* pData, size_t nSize);

	// Front panel buttons 1-4 (index 0-3); bRepeat = auto-repeat while held; 4 = button 1 backwards (left arrow, Windows only)
	void Button(unsigned nIndex, bool bRepeat);

	// MIDI file player: sends the events that are due; call every few ms from its own thread
	void UpdatePlayer();

	// Interleaved stereo float samples of the current engine, with master volume
	void Render(float* pOutBuffer, size_t nFrames);

	// Updates the user interface (call every ~16 ms) and returns the OLED contents:
	// one byte per pixel (0/1), row-major, nWidth x nHeight
	void UpdateDisplay(uint8_t* pPixels, unsigned& nWidth, unsigned& nHeight);

	// Informační displej 320 x 240 (RGB565, řádek = 320 pixelů); volat z UI vlákna po UpdateDisplay
	static constexpr unsigned InfoScreenWidth = 320;
	static constexpr unsigned InfoScreenHeight = 240;
	void UpdateInfoScreen(uint16_t* pPixels);

	// Selftest: co vybírají tlačítka 3/4 (0 engine, 1 varianta, 2 preset) a počty aktuálního enginu
	void SetSelectMode(unsigned nMode);
	void GetCounts(unsigned& nVariants, unsigned& nPresets);

	// Selftest: enginy, které se nenainicializovaly (chybí ROM apod.), oddělené čárkou
	const char* GetSkippedEngines();

	// Selftest: důvod, proč aktuální engine nejde (zástupce v menu), jinak nullptr
	const char* GetUnavailableReason();

	// Name of the current engine, for the window title
	const char* GetEngineName();
}

#endif
