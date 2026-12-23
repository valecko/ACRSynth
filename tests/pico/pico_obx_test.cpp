//
// pico_obx_test.cpp – host test enginu Pico se skutečným nástrojem OB-X (PicoFaceOB)
//
// 1) CPicoSynth s tabulkou {falešný nástroj, skutečný CObxPicoSynth}: přepnutí na
//    OB-X a zpět, varianty = 18 kategorií továrních patchů OB-Xf, presety
//    s názvy (351 celkem), profil knobů, návrat k presetu, uvolnění paměti.
// 2) CObxPicoSynth přímo: ladění A4, pitch bend, limit hlasů, ticho po note off,
//    sustain, knoby (CC 74 cutoff), expression, program change s bankou (CC 32),
//    úrovně akordu všech 351 patchů (bez NaN, bez clippingu), WAV do složky
//    z argumentu a zátěž CPU (ticho, 1 hlas, všechny hlasy).
//    S argumentem --cpu jen zátěž (měření polyfonie překladem s jiným
//    PICOFACEOB_MAX_VOICES, viz build_pico_test.sh).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>
#include <algorithm>

#include <circle/logger.h>
#include <circle/timer.h>
#include <fatfs/ff.h>

#include "config.h"
#include "lcd/ui.h"
#include "synth/obxpicosynth.h"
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
		{"OB-X", "obx", nullptr, Create<CObxPicoSynth>},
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
	// Patch podle názvu: kategorie (varianta) a preset
	bool FindPatch(CObxPicoSynth& Obx, const char* pName)
	{
		char Name[64];
		for (size_t v = 0; v < Obx.GetVariantCount(); ++v)
		{
			Obx.SetVariant(v);
			for (size_t p = 0; p < Obx.GetPresetCount(); ++p)
			{
				Obx.SetPreset(p);
				Obx.GetPresetName(Name, sizeof(Name));
				if (!strcmp(Name, pName))
					return true;
			}
		}
		return false;
	}

	// Čistý zvuk pro ladění: jen pila osc 1, filtr otevřený, bez LFO, slopu a obálek
	void CleanSaw(CObxPicoSynth& Obx)
	{
		const u8 Panel[][2] = {{102, 127}, {103, 0}, {105, 127}, {106, 0}, {111, 0}, {112, 0}, {84, 64},
		                       {74, 127}, {71, 0}, {115, 64}, {116, 0}, {117, 0}, {114, 0}, {20, 64},
		                       {22, 64}, {94, 0}, {95, 0}, {119, 0}, {26, 0}, {5, 0}, {86, 0}, {109, 0},
		                       {110, 0}, {73, 0}, {81, 127}, {72, 0}, {85, 0}};
		for (const auto& P : Panel)
			Obx.HandleMIDIShortMessage(Msg(0xB0, P[0], P[1]));
	}

	void MeasureCpu(CObxPicoSynth& Obx)
	{
		FindPatch(Obx, "Brass Stabs");
		Obx.AllSoundOff();
		const double nIdle = CpuPerSecond(Obx, 3);
		Obx.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const double nOne = CpuPerSecond(Obx, 3);
		const unsigned nVoices = CObxPicoSynth::GetVoices();
		for (unsigned k = 1; k < nVoices; ++k)
			Obx.HandleMIDIShortMessage(Msg(0x90, static_cast<u8>(37 + k * 3), 100));
		Render(Obx, SampleRate / 10);
		const double nAll = CpuPerSecond(Obx, 5);
		printf("CPU (s per 1 s of audio, 48 kHz): idle %.4f, 1 voice %.4f, %u voices %.4f\n", nIdle, nOne,
		       Obx.GetActiveVoices(), nAll);
		Obx.AllSoundOff();
	}
}

