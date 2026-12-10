//
// tapecore.cpp
//
// ACRSynth: jádro enginu Tape (viz tapecore.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/tape/tapecore.h"
#include "synth/granular/granularwav.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
	constexpr float Pi = 3.14159265f;
	constexpr unsigned BlockFrames = 16;      // řídicí blok (modulace, délka pásku)
	constexpr float VoiceGain = 0.3f;         // součet hlasů
	constexpr float FadeSeconds = 0.02f;      // konec pásku, ukradený hlas
	constexpr float WowRate = 0.6f;           // Hz, otáčka capstanu
	constexpr float FlutterRate = 9.5f;       // Hz
	constexpr float FlutterNoiseCutoff = 15.0f;
	constexpr float HissHighPass = 400.0f;

	inline float Hermite(float xm1, float x0, float x1, float x2, float t)
	{
		const float c = (x1 - xm1) * 0.5f;
		const float v = x0 - x1;
		const float w = c + v;
		const float a = w + v + (x2 - x0) * 0.5f;
		const float b = w + a;
		return (((a * t) - b) * t + c) * t + x0;
	}

	// Padé tanh, |x| <= 3 (dál 1)
	inline float SoftClip(float x)
	{
		if (x > 3.0f)
			return 1.0f;
		if (x < -3.0f)
			return -1.0f;
		const float x2 = x * x;
		return x * (27.0f + x2) / (27.0f + 9.0f * x2);
	}

	inline bool IsLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
	inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }

	// Charakter pásku: wow, flutter, délka, náběh, tón, saturace, šum, rychlost, uvolnění, ladění kláves
	const CTapeCore::TPreset Presets[CTapeCore::PresetCount] = {
		{"M400 Classic", 30, 28, 81, 25, 100, 35, 25, 64, 30, 20},
		{"MkII Vintage", 45, 40, 81, 30, 85, 45, 40, 64, 35, 35},
		{"Clean Tape", 6, 6, 81, 12, 127, 0, 0, 64, 25, 0},
		{"Worn Tapes", 70, 62, 81, 40, 70, 60, 60, 64, 35, 55},
		{"Seasick", 120, 45, 81, 35, 90, 40, 35, 64, 35, 40},
		{"Short Tape", 30, 28, 35, 25, 100, 35, 25, 64, 30, 20},
		{"Chamberlin", 18, 20, 81, 15, 115, 25, 30, 64, 55, 15},
		{"Slow Motor", 50, 35, 81, 30, 90, 40, 30, 40, 35, 25},
		{"Fast Motor", 30, 35, 81, 20, 105, 35, 25, 88, 25, 20},
		{"Long Tape", 25, 25, 127, 25, 100, 30, 25, 64, 30, 20},
		{"Lo-Fi", 55, 70, 81, 30, 40, 90, 80, 64, 30, 45},
		{"Soft Attack", 30, 25, 81, 110, 95, 30, 25, 64, 90, 20},
	};
}

// ---------------------------------------------------------------------------
// CTapeSet
// ---------------------------------------------------------------------------

CTapeSet::CTapeSet()
	: m_nNotes(0),
	  m_nLowest(0),
	  m_nHighest(0),
	  m_nScale(1.0f)
{
	std::memset(m_Nearest, 0, sizeof(m_Nearest));
}

