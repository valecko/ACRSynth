// player_core_test.cpp – host test jádra ACRMidiPlayeru (fáze 1, bez okna):
//  1) CMIDIPlayer: posun v čase (Seek) vpřed i zpět, smyčka, Stop / Resume,
//     PlayData a PlayFile, délka skladby – umělý čas, záznam poslaných zpráv;
//  2) CPlayerCore: testovací skladba (tests/midiplayer/testsong.h) do WAV přes OPL3
//     a SNES (nepotřebují data), včetně posunu a výměny enginu za hraní;
//  3) všech 16 enginů: inicializace (bez ROM důvod), zátěž renderu při hraní
//     skladby, špička výstupu, druhé vytvoření a zrušení enginu. Zátěž = čas CPU
//     procesu (std::clock, všechna vlákna) na sekundu zvuku, nezávisle na vytížení
//     stroje; vedle ní čas na hodinách a nejdelší blok 20 ms.
// Použití: player_core_test <kořen s daty enginů> [<složka pro WAV>] [--load-seconds=N]
#include <chrono>
#include <cmath>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <fatfs/ff.h>

#include "playercore.h"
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

// ---------------------------------------------------------------------------
// 1) CMIDIPlayer s umělým časem
// ---------------------------------------------------------------------------

struct TEvent
{
	unsigned nTime; // µs umělého času
	u32 nMessage;   // SysEx = 0xF0 | délka << 8
};

class CRecorder : public CMIDIPlayer::IHost
{
public:
	virtual void PlayerShortMessage(u32 nMessage) override { Events.push_back({nNow, nMessage}); }
	virtual void PlayerSysExMessage(const u8*, size_t nSize) override { Events.push_back({nNow, 0xF0 | static_cast<u32>(nSize) << 8}); }
	int Count(u32 nMessage, u32 nMask = 0xFFFFFF) const
	{
		int n = 0;
		for (const TEvent& Event : Events)
			n += (Event.nMessage & nMask) == nMessage;
		return n;
	}
	// Čas prvního výskytu, -1 = nebyl
	long long TimeOf(u32 nMessage) const
	{
		for (const TEvent& Event : Events)
			if (Event.nMessage == nMessage)
				return Event.nTime;
		return -1;
	}
	std::vector<TEvent> Events;
	unsigned nNow = 0;
};

class CNullSynth : public CSynthBase
{
public:
	CNullSynth() : CSynthBase(48000) {}
	virtual bool Initialize() override { return true; }
	virtual void HandleMIDISysExMessage(const u8*, size_t) override {}
	virtual bool IsActive() override { return false; }
	virtual void SetMasterVolume(u8) override {}
	virtual size_t Render(s16*, size_t nFrames) override { return nFrames; }
	virtual size_t Render(float*, size_t nFrames) override { return nFrames; }
	virtual void ReportStatus() const override {}
	virtual void UpdateLCD(CLCD&, unsigned int) override {}
};

