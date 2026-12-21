//
// solinacore.cpp
//
// ACRSynth: ARP / Eminent Solina String Ensemble engine over the PicoFaceSM
// DSP (src/synth/solina/picofacesm, GPL-3.0-or-later; models from
// string-machine, BSL-1.0).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/solina/solinacore.h"

#include <new>

#include "solina/solina.h"

namespace
{
	// Varianta = kalibrace ensemble a výstupu, vše ostatní je z presetu.
	// "Solina" = výchozí hodnoty PicoFaceSM (SOLINA_MOD_DEFAULTS v solina.cpp),
	// "String Machine" = kalibrace string-machine (tremolo 0,3071, rekonstrukční
	// filtr podle schématu, plná šíře – README PicoFaceSM, odchylky 5, 6, 11),
	// "Phaser" = Solina s phaserem remaku Behringer, "Mono 1974" = mono jako originál.
	struct TVariant
	{
		const char* pName;
		float TremoloRate, TremoloDepth, ChorusRate, ChorusDepth, EnsembleTone, Width, Phaser, PhaserRate, PhaserColor;
	};

	const TVariant VariantTable[CSolinaCore::Variants] = {
		{"Solina", 0.4717f, 0.1000f, 0.4675f, 0.9055f, 0.2000f, 0.7000f, 0.0f, 0.25f, 0.50f},
		{"String Machine", 0.4717f, 0.3071f, 0.4675f, 0.9055f, 0.5000f, 1.0000f, 0.0f, 0.25f, 0.50f},
		{"Solina Phaser", 0.4717f, 0.1000f, 0.4675f, 0.9055f, 0.2000f, 0.7000f, 1.0f, 0.25f, 0.50f},
		{"Mono 1974", 0.4717f, 0.1000f, 0.4675f, 0.9055f, 0.2000f, 0.0000f, 0.0f, 0.25f, 0.50f},
	};

	// Preset = přední panel Soliny (registry, Bass Volume, Crescendo, Sustain,
	// Volume, Tune). Prvních osm je převzato z programů PicoFaceSM
	// (solinaPrograms v solina.cpp), poslední dva jsou doplněné kombinace.
	struct TPreset
	{
		const char* pName;
		float Panel[SOLINA_TUNE + 1];
	};

	const TPreset PresetTable[CSolinaCore::Presets] = {
		// CBass Cello Viola Violin Trump Horn  BassV  Cresc  Sust   Vol    Tune
		{"Violin", {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.70f, 0.18f, 0.35f, 0.80f, 0.50f}},
		{"Viola+Violin", {0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.70f, 0.22f, 0.40f, 0.72f, 0.50f}},
		{"Full Strings", {1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.75f, 0.25f, 0.45f, 0.62f, 0.50f}},
		{"Cello+Viola", {0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.80f, 0.28f, 0.45f, 0.75f, 0.50f}},
		{"Brass", {0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.70f, 0.10f, 0.25f, 0.78f, 0.50f}},
		{"Strings+Brass", {0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.70f, 0.20f, 0.40f, 0.68f, 0.50f}},
		{"Contrabass", {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.90f, 0.15f, 0.30f, 0.85f, 0.50f}},
		{"Slow Swell", {0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.70f, 0.62f, 0.70f, 0.70f, 0.50f}},
		{"Cello+Bass", {1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.85f, 0.22f, 0.40f, 0.85f, 0.50f}},
		{"Viola+Horn", {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.70f, 0.20f, 0.40f, 0.75f, 0.50f}},
	};

	// Výchozí ladění filtrů registrů (SOLINA_TONE_DEFAULTS v solina.cpp)
	constexpr float ToneLowpassDefault = 0.3150f;
	constexpr float FormantDefault = 0.4550f;

	// Knob Tone (CC 74): 64 = výchozí, rozsah +-0,25 parametru = +-20 půltónů
	constexpr float ToneRange = 0.25f;

	inline float Clamp01(float n) { return n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n); }
	inline float CCValue(uint8_t nValue) { return nValue / 127.0f; }
}

CSolinaCore::CSolinaCore(unsigned nSampleRate)
	: m_pSolina(new (std::nothrow) Solina()),
	  m_nVariant(0),
	  m_nPreset(0),
	  m_nExpression(1.0f),
	  m_nToneOffset(0.0f)
{
	if (!m_pSolina)
		return;

	m_pSolina->setSampleRate(static_cast<float>(nSampleRate));
	SetPreset(0);
}

CSolinaCore::~CSolinaCore()
{
	delete m_pSolina;
}

const char* CSolinaCore::GetVariantName(unsigned nVariant)
{
	return nVariant < Variants ? VariantTable[nVariant].pName : "";
}

const char* CSolinaCore::GetPresetName(unsigned nPreset)
{
	return nPreset < Presets ? PresetTable[nPreset].pName : "";
}

void CSolinaCore::SetVariant(unsigned nVariant)
{
	if (nVariant >= Variants)
		return;
	m_nVariant = nVariant;
	ApplyVariant();
}

// Preset nastaví přední panel a vrátí kalibraci varianty i tón (zruší posuny knobů)
void CSolinaCore::SetPreset(unsigned nPreset)
{
	if (nPreset >= Presets)
		return;
	m_nPreset = nPreset;

	const TPreset& Preset = PresetTable[nPreset];
	for (int i = 0; i <= SOLINA_TUNE; ++i)
		m_pSolina->setParameter(i, Preset.Panel[i]);

	m_nToneOffset = 0.0f;
	ApplyVariant();
}

