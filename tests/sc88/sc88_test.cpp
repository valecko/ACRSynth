//
// sc88_test.cpp
//
// ACRSynth: host test jádra enginu SC-88 (CSC88Core + port H8/510, XP, LSP a HLE
// sub-CPU z MAME) – bez Circle, v kontejneru mt32pi-build
// (tests/sc88/build_sc88_test.sh).
//
//   sc88_test --norom
//   sc88_test <rom dir> <out dir> [sc88|sc88pro]
//
// Kontroly bez ROM:
// - tabulka ROM: každý model má firmware a všechny vlnové čipy, CRC jsou
//   jedinečné (kromě sdíleného čipu), velikosti sedí
// - Start() odmítne chybějící vlny, špatnou velikost firmwaru; render bez ROM = ticho
// - stroj s firmwarem jen s čekací smyčkou: 5 s bez nelegální instrukce,
//   zátěž stroje bez práce firmwaru (CPU + XP naprázdno)
// - HLE sub-CPU: note on -> zpráva 02/00/3c/64 a IRQ2, přečtení IPCER0 IRQ
//   shodí, další zpráva po 20 µs; GS reset -> blok 60 v dual-port RAM,
//   semafor bit 0; dlouhý SysEx se dělí po 0x24 bajtech (kód e7)
// Kontroly s ROM (ze složky podle CRC32, jako obal na SD):
// - náběh firmwaru (obsluha sub-CPU), text LCD, žádná nelegální instrukce
// - ticho bez not, ladění A4 = 440 Hz (Goertzel), akord 16 not = 16+ hlasů XP
// - zátěž: CPU na 1 s výstupu 48 kHz bez not a se 16 notami
// - demo WAV <out dir>/sc88_demo.wav
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <string>
#include <vector>

