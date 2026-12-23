//
// pico_minimoog_test.cpp – host test enginu Pico se skutečným nástrojem Minimoog (PicoFaceMD)
//
// CPicoSynth s Minimoogem (přepnutí, 25 presetů, paměť) a nástroj přímo: ladění přes
// převzorkování 44,1 → 48 kHz (tón A-440 a nota A4), sledování kláves, mono s prioritou
// nejnižší noty, pitch bend, sustain, CC panelu, program change, úrovně 25 presetů,
// WAV (s argumentem <složka>) a zátěž.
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
#include "synth/minimoogsynth.h"
#include "moog/moog_params.h"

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
		{"Minimoog", "minimoog", nullptr, Create<CMinimoogSynth>},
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
	// Základní frekvence autokorelací v rozsahu nHz ± půl oktávy (nulové průchody
	// u flétny chytají 2. harmonickou); vrátí frekvenci a korelaci
	float AutocorrHz(const std::vector<float>& Data, float nHz, float& nCorr)
	{
		const int nMin = static_cast<int>(SampleRate / (nHz * 1.4142f));
		const int nMax = static_cast<int>(SampleRate / (nHz / 1.4142f));
		const int nLen = static_cast<int>(Data.size()) - nMax - 1;
		float nBest = -1.0f;
		int nLag = nMin;
		for (int L = nMin; L <= nMax; ++L)
		{
			double nXY = 0, nXX = 0, nYY = 0;
			for (int i = 0; i < nLen; ++i)
			{
				nXY += Data[i] * Data[i + L];
				nXX += Data[i] * Data[i];
				nYY += Data[i + L] * Data[i + L];
			}
			const float r = static_cast<float>(nXY / std::sqrt(nXX * nYY + 1e-20));
			if (r > nBest)
				nBest = r, nLag = L;
		}
		nCorr = nBest;
		return SampleRate / static_cast<float>(nLag);
	}

	// Výška držených not; nBend = pitch bend po stisku (AllSoundOff ho nuluje)
	float NoteHz(CMinimoogSynth& MD, std::initializer_list<u8> Notes, float nExpectHz, float& nCorr, u16 nBend = 8192)
	{
		MD.AllSoundOff();
		Render(MD, SampleRate / 10);
		for (u8 n : Notes)
		{
			MD.HandleMIDIShortMessage(Msg(0x90, n, 100));
			Render(MD, 480);
		}
		MD.HandleMIDIShortMessage(Msg(0xE0, nBend & 0x7F, nBend >> 7));
		Render(MD, SampleRate / 4);
		std::vector<float> Data, Mono;
		Render(MD, SampleRate / 4, &Data);
		for (size_t i = 0; i < Data.size(); i += 2)
			Mono.push_back(Data[i]);
		for (u8 n : Notes)
			MD.HandleMIDIShortMessage(Msg(0x80, n, 0));
		return AutocorrHz(Mono, nExpectHz, nCorr);
	}
}