int CTapeSet::ParseNoteName(const char* pFileName, int nMiddleCOctave)
{
	// Název bez cesty a přípony
	const char* pName = pFileName;
	for (const char* p = pFileName; *p; ++p)
		if (*p == '/' || *p == '\\' || *p == ':')
			pName = p + 1;
	size_t nLength = std::strlen(pName);
	for (size_t i = nLength; i > 0; --i)
		if (pName[i - 1] == '.')
		{
			nLength = i - 1;
			break;
		}
	if (nLength == 0)
		return -1;

	// Jen číslice = číslo MIDI noty
	bool bDigits = nLength <= 3;
	for (size_t i = 0; bDigits && i < nLength; ++i)
		bDigits = IsDigit(pName[i]);
	if (bDigits)
	{
		int nNote = 0;
		for (size_t i = 0; i < nLength; ++i)
			nNote = nNote * 10 + (pName[i] - '0');
		return nNote <= 127 ? nNote : -1;
	}

	// Poslední výskyt <písmeno A-G>[#|b|s][-]<oktáva>, před ním není písmeno,
	// za oktávou není písmeno ani číslice
	static const int Semitones[7] = {9, 11, 0, 2, 4, 5, 7}; // A B C D E F G
	int nResult = -1;
	for (size_t i = 0; i < nLength; ++i)
	{
		const char c = pName[i] | 0x20;
		if (c < 'a' || c > 'g' || (i > 0 && IsLetter(pName[i - 1])))
			continue;
		size_t j = i + 1;
		int nSemitone = Semitones[c - 'a'];
		if (j < nLength && (pName[j] == '#' || pName[j] == 'b' || pName[j] == 's') && j + 1 < nLength &&
		    (IsDigit(pName[j + 1]) || pName[j + 1] == '-'))
		{
			nSemitone += pName[j] == 'b' ? -1 : 1;
			++j;
		}
		bool bNegative = false;
		if (j < nLength && pName[j] == '-')
		{
			bNegative = true;
			++j;
		}
		if (j >= nLength || !IsDigit(pName[j]))
			continue;
		const int nOctave = (pName[j] - '0') * (bNegative ? -1 : 1);
		++j;
		if (j < nLength && (IsLetter(pName[j]) || IsDigit(pName[j])))
			continue;
		const int nNote = 60 + 12 * (nOctave - nMiddleCOctave) + nSemitone;
		if (nNote >= 0 && nNote <= 127)
			nResult = nNote;
	}
	return nResult;
}

bool CTapeSet::LoadFile(const char* pFileName, CGranularReader& Reader, int nMiddleCOctave, const char*& pError)
{
	std::vector<int16_t> Stereo;
	TGranularWavInfo Info;
	if (!GranularLoadWav(Reader, MaxSeconds * StorageRate, Stereo, Info, pError, false))
		return false;

	int nNote = ParseNoteName(pFileName, nMiddleCOctave);
	if (nNote < 0)
		nNote = static_cast<int>(Info.nRootNote);
	if (!m_Notes[nNote].empty())
	{
		pError = "Duplicate note";
		return false;
	}

	std::vector<int16_t> Mono(Stereo.size() / 2);
	for (size_t i = 0; i < Mono.size(); ++i)
		Mono[i] = static_cast<int16_t>((static_cast<int>(Stereo[i * 2]) + Stereo[i * 2 + 1]) / 2);
	AddNote(static_cast<unsigned>(nNote), std::move(Mono));
	return true;
}

void CTapeSet::AddNote(unsigned nNote, std::vector<int16_t>&& Frames)
{
	if (nNote >= MaxNotes || Frames.size() < 8)
		return;
	m_Notes[nNote] = std::move(Frames);
}

void CTapeSet::Finalize()
{
	m_nNotes = 0;
	int nPeak = 0;
	for (unsigned n = 0; n < MaxNotes; ++n)
	{
		if (m_Notes[n].empty())
			continue;
		if (m_nNotes == 0)
			m_nLowest = n;
		m_nHighest = n;
		++m_nNotes;
		for (int16_t s : m_Notes[n])
			nPeak = std::max(nPeak, std::abs(static_cast<int>(s)));
	}
	m_nScale = nPeak > 0 ? std::min(0.89f * 32768.0f / nPeak, 16.0f) / 32768.0f : 1.0f / 32768.0f;

	// Nejbližší vzorek pro každou klávesu (při shodě nižší, transpozice nahoru)
	for (unsigned k = 0; k < MaxNotes; ++k)
	{
		int nBest = -1;
		for (int d = 0; d < static_cast<int>(MaxNotes) && nBest < 0; ++d)
		{
			if (static_cast<int>(k) - d >= 0 && !m_Notes[k - d].empty())
				nBest = static_cast<int>(k) - d;
			else if (k + d < MaxNotes && !m_Notes[k + d].empty())
				nBest = static_cast<int>(k + d);
		}
		m_Nearest[k] = static_cast<uint8_t>(nBest < 0 ? 0 : nBest);
	}
}

