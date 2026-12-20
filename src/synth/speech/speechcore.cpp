//
// speechcore.cpp
//
// ACRSynth: engine Speech – zpívající řečové čipy, viz speechcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/speech/speechcore.h"

#include <math.h>
#include <string.h>

#include "synth/speech/chipmea8000.h"
#include "synth/speech/chipsp0256.h"
#include "synth/speech/chiptms5220.h"
#include "synth/speech/chipvotrax.h"
#include "synth/speech/speechphonemes.h"

using namespace acr::sound;

namespace
{
	constexpr float Pi = 3.14159265358979f;
	constexpr double PiD = 3.14159265358979323846;
	constexpr unsigned ControlInterval = 32;   // výška a filtry každých 32 vzorků výstupu
	constexpr int TMSFrameMs = 25;
	constexpr int MEAFrameMs = 16;
	// TMS: bajty dat dopředu v čipu (rámec má nejvýš 50 bitů; méně = kratší zpoždění puštění klávesy)
	constexpr size_t TMSPending = 8;

	struct TPreset
	{
		const char* pName;
		const char* pText;
	};

	// Věty ve fonémech SAM: mezera = hranice slova, '-' = hranice slabiky
	const TPreset Presets[] = {
		{"Aah", "AA"},
		{"Ooh", "UW"},
		{"La", "LAA"},
		{"Do Re Mi", "DOW REY MIY FAA SOW LAA TIY DOW"},
		{"Hello world", "/HEH-LOW WERLD"},
		{"One two three", "WAHN TUW THRIY FOWR FAYV SIHKS SEH-VEHN EYT NAYN TEHN"},
		{"ACR Synth", "EY SIY AAR SIHNTH"},
		{"Daisy Bell", "DEY-ZIY DEY-ZIY GIHV MIY YOHR AEN-SER DUW AYM /HAEF KREY-ZIY AOL FOHR DHAH LAHV AHV YUW"},
		{"Vowels", "AA EH IY OW UW"},
		{"Robot", "AY AEM AH ROW-BAAT"},
		{"SysEx text", nullptr},
	};
	constexpr size_t PresetCount = sizeof(Presets) / sizeof(Presets[0]);
	const char* const DefaultSysExText = "AA";

	// Výstup čipů → -1..1 (změřeno v tests/speech: špičky vět kolem 0,5, RMS kolem 0,08)
	const float ChipGain[CSpeechCore::ChipCount] = {1.0f, 1.0f, 1.0f, 1.0f, 0.4f};
	// Pulzní buzení je s výškou hlasitější (víc pulzů za sekundu): zisk (PitchRef / f)^exponent
	const float PitchCompensation[CSpeechCore::ChipCount] = {0.5f, 0.0f, 0.5f, 0.5f, 0.4f};
	constexpr float PitchRef = 220.0f;

