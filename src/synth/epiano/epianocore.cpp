//
// epianocore.cpp
//
// ACRSynth: electric piano after mda ePiano (Paul Kellett), port of the DSP in
// mdaEPiano.cpp from mda-lv2 (David Robillard), GPLv3+. See epianocore.h.
//
//   Copyright 1999-2000 Paul Kellett (Maxim Digital Audio)
//   Copyright 2008-2020 David Robillard <d@drobilla.net>
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/epiano/epianocore.h"

#include <cmath>
#include <cstring>

// Unchanged sample data from mda-lv2: "static short epianoData[]"
#include "mdaEPianoData.h"

namespace
{
	constexpr int32_t Sustain = 128; // note value of voices held by the pedal
	constexpr float Silence = 0.0001f;
	constexpr float OutputGain = 0.5f;

	struct TProgram
	{
		const char* Name;
		float Parameters[CEPianoCore::Parameters];
	};

	// Programs 0-4 as in mdaEPiano; 5-7 added for ACRSynth
	const TProgram Programs[CEPianoCore::Programs] = {
		//            Decay   Rel     Hard    Treb    Mod     Rate    VelS    Width   Poly   Fine    Rand    Drive
		{"Default",  {0.500f, 0.500f, 0.500f, 0.500f, 0.500f, 0.650f, 0.250f, 0.500f, 0.50f, 0.500f, 0.146f, 0.000f}},
		{"Bright",   {0.500f, 0.500f, 1.000f, 0.800f, 0.500f, 0.650f, 0.250f, 0.500f, 0.50f, 0.500f, 0.146f, 0.500f}},
		{"Mellow",   {0.500f, 0.500f, 0.000f, 0.000f, 0.500f, 0.650f, 0.250f, 0.500f, 0.50f, 0.500f, 0.246f, 0.000f}},
		{"Autopan",  {0.500f, 0.500f, 0.500f, 0.500f, 0.250f, 0.650f, 0.250f, 0.500f, 0.50f, 0.500f, 0.246f, 0.000f}},
		{"Tremolo",  {0.500f, 0.500f, 0.500f, 0.500f, 0.750f, 0.650f, 0.250f, 0.500f, 0.50f, 0.500f, 0.246f, 0.000f}},
		{"Overdrive",{0.500f, 0.500f, 0.600f, 0.600f, 0.500f, 0.650f, 0.250f, 0.500f, 0.50f, 0.500f, 0.146f, 0.700f}},
		{"Suitcase", {0.550f, 0.500f, 0.400f, 0.400f, 0.300f, 0.580f, 0.250f, 0.800f, 0.50f, 0.500f, 0.146f, 0.100f}},
		{"Dyno",     {0.550f, 0.500f, 0.850f, 0.900f, 0.500f, 0.650f, 0.450f, 0.500f, 0.50f, 0.500f, 0.146f, 0.150f}},
	};

	// mdaEPiano crossfades the loop ends into the sample data once (in place)
	bool s_bDataPrepared = false;
}

