//
// theremincore.cpp
//
// ACRSynth: monophonic theremin (see theremincore.h). Own code, GPLv3+.
//
// Signálová cesta: oscilátor (sinus s vlastní fázovou modulací = tvar vlny
// heterodynu, model Etherwave navíc nesymetrický waveshaper, Sci-Fi rozladěný
// druhý sinus = záznějová "heterodynní" vlna) x obálka x hlasitost + šum dechu
// -> dolní propust modelu (jas) -> formantový filtr (TPT SVF, pásmová propust
// přimíchaná k signálu) -> odstranění DC -> stereo echo s propustí ve zpětné
// vazbě. Výška: glissando (jednopólové, v půltónech) + pitch bend + anténa +
// vibrato s náběhem + pomalý náhodný drift.
//

#include "synth/theremin/theremincore.h"

#include <cmath>
#include <cstring>
#include <new>

namespace
{
	constexpr float Pi = 3.14159265358979f;

	struct TPreset
	{
		const char* pName;
		uint8_t nModel;
		int8_t nOctave;
		uint16_t nAttackMs, nReleaseMs;
		// hodnoty knobů 0-127 (stejné jako CC enginu)
		uint8_t nGlide, nVibRate, nVibDepth, nVibDelay, nWave, nFormant, nResonance, nNoise, nEchoMix, nEchoTime, nEchoFeedback;
	};

	// Model: 0 RCA, 1 Etherwave, 2 Sci-Fi
	const TPreset Presets[CThereminCore::Programs] = {
		// name              mdl oct  att  rel  glide rate depth delay wave form res noise mix time fb
		{"Clara Rockmore",    0,  0,  60, 180,   58,   72,  64,   25,  20,  70,  25,  12,  25,  20, 30},
		{"Classic RCA",       0,  0,  40, 150,   50,   64,  58,   10,  10,  64,   0,  20,   0,  30,  0},
		{"Cello-like",        0, -1,  90, 250,   64,   56,  60,   35,  55,  45,  70,  15,  15,  25, 20},
		{"Vocal",             0,  0,  70, 220,   60,   66,  62,   30,  40,  60, 100,  25,  20,  30, 25},
		{"Etherwave",         1,  0,  25, 120,   45,   70,  50,   15,  60,  80,  30,  15,   0,  30,  0},
		{"Bright Lead",       1,  0,  15, 100,   35,   76,  45,   20, 105,  95,  45,   8,  30,  40, 35},
		{"Tannerin Pop",      1,  1,  10,  80,   30,   64,  30,   40,  30,  64,  10,   0,  15,  22, 15},
		{"Deep Bass",         1, -2,  40, 200,   55,   50,  35,   30,  90,  40,  60,  10,   0,  30,  0},
		{"Spooky",            2,  0, 120, 400,   85,   60,  85,   10,  25,  70,  30,  30,  55,  60, 60},
		{"UFO",               2,  1,  30, 300,  100,  110, 110,    0,  50,  90,  50,  20,  60,  45, 70},
		{"Space Echo",        2,  0,  80, 500,   75,   66,  70,   20,  40,  75,  35,  20,  80,  85, 75},
		{"Martian",           2,  0,  50, 250,   90,   90,  95,    5,  80, 100,  80,  40,  45,  35, 50},
	};

	const char* const ModelNames[CThereminCore::Models] = {"RCA", "Etherwave", "Sci-Fi"};

	inline float Norm(uint8_t nValue) { return nValue / 127.0f; }

	// Jednopólový koeficient pro čas t (s), za který se dosáhne ~95 % cíle
	inline float TimeCoef(float nSeconds, float nRate)
	{
		const float nTau = nSeconds / 3.0f;
		return nTau <= 0.0f ? 1.0f : 1.0f - std::exp(-1.0f / (nTau * nRate));
	}

	// Racionální aproximace tanh (|x| <= 3, jinak ±1)
	inline float FastTanh(float x)
	{
		if (x > 3.0f)
			return 1.0f;
		if (x < -3.0f)
			return -1.0f;
		const float x2 = x * x;
		return x * (27.0f + x2) / (27.0f + 9.0f * x2);
	}
}

