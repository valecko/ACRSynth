//
// pico_juno_test.cpp – host test enginu Pico se skutečným nástrojem Juno-60
//
// 1) CPicoSynth s tabulkou {falešný nástroj, skutečný CJuno60Synth}: přepnutí na
//    Juno-60 a zpět, bez variant, 56 presetů „11 Strings 1“, profil knobů,
//    návrat k poslednímu presetu, uvolnění paměti (operator new).
// 2) CJuno60Synth přímo: ladění A4, limit 6 hlasů (8 not -> 6 znějí), ticho po
//    note off, knoby (CC 74 cutoff, CC 93 chorus), expression, úrovně akordu
//    všech 56 patchů (bez NaN, bez clippingu), WAV do složky z argumentu
//    a zátěž CPU (s CPU na 1 s zvuku: ticho, 1 nota, 6 hlasů s chorusem).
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
#include "synth/juno60synth.h"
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
		{"Juno-60", "juno60", nullptr, Create<CJuno60Synth>},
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

int main(int argc, char** argv)
{
	static CConfig Config;
	const std::string OutDir = argc > 1 ? argv[1] : "";
	const long long nBaseline = g_nLiveBytes;

	// 1) Přepínání v enginu Pico
	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
		CHECK(Pico.Initialize(), "Initialize");
		const long long nWithFake = g_nLiveBytes;

		CHECK(Pico.SetVariant(1), "SetVariant(Juno-60)");
		CHECK(Pico.GetInstrument() == 1 && Pico.IsInstrumentReady(), "Juno-60 selected and ready");
		CHECK(g_nFakeAlive == 0, "fake instrument freed after switching to Juno-60");
		CHECK(Pico.GetVariantCount() == 2, "variants: %zu (no sub-variants)", Pico.GetVariantCount());
		char Name[64];
		Pico.GetVariantName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "Juno-60"), "variant name '%s'", Name);
		CHECK(Pico.GetPresetCount() == 56, "presets: %zu", Pico.GetPresetCount());
		CHECK(Pico.GetControllerProfile() == 1, "controller profile = index of Juno-60 in the table");
		const long long nJunoBytes = g_nLiveBytes - nWithFake;
		printf("Juno-60 instrument: %lld B on the heap\n", nJunoBytes);
		CHECK(nJunoBytes > 0 && nJunoBytes < 64 * 1024, "Juno-60 is small");

		for (size_t i = 0; i < Pico.GetPresetCount(); ++i)
		{
			CHECK(Pico.SetPreset(i), "SetPreset(%zu)", i);
			Pico.GetPresetName(Name, sizeof(Name));
			char Expected[3] = {static_cast<char>('1' + i / 8), static_cast<char>('1' + i % 8), 0};
			CHECK(!strncmp(Name, Expected, 2) && Name[2] == ' ' && strlen(Name) > 4, "preset %zu name '%s'", i, Name);
			if (i == 0 || i == 55)
				printf("preset %zu: %s\n", i, Name);
		}
		CHECK(!Pico.SetPreset(56), "preset out of range");

		CHECK(Pico.SetPreset(6), "Brass");
		Pico.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const float nPeak = [&] { float Buffer[512]; float n = 0; for (int k = 0; k < 100; ++k) { Pico.Render(Buffer, 256); for (float s : Buffer) n = std::fmax(n, std::fabs(s)); } return n; }();
		CHECK(nPeak > 0.02f && nPeak <= 1.0f, "note through Pico: peak %.3f", nPeak);
		Pico.AllSoundOff();

		CHECK(Pico.SetPreset(20), "preset 20");
		char Saved[64]; // ne std::string: jeho alokace by rušila počítadlo paměti
		Pico.GetPresetName(Saved, sizeof(Saved));
		CHECK(Pico.SetVariant(0), "SetVariant(fake)");
		CHECK(g_nLiveBytes == nWithFake, "Juno-60 memory freed after switching back: %lld B left", g_nLiveBytes - nWithFake);
		CHECK(Pico.SetVariant(1), "SetVariant(Juno-60) again");
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, Saved), "preset restored: '%s' vs '%s'", Name, Saved);
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed with the engine: %lld B left", g_nLiveBytes - nBaseline);
	CHECK(g_nFakeAlive == 0, "no instrument left");

	// 2) Nástroj přímo
	CJuno60Synth Juno(SampleRate);
	CHECK(Juno.Initialize(), "CJuno60Synth::Initialize");
	CHECK(PresetName(Juno) == "11 Strings 1", "first preset '%s'", PresetName(Juno).c_str());

	// Ladění: Organ 2 (14), A4 – úroveň a kmitočet ze záznamu
	{
		std::vector<float> Data;
		Juno.HandleMIDIShortMessage(Msg(0xC0, 4));
		CHECK(PresetName(Juno) == "15 Organ 2", "program change 4 -> '%s'", PresetName(Juno).c_str());
		// jen pila 8' bez sub, šumu, LFO a chorusu, filtr otevřený
		const u8 Panel[][2] = {{93, 0}, {21, 64}, {25, 127}, {26, 0}, {27, 0}, {29, 0}, {22, 0}, {85, 0},
		                       {30, 0}, {31, 0}, {86, 0}};
		for (const auto& P : Panel)
			Juno.HandleMIDIShortMessage(Msg(0xB0, P[0], P[1]));
		Juno.HandleMIDIShortMessage(Msg(0xB0, 74, 127)); // filtr otevřený
		Juno.HandleMIDIShortMessage(Msg(0xB0, 71, 0));
		Juno.HandleMIDIShortMessage(Msg(0x90, 69, 100));
		Render(Juno, SampleRate / 2);
		Render(Juno, SampleRate, &Data);
		const float nHz = ZeroCrossHz(Data);
		printf("A4 (Organ 2, open filter): %.2f Hz\n", nHz);
		CHECK(std::fabs(nHz - 440.0f) < 2.0f, "A4 = %.2f Hz", nHz);
		Juno.HandleMIDIShortMessage(Msg(0x80, 69, 0));
		Juno.AllSoundOff();
	}

	// Limit hlasů: 8 not -> 6 znějí
	Juno.SetPreset(0);
	for (u8 n = 0; n < 8; ++n)
		Juno.HandleMIDIShortMessage(Msg(0x90, 48 + n * 3, 100));
	Render(Juno, 4800);
	printf("8 notes held: %u voices active\n", Juno.GetActiveVoices());
	CHECK(Juno.GetActiveVoices() == 6, "6 voices active, got %u", Juno.GetActiveVoices());
	for (u8 n = 0; n < 8; ++n)
		Juno.HandleMIDIShortMessage(Msg(0x80, 48 + n * 3, 0));
	Render(Juno, SampleRate * 25); // Strings 1: release + chorus
	CHECK(Juno.GetActiveVoices() == 0, "no voice left after note off: %u", Juno.GetActiveVoices());
	{
		const float nTail = Render(Juno, 4800);
		CHECK(nTail < 1e-3f, "silence after note off: %.5f", nTail);
	}

	// Knoby: CC 74 (cutoff) mění jas, CC 93 chorus mění šířku sterea; CC 11 expression
	{
		Juno.HandleMIDIShortMessage(Msg(0xC0, 6)); // Brass
		Juno.HandleMIDIShortMessage(Msg(0xB0, 31, 0)); // bez obálky VCF: jas určuje jen cutoff
		std::vector<float> Dark, Bright;
		Juno.HandleMIDIShortMessage(Msg(0xB0, 74, 10));
		Juno.HandleMIDIShortMessage(Msg(0x90, 48, 100));
		Render(Juno, SampleRate / 2, &Dark);
		Juno.HandleMIDIShortMessage(Msg(0x80, 48, 0));
		Juno.AllSoundOff();
		Juno.HandleMIDIShortMessage(Msg(0xB0, 74, 110));
		Juno.HandleMIDIShortMessage(Msg(0x90, 48, 100));
		Render(Juno, SampleRate / 2, &Bright);
		printf("high-frequency energy CC74=10: %.5f, CC74=110: %.5f\n", HighEnergy(Dark), HighEnergy(Bright));
		CHECK(HighEnergy(Bright) > HighEnergy(Dark) * 3.0f, "CC 74 opens the filter");

		const float nFull = Render(Juno, 9600);
		Juno.HandleMIDIShortMessage(Msg(0xB0, 11, 32));
		Render(Juno, 480);
		const float nSoft = Render(Juno, 9600);
		printf("expression 127: %.3f, 32: %.3f\n", nFull, nSoft);
		CHECK(nSoft < nFull * 0.4f, "CC 11 expression lowers the level");
		Juno.HandleMIDIShortMessage(Msg(0xB0, 121, 0)); // reset controllers -> expression 127
		Juno.HandleMIDIShortMessage(Msg(0x80, 48, 0));
		Juno.AllSoundOff();
	}

	// Chorus: Strings 1 má chorus, kanály se liší; bez chorusu jsou shodné
	{
		Juno.HandleMIDIShortMessage(Msg(0xC0, 0));
		auto StereoDiff = [&](u8 nChorus) {
			std::vector<float> Data;
			Juno.HandleMIDIShortMessage(Msg(0xB0, 93, nChorus));
			Juno.HandleMIDIShortMessage(Msg(0x90, 60, 100));
			Render(Juno, SampleRate / 2, &Data);
			Juno.HandleMIDIShortMessage(Msg(0x80, 60, 0));
			Juno.AllSoundOff();
			double nDiff = 0.0, nSum = 0.0;
			for (size_t i = 0; i < Data.size(); i += 2)
			{
				nDiff += std::fabs(Data[i] - Data[i + 1]);
				nSum += std::fabs(Data[i]);
			}
			return nSum > 0.0 ? nDiff / nSum : 0.0;
		};
		const double nOff = StereoDiff(0), nTwo = StereoDiff(80);
		printf("L-R difference chorus off: %.3f, chorus II: %.3f\n", nOff, nTwo);
		CHECK(nOff < 0.01 && nTwo > 0.1, "CC 93 switches the chorus");
	}

	// Úrovně akordu C-E-G-C všech 56 patchů (bez NaN, s limiterem do 1); nejtišší je
	// Space Sound 2 (VCA 0,2, attack 3 s)
	{
		std::vector<float> Peaks;
		bool bNaN = false;
		for (u8 p = 0; p < 56; ++p)
		{
			Juno.HandleMIDIShortMessage(Msg(0xC0, p));
			Juno.AllSoundOff();
			Render(Juno, 2400);
			for (u8 n : {48, 52, 55, 60})
				Juno.HandleMIDIShortMessage(Msg(0x90, n, 100));
			const float nPeak = Render(Juno, SampleRate * 7 / 2, nullptr, &bNaN); // attack až 3 s
			for (u8 n : {48, 52, 55, 60})
				Juno.HandleMIDIShortMessage(Msg(0x80, n, 0));
			Render(Juno, SampleRate / 2, nullptr, &bNaN);
			Peaks.push_back(nPeak);
			CHECK(nPeak > 0.002f, "patch %u (%s) is silent: %.4f", p, PresetName(Juno).c_str(), nPeak);
		}
		Juno.AllSoundOff();
		CHECK(!bNaN, "no NaN in any patch");
		std::vector<float> Sorted = Peaks;
		std::sort(Sorted.begin(), Sorted.end());
		printf("chord peaks of 56 patches: min %.3f, median %.3f, max %.3f\n", Sorted.front(), Sorted[28], Sorted.back());
		CHECK(Sorted.back() <= 1.0f, "no clipping");
	}

	// WAV: několik patchů, krátká fráze
	if (!OutDir.empty())
	{
		const struct { u8 nProgram; const char* pFile; } Wavs[] = {
			{0, "juno_11_strings1"}, {6, "juno_17_brass"}, {16, "juno_31_bass1"},
			{39, "juno_58_pwm_chorus"}, {55, "juno_78_synth_drum"}};
		for (const auto& W : Wavs)
		{
			std::vector<float> Data;
			Juno.HandleMIDIShortMessage(Msg(0xC0, W.nProgram));
			Juno.AllSoundOff();
			const u8 Notes[] = {48, 55, 60, 64, 67, 72};
			for (unsigned k = 0; k < 6; ++k)
			{
				Juno.HandleMIDIShortMessage(Msg(0x90, Notes[k], 100));
				Render(Juno, SampleRate / 4, &Data);
			}
			Render(Juno, SampleRate, &Data);
			for (u8 n : Notes)
				Juno.HandleMIDIShortMessage(Msg(0x80, n, 0));
			Render(Juno, SampleRate * 2, &Data);
			WriteWav(OutDir + "/" + W.pFile + ".wav", Data);
		}
	}

	// Zátěž CPU (s na 1 s zvuku): ticho, 1 nota, 6 hlasů s chorusem I+II
	{
		Juno.HandleMIDIShortMessage(Msg(0xC0, 0));
		Juno.AllSoundOff();
		Juno.HandleMIDIShortMessage(Msg(0xB0, 93, 127));
		const double nIdle = CpuPerSecond(Juno, 5);
		Juno.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const double nOne = CpuPerSecond(Juno, 5);
		for (u8 n : {48, 52, 55, 64, 67})
			Juno.HandleMIDIShortMessage(Msg(0x90, n, 100));
		const double nSix = CpuPerSecond(Juno, 10);
		printf("CPU (s per 1 s of audio, 48 kHz): idle %.4f, 1 voice %.4f, %u voices %.4f\n", nIdle, nOne,
		       Juno.GetActiveVoices(), nSix);
		Juno.AllSoundOff();
	}

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