size_t CTapeSet::GetMemorySize() const
{
	size_t nSize = 0;
	for (const auto& Note : m_Notes)
		nSize += Note.size() * sizeof(int16_t);
	return nSize;
}

const std::vector<int16_t>* CTapeSet::GetSample(unsigned nKey, unsigned& nSampleNote) const
{
	if (m_nNotes == 0 || nKey >= MaxNotes)
		return nullptr;
	nSampleNote = m_Nearest[nKey];
	return &m_Notes[nSampleNote];
}

// ---------------------------------------------------------------------------
// CTapeCore
// ---------------------------------------------------------------------------

CTapeCore::CTapeCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_nVoices(MaxVoices),
	  m_pSet(nullptr),
	  m_nPreset(0),
	  m_nAgeCounter(0),
	  m_nRandom(0x12345678u),
	  m_nWow(0), m_nFlutter(0), m_nLength(0), m_nAttack(0), m_nTone(0), m_nSaturation(0), m_nNoise(0), m_nSpeed(64),
	  m_nRelease(0), m_nKeyDetune(0),
	  m_nWowDepth(0), m_nFlutterDepth(0), m_nLengthSeconds(8), m_nAttackSeconds(0.01f), m_nReleaseCoeff(0.99f),
	  m_nToneCoeff(1), m_bToneOpen(true), m_nDrive(1), m_nNoiseLevel(0), m_nSpeedRatio(1), m_nDetuneCents(0),
	  m_nWowPhase(0), m_nWowDrift(0), m_nWowDriftTarget(0), m_nFlutterPhase(0), m_nFlutterNoise(0),
	  m_nBend(0), m_nBendRange(2), m_nVolume(1), m_nExpression(1), m_bSustain(false),
	  m_nToneLow(0), m_nToneBand(0), m_nHissHP(0), m_nHissLevel(0)
{
	std::memset(m_Voices, 0, sizeof(m_Voices));
}

bool CTapeCore::Initialize(unsigned nVoices)
{
	m_nVoices = std::max(1u, std::min(nVoices, MaxVoices));
	SetPreset(0);
	return true;
}

void CTapeCore::SetTapeSet(const CTapeSet* pSet)
{
	for (TVoice& Voice : m_Voices)
		Voice.Stage = TStage::Off;
	m_pSet = pSet;
}

const CTapeCore::TPreset& CTapeCore::GetPreset(unsigned nIndex)
{
	return Presets[nIndex < PresetCount ? nIndex : 0];
}

void CTapeCore::SetPreset(unsigned nIndex)
{
	m_nPreset = nIndex < PresetCount ? nIndex : 0;
	const TPreset& P = Presets[m_nPreset];
	m_nWow = P.nWow;
	m_nFlutter = P.nFlutter;
	m_nLength = P.nLength;
	m_nAttack = P.nAttack;
	m_nTone = P.nTone;
	m_nSaturation = P.nSaturation;
	m_nNoise = P.nNoise;
	m_nSpeed = P.nSpeed;
	m_nRelease = P.nRelease;
	m_nKeyDetune = P.nKeyDetune;
	UpdateDerived();
}