CThereminCore::CThereminCore(unsigned nSampleRate)
	: m_nRate(nSampleRate),
	  m_nInvRate(1.0f / nSampleRate),
	  m_nProgram(0),
	  m_nModel(0),
	  m_nBendRange(12),
	  m_nRandom(0x12345678u),
	  m_pEcho(nullptr),
	  m_nEchoSize(0),
	  m_nEchoPos(0)
{
	for (unsigned i = 0; i <= SineSize; ++i)
		m_SineTable[i] = std::sin(2.0f * Pi * i / SineSize);

	m_nEchoSize = static_cast<unsigned>(MaxEchoSeconds * nSampleRate) + 4;
	m_pEcho = new (std::nothrow) float[m_nEchoSize];
	if (m_pEcho)
		std::memset(m_pEcho, 0, m_nEchoSize * sizeof(float));

	m_nSmooth = TimeCoef(0.01f, static_cast<float>(nSampleRate));

	m_nHeld = 0;
	m_nTargetNote = 69.0f;
	m_nGlideOffset = 0.0f;
	m_nInc = m_nIncStep = 0.0f;
	m_nControlCounter = 0;
	m_nAntenna = 0.0f;
	m_nPitch = 69.0f;
	m_nPhase = m_nPhase2 = 0.0f;
	m_nGate = m_nEnv = 0.0f;
	m_nVelocityLevel = m_nLevel = 0.0f;
	m_nVibPhase = m_nVibAmount = 0.0f;
	m_nDrift = m_nDriftTarget = m_nFlutter = m_nFlutterTarget = 0.0f;
	m_nDriftCounter = 0;
	m_nTone = m_nSvfS1 = m_nSvfS2 = m_nDCx = m_nDCy = 0.0f;
	m_nEchoLP = m_nEchoLevel = 0.0f;
	m_nRPNMSB = m_nRPNLSB = 0x7F;
	m_nVolume = 100;
	m_bSustained = false;

	ResetControllers();
	SetProgram(0);
	m_nEchoDelaySmooth = m_nEchoDelay;
}

CThereminCore::~CThereminCore()
{
	delete[] m_pEcho;
}

const char* CThereminCore::GetProgramName(unsigned nProgram)
{
	return nProgram < Programs ? Presets[nProgram].pName : "";
}

const char* CThereminCore::GetModelName(unsigned nModel)
{
	return nModel < Models ? ModelNames[nModel] : "";
}

float CThereminCore::GetFrequency() const
{
	return 440.0f * std::exp2((m_nPitch - 69.0f) / 12.0f);
}

void CThereminCore::ResetControllers()
{
	m_nVolumeAntenna = 127;
	m_nExpression = 127;
	m_nModWheel = 0;
	m_nPressure = 0;
	m_nPitchAntenna = 8192;
	m_nBend = 0;
	m_bSustain = false;
	if (m_bSustained && m_nHeld == 0)
		m_nGate = 0.0f;
	m_bSustained = false;
}

void CThereminCore::SetProgram(unsigned nProgram)
{
	if (nProgram >= Programs)
		return;

	const TPreset& P = Presets[nProgram];
	m_nProgram = nProgram;
	m_nModel = P.nModel;
	m_nOctave = P.nOctave;
	m_nAttack = P.nAttackMs / 1000.0f;
	m_nRelease = P.nReleaseMs / 1000.0f;
	m_nGlide = P.nGlide;
	m_nVibRate = P.nVibRate;
	m_nVibDepth = P.nVibDepth;
	m_nVibDelay = P.nVibDelay;
	m_nWave = P.nWave;
	m_nFormant = P.nFormant;
	m_nResonance = P.nResonance;
	m_nNoise = P.nNoise;
	m_nEchoMix = P.nEchoMix;
	m_nEchoTime = P.nEchoTime;
	m_nEchoFeedback = P.nEchoFeedback;
	UpdateCoefficients();
}

void CThereminCore::SetModel(unsigned nModel)
{
	if (nModel >= Models)
		return;
	m_nModel = nModel;
	UpdateCoefficients();
}