static void TestPlayer(const std::string& Root)
{
	const testsong::TBytes Song = testsong::Build();
	const u8* const pSong = reinterpret_cast<const u8*>(Song.data());

	CRecorder Host;
	CNullSynth Synth;
	CMIDIPlayer Player;
	Player.SetHost(&Host);
	const auto Run = [&](unsigned nMillis)
	{
		for (unsigned i = 0; i < nMillis; ++i)
		{
			Host.nNow += 1000;
			Player.Update(Host.nNow, &Synth, false);
		}
	};
	Run(10);

	// Zprávy skladby: klavír nota 60 (první takt, 0,5 s), flétna nota 81 (třetí takt, 4,5 s)
	const u32 PianoOn = 0x5A3C90, FluteOn3 = 0x5F5193, FluteProgram = 0x0049C3, FluteVolume = 0x5A07B3, FlutePan = 0x5A0AB3;

	// PlayData: hraje hned, délka 16 s, GM System On a programy
	CHECK(!Player.IsLoaded());
	CHECK(!Player.PlayData(pSong, 0, "empty") && !strcmp(Player.GetError(), "Not a MIDI file"));
	CHECK(!Player.PlayData(reinterpret_cast<const u8*>("not a MIDI file, really not"), 27, "bad") && !Player.IsLoaded());
	CHECK(Player.PlayData(pSong, Song.size(), "song.mid"));
	CHECK(Player.IsLoaded() && Player.GetState() == CMIDIPlayer::TState::Playing && !Player.IsSelectedLoaded());
	CHECK(Player.GetLengthMicros() == testsong::LengthMicros && Player.GetLengthSeconds() == 16);
	CHECK(!strcmp(Player.GetPlayingName(), "song.mid"));
	const unsigned nStart = Host.nNow;
	Run(1000);
	CHECK(Host.Count(0x6F0) == 1 && Host.Count(FluteProgram) == 1);
	CHECK(Host.TimeOf(PianoOn) == nStart + 500000);
	CHECK(Player.GetPositionMicros() == 1000000);

	// Posun vpřed na 4,25 s: znějící noty se pustí, přeskočené noty se nehrají,
	// programy a ovladače dostane engine znovu, další nota přijde ve správný čas
	Host.Events.clear();
	Player.Seek(4250000);
	CHECK(Player.GetPositionMicros() == 4250000 && Player.GetPositionSeconds() == 4);
	CHECK(Host.Count(0x003C80, 0x00FFFF) == 1);      // note off znějící noty 60 kanálu 1
	CHECK(Host.Count(0x90, 0xF0) == 0);              // žádné note on
	const unsigned nSeek = Host.nNow;
	Run(300);
	CHECK(Host.Count(FluteProgram) == 1 && Host.Count(FluteVolume) == 1 && Host.Count(FlutePan) == 1);
	CHECK(Host.TimeOf(FluteProgram) == nSeek + 1000); // první Update po posunu
	CHECK(Host.TimeOf(FluteOn3) == nSeek + 250000);
	CHECK(Host.Count(0x6F0) == 0);                    // GM System On už engine dostal

	// Posun zpět na 0,25 s: stav kanálů od začátku, první nota za 0,25 s
	Host.Events.clear();
	Player.Seek(250000);
	const unsigned nBack = Host.nNow;
	Run(300);
	CHECK(Player.GetPositionMicros() == 550000);
	CHECK(Host.TimeOf(PianoOn) == nBack + 250000);
	CHECK(Host.Count(FluteProgram) == 1 && Host.Count(0x6F0) == 0);
	CHECK(Host.Count(0x0079B3) == 1); // reset ovladačů před novým stavem

	// Posun vpřed přes SysEx: zpráva se pošle (posun z 0 na 1 s)
	Player.Stop();
	CHECK(Player.GetState() == CMIDIPlayer::TState::Stopped && Player.GetPositionMicros() == 0 && Player.IsLoaded());
	Host.Events.clear();
	Player.Seek(1000000);
	CHECK(Host.Count(0x6F0) == 1);
	const size_t nStopped = Host.Events.size();
	Run(100);
	CHECK(Host.Events.size() == nStopped && Host.Count(0x90, 0xF0) == 0); // zastavený přehrávač nic neposílá
	Player.Resume();
	CHECK(Player.GetState() == CMIDIPlayer::TState::Playing);
	Run(100);
	CHECK(Host.Count(FluteProgram) == 1 && Player.GetPositionMicros() == 1100000);

	// Posun za konec = konec skladby; pauza a posun v pauze
	Player.Pause();
	CHECK(Player.GetState() == CMIDIPlayer::TState::Paused);
	Player.Seek(6500000);
	Run(500);
	CHECK(Player.GetPositionMicros() == 6500000);
	Host.Events.clear();
	Player.Resume();
	const unsigned nResume = Host.nNow;
	Run(100);
	CHECK(Host.Count(FluteProgram) == 1);
	CHECK(Host.TimeOf(0x5A3790) == nResume + 1000); // klavír, akord G čtvrtého taktu v 6,5 s

	// Smyčka: po konci znovu od začátku, bez smyčky stop
	Player.SetLoop(true);
	Player.Seek(15900000);
	Host.Events.clear();
	const unsigned nLoop = Host.nNow;
	Run(700);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Playing && Player.GetLoopCount() == 1);
	CHECK(Host.TimeOf(PianoOn) == nLoop + 100000 + 500000); // konec v 16 s = nový začátek
	CHECK(Host.Count(0x6F0) == 1);
	Player.SetLoop(false);
	Player.Seek(1000000000);
	CHECK(Player.GetPositionMicros() == testsong::LengthMicros);
	Run(10);
	CHECK(Player.GetState() == CMIDIPlayer::TState::Stopped && Player.GetPositionMicros() == 0);

	// PlayFile: cesta FatFs mimo seznam složek
	{
		char Path[1024];
		FILE* const pFile = fopen(ACR_MapPath("SD:player_core_test.mid", Path, sizeof(Path)), "wb");
		CHECK(pFile != nullptr);
		if (pFile)
		{
			fwrite(Song.data(), 1, Song.size(), pFile);
			fclose(pFile);
			CHECK(Player.PlayFile("SD:player_core_test.mid"));
			CHECK(Player.GetState() == CMIDIPlayer::TState::Playing && Player.GetLengthSeconds() == 16);
			CHECK(!strcmp(Player.GetPlayingName(), "player_core_test.mid") && !Player.IsSelectedLoaded());
			remove(Path);
		}
		CHECK(!Player.PlayFile("SD:does/not/exist.mid") && !strcmp(Player.GetError(), "Can't open file"));
	}

	// Každý prefix souboru: posun nesmí číst mimo data
	for (size_t n = 0; n < Song.size(); n += 7)
		if (Player.PlayData(pSong, n, "cut"))
		{
			Player.Seek(Player.GetLengthMicros() / 2);
			Run(2);
			Player.Seek(0);
			Player.Seek(1000000000);
			Run(2);
		}
	(void)Root;
}

