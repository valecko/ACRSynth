//
// bristolcore.cpp
//
// ACRSynth: engine Bristol – jádro (viz bristolcore.h). Převzatý engine Bristolu
// běží přes C rozhraní bristolhost.h; tady jsou varianty, presety, MIDI, knoby
// panelu a převod výstupu (±32767 Bristolu → ±1, hlasitost, flush-to-zero).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cmath>
#include <cstdio>
#include <cstring>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

#include "synth/bristol/bristolcore.h"
#include "synth/bristol/bristolhost.h"

namespace
{
	// Cíle knobů MIDI klávesnice (CC → ovladač panelu emulace)
	enum TTarget : unsigned
	{
		Cutoff,
		Resonance,
		FilterEnv,
		Attack,
		Decay,
		Release,
		LFORate,
		Glide,
		Detune,
		TargetCount
	};

	struct TTargetCC
	{
		uint8_t nCC;
		TTarget Target;
	};

	constexpr TTargetCC TargetCCs[] = {
		{74, Cutoff}, {71, Resonance}, {79, FilterEnv}, {73, Attack}, {75, Decay},
		{72, Release}, {76, LFORate}, {5, Glide}, {94, Detune},
	};

	// Varianta: emulace Bristolu, název, zkratka pro preset, polyfonie, zisk výstupu
	// (vyrovnání hlasitosti: medián RMS noty A4 přes presety ≈ -22 dB, host test),
	// výchozí preset (znějící; OB-X 0 je šum) a indexy ovladačů panelu pro knoby
	// (tabulka locations[] v brighton<Synth>.c, -1 = nemá)
	struct TVariant
	{
		int nEmulation;
		const char* pName;
		const char* pShort;
		bool bPoly;
		float nGain;
		unsigned nDefaultPreset;
		int Controls[TargetCount];
	};

	constexpr TVariant Variants[CBristolCore::VariantCount] = {
		// Mini: Filter Freq/Emph/Contour, Attack/Decay (VCA; uvolnění je jen přepínač Release),
		// Osc3 Tuning (LFO), Glide, Osc2 Tuning
		{BristolEmulationMini, "Minimoog", "Mini", false, 14.0f, 1, {16, 17, 18, 22, 23, -1, 7, 1, 6}},
		// Explorer (Voyager): VCF Cutoff/Res/EnvLevel, VCA A/D/R, LFO Freq, Glide, Osc2 Tuning
		{BristolEmulationExplorer, "Moog Voyager", "Voyager", false, 63.0f, 0, {34, 36, 43, 44, 45, 47, 0, 3, 14}},
		// Prophet-5: VCF Cutoff/Resonance/Env, VCA A/D/R, LFO Freq, Glide, OscB Tuning
		{BristolEmulationProphet, "Prophet-5", "Prophet", true, 11.5f, 0, {33, 34, 35, 41, 42, 44, 5, 28, 21}},
		// OB-X: VCF Cutoff/Resonance/ModLevel, VCA A/D/R, LFO Freq, Glide, Osc2 Detune
		{BristolEmulationOBX, "OB-X", "OB-X", true, 37.0f, 5, {23, 24, 25, 36, 37, 39, 3, 0, 2}},
		// Juno-60: Filter Freq/Resonance/EnvMod, Attack/Decay/Release, LFO Rate, Glide, -
		{BristolEmulationJuno, "Juno-60", "Juno", true, 48.0f, 1, {20, 21, 23, 28, 29, 31, 8, 4, -1}},
		// Odyssey: VCF Cutoff/Res/Mod-3 (ADSR), ADSR A/D/R, LFO Freq, Glide, VCO2 Fine
		{BristolEmulationOdyssey, "ARP Odyssey", "Odyssey", false, 21.0f, 1, {36, 37, 34, 47, 48, 50, 25, 0, 17}},
	};

	// Bristol: výstup v rozsahu 16bitového zvuku
	constexpr float OutputScale = 1.0f / 32768.0f;

	// Odyssey: pady PPC (Flat, Trill, Sharp) jsou tlačítka na stisk, paměti je ale
	// obsahují (komentář v brightonOdyssey.c: „should not save pitch control“)
	constexpr int OdysseyPitchPads[] = {57, 58, 59};

	// Načte preset a srovná ovladače, které se z paměti nemají obnovit
	bool LoadPreset(const TVariant& Variant, unsigned nPreset)
	{
		if (BristolGuiLoadPreset(Variant.nEmulation, static_cast<int>(nPreset)) != 0)
			return false;
		if (Variant.nEmulation == BristolEmulationOdyssey)
			for (int nPad : OdysseyPitchPads)
				BristolGuiSetControl(Variant.nEmulation, nPad, 0.0f);
		return true;
	}

