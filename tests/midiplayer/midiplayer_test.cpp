// midiplayer_test.cpp – host test přehrávače MIDI souborů (CMIDIPlayer) a jeho
// ovládání tlačítky (CPanel): test si složky a soubory SMF vytvoří sám, čas je
// umělý. Kontroluje pořadí a čas událostí, pauzu, výměnu enginu, engine s jedním
// zvukem, poškozené soubory a stránky OLED (vypíše je jako text).
#include <sys/stat.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <circle/timer.h>

#include "midiplayer.h"
#include "panel.h"
#include "synth/synthbase.h"

void HostFS_SetRoot(const char* pPath);

static u64 nNow = 0xFFF00000; // 32bitový čítač během testu přeteče
unsigned CTimer::GetClockTicks() { return static_cast<unsigned>(nNow); }
u64 CTimer::GetClockTicks64() { return nNow; }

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

class CFakeSynth : public CSynthBase
{
public:
	CFakeSynth() : CSynthBase(48000) {}
	virtual bool Initialize() override { return true; }
	virtual void HandleMIDISysExMessage(const u8*, size_t) override {}
	virtual bool IsActive() override { return false; }
	virtual void AllSoundOff() override { ++nSoundOffs; }
	virtual void SetMasterVolume(u8) override {}
	virtual size_t Render(s16*, size_t nFrames) override { return nFrames; }
	virtual size_t Render(float*, size_t nFrames) override { return nFrames; }
	virtual void ReportStatus() const override {}
	virtual void UpdateLCD(CLCD&, unsigned int) override {}
	int nSoundOffs = 0;
};

struct TEvent
{
	u64 nTime;
	u32 nMessage; // SysEx = 0xF0 | délka << 8
};

class CHost : public CPanel::IHost, public CMIDIPlayer::IHost
{
public:
	virtual void PanelSwitchSynth(TSynth, CSynthBase* pSynth) override { pCurrent = pSynth; }
	virtual void PlayerShortMessage(u32 nMessage) override
	{
		Events.push_back({nNow, nMessage});
		pPanel->OnShortMessage(nMessage);
	}
	virtual void PlayerSysExMessage(const u8* pData, size_t nSize) override
	{
		CHECK(pData[0] == 0xF0 && pData[nSize - 1] == 0xF7);
		Events.push_back({nNow, 0xF0 | static_cast<u32>(nSize) << 8});
	}
	int Count(u32 nMessage) const
	{
		int n = 0;
		for (const TEvent& Event : Events)
			n += Event.nMessage == nMessage;
		return n;
	}
	u64 TimeOf(u32 nMessage) const
	{
		for (const TEvent& Event : Events)
			if (Event.nMessage == nMessage)
				return Event.nTime;
		return 0;
	}
	std::vector<TEvent> Events;
	CSynthBase* pCurrent = nullptr;
	CPanel* pPanel = nullptr;
};

class CTextLCD : public CLCD
{
public:
	CTextLCD() : CLCD(128, 32) {}
	virtual bool Initialize() override { return true; }
	virtual TType GetType() const override { return TType::Graphical; }
	virtual void Clear(bool = true) override { memset(Pixels, 0, sizeof(Pixels)); }
	virtual void SetPixel(u8 nX, u8 nY) override { Set(nX, nY, true); }
	virtual void ClearPixel(u8 nX, u8 nY) override { Set(nX, nY, false); }
	virtual void DrawFilledRect(u8 nX1, u8 nY1, u8 nX2, u8 nY2, bool = false) override
	{
		for (int y = nY1; y <= nY2; ++y)
			for (int x = nX1; x <= nX2; ++x)
				Set(x, y, true);
	}
	void Dump(const char* pTitle) const
	{
		printf("--- %s\n", pTitle);
		for (int y = 0; y < 32; y += 2)
		{
			for (int x = 0; x < 128; ++x)
				fputs(Pixels[y][x] ? (Pixels[y + 1][x] ? "█" : "▀") : Pixels[y + 1][x] ? "▄" : " ", stdout);
			puts("|");
		}
	}
	bool Pixels[32][128] = {};

private:
	void Set(int x, int y, bool bOn)
	{
		CHECK(x < 128 && y < 32);
		if (x < 128 && y < 32)
			Pixels[y][x] = bOn;
	}
};