// ---------------------------------------------------------------------------
// 2) a 3) CPlayerCore a enginy
// ---------------------------------------------------------------------------

static void WriteWAV(const std::string& Path, const std::vector<s16>& Samples, unsigned nRate)
{
	FILE* const pFile = fopen(Path.c_str(), "wb");
	if (!pFile)
	{
		printf("FAIL: cannot write %s\n", Path.c_str());
		++Failures;
		return;
	}
	const u32 nBytes = static_cast<u32>(Samples.size() * sizeof(s16));
	const u32 Header[] = {0x46464952, 36 + nBytes, 0x45564157, 0x20746D66, 16, 0x00020001, nRate, nRate * 4, 0x00100004, 0x61746164, nBytes};
	fwrite(Header, 1, sizeof(Header), pFile);
	fwrite(Samples.data(), 1, nBytes, pFile);
	fclose(pFile);
}

struct TStats
{
	double nRenderSeconds = 0, nMaxBlockSeconds = 0, nCPUSeconds = 0;
	int nPeak = 0;
	double nSumSquares = 0;
	size_t nFrames = 0;
};

// Render po blocích 20 ms jako aplikace (50 snímků za sekundu)
static void Render(CPlayerCore& Core, double nSeconds, std::vector<s16>* pOut, TStats* pStats)
{
	const unsigned nRate = Core.GetSampleRate();
	const size_t nBlock = nRate / 50;
	std::vector<s16> Buffer(nBlock * 2);
	for (size_t nDone = 0; nDone < static_cast<size_t>(nSeconds * nRate); nDone += nBlock)
	{
		const auto Start = std::chrono::steady_clock::now();
		const clock_t nCPUStart = clock();
		Core.Render(Buffer.data(), nBlock);
		const double nElapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
		if (pStats)
		{
			pStats->nCPUSeconds += static_cast<double>(clock() - nCPUStart) / CLOCKS_PER_SEC;
			pStats->nRenderSeconds += nElapsed;
			if (nElapsed > pStats->nMaxBlockSeconds)
				pStats->nMaxBlockSeconds = nElapsed;
			pStats->nFrames += nBlock;
			for (s16 nSample : Buffer)
			{
				if (abs(nSample) > pStats->nPeak)
					pStats->nPeak = abs(nSample);
				pStats->nSumSquares += static_cast<double>(nSample) * nSample;
			}
		}
		if (pOut)
			pOut->insert(pOut->end(), Buffer.begin(), Buffer.end());
	}
}