void CTapeCore::UpdateDerived()
{
	const float nWow = m_nWow / 127.0f, nFlutter = m_nFlutter / 127.0f, nAttack = m_nAttack / 127.0f;
	m_nWowDepth = 0.010f * nWow * nWow;
	m_nFlutterDepth = 0.003f * nFlutter * nFlutter;
	m_nLengthSeconds = 1.0f + 11.0f * m_nLength / 127.0f;
	m_nAttackSeconds = 0.001f + 0.149f * nAttack * nAttack;
	const float nReleaseSeconds = 0.01f + 0.59f * (m_nRelease / 127.0f) * (m_nRelease / 127.0f);
	// −80 dB za dobu uvolnění
	m_nReleaseCoeff = std::exp(std::log(1.0e-4f) / (nReleaseSeconds * m_nSampleRate));
	m_bToneOpen = m_nTone >= 127;
	const float nCutoff = std::min(1200.0f * std::pow(20000.0f / 1200.0f, m_nTone / 127.0f), 0.45f * m_nSampleRate);
	m_nToneCoeff = std::tan(Pi * nCutoff / m_nSampleRate);
	m_nDrive = 1.0f + 4.0f * (m_nSaturation / 127.0f) * (m_nSaturation / 127.0f);
	m_nNoiseLevel = 0.04f * (m_nNoise / 127.0f) * (m_nNoise / 127.0f);
	m_nSpeedRatio = exp2f((m_nSpeed - 64) / 64.0f / 12.0f);
	m_nDetuneCents = 25.0f * m_nKeyDetune / 127.0f;
}

float CTapeCore::Random()
{
	m_nRandom ^= m_nRandom << 13;
	m_nRandom ^= m_nRandom >> 17;
	m_nRandom ^= m_nRandom << 5;
	return static_cast<int32_t>(m_nRandom) * (1.0f / 2147483648.0f);
}

float CTapeCore::KeyDetuneCents(unsigned nKey) const
{
	// Pevná odchylka klávesy (stejná při každém stisku): hash čísla klávesy
	uint32_t h = (nKey + 1) * 2654435761u;
	h ^= h >> 15;
	h *= 2246822519u;
	h ^= h >> 13;
	return m_nDetuneCents * (static_cast<int32_t>(h) * (1.0f / 2147483648.0f));
}

void CTapeCore::ShortMessage(uint32_t nMessage)
{
	const unsigned nStatus = nMessage & 0xF0;
	const unsigned nData1 = (nMessage >> 8) & 0x7F;
	const unsigned nData2 = (nMessage >> 16) & 0x7F;

	if ((nMessage & 0xFF) == 0xFF)
	{
		AllNotesOff();
		return;
	}
	switch (nStatus)
	{
	case 0x80:
		NoteOff(nData1);
		break;
	case 0x90:
		if (nData2)
			NoteOn(nData1, nData2);
		else
			NoteOff(nData1);
		break;
	case 0xB0:
		ControlChange(nData1, nData2);
		break;
	case 0xE0:
		m_nBend = ((static_cast<int>(nData2 << 7 | nData1) - 8192) / 8192.0f) * m_nBendRange;
		break;
	default:
		break;
	}
}

void CTapeCore::AllNotesOff()
{
	for (TVoice& Voice : m_Voices)
		Voice.Stage = TStage::Off;
	m_bSustain = false;
	m_nHissLevel = 0;
}

