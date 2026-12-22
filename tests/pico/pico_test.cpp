//
// pico_test.cpp – host test enginu Pico (CPicoSynth) s falešnými nástroji
//
// Ověří: start s nástrojem z konfigurace, chybějící ROM -> hraje Solina,
// nejvýš jeden nástroj v paměti (přepnutí uvolní starý), rozvinuté varianty
// vybraného nástroje, nedostupný nástroj ve variantách (N/A, co nahrát),
// presety, návrat k poslední variantě / presetu, hlasitost, profil knobů,
// uvolnění při zrušení enginu. Skutečné nástroje mají vlastní host testy
// (tests/d50, tests/m1, tests/solina).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <circle/logger.h>
#include <circle/timer.h>

#include "lcd/ui.h"
#include "synth/picosynth.h"

static int g_nErrors = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++g_nErrors; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// Náhrady za Circle / UI (test je neužívá)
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

namespace
{
	// Stav falešných nástrojů
	int g_nAlive = 0;     // právě existující nástroje
	int g_nMaxAlive = 0;  // nejvíc současně
	int g_nCreated = 0;
	bool g_bRomD50 = false;
	bool g_bRomM1 = true;

	struct TFakeSpec
	{
		unsigned nId;
		const char* const* pVariants;
		size_t nVariants;
		size_t nPresets;
		bool* pRom; // nullptr = bez ROM
		const char* pError;
	};

	const char* const D50Banks[] = {"Presets"};
	const char* const M1Banks[] = {"Factory", "Bank2"};
	const char* const SolinaModes[] = {"Solina", "String Machine", "Solina Phaser", "Mono 1974"};

	class CFakeInstrument : public CSynthBase
	{
	public:
		CFakeInstrument(unsigned nSampleRate, const TFakeSpec& Spec)
			: CSynthBase(nSampleRate), m_Spec(Spec), m_Ram(1u << 20, 1), m_nVariant(0), m_nPreset(0), m_nVolume(0), m_nNotes(0)
		{
			++g_nCreated;
			if (++g_nAlive > g_nMaxAlive)
				g_nMaxAlive = g_nAlive;
		}
		virtual ~CFakeInstrument() override { --g_nAlive; }

		virtual bool Initialize() override
		{
			if (m_Spec.pRom && !*m_Spec.pRom)
			{
				m_pInitError = m_Spec.pError;
				return false;
			}
			return true;
		}
		virtual void HandleMIDIShortMessage(u32 nMessage) override { if ((nMessage & 0xF0) == 0x90) ++m_nNotes; }
		virtual void HandleMIDISysExMessage(const u8*, size_t) override {}
		virtual bool IsActive() override { return m_nNotes > 0; }
		virtual void SetMasterVolume(u8 nVolume) override { m_nVolume = nVolume; }
		virtual size_t Render(s16* pOut, size_t nFrames) override
		{
			for (size_t i = 0; i < nFrames * 2; ++i)
				pOut[i] = static_cast<s16>(1000 * (m_Spec.nId + 1));
			return nFrames;
		}
		virtual size_t Render(float* pOut, size_t nFrames) override
		{
			for (size_t i = 0; i < nFrames * 2; ++i)
				pOut[i] = 0.1f * (m_Spec.nId + 1);
			return nFrames;
		}
		virtual void ReportStatus() const override {}
		virtual void UpdateLCD(CLCD&, unsigned int) override {}

		virtual size_t GetVariantCount() const override { return m_Spec.nVariants; }
		virtual size_t GetVariantIndex() const override { return m_nVariant; }
		virtual void GetVariantName(char* pBuffer, size_t nSize) const override { snprintf(pBuffer, nSize, "%s", m_Spec.pVariants[m_nVariant]); }
		virtual bool SetVariant(size_t nIndex) override
		{
			if (nIndex >= m_Spec.nVariants)
				return false;
			m_nVariant = nIndex;
			return true;
		}
		virtual size_t GetPresetCount() const override { return m_Spec.nPresets; }
		virtual size_t GetPresetIndex() const override { return m_nPreset; }
		virtual void GetPresetName(char* pBuffer, size_t nSize) const override { snprintf(pBuffer, nSize, "P%u.%u", m_Spec.nId, static_cast<unsigned>(m_nPreset)); }
		virtual bool SetPreset(size_t nIndex) override
		{
			if (nIndex >= m_Spec.nPresets)
				return false;
			m_nPreset = nIndex;
			return true;
		}

		u8 GetVolume() const { return m_nVolume; }

	private:
		TFakeSpec m_Spec;
		std::vector<char> m_Ram; // jako tabulky / ROM skutečného nástroje
		size_t m_nVariant;
		size_t m_nPreset;
		u8 m_nVolume;
		unsigned m_nNotes;
	};