CEPianoCore::CEPianoCore(unsigned nSampleRate)
	: m_nSampleRate(static_cast<float>(nSampleRate)),
	  m_nInvSampleRate(1.0f / nSampleRate),
	  m_nProgram(0),
	  m_Parameters{},
	  m_KeyGroups{},
	  m_Voices{},
	  m_nActiveVoices(0),
	  m_nPoly(16),
	  m_nMaxPoly(MaxVoices),
	  m_bSustain(false),
	  m_nSize(0),
	  m_nWidth(0.0f),
	  m_nLFO0(0.0f),
	  m_nLFO1(1.0f),
	  m_nLFODelta(0.0f),
	  m_nLMod(0.0f),
	  m_nRMod(0.0f),
	  m_nTreble(0.0f),
	  m_nTrebleFreq(0.0f),
	  m_nTrebleL(0.0f),
	  m_nTrebleR(0.0f),
	  m_nFine(0.0f),
	  m_nRandom(0.0f),
	  m_nOverdrive(0.0f),
	  m_nVelSens(1.0f),
	  m_nVolume(0.2f),
	  m_nExpression(1.0f),
	  m_nPitchBend(0.0f),
	  m_nPitchBendRange(2)
{
	// Waveform data and key mapping (mdaEPiano constructor)
	TKeyGroup* k = m_KeyGroups;
	k[0].Root = 36;  k[0].High = 39;  // C1
	k[3].Root = 43;  k[3].High = 45;  // G1
	k[6].Root = 48;  k[6].High = 51;  // C2
	k[9].Root = 55;  k[9].High = 57;  // G2
	k[12].Root = 60; k[12].High = 63; // C3
	k[15].Root = 67; k[15].High = 69; // G3
	k[18].Root = 72; k[18].High = 75; // C4
	k[21].Root = 79; k[21].High = 81; // G4
	k[24].Root = 84; k[24].High = 87; // C5
	k[27].Root = 91; k[27].High = 93; // G5
	k[30].Root = 96; k[30].High = 999; // C6

	static const int32_t Layout[33][3] = {
		{0, 8476, 4400},           {8477, 16248, 4903},       {16249, 34565, 6398},      {34566, 41384, 3938},
		{41385, 45760, 1633},      {45761, 65211, 5245},      {65212, 72897, 2937},      {72898, 78626, 2203},
		{78627, 100387, 6368},     {100388, 116297, 10452},   {116298, 127661, 5217},    {127662, 144113, 3099},
		{144114, 152863, 4284},    {152864, 173107, 3916},    {173108, 192734, 2937},    {192735, 204598, 4732},
		{204599, 218995, 4733},    {218996, 233801, 2285},    {233802, 248011, 4098},    {248012, 265287, 4099},
		{265288, 282255, 3609},    {282256, 293776, 2446},    {293777, 312566, 6278},    {312567, 330200, 2283},
		{330201, 348889, 2689},    {348890, 365675, 4370},    {365676, 383661, 5225},    {383662, 393372, 2811},
		{383662, 393372, 2811}, // ghost
		{393373, 406045, 4522},    {406046, 414486, 2306},
		{406046, 414486, 2306}, // ghost
		{414487, 422408, 2169},
	};
	for (int i = 0; i < 33; ++i)
	{
		k[i].Pos = Layout[i][0];
		k[i].End = Layout[i][1];
		k[i].Loop = Layout[i][2];
	}

	// Extra crossfade looping (once: the data is shared by all instances)
	if (!s_bDataPrepared)
	{
		for (int32_t g = 0; g < 28; ++g)
		{
			int32_t p0 = k[g].End;
			int32_t p1 = k[g].End - k[g].Loop;
			float xf = 1.0f;
			const float dxf = -0.02f;
			while (xf > 0.0f)
			{
				epianoData[p0] = static_cast<short>((1.0f - xf) * epianoData[p0] + xf * epianoData[p1]);
				--p0;
				--p1;
				xf += dxf;
			}
		}
		s_bDataPrepared = true;
	}

	for (TVoice& Voice : m_Voices)
	{
		Voice.Env = 0.0f;
		Voice.Dec = 0.99f; // all notes off
	}

	SetProgram(0);
}

const char* CEPianoCore::GetProgramName(unsigned nProgram)
{
	return nProgram < Programs ? ::Programs[nProgram].Name : "?";
}

void CEPianoCore::SetPolyphony(unsigned nVoices)
{
	m_nMaxPoly = static_cast<int32_t>(nVoices < 1 ? 1 : (nVoices > MaxVoices ? MaxVoices : nVoices));
	Update();
}

void CEPianoCore::SetProgram(unsigned nProgram)
{
	m_nProgram = nProgram % Programs;
	memcpy(m_Parameters, ::Programs[m_nProgram].Parameters, sizeof(m_Parameters));
	Update();
}

void CEPianoCore::SetParameter(TParameter Parameter, float nValue)
{
	m_Parameters[Parameter] = nValue;
	Update();
}

void CEPianoCore::Update()
{
	const float* p = m_Parameters;
	m_nSize = static_cast<int32_t>(12.0f * p[Hardness] - 6.0f);

	m_nTreble = 4.0f * p[TrebleBoost] * p[TrebleBoost] - 1.0f; // treble gain
	const float nTrebleHz = p[TrebleBoost] > 0.5f ? 14000.0f : 5000.0f;
	m_nTrebleFreq = 1.0f - expf(-m_nInvSampleRate * nTrebleHz);

	m_nRMod = m_nLMod = p[Modulation] + p[Modulation] - 1.0f; // LFO depth
	if (p[Modulation] < 0.5f)
		m_nRMod = -m_nRMod;

	m_nLFODelta = 6.283f * m_nInvSampleRate * expf(6.22f * p[LFORate] - 2.61f); // LFO rate

	m_nVelSens = 1.0f + p[VelocitySense] + p[VelocitySense];
	if (p[VelocitySense] < 0.25f)
		m_nVelSens -= 0.75f - 3.0f * p[VelocitySense];

	m_nWidth = 0.03f * p[StereoWidth];
	// The program's polyphony parameter is 16 voices; mt32-pi.cfg sets the limit
	const int32_t nPoly = 1 + static_cast<int32_t>(31.9f * p[Polyphony]);
	m_nPoly = nPoly < m_nMaxPoly ? nPoly : m_nMaxPoly;
	m_nFine = p[FineTuning] - 0.5f;
	m_nRandom = 0.077f * p[RandomTuning] * p[RandomTuning];
	m_nOverdrive = 1.8f * p[Overdrive];
}