void CTapeCore::NoteOn(unsigned nKey, unsigned nVelocity)
{
	unsigned nSampleNote = 0;
	const std::vector<int16_t>* pSample = m_pSet ? m_pSet->GetSample(nKey, nSampleNote) : nullptr;
	if (!pSample)
		return;

	// Jeden pásek na klávesu: znovu stisknutá klávesa dohraje starý hlas rychle
	for (unsigned i = 0; i < m_nVoices; ++i)
		if (m_Voices[i].Stage != TStage::Off && m_Voices[i].nKey == nKey)
			m_Voices[i].Stage = TStage::Fade;

	// Volný hlas, jinak nejstarší (přednost mají doznívající)
	TVoice* pVoice = nullptr;
	for (unsigned i = 0; i < m_nVoices && !pVoice; ++i)
		if (m_Voices[i].Stage == TStage::Off)
			pVoice = &m_Voices[i];
	for (int nPass = 0; nPass < 2 && !pVoice; ++nPass)
	{
		uint32_t nOldest = 0;
		for (unsigned i = 0; i < m_nVoices; ++i)
		{
			const bool bReleasing = m_Voices[i].Stage != TStage::Playing;
			if ((nPass == 1 || bReleasing) && (!pVoice || m_nAgeCounter - m_Voices[i].nAge > nOldest))
			{
				pVoice = &m_Voices[i];
				nOldest = m_nAgeCounter - m_Voices[i].nAge;
			}
		}
	}

	TVoice& V = *pVoice;
	V.Stage = TStage::Playing;
	V.nKey = static_cast<uint8_t>(nKey);
	V.bHeld = true;
	V.bSustained = false;
	V.pSample = pSample;
	V.nNoteOffset = static_cast<float>(static_cast<int>(nKey) - static_cast<int>(nSampleNote)) + KeyDetuneCents(nKey) / 100.0f;
	V.nPosition = static_cast<uint64_t>(1) << 32; // od 1 kvůli interpolaci
	V.nVelocityGain = 0.75f + 0.25f * nVelocity / 127.0f; // Mellotron nemá dynamiku, jen mírně
	V.nLevel = 0.0f;
	V.nTime = 0.0f;
	V.nWowPhase = 2.0f * Pi * ((nKey * 37) % 100) / 100.0f;
	V.nFlutterNoise = 0.0f;
	V.nAge = ++m_nAgeCounter;
}

void CTapeCore::NoteOff(unsigned nKey)
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVoice& V = m_Voices[i];
		if (V.Stage != TStage::Playing || V.nKey != nKey || !V.bHeld)
			continue;
		V.bHeld = false;
		if (m_bSustain)
			V.bSustained = true;
		else
			V.Stage = TStage::Release;
	}
}

void CTapeCore::ControlChange(unsigned nController, unsigned nValue)
{
	switch (nController)
	{
	case 7:
		m_nVolume = (nValue / 127.0f) * (nValue / 127.0f);
		break;
	case 11:
		m_nExpression = (nValue / 127.0f) * (nValue / 127.0f);
		break;
	case 64:
		m_bSustain = nValue >= 64;
		if (!m_bSustain)
			for (unsigned i = 0; i < m_nVoices; ++i)
				if (m_Voices[i].Stage == TStage::Playing && m_Voices[i].bSustained)
				{
					m_Voices[i].bSustained = false;
					m_Voices[i].Stage = TStage::Release;
				}
		break;
	case 120: // all sound off
		AllNotesOff();
		break;
	case 121: // reset all controllers
		m_nExpression = 1.0f;
		m_nBend = 0.0f;
		ControlChange(64, 0);
		break;
	case 123: // all notes off
		for (unsigned i = 0; i < m_nVoices; ++i)
			if (m_Voices[i].Stage == TStage::Playing)
				m_Voices[i].Stage = TStage::Release;
		m_bSustain = false;
		break;
	default:
		ApplyParameter(nController, nValue);
		break;
	}
}

void CTapeCore::ApplyParameter(unsigned nController, unsigned nValue)
{
	const uint8_t n = static_cast<uint8_t>(nValue);
	switch (nController)
	{
	case 16: m_nWow = n; break;
	case 17: m_nFlutter = n; break;
	case 18: m_nLength = n; break;
	case 73: m_nAttack = n; break;
	case 74: m_nTone = n; break;
	case 19: m_nSaturation = n; break;
	case 80: m_nNoise = n; break;
	case 81: m_nSpeed = n; break;
	case 72: m_nRelease = n; break;
	case 82: m_nKeyDetune = n; break;
	default: return;
	}
	UpdateDerived();
}

unsigned CTapeCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < m_nVoices; ++i)
		nCount += m_Voices[i].Stage != TStage::Off;
	return nCount;
}

float CTapeCore::GetTapeLengthSeconds() const
{
	return m_nLengthSeconds;
}

