//
// pico_refacecp_test.cpp – host test enginu Pico se skutečným nástrojem reface CP
//
//   pico_refacecp_test [<složka sad> [<složka WAV>]]
//
// <složka sad> = výstup tests/pico/make_refacecp_sets.py (Rd_II.bin … CP.bin),
// f_open ji mapuje na SD:refacecp/. Bez ní hraje jen Rd I (vzorky mda-lv2).
// 1) CPicoSynth s tabulkou {falešný nástroj, skutečný CRefaceCPSynth}: přepnutí
//    a zpět, bez variant, 16 presetů, profil knobů, návrat k presetu, paměť.
// 2) CRefaceCPSynth přímo: počet sad, typ piana (bez sady Rd I), ladění A4 všech
//    typů, limit hlasů, velocity, sustain, efekty (chorus, tremolo, delay, dozvuk,
//    drive), expression, CC 74 treble, úrovně akordu všech presetů (bez NaN),
//    WAV do druhé složky a zátěž CPU.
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
#include "synth/refacecpsynth.h"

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

// SD karta = složka sad z příkazové řádky ("SD:refacecp/x" -> <složka>/x)
static char g_SetDir[256] = "";

FRESULT f_open(FIL* fp, const char* path, BYTE)
{
	const char* pPrefix = "SD:refacecp/";
	if (!g_SetDir[0] || strncmp(path, pPrefix, strlen(pPrefix)))
		return FR_NO_FILE;
	char Host[512];
	snprintf(Host, sizeof(Host), "%s/%s", g_SetDir, path + strlen(pPrefix));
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
		{"reface CP", "refacecp", nullptr, Create<CRefaceCPSynth>},
	};

	constexpr unsigned SampleRate = 48000;
	constexpr size_t PresetCount = 16;
	const char* const TypeNames[6] = {"Rd I", "Rd II", "Wr", "Clv", "Piano", "CP"};

	u32 Msg(u8 nStatus, u8 nData1, u8 nData2 = 0) { return nStatus | (nData1 << 8) | (nData2 << 16); }

	// Render do vektoru (prokládané stereo); vrací špičku, hlídá NaN
	float Render(CSynthBase& Synth, size_t nFrames, std::vector<float>* pOut = nullptr, bool* pNaN = nullptr)
	{
		float Buffer[240 * 2];
		float nPeak = 0.0f;
		for (size_t nDone = 0; nDone < nFrames; nDone += 240)
		{
			Synth.Render(Buffer, 240);
			for (float n : Buffer)
			{
				if (std::isnan(n) && pNaN)
					*pNaN = true;
				nPeak = std::fmax(nPeak, std::fabs(n));
			}
			if (pOut)
				pOut->insert(pOut->end(), Buffer, Buffer + 480);
		}
		return nPeak;
	}

	// Základní kmitočet autokorelací (mono, okno 8192 vzorků od začátku dat) v rozsahu
	// nMinHz-nMaxHz; *pCorrelation = normovaná autokorelace na nalezené periodě
	float PitchHz(const std::vector<float>& Data, float nMinHz, float nMaxHz, double* pCorrelation)
	{
		std::vector<float> Mono;
		for (size_t i = 0; i + 1 < Data.size() && Mono.size() < 8192; i += 2)
			Mono.push_back(Data[i] + Data[i + 1]);
		const int nMinLag = static_cast<int>(SampleRate / nMaxHz), nMaxLag = static_cast<int>(SampleRate / nMinHz) + 1;
		const int nLen = static_cast<int>(Mono.size()) - nMaxLag - 1;
		std::vector<double> R(nMaxLag + 2, 0.0);
		for (int nLag = nMinLag - 1; nLag <= nMaxLag + 1; ++nLag)
		{
			double nSum = 0.0, nE1 = 0.0, nE2 = 0.0;
			for (int i = 0; i < nLen; ++i)
			{
				nSum += Mono[i] * Mono[i + nLag];
				nE1 += Mono[i] * Mono[i];
				nE2 += Mono[i + nLag] * Mono[i + nLag];
			}
			R[nLag] = nSum / std::sqrt(nE1 * nE2 + 1e-20);
		}
		int nBest = nMinLag;
		for (int nLag = nMinLag; nLag <= nMaxLag; ++nLag)
			if (R[nLag] > R[nBest])
				nBest = nLag;
		const double a = R[nBest - 1], b = R[nBest], c = R[nBest + 1];
		const double nShift = (a - 2 * b + c) != 0.0 ? 0.5 * (a - c) / (a - 2 * b + c) : 0.0;
		*pCorrelation = b;
		return static_cast<float>(SampleRate / (nBest + nShift));
	}

	// Energie vysokých kmitočtů: střední absolutní první diference (levý kanál)
	float HighEnergy(const std::vector<float>& Data)
	{
		double nDiff = 0.0;
		for (size_t i = 2; i < Data.size(); i += 2)
			nDiff += std::fabs(Data[i] - Data[i - 2]);
		return static_cast<float>(nDiff / (Data.size() / 2));
	}

	double Rms(const std::vector<float>& Data, size_t nFrom = 0)
	{
		double nSum = 0.0;
		for (size_t i = nFrom; i < Data.size(); ++i)
			nSum += Data[i] * Data[i];
		return Data.size() > nFrom ? std::sqrt(nSum / (Data.size() - nFrom)) : 0.0;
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

	// Rozdíl kanálů vůči úrovni (0 = mono)
	double StereoDiff(const std::vector<float>& Data)
	{
		double nDiff = 0.0, nSum = 0.0;
		for (size_t i = 0; i < Data.size(); i += 2)
		{
			nDiff += std::fabs(Data[i] - Data[i + 1]);
			nSum += std::fabs(Data[i]) + std::fabs(Data[i + 1]);
		}
		return nSum > 0.0 ? 2.0 * nDiff / nSum : 0.0;
	}

	// Jedna nota z čistého typu (preset 0-5, bez dozvuku), data od začátku
	std::vector<float> PlayNote(CRefaceCPSynth& CP, u8 nNote, u8 nVelocity, size_t nFrames, bool bRelease = true)
	{
		std::vector<float> Data;
		CP.HandleMIDIShortMessage(Msg(0x90, nNote, nVelocity));
		Render(CP, nFrames, &Data);
		if (bRelease)
		{
			CP.HandleMIDIShortMessage(Msg(0x80, nNote, 0));
			Render(CP, SampleRate / 2);
			CP.AllSoundOff();
		}
		return Data;
	}
}