int main(int argc, char** argv)
{
	static CConfig Config;
	const long long nBaseline = g_nLiveBytes;
	const std::string OutDir = argc > 1 ? argv[1] : "";

	// Pico: přepnutí, 25 presetů, paměť
	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
		CHECK(Pico.Initialize(), "Initialize");
		const long long nWithFake = g_nLiveBytes;
		CHECK(Pico.SetVariant(1) && Pico.IsInstrumentReady(), "Minimoog selected and ready");
		printf("Minimoog instrument: %lld B on the heap\n", g_nLiveBytes - nWithFake);
		CHECK(Pico.GetPresetCount() == 25, "25 presets, got %zu", Pico.GetPresetCount());
		char Name[64];
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "Fat Bass"), "start preset, got '%s'", Name);
		CHECK(Pico.SetPreset(24), "preset 24");
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "Shine On"), "preset 24 name, got '%s'", Name);
		Pico.HandleMIDIShortMessage(Msg(0x90, 48, 100));
		CHECK(Render(Pico, SampleRate / 4) > 0.01f, "note through Pico");
		CHECK(Pico.SetVariant(0), "back to fake");
		CHECK(g_nLiveBytes == nWithFake, "memory freed: %lld B left", g_nLiveBytes - nWithFake);
		CHECK(Pico.SetVariant(1), "Minimoog again");
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "Shine On"), "preset restored, got '%s'", Name);
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed: %lld B left", g_nLiveBytes - nBaseline);

	CMinimoogSynth MD(SampleRate);
	CHECK(MD.Initialize(), "CMinimoogSynth::Initialize");

	// Ladění: tón A-440 (CC 112) přes převzorkování, pak noty presetu Lead Solo
	{
		float nCorr;
		MD.SetPreset(1);
		MD.HandleMIDIShortMessage(Msg(0xB0, 112, 127));
		Render(MD, SampleRate / 4);
		std::vector<float> Data, Mono;
		Render(MD, SampleRate / 4, &Data);
		for (size_t i = 0; i < Data.size(); i += 2)
			Mono.push_back(Data[i]);
		const float nA440 = AutocorrHz(Mono, 440.0f, nCorr);
		MD.HandleMIDIShortMessage(Msg(0xB0, 112, 0));
		printf("A-440 tone: %.2f Hz (correlation %.3f)\n", nA440, nCorr);
		CHECK(std::fabs(nA440 - 440.0f) < 4.0f && nCorr > 0.9f, "A-440 tone");

		// Lead Solo má glide: vypnout (CC 65), jinak se měří během klouzání
		MD.HandleMIDIShortMessage(Msg(0xB0, 65, 0));
		char Name[32];
		MD.GetPresetName(Name, sizeof(Name));
		const float nA3 = NoteHz(MD, {57}, 220.0f, nCorr);
		const float nA4 = NoteHz(MD, {69}, nA3 * 2.0f, nCorr);
		printf("%s: A3 %.2f Hz, A4 %.2f Hz, ratio %.3f (correlation %.3f)\n", Name, nA3, nA4, nA4 / nA3, nCorr);
		CHECK(std::fabs(nA4 / nA3 - 2.0f) < 0.04f, "keyboard tracking one octave");

		// Mono, priorita nejnižší noty: držet 60 a přidat 48 = výška 48; držet 48 a přidat 60 = 48
		const float nLow = NoteHz(MD, {48}, nA3 * 0.5f * 1.189f, nCorr);
		const float nHiLo = NoteHz(MD, {60, 48}, nLow, nCorr);
		const float nLoHi = NoteHz(MD, {48, 60}, nLow, nCorr);
		printf("mono: C3 %.2f Hz, C4 then C3 %.2f Hz, C3 then C4 %.2f Hz\n", nLow, nHiLo, nLoHi);
		CHECK(std::fabs(nHiLo / nLow - 1.0f) < 0.02f && std::fabs(nLoHi / nLow - 1.0f) < 0.02f, "lowest note priority");

		// Pitch bend nahoru na doraz = +2 půltóny (výchozí Bend)
		const float nBent = NoteHz(MD, {57}, nA3 * 1.122f, nCorr, 16383);
		MD.HandleMIDIShortMessage(Msg(0xE0, 0x00, 0x40));
		printf("pitch bend +max: %.2f Hz, ratio %.3f\n", nBent, nBent / nA3);
		CHECK(std::fabs(nBent / nA3 - 1.1225f) < 0.02f, "pitch bend +2 semitones");
	}

	// CC panelu a program change
	{
		MD.HandleMIDIShortMessage(Msg(0xB0, 74, 0));
		const float nClosed = MD.GetParameter(MOOG_CUTOFF);
		MD.HandleMIDIShortMessage(Msg(0xB0, 74, 127));
		CHECK(nClosed < 0.01f && MD.GetParameter(MOOG_CUTOFF) > 0.99f, "CC 74 = cutoff");
		MD.HandleMIDIShortMessage(Msg(0xB0, 70, 64));
		CHECK(std::fabs(MD.GetParameter(MOOG_DRIVE) - 64 / 127.0f) < 0.01f, "CC 70 = drive");
		MD.HandleMIDIShortMessage(Msg(0xC0, 26));
		CHECK(MD.GetPresetIndex() == 1, "PC 26 mod 25 = preset 1, got %zu", MD.GetPresetIndex());
	}

	// Sustain: puštěná klávesa zní dál pod pedálem
	{
		MD.SetPreset(5); // Flute: plná kontura hlasitosti
		MD.AllSoundOff();
		Render(MD, SampleRate / 2);
		MD.HandleMIDIShortMessage(Msg(0xB0, 64, 127));
		MD.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		Render(MD, SampleRate / 4);
		MD.HandleMIDIShortMessage(Msg(0x80, 60, 0));
		Render(MD, SampleRate / 2);
		const float nHeld = Render(MD, SampleRate / 10);
		MD.HandleMIDIShortMessage(Msg(0xB0, 64, 0));
		Render(MD, SampleRate * 2);
		const float nAfter = Render(MD, SampleRate / 10);
		printf("sustain: held %.3f, after pedal up %.4f\n", nHeld, nAfter);
		CHECK(nHeld > 0.05f && nAfter < nHeld * 0.1f, "CC 64 sustain");
	}

	// Úrovně: C3 0,5 s všech 25 presetů
	{
		bool bNaN = false;
		std::vector<float> Peaks;
		for (size_t p = 0; p < MD.GetPresetCount(); ++p)
		{
			MD.SetPreset(p);
			MD.AllSoundOff();
			Render(MD, SampleRate / 10, nullptr, &bNaN);
			MD.HandleMIDIShortMessage(Msg(0x90, 48, 100));
			const float nPeak = Render(MD, SampleRate, nullptr, &bNaN);
			MD.HandleMIDIShortMessage(Msg(0x80, 48, 0));
			Render(MD, SampleRate / 2, nullptr, &bNaN);
			char Name[32];
			MD.GetPresetName(Name, sizeof(Name));
			printf("preset %2zu %-14s peak %.3f\n", p, Name, nPeak);
			Peaks.push_back(nPeak);
		}
		std::vector<float> Sorted = Peaks;
		std::sort(Sorted.begin(), Sorted.end());
		printf("note peaks of 25 presets: min %.3f, median %.3f, max %.3f\n", Sorted.front(), Sorted[Sorted.size() / 2],
		       Sorted.back());
		CHECK(!bNaN && Sorted.back() <= 1.0f, "no NaN, limited");
		CHECK(Sorted[Sorted.size() / 2] > 0.1f, "presets sound");
	}

	if (!OutDir.empty())
	{
		const u8 Phrase[] = {36, 36, 48, 36, 43, 46, 48, 36};
		for (size_t p : {0, 1, 2, 3, 18})
		{
			MD.SetPreset(p);
			MD.AllSoundOff();
			std::vector<float> Data;
			for (u8 n : Phrase)
			{
				MD.HandleMIDIShortMessage(Msg(0x90, p == 1 || p == 3 ? n + 24 : n, 100));
				Render(MD, SampleRate / 5, &Data);
				MD.HandleMIDIShortMessage(Msg(0x80, p == 1 || p == 3 ? n + 24 : n, 0));
				Render(MD, SampleRate / 20, &Data);
			}
			Render(MD, SampleRate, &Data);
			char Name[32], Path[256];
			MD.GetPresetName(Name, sizeof(Name));
			for (char* c = Name; *c; ++c)
				if (*c == ' ')
					*c = '_';
			snprintf(Path, sizeof(Path), "%s/minimoog_%s.wav", OutDir.c_str(), Name);
			WriteWav(Path, Data);
		}
	}

	// Zátěž: držená nota (mono = jeden hlas), suchý preset a preset s efekty
	for (size_t p : {0, 24})
	{
		MD.SetPreset(p);
		MD.AllSoundOff();
		Render(MD, SampleRate / 2);
		const double nIdle = CpuPerSecond(MD, 2);
		MD.HandleMIDIShortMessage(Msg(0x90, 48, 100));
		const double nNote = CpuPerSecond(MD, 3);
		MD.HandleMIDIShortMessage(Msg(0x80, 48, 0));
		printf("CPU (s per 1 s of audio, 48 kHz, %s): idle %.4f, note %.4f\n", PresetName(MD).c_str(), nIdle, nNote);
	}

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