	inline float ClampF(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

	bool IsTMS(CSpeechCore::TChip Chip) { return Chip == CSpeechCore::ChipTMS5220 || Chip == CSpeechCore::ChipTMS5100; }
	bool IsFormantChip(CSpeechCore::TChip Chip) { return IsTMS(Chip) || Chip == CSpeechCore::ChipMEA8000; }

	// Mnohočlen A(z) = 1 + a1 z^-1 + … z rezonancí (F, B) na frekvenci fs
	int AddResonance(double* a, int nOrder, double F, double B, double fs)
	{
		const double r = exp(-PiD * B / fs);
		const double c1 = -2.0 * r * cos(2.0 * PiD * F / fs);
		const double c2 = r * r;
		double t[16];
		for (int i = 0; i <= nOrder + 2; ++i)
		{
			double v = i <= nOrder ? a[i] : 0.0;
			if (i >= 1 && i - 1 <= nOrder) v += c1 * a[i - 1];
			if (i >= 2 && i - 2 <= nOrder) v += c2 * a[i - 2];
			t[i] = v;
		}
		for (int i = 0; i <= nOrder + 2; ++i)
			a[i] = t[i];
		return nOrder + 2;
	}

	// Step-down: A(z) → odrazové koeficienty k[1..p] (mřížka jako v TMS5220:
	// A_m(z) = A_m-1(z) + k_m z^-m A_m-1(1/z))
	void StepDown(const double* a, int p, double* k)
	{
		double c[16], t[16];
		for (int i = 0; i <= p; ++i)
			c[i] = a[i];
		for (int m = p; m >= 1; --m)
		{
			double km = c[m];
			if (km > 0.995) km = 0.995;
			if (km < -0.995) km = -0.995;
			k[m] = km;
			const double d = 1.0 - km * km;
			for (int j = 1; j < m; ++j)
				t[j] = (c[j] - km * c[m - j]) / d;
			for (int j = 1; j < m; ++j)
				c[j] = t[j];
		}
	}

	int NearestLog(const int16_t* pTable, int nFirst, int nLast, float nValue)
	{
		int nBest = nFirst;
		float nBestDist = 1e30f;
		const float nLog = logf(nValue > 1e-3f ? nValue : 1e-3f);
		for (int i = nFirst; i <= nLast; ++i)
		{
			const float v = pTable[i] > 0 ? (float)pTable[i] : 1e-3f;
			const float d = fabsf(logf(v) - nLog);
			if (d < nBestDist)
			{
				nBestDist = d;
				nBest = i;
			}
		}
		return nBest;
	}

	int NearestLin(const int16_t* pTable, int nCount, float nValue)
	{
		int nBest = 0;
		float nBestDist = 1e30f;
		for (int i = 0; i < nCount; ++i)
		{
			const float d = fabsf((float)pTable[i] - nValue);
			if (d < nBestDist)
			{
				nBestDist = d;
				nBest = i;
			}
		}
		return nBest;
	}
}

CSpeechCore::CSpeechCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_Chip(ChipCount),
	  m_pChip(nullptr),
	  m_nPreset(0),
	  m_SysExText(DefaultSysExText),
	  m_nNextSyllable(0),
	  m_nLastSyllable(0),
	  m_nQueueHead(0),
	  m_nQueueCount(0),
	  m_nHold(-1),
	  m_bHolding(false),
	  m_nHoldEmitted(0),
	  m_nFrameUnit(-1),
	  m_nFrameLeft(0),
	  m_bTalking(false),
	  m_bStopSent(false),
	  m_nBitAcc(0),
	  m_nBitCount(0),
	  m_nChannel(-1),
	  m_nBendRange(2),
	  m_nNoteCount(0),
	  m_bSustain(false),
	  m_bSustained(false),
	  m_nVelocity(100),
	  m_bSpeakMode(false),
	  m_nCurNote(60.0f),
	  m_nTargetNote(60.0f),
	  m_nPitchHz(0.0f),
	  m_nVibPhase(0.0f),
	  m_nVibTime(0.0f),
	  m_nPos(0.0),
	  m_nStep(0.0),
	  m_nS0(0.0f),
	  m_nS1(0.0f),
	  m_nControlLeft(1),
	  m_nGain(0.0f),
	  m_nGainTarget(0.0f),
	  m_nDcX(0.0f),
	  m_nDcY(0.0f),
	  m_nDcR(1.0f - 2.0f * Pi * 20.0f / (float)nSampleRate),
	  m_nCutoff(0.0f),
	  m_B0(1.0f), m_B1(0.0f), m_B2(0.0f), m_A1(0.0f), m_A2(0.0f),
	  m_X1(0.0f), m_X2(0.0f), m_Y1(0.0f), m_Y2(0.0f),
	  m_nLastWritten(-1)
{
	memset(m_Queue, 0, sizeof(m_Queue));
	memset(m_Notes, 0, sizeof(m_Notes));
	memset(m_LastMEAFrame, 0, sizeof(m_LastMEAFrame));
	memset(m_TMSEnergy, 0, sizeof(m_TMSEnergy));
	memset(m_TMSK, 0, sizeof(m_TMSK));
	memset(m_MEAFrame, 0, sizeof(m_MEAFrame));
	m_nBend = 0;
	ResetControllers();
	m_Text = Presets[0].pText;
}

CSpeechCore::~CSpeechCore()
{
	delete m_pChip;
}

const char* CSpeechCore::GetChipName(TChip Chip)
{
	switch (Chip)
	{
	case ChipSP0256: return "SP0256-AL2";
	case ChipVotrax: return "Votrax SC-01A";
	case ChipTMS5220: return "TMS5220";
	case ChipTMS5100: return "TMS5100";
	case ChipMEA8000: return "MEA 8000";
	default: return "";
	}
}

void CSpeechCore::SetRom(TChip Chip, const uint8_t* pData, size_t nSize)
{
	if (Chip == ChipSP0256 && nSize == SP0256RomSize)
		m_RomSP0256.assign(pData, pData + nSize);
	else if (Chip == ChipVotrax && nSize == VotraxRomSize)
		m_RomVotrax.assign(pData, pData + nSize);
}

bool CSpeechCore::IsChipAvailable(TChip Chip) const
{
	switch (Chip)
	{
	case ChipSP0256: return !m_RomSP0256.empty();
	case ChipVotrax: return !m_RomVotrax.empty();
	case ChipTMS5220:
	case ChipTMS5100:
	case ChipMEA8000: return true;
	default: return false;
	}
}

bool CSpeechCore::SetChip(TChip Chip)
{
	if (!IsChipAvailable(Chip))
		return false;

	SpeechChip* pChip = nullptr;
	switch (Chip)
	{
	case ChipSP0256:
	{
		ChipSp0256* p = new ChipSp0256();
		p->writeMemory(0, 0x1000, m_RomSP0256.data(), m_RomSP0256.size());
		pChip = p;
		break;
	}
	case ChipVotrax:
	{
		acr::sound::ChipVotrax* p = new acr::sound::ChipVotrax();
		p->setRom(m_RomVotrax.data());
		pChip = p;
		break;
	}
	case ChipTMS5220: pChip = new ChipTms5220(ChipTms5220::TMS5220); break;
	case ChipTMS5100: pChip = new ChipTms5220(ChipTms5220::TMS5100); break;
	case ChipMEA8000: pChip = new ChipMea8000(); break;
	default: return false;
	}
	pChip->reset();

	delete m_pChip;
	m_pChip = pChip;
	m_Chip = Chip;
	PrepareFormantTables();
	Compile();
	ResetVoice();
	return true;
}

size_t CSpeechCore::GetPresetCount()
{
	return PresetCount;
}

const char* CSpeechCore::GetPresetName(size_t nIndex)
{
	return nIndex < PresetCount ? Presets[nIndex].pName : "";
}

const char* CSpeechCore::GetPresetText(size_t nIndex)
{
	return nIndex < PresetCount && Presets[nIndex].pText ? Presets[nIndex].pText : "";
}

bool CSpeechCore::SetPreset(size_t nIndex)
{
	if (nIndex >= PresetCount)
		return false;
	m_nPreset = nIndex;
	m_Text = Presets[nIndex].pText ? Presets[nIndex].pText : m_SysExText;
	Compile();
	m_nNextSyllable = 0;
	m_nLastSyllable = 0;
	return true;
}

bool CSpeechCore::SetText(const char* pText)
{
	if (!pText || !*pText || strlen(pText) > MaxTextLength)
		return false;
	// ověření: celý text se musí rozložit na fonémy
	static SamToken Tokens[512];
	if (samTokenize(pText, Tokens, 512) <= 0)
		return false;
	m_SysExText = pText;
	return SetPreset(PresetCount - 1);
}

// --- věta → slabiky ---------------------------------------------------------------

bool CSpeechCore::Compile()
{
	m_Syllables.clear();
	static SamToken T[512];
	const int n = samTokenize(m_Text.c_str(), T, 512);
	if (n <= 0 || !m_pChip)
		return false;

	auto Units = [&](int i, uint8_t* pOut) -> int {
		switch (m_Chip)
		{
		case ChipSP0256: return sp0256Token(T, n, i, pOut);
		case ChipVotrax: return votraxToken(T, n, i, 0, pOut);
		default: return formantToken(T, n, i, pOut);
		}
	};

	int a = 0;
	while (a < n)
	{
		while (a < n && samIsBoundary(T[a].ph))
			++a;
		if (a >= n)
			break;
		int b = a;
		while (b < n && !samIsBoundary(T[b].ph))
			++b;

		TSyllable S;
		S.nHold = -1;
		int v = -1;
		for (int i = a; i < b; ++i)
			if (samIsVowel(T[i].ph))
			{
				v = i;
				break;
			}

		for (int i = a; i < b; ++i)
		{
			uint8_t U[2];
			const int k = Units(i, U);
			if (samIsPunct(T[i].ph))
			{
				S.Pause.insert(S.Pause.end(), U, U + k);
				continue;
			}
			if (v < 0 || i < v)
				S.Onset.insert(S.Onset.end(), U, U + k);
			else if (i > v)
				S.Coda.insert(S.Coda.end(), U, U + k);
			else
			{
				const int nHold = m_Chip == ChipSP0256 ? holdSp0256(T, n, i) : (k > 0 ? U[0] : -1);
				S.nHold = nHold;
				int nFrom = (k > 0 && U[0] == nHold) ? 1 : 0;
				S.Tail.insert(S.Tail.end(), U + nFrom, U + k);
			}
		}

		// Popis slabiky pro displej (bez číslic přízvuku)
		static const char* const Names[] = {
			" ", ".", "?", ",", "-", "IY", "IH", "EH", "AE", "AA", "AH", "AO", "UH", "AX", "IX", "ER", "UX", "OH",
			"RX", "LX", "WX", "YX", "WH", "R", "L", "W", "Y", "M", "N", "NX", "DX", "Q", "S", "SH", "F", "TH",
			"/H", "/X", "Z", "ZH", "V", "DH", "CH", "J", "EY", "AY", "OY", "AW", "OW", "UW", "B", "D", "G", "GX",
			"P", "T", "K", "KX", "UL", "UM", "UN"};
		for (int i = a; i < b; ++i)
			if (T[i].ph < sizeof(Names) / sizeof(Names[0]))
				S.Label += Names[T[i].ph];

		const bool bOnlyPause = S.Onset.empty() && S.nHold < 0 && S.Tail.empty() && S.Coda.empty();
		if (bOnlyPause)
		{
			if (!m_Syllables.empty())
				m_Syllables.back().Pause.insert(m_Syllables.back().Pause.end(), S.Pause.begin(), S.Pause.end());
		}
		else
			m_Syllables.push_back(S);
		a = b;
	}

	if (m_nNextSyllable >= m_Syllables.size())
		m_nNextSyllable = 0;
	if (m_nLastSyllable >= m_Syllables.size())
		m_nLastSyllable = 0;
	return !m_Syllables.empty();
}

const char* CSpeechCore::GetSyllableText() const
{
	return m_nLastSyllable < m_Syllables.size() ? m_Syllables[m_nLastSyllable].Label.c_str() : "";
}

// --- formanty → rámce TMS / MEA ---------------------------------------------------

void CSpeechCore::PrepareFormantTables()
{
	if (!m_pChip || !IsFormantChip(m_Chip))
		return;

	if (IsTMS(m_Chip))
	{
		const ChipTms5220::Coeffs& C = static_cast<ChipTms5220*>(m_pChip)->coeffs();
		const double fs = 8000.0;
		double gRefVoiced = 1.0, gRefUnvoiced = 1.0;
		double Gain[FU_COUNT];

		for (int u = 0; u < FU_COUNT; ++u)
		{
			const FormantData& F = formantData(u);
			double A[16] = {1.0};
			int p = 0;
			if (F.voiced)
			{
				p = AddResonance(A, p, F.f1, F.nasal ? 150.0 : 70.0, fs);
				p = AddResonance(A, p, F.f2, 100.0, fs);
				p = AddResonance(A, p, F.f3, 160.0, fs);
				p = AddResonance(A, p, 3300.0, 250.0, fs);
				p = AddResonance(A, p, 3750.0, 300.0, fs);
			}
			else
			{
				p = AddResonance(A, p, F.f2, 300.0, fs);
				p = AddResonance(A, p, F.f3, 400.0, fs);
			}
			double K[16] = {0.0};
			StepDown(A, p, K);

			double g = 1.0;
			for (int i = 0; i < 10; ++i)
			{
				const int nIdx = NearestLin(C.k[i], 1 << C.kbits[i], i < p ? (float)(K[i + 1] * 512.0) : 0.0f);
				m_TMSK[u][i] = (uint8_t)nIdx;
				if (i < p)
				{
					const double kq = C.k[i][nIdx] / 512.0;
					g *= 1.0 - kq * kq;
				}
			}
			Gain[u] = g;
			if (u == FU_AA)
				gRefVoiced = g;
			if (u == FU_SH)
				gRefUnvoiced = g;
		}

		// Energie: výstup ~ E / sqrt(g); hlasitost jednotek podle tabulky formantů
		for (int u = 0; u < FU_COUNT; ++u)
		{
			const FormantData& F = formantData(u);
			if (!F.amp)
			{
				m_TMSEnergy[u] = 0;
				continue;
			}
			const double gRef = F.voiced ? gRefVoiced : gRefUnvoiced;
			const double nRef = F.voiced ? C.energy[13] : C.energy[12];
			const float E = (float)(nRef * F.amp / 100.0 * sqrt(Gain[u] / gRef));
			int16_t Energy[16];
			for (int i = 0; i < 16; ++i)
				Energy[i] = (int16_t)C.energy[i];
			m_TMSEnergy[u] = (uint8_t)NearestLog(Energy, 1, 14, E);
		}
	}
	else
	{
		// MEA 8000: rezonátory jako v čipu, hlasitost změřená simulací (pila / šum)
		const ChipMea8000::Tables Tab = ChipMea8000::tables();
		const float fs = 8000.0f;
		for (int u = 0; u < FU_COUNT; ++u)
		{
			const FormantData& F = formantData(u);
			const int nF1 = F.voiced ? NearestLin(Tab.fm1, 32, F.f1) : 0;
			const int nF2 = NearestLin(Tab.fm2, 32, F.f2);
			const int nF3 = NearestLin(Tab.fm3, 8, F.f3);
			const int nBw1 = F.voiced ? (F.nasal ? 1 : 2) : 0;
			const int nBw2 = F.voiced ? 2 : 1;
			const int nBw3 = 1, nBw4 = 0;
			uint8_t* pFrame = m_MEAFrame[u];
			pFrame[0] = (uint8_t)((nBw1 << 6) | (nBw2 << 4) | (nBw3 << 2) | nBw4);
			pFrame[1] = (uint8_t)((nF3 << 5) | nF2);
			pFrame[2] = (uint8_t)(nF1 << 3);
			pFrame[3] = (uint8_t)((1 << 5) | (F.voiced ? 0 : 16));   // 16 ms, bez změny výšky / šum
			if (!F.amp)
				continue;

			const float Fm[4] = {(float)Tab.fm1[nF1], (float)Tab.fm2[nF2], (float)Tab.fm3[nF3], (float)Tab.fm4};
			const float Bw[4] = {(float)Tab.bw[nBw1], (float)Tab.bw[nBw2], (float)Tab.bw[nBw3], (float)Tab.bw[nBw4]};
			float Out[4] = {0}, Last[4] = {0};
			float nPhase = 0.0f, nSum = 0.0f;
			uint32_t nRng = 1;
			const int nSamples = 1600;
			for (int s = 0; s < nSamples; ++s)
			{
				float x;
				if (F.voiced)
				{
					nPhase += 125.0f / fs;
					if (nPhase >= 1.0f) nPhase -= 1.0f;
					x = 2.0f * nPhase - 1.0f;
				}
				else
				{
					nRng = nRng * 1103515245u + 12345u;
					x = (float)((int32_t)((nRng >> 8) & 0x3FF) - 512) / 512.0f;
				}
				for (int i = 0; i < 4; ++i)
				{
					const float b = 2.0f * cosf(2.0f * Pi * Fm[i] / fs);
					const float c = -expf(-Pi * Bw[i] / fs);
					const float next = x - c * (b * Out[i] + c * Last[i]);
					Last[i] = Out[i];
					Out[i] = next;
					x = next;
				}
				if (s >= nSamples / 2)
					nSum += x * x;
			}
			const float nRms = sqrtf(nSum / (nSamples / 2));
			// cíl: RMS 3000 při hlasitosti 100 (špičky pod 32767)
			const float nAmpl = 3000.0f * F.amp / 100.0f / (8.0f * (nRms > 1e-6f ? nRms : 1e-6f)) * 1000.0f;
			const int nIdx = NearestLog(Tab.ampl, 1, 15, nAmpl);
			pFrame[2] |= (uint8_t)(nIdx >> 1);
			pFrame[3] |= (uint8_t)((nIdx & 1) << 7);
		}
	}
}

void CSpeechCore::PutBits(uint32_t nValue, int nBits)
{
	// pole MSB napřed, bajty se čtou od bitu 0
	for (int b = nBits - 1; b >= 0; --b)
	{
		m_nBitAcc |= ((nValue >> b) & 1u) << m_nBitCount;
		if (++m_nBitCount == 8)
		{
			m_Bytes.push_back((uint8_t)m_nBitAcc);
			m_nBitAcc = 0;
			m_nBitCount = 0;
		}
	}
}

void CSpeechCore::FlushBits()
{
	if (m_nBitCount)
	{
		m_Bytes.push_back((uint8_t)m_nBitAcc);
		m_nBitAcc = 0;
		m_nBitCount = 0;
	}
}

void CSpeechCore::EncodeTMSFrame(int nUnit)
{
	const ChipTms5220::Coeffs& C = static_cast<ChipTms5220*>(m_pChip)->coeffs();
	if (nUnit < 0)
	{
		PutBits(0xF, 4);   // STOP
		return;
	}
	const FormantData& F = formantData(nUnit);
	const int E = m_TMSEnergy[nUnit];
	PutBits((uint32_t)E, 4);
	if (E == 0)
		return;
	PutBits(0, 1);                              // bez opakování
	PutBits(F.voiced ? 1u : 0u, C.pitchBits);   // znělý: výšku určuje setPitch()
	const int nK = F.voiced ? 10 : 4;
	for (int i = 0; i < nK; ++i)
		PutBits(m_TMSK[nUnit][i], C.kbits[i]);
}

void CSpeechCore::EncodeMEAFrame(int nUnit)
{
	uint8_t Frame[4];
	const FormantData& F = formantData(nUnit);
	if (F.amp)
		memcpy(Frame, m_MEAFrame[nUnit], 4);
	else
	{
		// ticho: formanty předchozího rámce, amplituda 0
		memcpy(Frame, m_LastMEAFrame, 4);
		Frame[2] &= 0xF8;
		Frame[3] &= 0x7F;
	}
	memcpy(m_LastMEAFrame, Frame, 4);
	ChipMea8000* pMea = static_cast<ChipMea8000*>(m_pChip);
	if (!pMea->busy())
	{
		// první bajt = výška / 2 (při zpěvu ji přepíše setPitch)
		const uint8_t Start[5] = {60, Frame[0], Frame[1], Frame[2], Frame[3]};
		pMea->appendData(Start, 5);
	}
	else
		pMea->appendData(Frame, 4);
}

// --- fronta a obsluha čipu ----------------------------------------------------------

void CSpeechCore::QueuePush(uint8_t nCode)
{
	if (m_nQueueCount >= QueueSize)
		return;
	m_Queue[(m_nQueueHead + m_nQueueCount) % QueueSize] = nCode;
	++m_nQueueCount;
}

bool CSpeechCore::QueuePop(uint8_t& nCode)
{
	if (!m_nQueueCount)
		return false;
	nCode = m_Queue[m_nQueueHead];
	m_nQueueHead = (m_nQueueHead + 1) % QueueSize;
	--m_nQueueCount;
	return true;
}

void CSpeechCore::WriteCode(uint8_t nCode)
{
	if (m_Chip == ChipVotrax)
	{
		m_pChip->write(1, (uint8_t)(nCode >> 6));
		m_pChip->write(0, (uint8_t)(nCode & 0x3F));
	}
	else
		m_pChip->write(0, nCode);
	m_nLastWritten = nCode;
}

int CSpeechCore::NextFrameUnit()
{
	if (m_nFrameLeft > 0)
	{
		--m_nFrameLeft;
		return m_nFrameUnit;
	}
	uint8_t nCode;
	if (QueuePop(nCode))
	{
		const int nFrameMs = IsTMS(m_Chip) ? TMSFrameMs : MEAFrameMs;
		const int nFrames = (formantData(nCode).durMs + nFrameMs / 2) / nFrameMs;
		m_nFrameUnit = nCode;
		m_nFrameLeft = (nFrames > 1 ? nFrames : 1) - 1;
		if (nCode == m_nHold)
			++m_nHoldEmitted;
		return nCode;
	}
	if (m_bHolding && m_nHold >= 0)
	{
		++m_nHoldEmitted;
		m_nFrameUnit = m_nHold;
		return m_nHold;
	}
	return -1;
}

void CSpeechCore::ServiceTMS()
{
	ChipTms5220* pTms = static_cast<ChipTms5220*>(m_pChip);
	if (!m_bTalking)
	{
		if (!m_nQueueCount && !(m_bHolding && m_nHold >= 0))
			return;
		// začátek: Speak External chce aspoň 16 bajtů
		m_Bytes.clear();
		m_nBitAcc = 0;
		m_nBitCount = 0;
		m_bStopSent = false;
		while (m_Bytes.size() < 16 && !m_bStopSent)
		{
			const int nUnit = NextFrameUnit();
			EncodeTMSFrame(nUnit);
			if (nUnit < 0)
			{
				FlushBits();
				m_bStopSent = true;
			}
		}
		pTms->speakExternal(m_Bytes.data(), m_Bytes.size());
		m_Bytes.clear();
		m_bTalking = true;
		return;
	}

	if (!pTms->busy())
	{
		m_bTalking = false;
		m_bStopSent = false;
		m_nBitAcc = 0;
		m_nBitCount = 0;
		return;
	}
	while (!m_bStopSent && pTms->pendingExternal() < TMSPending)
	{
		const int nUnit = NextFrameUnit();
		EncodeTMSFrame(nUnit);
		if (nUnit < 0)
		{
			FlushBits();
			m_bStopSent = true;
		}
		if (!m_Bytes.empty())
		{
			pTms->appendExternal(m_Bytes.data(), m_Bytes.size());
			m_Bytes.clear();
		}
	}
}

void CSpeechCore::ServiceMEA()
{
	ChipMea8000* pMea = static_cast<ChipMea8000*>(m_pChip);
	// čip má jeden rámec v rezervě; další se doplní, až si ho vezme
	if (pMea->pendingData())
		return;
	const int nUnit = NextFrameUnit();
	if (nUnit >= 0)
		EncodeMEAFrame(nUnit);
}

void CSpeechCore::Service()
{
	if (IsTMS(m_Chip))
	{
		ServiceTMS();
		return;
	}
	if (m_Chip == ChipMEA8000)
	{
		ServiceMEA();
		return;
	}
	// SP0256 / Votrax: další kód, když čip přijme (LRQ / A/R)
	if (!(m_pChip->read(0) & 0x80))
		return;
	uint8_t nCode;
	if (QueuePop(nCode))
	{
		if (nCode == m_nHold)
			++m_nHoldEmitted;
		WriteCode(nCode);
	}
	else if (m_bHolding && m_nHold >= 0)
	{
		++m_nHoldEmitted;
		WriteCode((uint8_t)m_nHold);
	}
}

// --- slabiky ------------------------------------------------------------------------

void CSpeechCore::ResetVoice()
{
	QueueClear();
	m_nHold = -1;
	m_bHolding = false;
	m_nHoldEmitted = 0;
	m_Rest.clear();
	m_nFrameLeft = 0;
	m_nFrameUnit = -1;
	m_bTalking = false;
	m_bStopSent = false;
	m_Bytes.clear();
	m_nBitAcc = 0;
	m_nBitCount = 0;
	m_nLastWritten = -1;
	memset(m_LastMEAFrame, 0, sizeof(m_LastMEAFrame));
	if (m_pChip)
		m_pChip->stopSpeech();
}

void CSpeechCore::StartSyllable(size_t nIndex, bool bHold)
{
	if (nIndex >= m_Syllables.size())
		return;
	const TSyllable& S = m_Syllables[nIndex];
	m_nLastSyllable = nIndex;

	QueueClear();
	m_nFrameLeft = 0;
	m_nHoldEmitted = 0;

	// Čip ještě dozní předchozí slabiku: SP0256 a TMS se přeruší (jinak by nová
	// slabika čekala na konec hlásky), Votrax přijme nový foném kdykoli
	if (m_Chip == ChipSP0256 && m_pChip->busy())
		m_pChip->stopSpeech();
	if (IsTMS(m_Chip) && m_bStopSent)
	{
		m_pChip->stopSpeech();
		m_bTalking = false;
		m_bStopSent = false;
	}

	for (uint8_t c : S.Onset)
		QueuePush(c);
	m_nHold = S.nHold;
	m_Rest.assign(S.Tail.begin(), S.Tail.end());
	m_Rest.insert(m_Rest.end(), S.Coda.begin(), S.Coda.end());
	if (m_Chip == ChipVotrax)
		m_Rest.push_back(VTX_STOP);

	m_bHolding = bHold && m_nHold >= 0;
	if (!m_bHolding)
	{
		if (m_nHold >= 0)
			QueuePush((uint8_t)m_nHold);
		for (uint8_t c : m_Rest)
			QueuePush(c);
		m_Rest.clear();
	}

	if (m_Chip == ChipVotrax)
	{
		// Votrax: první kód hned (přeruší dozvuk předchozí slabiky)
		uint8_t nCode = (uint8_t)m_nHold;
		if (QueuePop(nCode) || m_bHolding)
		{
			if (nCode == m_nHold)
				++m_nHoldEmitted;
			WriteCode(nCode);
		}
	}
}

void CSpeechCore::StartPhrase()
{
	QueueClear();
	m_nFrameLeft = 0;
	m_nHold = -1;
	m_bHolding = false;
	m_Rest.clear();
	if (m_Chip == ChipSP0256 && m_pChip->busy())
		m_pChip->stopSpeech();
	if (IsTMS(m_Chip) && m_bStopSent)
	{
		m_pChip->stopSpeech();
		m_bTalking = false;
		m_bStopSent = false;
	}
	for (const TSyllable& S : m_Syllables)
	{
		for (uint8_t c : S.Onset) QueuePush(c);
		if (S.nHold >= 0) QueuePush((uint8_t)S.nHold);
		for (uint8_t c : S.Tail) QueuePush(c);
		for (uint8_t c : S.Coda) QueuePush(c);
		for (uint8_t c : S.Pause) QueuePush(c);
	}
	if (m_Chip == ChipVotrax)
	{
		QueuePush(VTX_STOP);
		uint8_t nCode;
		if (QueuePop(nCode))
			WriteCode(nCode);
	}
	m_nLastSyllable = 0;
}

void CSpeechCore::Release()
{
	if (!m_bHolding)
		return;
	m_bHolding = false;
	if (m_nHold >= 0 && m_nHoldEmitted == 0)
		QueuePush((uint8_t)m_nHold);

	size_t nFrom = 0;
	// SP0256: držená samohláska čeká v ALD – nahradit ji rovnou dozvukem
	if (m_Chip == ChipSP0256 && !m_nQueueCount && !m_Rest.empty() && m_nLastWritten == m_nHold && m_nHoldEmitted > 1 &&
	    static_cast<ChipSp0256*>(m_pChip)->replaceLatched(m_Rest[0]))
	{
		m_nLastWritten = m_Rest[0];
		nFrom = 1;
	}
	for (size_t i = nFrom; i < m_Rest.size(); ++i)
		QueuePush(m_Rest[i]);
	m_Rest.clear();
}

// --- MIDI ---------------------------------------------------------------------------

void CSpeechCore::ResetControllers()
{
	m_nBend = 0;
	m_nModWheel = 0;
	m_nVolume = 100;
	m_nExpression = 127;
	m_nGlide = 0;
	m_nFormant = 64;
	m_nBrightness = 127;
	m_nVibRate = 64;
	m_nVibDepth = 0;
	m_nVibDelay = 32;
	m_bSustain = false;
}

void CSpeechCore::NoteOn(int nNote, int nVelocity)
{
	if (!m_pChip || m_Syllables.empty())
		return;

	// zásobník not (poslední má přednost)
	int j = 0;
	for (int i = 0; i < m_nNoteCount; ++i)
		if (m_Notes[i] != nNote)
			m_Notes[j++] = m_Notes[i];
	m_nNoteCount = j;
	const bool bLegato = m_nNoteCount > 0;
	if (m_nNoteCount >= 16)
	{
		memmove(m_Notes, m_Notes + 1, sizeof(int) * 15);
		m_nNoteCount = 15;
	}
	m_Notes[m_nNoteCount++] = nNote;
	m_bSustained = false;

	m_nVelocity = nVelocity;
	m_nTargetNote = (float)nNote;
	if (!bLegato || !m_nGlide)
		m_nCurNote = (float)nNote;
	if (!bLegato)
	{
		m_nVibTime = 0.0f;
		m_nVibPhase = 0.0f;
	}

	if (m_bSpeakMode)
		StartPhrase();
	else
	{
		StartSyllable(m_nNextSyllable, true);
		m_nNextSyllable = (m_nNextSyllable + 1) % m_Syllables.size();
	}
}

void CSpeechCore::NoteOff(int nNote)
{
	int j = 0;
	bool bWasTop = m_nNoteCount > 0 && m_Notes[m_nNoteCount - 1] == nNote;
	for (int i = 0; i < m_nNoteCount; ++i)
		if (m_Notes[i] != nNote)
			m_Notes[j++] = m_Notes[i];
	m_nNoteCount = j;

	if (m_nNoteCount > 0)
	{
		// legato: zpátky na drženou notu bez nové slabiky
		if (bWasTop)
		{
			m_nTargetNote = (float)m_Notes[m_nNoteCount - 1];
			if (!m_nGlide)
				m_nCurNote = m_nTargetNote;
		}
		return;
	}
	if (m_bSustain)
	{
		m_bSustained = true;
		return;
	}
	Release();
}

void CSpeechCore::ControlChange(int nCC, int nValue)
{
	switch (nCC)
	{
	case 1: m_nModWheel = nValue; break;
	case 5: m_nGlide = nValue; break;
	case 7: m_nVolume = nValue; break;
	case 11: m_nExpression = nValue; break;
	case 64:
		m_bSustain = nValue >= 64;
		if (!m_bSustain && m_bSustained && !m_nNoteCount)
		{
			m_bSustained = false;
			Release();
		}
		break;
	case 71: m_nBrightness = nValue; break;
	case 74: m_nFormant = nValue; break;
	case 76: m_nVibRate = nValue; break;
	case 77: m_nVibDepth = nValue; break;
	case 78: m_nVibDelay = nValue; break;
	case 102: m_bSpeakMode = nValue >= 64; break;
	case 103:
		if (nValue >= 64)
		{
			m_nNextSyllable = 0;
			m_nLastSyllable = 0;
		}
		break;
	case 120:   // All Sound Off
		AllSoundOff();
		break;
	case 121:   // Reset All Controllers
		ResetControllers();
		break;
	case 123:   // All Notes Off
		m_nNoteCount = 0;
		m_bSustained = false;
		Release();
		break;
	default: break;
	}
}

void CSpeechCore::ShortMessage(uint32_t nMessage)
{
	const int nStatus = nMessage & 0xFF;
	const int nData1 = (nMessage >> 8) & 0x7F;
	const int nData2 = (nMessage >> 16) & 0x7F;

	if (nStatus == 0xFF)   // System Reset
	{
		AllSoundOff();
		ResetControllers();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;
	if (m_nChannel >= 0 && (nStatus & 0x0F) != m_nChannel)
		return;

	switch (nStatus & 0xF0)
	{
	case 0x90:
		if (nData2)
		{
			NoteOn(nData1, nData2);
			break;
		}
		// fall through
	case 0x80: NoteOff(nData1); break;
	case 0xB0: ControlChange(nData1, nData2); break;
	case 0xC0: SetPreset(nData1 % PresetCount); break;
	case 0xE0: m_nBend = (nData1 | (nData2 << 7)) - 8192; break;
	default: break;
	}
}

void CSpeechCore::AllSoundOff()
{
	m_nNoteCount = 0;
	m_bSustained = false;
	ResetVoice();
	m_nS0 = m_nS1 = 0.0f;
	m_nDcX = m_nDcY = 0.0f;
	m_X1 = m_X2 = m_Y1 = m_Y2 = 0.0f;
}

bool CSpeechCore::IsSounding() const
{
	return m_pChip && (m_pChip->busy() || m_nQueueCount || m_bHolding || m_bTalking);
}

// --- výška, filtry, výstup -------------------------------------------------------------

void CSpeechCore::UpdateFilter(float nCutoff)
{
	if (m_nCutoff > 0.0f && fabsf(nCutoff - m_nCutoff) < m_nCutoff * 0.02f)
		return;
	m_nCutoff = nCutoff;
	const float w0 = 2.0f * Pi * nCutoff / (float)m_nSampleRate;
	const float c = cosf(w0);
	const float alpha = sinf(w0) / (2.0f * 0.7071f);
	const float a0 = 1.0f + alpha;
	m_B0 = (1.0f - c) * 0.5f / a0;
	m_B1 = (1.0f - c) / a0;
	m_B2 = m_B0;
	m_A1 = -2.0f * c / a0;
	m_A2 = (1.0f - alpha) / a0;
}

void CSpeechCore::UpdateControl(unsigned nSamples)
{
	const float dt = (float)nSamples / (float)m_nSampleRate;

	// glide (CC5): 0 = skok, 127 = časová konstanta 1 s
	if (m_nGlide > 0)
	{
		const float g = m_nGlide / 127.0f;
		const float nTau = 0.005f + g * g;
		m_nCurNote += (m_nTargetNote - m_nCurNote) * (1.0f - expf(-dt / nTau));
	}
	else
		m_nCurNote = m_nTargetNote;

	// vibrato: CC76 rychlost 1–10 Hz, CC77 + CC1 hloubka (až 2 × 100 centů), CC78 zpoždění 0–2 s
	m_nVibTime += dt;
	m_nVibPhase += (1.0f + m_nVibRate * 9.0f / 127.0f) * dt;
	if (m_nVibPhase >= 1.0f)
		m_nVibPhase -= 1.0f;
	const float nDepth = (m_nVibDepth + m_nModWheel) * 100.0f / 127.0f;
	const float nDelay = m_nVibDelay * 2.0f / 127.0f;
	const float nRamp = ClampF((m_nVibTime - nDelay) / 0.3f, 0.0f, 1.0f);
	const float nVib = nDepth * nRamp * sinf(2.0f * Pi * m_nVibPhase) / 100.0f;

	const float nNote = m_nCurNote + m_nBend / 8192.0f * m_nBendRange + nVib;
	const float f = 440.0f * powf(2.0f, (nNote - 69.0f) / 12.0f);
	m_nPitchHz = f;

	// posun formantů (CC74): 0 = × 0,67, 64 = × 1, 127 = × 1,5
	const float k = m_nFormant >= 64 ? powf(1.5f, (m_nFormant - 64) / 63.0f) : powf(0.67f, (64 - m_nFormant) / 64.0f);

	const float nNative = (float)m_pChip->nativeRate();
	const float nChipHz = m_pChip->setPitch(f / k);
	const float nRatio = nChipHz > 0.0f ? f / nChipHz : k;
	m_nStep = nNative * nRatio / (float)m_nSampleRate;

	// dolní propust: obrazy převzorkování + jas (CC71, 127 = vypnuto)
	float nCut = 0.45f * nNative * nRatio;
	if (m_nBrightness < 127)
		nCut = fminf(nCut, 300.0f * powf(60.0f, m_nBrightness / 127.0f));
	nCut = fminf(nCut, 0.45f * (float)m_nSampleRate);
	UpdateFilter(nCut);

	// hlasitost: dynamika, CC7, CC11
	const float v = m_nVelocity / 127.0f;
	const float nVol = m_nVolume / 127.0f, nExpr = m_nExpression / 127.0f;
	const float nComp = ClampF(powf(PitchRef / f, PitchCompensation[m_Chip]), 0.35f, 2.0f);
	m_nGainTarget = (0.25f + 0.75f * v * v) * nVol * nVol * nExpr * nExpr * nComp;
}

void CSpeechCore::Render(float* pOut, size_t nFrames)
{
	if (!m_pChip)
	{
		memset(pOut, 0, sizeof(float) * nFrames * 2);
		return;
	}

	const float nChipGain = ChipGain[m_Chip] / 32768.0f;
	for (size_t i = 0; i < nFrames; ++i)
	{
		if (--m_nControlLeft == 0)
		{
			UpdateControl(ControlInterval);
			m_nControlLeft = ControlInterval;
		}

		m_nPos += m_nStep;
		while (m_nPos >= 1.0)
		{
			m_nPos -= 1.0;
			Service();
			m_nS0 = m_nS1;
			m_nS1 = m_pChip->nextSample() * nChipGain;
		}
		const float x = m_nS0 + (m_nS1 - m_nS0) * (float)m_nPos;

		// DC filtr
		const float d = x - m_nDcX + m_nDcR * m_nDcY;
		m_nDcX = x;
		m_nDcY = d;

		// dolní propust
		const float y = m_B0 * d + m_B1 * m_X1 + m_B2 * m_X2 - m_A1 * m_Y1 - m_A2 * m_Y2;
		m_X2 = m_X1;
		m_X1 = d;
		m_Y2 = m_Y1;
		m_Y1 = y;

		m_nGain += (m_nGainTarget - m_nGain) * 0.002f;
		const float nOut = y * m_nGain;
		pOut[i * 2] = nOut;
		pOut[i * 2 + 1] = nOut;
	}
}
