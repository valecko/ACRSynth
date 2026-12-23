//
// pico_rd_test.cpp – host test enginu Pico se skutečným nástrojem RD (PicoFaceRD, MKS-20 / MK-80)
//
// Bez argumentu: ROM chybí – nástroj v Pico zůstane jako nedostupný, paměť se uvolní.
// S argumenty <složka ROM> [<složka reference> [<složka WAV>]]: syntetická sada z
// tests/pico/make_rd_fake_roms.py. CRDPicoData (převod v C++) se porovná bajt po
// bajtu s originálními skripty tools/rd_extract (balíčky pack_p*.rdp, banky
// a tabulky v rd_rom.blob); pak Pico s RD, presety, kmitočty, limit hlasů, MIDI,
// pedál, jen MK-80, úrovně a zátěž (s náhodnými daty jen orientačně).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include <circle/logger.h>
#include <circle/timer.h>
#include <fatfs/ff.h>

#include "config.h"
#include "lcd/ui.h"
#include "synth/picosynth.h"
#include "synth/rdpicosynth.h"

static int g_nErrors = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++g_nErrors; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// --- Počítadlo živé paměti (hlavička 16 B s velikostí) -----------------------
static long long g_nLiveBytes = 0;

void* operator new(size_t nSize)
{
	void* p = malloc(nSize + 16);
	if (!p)
		throw std::bad_alloc();
	*static_cast<size_t*>(p) = nSize;
	g_nLiveBytes += nSize;
	return static_cast<char*>(p) + 16;
}
void* operator new[](size_t nSize) { return operator new(nSize); }
void* operator new(size_t nSize, const std::nothrow_t&) noexcept
{
	try { return operator new(nSize); } catch (...) { return nullptr; }
}
void* operator new[](size_t nSize, const std::nothrow_t&) noexcept { return operator new(nSize, std::nothrow); }
void operator delete(void* p) noexcept
{
	if (!p)
		return;
	char* pBase = static_cast<char*>(p) - 16;
	g_nLiveBytes -= *reinterpret_cast<size_t*>(pBase);
	free(pBase);
}
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete(void* p, size_t) noexcept { operator delete(p); }
void operator delete[](void* p, size_t) noexcept { operator delete(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { operator delete(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { operator delete(p); }

// --- Náhrady za Circle, FatFs, UI a CConfig ----------------------------------
CLogger* CLogger::Get() { static CLogger Logger; return &Logger; }
void CLogger::Write(const char* pSource, TLogSeverity Severity, const char* pMessage, ...)
{
	(void)Severity;
	va_list Args;
	va_start(Args, pMessage);
	printf("  [%s] ", pSource);
	vprintf(pMessage, Args);
	printf("\n");
	va_end(Args);
}
unsigned CTimer::GetClockTicks() { return 0; }
void CUserInterface::ShowSystemMessage(const char* pMessage, bool bSpinner) { (void)pMessage, (void)bSpinner; }

// SD karta = složka ROM z příkazové řádky ("SD:mks20/x" -> <složka>/x);
// g_bHideMKS20 skryje soubory MKS-20 (zkouška jen s MK-80)
static char g_RomDir[256] = "";
static bool g_bHideMKS20 = false;

FRESULT f_open(FIL* fp, const char* path, BYTE)
{
	const char* pPrefix = "SD:mks20/";
	if (!g_RomDir[0] || strncmp(path, pPrefix, strlen(pPrefix)))
		return FR_NO_FILE;
	if (g_bHideMKS20 && !strncmp(path + strlen(pPrefix), "mks20_", 6))
		return FR_NO_FILE;
	char Host[512];
	snprintf(Host, sizeof(Host), "%s/%s", g_RomDir, path + strlen(pPrefix));
	fp->pFile = fopen(Host, "rb");
	if (!fp->pFile)
		return FR_NO_FILE;
	fseek(fp->pFile, 0, SEEK_END);
	fp->nSize = static_cast<FSIZE_t>(ftell(fp->pFile));
	fseek(fp->pFile, 0, SEEK_SET);
	return FR_OK;
}
FRESULT f_close(FIL* fp) { fclose(fp->pFile); return FR_OK; }
FRESULT f_read(FIL* fp, void* buff, UINT btr, UINT* br)
{
	*br = static_cast<UINT>(fread(buff, 1, btr, fp->pFile));
	return FR_OK;
}

// CString jen pro řetězce CConfig (kopie přes malloc, mimo počítadlo paměti)
CString::CString() : m_pBuffer(strdup("")) {}
CString::CString(const char* pString) : m_pBuffer(strdup(pString)) {}
CString::CString(const CString& String) : m_pBuffer(strdup(String.m_pBuffer)) {}
CString::~CString() { free(m_pBuffer); }
CString& CString::operator=(const char* pString)
{
	char* pNew = strdup(pString);
	free(m_pBuffer);
	m_pBuffer = pNew;
	return *this;
}
CString::operator const char*() const { return m_pBuffer; }

CConfig* CConfig::s_pThis = nullptr;
CConfig::CConfig()
{
	#define CFG(_1, _2, MEMBER_NAME, DEFAULT, _3...) MEMBER_NAME = DEFAULT;
	#include "config.def"
	s_pThis = this;
}

namespace
{
	int g_nFakeAlive = 0;

	class CFakeInstrument : public CSynthBase
	{
	public:
		CFakeInstrument(unsigned nSampleRate) : CSynthBase(nSampleRate) { ++g_nFakeAlive; }
		virtual ~CFakeInstrument() override { --g_nFakeAlive; }
		virtual bool Initialize() override { return true; }
		virtual void HandleMIDIShortMessage(u32) override {}
		virtual void HandleMIDISysExMessage(const u8*, size_t) override {}
		virtual bool IsActive() override { return false; }
		virtual void SetMasterVolume(u8) override {}
		virtual size_t Render(s16* pOut, size_t nFrames) override { memset(pOut, 0, nFrames * 4); return nFrames; }
		virtual size_t Render(float* pOut, size_t nFrames) override { memset(pOut, 0, nFrames * 8); return nFrames; }
		virtual void ReportStatus() const override {}
		virtual void UpdateLCD(CLCD&, unsigned int) override {}
		virtual size_t GetVariantCount() const override { return 1; }
		virtual size_t GetVariantIndex() const override { return 0; }
		virtual void GetVariantName(char* pBuffer, size_t nSize) const override { snprintf(pBuffer, nSize, "Fake"); }
		virtual bool SetVariant(size_t nIndex) override { return nIndex == 0; }
		virtual size_t GetPresetCount() const override { return 1; }
		virtual size_t GetPresetIndex() const override { return 0; }
		virtual void GetPresetName(char* pBuffer, size_t nSize) const override { snprintf(pBuffer, nSize, "Fake preset"); }
		virtual bool SetPreset(size_t nIndex) override { return nIndex == 0; }
	};

	template <class T> CSynthBase* Create(unsigned nSampleRate) { return new (std::nothrow) T(nSampleRate); }

	const TPicoInstrumentInfo Instruments[] = {
		{"Fake", "fake", nullptr, Create<CFakeInstrument>},
		{"RD", "rd", "MKS-20 ROMs -> mks20/", Create<CRDPicoSynth>},
	};

	constexpr unsigned SampleRate = 48000;

	u32 Msg(u8 nStatus, u8 nData1, u8 nData2 = 0) { return nStatus | (nData1 << 8) | (nData2 << 16); }

	// Render do vektoru (prokládané stereo); vrací špičku, hlídá NaN
	float Render(CSynthBase& Synth, size_t nFrames, std::vector<float>* pOut = nullptr, bool* pNaN = nullptr)
	{
		float Buffer[256 * 2];
		float nPeak = 0.0f;
		for (size_t nDone = 0; nDone < nFrames; nDone += 256)
		{
			Synth.Render(Buffer, 256);
			for (float n : Buffer)
			{
				if (std::isnan(n) && pNaN)
					*pNaN = true;
				nPeak = std::fmax(nPeak, std::fabs(n));
			}
			if (pOut)
				pOut->insert(pOut->end(), Buffer, Buffer + 512);
		}
		return nPeak;
	}

	// Kmitočet podle průchodů nulou (levý kanál)
	float ZeroCrossHz(const std::vector<float>& Data)
	{
		int nFirst = -1, nLast = -1, nCount = 0;
		for (size_t i = 2; i < Data.size(); i += 2)
			if (Data[i - 2] < 0.0f && Data[i] >= 0.0f)
			{
				if (nFirst < 0)
					nFirst = static_cast<int>(i / 2);
				nLast = static_cast<int>(i / 2);
				++nCount;
			}
		return nCount > 1 ? (nCount - 1) * static_cast<float>(SampleRate) / (nLast - nFirst) : 0.0f;
	}

	// Energie vysokých kmitočtů: střední absolutní první diference (levý kanál)
	float HighEnergy(const std::vector<float>& Data)
	{
		double nDiff = 0.0;
		for (size_t i = 2; i < Data.size(); i += 2)
			nDiff += std::fabs(Data[i] - Data[i - 2]);
		return static_cast<float>(nDiff / (Data.size() / 2));
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Data)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
		{
			printf("cannot write %s\n", Path.c_str());
			return;
		}
		const unsigned nBytes = static_cast<unsigned>(Data.size() * 2);
		auto U32 = [f](unsigned n) { fwrite(&n, 4, 1, f); };
		auto U16 = [f](unsigned short n) { fwrite(&n, 2, 1, f); };
		fwrite("RIFF", 1, 4, f); U32(36 + nBytes); fwrite("WAVEfmt ", 1, 8, f);
		U32(16); U16(1); U16(2); U32(SampleRate); U32(SampleRate * 4); U16(4); U16(16);
		fwrite("data", 1, 4, f); U32(nBytes);
		for (float n : Data)
		{
			const short s = static_cast<short>(std::max(-1.0f, std::min(1.0f, n)) * 32767.0f);
			fwrite(&s, 2, 1, f);
		}
		fclose(f);
		printf("wrote %s\n", Path.c_str());
	}

	std::string PresetName(const CSynthBase& Synth)
	{
		char Name[64];
		Synth.GetPresetName(Name, sizeof(Name));
		return Name;
	}

	double CpuPerSecond(CSynthBase& Synth, unsigned nSeconds)
	{
		const auto Start = std::chrono::steady_clock::now();
		Render(Synth, SampleRate * nSeconds);
		const auto End = std::chrono::steady_clock::now();
		return std::chrono::duration<double>(End - Start).count() / nSeconds;
	}
}

namespace
{
	std::vector<uint8_t> ReadAll(const std::string& Path)
	{
		std::vector<uint8_t> Data;
		FILE* f = fopen(Path.c_str(), "rb");
		if (!f)
			return Data;
		fseek(f, 0, SEEK_END);
		Data.resize(static_cast<size_t>(ftell(f)));
		fseek(f, 0, SEEK_SET);
		if (fread(Data.data(), 1, Data.size(), f) != Data.size())
			Data.clear();
		fclose(f);
		return Data;
	}

	void MeasureCpu(CRDPicoSynth& RD)
	{
		RD.AllSoundOff();
		Render(RD, SampleRate / 2);
		const double nIdle = CpuPerSecond(RD, 2);
		for (u8 n = 48; n < 48 + 16; ++n)
			RD.HandleMIDIShortMessage(Msg(0x90, n, 100));
		Render(RD, SampleRate / 20);
		const unsigned nVoices = RD.GetActiveVoices();
		const double nAll = CpuPerSecond(RD, 3);
		printf("CPU (s per 1 s of audio, 48 kHz, %s %u kHz): idle %.4f, %u voices %.4f\n", PresetName(RD).c_str(),
		       RD.GetEngineRate() / 1000, nIdle, nVoices, nAll);
		RD.AllSoundOff();
	}
}

int main(int argc, char** argv)
{
	static CConfig Config;
	const long long nBaseline = g_nLiveBytes;

	// Bez ROM: nástroj nedostupný, v Pico zůstane, paměť se uvolní
	if (argc < 2)
	{
		{
			CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
			CHECK(Pico.Initialize(), "Initialize");
			const long long nWithFake = g_nLiveBytes;
			Pico.SetVariant(1);
			CHECK(Pico.GetInstrument() == 1 && !Pico.IsInstrumentReady(), "RD without ROMs is not ready");
			char Name[64];
			Pico.GetVariantName(Name, sizeof(Name));
			printf("variant without ROMs: %s\n", Name);
			Pico.GetPresetName(Name, sizeof(Name));
			printf("preset without ROMs: %s\n", Name);
			CHECK(Pico.SetVariant(0), "back to fake");
			CHECK(g_nLiveBytes == nWithFake, "memory freed: %lld B left", g_nLiveBytes - nWithFake);
		}
		CHECK(g_nLiveBytes == nBaseline, "all memory freed: %lld B left", g_nLiveBytes - nBaseline);
		printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK (no ROMs)\n", g_nErrors);
		return g_nErrors ? 1 : 0;
	}

	snprintf(g_RomDir, sizeof(g_RomDir), "%s", argv[1]);
	const std::string RefDir = argc > 2 ? argv[2] : "";
	const std::string OutDir = argc > 3 ? argv[3] : "";

	// 1) Převod v C++ proti originálním skriptům
	if (!RefDir.empty())
	{
		CRDPicoData Data;
		auto Read = [](const char* pName, uint8_t* pBuffer, size_t nSize, void*) {
			const std::vector<uint8_t> File = ReadAll(std::string(g_RomDir) + "/" + pName);
			if (File.size() != nSize)
				return false;
			memcpy(pBuffer, File.data(), nSize);
			return true;
		};
		CHECK(Data.Load(Read, nullptr), "CRDPicoData::Load");
		CHECK(Data.HasModel(0) && Data.HasModel(1), "both models");
		printf("RD data: %zu kB (program, 2x IC18, 3 banks, tables)\n", Data.GetMemoryBytes() / 1024);

		unsigned nPacksEqual = 0;
		size_t nPackBytes = 0;
		for (unsigned p = 0; p < CRDPicoData::PatchCount; ++p)
		{
			std::vector<uint8_t> Pack;
			const std::vector<uint8_t> Ref = ReadAll(RefDir + "/pack_p" + std::to_string(p) + ".rdp");
			CHECK(Data.MakePack(p, Pack), "MakePack(%u)", p);
			const bool bEqual = !Ref.empty() && Pack == Ref;
			nPacksEqual += bEqual;
			nPackBytes += Pack.size();
			if (!bEqual)
			{
				size_t i = 0;
				while (i < Pack.size() && i < Ref.size() && Pack[i] == Ref[i])
					++i;
				printf("  pack %u: %zu B, reference %zu B, first difference at %zu\n", p, Pack.size(), Ref.size(), i);
			}
		}
		printf("packs equal to rd_make_packs.py: %u of 16 (%zu B together)\n", nPacksEqual, nPackBytes);
		CHECK(nPacksEqual == 16, "all packs equal");

		const std::vector<uint8_t> Blob = ReadAll(RefDir + "/rd_rom.blob");
		const size_t nBankBytes = CRDPicoData::BankSize * 4;
		CHECK(Blob.size() == 3 * nBankBytes + CRDPicoData::PhaseExpSize * 4 + CRDPicoData::SamplesExpSize * 2,
		      "rd_rom.blob size %zu", Blob.size());
		if (Blob.size() == 3 * nBankBytes + CRDPicoData::PhaseExpSize * 4 + CRDPicoData::SamplesExpSize * 2)
		{
			for (unsigned b = 0; b < 3; ++b)
			{
				const bool bEqual = !memcmp(Data.GetBank(b), Blob.data() + b * nBankBytes, nBankBytes);
				printf("bank %c equal to rd_make_rom.py: %s\n", "abm"[b], bEqual ? "yes" : "NO");
				CHECK(bEqual, "bank %u", b);
			}
			const uint8_t* pTables = Blob.data() + 3 * nBankBytes;
			const bool bPhase = !memcmp(Data.GetPhaseExpTable(), pTables, CRDPicoData::PhaseExpSize * 4);
			const bool bExp = !memcmp(Data.GetSamplesExpTable(), pTables + CRDPicoData::PhaseExpSize * 4,
			                          CRDPicoData::SamplesExpSize * 2);
			printf("chip tables (SoundChip of MKS-20) equal to rd_chip_tables.bin.xz: phase_exp %s, samples_exp %s\n",
			       bPhase ? "yes" : "NO", bExp ? "yes" : "NO");
			CHECK(bPhase && bExp, "chip tables");
		}
	}
	CHECK(g_nLiveBytes == nBaseline, "data freed: %lld B left", g_nLiveBytes - nBaseline);

	// 2) Pico: přepnutí, 16 presetů, paměť
	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
		CHECK(Pico.Initialize(), "Initialize");
		const long long nWithFake = g_nLiveBytes;
		CHECK(Pico.SetVariant(1) && Pico.IsInstrumentReady(), "RD selected and ready");
		CHECK(Pico.GetVariantCount() == 2, "variants: %zu", Pico.GetVariantCount());
		printf("RD instrument: %lld B on the heap\n", g_nLiveBytes - nWithFake);
		CHECK(Pico.GetPresetCount() == 16, "16 patches, got %zu", Pico.GetPresetCount());
		char Name[64];
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "MKS-20 Piano 1"), "start patch, got '%s'", Name);
		CHECK(Pico.SetPreset(11), "preset 11");
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "MK-80 Contemporary"), "preset 11 name, got '%s'", Name);
		CHECK(Pico.SetVariant(0), "back to fake");
		CHECK(g_nLiveBytes == nWithFake, "memory freed: %lld B left", g_nLiveBytes - nWithFake);
		CHECK(Pico.SetVariant(1), "RD again");
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "MK-80 Contemporary"), "preset restored, got '%s'", Name);
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed: %lld B left", g_nLiveBytes - nBaseline);

	// 3) Jen MK-80: 8 presetů, PC 8-15
	{
		g_bHideMKS20 = true;
		CRDPicoSynth RD(SampleRate);
		CHECK(RD.Initialize(), "MK-80 only: Initialize");
		printf("MK-80 only: %zu patches, first %s\n", RD.GetPresetCount(), PresetName(RD).c_str());
		CHECK(RD.GetPresetCount() == 8 && PresetName(RD) == "MK-80 Classic", "MK-80 only: 8 patches");
		RD.HandleMIDIShortMessage(Msg(0xC0, 14));
		CHECK(PresetName(RD) == "MK-80 Clavi", "PC 14 = MK-80 Clavi, got %s", PresetName(RD).c_str());
		RD.HandleMIDIShortMessage(Msg(0xC0, 3));
		CHECK(PresetName(RD) == "MK-80 Clavi", "PC 3 (MKS-20 missing) ignored");
		g_bHideMKS20 = false;
	}

	// 4) Nástroj přímo
	CRDPicoSynth RD(SampleRate);
	CHECK(RD.Initialize(), "CRDPicoSynth::Initialize");
	{
		// Kmitočty a limit hlasů: 20 kHz 16, 32 kHz 10 (SA čip)
		RD.SetPreset(0);
		CHECK(RD.GetEngineRate() == 20000 && RD.GetVoiceLimit() == 16, "Piano 1: 20 kHz, 16 voices");
		RD.SetPreset(3);
		CHECK(RD.GetEngineRate() == 32000 && RD.GetVoiceLimit() == 10, "Harpsichord: 32 kHz, 10 voices");
		RD.HandleMIDIShortMessage(Msg(0xC0, 16 + 5));
		CHECK(PresetName(RD) == "MKS-20 Vibraphone", "PC 21 mod 16 = Vibraphone, got %s", PresetName(RD).c_str());
		RD.SetPreset(0);
	}

	// Noty: všech 16 patchů, celý rozsah i mimo něj (přeloží se do 21-108), bez NaN
	{
		bool bNaN = false;
		std::vector<float> Peaks;
		for (size_t p = 0; p < RD.GetPresetCount(); ++p)
		{
			RD.SetPreset(p);
			RD.AllSoundOff();
			for (u8 n : {48, 52, 55, 60})
				RD.HandleMIDIShortMessage(Msg(0x90, n, 100));
			const float nPeak = Render(RD, SampleRate, nullptr, &bNaN);
			for (u8 n : {48, 52, 55, 60})
				RD.HandleMIDIShortMessage(Msg(0x80, n, 0));
			Render(RD, SampleRate / 4, nullptr, &bNaN);
			Peaks.push_back(nPeak);
		}
		for (u8 n : {0, 10, 21, 64, 108, 120, 127})
			RD.HandleMIDIShortMessage(Msg(0x90, n, 127));
		Render(RD, SampleRate / 2, nullptr, &bNaN);
		RD.AllSoundOff();
		std::sort(Peaks.begin(), Peaks.end());
		printf("chord peaks of 16 patches (random ROM data): min %.3f, median %.3f, max %.3f\n", Peaks.front(),
		       Peaks[Peaks.size() / 2], Peaks.back());
		CHECK(!bNaN && Peaks.back() <= 1.0f, "no NaN, limited");
		CHECK(Peaks.front() > 0.0f, "every patch sounds");
	}

	// Limit hlasů a pedál
	{
		RD.SetPreset(0);
		for (u8 n = 40; n < 40 + 20; ++n)
			RD.HandleMIDIShortMessage(Msg(0x90, n, 100));
		Render(RD, 2400);
		printf("20 keys held, 20 kHz patch: %u voices active (limit %u)\n", RD.GetActiveVoices(), RD.GetVoiceLimit());
		CHECK(RD.GetActiveVoices() <= RD.GetVoiceLimit(), "voice limit");
		RD.AllSoundOff();
		Render(RD, SampleRate * 2);

		// Náhodná data mají náhodně dlouhý release, počet hlasů nic neříká:
		// kontroluje se odložené puštění klávesy (RD_Synth_Bridge)
		RD.HandleMIDIShortMessage(Msg(0xB0, 64, 127));
		RD.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		Render(RD, 2400);
		RD.HandleMIDIShortMessage(Msg(0x80, 60, 0));
		const bool bHeld = RD.IsNoteDeferred(60);
		RD.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const bool bRestruck = !RD.IsNoteDeferred(60);
		RD.HandleMIDIShortMessage(Msg(0x80, 60, 0));
		RD.HandleMIDIShortMessage(Msg(0xB0, 64, 0));
		const bool bReleased = !RD.IsNoteDeferred(60);
		printf("sustain: note-off deferred %s, re-strike clears %s, pedal up releases %s\n", bHeld ? "yes" : "no",
		       bRestruck ? "yes" : "no", bReleased ? "yes" : "no");
		CHECK(bHeld && bRestruck && bReleased, "CC 64 holds the note");
		RD.AllSoundOff();
		Render(RD, SampleRate * 2);
	}

	// Efekty: chorus a tremolo dávají stereo, CC 7 hlasitost
	{
		auto Measure = [&](float* pDiff) {
			std::vector<float> Data;
			RD.HandleMIDIShortMessage(Msg(0x90, 60, 100));
			Render(RD, SampleRate / 2, &Data);
			RD.HandleMIDIShortMessage(Msg(0x80, 60, 0));
			RD.AllSoundOff();
			Render(RD, SampleRate);
			double nSum = 0, nDiff = 0;
			for (size_t i = 0; i + 1 < Data.size(); i += 2)
			{
				nSum += Data[i] * Data[i];
				nDiff += (Data[i] - Data[i + 1]) * (Data[i] - Data[i + 1]);
			}
			*pDiff = static_cast<float>(std::sqrt(nDiff / (nSum + 1e-20)));
			return static_cast<float>(std::sqrt(nSum / (Data.size() / 2)));
		};
		float nDry, nChorus, nUnused;
		const float nRms = Measure(&nDry);
		RD.HandleMIDIShortMessage(Msg(0xB0, 93, 127));
		Measure(&nChorus);
		RD.HandleMIDIShortMessage(Msg(0xB0, 93, 0));
		RD.HandleMIDIShortMessage(Msg(0xB0, 7, 32));
		const float nQuiet = Measure(&nUnused);
		RD.HandleMIDIShortMessage(Msg(0xB0, 7, 102));
		printf("L-R difference dry %.3f, chorus %.3f; rms volume 102: %.4f, 32: %.4f\n", nDry, nChorus, nRms, nQuiet);
		CHECK(nDry < 0.01f && nChorus > 0.05f, "chorus gives stereo");
		CHECK(nQuiet < nRms * 0.5f, "CC 7 volume");
	}

	if (!OutDir.empty())
	{
		RD.SetPreset(0);
		std::vector<float> Data;
		const u8 Notes[] = {48, 55, 60, 64, 67, 72};
		for (u8 n : Notes)
		{
			RD.HandleMIDIShortMessage(Msg(0x90, n, 100));
			Render(RD, SampleRate / 4, &Data);
		}
		Render(RD, SampleRate, &Data);
		WriteWav(OutDir + "/rd_fake_piano1.wav", Data);
		RD.AllSoundOff();
	}

	RD.SetPreset(0);
	MeasureCpu(RD);
	RD.SetPreset(3);
	MeasureCpu(RD);

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