void CThereminCore::UpdateCoefficients()
{
	const float nRate = static_cast<float>(m_nRate);

	// Glissando 5 ms .. 2 s (exponenciálně), vždy zapnuté
	m_nGlideCoef = TimeCoef(0.005f * std::pow(400.0f, Norm(m_nGlide)), nRate);
	m_nAttackCoef = TimeCoef(m_nAttack, nRate);
	m_nReleaseCoef = TimeCoef(m_nRelease, nRate);

	// Vibrato 2-10 Hz, hloubka 0-100 centů (kvadraticky), náběh 0-2 s
	m_nVibRateHz = 2.0f + 8.0f * Norm(m_nVibRate);
	m_nVibDepthCents = 100.0f * Norm(m_nVibDepth) * Norm(m_nVibDepth);
	const float nDelay = 2.0f * Norm(m_nVibDelay);
	m_nVibDelayInc = nDelay > 0.001f ? 1.0f / (nDelay * nRate) : 1.0f;

	// Tvar vlny podle modelu
	const float nWave = Norm(m_nWave);
	float nToneHz;
	switch (m_nModel)
	{
		default:
		case 0: // RCA: téměř sinus, teplý
			m_nShape = 0.9f * nWave;
			m_nDrive = 0.0f;
			m_nBeatMix = 0.0f;
			nToneHz = 3500.0f;
			break;

		case 1: // Etherwave: ostřejší, nesymetrický waveshaper
			m_nShape = 0.3f + 1.3f * nWave;
			m_nDrive = 1.0f + 3.0f * nWave;
			m_nBeatMix = 0.0f;
			nToneHz = 8000.0f;
			break;

		case 2: // Sci-Fi: druhý rozladěný oscilátor (zázněje heterodynu)
			m_nShape = 1.1f * nWave;
			m_nDrive = 0.0f;
			m_nBeatMix = 0.35f;
			nToneHz = 5000.0f;
			break;
	}
	m_nToneCoef = 1.0f - std::exp(-2.0f * Pi * nToneHz / nRate);

	// Formant 200 Hz .. 4 kHz, Q 0,8 .. 7,8
	float nFormantHz = 200.0f * std::pow(20.0f, Norm(m_nFormant));
	if (nFormantHz > 0.45f * nRate)
		nFormantHz = 0.45f * nRate;
	m_nFormantMix = Norm(m_nResonance);
	m_nSvfG = std::tan(Pi * nFormantHz / nRate);
	m_nSvfR = 1.0f / (2.0f * (0.8f + 7.0f * m_nFormantMix));

	// Šum dechu a nestabilita
	const float nNoise = Norm(m_nNoise);
	m_nNoiseLevel = 0.04f * nNoise * nNoise;
	m_nDriftCents = 15.0f * nNoise;
	m_nFlutterDepth = 0.06f * nNoise;

	// Echo 50-600 ms, zpětná vazba do 0,85
	m_nEchoWet = 0.6f * Norm(m_nEchoMix);
	m_nEchoFb = 0.85f * Norm(m_nEchoFeedback);
	m_nEchoDelay = (0.05f + 0.55f * Norm(m_nEchoTime)) * nRate;
}

float CThereminCore::Sine(float nPhase) const
{
	nPhase -= static_cast<float>(static_cast<int>(nPhase));
	if (nPhase < 0.0f)
		nPhase += 1.0f;
	const float nPos = nPhase * SineSize;
	const unsigned nIndex = static_cast<unsigned>(nPos);
	const float nFrac = nPos - nIndex;
	return m_SineTable[nIndex] + nFrac * (m_SineTable[nIndex + 1] - m_SineTable[nIndex]);
}

float CThereminCore::Noise()
{
	// xorshift32 -> -1..1
	m_nRandom ^= m_nRandom << 13;
	m_nRandom ^= m_nRandom >> 17;
	m_nRandom ^= m_nRandom << 5;
	return static_cast<int32_t>(m_nRandom) * (1.0f / 2147483648.0f);
}

void CThereminCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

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

		case 0xA0: // polyfonní aftertouch jen pro vedoucí notu
			if (GetCurrentNote() == nData1)
				m_nPressure = nData2;
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		case 0xC0:
			SetProgram(nData1 % Programs);
			break;

		case 0xD0:
			m_nPressure = nData1;
			break;

		case 0xE0:
			m_nBend = ((nData2 << 7) | nData1) - 8192;
			break;

		default:
			break;
	}
}

