//
// pico_refaceyc_test.cpp – host test enginu Pico se skutečným nástrojem reface YC (PicoFaceYC)
//
// 1) CPicoSynth s tabulkou {falešný nástroj, skutečný CRefaceYCSynth}: přepnutí na
//    reface YC a zpět, bez podvariant, registrace s názvy, profil knobů, návrat
//    k presetu, uvolnění paměti.
// 2) CRefaceYCSynth přímo: ladění A4 po převzorkování 44,1 -> 48 kHz, pitch bend,
//    stopy (CC 102-110 = táhla) a vlna (CC 80) mění spektrum, kvantování CC podle
//    reface YC, rotary (CC 19, CC 1) rozdělí stereo, limit hlasů, sustain,
//    expression, program change = registrace, úrovně všech registrací, WAV
//    do složky z argumentu a zátěž CPU. S argumentem --cpu jen zátěž (polyfonie
//    překladem s jiným PICOFACEYC_MAX_VOICES, viz build_pico_test.sh).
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
#include "synth/refaceycsynth.h"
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
		{"reface YC", "refaceyc", nullptr, Create<CRefaceYCSynth>},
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
	// Čistý zvuk: jen stopa 8', vlna H, bez perkuse, vibrata, rotary, zkreslení a dozvuku
	void Clean(CRefaceYCSynth& YC)
	{
		const u8 Panel[][2] = {{80, 0}, {102, 0}, {103, 0}, {104, 127}, {105, 0}, {106, 0}, {107, 0}, {108, 0},
		                       {109, 0}, {110, 0}, {111, 0}, {77, 0}, {19, 0}, {18, 0}, {91, 0}};
		for (const auto& P : Panel)
			YC.HandleMIDIShortMessage(Msg(0xB0, P[0], P[1]));
	}

	// Korelace levého a pravého kanálu
	float StereoCorrelation(const std::vector<float>& Data)
	{
		double nLR = 0, nLL = 0, nRR = 0;
		for (size_t i = 0; i + 1 < Data.size(); i += 2)
		{
			nLR += Data[i] * Data[i + 1];
			nLL += Data[i] * Data[i];
			nRR += Data[i + 1] * Data[i + 1];
		}
		return nLL > 0 && nRR > 0 ? static_cast<float>(nLR / std::sqrt(nLL * nRR)) : 1.0f;
	}

	void MeasureCpu(CRefaceYCSynth& YC)
	{
		YC.SetPreset(1); // H Full Organ: všech 9 stop, rotary rychle, zkreslení, dozvuk
		YC.AllSoundOff();
		const double nIdle = CpuPerSecond(YC, 3);
		YC.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const double nOne = CpuPerSecond(YC, 3);
		const unsigned nVoices = CRefaceYCSynth::GetVoices();
		for (unsigned k = 1; k < nVoices; ++k)
			YC.HandleMIDIShortMessage(Msg(0x90, static_cast<u8>(24 + k), 100));
		Render(YC, SampleRate / 10);
		const double nAll = CpuPerSecond(YC, 5);
		printf("CPU (s per 1 s of audio, 48 kHz): idle %.4f, 1 voice %.4f, %u voices %.4f\n", nIdle, nOne,
		       YC.GetActiveVoices(), nAll);
		YC.AllSoundOff();
	}
}

