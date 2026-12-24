//
// main_win.cpp – ACRSynth for Windows: front end of the emulated Raspberry Pi + MT32
// hat. The window shows the OLED display (SSD1306, scaled up) and the four hat
// buttons; MIDI comes from every MIDI input of Windows (like the hat's MIDI IN),
// audio goes to the default output device (waveOut, 16 bit stereo).
//
// Keys: 1-4 = hat buttons (3/4 repeat while held), arrows: Right = button 1, Left =
// button 1 backwards (not on the hat), Down / Up = buttons 3 / 4, A W S E D F T G Y H U J K =
// one octave from C4 on the PC keyboard (Z / X = octave down / up), Esc = all notes off.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "hat.h"

namespace
{
	// ---------------------------------------------------------------------
	// Layout and colours
	// ---------------------------------------------------------------------
	constexpr int Scale = 4;           // OLED pixel -> 4 x 4 screen pixels
	constexpr int Margin = 24;
	constexpr int ButtonHeight = 54;
	constexpr int ButtonGap = 12;
	constexpr int StatusHeight = 22;
	constexpr int HatWidth = 132 * Scale + 2 * Margin + 40;  // levá část okna: OLED a tlačítka
	constexpr int InfoScale = 2;                              // informační displej 320 x 240 -> 640 x 480
	const COLORREF BackgroundColour = RGB(32, 36, 40);
	const COLORREF BezelColour = RGB(8, 8, 10);
	const COLORREF PixelOnColour = RGB(170, 220, 255); // SSD1306 white/blue
	const COLORREF PixelOffColour = RGB(14, 18, 24);
	const COLORREF TextColour = RGB(200, 200, 200);

	const char* const ButtonLabels[4] = {"1  Vyber", "2  MIDI", "3  Dolu", "4  Nahoru"};

	HWND hMainWindow = nullptr;
	unsigned nDisplayWidth = 128, nDisplayHeight = 32;
	uint8_t DisplayPixels[132 * 64];
	RECT DisplayRect, ButtonRects[4], InfoRect;
	uint16_t InfoPixels[Hat::InfoScreenWidth * Hat::InfoScreenHeight];
	int nPressedButton = -1;
	int nRepeatButton = -1;
	int nOctave = 4;
	bool KeyDown[256] = {false};
	std::string StatusText;

	// ---------------------------------------------------------------------
	// Audio (waveOut, event driven)
	// ---------------------------------------------------------------------
	// 6 x 512 frames = 64 ms at 48 kHz: the waveOut mapper (shared-mode mixer)
	// needs well over 20 ms of queued audio, otherwise it stutters
	constexpr unsigned AudioBuffers = 6;
	constexpr unsigned AudioFrames = 512;
	std::atomic<bool> bAudioRunning{false};
	std::thread AudioThread;

	// Přehrávač MIDI souborů: vlastní vlákno, časovač okna (16 ms) je hrubý
	std::thread PlayerThread;

	void PlayerThreadMain()
	{
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
		timeBeginPeriod(1);
		while (bAudioRunning)
		{
			Hat::UpdatePlayer();
			Sleep(2);
		}
		timeEndPeriod(1);
	}

	void AudioThreadMain(unsigned nSampleRate)
	{
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
		HANDLE hEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
		WAVEFORMATEX Format = {};
		Format.wFormatTag = WAVE_FORMAT_PCM;
		Format.nChannels = 2;
		Format.nSamplesPerSec = nSampleRate;
		Format.wBitsPerSample = 16;
		Format.nBlockAlign = 4;
		Format.nAvgBytesPerSec = nSampleRate * 4;

		HWAVEOUT hWaveOut = nullptr;
		if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &Format, reinterpret_cast<DWORD_PTR>(hEvent), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR)
		{
			StatusText = "Zvukovy vystup nelze otevrit";
			return;
		}

		std::vector<int16_t> Data(AudioBuffers * AudioFrames * 2, 0);
		WAVEHDR Headers[AudioBuffers] = {};
		std::vector<float> Float(AudioFrames * 2);

		auto Fill = [&](WAVEHDR& Header) {
			int16_t* pOut = reinterpret_cast<int16_t*>(Header.lpData);
			Hat::Render(Float.data(), AudioFrames);
			for (unsigned i = 0; i < AudioFrames * 2; ++i)
			{
				float s = Float[i] * 32767.0f;
				s = s > 32767.0f ? 32767.0f : (s < -32768.0f ? -32768.0f : s);
				pOut[i] = static_cast<int16_t>(s);
			}
			waveOutWrite(hWaveOut, &Header, sizeof(WAVEHDR));
		};