int main(int argc, char** argv)
{
	static CConfig Config;
	const std::string Arg = argc > 1 ? argv[1] : "";

	if (Arg == "--cpu")
	{
		CObxPicoSynth Obx(SampleRate);
		CHECK(Obx.Initialize(), "CObxPicoSynth::Initialize");
		MeasureCpu(Obx);
		return g_nErrors ? 1 : 0;
	}

	const std::string OutDir = Arg;
	const long long nBaseline = g_nLiveBytes;

	// 1) Přepínání v enginu Pico
	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
		CHECK(Pico.Initialize(), "Initialize");
		const long long nWithFake = g_nLiveBytes;

		CHECK(Pico.SetVariant(1), "SetVariant(OB-X)");
		CHECK(Pico.GetInstrument() == 1 && Pico.IsInstrumentReady(), "OB-X selected and ready");
		CHECK(g_nFakeAlive == 0, "fake instrument freed after switching to OB-X");
		CHECK(Pico.GetVariantCount() == 1 + 18, "variants: %zu (fake + 18 categories)", Pico.GetVariantCount());
		char Name[64];
		Pico.GetVariantName(Name, sizeof(Name));
		printf("variant after selecting OB-X: %s\n", Name);
		CHECK(!strncmp(Name, "OB-X ", 5), "variant name '%s'", Name);
		CHECK(Pico.GetControllerProfile() == 1, "controller profile = index of OB-X in the table");
		const long long nObxBytes = g_nLiveBytes - nWithFake;
		printf("OB-X instrument: %lld B on the heap\n", nObxBytes);
		CHECK(nObxBytes > 0 && nObxBytes < 256 * 1024, "OB-X is small");

		size_t nPatches = 0;
		for (size_t v = 1; v < Pico.GetVariantCount(); ++v)
		{
			CHECK(Pico.SetVariant(v), "SetVariant(%zu)", v);
			Pico.GetVariantName(Name, sizeof(Name));
			const size_t nCount = Pico.GetPresetCount();
			nPatches += nCount;
			for (size_t p = 0; p < nCount; ++p)
			{
				CHECK(Pico.SetPreset(p), "SetPreset(%zu)", p);
				char Preset[64];
				Pico.GetPresetName(Preset, sizeof(Preset));
				CHECK(strlen(Preset) > 0, "preset %zu of %s has a name", p, Name);
			}
			CHECK(!Pico.SetPreset(nCount), "preset out of range");
			printf("  %-20s %2zu patches\n", Name, nCount);
		}
		CHECK(nPatches == 351, "351 patches in the categories, got %zu", nPatches);

		Pico.SetVariant(4); // Brass
		Pico.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const float nPeak = [&] { float Buffer[512]; float n = 0; for (int k = 0; k < 100; ++k) { Pico.Render(Buffer, 256); for (float s : Buffer) n = std::fmax(n, std::fabs(s)); } return n; }();
		CHECK(nPeak > 0.02f && nPeak <= 1.0f, "note through Pico: peak %.3f", nPeak);
		Pico.AllSoundOff();

		CHECK(Pico.SetPreset(3), "preset 3");
		char Saved[64]; // ne std::string: jeho alokace by rušila počítadlo paměti
		Pico.GetPresetName(Saved, sizeof(Saved));
		CHECK(Pico.SetVariant(0), "SetVariant(fake)");
		CHECK(g_nLiveBytes == nWithFake, "OB-X memory freed after switching back: %lld B left", g_nLiveBytes - nWithFake);
		CHECK(Pico.SetVariant(1), "SetVariant(OB-X) again");
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, Saved), "preset restored: '%s' vs '%s'", Name, Saved);
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed with the engine: %lld B left", g_nLiveBytes - nBaseline);
	CHECK(g_nFakeAlive == 0, "no instrument left");

	// 2) Nástroj přímo
	CObxPicoSynth Obx(SampleRate);
	CHECK(Obx.Initialize(), "CObxPicoSynth::Initialize");
	{
		char Name[64];
		Obx.GetVariantName(Name, sizeof(Name));
		printf("start: %s / %s\n", Name, PresetName(Obx).c_str());
		CHECK(!strcmp(Name, "Brass"), "start category Brass, got '%s'", Name);
	}

	// Ladění A4 a pitch bend (rozsah Narrow = 2 půltóny)
	{
		CleanSaw(Obx);
		std::vector<float> Data, Bent;
		Obx.HandleMIDIShortMessage(Msg(0x90, 69, 100));
		Render(Obx, SampleRate / 4);
		Render(Obx, SampleRate, &Data);
		const float nHz = ZeroCrossHz(Data);
		Obx.HandleMIDIShortMessage(Msg(0xE0, 0x7F, 0x7F));
		Render(Obx, SampleRate / 4);
		Render(Obx, SampleRate, &Bent);
		const float nBent = ZeroCrossHz(Bent);
		printf("A4: %.2f Hz, bend up: %.2f Hz\n", nHz, nBent);
		CHECK(std::fabs(nHz - 440.0f) < 3.0f, "A4 = %.2f Hz", nHz);
		CHECK(std::fabs(nBent - 493.88f) < 4.0f, "bend +2 semitones = %.2f Hz", nBent);
		Obx.HandleMIDIShortMessage(Msg(0xE0, 0x00, 0x40));
		Obx.HandleMIDIShortMessage(Msg(0x80, 69, 0));
		Render(Obx, SampleRate / 2);
		CHECK(Obx.GetActiveVoices() == 0, "no voice after note off: %u", Obx.GetActiveVoices());
		const float nTail = Render(Obx, 4800);
		CHECK(nTail < 1e-3f, "silence after note off: %.5f", nTail);
	}

	// Limit hlasů: o 2 noty víc, znějí všechny hlasy; sustain drží
	{
		const unsigned nVoices = CObxPicoSynth::GetVoices();
		for (unsigned n = 0; n < nVoices + 2; ++n)
			Obx.HandleMIDIShortMessage(Msg(0x90, static_cast<u8>(40 + n * 2), 100));
		Render(Obx, 4800);
		printf("%u notes held: %u voices active\n", nVoices + 2, Obx.GetActiveVoices());
		CHECK(Obx.GetActiveVoices() == nVoices, "%u voices active, got %u", nVoices, Obx.GetActiveVoices());
		Obx.AllSoundOff();
		Render(Obx, SampleRate / 2);

		Obx.HandleMIDIShortMessage(Msg(0xB0, 64, 127));
		Obx.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		Render(Obx, 4800);
		Obx.HandleMIDIShortMessage(Msg(0x80, 60, 0));
		const float nHeld = Render(Obx, SampleRate / 2);
		Obx.HandleMIDIShortMessage(Msg(0xB0, 64, 0));
		Render(Obx, SampleRate / 2);
		const float nReleased = Render(Obx, 4800);
		printf("sustain: held %.3f, released %.5f\n", nHeld, nReleased);
		CHECK(nHeld > 0.01f && nReleased < 1e-3f, "CC 64 sustain");
	}

	// Knob CC 74 (cutoff) mění jas; CC 11 expression
	{
		std::vector<float> Dark, Bright;
		Obx.HandleMIDIShortMessage(Msg(0xB0, 74, 30));
		Obx.HandleMIDIShortMessage(Msg(0x90, 48, 100));
		Render(Obx, SampleRate / 2, &Dark);
		Obx.HandleMIDIShortMessage(Msg(0xB0, 74, 110));
		Render(Obx, SampleRate / 10);
		Render(Obx, SampleRate / 2, &Bright);
		printf("high-frequency energy CC74=30: %.5f, CC74=110: %.5f\n", HighEnergy(Dark), HighEnergy(Bright));
		CHECK(HighEnergy(Bright) > HighEnergy(Dark) * 2.0f, "CC 74 opens the filter");

		const float nFull = Render(Obx, 9600);
		Obx.HandleMIDIShortMessage(Msg(0xB0, 11, 32));
		Render(Obx, 480);
		const float nSoft = Render(Obx, 9600);
		printf("expression 127: %.3f, 32: %.3f\n", nFull, nSoft);
		CHECK(nSoft < nFull * 0.4f, "CC 11 expression lowers the level");
		Obx.HandleMIDIShortMessage(Msg(0xB0, 121, 0));
		const float nBack = Render(Obx, 9600);
		CHECK(std::fabs(nBack - nFull) < nFull * 0.1f, "CC 121 restores expression: %.3f", nBack);
		Obx.HandleMIDIShortMessage(Msg(0x80, 48, 0));
		Obx.AllSoundOff();
	}

	// Program change s bankou: banka 1, program 10 = patch 138 celé tabulky
	{
		Obx.HandleMIDIShortMessage(Msg(0xB0, 32, 1));
		Obx.HandleMIDIShortMessage(Msg(0xC0, 10));
		char Name[64];
		Obx.GetVariantName(Name, sizeof(Name));
		printf("bank 1, program 10: %s / %s\n", Name, PresetName(Obx).c_str());
		CHECK(!strcmp(Name, "Keys") && Obx.GetPresetIndex() == 2, "patch 138 = Keys #3, got %s #%zu", Name,
		      Obx.GetPresetIndex());
		Obx.HandleMIDIShortMessage(Msg(0xB0, 32, 3));
		Obx.HandleMIDIShortMessage(Msg(0xC0, 0)); // 384 > 351: ignoruje se
		CHECK(Obx.GetPresetIndex() == 2, "program out of range ignored");
		Obx.HandleMIDIShortMessage(Msg(0xB0, 32, 0));
	}

	// Úrovně akordu C-E-G-C všech 351 patchů (bez NaN, s limiterem do 1)
	{
		struct TPeak { float nPeak; std::string Name; };
		std::vector<TPeak> Peaks;
		bool bNaN = false;
		for (size_t v = 0; v < Obx.GetVariantCount(); ++v)
		{
			Obx.SetVariant(v);
			for (size_t p = 0; p < Obx.GetPresetCount(); ++p)
			{
				Obx.SetPreset(p);
				Obx.AllSoundOff();
				Render(Obx, 2400);
				for (u8 n : {48, 52, 55, 60})
					Obx.HandleMIDIShortMessage(Msg(0x90, n, 100));
				const float nPeak = Render(Obx, SampleRate * 2, nullptr, &bNaN);
				for (u8 n : {48, 52, 55, 60})
					Obx.HandleMIDIShortMessage(Msg(0x80, n, 0));
				Render(Obx, SampleRate / 4, nullptr, &bNaN);
				Peaks.push_back({nPeak, PresetName(Obx)});
			}
		}
		Obx.AllSoundOff();
		CHECK(!bNaN, "no NaN in any patch");
		std::sort(Peaks.begin(), Peaks.end(), [](const TPeak& a, const TPeak& b) { return a.nPeak < b.nPeak; });
		size_t nQuiet = 0;
		for (const TPeak& P : Peaks)
			if (P.nPeak < 0.01f)
			{
				++nQuiet;
				printf("  quiet in 2 s: %s %.4f\n", P.Name.c_str(), P.nPeak);
			}
		printf("chord peaks of %zu patches: min %.3f (%s), median %.3f, max %.3f (%s), quiet %zu\n", Peaks.size(),
		       Peaks.front().nPeak, Peaks.front().Name.c_str(), Peaks[Peaks.size() / 2].nPeak, Peaks.back().nPeak,
		       Peaks.back().Name.c_str(), nQuiet);
		CHECK(Peaks.back().nPeak <= 1.0f, "no clipping");
		CHECK(nQuiet <= 10, "at most 10 patches quiet in 2 s (slow attack), got %zu", nQuiet);
	}

	// WAV: několik patchů, krátká fráze
	if (!OutDir.empty())
	{
		const char* Patches[] = {"Brass Stabs", "'32 Rez Bass", "Bouncing Phaser", "Tenor Sax"};
		for (const char* pPatch : Patches)
		{
			if (!FindPatch(Obx, pPatch))
			{
				printf("patch %s not found\n", pPatch);
				continue;
			}
			std::vector<float> Data;
			Obx.AllSoundOff();
			const u8 Notes[] = {48, 55, 60, 64, 67, 72};
			for (unsigned k = 0; k < 6; ++k)
			{
				Obx.HandleMIDIShortMessage(Msg(0x90, Notes[k], 100));
				Render(Obx, SampleRate / 4, &Data);
			}
			Render(Obx, SampleRate, &Data);
			for (u8 n : Notes)
				Obx.HandleMIDIShortMessage(Msg(0x80, n, 0));
			Render(Obx, SampleRate * 2, &Data);
			std::string File = std::string("obx_") + pPatch;
			for (char& c : File)
				if (!isalnum(static_cast<unsigned char>(c)))
					c = '_';
			WriteWav(OutDir + "/" + File + ".wav", Data);
		}
	}

	MeasureCpu(Obx);

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