void CThereminCore::ControlChange(uint8_t nCC, uint8_t nValue)
{
	switch (nCC)
	{
		case CCVibratoExtra: m_nModWheel = nValue; return;
		case CCVolumeAntenna: m_nVolumeAntenna = nValue; return;
		case CCVolume: m_nVolume = nValue; return;
		case CCExpression: m_nExpression = nValue; return;
		case CCPitchAntenna: m_nPitchAntenna = static_cast<uint16_t>(nValue << 7); return;
		case CCPitchAntenna + 32: m_nPitchAntenna = static_cast<uint16_t>((m_nPitchAntenna & 0x3F80) | nValue); return;

		case CCGlide: m_nGlide = nValue; break;
		case CCNoise: m_nNoise = nValue; break;
		case CCEchoTime: m_nEchoTime = nValue; break;
		case CCEchoFeedback: m_nEchoFeedback = nValue; break;
		case CCWaveform: m_nWave = nValue; break;
		case CCResonance: m_nResonance = nValue; break;
		case CCFormant: m_nFormant = nValue; break;
		case CCVibratoRate: m_nVibRate = nValue; break;
		case CCVibratoDepth: m_nVibDepth = nValue; break;
		case CCVibratoDelay: m_nVibDelay = nValue; break;
		case CCEchoMix: m_nEchoMix = nValue; break;

		case CCSustain:
			m_bSustain = nValue >= 64;
			if (!m_bSustain && m_bSustained)
			{
				m_bSustained = false;
				if (m_nHeld == 0)
					m_nGate = 0.0f;
			}
			return;

		// RPN 0 = rozsah pitch bendu
		case 101: m_nRPNMSB = nValue; return;
		case 100: m_nRPNLSB = nValue; return;
		case 6:
			if (m_nRPNMSB == 0 && m_nRPNLSB == 0)
				m_nBendRange = nValue > 48 ? 48 : nValue;
			return;

		case 120: // all sound off: ticho okamžitě, i echo
			AllNotesOff();
			m_nEnv = 0.0f;
			m_nLevel = 0.0f;
			if (m_pEcho)
				std::memset(m_pEcho, 0, m_nEchoSize * sizeof(float));
			m_nEchoLevel = m_nEchoLP = 0.0f;
			m_nTone = m_nSvfS1 = m_nSvfS2 = m_nDCx = m_nDCy = 0.0f;
			return;

		case 121: ResetControllers(); return;
		case 123: AllNotesOff(); return;

		default:
			return;
	}

	UpdateCoefficients();
}

void CThereminCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	const bool bPhrase = m_nHeld == 0;

	// Nota už držená -> přesunout nahoru
	for (unsigned i = 0; i < m_nHeld; ++i)
		if (m_Held[i] == nNote)
		{
			for (unsigned j = i + 1; j < m_nHeld; ++j)
			{
				m_Held[j - 1] = m_Held[j];
				m_HeldVelocity[j - 1] = m_HeldVelocity[j];
			}
			--m_nHeld;
			break;
		}

	// Plný zásobník -> zahodit nejstarší
	if (m_nHeld == MaxHeld)
	{
		for (unsigned j = 1; j < MaxHeld; ++j)
		{
			m_Held[j - 1] = m_Held[j];
			m_HeldVelocity[j - 1] = m_HeldVelocity[j];
		}
		--m_nHeld;
	}

	m_Held[m_nHeld] = nNote;
	m_HeldVelocity[m_nHeld] = nVelocity;
	++m_nHeld;

	// Glissando z předchozí výšky, pokud ještě zní; jinak nástup přímo na notu
	StartNote(nNote, nVelocity, !bPhrase || m_nEnv > 0.02f);
	if (bPhrase)
		m_nVibAmount = 0.0f; // nová fráze: vibrato znovu pomalu nabíhá
}

void CThereminCore::NoteOff(uint8_t nNote)
{
	for (unsigned i = 0; i < m_nHeld; ++i)
		if (m_Held[i] == nNote)
		{
			const bool bTop = i == m_nHeld - 1;
			for (unsigned j = i + 1; j < m_nHeld; ++j)
			{
				m_Held[j - 1] = m_Held[j];
				m_HeldVelocity[j - 1] = m_HeldVelocity[j];
			}
			--m_nHeld;

			if (!bTop)
				return;

			if (m_nHeld > 0)
			{
				// Legato zpět na předchozí drženou notu (hlasitost zůstává)
				GlideTo(m_Held[m_nHeld - 1]);
				return;
			}

			if (m_bSustain)
				m_bSustained = true;
			else
				m_nGate = 0.0f;
			return;
		}
}

void CThereminCore::StartNote(uint8_t nNote, uint8_t nVelocity, bool bLegato)
{
	if (bLegato)
		GlideTo(nNote);
	else
	{
		m_nTargetNote = nNote;
		m_nGlideOffset = 0.0f;
	}
	m_nVelocityLevel = 0.35f + 0.65f * Norm(nVelocity);
	m_nGate = 1.0f;
	m_bSustained = false;
}

