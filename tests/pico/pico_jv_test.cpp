//
// pico_jv_test.cpp – host test enginu Pico se skutečným nástrojem JV-880
//
// Tabulka nástrojů: falešný nástroj (jako Solina bez ROM) + skutečný
// CJVPicoSynth (obal, CJVPicoCore, PicoFaceJV). Bez ROM: konfigurace
// „jv880“ spadne na falešný nástroj, JV-880 je „N/A“ s krátkým důvodem a nic
// po něm nezůstane v paměti. S ROM uživatele (argument = složka s jv880_rom2.bin
// a wave ROM, f_open ji mapuje na SD:jv880/): přepnutí na JV-880 a zpět, varianty
// Preset A / Preset B / Internal, 64 presetů s názvy, zvuk noty, profil knobů,
// návrat k poslední bance a presetu, uvolnění paměti (operator new).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

#include <circle/logger.h>
#include <circle/timer.h>
#include <fatfs/ff.h>

#include "config.h"
#include "lcd/ui.h"
#include "synth/jvpico/jvpicocore.h"
#include "synth/jvpicosynth.h"
#include "synth/picosynth.h"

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

// SD karta = složka s ROM z příkazové řádky ("SD:jv880/x" -> <složka>/x)
static std::string g_RomDir;

FRESULT f_open(FIL* fp, const char* path, BYTE)
{
	const char* pPrefix = "SD:jv880/";
	if (g_RomDir.empty() || strncmp(path, pPrefix, strlen(pPrefix)))
		return FR_NO_FILE;
	const std::string Host = g_RomDir + "/" + (path + strlen(pPrefix));
	fp->pFile = fopen(Host.c_str(), "rb");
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

	// Nejjednodušší nástroj bez ROM (místo Soliny)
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
		{"JV-880", "jv880", "JV-880 ROMs -> jv880/", Create<CJVPicoSynth>},
	};

	constexpr unsigned SampleRate = 48000;

	// Špička výstupu za nFrames (float, prokládané stereo)
	float RenderPeak(CPicoSynth& Pico, size_t nFrames)
	{
		float Buffer[256 * 2];
		float nPeak = 0.0f;
		for (size_t nDone = 0; nDone < nFrames; nDone += 256)
		{
			Pico.Render(Buffer, 256);
			for (float n : Buffer)
				nPeak = std::fmax(nPeak, std::fabs(n));
		}
		return nPeak;
	}

	std::string VariantName(const CPicoSynth& Pico)
	{
		char Name[64];
		Pico.GetVariantName(Name, sizeof(Name));
		return Name;
	}
	std::string PresetName(const CPicoSynth& Pico)
	{
		char Name[64];
		Pico.GetPresetName(Name, sizeof(Name));
		return Name;
	}
}