	const TFakeSpec Specs[] = {
		{0, D50Banks, 1, 64, &g_bRomD50, "Missing D-50 PCM ROMs"},
		{1, M1Banks, 2, 200, &g_bRomM1, "Missing m1rom.bin"},
		{2, SolinaModes, 4, 10, nullptr, nullptr},
	};

	template <unsigned N> CSynthBase* CreateFake(unsigned nSampleRate) { return new CFakeInstrument(nSampleRate, Specs[N]); }

	// Stejné pořadí a texty jako PicoInstruments (picoinstruments.cpp)
	const TPicoInstrumentInfo Instruments[] = {
		{"D-50", "d50", "PCM ROMs -> d50/", CreateFake<0>},
		{"M1", "m1", "m1rom.bin -> m1/", CreateFake<1>},
		{"Solina", "solina", nullptr, CreateFake<2>},
	};
	// První tři nástroje (D-50, M1, Solina); Prophet VS je skutečný v pico_vs_test.cpp
	constexpr size_t FakeCount = sizeof(Instruments) / sizeof(Instruments[0]);
	static_assert(FakeCount <= PicoInstrumentCount && static_cast<size_t>(TPicoInstrument::Solina) == 2, "fake table must follow TPicoInstrument");

	std::string VariantName(const CPicoSynth& Pico)
	{
		char Buffer[64];
		Pico.GetVariantName(Buffer, sizeof(Buffer));
		return Buffer;
	}

	std::string PresetName(const CPicoSynth& Pico)
	{
		char Buffer[64];
		Pico.GetPresetName(Buffer, sizeof(Buffer));
		return Buffer;
	}

	float RenderSample(CPicoSynth& Pico)
	{
		float Buffer[16 * 2];
		Pico.Render(Buffer, 16);
		return Buffer[0];
	}
}

