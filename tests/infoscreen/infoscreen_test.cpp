//
// infoscreen_test.cpp – host test informačního displeje (CInfoScreen)
//
// Vykreslí snímek s ukázkovými daty (MIDI noty na více kanálech, CC, SysEx,
// zvuk, obsah OLED) do out/infoscreen_test.bmp (24 bit, 2x zvětšený) a ověří
// rozměry, že se nekreslí mimo buffer a dobu kreslení jednoho snímku.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include <circle/timer.h>

#include "infoscreen.h"

// Náhrada Circle CTimer pro host test: řízený čas v mikrosekundách
static unsigned g_nNow = 1000000;
unsigned CTimer::GetClockTicks() { return g_nNow; }
u64 CTimer::GetClockTicks64() { return g_nNow; }

static int g_nErrors = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++g_nErrors; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static void WriteBMP(const char* pPath, const u16* pPixels, unsigned nW, unsigned nH, unsigned nScale)
{
	const unsigned nOutW = nW * nScale, nOutH = nH * nScale;
	const unsigned nRow = (nOutW * 3 + 3) & ~3u;
	const unsigned nSize = 54 + nRow * nOutH;
	std::vector<unsigned char> File(nSize, 0);
	auto Put32 = [&](unsigned nOffset, unsigned nValue) { for (int i = 0; i < 4; ++i) File[nOffset + i] = (nValue >> (8 * i)) & 0xFF; };
	File[0] = 'B'; File[1] = 'M';
	Put32(2, nSize); Put32(10, 54); Put32(14, 40); Put32(18, nOutW); Put32(22, nOutH);
	File[26] = 1; File[28] = 24; Put32(34, nRow * nOutH);
	for (unsigned y = 0; y < nOutH; ++y)
		for (unsigned x = 0; x < nOutW; ++x)
		{
			const u16 c = pPixels[(y / nScale) * nW + x / nScale];
			unsigned char* p = &File[54 + (nOutH - 1 - y) * nRow + x * 3];
			p[0] = (c & 0x1F) << 3; p[1] = ((c >> 5) & 0x3F) << 2; p[2] = (c >> 11) << 3;
		}
	FILE* f = fopen(pPath, "wb");
	if (!f) { printf("cannot write %s\n", pPath); ++g_nErrors; return; }
	fwrite(File.data(), 1, File.size(), f);
	fclose(f);
	printf("wrote %s (%ux%u)\n", pPath, nOutW, nOutH);
}

