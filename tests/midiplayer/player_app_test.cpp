// player_app_test.cpp – host test obrazovky ACRMidiPlayeru (fáze 2, bez okna):
// CMidiApp nad acr::Video v textovém režimu, scénář kláves jako v okně (každý
// snímek 20 ms: klávesy, Render, Draw). Snímky obrazovky se ukládají jako text
// (buňky 80x25, znaky CP437 převedené na ASCII) a jako obrázek PPM (720x400,
// stejný převod řádků jako Win32Display); kontroluje se obsah buněk a stav aplikace.
// Použití: player_app_test <kořen s daty enginů> <složka pro snímky>
#include <sys/stat.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <fatfs/ff.h>

#include "core/FileSys.h"
#include "midiapp.h"
#include "synth/synthbase.h"
#include "testsong.h"

static int Failures = 0;
#define CHECK(cond)                                                \
	do                                                             \
	{                                                              \
		if (!(cond))                                               \
		{                                                          \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			++Failures;                                            \
		}                                                          \
	} while (0)

static std::string OutDir;

// Znak CP437 jako ASCII pro textový snímek
static char ToText(uint8_t ch)
{
	switch (ch)
	{
		case 0xDB: return '#'; // plný blok (úroveň, časová osa)
		case 0xB0: return ':'; // šrafa (zbytek časové osy)
		case 0xFA: return '.'; // tečka (prázdná úroveň)
		case 0x1A: return '>';
		case 0x1B: return '<';
		case 0xC4: case 0xCD: return '-';
		case 0xB3: case 0xBA: return '|';
		case 0xDA: case 0xBF: case 0xC0: case 0xD9: case 0xC9: case 0xBB: case 0xC8: case 0xBC: case 0xC3: case 0xB4: return '+';
		default: return ch >= 32 && ch < 127 ? static_cast<char>(ch) : ch == 0 ? ' ' : '?';
	}
}

static std::string RowText(const acr::Video& Video, int nRow)
{
	std::string s;
	for (int nCol = 0; nCol < Video.mode().columns; ++nCol)
		s += ToText(Video.charAt(nCol, nRow));
	return s;
}

static bool ScreenHas(const acr::Video& Video, const char* pText)
{
	for (int nRow = 0; nRow < Video.mode().rows; ++nRow)
		if (RowText(Video, nRow).find(pText) != std::string::npos)
			return true;
	return false;
}

static void Snapshot(const acr::Video& Video, const char* pName)
{
	FILE* pFile = fopen((OutDir + "/app_" + pName + ".txt").c_str(), "w");
	if (!pFile)
	{
		printf("FAIL: cannot write snapshot %s\n", pName);
		++Failures;
		return;
	}
	for (int nRow = 0; nRow < Video.mode().rows; ++nRow)
		fprintf(pFile, "%s|\n", RowText(Video, nRow).c_str());
	fclose(pFile);

	// Obraz tak, jak ho kreslí okno: řádky v indexech palety -> RGB
	const int nWidth = Video.outputWidth(), nHeight = Video.outputHeight();
	pFile = fopen((OutDir + "/app_" + pName + ".ppm").c_str(), "wb");
	if (!pFile)
		return;
	fprintf(pFile, "P6\n%d %d\n255\n", nWidth, nHeight);
	std::vector<uint8_t> Line(nWidth), RGB(nWidth * 3);
	for (int y = 0; y < nHeight; ++y)
	{
		Video.renderLine(y, Line.data(), 0);
		for (int x = 0; x < nWidth; ++x)
		{
			const acr::Rgb Color = Video.paletteColor(Line[x]);
			RGB[x * 3] = Color.r;
			RGB[x * 3 + 1] = Color.g;
			RGB[x * 3 + 2] = Color.b;
		}
		fwrite(RGB.data(), 1, RGB.size(), pFile);
	}
	fclose(pFile);
}