#include "synth/sc88/sc88core.h"
#include "synth/sc88/sc88emu.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	constexpr double Pi = 3.14159265358979323846;

	int nFailures = 0;

	void Check(bool bCondition, const char* pFormat, ...) __attribute__((format(printf, 2, 3)));
	void Check(bool bCondition, const char* pFormat, ...)
	{
		char Text[256];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Text, sizeof(Text), pFormat, Args);
		va_end(Args);
		printf("  [%s] %s\n", bCondition ? "OK" : "FAIL", Text);
		if (!bCondition)
			++nFailures;
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (static_cast<uint32_t>(nData1) << 8) | (static_cast<uint32_t>(nData2) << 16);
	}

	void Render(CSC88Core& Core, std::vector<float>& Out, double nSeconds, double* pMicros = nullptr)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nBase = Out.size();
		Out.resize(nBase + nFrames * 2);
		const auto Start = std::chrono::steady_clock::now();
		for (size_t f = 0; f < nFrames; f += 256)
			Core.Render(&Out[nBase + f * 2], std::min<size_t>(256, nFrames - f));
		if (pMicros)
			*pMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
	}

	double Peak(const std::vector<float>& Buffer, size_t nFrom = 0)
	{
		double nPeak = 0.0;
		for (size_t i = nFrom * 2; i < Buffer.size(); ++i)
			nPeak = std::max(nPeak, static_cast<double>(std::fabs(Buffer[i])));
		return nPeak;
	}

	double Goertzel(const std::vector<float>& Buffer, size_t nFrom, double f)
	{
		const size_t nCount = Buffer.size() / 2 - nFrom;
		const double w = 2.0 * Pi * f / SampleRate, c = 2.0 * std::cos(w);
		double s1 = 0.0, s2 = 0.0;
		for (size_t n = 0; n < nCount; ++n)
		{
			const double nWin = 0.5 - 0.5 * std::cos(2.0 * Pi * n / (nCount - 1));
			const double s0 = (Buffer[(nFrom + n) * 2] + Buffer[(nFrom + n) * 2 + 1]) * nWin + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	double GoertzelPeak(const std::vector<float>& Buffer, size_t nFrom, double f0, double nSpan)
	{
		double nBest = f0, nBestPower = -1.0;
		for (double f = f0 - nSpan; f <= f0 + nSpan; f += 0.05)
		{
			const double nPower = Goertzel(Buffer, nFrom, f);
			if (nPower > nBestPower)
			{
				nBestPower = nPower;
				nBest = f;
			}
		}
		return nBest;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		auto Put32 = [&](uint32_t v) { fwrite(&v, 4, 1, pFile); };
		auto Put16 = [&](uint16_t v) { fwrite(&v, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		Put32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		Put32(16);
		Put16(1);
		Put16(2);
		Put32(SampleRate);
		Put32(SampleRate * 4);
		Put16(4);
		Put16(16);
		fwrite("data", 1, 4, pFile);
		Put32(nData);
		for (float s : Buffer)
		{
			const int n = static_cast<int>(std::max(-1.0f, std::min(1.0f, s)) * 32767.0f);
			Put16(static_cast<uint16_t>(static_cast<int16_t>(n)));
		}
		fclose(pFile);
	}

	std::vector<uint8_t> LoadFile(const std::string& Path)
	{
		std::vector<uint8_t> Data;
		FILE* pFile = fopen(Path.c_str(), "rb");
		if (!pFile)
			return Data;
		uint8_t Buffer[65536];
		size_t n;
		while ((n = fread(Buffer, 1, sizeof(Buffer), pFile)) > 0)
			Data.insert(Data.end(), Buffer, Buffer + n);
		fclose(pFile);
		return Data;
	}

	// Firmware, které jen čeká ve smyčce: vektor resetu (maximální režim: CP, PC)
	// = stránka 0, adresa 0x0100, tam BRA -2
	std::vector<uint8_t> IdleFirmware(size_t nSize)
	{
		std::vector<uint8_t> Fw(nSize, 0);
		Fw[2] = 0x01;
		Fw[0x100] = 0x20;
		Fw[0x101] = 0xFE;
		return Fw;
	}

	void TestRomTable()
	{
		printf("ROM table\n");
		size_t nCount = 0;
		const CSC88Core::TRomInfo* pTable = CSC88Core::GetRomTable(nCount);
		for (unsigned m = 0; m < CSC88Core::ModelCount; ++m)
		{
			const CSC88Core::TModel Model = static_cast<CSC88Core::TModel>(m);
			unsigned nFirmware = 0, nChips = 0;
			bool bSizes = true;
			for (size_t i = 0; i < nCount; ++i)
			{
				if (pTable[i].Model != Model)
					continue;
				if (pTable[i].nChip < 0)
				{
					++nFirmware;
					bSizes = bSizes && pTable[i].nSize == CSC88Core::GetProgramSize(Model);
				}
				else
				{
					nChips |= 1u << pTable[i].nChip;
					bSizes = bSizes && pTable[i].nSize == CSC88Core::GetWaveChipSize(Model);
				}
				Check(CSC88Core::FindRom(pTable[i].nCRC32, pTable[i].nSize) == &pTable[i], "%s found by CRC32 %08x",
				      pTable[i].pName, pTable[i].nCRC32);
			}
			const unsigned nAll = (1u << CSC88Core::GetWaveChipCount(Model)) - 1;
			Check(nFirmware > 0 && nChips == nAll && bSizes, "%s: %u firmware versions, wave chips %x/%x, sizes",
			      CSC88Core::GetModelName(Model), nFirmware, nChips, nAll);
		}
	}

	void TestNoRom()
	{
		printf("No ROM\n");
		CSC88Core Core(SampleRate);
		std::vector<uint8_t> Fw(CSC88Core::GetProgramSize(CSC88Core::TModel::SC88), 0);
		Check(!Core.Start(CSC88Core::TModel::SC88, nullptr, 0, false), "missing firmware rejected");
		Check(!Core.Start(CSC88Core::TModel::SC88, Fw.data(), Fw.size(), false), "missing wave ROM rejected");
		Check(Core.PrepareWave(CSC88Core::TModel::SC88) != nullptr, "wave buffer 8 MB");
		Check(!Core.Start(CSC88Core::TModel::SC88, Fw.data(), 0x10000, false), "64 kB firmware rejected (size)");
		Check(!Core.Start(CSC88Core::TModel::SC88Pro, Fw.data(), Fw.size(), false), "SC-88 buffers rejected for the Pro");
		Check(!Core.IsRunning(), "core not running");
		std::vector<float> Out;
		Render(Core, Out, 0.1);
		Check(Peak(Out) == 0.0, "render without ROM = silence");
	}

	// Firmware s čekací smyčkou: stroj běží naprázdno
	void TestIdleMachine()
	{
		printf("Machine with an idle loop firmware\n");
		for (unsigned m = 0; m < CSC88Core::ModelCount; ++m)
		{
			const CSC88Core::TModel Model = static_cast<CSC88Core::TModel>(m);
			CSC88Core Core(SampleRate);
			uint8_t* pWave = Core.PrepareWave(Model);
			if (!pWave)
			{
				Check(false, "wave buffer");
				continue;
			}
			memset(pWave, 0, CSC88Core::GetWaveChipSize(Model) * CSC88Core::GetWaveChipCount(Model));
			const std::vector<uint8_t> Fw = IdleFirmware(CSC88Core::GetProgramSize(Model));
			const bool bStarted = Core.Start(Model, Fw.data(), Fw.size(), false);
			Check(bStarted && !Core.HasCrashed() && !Core.IsHostReady() && Core.GetBootMillis() >= 4900,
			      "%s: runs %u ms without an illegal instruction, sub CPU not served", CSC88Core::GetModelName(Model),
			      Core.GetBootMillis());
			std::vector<float> Out;
			double nMicros = 0.0;
			Render(Core, Out, 1.0, &nMicros);
			printf("  %s machine (CPU idle loop + idle XP): %.1f ms per 1 s\n", CSC88Core::GetModelName(Model), nMicros / 1000.0);
		}
	}

	// HLE sub-CPU a paměť přímo na stroji (prázdný firmware)
	void TestSubCPU()
	{
		printf("Sub CPU HLE and memory map\n");
		const std::vector<uint8_t> Fw = IdleFirmware(0x80000);
		std::vector<uint8_t> Wave(0x800000, 0);
		SC88Emu::sc88_device* pDev = new SC88Emu::sc88_device(SC88Emu::sc88_device::MODEL_SC88, Fw.data(), Wave.data());
		SC88Emu::sc88_sub& Sub = pDev->sub();

		pDev->run_until(10000);
		for (uint8_t b : {0x90, 0x3C, 0x64})
			pDev->midi_in(b);
		pDev->run_until(pDev->total_cycles() + 3 * 3200 + 100);
		const uint8_t c0 = Sub.read(0xdc);
		Check(!Sub.int_state(), "reading IPCER0 clears IRQ2");
		const uint8_t c1 = Sub.read(0xdd), c2 = Sub.read(0xde), c3 = Sub.read(0xdf);
		Check(c0 == 0x02 && c1 == 0x00 && c2 == 0x3c && c3 == 0x64, "note on -> %02x %02x %02x %02x (02 00 3c 64)", c0, c1, c2, c3);

		// running status: druhá nota bez status bajtu, zpráva až po 20 µs od převzetí
		for (uint8_t b : {0x40, 0x50})
			pDev->midi_in(b);
		pDev->run_until(pDev->total_cycles() + 2 * 3200 + 300);
		Check(Sub.int_state(), "running status note -> IRQ2");
		const uint8_t d0 = Sub.read(0xdc), d2 = Sub.read(0xde);
		Check(d0 == 0x02 && d2 == 0x40, "running status note %02x key %02x", d0, d2);

		// GS reset: blok 0x60 (adresa 40 00 7f) v dual-port RAM, semafor bit 0
		const uint8_t GSReset[] = {0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7};
		for (uint8_t b : GSReset)
			pDev->midi_in(b);
		pDev->run_until(pDev->total_cycles() + sizeof(GSReset) * 3200 + 300);
		const uint8_t s = Sub.read(0xfd);
		const uint8_t g0 = Sub.read(0xdc), g1 = Sub.read(0xdd), g2 = Sub.read(0xde);
		Check(g0 == 0x60 && g1 == 0x80 && g2 == 9 && (s & 1), "GS reset -> code %02x flags %02x len %u sem %02x", g0, g1, g2, s);
		Check(Sub.read(0) == 0x41 && Sub.read(4) == 0x40 && Sub.read(8) == 0x41, "GS reset block in dual port RAM");

		// dlouhý SysEx (DT1 do user tone, 50 dat): dva bloky, druhý s kódem e7, až
		// po uvolnění semaforu
		std::vector<uint8_t> Long = {0xF0, 0x41, 0x10, 0x42, 0x12, 0x20, 0x00, 0x00};
		for (int i = 0; i < 50; ++i)
			Long.push_back(static_cast<uint8_t>(i));
		Long.push_back(0x00);
		Long.push_back(0xF7);
		Sub.write(0xfd, 0x00); // firmware uvolní blok GS resetu
		for (uint8_t b : Long)
			pDev->midi_in(b);
		pDev->run_until(pDev->total_cycles() + Long.size() * 3200 + 300);
		const uint8_t l0 = Sub.read(0xdc), l1 = Sub.read(0xdd), l2 = Sub.read(0xde);
		Check(l0 == 0x40 && l1 == 0xc0 && l2 == 0x24, "long SysEx block 1 -> %02x %02x %02x (40 c0 24)", l0, l1, l2);
		pDev->run_until(pDev->total_cycles() + 2000);
		Check(!Sub.int_state(), "block 2 waits for the semaphore");
		for (int i = 0; i < 0x24; ++i)
			Sub.read(i);
		Sub.write(0xfd, 0x00);
		pDev->run_until(pDev->total_cycles() + 2000);
		const uint8_t m0 = Sub.read(0xdc), m1 = Sub.read(0xdd), m2 = Sub.read(0xde);
		Check(m0 == 0xe7 && m1 == 0x80 && m2 == static_cast<uint8_t>(Long.size() - 2 - 0x24),
		      "long SysEx block 2 -> %02x %02x %02x", m0, m1, m2);

		Check(pDev->unmapped_accesses() == 0 && !pDev->illegal_hit(), "no unmapped access (%u, last %06x) or illegal instruction",
		      pDev->unmapped_accesses(), pDev->last_unmapped());
		delete pDev;
	}

	struct TRomSet
	{
		std::vector<uint8_t> Program;
		bool bSwap = false;
		const char* pVersion = "";
		const CSC88Core::TRomInfo* pProgramInfo = nullptr;
		std::vector<std::vector<uint8_t>> Chips;
	};

	// Soubory složky podle CRC32 (název nerozhoduje), jako obal enginu na SD
	bool FindRomSet(const std::string& Dir, CSC88Core::TModel Model, TRomSet& Set)
	{
		Set.Chips.assign(CSC88Core::GetWaveChipCount(Model), std::vector<uint8_t>());
		DIR* pDir = opendir(Dir.c_str());
		if (!pDir)
			return false;
		while (dirent* pEntry = readdir(pDir))
		{
			if (pEntry->d_name[0] == '.')
				continue;
			std::vector<uint8_t> Data = LoadFile(Dir + "/" + pEntry->d_name);
			const CSC88Core::TRomInfo* pInfo = CSC88Core::FindRom(CSC88Core::CRC32(Data.data(), Data.size()), Data.size());
			if (!pInfo || pInfo->Model != Model)
				continue;
			printf("  %s = %s\n", pEntry->d_name, pInfo->pName);
			if (pInfo->nChip < 0)
			{
				// jako engine: firmware, který je v tabulce dřív (nejnovější verze)
				if (!Set.pProgramInfo || pInfo < Set.pProgramInfo)
				{
					Set.pProgramInfo = pInfo;
					Set.Program.swap(Data);
					Set.bSwap = pInfo->bWordSwap;
					Set.pVersion = pInfo->pVersion;
				}
			}
			else
				Set.Chips[pInfo->nChip].swap(Data);
		}
		closedir(pDir);
		bool bOk = !Set.Program.empty();
		for (const auto& Chip : Set.Chips)
			bOk = bOk && !Chip.empty();
		return bOk;
	}

	bool TestWithRom(const std::string& RomDir, const std::string& OutDir, CSC88Core::TModel Model)
	{
		printf("ROM %s, %s\n", RomDir.c_str(), CSC88Core::GetModelName(Model));
		TRomSet Set;
		const bool bFound = FindRomSet(RomDir, Model, Set);
		Check(bFound, "complete %s set (firmware %s)", CSC88Core::GetModelName(Model), Set.pVersion);
		if (!bFound)
			return false;

		CSC88Core Core(SampleRate);
		uint8_t* pWave = Core.PrepareWave(Model);
		for (size_t c = 0; c < Set.Chips.size(); ++c)
			memcpy(pWave + c * CSC88Core::GetWaveChipSize(Model), Set.Chips[c].data(), Set.Chips[c].size());
		const auto BootStart = std::chrono::steady_clock::now();
		const bool bStarted = Core.Start(Model, Set.Program.data(), Set.Program.size(), Set.bSwap);
		const double nBootWall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - BootStart).count();
		Check(bStarted && Core.IsHostReady(), "firmware boot, sub CPU served: %u ms emulated, %.0f ms host", Core.GetBootMillis(),
		      nBootWall);
		if (!bStarted)
			return false;

		std::vector<float> Silence;
		Render(Core, Silence, 1.0);
		Check(Peak(Silence) < 1e-3, "silence without notes (peak %.6f)", Peak(Silence));
		printf("  LCD 1 '%s'\n  LCD 2 '%s'\n", Core.GetLCDLine(0), Core.GetLCDLine(1));
		Check(!Core.HasCrashed(), "no illegal instruction");
		printf("  unmapped accesses %u (last %06x)\n", Core.GetUnmappedAccesses(), Core.GetLastUnmappedAddress());

		std::vector<float> Demo;

		// ladění A4 (Square Lead, Flute)
		for (uint8_t nProgram : {80, 73})
		{
			Core.ShortMessage(Msg(0xC0, nProgram));
			Render(Core, Demo, 0.1);
			std::vector<float> Out;
			Core.ShortMessage(Msg(0x90, 69, 100));
			Render(Core, Out, 1.5);
			Core.ShortMessage(Msg(0x80, 69, 64));
			const double f = GoertzelPeak(Out, SampleRate / 2, 440.0, 10.0);
			char Name[32];
			Core.GetLCDInstrument(Name, sizeof(Name));
			Check(std::fabs(f - 440.0) < 1.5 && Peak(Out) > 0.01, "A4 program %u (LCD '%s') = %.2f Hz (peak %.3f)",
			      nProgram + 1, Name, f, Peak(Out));
			Demo.insert(Demo.end(), Out.begin(), Out.end());
			Render(Core, Demo, 0.5);
		}

		// zátěž bez not
		std::vector<float> Idle;
		double nIdle = 0.0;
		Render(Core, Idle, 1.0, &nIdle);

		// akord 16 not (piano)
		Core.ShortMessage(Msg(0xC0, 0));
		Render(Core, Demo, 0.1);
		for (int n = 0; n < 16; ++n)
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + n * 2), 90));
		std::vector<float> Chord;
		double nBusy = 0.0;
		Render(Core, Chord, 1.0, &nBusy);
		const unsigned nVoices = Core.GetActiveVoices();
		Check(nVoices >= 16, "16 note chord: %u XP voices running", nVoices);
		for (int n = 0; n < 16; ++n)
			Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(48 + n * 2), 64));
		Demo.insert(Demo.end(), Chord.begin(), Chord.end());
		Render(Core, Demo, 1.5);
		printf("  load at 48 kHz: %.1f ms per 1 s idle, %.1f ms with 16 notes; peak %.3f\n", nIdle / 1000.0, nBusy / 1000.0,
		       Peak(Chord));

		// bicí na kanálu 10
		for (uint8_t nNote : {36, 38, 42, 46, 49})
		{
			Core.ShortMessage(Msg(0x99, nNote, 110));
			Render(Core, Demo, 0.3);
		}
		Render(Core, Demo, 1.0);

		WriteWav(OutDir + "/sc88_demo.wav", Demo);
		printf("  demo %s/sc88_demo.wav, dropped messages %u\n", OutDir.c_str(), Core.GetDroppedMessages());
		return true;
	}
}

int main(int argc, char** argv)
{
	TestRomTable();
	TestNoRom();
	TestSubCPU();
	TestIdleMachine();

	if (argc >= 3 && strcmp(argv[1], "--norom") != 0)
	{
		const bool bPro = argc >= 4 && strcmp(argv[3], "sc88pro") == 0;
		TestWithRom(argv[1], argv[2], bPro ? CSC88Core::TModel::SC88Pro : CSC88Core::TModel::SC88);
	}

	printf(nFailures ? "FAILED (%d)\n" : "ALL OK\n", nFailures);
	return nFailures ? 1 : 0;
}