int main(int argc, char** argv)
{
	static CConfig Config;
	const long long nBaseline = g_nLiveBytes;

	// 1) Bez ROM: výchozí „jv880“ hraje falešný nástroj, JV-880 je N/A
	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "jv880");
		CHECK(Pico.Initialize(), "Initialize without ROMs");
		CHECK(Pico.GetInstrument() == 0 && g_nFakeAlive == 1, "falls back to the fake instrument");
		const long long nWithFake = g_nLiveBytes;
		CHECK(!Pico.SetVariant(1), "SetVariant(JV-880) fails without ROMs");
		CHECK(Pico.GetInstrument() == 1 && !Pico.IsInstrumentReady(), "JV-880 selected but not ready");
		CHECK(VariantName(Pico) == "JV-880 N/A", "variant name '%s'", VariantName(Pico).c_str());
		CHECK(Pico.SetVariant(0), "back to the fake instrument");
		CHECK(g_nLiveBytes == nWithFake, "nothing left of the failed JV-880: %lld B", g_nLiveBytes - nWithFake);
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed (no ROMs): %lld B left", g_nLiveBytes - nBaseline);

	if (argc < 2)
	{
		printf("no ROM folder given: skipping the tests with ROMs\n");
		printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
		return g_nErrors ? 1 : 0;
	}
	g_RomDir = argv[1];

	// 2) S ROM
	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
		CHECK(Pico.Initialize(), "Initialize");
		const long long nWithFake = g_nLiveBytes;

		CHECK(Pico.SetVariant(1), "SetVariant(JV-880)");
		CHECK(Pico.GetInstrument() == 1 && Pico.IsInstrumentReady(), "JV-880 selected and ready");
		CHECK(g_nFakeAlive == 0, "fake instrument freed after switching to JV-880");
		CHECK(Pico.GetVariantCount() == 1 + CJVPicoCore::Banks, "variants: %zu", Pico.GetVariantCount());
		CHECK(VariantName(Pico) == "JV-880 Preset A", "variant name '%s'", VariantName(Pico).c_str());
		CHECK(Pico.GetPresetCount() == 64, "presets: %zu", Pico.GetPresetCount());
		CHECK(Pico.GetControllerProfile() == 1, "controller profile = index of JV-880 in the table");
		const long long nJVBytes = g_nLiveBytes - nWithFake;
		printf("JV-880 instrument: %lld B on the heap\n", nJVBytes);
		CHECK(nJVBytes > 4 * 1024 * 1024 && nJVBytes < 5 * 1024 * 1024, "JV-880 holds the wave ROM (4 MB)");

		// Varianty a názvy presetů „A11 Name“
		const char Letters[3] = {'A', 'B', 'I'};
		for (size_t v = 0; v < CJVPicoCore::Banks; ++v)
		{
			CHECK(Pico.SetVariant(1 + v), "SetVariant(%zu)", 1 + v);
			for (size_t i = 0; i < Pico.GetPresetCount(); ++i)
			{
				CHECK(Pico.SetPreset(i), "SetPreset(%zu)", i);
				const std::string Name = PresetName(Pico);
				CHECK(Name.size() > 4 && Name[0] == Letters[v] && Name[3] == ' ', "preset %zu name '%s'", i, Name.c_str());
				if (i == 0 || i == 63)
					printf("%s / preset %zu: %s\n", VariantName(Pico).c_str(), i, Name.c_str());
			}
		}
		CHECK(!Pico.SetPreset(64), "preset out of range");

		// Zvuk: nota na A11
		CHECK(Pico.SetVariant(1) && Pico.SetPreset(0), "A11");
		RenderPeak(Pico, 48000 * 4); // doznění předchozích patchů
		CHECK(RenderPeak(Pico, 4800) < 1e-4f, "silence before a note");
		Pico.HandleMIDIShortMessage(0x00643C90); // Note On C4, vel 100
		const float nPeak = RenderPeak(Pico, 24000);
		printf("JV-880 note peak: %.3f\n", nPeak);
		CHECK(nPeak > 0.02f && nPeak <= 1.0f, "JV-880 note peak %.3f", nPeak);
		CHECK(Pico.IsActive(), "active while a note plays");
		Pico.HandleMIDIShortMessage(0x00003C80);
		Pico.AllSoundOff();

		// Preset B, patch 10 si Pico zapamatuje při opuštění nástroje
		CHECK(Pico.SetVariant(2) && Pico.SetPreset(10), "Preset B / 10");
		char Saved[64]; // ne std::string: jeho alokace by rušila počítadlo paměti
		Pico.GetPresetName(Saved, sizeof(Saved));

		CHECK(Pico.SetVariant(0), "SetVariant(fake)");
		CHECK(Pico.GetInstrument() == 0 && g_nFakeAlive == 1, "fake instrument back");
		CHECK(g_nLiveBytes == nWithFake, "JV-880 memory freed after switching back: %lld B left",
		      g_nLiveBytes - nWithFake);

		CHECK(Pico.SetVariant(1), "SetVariant(JV-880) again");
		CHECK(VariantName(Pico) == "JV-880 Preset B", "bank restored: '%s'", VariantName(Pico).c_str());
		CHECK(PresetName(Pico) == Saved, "preset restored: '%s' vs '%s'", PresetName(Pico).c_str(), Saved);
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed with the engine: %lld B left", g_nLiveBytes - nBaseline);
	CHECK(g_nFakeAlive == 0, "no instrument left");

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