using TBytes = std::string;
static TBytes B(std::initializer_list<int> List)
{
	TBytes s;
	for (int n : List)
		s += static_cast<char>(n);
	return s;
}
static TBytes BE32(size_t n) { return B({int(n >> 24 & 255), int(n >> 16 & 255), int(n >> 8 & 255), int(n & 255)}); }
static TBytes Track(const TBytes& Data) { return "MTrk" + BE32(Data.size()) + Data; }
static TBytes Header(int nFormat, int nTracks, int nDivision)
{
	return "MThd" + BE32(6) + B({0, nFormat, 0, nTracks, nDivision >> 8, nDivision & 255});
}
static const TBytes End = B({0, 0xFF, 0x2F, 0});

static std::string Root;
static void WriteFile(const char* pName, const TBytes& Data)
{
	FILE* const f = fopen((Root + "/" + pName).c_str(), "wb");
	fwrite(Data.data(), 1, Data.size(), f);
	fclose(f);
}

int main(int argc, char* argv[])
{
	Root = argc > 1 ? argv[1] : ".";
	HostFS_SetRoot(Root.c_str());
	for (const char* p : {"/midi", "/midi/Games", "/midi/ambient", "/midi/Empty", "/usb", "/usb/midi", "/usb/midi/Stick"})
		mkdir((Root + p).c_str(), 0755);

	// Formát 1, 480 tiků: stopa tempa (120 BPM, od tiku 480 60 BPM) a dvě stopy
	// 0 s: SysEx, PC 5 a CC 7 na kanálu 1, noty kanálů 1 a 10; 0,5 s: konec not (running
	// status), 1,5 s: další nota (tik 960), 10,5 s konec
	const TBytes Song = Header(1, 3, 480) +
		Track(B({0, 0xFF, 0x51, 3, 0x07, 0xA1, 0x20, 0x83, 0x60, 0xFF, 0x51, 3, 0x0F, 0x42, 0x40}) + End) +
		Track(B({0, 0xF0, 5, 0x7E, 0x7F, 9, 1, 0xF7, 0, 0xC0, 5, 0, 0xB0, 7, 90, 0, 64, 127, 0, 74, 33, 0, 0x90, 60, 100, 0x83, 0x60, 60, 0,
		         0x83, 0x60, 62, 100, 0xA1, 0x60, 62, 0}) + End) + // 9 s při 60 BPM = 4320 tiků
		Track(B({0, 0x99, 36, 110, 0x83, 0x60, 0x89, 36, 0}) + End);
	WriteFile("midi/Games/Doom.mid", Song);
	WriteFile("midi/Games/a very long name of a MIDI file.MID", Song);
	WriteFile("midi/Games/readme.txt", "x");
	WriteFile("midi/ambient/bad.mid", "this is not a MIDI file at all");
	WriteFile("midi/ambient/cut.mid", Song.substr(0, Song.size() - 30));
	WriteFile("midi/ambient/format2.mid", Header(2, 1, 96) + Track(End));
	WriteFile("midi/ambient/garbage.mid", Header(1, 2, 96) + Track(B({0, 60, 1, 2, 3})) + Track(B({0, 0x90, 60, 1, 0, 0xFF, 1, 0xFF, 0xFF, 0x7F})));
	WriteFile("midi/ambient/rmid.rmi", "RIFF" + BE32(0) + "RMIDdata" + BE32(0) + Header(0, 1, 0xE728) + // SMPTE 25 x 40 = 1000 tiků/s
		Track(B({0x87, 0x68, 0x90, 60, 1, 0, 0xF0, 2, 0x43, 0x10, 0, 0xF7, 2, 1, 0xF7}) + End));
	WriteFile("midi/root.mid", Song);
	WriteFile("usb/midi/Stick/x.mid", Song);

	CFakeSynth SoundFont, Piano;
	CHost Host;
	CPanel Panel;
	CMIDIPlayer Player;
	CTextLCD LCD;
	Panel.SetHost(&Host);
	Panel.SetPlayer(&Player);
	Player.SetHost(&Host);
	Panel.AddEngine(TSynth::SoundFont, &SoundFont, "SoundFont");
	Panel.AddEngine(TSynth::Piano, &Piano, "Piano");
	Host.pCurrent = &SoundFont;
	Host.pPanel = &Panel;

	const auto Press = [&](unsigned nButton) { Panel.Button(nButton - 1, false, Host.pCurrent); };
	const auto Run = [&](unsigned nMillis)
	{
		for (unsigned i = 0; i < nMillis; ++i)
		{
			nNow += 1000;
			Panel.UpdatePlayer(Host.pCurrent, CTimer::GetClockTicks());
			if (i % 16 == 0)
			{
				LCD.Clear();
				Panel.Draw(LCD, Host.pCurrent, CTimer::GetClockTicks());
			}
		}
	};

	// Tlačítko 2 otevře přehrávač na složce; pořadí složek SD (kořen, A-Z), USB
	Run(20);
	Press(2);
	CHECK(Panel.GetDisplayMode() == CPanel::TDisplayMode::Player && Panel.GetPlayerField() == CPanel::TPlayerField::Folder);
	CHECK(Player.GetFolderCount() == 5 && !strcmp(Player.GetFolderName(), "midi/") && !strcmp(Player.GetFileName(), "root.mid"));
	Press(4);
	CHECK(!strcmp(Player.GetFolderName(), "ambient") && Player.GetFileCount() == 5);
	Press(4);
	CHECK(!strcmp(Player.GetFolderName(), "Empty") && Player.GetFileCount() == 0);
	CHECK(!Player.Play());
	Run(20);
	LCD.Dump("prázdná složka");
	Press(3), Press(3), Press(3);
	CHECK(!strcmp(Player.GetFolderName(), "Stick") && !strcmp(Player.GetFileName(), "x.mid"));
	Press(3);
	CHECK(!strcmp(Player.GetFolderName(), "Games") && Player.GetFileCount() == 2);
	Run(20);
	LCD.Dump("výběr složky");

	// Tlačítko 2: soubor, potom přehrávání, potom zase složka
	Press(2);
	CHECK(Panel.GetPlayerField() == CPanel::TPlayerField::File);
	Run(20);
	LCD.Dump("výběr souboru");
	Press(4);
	CHECK(!strcmp(Player.GetFileName(), "Doom.mid"));
	Press(2);
	CHECK(Panel.GetPlayerField() == CPanel::TPlayerField::Playback);
	Press(2);
	CHECK(Panel.GetPlayerField() == CPanel::TPlayerField::Folder);
	Press(2), Press(2);

	// Spuštění: časy událostí, změna tempa, délka
	Host.Events.clear();
	Press(3);
	const u64 nStart = nNow;
	CHECK(Player.GetState() == CMIDIPlayer::TState::Playing && Player.GetLengthSeconds() == 10);
	Run(1000);
	LCD.Dump("hraje se, 1 s");
	CHECK(Host.TimeOf(0x6F0) == nStart + 1000);     // SysEx
	CHECK(Host.TimeOf(0x643C90) == nStart + 1000);  // nota 60
	CHECK(Host.TimeOf(0x003C90) == nStart + 500000); // running status, note off
	CHECK(Host.Count(0x0005C0) == 1 && Host.Count(0x5A07B0) == 1 && Host.Count(0x214AB0) == 1 && Host.Count(0x6E2499) == 1);
	Run(1000);
	CHECK(Host.TimeOf(0x643E90) == nStart + 1500000); // po změně tempa

	// Pauza: note off a pedál, čas stojí; pokračování vrátí pedál
	Host.Events.clear();
	Press(4);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Paused);
	CHECK(Host.Count(0x403E80) == 1 && Host.Count(0x0040B0) == 1);
	Run(7000);
	CHECK(Player.GetPositionSeconds() == 2);
	LCD.Dump("pauza");
	Press(3);
	CHECK(Host.Count(0x7F40B0) == 1);
	const u64 nResume = nNow;

	// Sloupce až 5 s po spuštění (vrchní řádek je jméno souboru, ne stav)
	Run(4900);
	CTextLCD Before = LCD;
	Run(200);
	CHECK(!LCD.Pixels[20][11]);
	Panel.OnShortMessage(0x7F3C91); // nota na kanálu 2 zvedne druhý sloupec
	Run(200);
	LCD.Dump("sloupce kanálů");
	CHECK(LCD.Pixels[20][11] && !LCD.Pixels[20][3]);
	CHECK(memcmp(Before.Pixels, LCD.Pixels, sizeof(LCD.Pixels)));

	// Jiný engine při hraní: starý ztichne, engine s jedním zvukem nedostane PC, CC 7 ani bicí
	Press(1);
	CHECK(Panel.GetDisplayMode() == CPanel::TDisplayMode::EnginePreset && Player.GetState() == CMIDIPlayer::TState::Playing);
	Host.Events.clear();
	Panel.SetSelectMode(CPanel::TSelectMode::Engine);
	Press(4);
	CHECK(Host.pCurrent == &Piano);
	Run(10);
	CHECK(SoundFont.nSoundOffs == 1 && Host.Count(0x7F40B0) == 1 && Host.Count(0x0005C0) == 0 && Host.Count(0x5A07B0) == 0);
	// a zpět: program a hlasitost se pošlou znovu
	Press(3);
	Run(10);
	CHECK(Host.pCurrent == &SoundFont && Host.Count(0x0005C0) == 1 && Host.Count(0x5A07B0) == 1);

	// Konec: note off v čase 10,5 s, stav Stopped
	Run(4000);
	CHECK(Host.TimeOf(0x003E90) == nResume + 8500000);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Stopped);

	// Jeden zvuk: celý soubor bez bicích
	Host.pCurrent = &Piano;
	Run(10);
	Host.Events.clear();
	Press(2), Press(2), Press(2);
	CHECK(!strcmp(Player.GetFileName(), "Doom.mid")); // výběr zůstal i po novém prohledání
	Press(3);
	Run(600);
	CHECK(Host.Count(0x643C90) == 1 && Host.Count(0x6E2499) == 0 && Host.Count(0x0005C0) == 0 && Host.Count(0x214AB0) == 0);

	// Zdržení Update (načítání banky) nesmí poslat zameškané události najednou
	nNow += 60000000;
	Run(1);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Playing && Player.GetPositionSeconds() == 0);
	Host.pCurrent = &SoundFont;

	// Poškozené a zvláštní soubory
	const auto Select = [&](const char* pFolder, const char* pFile)
	{
		for (unsigned i = 0; i < 10 && strcmp(Player.GetFolderName(), pFolder); ++i)
			Player.StepFolder(1);
		for (unsigned i = 0; i < 10 && strcmp(Player.GetFileName(), pFile); ++i)
			Player.StepFile(1);
		CHECK(!strcmp(Player.GetFileName(), pFile));
	};
	Select("ambient", "bad.mid");
	CHECK(!Player.Play() && !strcmp(Player.GetError(), "Not a MIDI file") && Player.GetState() == CMIDIPlayer::TState::Stopped);
	Run(20);
	LCD.Dump("vadný soubor");
	Select("ambient", "format2.mid");
	CHECK(!Player.Play() && Player.GetError());
	Select("ambient", "cut.mid");
	CHECK(Player.Play());
	Run(20000);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Stopped);
	Select("ambient", "garbage.mid");
	CHECK(Player.Play());
	Run(20);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Stopped);
	Select("ambient", "rmid.rmi");
	Host.Events.clear();
	CHECK(Player.Play());
	const u64 nSMPTE = nNow;
	Run(1100);
	CHECK(Host.TimeOf(0x013C90) == nSMPTE + 1000000); // 1000 tiků = 1 s
	CHECK(Host.Count(0x5F0) == 1);                    // SysEx složený z F0 a F7

	// Každý prefix souboru musí skončit bez chyby (sanitizer)
	for (size_t n = 0; n < Song.size(); ++n)
	{
		WriteFile("midi/ambient/cut.mid", Song.substr(0, n));
		Select("ambient", "cut.mid");
		Player.Play();
		Run(1);
		Player.Pause();
		Player.Pause();
		CHECK(Player.GetState() == CMIDIPlayer::TState::Stopped);
	}

	printf("midiplayer_test: %s (%d)\n", Failures ? "FAILED" : "OK", Failures);
	return Failures ? 1 : 0;
}