int main()
{
	const size_t D50 = static_cast<size_t>(TPicoInstrument::D50);
	const size_t M1 = static_cast<size_t>(TPicoInstrument::M1);
	const size_t Solina = static_cast<size_t>(TPicoInstrument::Solina);

	// 1. Výchozí D-50 bez ROM -> hraje Solina (bez dat), D-50 se uvolnila
	CPicoSynth* pPico = new CPicoSynth(48000, Instruments, FakeCount, "d50");
	pPico->SetMasterVolume(70);
	CHECK(pPico->Initialize(), "Initialize with missing D-50 ROM must succeed");
	CHECK(pPico->GetInstrument() == Solina && pPico->IsInstrumentReady(), "fallback to Solina (got %u)", static_cast<unsigned>(pPico->GetInstrument()));
	CHECK(g_nAlive == 1 && g_nMaxAlive == 1, "one instrument in memory (alive %d, max %d)", g_nAlive, g_nMaxAlive);
	CHECK(RenderSample(*pPico) > 0.29f, "Solina renders");
	CHECK(pPico->GetControllerProfile() == static_cast<int>(Solina), "controller profile = Solina");

	// 2. Varianty: D-50, M1 (sbalené) + 4 režimy Soliny
	CHECK(pPico->GetVariantCount() == 6, "variant count 6 (got %u)", static_cast<unsigned>(pPico->GetVariantCount()));
	CHECK(pPico->GetVariantIndex() == 2, "variant index 2 (got %u)", static_cast<unsigned>(pPico->GetVariantIndex()));
	CHECK(VariantName(*pPico) == "Solina", "variant name '%s'", VariantName(*pPico).c_str());
	CHECK(pPico->SetVariant(3) && pPico->GetVariantIndex() == 3, "Solina sub-variant 2");
	CHECK(VariantName(*pPico) == "Solina String Machine", "variant name '%s'", VariantName(*pPico).c_str());
	CHECK(pPico->SetVariant(4) && VariantName(*pPico) == "Solina Phaser", "no doubled name: '%s'", VariantName(*pPico).c_str());
	CHECK(pPico->SetVariant(3), "back to String Machine");
	CHECK(g_nCreated == 2, "sub-variant does not recreate the instrument (created %d)", g_nCreated);

	// Presety Soliny
	CHECK(pPico->GetPresetCount() == 10, "Solina presets");
	CHECK(pPico->SetPreset(7) && pPico->GetPresetIndex() == 7 && PresetName(*pPico) == "P2.7", "Solina preset 8 ('%s')", PresetName(*pPico).c_str());
	CHECK(!pPico->SetPreset(10), "preset out of range");

	// 3. Varianta 0 = D-50 bez ROM: zůstane vybraná jako N/A, Solina je uvolněná
	CHECK(!pPico->SetVariant(0), "D-50 without ROM reports failure");
	CHECK(pPico->GetInstrument() == D50 && !pPico->IsInstrumentReady(), "D-50 selected, not ready");
	CHECK(g_nAlive == 0 && g_nMaxAlive == 1, "Solina freed (alive %d, max %d)", g_nAlive, g_nMaxAlive);
	CHECK(VariantName(*pPico) == "D-50 N/A", "variant name '%s'", VariantName(*pPico).c_str());
	CHECK(pPico->GetVariantCount() == 3 && pPico->GetVariantIndex() == 0, "collapsed variants");
	CHECK(pPico->GetPresetCount() == 1 && PresetName(*pPico) == "PCM ROMs -> d50/", "need text as preset ('%s')", PresetName(*pPico).c_str());
	CHECK(RenderSample(*pPico) == 0.0f && !pPico->IsActive(), "silence without instrument");
	pPico->HandleMIDIShortMessage(0x7F3C90);
	pPico->AllSoundOff();
	CHECK(pPico->GetControllerProfile() == static_cast<int>(D50), "controller profile = D-50");

	// 4. M1: rozvine se na 2 banky; preset 58
	CHECK(pPico->SetVariant(1), "select M1");
	CHECK(pPico->GetInstrument() == M1 && pPico->IsInstrumentReady() && g_nAlive == 1, "M1 ready");
	CHECK(pPico->GetVariantCount() == 4 && pPico->GetVariantIndex() == 1, "M1 variants (count %u, index %u)",
	      static_cast<unsigned>(pPico->GetVariantCount()), static_cast<unsigned>(pPico->GetVariantIndex()));
	CHECK(VariantName(*pPico) == "M1 Factory", "variant name '%s'", VariantName(*pPico).c_str());
	CHECK(pPico->SetVariant(2) && VariantName(*pPico) == "M1 Bank2", "M1 bank 2 ('%s')", VariantName(*pPico).c_str());
	CHECK(pPico->SetPreset(57) && PresetName(*pPico) == "P1.57", "M1 preset");
	CHECK(RenderSample(*pPico) > 0.19f && RenderSample(*pPico) < 0.21f, "M1 renders");
	pPico->HandleMIDIShortMessage(0x7F3C90);
	CHECK(pPico->IsActive(), "MIDI reaches the instrument");

	// 5. Zpět na Soliny (poslední varianta): String Machine a preset 8 zůstaly
	CHECK(pPico->SetVariant(pPico->GetVariantCount() - 1), "select Solina");
	CHECK(pPico->GetInstrument() == Solina && g_nAlive == 1 && g_nMaxAlive == 1, "Solina again, one instrument");
	CHECK(VariantName(*pPico) == "Solina String Machine" && pPico->GetPresetIndex() == 7, "Solina state restored ('%s', preset %u)",
	      VariantName(*pPico).c_str(), static_cast<unsigned>(pPico->GetPresetIndex()));

	// 6. Zpět na M1: banka 2 a preset 58
	CHECK(pPico->SetVariant(1) && pPico->GetInstrument() == M1, "M1 again");
	CHECK(VariantName(*pPico) == "M1 Bank2" && pPico->GetPresetIndex() == 57, "M1 state restored");

	pPico->SetMasterVolume(55);
	CHECK(pPico->SetVariant(pPico->GetVariantCount() - 1), "Solina");
	CHECK(g_nAlive == 1, "one alive");
	delete pPico;
	CHECK(g_nAlive == 0, "destructor frees the instrument (alive %d)", g_nAlive);

	// 7. D-50 s ROM jako výchozí nástroj, master volume
	g_bRomD50 = true;
	pPico = new CPicoSynth(48000, Instruments, FakeCount, "D50");
	pPico->SetMasterVolume(42);
	CHECK(pPico->Initialize() && pPico->GetInstrument() == D50 && pPico->IsInstrumentReady(), "D-50 with ROM starts");
	CHECK(VariantName(*pPico) == "D-50 Presets" && pPico->GetVariantCount() == 3, "D-50 variant '%s'", VariantName(*pPico).c_str());
	CHECK(pPico->GetPresetCount() == 64, "D-50 presets");
	delete pPico;

	// 8. Neznámý klíč -> Solina; bez ROM D-50 i M1 hraje Solina
	g_bRomD50 = false;
	g_bRomM1 = false;
	pPico = new CPicoSynth(48000, Instruments, FakeCount, "unknown");
	CHECK(pPico->Initialize() && pPico->GetInstrument() == Solina, "unknown key -> Solina");
	CHECK(!pPico->SetVariant(1) && VariantName(*pPico) == "M1 N/A" && PresetName(*pPico) == "m1rom.bin -> m1/", "M1 N/A");
	// Nedostupný nástroj se při dalším výběru zkusí znovu
	g_bRomM1 = true;
	CHECK(pPico->SetVariant(1) && pPico->IsInstrumentReady(), "M1 retried after data appeared");
	delete pPico;
	CHECK(g_nAlive == 0 && g_nMaxAlive == 1, "never two instruments (max %d)", g_nMaxAlive);

	printf("%s (%d errors)\n", g_nErrors ? "FAILED" : "ALL OK", g_nErrors);
	return g_nErrors ? 1 : 0;
}