	// Denormální čísla ze zpětných vazeb filtrů jsou na x86 velmi pomalá (Circle
	// nechává FPCR.FZ vypnuté) – flush-to-zero na vlákně / jádru renderu
	inline void EnableFlushToZero()
	{
#if defined(__aarch64__)
		uint64_t nFPCR;
		asm volatile("mrs %0, fpcr" : "=r"(nFPCR));
		if (!(nFPCR & (1u << 24)))
			asm volatile("msr fpcr, %0" : : "r"(nFPCR | (1u << 24)));
#elif defined(__SSE__) || defined(__x86_64__)
		const unsigned nCSR = _mm_getcsr();
		if ((nCSR & 0x8040) != 0x8040)
			_mm_setcsr(nCSR | 0x8040); // FTZ | DAZ
#endif
	}
}

CBristolCore::CBristolCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_bInitialized(false),
	  m_nVariant(0),
	  m_nPreset{},
	  m_nPitchBendRange(2),
	  m_nDetune(DefaultDetune),
	  m_nVolume(100.0f / 127.0f),
	  m_nExpression(1.0f),
	  m_nGain(0.0f),
	  m_Block{},
	  m_nBlockPos(BlockFrames)
{
}

CBristolCore::~CBristolCore()
{
	// Engine Bristol (globální stav, paměť z bristolmalloc) zůstává do konce běhu
}

bool CBristolCore::Initialize(unsigned nPolyVoices)
{
	if (m_bInitialized)
		return true;

	EnableFlushToZero();

	if (nPolyVoices < 1)
		nPolyVoices = 1;
	if (nPolyVoices > MaxVoices)
		nPolyVoices = MaxVoices;

	if (BristolHostInit(static_cast<int>(m_nSampleRate), BlockFrames, MaxVoices) != 0)
		return false;

	for (const TVariant& Variant : Variants)
	{
		if (BristolHostCreate(Variant.nEmulation, Variant.bPoly ? static_cast<int>(nPolyVoices) : 1) != 0)
			return false;

		// GUI emulace pošle enginu základní parametry a výchozí paměť
		BristolHostSelect(Variant.nEmulation);
		if (BristolGuiInit(Variant.nEmulation) != 0 || BristolGuiGetPresetCount(Variant.nEmulation) == 0)
			return false;
		BristolGuiLoadPreset(Variant.nEmulation, 0);

		// Zahřátí: algoritmy Prophet a OB-X alokují buffery při prvním hlasu, operátor
		// prophetdco tabulky vln při prvním použití každého hlasu – všech 16 hlasů
		BristolHostSetVoices(Variant.nEmulation, MaxVoices);
		for (unsigned i = 0; i < MaxVoices; ++i)
			BristolHostNoteOn(static_cast<int>(48 + i), 1);
		for (unsigned i = 0; i < 4; ++i)
			BristolHostRender(m_Block);
		BristolHostAllNotesOff();
		BristolHostRender(m_Block);
		BristolHostSetVoices(Variant.nEmulation, Variant.bPoly ? static_cast<int>(nPolyVoices) : 1);
	}

	for (unsigned v = 0; v < VariantCount; ++v)
		m_nPreset[v] = Variants[v].nDefaultPreset < static_cast<unsigned>(BristolGuiGetPresetCount(Variants[v].nEmulation))
		                   ? Variants[v].nDefaultPreset
		                   : 0;

	m_bInitialized = true;
	SetPitchBendRange(m_nPitchBendRange);
	SetDetune(m_nDetune);
	SetVariant(0);
	return true;
}

void CBristolCore::SetPitchBendRange(unsigned nSemitones)
{
	m_nPitchBendRange = nSemitones > 24 ? 24 : nSemitones;
	if (!m_bInitialized)
		return;

	// RP 0 (pitch bend sensitivity) každé emulaci, jako -pwd v brighton
	const int nSelected = BristolHostGetSelected();
	for (const TVariant& Variant : Variants)
	{
		BristolHostSelect(Variant.nEmulation);
		BristolHostNRP(BristolRPPitchBend, static_cast<int>(m_nPitchBendRange));
	}
	BristolHostSelect(nSelected);
}

void CBristolCore::SetDetune(unsigned nDetune)
{
	m_nDetune = nDetune > 1000 ? 1000 : nDetune;
	if (!m_bInitialized)
		return;

	// NRP detune Bristolu (jako -detune v brighton): každá nota náhodně o ±nDetune/16383
	const int nSelected = BristolHostGetSelected();
	for (const TVariant& Variant : Variants)
	{
		BristolHostSelect(Variant.nEmulation);
		BristolHostNRP(BristolNRPDetune, static_cast<int>(m_nDetune));
	}
	BristolHostSelect(nSelected);
}