int main(int argc, char** argv)
{
	static CConfig Config;
	const std::string Arg = argc > 1 ? argv[1] : "";

	if (Arg == "--cpu")
	{
		CRefaceYCSynth YC(SampleRate);
		CHECK(YC.Initialize(), "CRefaceYCSynth::Initialize");
		MeasureCpu(YC);
		return g_nErrors ? 1 : 0;
	}

	const std::string OutDir = Arg;
	const long long nBaseline = g_nLiveBytes;

	// 1) Přepínání v enginu Pico
	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
		CHECK(Pico.Initialize(), "Initialize");
		const long long nWithFake = g_nLiveBytes;

		CHECK(Pico.SetVariant(1), "SetVariant(reface YC)");
		CHECK(Pico.GetInstrument() == 1 && Pico.IsInstrumentReady(), "reface YC selected and ready");
		CHECK(g_nFakeAlive == 0, "fake instrument freed after switching to reface YC");
		CHECK(Pico.GetVariantCount() == 2, "variants: %zu (no sub-variants)", Pico.GetVariantCount());
		char Name[64];
		Pico.GetVariantName(Name, sizeof(Name));
		printf("variant after selecting reface YC: %s\n", Name);
		CHECK(!strcmp(Name, "reface YC"), "variant name '%s'", Name);
		CHECK(Pico.GetControllerProfile() == 1, "controller profile = index of reface YC in the table");
		const long long nBytes = g_nLiveBytes - nWithFake;
		printf("reface YC instrument: %lld B on the heap\n", nBytes);
		CHECK(nBytes > 0 && nBytes < 256 * 1024, "reface YC is small");

		const size_t nCount = Pico.GetPresetCount();
		for (size_t p = 0; p < nCount; ++p)
		{
			CHECK(Pico.SetPreset(p), "SetPreset(%zu)", p);
			char Preset[64];
			Pico.GetPresetName(Preset, sizeof(Preset));
			CHECK(strlen(Preset) > 0 && strlen(Preset) <= 16, "preset %zu has a short name '%s'", p, Preset);
			printf("  %2zu %s\n", p, Preset);
		}
		CHECK(nCount >= 10, "registrations: %zu", nCount);
		CHECK(!Pico.SetPreset(nCount), "preset out of range");

		Pico.SetPreset(0);
		Pico.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const float nPeak = [&] { float Buffer[512]; float n = 0; for (int k = 0; k < 100; ++k) { Pico.Render(Buffer, 256); for (float s : Buffer) n = std::fmax(n, std::fabs(s)); } return n; }();
		CHECK(nPeak > 0.02f && nPeak <= 1.0f, "note through Pico: peak %.3f", nPeak);
		Pico.AllSoundOff();

		CHECK(Pico.SetPreset(3), "preset 3");
		char Saved[64]; // ne std::string: jeho alokace by rušila počítadlo paměti
		Pico.GetPresetName(Saved, sizeof(Saved));
		CHECK(Pico.SetVariant(0), "SetVariant(fake)");
		CHECK(g_nLiveBytes == nWithFake, "reface YC memory freed after switching back: %lld B left", g_nLiveBytes - nWithFake);
		CHECK(Pico.SetVariant(1), "SetVariant(reface YC) again");
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, Saved), "preset restored: '%s' vs '%s'", Name, Saved);
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed with the engine: %lld B left", g_nLiveBytes - nBaseline);
	CHECK(g_nFakeAlive == 0, "no instrument left");

	// 2) Nástroj přímo
	CRefaceYCSynth YC(SampleRate);
	CHECK(YC.Initialize(), "CRefaceYCSynth::Initialize");
	printf("start: %s, %u voices\n", PresetName(YC).c_str(), CRefaceYCSynth::GetVoices());

	// Ladění A4 (engine 44,1 kHz, výstup 48 kHz) a pitch bend (±2 půltóny)
	{
		Clean(YC);
		std::vector<float> Data, Bent;
		YC.HandleMIDIShortMessage(Msg(0x90, 69, 100));
		Render(YC, SampleRate / 4);
		Render(YC, SampleRate, &Data);
		const float nHz = ZeroCrossHz(Data);
		YC.HandleMIDIShortMessage(Msg(0xE0, 0x7F, 0x7F));
		Render(YC, SampleRate / 4);
		Render(YC, SampleRate, &Bent);
		const float nBent = ZeroCrossHz(Bent);
		printf("A4: %.2f Hz, bend up: %.2f Hz\n", nHz, nBent);
		CHECK(std::fabs(nHz - 440.0f) < 1.0f, "A4 = %.2f Hz", nHz);
		CHECK(std::fabs(nBent - 493.88f) < 1.5f, "bend +2 semitones = %.2f Hz", nBent);
		YC.HandleMIDIShortMessage(Msg(0xE0, 0x00, 0x40));
		YC.HandleMIDIShortMessage(Msg(0x80, 69, 0));
		Render(YC, 4800);
		CHECK(YC.GetActiveVoices() == 0, "no voice after note off: %u", YC.GetActiveVoices());
		const float nTail = Render(YC, 4800);
		CHECK(nTail < 1e-3f, "silence after note off: %.5f", nTail);
	}

	// Kvantování CC jako reface YC: stopy 0-6, vlna 0-4, rotary 0-3, CC 1 = rotary
	{
		YC.HandleMIDIShortMessage(Msg(0xB0, 102, 18));
		CHECK(YC.GetFootage(0) == 0, "CC 102 = 18 -> 0, got %u", YC.GetFootage(0));
		YC.HandleMIDIShortMessage(Msg(0xB0, 102, 19));
		CHECK(YC.GetFootage(0) == 1, "CC 102 = 19 -> 1, got %u", YC.GetFootage(0));
		YC.HandleMIDIShortMessage(Msg(0xB0, 110, 110));
		CHECK(YC.GetFootage(8) == 6, "CC 110 = 110 -> 6, got %u", YC.GetFootage(8));
		YC.HandleMIDIShortMessage(Msg(0xB0, 80, 103));
		CHECK(YC.GetWave() == 4, "CC 80 = 103 -> wave Y, got %u", YC.GetWave());
		YC.HandleMIDIShortMessage(Msg(0xB0, 19, 33));
		CHECK(YC.GetRotarySpeed() == 1, "CC 19 = 33 -> stop, got %u", YC.GetRotarySpeed());
		YC.HandleMIDIShortMessage(Msg(0xB0, 1, 100));
		CHECK(YC.GetRotarySpeed() == 3, "CC 1 = 100 -> fast, got %u", YC.GetRotarySpeed());
		YC.HandleMIDIShortMessage(Msg(0xB0, 1, 0));
		CHECK(YC.GetRotarySpeed() == 2, "CC 1 = 0 -> slow, got %u", YC.GetRotarySpeed());
		Clean(YC);
	}

	// Stopy a vlna mění spektrum; rotary rozdělí stereo
	{
		std::vector<float> Sine, Full, Combo, Dry, Rotary;
		YC.HandleMIDIShortMessage(Msg(0x90, 57, 100));
		Render(YC, SampleRate / 10);
		Render(YC, SampleRate / 2, &Sine);
		for (u8 cc = 102; cc <= 110; ++cc)
			YC.HandleMIDIShortMessage(Msg(0xB0, cc, 127));
		Render(YC, SampleRate / 10);
		Render(YC, SampleRate / 2, &Full);
		printf("high-frequency energy 8' only: %.5f, all footages: %.5f\n", HighEnergy(Sine), HighEnergy(Full));
		CHECK(HighEnergy(Full) > HighEnergy(Sine) * 2.0f, "footage faders add harmonics");

		YC.HandleMIDIShortMessage(Msg(0xB0, 80, 60)); // vlna F
		Render(YC, SampleRate / 10);
		Render(YC, SampleRate / 2, &Combo);
		printf("high-frequency energy wave H: %.5f, wave F: %.5f\n", HighEnergy(Full), HighEnergy(Combo));
		CHECK(std::fabs(HighEnergy(Combo) - HighEnergy(Full)) > HighEnergy(Full) * 0.1f, "CC 80 changes the wave");

		Render(YC, SampleRate / 2, &Dry);
		YC.HandleMIDIShortMessage(Msg(0xB0, 19, 127)); // rotary rychle
		Render(YC, SampleRate * 2);
		Render(YC, SampleRate, &Rotary);
		printf("stereo correlation rotary off: %.3f, fast: %.3f\n", StereoCorrelation(Dry), StereoCorrelation(Rotary));
		CHECK(StereoCorrelation(Dry) > 0.999f && StereoCorrelation(Rotary) < 0.99f, "rotary makes stereo");

		const float nFull = Render(YC, 9600);
		YC.HandleMIDIShortMessage(Msg(0xB0, 11, 32));
		Render(YC, 480);
		const float nSoft = Render(YC, 9600);
		printf("expression 127: %.3f, 32: %.3f\n", nFull, nSoft);
		CHECK(nSoft < nFull * 0.4f, "CC 11 expression lowers the level");
		YC.HandleMIDIShortMessage(Msg(0xB0, 121, 0));
		const float nBack = Render(YC, 9600);
		CHECK(std::fabs(nBack - nFull) < nFull * 0.15f, "CC 121 restores expression: %.3f", nBack);
		YC.HandleMIDIShortMessage(Msg(0x80, 57, 0));
		YC.AllSoundOff();
		Clean(YC);
		Render(YC, SampleRate / 2);
	}

	// Limit hlasů: o 2 noty víc, znějí všechny hlasy; sustain drží
	{
		const unsigned nVoices = CRefaceYCSynth::GetVoices();
		for (unsigned n = 0; n < nVoices + 2; ++n)
			YC.HandleMIDIShortMessage(Msg(0x90, static_cast<u8>(30 + n), 100));
		Render(YC, 4800);
		printf("%u notes held: %u voices active\n", nVoices + 2, YC.GetActiveVoices());
		CHECK(YC.GetActiveVoices() == nVoices, "%u voices active, got %u", nVoices, YC.GetActiveVoices());
		YC.AllSoundOff();
		Render(YC, SampleRate / 2);

		YC.HandleMIDIShortMessage(Msg(0xB0, 64, 127));
		YC.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		Render(YC, 4800);
		YC.HandleMIDIShortMessage(Msg(0x80, 60, 0));
		const float nHeld = Render(YC, SampleRate / 2);
		YC.HandleMIDIShortMessage(Msg(0xB0, 64, 0));
		Render(YC, 4800);
		const float nReleased = Render(YC, 4800);
		printf("sustain: held %.3f, released %.5f\n", nHeld, nReleased);
		CHECK(nHeld > 0.01f && nReleased < 1e-3f, "CC 64 sustain");
	}

	// Program change = registrace ACRSynth
	{
		YC.HandleMIDIShortMessage(Msg(0xC0, 7));
		printf("program 7: %s (wave %u)\n", PresetName(YC).c_str(), YC.GetWave());
		CHECK(YC.GetPresetIndex() == 7 && YC.GetWave() == 1, "program 7 = V Combo");
		YC.HandleMIDIShortMessage(Msg(0xC0, 100));
		CHECK(YC.GetPresetIndex() == 7, "program out of range ignored");
	}

	// Úrovně akordu C-E-G-C všech registrací (bez NaN, s limiterem do 1)
	{
		bool bNaN = false;
		float nMin = 10.0f, nMax = 0.0f;
		std::vector<float> Peaks;
		for (size_t p = 0; p < YC.GetPresetCount(); ++p)
		{
			YC.SetPreset(p);
			YC.AllSoundOff();
			Render(YC, 2400);
			for (u8 n : {48, 52, 55, 60})
				YC.HandleMIDIShortMessage(Msg(0x90, n, 100));
			const float nPeak = Render(YC, SampleRate * 2, nullptr, &bNaN);
			for (u8 n : {48, 52, 55, 60})
				YC.HandleMIDIShortMessage(Msg(0x80, n, 0));
			Render(YC, SampleRate / 2, nullptr, &bNaN);
			printf("  %-16s chord peak %.3f\n", PresetName(YC).c_str(), nPeak);
			Peaks.push_back(nPeak);
			nMin = std::fmin(nMin, nPeak);
			nMax = std::fmax(nMax, nPeak);
		}
		std::sort(Peaks.begin(), Peaks.end());
		printf("chord peaks of %zu registrations: min %.3f, median %.3f, max %.3f\n", Peaks.size(), nMin,
		       Peaks[Peaks.size() / 2], nMax);
		CHECK(!bNaN, "no NaN");
		CHECK(nMax <= 1.0f && nMin > 0.05f, "chord levels %.3f .. %.3f", nMin, nMax);
		YC.AllSoundOff();
	}

	// WAV: několik registrací, krátká fráze
	if (!OutDir.empty())
	{
		for (size_t p : {0, 1, 4, 7, 10, 13})
		{
			YC.SetPreset(p);
			std::vector<float> Data;
			YC.AllSoundOff();
			const u8 Notes[] = {48, 55, 60, 64, 67, 72};
			for (unsigned k = 0; k < 6; ++k)
			{
				YC.HandleMIDIShortMessage(Msg(0x90, Notes[k], 100));
				Render(YC, SampleRate / 4, &Data);
			}
			Render(YC, SampleRate * 2, &Data);
			for (u8 n : Notes)
				YC.HandleMIDIShortMessage(Msg(0x80, n, 0));
			Render(YC, SampleRate, &Data);
			std::string File = std::string("yc_") + PresetName(YC);
			for (char& c : File)
				if (!isalnum(static_cast<unsigned char>(c)))
					c = '_';
			WriteWav(OutDir + "/" + File + ".wav", Data);
		}
	}

	MeasureCpu(YC);

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
