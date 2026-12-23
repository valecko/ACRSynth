//
// pico_mellotron_test.cpp – host test enginu Pico se skutečným nástrojem Mellotron (PicoFaceMT)
//
// Bez argumentu: pásky chybí – nástroj v Pico zůstane jako nedostupný, paměť se uvolní.
// S argumentem <složka tape> (sady z tests/tape/make_ccby_sets.py): načtení 10 pásek,
// s MELLO_REFERENCE (build_pico_test.sh s /mtdata) shoda zón a vzorků s původní
// bankou PicoFaceMT, přepínání v Pico, ladění, volič stop, CC pásků, limit hlasů,
// sustain, program change, úrovně, WAV do druhého argumentu a zátěž CPU.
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
#include "synth/mellotronsynth.h"
#include "mello/engine.h"
#ifdef MELLO_REFERENCE
#include "mello_data.h"
#endif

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

// SD karta = složka pásek z příkazové řádky ("SD:tape/x" -> <složka>/x)
static char g_TapeDir[256] = "";

FRESULT f_open(FIL* fp, const char* path, BYTE)
{
	const char* pPrefix = "SD:tape/";
	if (!g_TapeDir[0] || strncmp(path, pPrefix, strlen(pPrefix)))
		return FR_NO_FILE;
	char Host[512];
	snprintf(Host, sizeof(Host), "%s/%s", g_TapeDir, path + strlen(pPrefix));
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
FRESULT f_lseek(FIL* fp, FSIZE_t ofs) { return fseek(fp->pFile, static_cast<long>(ofs), SEEK_SET) ? FR_DISK_ERR : FR_OK; }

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
		{"Mellotron", "mellotron", "Tapes WAV -> tape/", Create<CMellotronSynth>},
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

	void Quiet(CMellotronSynth& MT)
	{
		// bez wow / flutter / tahu pásku a cvaknutí, tón otevřený: měření ladění
		for (u8 cc : {12, 13, 76, 75})
			MT.HandleMIDIShortMessage(Msg(0xB0, cc, 0));
	}

	void MeasureCpu(CMellotronSynth& MT)
	{
		MT.HandleMIDIShortMessage(Msg(0xB0, 3, 32)); // volič mezi A a B: dva hlasy na klávesu
		MT.AllSoundOff();
		Render(MT, SampleRate / 2);
		const double nIdle = CpuPerSecond(MT, 3);
		MT.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const double nOne = CpuPerSecond(MT, 3);
		for (u8 n = 61; n < 61 + 7; ++n)
			MT.HandleMIDIShortMessage(Msg(0x90, n, 100));
		Render(MT, SampleRate / 10);
		const double nAll = CpuPerSecond(MT, 5);
		printf("CPU (s per 1 s of audio, 48 kHz): idle %.4f, 1 key (2 voices) %.4f, 8 keys (%u voices) %.4f\n", nIdle,
		       nOne, MT.GetActiveVoices(), nAll);
		MT.AllSoundOff();
		MT.HandleMIDIShortMessage(Msg(0xB0, 3, 0));
	}

#ifdef MELLO_REFERENCE
	// Původní banka PicoFaceMT (src/data, bez mello_bank.cpp) v pořadí pásek
	struct TRef { const int16_t* pPCM; const mello::Zone* pZones; };
	const TRef Reference[] = {
		{mello::kPcm_gc3_brass, mello::kZones_gc3_brass}, {mello::kPcm_m300a_violins, mello::kZones_m300a_violins},
		{mello::kPcm_m300b_violin, mello::kZones_m300b_violin}, {mello::kPcm_m400_cello, mello::kZones_m400_cello},
		{mello::kPcm_m400_cmb_choir, mello::kZones_m400_cmb_choir},
		{mello::kPcm_m400_string_section, mello::kZones_m400_string_section},
		{mello::kPcm_m400_woodwind2, mello::kZones_m400_woodwind2},
		{mello::kPcm_mkii_3_violins, mello::kZones_mkii_3_violins}, {mello::kPcm_mkii_brass, mello::kZones_mkii_brass},
		{mello::kPcm_mkii_flute, mello::kZones_mkii_flute},
	};
#endif
}