int main(int argc, char** argv)
{
	static CConfig Config;
	if (argc > 1)
		snprintf(g_SetDir, sizeof(g_SetDir), "%s", argv[1]);
	const std::string OutDir = argc > 2 ? argv[2] : "";
	const bool bSets = g_SetDir[0] != 0;
	printf("== reface CP %s\n", bSets ? "with sample sets" : "without sample sets (Rd I only)");
	const long long nBaseline = g_nLiveBytes;

	// 1) Přepínání v enginu Pico
	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
		CHECK(Pico.Initialize(), "Initialize");
		const long long nWithFake = g_nLiveBytes;

		CHECK(Pico.SetVariant(1), "SetVariant(reface CP)");
		CHECK(Pico.GetInstrument() == 1 && Pico.IsInstrumentReady(), "reface CP selected and ready");
		CHECK(g_nFakeAlive == 0, "fake instrument freed after switching to reface CP");
		CHECK(Pico.GetVariantCount() == 2, "variants: %zu (no sub-variants)", Pico.GetVariantCount());
		char Name[64];
		Pico.GetVariantName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "reface CP"), "variant name '%s'", Name);
		CHECK(Pico.GetPresetCount() == PresetCount, "presets: %zu", Pico.GetPresetCount());
		CHECK(Pico.GetControllerProfile() == 1, "controller profile = index of reface CP in the table");
		const long long nBytes = g_nLiveBytes - nWithFake;
		printf("reface CP instrument: %lld B on the heap\n", nBytes);
		CHECK(nBytes > 0 && nBytes < (bSets ? 4 : 1) * 1024 * 1024, "reface CP heap size");

		for (size_t i = 0; i < Pico.GetPresetCount(); ++i)
		{
			CHECK(Pico.SetPreset(i), "SetPreset(%zu)", i);
			Pico.GetPresetName(Name, sizeof(Name));
			CHECK(strlen(Name) > 1 && strlen(Name) <= 15, "preset %zu name '%s'", i, Name);
			if (i < 6)
				CHECK(!strcmp(Name, TypeNames[i]), "preset %zu = type %s, got '%s'", i, TypeNames[i], Name);
			printf("preset %zu: %s\n", i, Name);
		}
		CHECK(!Pico.SetPreset(PresetCount), "preset out of range");

		CHECK(Pico.SetPreset(0), "Rd I");
		Pico.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const float nPeak = [&] { float Buffer[512]; float n = 0; for (int k = 0; k < 100; ++k) { Pico.Render(Buffer, 256); for (float s : Buffer) n = std::fmax(n, std::fabs(s)); } return n; }();
		CHECK(nPeak > 0.02f && nPeak <= 1.0f, "note through Pico: peak %.3f", nPeak);
		Pico.AllSoundOff();

		CHECK(Pico.SetPreset(9), "preset 9");
		char Saved[64]; // ne std::string: jeho alokace by rušila počítadlo paměti
		Pico.GetPresetName(Saved, sizeof(Saved));
		CHECK(Pico.SetVariant(0), "SetVariant(fake)");
		CHECK(g_nLiveBytes == nWithFake, "reface CP memory freed after switching back: %lld B left", g_nLiveBytes - nWithFake);
		CHECK(Pico.SetVariant(1), "SetVariant(reface CP) again");
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, Saved), "preset restored: '%s' vs '%s'", Name, Saved);
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed with the engine: %lld B left", g_nLiveBytes - nBaseline);
	CHECK(g_nFakeAlive == 0, "no instrument left");

	// 2) Nástroj přímo
	CRefaceCPSynth CP(SampleRate);
	CHECK(CP.Initialize(), "CRefaceCPSynth::Initialize");
	CHECK(CP.GetLoadedSets() == (bSets ? 5u : 0u), "sample sets loaded: %u", CP.GetLoadedSets());
	CHECK(PresetName(CP) == "Rd I", "first preset '%s'", PresetName(CP).c_str());
	printf("voices: %u\n", CP.GetVoices());

	// Typy piana: preset 0-5 hraje svůj typ (bez sady Rd I), CC 80 přepíná zóny; A4 (velocity 64)
	for (unsigned t = 0; t < 6; ++t)
	{
		CP.SetPreset(t);
		const char* pExpected = bSets ? TypeNames[t] : "Rd I";
		CHECK(!strcmp(CP.GetTypeName(), pExpected), "preset %u plays %s, got %s", t, pExpected, CP.GetTypeName());
		CP.HandleMIDIShortMessage(Msg(0xB0, 91, 0)); // bez dozvuku
		std::vector<float> Data = PlayNote(CP, 69, 64, SampleRate / 2);
		const std::vector<float> Steady(Data.begin() + SampleRate / 5 * 2, Data.end());
		// ±1,5 půltónu kolem 440 Hz (clavinet má slabý základní tón, širší rozsah najde
		// jinou periodu); vysoká autokorelace = signál je na této periodě periodický
		// Vzorky clavinetu (A3, A4 aj.) mají složku o oktávu níž (data PicoFaceCP), periodické
		// jsou až na 220 Hz – pak se ladění měří tam
		double nCorrelation = 0.0;
		float nHz = PitchHz(Steady, 404.0f, 480.0f, &nCorrelation);
		float nTarget = 440.0f;
		if (nCorrelation < 0.9)
		{
			nHz = PitchHz(Steady, 202.0f, 240.0f, &nCorrelation);
			nTarget = 220.0f;
		}
		const float nCents = 1200.0f * std::log2(nHz / nTarget);
		printf("%-5s A4: %.2f Hz (%+.1f cents, correlation %.3f%s), peak %.3f\n", TypeNames[t], nHz, nCents,
		       nCorrelation, nTarget < 440.0f ? ", periodic an octave below" : "",
		       *std::max_element(Data.begin(), Data.end()));
		CHECK(std::fabs(nCents) < 30.0f && nCorrelation > 0.9, "%s A4 = %.2f Hz, correlation %.3f", TypeNames[t], nHz,
		      nCorrelation);
		if (!bSets && t)
			break; // bez sad jsou typy 1-5 stejné jako Rd I
	}
	{
		CP.SetPreset(0);
		const u8 Zones[6] = {0, 30, 50, 70, 100, 127};
		for (unsigned t = 0; t < 6; ++t)
		{
			CP.HandleMIDIShortMessage(Msg(0xB0, 80, Zones[t]));
			const char* pExpected = bSets ? TypeNames[t] : "Rd I";
			CHECK(!strcmp(CP.GetTypeName(), pExpected), "CC 80 = %u -> %s, got %s", Zones[t], pExpected, CP.GetTypeName());
		}
	}

	// Limit hlasů (výchozí refacecp_voices) a ticho po note off
	{
		CP.SetPreset(0);
		for (u8 n = 0; n < 70; ++n)
			CP.HandleMIDIShortMessage(Msg(0x90, 30 + n, 100));
		Render(CP, 4800);
		printf("70 notes held: %u voices active\n", CP.GetActiveVoices());
		CHECK(CP.GetActiveVoices() == CP.GetVoices(), "%u voices active, got %u", CP.GetVoices(), CP.GetActiveVoices());
		for (u8 n = 0; n < 70; ++n)
			CP.HandleMIDIShortMessage(Msg(0x80, 30 + n, 0));
		Render(CP, SampleRate * 3);
		CHECK(CP.GetActiveVoices() == 0, "no voice left after note off: %u", CP.GetActiveVoices());
		Render(CP, SampleRate * 2); // dozvuk
		const float nTail = Render(CP, 4800);
		CHECK(nTail < 1e-3f, "silence after note off: %.5f", nTail);
		CHECK(!CP.IsActive() || nTail < 1e-4f, "IsActive after silence");
	}

	// Velocity a sustain
	{
		CP.SetPreset(0);
		const std::vector<float> Soft = PlayNote(CP, 60, 30, SampleRate / 4);
		const std::vector<float> Loud = PlayNote(CP, 60, 120, SampleRate / 4);
		const double nSoft = Rms(Soft), nLoud = Rms(Loud);
		printf("velocity 30: rms %.4f, 120: rms %.4f\n", nSoft, nLoud);
		CHECK(nLoud > nSoft * 3.0, "velocity changes the level");

		CP.HandleMIDIShortMessage(Msg(0xB0, 64, 127));
		CP.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		Render(CP, 4800);
		CP.HandleMIDIShortMessage(Msg(0x80, 60, 0));
		Render(CP, SampleRate);
		const unsigned nHeld = CP.GetActiveVoices();
		CP.HandleMIDIShortMessage(Msg(0xB0, 64, 0));
		Render(CP, SampleRate * 2);
		printf("sustain: %u voice after 1 s, %u after pedal up\n", nHeld, CP.GetActiveVoices());
		CHECK(nHeld == 1 && CP.GetActiveVoices() == 0, "sustain pedal holds the note");
		CP.AllSoundOff();
	}

	// Efekty: chorus (šířka), tremolo pan (L/R se střídají), delay a dozvuk (dozvuk po
	// note off), drive (víc vyšších harmonických), expression, treble (CC 74)
	{
		CP.SetPreset(0);
		CP.HandleMIDIShortMessage(Msg(0xB0, 91, 0));
		const double nDry = StereoDiff(PlayNote(CP, 60, 100, SampleRate / 2));
		CP.HandleMIDIShortMessage(Msg(0xB0, 85, 64)); // chorus
		CP.HandleMIDIShortMessage(Msg(0xB0, 86, 127));
		const double nChorus = StereoDiff(PlayNote(CP, 60, 100, SampleRate / 2));
		CP.HandleMIDIShortMessage(Msg(0xB0, 85, 0));
		printf("L-R difference dry: %.3f, chorus: %.3f\n", nDry, nChorus);
		CHECK(nChorus > nDry + 0.05, "CC 85 switches the chorus on");

		CP.HandleMIDIShortMessage(Msg(0xB0, 17, 64)); // tremolo (Rd I = auto-pan)
		CP.HandleMIDIShortMessage(Msg(0xB0, 18, 127));
		CP.HandleMIDIShortMessage(Msg(0xB0, 19, 100));
		const double nTrem = StereoDiff(PlayNote(CP, 60, 100, SampleRate));
		CP.HandleMIDIShortMessage(Msg(0xB0, 17, 0));
		printf("L-R difference tremolo pan: %.3f\n", nTrem);
		CHECK(nTrem > nDry + 0.2, "CC 17 switches the auto-pan tremolo on");

		auto Tail = [&](u8 nCC, u8 nValue) {
			CP.HandleMIDIShortMessage(Msg(0xB0, nCC, nValue));
			CP.HandleMIDIShortMessage(Msg(0x90, 72, 110));
			Render(CP, SampleRate / 10);
			CP.HandleMIDIShortMessage(Msg(0x80, 72, 0));
			Render(CP, SampleRate / 10);
			std::vector<float> Data;
			Render(CP, SampleRate / 2, &Data);
			CP.AllSoundOff();
			return Rms(Data);
		};
		const double nNoTail = Tail(91, 0);
		const double nReverb = Tail(91, 100);
		CP.HandleMIDIShortMessage(Msg(0xB0, 91, 0));
		CP.HandleMIDIShortMessage(Msg(0xB0, 89, 100));
		CP.HandleMIDIShortMessage(Msg(0xB0, 90, 40));
		const double nDelay = Tail(88, 64);
		const double nAnalog = Tail(88, 127);
		CP.HandleMIDIShortMessage(Msg(0xB0, 88, 0));
		printf("tail rms after note off: dry %.5f, reverb %.5f, digital delay %.5f, analog delay %.5f\n", nNoTail,
		       nReverb, nDelay, nAnalog);
		CHECK(nReverb > nNoTail * 3.0 && nDelay > nNoTail * 3.0 && nAnalog > nNoTail * 3.0, "reverb and delay leave a tail");

		const std::vector<float> Clean = PlayNote(CP, 48, 100, SampleRate / 4);
		CP.HandleMIDIShortMessage(Msg(0xB0, 81, 127));
		const std::vector<float> Driven = PlayNote(CP, 48, 100, SampleRate / 4);
		CP.HandleMIDIShortMessage(Msg(0xB0, 81, 0));
		// Saturace (tanh) stlačí špičky: činitel výkyvu (špička / RMS) klesne
		const double nCleanCrest = *std::max_element(Clean.begin(), Clean.end()) / Rms(Clean);
		const double nDrivenCrest = *std::max_element(Driven.begin(), Driven.end()) / Rms(Driven);
		printf("crest factor clean: %.2f (rms %.4f), drive 127: %.2f (rms %.4f)\n", nCleanCrest, Rms(Clean),
		       nDrivenCrest, Rms(Driven));
		CHECK(nDrivenCrest < nCleanCrest * 0.75, "CC 81 drive saturates");

		CP.HandleMIDIShortMessage(Msg(0xB0, 74, 0));
		const std::vector<float> Dark = PlayNote(CP, 60, 100, SampleRate / 4);
		CP.HandleMIDIShortMessage(Msg(0xB0, 74, 127));
		const std::vector<float> Bright = PlayNote(CP, 60, 100, SampleRate / 4);
		printf("high-frequency energy treble 0: %.5f, 127: %.5f\n", HighEnergy(Dark), HighEnergy(Bright));
		CHECK(HighEnergy(Bright) > HighEnergy(Dark) * 1.5f, "CC 74 treble brightens");

		CP.SetPreset(0);
		const double nFull = Rms(PlayNote(CP, 60, 100, SampleRate / 4));
		CP.HandleMIDIShortMessage(Msg(0xB0, 11, 32));
		const double nExpr = Rms(PlayNote(CP, 60, 100, SampleRate / 4));
		CP.HandleMIDIShortMessage(Msg(0xB0, 121, 0)); // reset controllers -> expression 127
		const double nReset = Rms(PlayNote(CP, 60, 100, SampleRate / 4));
		printf("expression 127: rms %.4f, 32: %.4f, after CC 121: %.4f\n", nFull, nExpr, nReset);
		CHECK(nExpr < nFull * 0.4 && std::fabs(nReset - nFull) < nFull * 0.1, "CC 11 expression and CC 121 reset");
	}

	// Úrovně akordu C-E-G-C všech presetů (velocity 100), bez NaN, limiter do 1
	{
		bool bNaN = false;
		std::vector<float> Peaks;
		for (size_t p = 0; p < PresetCount; ++p)
		{
			CP.HandleMIDIShortMessage(Msg(0xC0, static_cast<u8>(p)));
			CP.AllSoundOff();
			for (u8 n : {48, 52, 55, 60})
				CP.HandleMIDIShortMessage(Msg(0x90, n, 100));
			const float nPeak = Render(CP, SampleRate * 2, nullptr, &bNaN);
			for (u8 n : {48, 52, 55, 60})
				CP.HandleMIDIShortMessage(Msg(0x80, n, 0));
			Render(CP, SampleRate, nullptr, &bNaN);
			Peaks.push_back(nPeak);
			printf("preset %2zu %-14s (%-5s) chord peak %.3f\n", p, PresetName(CP).c_str(), CP.GetTypeName(), nPeak);
			CHECK(nPeak > 0.05f, "preset %zu (%s) too quiet: %.4f", p, PresetName(CP).c_str(), nPeak);
		}
		CP.AllSoundOff();
		CHECK(!bNaN, "no NaN in any preset");
		std::vector<float> Sorted = Peaks;
		std::sort(Sorted.begin(), Sorted.end());
		printf("chord peaks of %zu presets: min %.3f, median %.3f, max %.3f\n", PresetCount, Sorted.front(),
		       Sorted[PresetCount / 2], Sorted.back());
		CHECK(Sorted.back() <= 1.0f, "no clipping");
	}

	// WAV: každý preset, krátká fráze s pedálem
	if (!OutDir.empty())
	{
		for (size_t p = 0; p < PresetCount; ++p)
		{
			std::vector<float> Data;
			CP.HandleMIDIShortMessage(Msg(0xC0, static_cast<u8>(p)));
			CP.AllSoundOff();
			const u8 Notes[] = {48, 55, 60, 64, 67, 72, 76};
			CP.HandleMIDIShortMessage(Msg(0xB0, 64, 127));
			for (unsigned k = 0; k < 7; ++k)
			{
				CP.HandleMIDIShortMessage(Msg(0x90, Notes[k], static_cast<u8>(60 + k * 9)));
				Render(CP, SampleRate / 4, &Data);
				CP.HandleMIDIShortMessage(Msg(0x80, Notes[k], 0));
			}
			Render(CP, SampleRate, &Data);
			CP.HandleMIDIShortMessage(Msg(0xB0, 64, 0));
			Render(CP, SampleRate * 2, &Data);
			char File[64];
			snprintf(File, sizeof(File), "/cp_%02zu_", p);
			std::string Name = PresetName(CP);
			std::replace(Name.begin(), Name.end(), ' ', '_');
			WriteWav(OutDir + File + Name + ".wav", Data);
		}
	}

	// Zátěž CPU (s na 1 s zvuku): ticho, 1 nota, plná polyfonie (70 not) s chorusem,
	// delayem a dozvukem (Space Rd)
	{
		CP.HandleMIDIShortMessage(Msg(0xC0, 12));
		CP.AllSoundOff();
		const double nIdle = CpuPerSecond(CP, 5);
		CP.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const double nOne = CpuPerSecond(CP, 5);
		CP.HandleMIDIShortMessage(Msg(0xB0, 64, 127));
		double nFull = 0.0;
		for (int k = 0; k < 5; ++k) // noty dozní za ~2 s, proto znovu
		{
			for (u8 n = 0; n < 70; ++n)
				CP.HandleMIDIShortMessage(Msg(0x90, 30 + n, 100));
			nFull += CpuPerSecond(CP, 1) / 5;
		}
		printf("CPU (s per 1 s of audio, 48 kHz): idle %.4f, 1 voice %.4f, %u voices %.4f\n", nIdle, nOne,
		       CP.GetActiveVoices(), nFull);
		CP.AllSoundOff();
	}

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