void CSolinaCore::ApplyVariant()
{
	const TVariant& V = VariantTable[m_nVariant];
	m_pSolina->setParameter(SOLINA_ENSEMBLE, 1.0f);
	m_pSolina->setParameter(SOLINA_TREMOLO_RATE, V.TremoloRate);
	m_pSolina->setParameter(SOLINA_TREMOLO_DEPTH, V.TremoloDepth);
	m_pSolina->setParameter(SOLINA_CHORUS_RATE, V.ChorusRate);
	m_pSolina->setParameter(SOLINA_CHORUS_DEPTH, V.ChorusDepth);
	m_pSolina->setParameter(SOLINA_ENSEMBLE_TONE, V.EnsembleTone);
	m_pSolina->setParameter(SOLINA_ENSEMBLE_WIDTH, V.Width);
	m_pSolina->setParameter(SOLINA_PHASER, V.Phaser);
	m_pSolina->setParameter(SOLINA_PHASER_RATE, V.PhaserRate);
	m_pSolina->setParameter(SOLINA_PHASER_COLOR, V.PhaserColor);
	ApplyTone();
}

void CSolinaCore::ApplyTone()
{
	m_pSolina->setParameter(SOLINA_TONE_LOWPASS, Clamp01(ToneLowpassDefault + m_nToneOffset));
	m_pSolina->setParameter(SOLINA_FORMANT, Clamp01(FormantDefault + m_nToneOffset));
}

void CSolinaCore::ControlChange(uint8_t nCC, uint8_t nValue)
{
	const float nNorm = CCValue(nValue);

	switch (nCC)
	{
		// Přední panel: Crescendo (náběh), Sustain (doznění)
		case 73: m_pSolina->setParameter(SOLINA_CRESCENDO, nNorm); break;
		case 72: m_pSolina->setParameter(SOLINA_SUSTAIN, nNorm); break;

		// Ensemble: hloubka pomalé modulace (0 = ensemble vypnutý jako tlačítko
		// originálu), rychlost, hloubka a rychlost tremola, šíře sterea
		case 93:
			m_pSolina->setParameter(SOLINA_ENSEMBLE, nValue > 0 ? 1.0f : 0.0f);
			m_pSolina->setParameter(SOLINA_CHORUS_DEPTH, nNorm);
			break;
		case 76: m_pSolina->setParameter(SOLINA_CHORUS_RATE, nNorm); break;
		case 92: m_pSolina->setParameter(SOLINA_TREMOLO_DEPTH, nNorm); break;
		case 77: m_pSolina->setParameter(SOLINA_TREMOLO_RATE, nNorm); break;
		case 94: m_pSolina->setParameter(SOLINA_ENSEMBLE_WIDTH, nNorm); break;

		// Tón: posun filtrů smyčců i formantu žesťů (64 = výchozí)
		case 74:
			m_nToneOffset = (nNorm - 64.0f / 127.0f) * 2.0f * ToneRange;
			ApplyTone();
			break;

		// Phaser (remake Behringer): 0 = vypnuto, jinak barva (zpětná vazba)
		case 95:
			m_pSolina->setParameter(SOLINA_PHASER, nValue > 0 ? 1.0f : 0.0f);
			m_pSolina->setParameter(SOLINA_PHASER_COLOR, nNorm);
			break;

		// Registry jako úrovně 0..1 (táhla): Contrabass, Cello, Viola, Violin,
		// Trumpet, Horn; CC 108 = Bass Volume
		case 102: m_pSolina->setParameter(SOLINA_CONTRABASS, nNorm); break;
		case 103: m_pSolina->setParameter(SOLINA_CELLO, nNorm); break;
		case 104: m_pSolina->setParameter(SOLINA_VIOLA, nNorm); break;
		case 105: m_pSolina->setParameter(SOLINA_VIOLIN, nNorm); break;
		case 106: m_pSolina->setParameter(SOLINA_TRUMPET, nNorm); break;
		case 107: m_pSolina->setParameter(SOLINA_HORN, nNorm); break;
		case 108: m_pSolina->setParameter(SOLINA_BASS_VOLUME, nNorm); break;

		case 11: m_nExpression = nNorm; break;

		// Bank select se ignoruje; CC 7, 64, 120, 121, 123 zpracuje PicoFaceSM
		case 121:
			m_nExpression = 1.0f;
			m_pSolina->processMidiController(nCC, nValue);
			break;
		default:
			m_pSolina->processMidiController(nCC, nValue);
			break;
	}
}

void CSolinaCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
		case 0x80: m_pSolina->noteOff(nData1); break;
		// Solina nezná dynamiku (brána je jen otevřená / zavřená)
		case 0x90: m_pSolina->noteOn(nData1, nData2); break;
		case 0xB0: ControlChange(nData1, nData2); break;
		case 0xC0: SetPreset(nData1 % Presets); break;
		// Ohyb ladí hlavní oscilátor (celou děličku), +-2 půltóny jako PicoFaceSM
		case 0xE0: m_pSolina->setPitchBend(nData1 | (nData2 << 7)); break;
		default: break;
	}
}

void CSolinaCore::AllSoundOff()
{
	m_pSolina->processMidiController(123, 0);
	m_pSolina->resetControllers();
	m_pSolina->resetVoices();
}

void CSolinaCore::Render(float* pOutBuffer, size_t nFrames)
{
	while (nFrames > 0)
	{
		const size_t nCount = nFrames < ChunkFrames ? nFrames : ChunkFrames;
		m_pSolina->processFloat(m_Left, m_Right, static_cast<int>(nCount));
		for (size_t i = 0; i < nCount; ++i)
		{
			*pOutBuffer++ = m_Left[i] * m_nExpression;
			*pOutBuffer++ = m_Right[i] * m_nExpression;
		}
		nFrames -= nCount;
	}
}

unsigned CSolinaCore::GetActiveKeys() const
{
	return static_cast<unsigned>(m_pSolina->getActiveKeys());
}