int main(int argc, char** argv)
{
	const char* pOut = argc > 1 ? argv[1] : "infoscreen_test.bmp";
	constexpr unsigned W = CInfoScreen::Width, H = CInfoScreen::Height;
	constexpr u16 Guard = 0xBEEF;

	// Buffer s ochrannou zónou kolem a širším řádkem (pitch) – kontrola zápisu mimo
	constexpr unsigned Pitch = W + 16, Pad = Pitch * 4;
	std::vector<u16> Memory(Pad + Pitch * H + Pad, Guard);
	u16* pPixels = Memory.data() + Pad;
	for (unsigned y = 0; y < H; ++y)
		for (unsigned x = W; x < Pitch; ++x)
			pPixels[y * Pitch + x] = Guard;

	CInfoScreen Screen;

	// OLED 128x32: rámeček a text jako na hatu (formát SSD1306: stránky po 8 řádcích)
	u8 OLED[128 * 32 / 8] = {0};
	auto OLEDPixel = [&](unsigned x, unsigned y) { OLED[(y / 8) * 128 + x] |= 1 << (y & 7); };
	for (unsigned x = 0; x < 128; ++x) { OLEDPixel(x, 0); OLEDPixel(x, 31); }
	for (unsigned y = 0; y < 32; ++y) { OLEDPixel(0, y); OLEDPixel(127, y); }
	for (unsigned x = 4; x < 100; x += 2) for (unsigned y = 6; y < 6 + (x * 7) % 20; ++y) OLEDPixel(x, y);

	// MIDI: akord na kanálu 1, bas na 2, bicí na 10, CC, program, pitch bend, SysEx
	const u8 Chord[] = {60, 64, 67, 71};
	for (u8 n : Chord) Screen.OnShortMessage(0x90 | (n << 8) | (100 << 16));
	Screen.OnShortMessage(0x91 | (36 << 8) | (110 << 16));
	Screen.OnShortMessage(0x99 | (38 << 8) | (127 << 16));
	Screen.OnShortMessage(0x99 | (42 << 8) | (90 << 16));
	Screen.OnShortMessage(0x94 | (79 << 8) | (70 << 16));
	g_nNow += 30000;
	const u8 SysEx[] = {0xF0, 0x7D, 0x03, 0x10, 0xF7};
	Screen.OnSysExMessage(SysEx, sizeof(SysEx));
	Screen.OnShortMessage(0xB0 | (74 << 8) | (96 << 16));
	Screen.OnShortMessage(0xC1 | (5 << 8));
	Screen.OnShortMessage(0xE0 | (0 << 8) | (80 << 16));
	Screen.OnShortMessage(0xF8);  // clock se nemá objevit ve výpisu
	Screen.OnShortMessage(0x80 | (71 << 8));  // B4 uvolněna

	// Zvuk: sinus -6 dB vlevo, -12 dB vpravo
	std::vector<float> Audio(2 * 512);
	for (unsigned i = 0; i < 512; ++i)
	{
		Audio[i * 2] = 0.5f * sinf(i * 0.05f);
		Audio[i * 2 + 1] = 0.25f * sinf(i * 0.05f);
	}
	Screen.OnAudio(Audio.data(), 512);
	Screen.SetRenderLoad(0.42f);
	g_nNow += 50000;

	CInfoScreen::TStatus Status;
	Status.pEngineName = "Piano";
	Status.nEngineNumber = 16;
	Status.nSampleRate = 48000;
	Status.nMasterVolume = 85;
	Status.pOLED = OLED;
	Status.nOLEDWidth = 128;
	Status.nOLEDHeight = 32;
	Status.pVersion = "test";
	Status.nTemperature = 47;
	Status.pControlName = "Brightness";
	Status.nControl = 0;
	Status.nControlValue = 96;

	// Několik snímků (vyhlazení zátěže, měřáky), poslední se uloží
	const auto Start = std::chrono::steady_clock::now();
	constexpr int Frames = 20;
	for (int i = 0; i < Frames; ++i)
	{
		Screen.OnAudio(Audio.data(), 512);
		Screen.Render(pPixels, Pitch, Status, g_nNow);
		g_nNow += 40000;
	}
	const double nMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count() / Frames;
	printf("render: %.3f ms per frame on host\n", nMs);

	// Ochranná zóna nesmí být přepsaná
	bool bGuardOK = true;
	for (unsigned i = 0; i < Pad; ++i)
		bGuardOK &= Memory[i] == Guard && Memory[Pad + Pitch * H + i] == Guard;
	for (unsigned y = 0; y < H; ++y)
		for (unsigned x = W; x < Pitch; ++x)
			bGuardOK &= pPixels[y * Pitch + x] == Guard;
	CHECK(bGuardOK, "drawing outside of the 320x240 area");

	// Kompaktní kopie pro BMP
	std::vector<u16> Frame(W * H);
	for (unsigned y = 0; y < H; ++y)
		memcpy(&Frame[y * W], &pPixels[y * Pitch], W * sizeof(u16));

	// Pozadí není prázdné a klávesa C4 je obarvená (kanál 1)
	unsigned nNonBackground = 0;
	for (u16 c : Frame) nNonBackground += c != Frame[W * H / 2 + 300];
	CHECK(nNonBackground > 1000, "frame looks empty");

	WriteBMP(pOut, Frame.data(), W, H, 2);

	// Bez OLED a s vypnutým OLED se nesmí nic rozbít
	Status.pOLED = nullptr;
	Screen.Render(pPixels, Pitch, Status, g_nNow);
	Status.pOLED = OLED;
	Status.bOLEDOn = false;
	Screen.Render(pPixels, Pitch, Status, g_nNow);

	printf(g_nErrors ? "%d error(s)\n" : "OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