void CBristolCore::ShortMessage(uint32_t nMessage)
{
	if (!m_bInitialized)
		return;

	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
		case 0x80:
			BristolHostNoteOff(nData1, nData2);
			break;

		case 0x90:
			if (nData2)
				BristolHostNoteOn(nData1, nData2);
			else
				BristolHostNoteOff(nData1, 64);
			break;

		case 0xB0:
			if (nData1 == 7)
			{
				m_nVolume = nData2 / 127.0f;
				break;
			}
			if (nData1 == 11)
			{
				m_nExpression = nData2 / 127.0f;
				break;
			}
			if (nData1 == 121)
			{
				// Reset all controllers: hlasitost zůstává, expression, kolečko a pedál
				m_nExpression = 1.0f;
				BristolHostController(1, 0);
				BristolHostController(64, 0);
				BristolHostPitchBend(8192);
				break;
			}
			for (const TTargetCC& Map : TargetCCs)
				if (Map.nCC == nData1)
				{
					ApplyKnob(Map.Target, nData2);
					return;
				}
			BristolHostController(nData1, nData2);
			break;

		case 0xD0:
			BristolHostChannelPressure(nData1);
			break;

		case 0xE0:
			BristolHostPitchBend(nData1 | (nData2 << 7));
			break;

		default:
			break;
	}
}

void CBristolCore::ApplyKnob(unsigned nTarget, uint8_t nValue)
{
	const TVariant& Variant = Variants[m_nVariant];
	const int nControl = Variant.Controls[nTarget];
	if (nControl < 0)
		return;

	// Jako pohyb ovladače panelu: GUI emulace převede hodnotu a pošle ji enginu
	BristolGuiSetControl(Variant.nEmulation, nControl, nValue / 127.0f);
}

void CBristolCore::AllNotesOff()
{
	if (m_bInitialized)
		BristolHostAllNotesOff();
}

void CBristolCore::Render(float* pOutBuffer, size_t nFrames)
{
	if (!m_bInitialized)
	{
		std::memset(pOutBuffer, 0, nFrames * 2 * sizeof(float));
		return;
	}

	EnableFlushToZero();

	const float nTarget = Variants[m_nVariant].nGain * m_nVolume * m_nExpression * OutputScale;

	while (nFrames)
	{
		if (m_nBlockPos == BlockFrames)
		{
			BristolHostRender(m_Block);

			// Hlasitost s lineární rampou přes blok (bez cvaknutí)
			const float nStep = (nTarget - m_nGain) / BlockFrames;
			for (unsigned i = 0; i < BlockFrames; ++i)
			{
				m_nGain += nStep;
				m_Block[i * 2] *= m_nGain;
				m_Block[i * 2 + 1] *= m_nGain;
			}
			m_nGain = nTarget;
			m_nBlockPos = 0;
		}

		const size_t nCount = nFrames < BlockFrames - m_nBlockPos ? nFrames : BlockFrames - m_nBlockPos;
		std::memcpy(pOutBuffer, m_Block + m_nBlockPos * 2, nCount * 2 * sizeof(float));
		pOutBuffer += nCount * 2;
		m_nBlockPos += nCount;
		nFrames -= nCount;
	}
}

const char* CBristolCore::GetVariantName(unsigned nVariant)
{
	return nVariant < VariantCount ? Variants[nVariant].pName : "";
}

bool CBristolCore::SetVariant(unsigned nVariant)
{
	if (!m_bInitialized || nVariant >= VariantCount)
		return false;

	const TVariant& Variant = Variants[nVariant];
	BristolHostAllNotesOff();
	BristolHostSelect(Variant.nEmulation);
	m_nVariant = nVariant;

	// Znovu celá paměť: parametry operátorů sdílí paleta všech emulací
	return LoadPreset(Variant, m_nPreset[nVariant]);
}

unsigned CBristolCore::GetPresetCount() const
{
	return static_cast<unsigned>(BristolGuiGetPresetCount(Variants[m_nVariant].nEmulation));
}

void CBristolCore::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	const TVariant& Variant = Variants[m_nVariant];
	const int nLocation = BristolGuiGetPresetLocation(Variant.nEmulation, static_cast<int>(m_nPreset[m_nVariant]));
	snprintf(pBuffer, nSize, "%s %d", Variant.pShort, nLocation);
}

bool CBristolCore::SetPreset(unsigned nPreset)
{
	if (!m_bInitialized || nPreset >= GetPresetCount())
		return false;

	m_nPreset[m_nVariant] = nPreset;
	return LoadPreset(Variants[m_nVariant], nPreset);
}

unsigned CBristolCore::GetVoices(unsigned nVariant) const
{
	return nVariant < VariantCount ? static_cast<unsigned>(BristolHostGetVoices(Variants[nVariant].nEmulation)) : 0;
}

unsigned CBristolCore::GetActiveVoices() const
{
	return m_bInitialized ? static_cast<unsigned>(BristolHostGetActiveVoices()) : 0;
}

unsigned long CBristolCore::GetAllocatedBytes() const
{
	return BristolHostGetAllocatedBytes();
}