int main(int argc, char** argv)
{
	static CConfig Config;
	const long long nBaseline = g_nLiveBytes;

	// Bez pásek: nástroj nedostupný, v Pico zůstane, paměť se uvolní
	if (argc < 2)
	{
		{
			CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
			CHECK(Pico.Initialize(), "Initialize");
			const long long nWithFake = g_nLiveBytes;
			Pico.SetVariant(1);
			CHECK(Pico.GetInstrument() == 1 && !Pico.IsInstrumentReady(), "Mellotron without tapes is not ready");
			char Name[64];
			Pico.GetVariantName(Name, sizeof(Name));
			printf("variant without tapes: %s\n", Name);
			CHECK(Pico.SetVariant(0), "back to fake");
			CHECK(g_nLiveBytes == nWithFake, "memory freed: %lld B left", g_nLiveBytes - nWithFake);
		}
		CHECK(g_nLiveBytes == nBaseline, "all memory freed: %lld B left", g_nLiveBytes - nBaseline);
		printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK (no tapes)\n", g_nErrors);
		return g_nErrors ? 1 : 0;
	}

	snprintf(g_TapeDir, sizeof(g_TapeDir), "%s", argv[1]);
	const std::string OutDir = argc > 2 ? argv[2] : "";

	// 1) Pico: přepnutí, presety = pásky, paměť
	{
		CPicoSynth Pico(SampleRate, Instruments, 2, "fake");
		CHECK(Pico.Initialize(), "Initialize");
		const long long nWithFake = g_nLiveBytes;
		CHECK(Pico.SetVariant(1) && Pico.IsInstrumentReady(), "Mellotron selected and ready");
		CHECK(Pico.GetVariantCount() == 2, "variants: %zu", Pico.GetVariantCount());
		const long long nBytes = g_nLiveBytes - nWithFake;
		printf("Mellotron instrument: %lld B on the heap (tapes included)\n", nBytes);
		CHECK(Pico.GetPresetCount() == 10, "10 tapes, got %zu", Pico.GetPresetCount());
		CHECK(Pico.GetControllerProfile() == 1, "controller profile = index in the table");
		char Name[64];
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "MKII Flute"), "start tape MKII Flute (track A of the M400 frame), got '%s'", Name);
		Pico.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		const float nPeak = [&] { float Buffer[512]; float n = 0; for (int k = 0; k < 100; ++k) { Pico.Render(Buffer, 256); for (float s : Buffer) n = std::fmax(n, std::fabs(s)); } return n; }();
		CHECK(nPeak > 0.02f && nPeak <= 1.0f, "note through Pico: peak %.3f", nPeak);
		Pico.AllSoundOff();
		CHECK(Pico.SetPreset(3), "preset 3");
		CHECK(Pico.SetVariant(0), "back to fake");
		CHECK(g_nLiveBytes == nWithFake, "memory freed: %lld B left", g_nLiveBytes - nWithFake);
		CHECK(Pico.SetVariant(1), "Mellotron again");
		Pico.GetPresetName(Name, sizeof(Name));
		CHECK(!strcmp(Name, "M400 Cello"), "preset restored, got '%s'", Name);
	}
	CHECK(g_nLiveBytes == nBaseline, "all memory freed: %lld B left", g_nLiveBytes - nBaseline);

	// 2) Nástroj přímo
	CMellotronSynth MT(SampleRate);
	CHECK(MT.Initialize(), "CMellotronSynth::Initialize");
	for (size_t t = 0; t < MT.GetPresetCount(); ++t)
	{
		const mello::Instrument* pTape = MT.GetTape(t);
		CHECK(pTape->numZones == 12 && pTape->sampleRate == 22050, "%s: %u zones, %u Hz", pTape->name, pTape->numZones,
		      pTape->sampleRate);
#ifdef MELLO_REFERENCE
		unsigned nDiff = 0, nKeyDiff = 0;
		for (unsigned z = 0; z < pTape->numZones; ++z)
		{
			const mello::Zone& A = pTape->zones[z];
			const mello::Zone& R = Reference[t].pZones[z];
			if (A.keyLo != R.keyLo || A.keyHi != R.keyHi)
				++nKeyDiff;
			CHECK(A.root == R.root && A.loopStart - A.start == R.loopStart - R.start &&
			          A.loopEnd - A.start == R.loopEnd - R.start,
			      "%s zone %u: root %u/%u, loop", pTape->name, z, A.root, R.root);
			for (uint32_t i = 0; i <= R.loopEnd - R.start; ++i)
				nDiff += pTape->pcm[A.start + i] != Reference[t].pPCM[R.start + i];
		}
		printf("  %-20s 12 zones, samples equal to PicoFaceMT: %s, key ranges differ in %u zone(s)\n", pTape->name,
		       nDiff ? "NO" : "yes", nKeyDiff);
		CHECK(nDiff == 0, "%s: %u samples differ from the PicoFaceMT bank", pTape->name, nDiff);
		CHECK(nKeyDiff <= 1, "%s: key ranges", pTape->name);
#endif
	}

	// Ladění: MKII Flute, A4 (nahrávka G#4 + 1 půltón), tón tmavý (méně harmonických)
	{
		Quiet(MT);
		MT.HandleMIDIShortMessage(Msg(0xB0, 74, 0));
		std::vector<float> Data;
		MT.HandleMIDIShortMessage(Msg(0x90, 69, 100));
		Render(MT, SampleRate / 4);
		Render(MT, SampleRate / 2, &Data);
		float nCorr, nBentCorr;
		const float nHz = AutocorrHz(Data, 440.0f, nCorr);
		MT.HandleMIDIShortMessage(Msg(0xE0, 0x7F, 0x7F));
		std::vector<float> Bent;
		Render(MT, SampleRate / 10);
		Render(MT, SampleRate / 2, &Bent);
		const float nBent = AutocorrHz(Bent, 493.88f, nBentCorr);
		printf("MKII Flute A4: %.1f Hz (correlation %.3f, zero crossings %.1f Hz), bend up: %.1f Hz (ratio %.4f)\n", nHz,
		       nCorr, ZeroCrossHz(Data), nBent, nBent / nHz);
		CHECK(std::fabs(nHz - 440.0f) < 440.0f * 0.03f && nCorr > 0.8f, "A4 within 3 %%: %.1f Hz", nHz);
		CHECK(std::fabs(nBent / nHz - 1.1225f) < 0.01f, "bend +2 semitones");
		MT.HandleMIDIShortMessage(Msg(0xE0, 0x00, 0x40));
		MT.HandleMIDIShortMessage(Msg(0x80, 69, 0));
		Render(MT, SampleRate);
		CHECK(MT.GetActiveVoices() == 0, "no voice after note off: %u", MT.GetActiveVoices());
		CHECK(Render(MT, 4800) < 1e-3f, "silence after note off");
		MT.HandleMIDIShortMessage(Msg(0xB0, 74, 95)); // výchozí tón 0,75
	}

	// Mimo rozsah G2-F5 bez tónu; volič mezi stopami = dva hlasy na klávesu
	{
		MT.HandleMIDIShortMessage(Msg(0x90, 30, 100));
		Render(MT, 2400);
		CHECK(MT.GetActiveVoices() == 0, "key 30 outside the tapes: %u voices", MT.GetActiveVoices());
		MT.AllSoundOff();
		MT.HandleMIDIShortMessage(Msg(0xB0, 3, 32));
		MT.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		Render(MT, 2400);
		printf("selector A+B: %u voices for one key\n", MT.GetActiveVoices());
		CHECK(MT.GetActiveVoices() == 2, "A+B: 2 voices, got %u", MT.GetActiveVoices());
		MT.AllSoundOff();
		MT.HandleMIDIShortMessage(Msg(0xB0, 3, 0));
		Render(MT, SampleRate / 2);
	}

	// Pásky na stopách: CC 14-16, program change
	{
		MT.HandleMIDIShortMessage(Msg(0xB0, 14, 127));
		CHECK(MT.GetTrackTape(0) == 9, "CC 14 = 127 -> tape 9 on track A, got %d", MT.GetTrackTape(0));
		MT.HandleMIDIShortMessage(Msg(0xB0, 16, 0));
		CHECK(MT.GetTrackTape(2) == 0, "CC 16 = 0 -> tape 0 on track C, got %d", MT.GetTrackTape(2));
		MT.HandleMIDIShortMessage(Msg(0xC0, 3));
		printf("program 3: %s\n", PresetName(MT).c_str());
		CHECK(MT.GetTrackTape(0) == 3 && PresetName(MT) == "M400 Cello", "program 3 = M400 Cello on track A");
		MT.HandleMIDIShortMessage(Msg(0xC0, 50));
		CHECK(MT.GetTrackTape(0) == 3, "program out of range ignored");
	}

	// Limit hlasů a sustain
	{
		const unsigned nVoices = CMellotronSynth::GetVoices();
		for (unsigned n = 0; n < nVoices + 2; ++n)
			MT.HandleMIDIShortMessage(Msg(0x90, static_cast<u8>(43 + n), 100));
		Render(MT, 4800);
		printf("%u keys held: %u voices active\n", nVoices + 2, MT.GetActiveVoices());
		CHECK(MT.GetActiveVoices() == nVoices, "%u voices, got %u", nVoices, MT.GetActiveVoices());
		MT.AllSoundOff();
		Render(MT, SampleRate);

		MT.HandleMIDIShortMessage(Msg(0xB0, 64, 127));
		MT.HandleMIDIShortMessage(Msg(0x90, 60, 100));
		Render(MT, 4800);
		MT.HandleMIDIShortMessage(Msg(0x80, 60, 0));
		const float nHeld = Render(MT, SampleRate / 2);
		MT.HandleMIDIShortMessage(Msg(0xB0, 64, 0));
		Render(MT, SampleRate);
		const float nReleased = Render(MT, 4800);
		printf("sustain: held %.3f, released %.5f\n", nHeld, nReleased);
		CHECK(nHeld > 0.01f && nReleased < 1e-3f, "CC 64 sustain");
	}

	// Úrovně akordu C-E-G-C (2 s) všech pásek na stopě A
	{
		bool bNaN = false;
		std::vector<float> Peaks;
		for (size_t p = 0; p < MT.GetPresetCount(); ++p)
		{
			MT.SetPreset(p);
			MT.AllSoundOff();
			Render(MT, SampleRate / 2);
			for (u8 n : {48, 52, 55, 60})
				MT.HandleMIDIShortMessage(Msg(0x90, n, 100));
			const float nPeak = Render(MT, SampleRate * 2, nullptr, &bNaN);
			for (u8 n : {48, 52, 55, 60})
				MT.HandleMIDIShortMessage(Msg(0x80, n, 0));
			Render(MT, SampleRate / 2, nullptr, &bNaN);
			printf("  %-20s chord peak %.3f\n", PresetName(MT).c_str(), nPeak);
			Peaks.push_back(nPeak);
		}
		std::sort(Peaks.begin(), Peaks.end());
		printf("chord peaks of %zu tapes: min %.3f, median %.3f, max %.3f\n", Peaks.size(), Peaks.front(),
		       Peaks[Peaks.size() / 2], Peaks.back());
		CHECK(!bNaN && Peaks.back() <= 1.0f && Peaks.front() > 0.05f, "chord levels");
		MT.AllSoundOff();
	}

	// WAV: pásky a fráze, nakonec volič přes stopy (flétna -> housle -> cello)
	if (!OutDir.empty())
	{
		for (size_t p : {9, 7, 3, 4, 0})
		{
			MT.SetPreset(p);
			std::vector<float> Data;
			MT.AllSoundOff();
			const u8 Notes[] = {48, 55, 60, 64, 67, 72};
			for (unsigned k = 0; k < 6; ++k)
			{
				MT.HandleMIDIShortMessage(Msg(0x90, Notes[k], 100));
				Render(MT, SampleRate / 4, &Data);
			}
			Render(MT, SampleRate * 2, &Data);
			for (u8 n : Notes)
				MT.HandleMIDIShortMessage(Msg(0x80, n, 0));
			Render(MT, SampleRate, &Data);
			std::string File = std::string("mt_") + PresetName(MT);
			for (char& c : File)
				if (!isalnum(static_cast<unsigned char>(c)))
					c = '_';
			WriteWav(OutDir + "/" + File + ".wav", Data);
		}
	}

	MeasureCpu(MT);

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
