//
// open303core.cpp
//
// ACRSynth: TB-303 style bass line engine based on Open303. See open303core.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/open303/open303core.h"

#include <climits>
#include <cmath>
#include <cstring>

// Open303 (external/open303/Source/DSPCode)
#include "rosic_Open303.h"

namespace
{
	// Knob ranges of the Open303 VST plugin (Open303VST::setParameter)
	inline double LinToExp(double nValue, double nMin, double nMax) { return nMin * std::exp(nValue * std::log(nMax / nMin)); }
	inline double Norm(uint8_t nValue) { return nValue / 127.0; }
}

// Built-in presets; the first one is the default of the Open303 VST plugin
const COpen303Core::TPreset COpen303Core::Presets[] = {
	// Level: measured with tests/open303 (bass line with accents) for a peak of about 0.75
	//  Name          Wave  Cutoff  Reso  EnvMod Decay Accent Filter                        Level
	{"Classic", 0.85f, 500.0f, 50.0f, 25.0f, 400.0f, 50.0f, rosic::TeeBeeFilter::LP_18, 0.0f},
	{"Acid Squelch", 0.0f, 400.0f, 85.0f, 75.0f, 300.0f, 80.0f, rosic::TeeBeeFilter::LP_18, -8.0f},
	{"Square Bass", 1.0f, 700.0f, 30.0f, 20.0f, 600.0f, 40.0f, rosic::TeeBeeFilter::LP_24, 0.0f},
	{"Soft Saw", 0.0f, 1200.0f, 15.0f, 10.0f, 1500.0f, 20.0f, rosic::TeeBeeFilter::LP_12, -5.5f},
	{"Resonant Pluck", 0.5f, 330.0f, 95.0f, 90.0f, 200.0f, 100.0f, rosic::TeeBeeFilter::LP_18, -7.0f},
	{"Band Pass", 0.3f, 900.0f, 60.0f, 50.0f, 500.0f, 60.0f, rosic::TeeBeeFilter::BP_12_12, 4.5f},
};

const unsigned COpen303Core::PresetCount = sizeof(Presets) / sizeof(Presets[0]);

COpen303Core::COpen303Core(unsigned nSampleRate)
	: m_pSynth(new rosic::Open303),
	  m_nPreset(0),
	  m_nPitchBendRange(2),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_bSustain(false),
	  m_SustainedNotes{0},
	  m_HeldNotes{0}
{
	m_pSynth->setSampleRate(nSampleRate);
	SelectPreset(0);
}

COpen303Core::~COpen303Core()
{
	delete m_pSynth;
}

void COpen303Core::SelectPreset(unsigned nPreset)
{
	m_nPreset = nPreset % PresetCount;
	const TPreset& Preset = Presets[m_nPreset];

	m_pSynth->setWaveform(Preset.Waveform);
	m_pSynth->setCutoff(Preset.Cutoff);
	m_pSynth->setResonance(Preset.Resonance);
	m_pSynth->setEnvMod(Preset.EnvMod);
	m_pSynth->setDecay(Preset.Decay);
	m_pSynth->setAccent(Preset.Accent);
	m_pSynth->filter.setMode(Preset.FilterMode);
	m_pSynth->setVolume(-6.0 + Preset.Level); // -6 dB = Open303 VST default
}

void COpen303Core::ControlChange(uint8_t nController, uint8_t nValue)
{
	switch (nController)
	{
		case 1: // Mod wheel: envelope modulation
		case 12:
			m_pSynth->setEnvMod(Norm(nValue) * 100.0);
			break;

		case 5: // Portamento time: slide time 10-500 ms
			m_pSynth->setSlideTime(LinToExp(Norm(nValue), 10.0, 500.0));
			break;

		case 7:
			m_nVolume = static_cast<float>(Norm(nValue));
			break;

		case 11:
			m_nExpression = static_cast<float>(Norm(nValue));
			break;

		case 16: // Accent amount
			m_pSynth->setAccent(Norm(nValue) * 100.0);
			break;

		case 64: // Sustain: hold notes (also keeps sliding between held notes)
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
			{
				for (unsigned nNote = 0; nNote < 128; ++nNote)
				{
					if (m_SustainedNotes[nNote])
					{
						m_SustainedNotes[nNote] = 0;
						m_HeldNotes[nNote] = 0;
						m_pSynth->noteOn(nNote, 0, 0.0);
					}
				}
			}
			break;

		case 70: // Waveform: saw (0) to square (127)
			m_pSynth->setWaveform(Norm(nValue));
			break;

		case 71: // Resonance
			m_pSynth->setResonance(Norm(nValue) * 100.0);
			break;

		case 74: // Cutoff, same exponential range as the Open303 knob
			m_pSynth->setCutoff(LinToExp(Norm(nValue), 314.0, 2394.0));
			break;

		case 75: // Decay
			m_pSynth->setDecay(LinToExp(Norm(nValue), 200.0, 2000.0));
			break;

		case 120: // All sound off
		case 123: // All notes off
			AllNotesOff();
			break;

		case 121: // Reset all controllers
			m_nExpression = 1.0f;
			m_pSynth->setPitchBend(0.0);
			break;

		default:
			break;
	}
}

void COpen303Core::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus & 0xF0)
	{
		case 0x80:
		case 0x90:
			if ((nStatus & 0xF0) == 0x80 || nData2 == 0)
			{
				if (!m_HeldNotes[nData1])
					break;
				if (m_bSustain)
					m_SustainedNotes[nData1] = 1;
				else
				{
					m_HeldNotes[nData1] = 0;
					m_pSynth->noteOn(nData1, 0, 0.0);
				}
			}
			else
			{
				// Open303 keeps a list of held notes and removes all entries of a key on
				// note off, so a repeated note-on of a held key is harmless
				m_SustainedNotes[nData1] = 0;
				m_HeldNotes[nData1] = 1;
				m_pSynth->noteOn(nData1, nData2, 0.0);
			}
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		case 0xC0:
			SelectPreset(nData1);
			break;

		case 0xE0:
		{
			const int nBend = ((nData2 << 7) | nData1) - 8192;
			m_pSynth->setPitchBend(nBend * m_nPitchBendRange / 8192.0);
			break;
		}

		default:
			break;
	}
}

void COpen303Core::AllNotesOff()
{
	m_bSustain = false;
	memset(m_SustainedNotes, 0, sizeof(m_SustainedNotes));
	memset(m_HeldNotes, 0, sizeof(m_HeldNotes));
	m_pSynth->allNotesOff();
}

void COpen303Core::Render(float* pOutBuffer, size_t nFrames)
{
	const float nGain = m_nVolume * m_nExpression;
	for (size_t i = 0; i < nFrames; ++i)
	{
		const float nSample = static_cast<float>(m_pSynth->getSample()) * nGain;
		pOutBuffer[i * 2] = nSample;
		pOutBuffer[i * 2 + 1] = nSample;
	}
}

bool COpen303Core::IsPlaying() const
{
	for (uint8_t nHeld : m_HeldNotes)
		if (nHeld)
			return true;
	return false;
}

float COpen303Core::GetCutoff() const
{
	return static_cast<float>(m_pSynth->getCutoff());
}

float COpen303Core::GetResonance() const
{
	return static_cast<float>(m_pSynth->getResonance());
}