// Glissando = odchylka od cílové noty, která exponenciálně klesá k nule
// (přesnost floatu zůstává dobrá i těsně u cíle)
void CThereminCore::GlideTo(uint8_t nNote)
{
	m_nGlideOffset += m_nTargetNote - nNote;
	m_nTargetNote = nNote;
}

void CThereminCore::AllNotesOff()
{
	m_nHeld = 0;
	m_nGate = 0.0f;
	m_bSustain = false;
	m_bSustained = false;
}

void CThereminCore::Render(float* pOutBuffer, size_t nFrames)
{
	if (!m_pEcho)
	{
		std::memset(pOutBuffer, 0, nFrames * 2 * sizeof(float));
		return;
	}

	// Řídicí hodnoty pro celý blok
	const float nBend = m_nBend / 8192.0f * m_nBendRange;
	const float nAntennaTarget = (static_cast<int>(m_nPitchAntenna) - 8192) / 8192.0f * 12.0f;
	const float nVolume = Norm(m_nVolume), nExpression = Norm(m_nExpression), nAntennaVolume = Norm(m_nVolumeAntenna);
	const float nPressure = Norm(m_nPressure);
	const float nLevelTarget = m_nVelocityLevel * nVolume * nVolume * nExpression * nExpression * nAntennaVolume * nAntennaVolume *
	                           (1.0f + 0.4f * nPressure);
	const float nVibCents = m_nVibDepthCents + 60.0f * Norm(m_nModWheel) + 20.0f * nPressure;
	const float nVibInc = m_nVibRateHz * m_nInvRate;
	const float nOctave = 12.0f * m_nOctave;
	const float nShape = m_nShape * (1.0f / (2.0f * Pi));
	const float nDriveNorm = m_nDrive > 0.0f ? 1.0f / FastTanh(m_nDrive * 1.2f) : 1.0f;
	const float nDriveBias = m_nDrive > 0.0f ? FastTanh(m_nDrive * 0.2f) : 0.0f;
	const float nSvfDiv = 1.0f / (1.0f + 2.0f * m_nSvfR * m_nSvfG + m_nSvfG * m_nSvfG);
	const float nDriftCoef = 2.0f * ControlBlock * m_nInvRate;    // ~0,3 Hz
	const float nFlutterCoef = 25.0f * ControlBlock * m_nInvRate; // ~4 Hz
	const float nGlideDecay = std::pow(1.0f - m_nGlideCoef, static_cast<float>(ControlBlock));
	const float nSmoothBlock = 1.0f - std::pow(1.0f - m_nSmooth, static_cast<float>(ControlBlock));
	const float nMaxFreq = 0.45f * m_nRate;
	const float nEchoLPCoef = 1.0f - std::exp(-2.0f * Pi * 3000.0f * m_nInvRate);
	const float nEchoDelayCoef = 4.0f * m_nInvRate;
	float nEchoPeak = 0.0f;

	for (size_t i = 0; i < nFrames; ++i)
	{
		// Výška jen každých ControlBlock vzorků, přírůstek fáze mezi tím lineárně
		if (m_nControlCounter == 0)
		{
			m_nControlCounter = ControlBlock;

			// Pomalý náhodný drift výšky a kolísání hlasitosti
			if (++m_nDriftCounter >= 16)
			{
				m_nDriftCounter = 0;
				m_nDriftTarget = Noise();
				m_nFlutterTarget = Noise();
			}
			m_nDrift += (m_nDriftTarget - m_nDrift) * nDriftCoef;
			m_nFlutter += (m_nFlutterTarget - m_nFlutter) * nFlutterCoef;

			m_nGlideOffset *= nGlideDecay;
			m_nAntenna += (nAntennaTarget - m_nAntenna) * nSmoothBlock;
			m_nVibPhase += nVibInc * ControlBlock;
			if (m_nVibPhase >= 1.0f)
				m_nVibPhase -= 1.0f;
			if (m_nVibAmount < 1.0f && m_nGate > 0.0f)
				m_nVibAmount += m_nVibDelayInc * ControlBlock;
			if (m_nVibAmount > 1.0f)
				m_nVibAmount = 1.0f;
			const float nVibrato = Sine(m_nVibPhase) * nVibCents * m_nVibAmount * 0.01f;
			m_nPitch = m_nTargetNote + m_nGlideOffset + nOctave + nBend + m_nAntenna + nVibrato +
			           m_nDrift * m_nDriftCents * 0.01f;

			float nFreq = 440.0f * std::exp2((m_nPitch - 69.0f) * (1.0f / 12.0f));
			if (nFreq > nMaxFreq)
				nFreq = nMaxFreq;
			const float nTargetInc = nFreq * m_nInvRate;
			// po tichu (nová fráze) hned na cílový kmitočet
			if (m_nEnv < 1.0e-4f)
				m_nInc = nTargetInc;
			m_nIncStep = (nTargetInc - m_nInc) * (1.0f / ControlBlock);
		}
		--m_nControlCounter;
		m_nInc += m_nIncStep;
		const float nInc = m_nInc;

		// Oscilátor
		m_nPhase += nInc;
		if (m_nPhase >= 1.0f)
			m_nPhase -= 1.0f;
		float nOsc = Sine(m_nPhase + nShape * Sine(m_nPhase));
		if (m_nDrive > 0.0f)
			nOsc = (FastTanh(m_nDrive * (nOsc + 0.2f)) - nDriveBias) * nDriveNorm;
		if (m_nBeatMix > 0.0f)
		{
			m_nPhase2 += nInc * 1.0035f;
			if (m_nPhase2 >= 1.0f)
				m_nPhase2 -= 1.0f;
			nOsc = nOsc * (1.0f - m_nBeatMix) + m_nBeatMix * Sine(m_nPhase2);
		}

		// Obálka a hlasitost
		const float nEnvCoef = m_nGate > m_nEnv ? m_nAttackCoef : m_nReleaseCoef;
		m_nEnv += (m_nGate - m_nEnv) * nEnvCoef;
		m_nLevel += (nLevelTarget - m_nLevel) * m_nSmooth;
		const float nAmp = m_nEnv * m_nLevel;
		float x = nOsc * nAmp * (1.0f + m_nFlutter * m_nFlutterDepth) + Noise() * m_nNoiseLevel * nAmp;

		// Jas modelu a formant
		m_nTone += (x - m_nTone) * m_nToneCoef;
		x = m_nTone;
		const float nHP = (x - (2.0f * m_nSvfR + m_nSvfG) * m_nSvfS1 - m_nSvfS2) * nSvfDiv;
		const float nBP = m_nSvfG * nHP + m_nSvfS1;
		m_nSvfS1 = m_nSvfG * nHP + nBP;
		const float nLP = m_nSvfG * nBP + m_nSvfS2;
		m_nSvfS2 = m_nSvfG * nBP + nLP;
		x = x * (1.0f - 0.6f * m_nFormantMix) + 2.0f * m_nSvfR * nBP * m_nFormantMix * 2.5f;

		// Odstranění DC
		const float nDry = x - m_nDCx + 0.995f * m_nDCy;
		m_nDCx = x;
		m_nDCy = nDry;

		// Echo: dvě odbočky jedné linky (L = čas, R = 0,71 x čas)
		m_nEchoDelaySmooth += (m_nEchoDelay - m_nEchoDelaySmooth) * nEchoDelayCoef;
		auto Tap = [&](float nDelay) {
			float nPos = static_cast<float>(m_nEchoPos) - nDelay;
			if (nPos < 0.0f)
				nPos += m_nEchoSize;
			const unsigned n0 = static_cast<unsigned>(nPos);
			const unsigned n1 = n0 + 1 < m_nEchoSize ? n0 + 1 : 0;
			const float f = nPos - n0;
			return m_pEcho[n0] + f * (m_pEcho[n1] - m_pEcho[n0]);
		};
		const float nTapL = Tap(m_nEchoDelaySmooth);
		const float nTapR = Tap(m_nEchoDelaySmooth * 0.71f);
		m_nEchoLP += (nTapL - m_nEchoLP) * nEchoLPCoef;
		m_pEcho[m_nEchoPos] = nDry + m_nEchoFb * m_nEchoLP;
		if (++m_nEchoPos >= m_nEchoSize)
			m_nEchoPos = 0;
		nEchoPeak = std::fmax(nEchoPeak, std::fabs(nTapL) * (m_nEchoWet > 0.0f ? 1.0f : 0.0f));

		pOutBuffer[i * 2] = 0.5f * (nDry + m_nEchoWet * nTapL);
		pOutBuffer[i * 2 + 1] = 0.5f * (nDry + m_nEchoWet * nTapR);
	}

	// Doznívání echa pro IsSounding()
	m_nEchoLevel = nEchoPeak;
}
