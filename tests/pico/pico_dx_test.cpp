//
// pico_dx_test.cpp – host test enginu Pico se skutečným nástrojem reface DX
//
// Tabulka nástrojů: falešný nástroj (jako Solina bez ROM) + skutečný
// CRefaceDXSynth (obal, CRefaceDXCore, PicoFaceDX). Ověří: přepnutí na DX a
// zpět, varianta „reface DX Factory“, 32 presetů a jejich názvy, zvuk noty,
// profil knobů, návrat k poslednímu presetu, uvolnění paměti DX po opuštění
// nástroje i po zrušení enginu (počítadlo živých bajtů přes operator new).
// SD karta chybí (f_* selžou), takže DX má jen tovární banku. Podle pico_vs_test.cpp.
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
#include "synth/picosynth.h"
#include "synth/refacedx/refacedxcore.h"
#include "synth/refacedxsynth.h"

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

// SD karta není: žádné banky .syx
FRESULT f_open(FIL*, const char*, BYTE) { return FR_NO_FILE; }
FRESULT f_close(FIL*) { return FR_OK; }
FRESULT f_read(FIL*, void*, UINT, UINT* br) { *br = 0; return FR_DISK_ERR; }
FRESULT f_findfirst(DIR*, FILINFO*, const char*, const char*) { return FR_NO_PATH; }
FRESULT f_findnext(DIR*, FILINFO*) { return FR_NO_FILE; }
FRESULT f_closedir(DIR*) { return FR_OK; }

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
		{"reface DX", "refacedx", nullptr, Create<CRefaceDXSynth>},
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

int main()
{
	static CConfig Config;
	const long long nBaseline = g_nLiveBytes;

	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
		CHECK(Pico.Initialize(), "Initialize");
		CHECK(Pico.GetInstrument() == 0 && g_nFakeAlive == 1, "start with the fake instrument");
		const long long nWithFake = g_nLiveBytes;
		CHECK(Pico.GetVariantCount() == 2, "variants with fake selected: %zu", Pico.GetVariantCount());

		// Přepnutí na DX (varianta 1 = nástroj „reface DX“)
		CHECK(Pico.SetVariant(1), "SetVariant(DX)");
		CHECK(Pico.GetInstrument() == 1 && Pico.IsInstrumentReady(), "DX selected and ready");
		CHECK(g_nFakeAlive == 0, "fake instrument freed after switching to DX");
		CHECK(VariantName(Pico) == "reface DX Factory", "variant name '%s'", VariantName(Pico).c_str());
		CHECK(Pico.GetPresetCount() == CRefaceDXCore::FactoryCount && Pico.GetPresetCount() == 32,
		      "DX presets: %zu", Pico.GetPresetCount());
		CHECK(Pico.GetControllerProfile() == static_cast<int>(1), "controller profile = DX");
		const long long nDXBytes = g_nLiveBytes - nWithFake;
		printf("DX instrument: %lld B on the heap (+ static engine data)\n", nDXBytes);
		CHECK(nDXBytes > 0, "DX allocates its engine");

		// Názvy presetů „B-N Name“
		for (size_t i = 0; i < Pico.GetPresetCount(); ++i)
		{
			CHECK(Pico.SetPreset(i), "SetPreset(%zu)", i);
			const std::string Name = PresetName(Pico);
			CHECK(Name.size() >= 5 && Name[1] == '-' && Name[3] == ' ', "preset %zu name '%s'", i, Name.c_str());
			if (i < 3)
				printf("preset %zu: %s\n", i, Name.c_str());
		}
		CHECK(!Pico.SetPreset(32), "preset out of range");

		// Zvuk: nota na preset 0 (DigiChord)
		CHECK(Pico.SetPreset(0), "SetPreset(0)");
		CHECK(RenderPeak(Pico, 4800) < 1e-4f, "silence before a note");
		Pico.HandleMIDIShortMessage(0x00643C90);   // Note On C4, vel 100
		const float nPeak = RenderPeak(Pico, 24000);
		printf("DX note peak: %.3f\n", nPeak);
		CHECK(nPeak > 0.02f && nPeak <= 1.0f, "DX note peak %.3f", nPeak);
		CHECK(Pico.IsActive(), "active while a note plays");
		Pico.HandleMIDIShortMessage(0x00003C80);   // Note Off
		Pico.AllSoundOff();

		// Preset 5 si Pico zapamatuje při opuštění nástroje
		CHECK(Pico.SetPreset(5), "SetPreset(5)");
		const std::string Preset5 = PresetName(Pico);

		// Zpět na falešný nástroj: DX se uvolní celý
		CHECK(Pico.SetVariant(0), "SetVariant(fake)");
		CHECK(Pico.GetInstrument() == 0 && g_nFakeAlive == 1, "fake instrument back");
		CHECK(g_nLiveBytes == nWithFake, "DX memory freed after switching back: %lld B left",
		      g_nLiveBytes - nWithFake);

		// Znovu DX: vrátí se preset 5
		CHECK(Pico.SetVariant(1), "SetVariant(DX) again");
		CHECK(PresetName(Pico) == Preset5, "preset restored: '%s' vs '%s'", PresetName(Pico).c_str(), Preset5.c_str());
		CHECK(RenderPeak(Pico, 4800) < 1e-4f, "silence after switching back");
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed with the engine: %lld B left", g_nLiveBytes - nBaseline);
	CHECK(g_nFakeAlive == 0, "no instrument left");

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