static unsigned FindEngine(const char* pName)
{
	for (unsigned i = 0; i < CEngineHost::GetCount(); ++i)
		if (!strcmp(CEngineHost::GetName(i), pName))
			return i;
	printf("FAIL: engine %s not in the list\n", pName);
	++Failures;
	return 0;
}

static void TestCore(const std::string& OutDir, double nLoadSeconds)
{
	const testsong::TBytes Song = testsong::Build();
	const u8* const pSong = reinterpret_cast<const u8*>(Song.data());

	CPlayerCore Core;
	Core.Initialize();
	const unsigned nRate = Core.GetSampleRate();
	CMIDIPlayer& Player = Core.GetPlayer();
	CHECK(CEngineHost::GetCount() == 16);
	CHECK(Core.GetEngines().GetSynth() == nullptr && Core.GetEngines().GetError() != nullptr);

	// Bez enginu: skladba běží, výstup je ticho
	{
		CHECK(Core.Play(pSong, Song.size(), "song.mid"));
		TStats Stats;
		Render(Core, 1.0, nullptr, &Stats);
		CHECK(Stats.nPeak == 0 && Player.GetPositionMicros() == 1000000);
		CHECK(Core.GetProgram(3) == testsong::FluteProgram && Core.GetProgram(5) == -1 && Core.GetNote(0) == 72);
	}

	// OPL3 a SNES do WAV: celá skladba, pak posun zpět a výměna enginu za hraní
	for (const char* pName : {"OPL3", "SNES"})
	{
		CHECK(Core.SelectEngine(FindEngine(pName)));
		CHECK(Core.GetEngines().GetSynth() != nullptr && Core.GetEngines().GetError() == nullptr);
		CHECK(Core.Play(pSong, Song.size(), "song.mid"));
		std::vector<s16> Samples;
		TStats Stats, Tail;
		Render(Core, 16.5, &Samples, &Stats);
		CHECK(Player.GetState() == CMIDIPlayer::TState::Stopped);
		Render(Core, 3.0, &Samples, nullptr); // dozvuk
		Render(Core, 0.5, &Samples, &Tail);
		const double nRMS = sqrt(Stats.nSumSquares / (Stats.nFrames * 2));
		printf("%-10s WAV: peak %5d, RMS %6.0f, tail peak %d, %u Hz\n", pName, Stats.nPeak, nRMS, Tail.nPeak, nRate);
		CHECK(Stats.nPeak > 2000 && nRMS > 200); // hraje
		CHECK(Tail.nPeak < 200);                 // po konci ticho (žádná visící nota)

		// Posun doprostřed a smyčka přes konec: po posunu zase hraje
		Player.Resume();
		Player.SetLoop(true);
		Player.Seek(15000000);
		TStats Looped;
		Render(Core, 3.0, &Samples, &Looped);
		CHECK(Player.GetLoopCount() == 1 && Player.GetState() == CMIDIPlayer::TState::Playing && Looped.nPeak > 2000);
		// Konec se pozná na hranici kousku renderu (128 vzorků): začátek smyčky až o 2,7 ms později
		CHECK(Player.GetPositionMicros() > 1997000 && Player.GetPositionMicros() <= 2000000);
		Player.SetLoop(false);
		Player.Stop();
		Render(Core, 1.0, &Samples, nullptr);
		if (!OutDir.empty())
			WriteWAV(OutDir + "/player_" + pName + ".wav", Samples, nRate);
	}

	// Výměna enginu za hraní: nový engine dostane programy (hraje dál)
	{
		CHECK(Core.SelectEngine(FindEngine("OPL3")));
		CHECK(Core.Play(pSong, Song.size(), "song.mid"));
		Render(Core, 3.0, nullptr, nullptr);
		CHECK(Core.SelectEngine(FindEngine("SNES")));
		TStats Stats;
		Render(Core, 3.0, nullptr, &Stats);
		CHECK(Player.GetState() == CMIDIPlayer::TState::Playing && Player.GetPositionMicros() == 6000000 && Stats.nPeak > 2000);
		// Banka (varianta) za hraní: OPL3 má banky v sdcard/opl3, bez nich aspoň vestavěnou
		CHECK(Core.SelectEngine(FindEngine("OPL3")));
		const size_t nVariants = Core.GetEngines().GetSynth()->GetVariantCount();
		const bool bStepped = Core.StepVariant(1);
		CHECK(bStepped == (nVariants > 1));
		Render(Core, 1.0, nullptr, &Stats);
		CHECK(Stats.nPeak > 2000);
	}

	// Všechny enginy: inicializace, zátěž renderu při hraní skladby (smyčka)
	printf("\n%-11s %-8s %7s %7s %7s %7s  %s\n", "engine", "state", "CPU %", "wall %", "max %", "peak", "variant / reason");
	Player.SetLoop(true);
	for (unsigned nPass = 0; nPass < 2; ++nPass)
		for (unsigned i = 0; i < CEngineHost::GetCount(); ++i)
		{
			const auto Start = std::chrono::steady_clock::now();
			const bool bOK = Core.SelectEngine(i);
			const double nInit = std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
			const CEngineHost& Engines = Core.GetEngines();
			CHECK(bOK == (Engines.GetSynth() != nullptr) && bOK == (Engines.GetError() == nullptr));
			// Druhý průchod jen ověřuje, že engine jde vytvořit znovu po zrušení
			if (nPass == 1)
			{
				Render(Core, 0.2, nullptr, nullptr);
				continue;
			}
			if (!bOK)
			{
				CHECK(Engines.GetNeed() != nullptr);
				printf("%-11s %-8s %7s %7s %7s %7s  %s (%s)\n", Engines.GetName(), "missing", "-", "-", "-", "-", Engines.GetError(), Engines.GetNeed());
				continue;
			}
			CHECK(Core.Play(pSong, Song.size(), "song.mid"));
			TStats Stats;
			Render(Core, nLoadSeconds, nullptr, &Stats);
			char Variant[64] = "-";
			if (Engines.GetSynth()->GetVariantCount())
				Engines.GetSynth()->GetVariantName(Variant, sizeof(Variant));
			const char* pNeed = nullptr;
			const char* const pNote = Engines.GetSynth()->GetOptionalRomNote(pNeed);
			const double nAudio = static_cast<double>(Stats.nFrames) / nRate;
			printf("%-11s %-8s %7.1f %7.1f %7.0f %7d  %s (%u variants, init %.1f s)%s%s\n", Engines.GetName(), "ok", 100.0 * Stats.nCPUSeconds / nAudio,
			       100.0 * Stats.nRenderSeconds / nAudio, 100.0 * Stats.nMaxBlockSeconds / 0.02, Stats.nPeak, Variant,
			       static_cast<unsigned>(Engines.GetSynth()->GetVariantCount()), nInit,
			       pNote ? ", note: " : "", pNote ? pNote : "");
			if (Stats.nPeak <= 500)
				printf("            WARNING: %s is silent with the test song\n", Engines.GetName());
		}
	CHECK(Core.SelectEngine(FindEngine("OPL3"))); // po projití všech enginů jde vybrat první funkční
}

int main(int argc, char* argv[])
{
	std::string Root = ".", OutDir;
	double nLoadSeconds = 16.0;
	int nPositional = 0;
	for (int i = 1; i < argc; ++i)
	{
		if (!strncmp(argv[i], "--load-seconds=", 15))
			nLoadSeconds = atof(argv[i] + 15);
		else if (nPositional++ == 0)
			Root = argv[i];
		else
			OutDir = argv[i];
	}
	ACR_SetRootDirectory(Root.c_str());
	ACR_SetLogName("player_core_test.log");

	TestPlayer(Root);
	printf("player test: %s\n", Failures ? "FAILED" : "OK");
	TestCore(OutDir, nLoadSeconds);

	printf("player_core_test: %s (%d)\n", Failures ? "FAILED" : "OK", Failures);
	return Failures ? 1 : 0;
}