void CEPianoCore::NoteOn(int32_t nNote, int32_t nVelocity)
{
	if (nVelocity > 0)
	{
		int32_t vl = 0;
		if (m_nActiveVoices < m_nPoly) // add a note
			vl = m_nActiveVoices++;
		else // steal the quietest voice
		{
			float l = 99.0f;
			for (int32_t v = 0; v < m_nPoly; ++v)
			{
				if (m_Voices[v].Env < l)
				{
					l = m_Voices[v].Env;
					vl = v;
				}
			}
		}
		TVoice& Voice = m_Voices[vl];

		int32_t k = (nNote - 60) * (nNote - 60);
		float l = m_nFine + m_nRandom * (static_cast<float>(k % 13) - 6.5f); // random & fine tune

		k = 0;
		while (nNote > (m_KeyGroups[k].High + m_nSize))
			k += 3; // find keygroup
		l += static_cast<float>(nNote - m_KeyGroups[k].Root); // pitch
		l = 32000.0f * m_nInvSampleRate * expf(0.05776226505f * l);
		Voice.Delta = 65536.0f * l;
		Voice.Frac = 0;

		if (nVelocity > 48)
			++k; // mid velocity sample
		if (nVelocity > 80)
			++k; // high velocity sample
		Voice.Pos = m_KeyGroups[k].Pos;
		Voice.End = m_KeyGroups[k].End - 1;
		Voice.Loop = m_KeyGroups[k].Loop;

		Voice.Env = (3.0f + 2.0f * m_nVelSens) * powf(0.0078f * nVelocity, m_nVelSens); // velocity
		if (nNote > 60)
			Voice.Env *= expf(0.01f * static_cast<float>(60 - nNote)); // high notes quieter

		Voice.Note = nNote; // note -> pan
		int32_t nPanNote = nNote < 12 ? 12 : (nNote > 108 ? 108 : nNote);
		Voice.OutR = 1.0f + m_nWidth * static_cast<float>(nPanNote - 60);
		Voice.OutL = 2.0f - Voice.OutR;

		if (nPanNote < 44)
			nPanNote = 44; // limit max decay length
		Voice.Dec = static_cast<float>(exp(-m_nInvSampleRate * exp(-1.0 + 0.03 * nPanNote - 2.0 * m_Parameters[EnvelopeDecay])));
	}
	else // note off
	{
		const float nRelease =
			static_cast<float>(exp(-m_nInvSampleRate * exp(6.0 + 0.01 * nNote - 5.0 * m_Parameters[EnvelopeRelease])));
		for (TVoice& Voice : m_Voices)
		{
			if (Voice.Note != nNote)
				continue;
			if (!m_bSustain)
				Voice.Dec = nNote == Sustain
				                ? static_cast<float>(exp(-m_nInvSampleRate * exp(6.0 + 0.01 * 60 - 5.0 * m_Parameters[EnvelopeRelease])))
				                : nRelease;
			else
				Voice.Note = Sustain;
		}
	}
}

void CEPianoCore::AllNotesOff()
{
	for (TVoice& Voice : m_Voices)
		Voice.Dec = 0.99f;
	m_bSustain = false;
}

void CEPianoCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	const float nNorm = nValue / 127.0f;

	switch (nController)
	{
		case 1: // Mod wheel: overrides the pan / tremolo depth (as mdaEPiano)
		{
			const float nModWheel = 0.0078f * nValue;
			if (nModWheel > 0.05f)
			{
				m_nRMod = m_nLMod = nModWheel;
				if (m_Parameters[Modulation] < 0.5f)
					m_nRMod = -m_nRMod;
			}
			else
				Update();
			break;
		}

		case 7: // Volume (mdaEPiano curve; 100 = 0.2 like its default)
			m_nVolume = 0.00002f * nValue * nValue;
			break;

		case 11:
			m_nExpression = nNorm;
			break;

		case 64: // Sustain
		case 66: // Sostenuto (mdaEPiano treats it as sustain)
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				NoteOn(Sustain, 0); // end all sustained notes
			break;

		case 70:
			SetParameter(Overdrive, nNorm);
			break;

		case 71:
			SetParameter(Hardness, nNorm);
			break;

		case 72:
			SetParameter(EnvelopeRelease, nNorm);
			break;

		case 73:
			SetParameter(EnvelopeDecay, nNorm);
			break;

		case 74:
			SetParameter(TrebleBoost, nNorm);
			break;

		case 76:
			SetParameter(LFORate, nNorm);
			break;

		case 77:
			SetParameter(Modulation, nNorm);
			break;

		case 120:
		case 123:
			AllNotesOff();
			break;

		case 121:
			m_nExpression = 1.0f;
			m_nPitchBend = 0.0f;
			Update(); // mod wheel depth back to the program's
			break;

		default:
			break;
	}
}

void CEPianoCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus & 0xF0)
	{
		case 0x80:
			NoteOn(nData1, 0);
			break;

		case 0x90:
			NoteOn(nData1, nData2);
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		case 0xC0:
			SetProgram(nData1);
			break;

		case 0xE0:
			m_nPitchBend = (((nData2 << 7) | nData1) - 8192) * m_nPitchBendRange / 8192.0f;
			break;

		default:
			break;
	}
}

void CEPianoCore::Render(float* pOutBuffer, size_t nFrames)
{
	const float nOD = m_nOverdrive;
	// mdaEPiano's level puts a 6-note chord (velocity 100) up to 1.5: halve it,
	// the engine wrapper adds the usual soft limiter on top
	const float nGain = OutputGain * m_nVolume * m_nExpression;

	// Pitch bend applies to all sounding voices; the increment is fixed per call
	const float nBend = m_nPitchBend != 0.0f ? exp2f(m_nPitchBend / 12.0f) : 1.0f;
	int32_t Deltas[MaxVoices];
	for (int32_t v = 0; v < m_nActiveVoices; ++v)
		Deltas[v] = static_cast<int32_t>(m_Voices[v].Delta * nBend);

	if (m_nActiveVoices == 0 && m_Parameters[Modulation] > 0.5f)
	{
		m_nLFO0 = -0.7071f; // reset the tremolo phase (as mdaEPiano between events)
		m_nLFO1 = 0.7071f;
	}

	for (size_t n = 0; n < nFrames; ++n)
	{
		float l = 0.0f, r = 0.0f;

		for (int32_t v = 0; v < m_nActiveVoices; ++v)
		{
			TVoice& V = m_Voices[v];
			V.Frac += Deltas[v]; // integer-based linear interpolation
			V.Pos += V.Frac >> 16;
			V.Frac &= 0xFFFF;
			if (V.Pos > V.End)
				V.Pos -= V.Loop;

			const int32_t i = epianoData[V.Pos] + ((V.Frac * (epianoData[V.Pos + 1] - epianoData[V.Pos])) >> 16);
			float x = V.Env * static_cast<float>(i) / 32768.0f;
			V.Env = V.Env * V.Dec; // envelope

			if (x > 0.0f) // overdrive
			{
				x -= nOD * x * x;
				if (x < -V.Env)
					x = -V.Env;
			}

			l += V.OutL * x;
			r += V.OutR * x;
		}

		m_nTrebleL += m_nTrebleFreq * (l - m_nTrebleL); // treble boost
		m_nTrebleR += m_nTrebleFreq * (r - m_nTrebleR);
		r += m_nTreble * (r - m_nTrebleR);
		l += m_nTreble * (l - m_nTrebleL);

		m_nLFO0 += m_nLFODelta * m_nLFO1; // LFO for tremolo and autopan
		m_nLFO1 -= m_nLFODelta * m_nLFO0;
		l += l * m_nLMod * m_nLFO1;
		r += r * m_nRMod * m_nLFO1;

		pOutBuffer[n * 2] = l * nGain;
		pOutBuffer[n * 2 + 1] = r * nGain;
	}

	if (fabsf(m_nTrebleL) < 1.0e-10f)
		m_nTrebleL = 0.0f; // anti-denormal
	if (fabsf(m_nTrebleR) < 1.0e-10f)
		m_nTrebleR = 0.0f;

	for (int32_t v = 0; v < m_nActiveVoices; ++v)
		if (m_Voices[v].Env < Silence)
			m_Voices[v] = m_Voices[--m_nActiveVoices];
}