float CTapeCore::GetRemainingSeconds() const
{
	float nRemaining = 0.0f;
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		const TVoice& V = m_Voices[i];
		if (V.Stage != TStage::Playing)
			continue;
		const float nPosition = static_cast<float>(V.nPosition >> 32);
		const float nLimit = std::min(m_nLengthSeconds * CTapeSet::StorageRate, static_cast<float>(V.pSample->size()));
		nRemaining = std::max(nRemaining, (nLimit - nPosition) / (CTapeSet::StorageRate * m_nSpeedRatio));
	}
	return nRemaining;
}

void CTapeCore::Render(float* pOut, size_t nFrames)
{
	const float nBlockSeconds = static_cast<float>(BlockFrames) / m_nSampleRate;
	const float nRateRatio = static_cast<float>(CTapeSet::StorageRate) / m_nSampleRate;
	const float nFlutterAlpha = 1.0f - std::exp(-2.0f * Pi * FlutterNoiseCutoff * nBlockSeconds);
	// filtrovaný rovnoměrný šum (σ = 0,577) normovaný na σ ≈ 1
	const float nFlutterNorm = 1.0f / (0.577f * std::sqrt(nFlutterAlpha / (2.0f - nFlutterAlpha)));
	const float nHissAlpha = 1.0f - std::exp(-2.0f * Pi * HissHighPass / m_nSampleRate);
	const float nAttackStep = 1.0f / (m_nAttackSeconds * m_nSampleRate);
	const float nFadeStep = 1.0f / (FadeSeconds * m_nSampleRate);
	const float nAttackDip = -0.015f * m_nAttack / 127.0f; // pásek se po přitlačení hlavy chvíli rozjíždí
	const float nScale = m_pSet ? m_pSet->GetScale() * VoiceGain : 0.0f;
	const uint64_t nFadeFrames = static_cast<uint64_t>(FadeSeconds * CTapeSet::StorageRate * 1.5f);

	float Mono[BlockFrames];
	for (size_t nDone = 0; nDone < nFrames;)
	{
		const unsigned nCount = static_cast<unsigned>(std::min<size_t>(BlockFrames, nFrames - nDone));
		std::fill(Mono, Mono + nCount, 0.0f);

		// Společný capstan: wow (sinus + pomalý drift), flutter (sinus + šum)
		m_nWowPhase += 2.0f * Pi * WowRate * nBlockSeconds;
		if (m_nWowPhase > 2.0f * Pi)
			m_nWowPhase -= 2.0f * Pi;
		if (Random() * 0.5f + 0.5f < nBlockSeconds / 1.2f)
			m_nWowDriftTarget = Random();
		m_nWowDrift += (m_nWowDriftTarget - m_nWowDrift) * (nBlockSeconds / 0.5f);
		m_nFlutterPhase += 2.0f * Pi * FlutterRate * nBlockSeconds;
		if (m_nFlutterPhase > 2.0f * Pi)
			m_nFlutterPhase -= 2.0f * Pi;
		m_nFlutterNoise += (Random() - m_nFlutterNoise) * nFlutterAlpha;
		const float nCommonWow = m_nWowDepth * (0.7f * std::sin(m_nWowPhase) + 0.3f * m_nWowDrift);
		const float nCommonFlutter =
			m_nFlutterDepth * (0.6f * std::sin(m_nFlutterPhase) + 0.4f * 0.5f * nFlutterNorm * m_nFlutterNoise);

		float nEnergy = 0.0f;
		for (unsigned v = 0; v < m_nVoices; ++v)
		{
			TVoice& V = m_Voices[v];
			if (V.Stage == TStage::Off)
				continue;

			const std::vector<int16_t>& S = *V.pSample;
			const int16_t* pData = S.data();
			const uint64_t nEnd = std::min(static_cast<uint64_t>(m_nLengthSeconds * CTapeSet::StorageRate),
			                               static_cast<uint64_t>(S.size() - 3));

			// Konec pásku (nebo vzorku): rychle dohrát
			if ((V.nPosition >> 32) + nFadeFrames >= nEnd && V.Stage != TStage::Fade)
				V.Stage = TStage::Fade;

			// Vlastní pásek: wow s fází podle klávesy, flutter ze šumu
			V.nWowPhase += 2.0f * Pi * (WowRate * (0.8f + 0.03f * (V.nKey % 12))) * nBlockSeconds;
			if (V.nWowPhase > 2.0f * Pi)
				V.nWowPhase -= 2.0f * Pi;
			V.nFlutterNoise += (Random() - V.nFlutterNoise) * nFlutterAlpha;
			const float nOwn = 0.35f * m_nWowDepth * std::sin(V.nWowPhase) +
			                   0.3f * m_nFlutterDepth * 0.5f * nFlutterNorm * V.nFlutterNoise;
			const float nDip = nAttackDip * std::exp(-V.nTime / m_nAttackSeconds);
			const float nRatio = nRateRatio * m_nSpeedRatio * exp2f((V.nNoteOffset + m_nBend) / 12.0f) *
			                     (1.0f + nCommonWow + nCommonFlutter + nOwn + nDip);
			const uint64_t nIncrement = static_cast<uint64_t>(nRatio * 4294967296.0f);
			const float nGain = nScale * V.nVelocityGain;

			for (unsigned i = 0; i < nCount; ++i)
			{
				const uint64_t nIndex = V.nPosition >> 32;
				if (nIndex >= S.size() - 3)
				{
					V.Stage = TStage::Off;
					break;
				}
				const float t = static_cast<float>(V.nPosition & 0xFFFFFFFFu) * (1.0f / 4294967296.0f);
				const float nSample = Hermite(pData[nIndex - 1], pData[nIndex], pData[nIndex + 1], pData[nIndex + 2], t);
				Mono[i] += nSample * nGain * V.nLevel;
				V.nPosition += nIncrement;

				switch (V.Stage)
				{
				case TStage::Playing:
					if (V.nLevel < 1.0f)
						V.nLevel = std::min(1.0f, V.nLevel + nAttackStep);
					break;
				case TStage::Release:
					V.nLevel *= m_nReleaseCoeff;
					if (V.nLevel < 1.0e-4f)
						V.Stage = TStage::Off;
					break;
				case TStage::Fade:
					V.nLevel -= nFadeStep;
					if (V.nLevel <= 0.0f)
					{
						V.nLevel = 0.0f;
						V.Stage = TStage::Off;
					}
					break;
				default:
					break;
				}
				if (V.Stage == TStage::Off)
					break;
			}
			V.nTime += nBlockSeconds;
			nEnergy += V.nLevel * V.nLevel;
		}

		// Šum pásku podle hrajících pásků, saturace, tón, hlasitost
		m_nHissLevel += (m_nNoiseLevel * std::sqrt(nEnergy) - m_nHissLevel) * 0.05f;
		const float nOutGain = m_nVolume * m_nExpression;
		const bool bSaturate = m_nSaturation > 0;
		for (unsigned i = 0; i < nCount; ++i)
		{
			float x = Mono[i];
			if (m_nHissLevel > 1.0e-6f)
			{
				const float nWhite = Random();
				m_nHissHP += (nWhite - m_nHissHP) * nHissAlpha;
				x += (nWhite - m_nHissHP) * m_nHissLevel;
			}
			if (bSaturate)
				x = SoftClip(x * m_nDrive) / m_nDrive;
			if (!m_bToneOpen)
			{
				// TPT SVF dolní propust, Q = 0,707
				const float g = m_nToneCoeff;
				const float hp = (x - 1.41421f * m_nToneBand - g * m_nToneBand - m_nToneLow) / (1.0f + 1.41421f * g + g * g);
				const float bp = g * hp + m_nToneBand;
				m_nToneBand = g * hp + bp;
				const float lp = g * bp + m_nToneLow;
				m_nToneLow = g * bp + lp;
				x = lp;
			}
			x *= nOutGain;
			pOut[(nDone + i) * 2] = x;
			pOut[(nDone + i) * 2 + 1] = x;
		}
		nDone += nCount;
	}
}