		for (unsigned i = 0; i < AudioBuffers; ++i)
		{
			Headers[i].lpData = reinterpret_cast<LPSTR>(&Data[i * AudioFrames * 2]);
			Headers[i].dwBufferLength = AudioFrames * 4;
			waveOutPrepareHeader(hWaveOut, &Headers[i], sizeof(WAVEHDR));
			Fill(Headers[i]);
		}

		// Refill strictly in playback order: waveOut plays headers in the order they
		// were written, so filling by index after a wrap-around would reorder audio
		unsigned nNext = 0;
		while (bAudioRunning)
		{
			WaitForSingleObject(hEvent, 100);
			while (Headers[nNext].dwFlags & WHDR_DONE)
			{
				Fill(Headers[nNext]);
				nNext = (nNext + 1) % AudioBuffers;
			}
		}

		waveOutReset(hWaveOut);
		for (unsigned i = 0; i < AudioBuffers; ++i)
			waveOutUnprepareHeader(hWaveOut, &Headers[i], sizeof(WAVEHDR));
		waveOutClose(hWaveOut);
		CloseHandle(hEvent);
	}

	// ---------------------------------------------------------------------
	// MIDI input: every MIDI input device of Windows, like the hat's MIDI IN
	// ---------------------------------------------------------------------
	constexpr unsigned SysExBuffers = 4;
	constexpr unsigned SysExBufferSize = 8192;

	struct TMIDIInput
	{
		HMIDIIN hMIDIIn;
		MIDIHDR Headers[SysExBuffers];
		std::vector<char> Buffers[SysExBuffers];
		std::string Name;
	};

	std::vector<TMIDIInput*> MIDIInputs;
	std::atomic<bool> bMIDIClosing{false};

	void CALLBACK MIDIInProc(HMIDIIN hMIDIIn, UINT nMessage, DWORD_PTR pInstance, DWORD_PTR nParam1, DWORD_PTR nParam2)
	{
		(void)nParam2;
		TMIDIInput* pInput = reinterpret_cast<TMIDIInput*>(pInstance);
		if (nMessage == MIM_DATA)
		{
			const uint8_t Bytes[3] = {static_cast<uint8_t>(nParam1), static_cast<uint8_t>(nParam1 >> 8), static_cast<uint8_t>(nParam1 >> 16)};
			const uint8_t nStatus = Bytes[0];
			size_t nLength = 3;
			if ((nStatus & 0xF0) == 0xC0 || (nStatus & 0xF0) == 0xD0 || nStatus == 0xF1 || nStatus == 0xF3)
				nLength = 2;
			else if (nStatus >= 0xF4)
				nLength = 1;
			Hat::ParseMIDIBytes(Bytes, nLength);
		}
		else if (nMessage == MIM_LONGDATA)
		{
			MIDIHDR* pHeader = reinterpret_cast<MIDIHDR*>(nParam1);
			if (pHeader->dwBytesRecorded)
				Hat::ParseMIDIBytes(reinterpret_cast<const uint8_t*>(pHeader->lpData), pHeader->dwBytesRecorded);
			if (!bMIDIClosing)
				midiInAddBuffer(hMIDIIn, pHeader, sizeof(MIDIHDR));
		}
	}

	void OpenMIDIInputs()
	{
		const UINT nDevices = midiInGetNumDevs();
		for (UINT nDevice = 0; nDevice < nDevices; ++nDevice)
		{
			MIDIINCAPSA Caps;
			if (midiInGetDevCapsA(nDevice, &Caps, sizeof(Caps)) != MMSYSERR_NOERROR)
				continue;

			TMIDIInput* pInput = new TMIDIInput();
			pInput->Name = Caps.szPname;
			if (midiInOpen(&pInput->hMIDIIn, nDevice, reinterpret_cast<DWORD_PTR>(MIDIInProc), reinterpret_cast<DWORD_PTR>(pInput), CALLBACK_FUNCTION) != MMSYSERR_NOERROR)
			{
				delete pInput;
				continue;
			}
			for (unsigned i = 0; i < SysExBuffers; ++i)
			{
				pInput->Buffers[i].resize(SysExBufferSize);
				MIDIHDR& Header = pInput->Headers[i];
				Header = {};
				Header.lpData = pInput->Buffers[i].data();
				Header.dwBufferLength = SysExBufferSize;
				midiInPrepareHeader(pInput->hMIDIIn, &Header, sizeof(MIDIHDR));
				midiInAddBuffer(pInput->hMIDIIn, &Header, sizeof(MIDIHDR));
			}
			midiInStart(pInput->hMIDIIn);
			MIDIInputs.push_back(pInput);
		}
	}

	void CloseMIDIInputs()
	{
		bMIDIClosing = true;
		for (TMIDIInput* pInput : MIDIInputs)
		{
			midiInStop(pInput->hMIDIIn);
			midiInReset(pInput->hMIDIIn);
			for (unsigned i = 0; i < SysExBuffers; ++i)
				midiInUnprepareHeader(pInput->hMIDIIn, &pInput->Headers[i], sizeof(MIDIHDR));
			midiInClose(pInput->hMIDIIn);
			delete pInput;
		}
		MIDIInputs.clear();
	}

	// ---------------------------------------------------------------------
	// PC keyboard as a small MIDI keyboard (channel 1)
	// ---------------------------------------------------------------------
	int NoteForKey(WPARAM nKey)
	{
		static const char Keys[] = "AWSEDFTGYHUJK";
		const char* p = strchr(Keys, static_cast<int>(nKey));
		if (!p || !nKey)
			return -1;
		return (nOctave + 1) * 12 + static_cast<int>(p - Keys);
	}

	void SendNote(int nNote, bool bOn)
	{
		const uint8_t Message[3] = {static_cast<uint8_t>(bOn ? 0x90 : 0x80), static_cast<uint8_t>(nNote), static_cast<uint8_t>(bOn ? 100 : 0)};
		Hat::ParseMIDIBytes(Message, 3);
	}

	// ---------------------------------------------------------------------
	// Window
	// ---------------------------------------------------------------------
	void Layout(int nClientWidth)
	{
		// Informační displej vpravo, hat (OLED + tlačítka) vlevo jako dosud
		InfoRect = {HatWidth, Margin, HatWidth + static_cast<int>(Hat::InfoScreenWidth) * InfoScale,
		            Margin + static_cast<int>(Hat::InfoScreenHeight) * InfoScale};
		nClientWidth = HatWidth;

		const int nDisplayW = static_cast<int>(nDisplayWidth) * Scale, nDisplayH = static_cast<int>(nDisplayHeight) * Scale;
		const int nLeft = (nClientWidth - nDisplayW) / 2;
		DisplayRect = {nLeft, Margin, nLeft + nDisplayW, Margin + nDisplayH};

		const int nTop = DisplayRect.bottom + Margin;
		const int nButtonW = (nClientWidth - 2 * Margin - 3 * ButtonGap) / 4;
		for (int i = 0; i < 4; ++i)
		{
			const int x = Margin + i * (nButtonW + ButtonGap);
			ButtonRects[i] = {x, nTop, x + nButtonW, nTop + ButtonHeight};
		}
	}

	void Paint(HDC hDC, const RECT& Client)
	{
		HBRUSH hBackground = CreateSolidBrush(BackgroundColour);
		FillRect(hDC, &Client, hBackground);
		DeleteObject(hBackground);

		// Display bezel and pixels
		RECT Bezel = DisplayRect;
		InflateRect(&Bezel, 10, 10);
		HBRUSH hBezel = CreateSolidBrush(BezelColour);
		FillRect(hDC, &Bezel, hBezel);
		DeleteObject(hBezel);

		HBRUSH hOn = CreateSolidBrush(PixelOnColour), hOff = CreateSolidBrush(PixelOffColour);
		for (unsigned y = 0; y < nDisplayHeight; ++y)
			for (unsigned x = 0; x < nDisplayWidth; ++x)
			{
				const RECT Pixel = {DisplayRect.left + static_cast<int>(x) * Scale, DisplayRect.top + static_cast<int>(y) * Scale,
				                    DisplayRect.left + static_cast<int>(x) * Scale + Scale - 1, DisplayRect.top + static_cast<int>(y) * Scale + Scale - 1};
				FillRect(hDC, &Pixel, DisplayPixels[y * nDisplayWidth + x] ? hOn : hOff);
			}
		DeleteObject(hOn);
		DeleteObject(hOff);

		// Informační displej (RGB565, shora dolů, zvětšený)
		RECT InfoBezel = InfoRect;
		InflateRect(&InfoBezel, 6, 6);
		hBezel = CreateSolidBrush(BezelColour);
		FillRect(hDC, &InfoBezel, hBezel);
		DeleteObject(hBezel);
		struct
		{
			BITMAPINFOHEADER Header;
			DWORD Masks[3];
		} Info = {};
		Info.Header.biSize = sizeof(BITMAPINFOHEADER);
		Info.Header.biWidth = Hat::InfoScreenWidth;
		Info.Header.biHeight = -static_cast<LONG>(Hat::InfoScreenHeight);
		Info.Header.biPlanes = 1;
		Info.Header.biBitCount = 16;
		Info.Header.biCompression = BI_BITFIELDS;
		Info.Masks[0] = 0xF800;
		Info.Masks[1] = 0x07E0;
		Info.Masks[2] = 0x001F;
		SetStretchBltMode(hDC, COLORONCOLOR);
		StretchDIBits(hDC, InfoRect.left, InfoRect.top, InfoRect.right - InfoRect.left, InfoRect.bottom - InfoRect.top, 0, 0,
		              Hat::InfoScreenWidth, Hat::InfoScreenHeight, InfoPixels, reinterpret_cast<BITMAPINFO*>(&Info), DIB_RGB_COLORS, SRCCOPY);

		// Buttons
		SetBkMode(hDC, TRANSPARENT);
		HFONT hFont = CreateFontA(18, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
		HGDIOBJ hOldFont = SelectObject(hDC, hFont);
		for (int i = 0; i < 4; ++i)
		{
			const bool bPressed = i == nPressedButton;
			HBRUSH hButton = CreateSolidBrush(bPressed ? RGB(90, 96, 104) : RGB(60, 64, 70));
			HPEN hPen = CreatePen(PS_SOLID, 1, RGB(110, 116, 124));
			HGDIOBJ hOldBrush = SelectObject(hDC, hButton), hOldPen = SelectObject(hDC, hPen);
			RoundRect(hDC, ButtonRects[i].left, ButtonRects[i].top, ButtonRects[i].right, ButtonRects[i].bottom, 14, 14);
			SelectObject(hDC, hOldBrush);
			SelectObject(hDC, hOldPen);
			DeleteObject(hButton);
			DeleteObject(hPen);
			SetTextColor(hDC, RGB(235, 235, 235));
			RECT Text = ButtonRects[i];
			DrawTextA(hDC, ButtonLabels[i], -1, &Text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		}

		// Status line
		SelectObject(hDC, hOldFont);
		DeleteObject(hFont);
		hFont = CreateFontA(15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
		hOldFont = SelectObject(hDC, hFont);
		SetTextColor(hDC, TextColour);
		RECT Status = {Margin, Client.bottom - StatusHeight - 6, Client.right - Margin, Client.bottom - 4};
		DrawTextA(hDC, StatusText.c_str(), -1, &Status, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
		SelectObject(hDC, hOldFont);
		DeleteObject(hFont);
	}

	int ButtonAt(int x, int y)
	{
		const POINT Point = {x, y};
		for (int i = 0; i < 4; ++i)
			if (PtInRect(&ButtonRects[i], Point))
				return i;
		return -1;
	}

	void PressButton(int nButton)
	{
		nPressedButton = nButton;
		Hat::Button(static_cast<unsigned>(nButton), false);
		if (nButton >= 2)
		{
			// Volume buttons repeat while held, like the hat's simple_buttons scheme
			nRepeatButton = nButton;
			SetTimer(hMainWindow, 2, 400, nullptr);
		}
		InvalidateRect(hMainWindow, nullptr, FALSE);
	}

	void ReleaseButton()
	{
		nPressedButton = -1;
		nRepeatButton = -1;
		KillTimer(hMainWindow, 2);
		InvalidateRect(hMainWindow, nullptr, FALSE);
	}

	void UpdateStatus()
	{
		char Text[512];
		std::string Inputs;
		for (const TMIDIInput* p : MIDIInputs)
			Inputs += (Inputs.empty() ? "" : ", ") + p->Name;
		snprintf(Text, sizeof(Text), "%s  |  MIDI IN: %s  |  %u Hz  |  klavesy 1-4 / num 1-4 / sipky tlacitka, A-K noty (oktava %d, Z/X)",
		         Hat::GetEngineName(), Inputs.empty() ? "zadny" : Inputs.c_str(), Hat::GetSampleRate(), nOctave);
		StatusText = Text;

		char Title[128];
		snprintf(Title, sizeof(Title), "ACRSynth - %s", Hat::GetEngineName());
		SetWindowTextA(hMainWindow, Title);
	}

	LRESULT CALLBACK WindowProc(HWND hWnd, UINT nMessage, WPARAM wParam, LPARAM lParam)
	{
		switch (nMessage)
		{
			case WM_SIZE:
				Layout(LOWORD(lParam));
				return 0;

			case WM_TIMER:
				if (wParam == 1)
				{
					// Display refresh (and the UI state machine of mt32-pi) at ~60 Hz
					uint8_t Pixels[sizeof(DisplayPixels)];
					unsigned nW = 0, nH = 0;
					Hat::UpdateDisplay(Pixels, nW, nH);
					if (nW != nDisplayWidth || nH != nDisplayHeight || memcmp(Pixels, DisplayPixels, nW * nH))
					{
						nDisplayWidth = nW;
						nDisplayHeight = nH;
						memcpy(DisplayPixels, Pixels, nW * nH);
						InvalidateRect(hWnd, &DisplayRect, FALSE);
					}
					static unsigned nCount = 0;

					// Informační displej ~30 Hz
					if (nCount % 2 == 0)
					{
						Hat::UpdateInfoScreen(InfoPixels);
						InvalidateRect(hWnd, &InfoRect, FALSE);
					}

					if (++nCount % 30 == 0)
					{
						UpdateStatus();
						RECT Client;
						GetClientRect(hWnd, &Client);
						RECT Status = {0, Client.bottom - StatusHeight - 8, Client.right, Client.bottom};
						InvalidateRect(hWnd, &Status, FALSE);
					}
				}
				else if (wParam == 2 && nRepeatButton >= 0)
				{
					Hat::Button(static_cast<unsigned>(nRepeatButton), true);
					SetTimer(hWnd, 2, 60, nullptr);
				}
				return 0;

			case WM_LBUTTONDOWN:
			{
				const int nButton = ButtonAt(LOWORD(lParam), HIWORD(lParam));
				if (nButton >= 0)
				{
					SetCapture(hWnd);
					PressButton(nButton);
				}
				return 0;
			}

			case WM_LBUTTONUP:
				if (nPressedButton >= 0)
				{
					ReleaseCapture();
					ReleaseButton();
				}
				return 0;

			case WM_KEYDOWN:
			{
				const bool bRepeat = (lParam & (1 << 30)) != 0;
				if ((wParam >= '1' && wParam <= '4') || (wParam >= VK_NUMPAD1 && wParam <= VK_NUMPAD4))
				{
					if (!bRepeat)
						PressButton(static_cast<int>(wParam >= VK_NUMPAD1 ? wParam - VK_NUMPAD1 : wParam - '1'));
				}
				else if (wParam == VK_RIGHT || wParam == VK_DOWN || wParam == VK_UP)
				{
					// Šipky: vpravo = tlačítko 1, dolů / nahoru = tlačítka 3 / 4
					if (!bRepeat)
						PressButton(wParam == VK_RIGHT ? 0 : wParam == VK_DOWN ? 2 : 3);
				}
				else if (wParam == VK_LEFT && !bRepeat)
					Hat::Button(4, false); // tlačítko 1 opačným směrem
				else if (wParam == 'Z' && !bRepeat)
					nOctave = nOctave > 0 ? nOctave - 1 : 0;
				else if (wParam == 'X' && !bRepeat)
					nOctave = nOctave < 8 ? nOctave + 1 : 8;
				else if (wParam == VK_ESCAPE)
				{
					for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
					{
						const uint8_t Off[3] = {static_cast<uint8_t>(0xB0 | nChannel), 123, 0};
						Hat::ParseMIDIBytes(Off, 3);
					}
				}
				else if (!bRepeat && wParam < 256 && !KeyDown[wParam])
				{
					const int nNote = NoteForKey(wParam);
					if (nNote >= 0)
					{
						KeyDown[wParam] = true;
						SendNote(nNote, true);
					}
				}
				return 0;
			}

			case WM_KEYUP:
				if ((wParam >= '1' && wParam <= '4') || (wParam >= VK_NUMPAD1 && wParam <= VK_NUMPAD4) || wParam == VK_RIGHT ||
				    wParam == VK_DOWN || wParam == VK_UP)
					ReleaseButton();
				else if (wParam < 256 && KeyDown[wParam])
				{
					KeyDown[wParam] = false;
					const int nNote = NoteForKey(wParam);
					if (nNote >= 0)
						SendNote(nNote, false);
				}
				return 0;

			case WM_ERASEBKGND:
				return 1;

			case WM_PAINT:
			{
				PAINTSTRUCT PaintStruct;
				HDC hDC = BeginPaint(hWnd, &PaintStruct);
				RECT Client;
				GetClientRect(hWnd, &Client);
				// Double buffering against flicker
				HDC hMemDC = CreateCompatibleDC(hDC);
				HBITMAP hBitmap = CreateCompatibleBitmap(hDC, Client.right, Client.bottom);
				HGDIOBJ hOld = SelectObject(hMemDC, hBitmap);
				Paint(hMemDC, Client);
				BitBlt(hDC, 0, 0, Client.right, Client.bottom, hMemDC, 0, 0, SRCCOPY);
				SelectObject(hMemDC, hOld);
				DeleteObject(hBitmap);
				DeleteDC(hMemDC);
				EndPaint(hWnd, &PaintStruct);
				return 0;
			}

			case WM_DESTROY:
				PostQuitMessage(0);
				return 0;
		}
		return DefWindowProcA(hWnd, nMessage, wParam, lParam);
	}

	std::string ExeDirectory()
	{
		char Path[MAX_PATH];
		GetModuleFileNameA(nullptr, Path, MAX_PATH);
		char* pSlash = strrchr(Path, '\\');
		if (pSlash)
			*pSlash = '\0';
		return Path;
	}

	// ---------------------------------------------------------------------
	// Self test without window, audio device or MIDI device (--selftest):
	// cycles through all engines with button 1, plays a chord on each and
	// writes selftest\<n>.wav and selftest\<n>.pbm (display) next to the EXE
	// ---------------------------------------------------------------------
	void WriteWav(const std::string& Path, const std::vector<float>& Samples, unsigned nRate)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2), nRiff = 36 + nData, nFmt = 16, nByteRate = nRate * 4;
		const uint16_t nPcm = 1, nCh = 2, nAlign = 4, nBits = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmt, 4, 1, f); fwrite(&nPcm, 2, 1, f); fwrite(&nCh, 2, 1, f); fwrite(&nRate, 4, 1, f);
		fwrite(&nByteRate, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
		fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		for (float s : Samples)
		{
			const int16_t v = static_cast<int16_t>((s > 1 ? 1 : (s < -1 ? -1 : s)) * 32767);
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	void WriteDisplay(const std::string& Path)
	{
		uint8_t Pixels[sizeof(DisplayPixels)];
		unsigned nW = 0, nH = 0;
		Hat::UpdateDisplay(Pixels, nW, nH);
		FILE* f = fopen(Path.c_str(), "w");
		if (!f)
			return;
		fprintf(f, "P1\n%u %u\n", nW, nH);
		for (unsigned y = 0; y < nH; ++y)
		{
			for (unsigned x = 0; x < nW; ++x)
				fputc(Pixels[y * nW + x] ? '1' : '0', f);
			fputc('\n', f);
		}
		fclose(f);
	}

	// Informační displej jako 24bitový BMP (320 x 240)
	void WriteInfoScreen(const std::string& Path)
	{
		Hat::UpdateInfoScreen(InfoPixels);
		const unsigned nW = Hat::InfoScreenWidth, nH = Hat::InfoScreenHeight, nRow = nW * 3, nSize = 54 + nRow * nH;
		std::vector<uint8_t> File(nSize, 0);
		auto Put32 = [&](unsigned nOffset, unsigned nValue) { for (int i = 0; i < 4; ++i) File[nOffset + i] = (nValue >> (8 * i)) & 0xFF; };
		File[0] = 'B';
		File[1] = 'M';
		Put32(2, nSize); Put32(10, 54); Put32(14, 40); Put32(18, nW); Put32(22, nH);
		File[26] = 1;
		File[28] = 24;
		Put32(34, nRow * nH);
		for (unsigned y = 0; y < nH; ++y)
			for (unsigned x = 0; x < nW; ++x)
			{
				const uint16_t c = InfoPixels[y * nW + x];
				uint8_t* q = &File[54 + (nH - 1 - y) * nRow + x * 3];
				q[0] = (c & 0x1F) << 3;
				q[1] = ((c >> 5) & 0x3F) << 2;
				q[2] = (c >> 11) << 3;
			}
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		fwrite(File.data(), 1, File.size(), f);
		fclose(f);
	}

	// Render time statistics for the self test (CPU load of an engine)
	double nRenderSeconds = 0;
	uint64_t nRenderedFrames = 0;

	// Renders nSeconds in small blocks and keeps the UI running, like the device
	void RunFor(float nSeconds, unsigned nRate, std::vector<float>* pSamples, float* pPeak)
	{
		std::vector<float> Block(AudioFrames * 2);
		uint8_t Pixels[sizeof(DisplayPixels)];
		unsigned nW, nH;
		const unsigned nBlocks = static_cast<unsigned>(nSeconds * nRate / AudioFrames);
		for (unsigned b = 0; b < nBlocks; ++b)
		{
			const auto Start = std::chrono::steady_clock::now();
			Hat::Render(Block.data(), AudioFrames);
			nRenderSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
			nRenderedFrames += AudioFrames;
			for (float s : Block)
			{
				if (pPeak)
					*pPeak = std::max(*pPeak, std::fabs(s));
				if (pSamples)
					pSamples->push_back(s);
			}
			if (b % 4 == 0)
				Hat::UpdateDisplay(Pixels, nW, nH);
			Sleep(1); // let the UI timers (message display time) advance in real time
		}
	}

	unsigned CountFiles(const std::string& Pattern, DWORD nSize)
	{
		WIN32_FIND_DATAA Data;
		HANDLE hFind = FindFirstFileA(Pattern.c_str(), &Data);
		unsigned nCount = 0;
		if (hFind == INVALID_HANDLE_VALUE)
			return 0;
		do
			nCount += Data.nFileSizeLow == nSize && !(Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
		while (FindNextFileA(hFind, &Data));
		FindClose(hFind);
		return nCount;
	}

	int SelfTest(const std::string& Root)
	{
		const std::string Dir = Root + "\\selftest";
		CreateDirectoryA(Dir.c_str(), nullptr);
		FILE* pReport = fopen((Dir + "\\report.txt").c_str(), "w");
		const unsigned nRate = Hat::GetSampleRate();

		std::string First = Hat::GetEngineName();
		// až po návrat na první engine (položky menu: enginy a plánované, rezerva do 48)
		for (int nEngine = 0; nEngine < 48; ++nEngine)
		{
			const std::string Name = Hat::GetEngineName();
			if (nEngine > 0 && Name == First)
				break;

			// Nedostupný engine (zástupce v menu): jen obrazovky a důvod do reportu
			if (const char* pReason = Hat::GetUnavailableReason())
			{
				RunFor(1.0f, nRate, nullptr, nullptr);
				WriteDisplay(Dir + "\\" + std::to_string(nEngine) + "_" + Name + "_switch.pbm");
				RunFor(2.5f, nRate, nullptr, nullptr); // po zprávě o přepnutí stránka s důvodem
				WriteDisplay(Dir + "\\" + std::to_string(nEngine) + "_" + Name + "_na.pbm");
				WriteInfoScreen(Dir + "\\" + std::to_string(nEngine) + "_" + Name + "_info.bmp");
				if (pReport)
					fprintf(pReport, "%d %-10s N/A: %s\n", nEngine, Name.c_str(), pReason);
				Hat::SetSelectMode(0);
				Hat::Button(3, false); // next engine
				continue;
			}

			std::vector<float> Samples;
			float nPeak = 0;
			nRenderSeconds = 0;
			nRenderedFrames = 0;
			RunFor(1.0f, nRate, &Samples, nullptr); // engine name message on the display
			WriteDisplay(Dir + "\\" + std::to_string(nEngine) + "_" + Name + "_switch.pbm");

			const uint8_t Chord[] = {48, 60, 64, 67};
			for (uint8_t n : Chord)
			{
				const uint8_t On[3] = {0x90, n, 100};
				Hat::ParseMIDIBytes(On, 3);
			}
			RunFor(1.5f, nRate, &Samples, &nPeak);
			WriteDisplay(Dir + "\\" + std::to_string(nEngine) + "_" + Name + "_play.pbm");
			WriteInfoScreen(Dir + "\\" + std::to_string(nEngine) + "_" + Name + "_info.bmp");
			for (uint8_t n : Chord)
			{
				const uint8_t Off[3] = {0x80, n, 0};
				Hat::ParseMIDIBytes(Off, 3);
			}
			RunFor(1.5f, nRate, &Samples, nullptr);
			WriteWav(Dir + "\\" + std::to_string(nEngine) + "_" + Name + ".wav", Samples, nRate);

			if (pReport)
				fprintf(pReport, "%d %-10s peak %.3f %s, render %.1f ms per 1 s of audio\n", nEngine, Name.c_str(), nPeak,
				        nPeak > 0.01f ? "OK" : "TICHO", 1000.0 * nRenderSeconds * nRate / std::max<uint64_t>(nRenderedFrames, 1));

			// Varianty a presety (tlačítka 3/4 jako na hatu): na každé / každém krátký akord,
			// včetně návratu na první; u enginů se 128 programy (GM) prvních 64
			auto PlayStep = [&](const std::string& Kind, unsigned nStep, unsigned nCount) {
				Hat::Button(3, false);
				float nStepPeak = 0;
				RunFor(0.1f, nRate, nullptr, nullptr);
				WriteDisplay(Dir + "\\" + std::to_string(nEngine) + "_" + Name + "_" + Kind + std::to_string(nStep) + ".pbm");
				for (uint8_t n : Chord)
				{
					const uint8_t On[3] = {0x90, n, 100};
					Hat::ParseMIDIBytes(On, 3);
				}
				const uint8_t Drum[3] = {0x99, 38, 100}; // snare on channel 10 (GM engines)
				Hat::ParseMIDIBytes(Drum, 3);
				RunFor(0.4f, nRate, nullptr, &nStepPeak);
				for (uint8_t n : Chord)
				{
					const uint8_t Off[3] = {0x80, n, 0};
					Hat::ParseMIDIBytes(Off, 3);
				}
				// the omni engines play the snare as a held note: release it as well
				const uint8_t DrumOff[3] = {0x89, 38, 0};
				Hat::ParseMIDIBytes(DrumOff, 3);
				RunFor(0.2f, nRate, nullptr, nullptr);
				if (pReport)
					fprintf(pReport, "    %-7s %2u peak %.3f %s\n", Kind.c_str(), nStep % nCount, nStepPeak, nStepPeak > 0.01f ? "OK" : "TICHO");
			};

			unsigned nVariants = 0, nPresets = 0;
			Hat::GetCounts(nVariants, nPresets);
			if (pReport)
				fprintf(pReport, "    variants %u, presets %u\n", nVariants, nPresets);
			if (nVariants > 1)
			{
				for (unsigned nStep = 1; nStep <= nVariants; ++nStep)
				{
					Hat::SetSelectMode(1);
					PlayStep("variant", nStep, nVariants);

					// malá sada presetů závislá na variantě (Chips, JV-880): presety
					// v každé variantě; poslední (= první) varianta až níže
					unsigned nStepVariants = 0, nStepPresets = 0;
					Hat::GetCounts(nStepVariants, nStepPresets);
					if (nStep < nVariants && nStepPresets > 0 && nStepPresets <= 16)
					{
						Hat::SetSelectMode(2);
						const std::string Kind = "v" + std::to_string(nStep) + "-p";
						for (unsigned nPreset = 1; nPreset <= nStepPresets; ++nPreset)
							PlayStep(Kind, nPreset, nStepPresets);
					}
				}
				Hat::GetCounts(nVariants, nPresets);
			}
			if (nPresets > 0)
			{
				Hat::SetSelectMode(2);
				const unsigned nSteps = nPresets > 64 ? 64 : nPresets;
				for (unsigned nStep = 1; nStep <= nSteps; ++nStep)
					PlayStep("preset", nStep, nPresets);
			}

			Hat::SetSelectMode(0);
			Hat::Button(3, false); // next engine
		}

		if (pReport)
		{
			const char* pSkipped = Hat::GetSkippedEngines();
			fprintf(pReport, "skipped (init failed): %s\n", *pSkipped ? pSkipped : "none");
			fclose(pReport);
		}
		return 0;
	}
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR pCommandLine, int nShow)
{
	const std::string Root = ExeDirectory();
	// The application folder is the "SD card": some engine code (setBfree) opens
	// files with plain fopen() and relative paths, as on the Pi
	SetCurrentDirectoryA(Root.c_str());
	const bool bSelfTest = pCommandLine && strstr(pCommandLine, "--selftest");
	if (!Hat::Initialize(Root.c_str()))
	{
		if (!bSelfTest)
			MessageBoxA(nullptr, ("ACRSynth se nepodarilo spustit: zadny engine.\nPodrobnosti: " + Root + "\\ACRSynth.log").c_str(),
			            "ACRSynth", MB_ICONERROR);
		return 1;
	}
	if (bSelfTest)
		return SelfTest(Root);

	WNDCLASSA WindowClass = {};
	WindowClass.lpfnWndProc = WindowProc;
	WindowClass.hInstance = hInstance;
	WindowClass.lpszClassName = "ACRSynthHat";
	WindowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
	WindowClass.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
	RegisterClassA(&WindowClass);

	const int nClientW = HatWidth + static_cast<int>(Hat::InfoScreenWidth) * InfoScale + Margin;
	const int nClientH = Margin + static_cast<int>(Hat::InfoScreenHeight) * InfoScale + Margin + StatusHeight;
	RECT Window = {0, 0, nClientW, nClientH};
	const DWORD nStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	AdjustWindowRect(&Window, nStyle, FALSE);
	hMainWindow = CreateWindowA("ACRSynthHat", "ACRSynth", nStyle, CW_USEDEFAULT, CW_USEDEFAULT, Window.right - Window.left,
	                            Window.bottom - Window.top, nullptr, nullptr, hInstance, nullptr);

	// 64-pixel displays need a taller window
	unsigned nW = 0, nH = 0;
	Hat::UpdateDisplay(DisplayPixels, nW, nH);
	nDisplayWidth = nW;
	nDisplayHeight = nH;
	// (okno je kvůli informačnímu displeji vysoké 480 px, OLED 128x64 se vejde)
	Hat::UpdateInfoScreen(InfoPixels);

	OpenMIDIInputs();
	bAudioRunning = true;
	AudioThread = std::thread(AudioThreadMain, Hat::GetSampleRate());
	PlayerThread = std::thread(PlayerThreadMain);

	UpdateStatus();
	ShowWindow(hMainWindow, nShow);
	SetTimer(hMainWindow, 1, 16, nullptr);

	MSG Message;
	while (GetMessageA(&Message, nullptr, 0, 0) > 0)
	{
		TranslateMessage(&Message);
		DispatchMessageA(&Message);
	}

	CloseMIDIInputs();
	bAudioRunning = false;
	if (AudioThread.joinable())
		AudioThread.join();
	if (PlayerThread.joinable())
		PlayerThread.join();
	Hat::Shutdown();
	return 0;
}