int main(int argc, char* argv[])
{
	const std::string Root = argc > 1 ? argv[1] : ".";
	OutDir = argc > 2 ? argv[2] : ".";
	ACR_SetRootDirectory(Root.c_str());
	ACR_SetLogName("player_app_test.log");

	// Složka se skladbami: tři soubory MIDI, jeden vadný a jeden jiného typu
	const std::string Songs = OutDir + "/app_songs";
	mkdir(Songs.c_str(), 0755);
	const testsong::TBytes Song = testsong::Build();
	for (const char* pName : {"Alpha.mid", "beta.MID", "Gamma.kar"})
		CHECK(acr::fs::writeFile(acr::fs::join(Songs, pName), Song.data(), Song.size()));
	CHECK(acr::fs::writeFile(acr::fs::join(Songs, "broken.mid"), "not a MIDI file", 15));
	CHECK(acr::fs::writeFile(acr::fs::join(Songs, "readme.txt"), "x", 1));

	acr::Video Video;
	CMidiApp::TConfig Config;
	Config.StartDir = Songs;
	Config.nStartEngine = 1; // OPL3 (bez dat)
	CMidiApp App(Video, Config);
	CHECK(Video.isText() && Video.mode().columns == 80 && Video.mode().rows == 25);
	const unsigned nRate = App.GetSampleRate();

	std::vector<s16> Stereo(nRate / 50 * 2);
	long long nPeak = 0;
	const auto Frames = [&](int nCount)
	{
		for (int i = 0; i < nCount; ++i)
		{
			App.Render(Stereo.data(), static_cast<int>(Stereo.size() / 2));
			App.WaitLoad(); // načítání enginu běží ve vlákně: test na něj čeká
			for (s16 nSample : Stereo)
				if (llabs(nSample) > nPeak)
					nPeak = llabs(nSample);
			App.Draw();
		}
	};
	const auto Press = [&](uint8_t nCode, int nFramesAfter = 2)
	{
		App.Key(acr::KeyEvent{nCode, true, 0});
		App.Key(acr::KeyEvent{nCode, false, 0});
		Frames(nFramesAfter);
	};
	CMIDIPlayer& Player = App.GetCore().GetPlayer();
	const CEngineHost& Engines = App.GetCore().GetEngines();

	// Start: prohlížeč souborů s filtrem; engine se načte až po prvním Draw
	App.Draw();
	CHECK(App.IsBusy() && ScreenHas(Video, "Loading OPL3"));
	Frames(2);
	CHECK(!App.IsBusy() && Engines.GetSynth() != nullptr && !strcmp(Engines.GetName(), "OPL3"));
	CHECK(!App.IsPlayerScreen());
	CHECK(ScreenHas(Video, "Alpha.mid") && ScreenHas(Video, "beta.MID") && ScreenHas(Video, "Gamma.kar") && ScreenHas(Video, "broken.mid"));
	CHECK(!ScreenHas(Video, "readme.txt") && ScreenHas(Video, "MIDI player") && ScreenHas(Video, "F10 menu"));
	Snapshot(Video, "1_browser");

	// Tab = všechny soubory, zpět na filtr
	Press(acr::KeyTab);
	CHECK(ScreenHas(Video, "readme.txt"));
	Press(acr::KeyTab);
	CHECK(!ScreenHas(Video, "readme.txt"));

	// Enter na prvním souboru: přehrávač, seznam ze složky
	Press(acr::KeyHome);
	if (ScreenHas(Video, ".. ")) // položka nadřazené složky
		Press(acr::KeyDown);
	Press(acr::KeyEnter);
	CHECK(App.IsPlayerScreen() && App.GetTrackCount() == 4 && App.GetTrackIndex() == 0);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Playing && Player.GetLengthSeconds() == 16);
	Frames(150); // 3 s
	CHECK(nPeak > 2000);
	CHECK(ScreenHas(Video, "ACR MIDI Player") && ScreenHas(Video, "PLAY 1/4") && ScreenHas(Video, "Alpha"));
	CHECK(RowText(Video, 3).find("OPL3 (2/16)") != std::string::npos);
	CHECK(RowText(Video, 5).find("00:03 / 00:16  Loop off  Vol 100%") != std::string::npos);
	CHECK(RowText(Video, 8).find("01 Grand Piano") != std::string::npos && RowText(Video, 9).find("02 Finger Bass") != std::string::npos);
	CHECK(RowText(Video, 10).find("03 Strings 1") != std::string::npos && RowText(Video, 11).find("04 Flute") != std::string::npos);
	CHECK(RowText(Video, 17).find("10 Drums") != std::string::npos);
	CHECK(RowText(Video, 6).find("#") != std::string::npos && RowText(Video, 6).find(":") != std::string::npos); // časová osa
	CHECK(RowText(Video, 11).find("G-5") != std::string::npos); // flétna, druhý takt (nota 79)
	CHECK(RowText(Video, 9).find(">  1 Alpha") != std::string::npos && RowText(Video, 12).find("4 Gamma") != std::string::npos);
	Snapshot(Video, "2_player");

	// Pauza, pokračování, stop, hlasitost, smyčka
	Press(' ');
	CHECK(Player.GetState() == CMIDIPlayer::TState::Paused && ScreenHas(Video, "PAUSE 1/4"));
	Press(' ');
	CHECK(Player.GetState() == CMIDIPlayer::TState::Playing);
	Press('-'), Press('-');
	CHECK(ScreenHas(Video, "Vol 90%") && Engines.GetMasterVolume() == 90);
	Press('+'), Press('=');
	CHECK(ScreenHas(Video, "Vol 100%"));
	Press('l');
	CHECK(App.GetLoop() == CMidiApp::TLoop::Track && ScreenHas(Video, "Loop track") && Player.GetLoop());
	Press('l');
	CHECK(App.GetLoop() == CMidiApp::TLoop::List && ScreenHas(Video, "Loop list") && !Player.GetLoop());

	// Posun: vpřed dvakrát o 5 s, zpět, Home
	const u64 nBefore = Player.GetPositionMicros();
	Press(acr::KeyRight, 0), Press(acr::KeyRight, 0);
	CHECK(Player.GetPositionMicros() == nBefore + 10000000);
	Press(acr::KeyLeft, 0);
	CHECK(Player.GetPositionMicros() == nBefore + 5000000);
	Press(acr::KeyHome, 0);
	CHECK(Player.GetPositionMicros() == 0);
	Frames(50);
	CHECK(Player.GetPositionMicros() == 1000000);

	// Engine: E objedná výměnu (hláška), provede se až po Draw; hraje dál
	App.Key(acr::KeyEvent{'e', true, 0});
	CHECK(App.IsBusy() && !strcmp(Engines.GetName(), "OPL3"));
	App.Draw();
	CHECK(ScreenHas(Video, "Loading OPL4"));
	Frames(3);
	CHECK(!App.IsBusy() && !strcmp(Engines.GetName(), "OPL4") && Player.GetState() == CMIDIPlayer::TState::Playing);
	if (!Engines.GetSynth())
	{
		// Bez ROM: engine zůstává vybraný, řádek Engine říká proč a co nahrát
		CHECK(RowText(Video, 3).find(std::string("OPL4 (3/16)  ") + Engines.GetError()) != std::string::npos);
		CHECK(RowText(Video, 3).find("copy yrw801.rom to opl4/") != std::string::npos);
		Snapshot(Video, "3_engine_missing");
	}
	// Shift+E zpět na OPL3; E přes všechny enginy dokola (dostupné i nedostupné)
	Press('E', 3);
	CHECK(!strcmp(Engines.GetName(), "OPL3") && Engines.GetSynth() != nullptr);
	unsigned nAvailable = 0;
	for (unsigned i = 0; i < CEngineHost::GetCount(); ++i)
	{
		Press('e', 3);
		CHECK(!App.IsBusy() && Engines.GetIndex() == (2 + i) % CEngineHost::GetCount());
		nAvailable += Engines.GetSynth() != nullptr;
		// Nedostupný engine: důvod a co nahrát se celé vejdou na řádek
		CHECK((Engines.GetSynth() != nullptr) == (Engines.GetError() == nullptr));
		if (Engines.GetError())
			CHECK(RowText(Video, 3).find(std::string(Engines.GetError()) + " - " + Engines.GetNeed() + " ") != std::string::npos);
	}
	CHECK(!strcmp(Engines.GetName(), "OPL3") && nAvailable >= 2);
	printf("engines available in this run: %u of %u\n", nAvailable, CEngineHost::GetCount());

	// Banka: B přepne variantu enginu (OPL3 má vestavěné banky a čipy)
	const size_t nVariants = Engines.GetSynth()->GetVariantCount();
	const size_t nVariant = Engines.GetSynth()->GetVariantIndex();
	Press('b', 3);
	if (nVariants > 1)
	{
		CHECK(Engines.GetSynth()->GetVariantIndex() == (nVariant + 1) % nVariants);
		char Expected[16];
		snprintf(Expected, sizeof(Expected), "(%u/%u)", static_cast<unsigned>((nVariant + 1) % nVariants + 1), static_cast<unsigned>(nVariants));
		CHECK(RowText(Video, 4).find(Expected) != std::string::npos);
		Press('B', 3);
		CHECK(Engines.GetSynth()->GetVariantIndex() == nVariant);
	}
	nPeak = 0;
	Frames(100);
	CHECK(nPeak > 2000); // po všech výměnách stále hraje

	// Seznam: další skladba, výběr šipkami, vadný soubor, konec seznamu se smyčkou
	Press('n');
	CHECK(App.GetTrackIndex() == 1 && RowText(Video, 10).find(">  2 beta") != std::string::npos && ScreenHas(Video, "PLAY 2/4"));
	Press(acr::KeyDown), Press(acr::KeyEnter);
	CHECK(App.GetTrackIndex() == 2 && App.GetStatus() == "Not a MIDI file" && RowText(Video, 7).find("Not a MIDI file") != std::string::npos);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Stopped);
	Snapshot(Video, "4_bad_file");
	Press(acr::KeyPageDown);
	CHECK(App.GetTrackIndex() == 3 && Player.GetState() == CMIDIPlayer::TState::Playing && App.GetStatus().empty());
	// Konec skladby: smyčka seznamu pokračuje první skladbou
	Player.Seek(15900000);
	Frames(10);
	CHECK(App.GetTrackIndex() == 0 && Player.GetState() == CMIDIPlayer::TState::Playing);
	// Bez smyčky: předchozí před první = stop
	Press('l');
	CHECK(App.GetLoop() == CMidiApp::TLoop::Off);
	Press('p');
	CHECK(App.GetTrackIndex() == 0 && Player.GetState() == CMIDIPlayer::TState::Stopped && ScreenHas(Video, "STOP 1/4"));
	Press(' ');
	CHECK(Player.GetState() == CMIDIPlayer::TState::Playing);
	Press('s');
	CHECK(Player.GetState() == CMIDIPlayer::TState::Stopped && Player.GetPositionMicros() == 0);
	Press(' ', 25);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Playing && Player.GetPositionMicros() > 400000);

	// Help (F1) a menu (F10): hudba hraje dál, Esc zavře
	Press(acr::KeyF1);
	CHECK(App.IsHelpOpen() && ScreenHas(Video, "MIDI player - Help") && ScreenHas(Video, "Player keys"));
	Snapshot(Video, "5_help");
	const u64 nHelp = Player.GetPositionMicros();
	Frames(10);
	CHECK(Player.GetPositionMicros() == nHelp + 200000);
	Press(acr::KeyEscape);
	CHECK(!App.IsHelpOpen() && App.IsPlayerScreen() && ScreenHas(Video, "PLAY 1/4"));
	Press(acr::KeyF1 + 9);
	CHECK(App.IsMenuOpen() && ScreenHas(Video, "Quit player") && ScreenHas(Video, "Next bank"));
	Snapshot(Video, "6_menu");
	// Menu -> Engine -> seznam enginů, vybrat SNES (13. položka)
	Press(acr::KeyDown), Press(acr::KeyEnter);
	CHECK(ScreenHas(Video, "SoundScape") && ScreenHas(Video, "JV-880"));
	Snapshot(Video, "7_menu_engines");
	Press(acr::KeyHome);
	for (int i = 0; i < 12; ++i)
		Press(acr::KeyDown, 0);
	Press(acr::KeyEnter, 4);
	CHECK(!App.IsMenuOpen() && !strcmp(Engines.GetName(), "SNES") && Engines.GetSynth() != nullptr);
	CHECK(RowText(Video, 3).find("SNES (13/16)") != std::string::npos);
	nPeak = 0;
	Frames(100);
	CHECK(nPeak > 2000);
	Snapshot(Video, "8_snes");

	// Esc = zpět na soubory (ticho), Esc v prohlížeči aplikaci neukončí; konec jen z menu
	Press(acr::KeyEscape);
	CHECK(!App.IsPlayerScreen() && Player.GetState() == CMIDIPlayer::TState::Stopped && ScreenHas(Video, "Alpha.mid"));
	Press(acr::KeyEscape);
	CHECK(!App.QuitRequested());
	// Open(): cesta k souboru (přetažení do okna) a ke složce
	App.Open(acr::fs::join(Songs, "Gamma.kar"));
	Frames(2);
	CHECK(App.IsPlayerScreen() && App.GetTrackIndex() == 3 && Player.GetState() == CMIDIPlayer::TState::Playing);
	App.Open(Songs);
	Frames(2);
	CHECK(!App.IsPlayerScreen());

	// Načítání enginu ve vlákně: Render dává ticho, klávesy přehrávače se zahodí,
	// soubor otevřený během načítání se spustí až po něm
	App.Open(acr::fs::join(Songs, "Alpha.mid"));
	Frames(2);
	App.Key(acr::KeyEvent{'e', true, 0});
	App.Draw();
	Stereo.assign(Stereo.size(), 1);
	App.Render(Stereo.data(), static_cast<int>(Stereo.size() / 2)); // spustí vlákno
	CHECK(App.IsLoading() && Stereo[0] == 0 && Stereo.back() == 0);
	App.Key(acr::KeyEvent{acr::KeyEscape, true, 0}); // zahozeno
	App.Open(acr::fs::join(Songs, "beta.MID"));      // odloženo
	App.Draw();
	CHECK(App.IsPlayerScreen() && App.GetTrackIndex() == 0 && ScreenHas(Video, "Loading "));
	App.WaitLoad();
	CHECK(App.IsLoading()); // výsledek převezme až Render
	Frames(1);
	CHECK(!App.IsLoading() && !App.IsBusy() && App.GetTrackIndex() == 1 && Player.GetState() == CMIDIPlayer::TState::Playing);
	App.Open(Songs);
	Frames(2);
	CHECK(!App.IsPlayerScreen());

	Press('m');
	CHECK(App.IsMenuOpen());
	Press(acr::KeyEnd), Press(acr::KeyEnter);
	CHECK(App.QuitRequested());

	printf("player_app_test: %s (%d)\n", Failures ? "FAILED" : "OK", Failures);
	return Failures ? 1 : 0;
}
