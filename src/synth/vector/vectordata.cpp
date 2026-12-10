//
// vectordata.cpp
//
// ACRSynth: data enginu Vector – spektra jednocyklových vln (vlastní sada ve stylu
// Prophet VS: harmonické řady, formanty, „sklo“, digitální spektra), řady vln ve
// stylu Wavestation a presety obou režimů. Vše vlastní, bez ROM.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cmath>
#include <cstdint>

#include "synth/vector/vectorcore.h"
#include "synth/vector/vectorwaves.h"

namespace
{
	// Pořadí = index vlny (CVectorCore::WaveCount)
	enum TWave : uint8_t
	{
		Sine, Triangle, Saw, Square, Pulse25, Pulse10, Organ1, Organ2,
		Clarinet, VoxA, VoxE, VoxI, VoxO, VoxU, Glass1, Glass2,
		Bell, Digital1, Digital2, Metal, Brass, Strings, Reed, Clav,
		Bass, SawOct, Quint, Comb, Air, Pad, Spectral, Grit,
	};

	const char* const WaveNames[CVectorCore::WaveCount] = {
		"Sine", "Triangle", "Saw", "Square", "Pulse 25", "Pulse 10", "Organ 1", "Organ 2",
		"Clarinet", "Vox A", "Vox E", "Vox I", "Vox O", "Vox U", "Glass 1", "Glass 2",
		"Bell", "Digital 1", "Digital 2", "Metal", "Brass", "Strings", "Reed", "Clav",
		"Bass", "Saw octave", "Quint", "Comb", "Air", "Pad", "Spectral", "Grit",
	};

	// Deterministický pseudonáhodný generátor (stejné vlny na Pi i ve Windows)
	struct TRandom
	{
		uint32_t nState;
		float Next()
		{
			nState = nState * 1664525u + 1013904223u;
			return (nState >> 8) * (1.0f / 16777216.0f);
		}
	};

	// Formanty pro vlny Vox: (Hz, zisk, šířka pásma), základní tón C3 = 130,8 Hz
	struct TFormant
	{
		float nFrequency, nGain, nBandwidth;
	};

	float FormantGain(const TFormant* pFormants, unsigned nHarmonic)
	{
		const float nFrequency = nHarmonic * 130.81f;
		float nGain = 0.0f;
		for (unsigned i = 0; i < 3; ++i)
		{
			const float d = (nFrequency - pFormants[i].nFrequency) / pFormants[i].nBandwidth;
			nGain += pFormants[i].nGain / (1.0f + d * d);
		}
		return nGain;
	}

	bool IsPrime(unsigned n)
	{
		if (n < 2)
			return false;
		for (unsigned d = 2; d * d <= n; ++d)
			if (n % d == 0)
				return false;
		return true;
	}

	constexpr float Pi = 3.14159265358979f;
}

const char* VectorWaveName(unsigned nWave)
{
	return nWave < CVectorCore::WaveCount ? WaveNames[nWave] : "";
}

// Spektrum vlny: amplitudy a fáze (0..1 periody) harmonických 1..nHarmonics
// (pAmplitude[0] = 1. harmonická). Hladiny se normalizují až po syntéze.
void VectorWaveSpectrum(unsigned nWave, float* pAmplitude, float* pPhase, unsigned nHarmonics)
{
	static const TFormant Vowels[5][3] = {
		{{730, 1.0f, 90}, {1090, 0.5f, 110}, {2440, 0.3f, 160}}, // A
		{{530, 1.0f, 80}, {1840, 0.5f, 120}, {2480, 0.3f, 160}}, // E
		{{270, 1.0f, 60}, {2290, 0.4f, 120}, {3010, 0.3f, 180}}, // I
		{{570, 1.0f, 80}, {840, 0.6f, 90}, {2410, 0.2f, 160}},   // O
		{{300, 1.0f, 60}, {870, 0.5f, 90}, {2240, 0.15f, 160}},  // U
	};

	TRandom Random = {0x5EED0000u + nWave * 7919u};

	for (unsigned i = 0; i < nHarmonics; ++i)
	{
		const unsigned n = i + 1;
		const float f = static_cast<float>(n);
		const bool bOdd = n & 1;
		float a = 0.0f;
		float p = 0.0f;

		switch (nWave)
		{
		case Sine: a = n == 1 ? 1.0f : 0.0f; break;
		case Triangle: a = bOdd ? 1.0f / (f * f) : 0.0f; p = (n % 4 == 3) ? 0.5f : 0.0f; break;
		case Saw: a = 1.0f / f; break;
		case Square: a = bOdd ? 1.0f / f : 0.0f; break;
		case Pulse25: a = std::fabs(std::sin(Pi * f * 0.25f)) / f; break;
		case Pulse10: a = std::fabs(std::sin(Pi * f * 0.10f)) / f; break;

		case Organ1: // táhla 8' 4' 2 2/3' 2' (888800000 a trochu výš)
			a = n == 1 ? 1.0f : n == 2 ? 0.8f : n == 3 ? 0.6f : n == 4 ? 0.5f : 0.0f;
			break;
		case Organ2: // plná táhla 16'..1' (bez subharmonické)
			a = (n == 1 || n == 2 || n == 3 || n == 4 || n == 5 || n == 6 || n == 8) ? 0.8f / std::sqrt(f) : 0.0f;
			break;
		case Clarinet: a = bOdd ? 1.0f / f : (n > 8 ? 0.2f / f : 0.0f); break;

		case VoxA: case VoxE: case VoxI: case VoxO: case VoxU:
			a = FormantGain(Vowels[nWave - VoxA], n) / std::sqrt(f);
			break;

		case Glass1: // základ a shluk vysokých harmonických
			a = n == 1 ? 1.0f : (n >= 9 && n <= 14) ? 0.45f / (1.0f + std::fabs(f - 11.0f)) : 0.0f;
			break;
		case Glass2: // řídké vysoké harmonické 1, 5, 11, 17, 23, 29
			a = n == 1 ? 0.8f : (n % 6 == 5 && n <= 29) ? 0.6f / std::sqrt(f / 5.0f) : 0.0f;
			break;
		case Bell: // „zvon“ z harmonických 1, 3, 7, 12, 18, 25
			a = n == 1 ? 1.0f : n == 3 ? 0.6f : n == 7 ? 0.5f : n == 12 ? 0.35f : n == 18 ? 0.25f : n == 25 ? 0.15f : 0.0f;
			break;
		case Digital1: // plochý náhodný spektrální „digitál“ do 64. harmonické
			a = n <= 64 ? Random.Next() : 0.0f;
			p = Random.Next();
			break;
		case Digital2:
			a = n <= 128 ? Random.Next() / std::sqrt(f) : 0.0f;
			break;
		case Metal: a = (n == 1 || IsPrime(n)) && n <= 61 ? 1.0f / std::sqrt(f) : 0.0f; break;
		case Brass: a = 1.0f / f * (1.0f + 2.0f * std::exp(-(f - 5.0f) * (f - 5.0f) / 8.0f)); break;
		case Strings: a = 1.0f / std::pow(f, 1.2f); p = Random.Next(); break;
		case Reed: a = bOdd ? 1.0f / std::sqrt(f) : 0.25f / f; a *= n <= 40 ? 1.0f : 0.3f; break;
		case Clav: a = std::fabs(std::sin(Pi * f * 0.18f)) / std::sqrt(f) * (n <= 48 ? 1.0f : 0.2f); break;
		case Bass: a = n <= 6 ? 1.0f / (1.0f + 0.4f * (f - 1.0f)) : 0.15f / f; break;
		case SawOct: a = 1.0f / f + (n % 2 == 0 ? 2.0f / f : 0.0f); break;
		case Quint: a = (n == 1 || n == 2 || n == 3 || n == 4 || n == 6 || n == 8 || n == 9 || n == 12) ? 1.0f / std::sqrt(f) : 0.0f; break;
		case Comb: a = n % 4 == 0 ? 0.0f : 1.0f / f; break;
		case Air: a = n == 1 ? 0.3f : (n >= 16 && n <= 64) ? 0.12f * Random.Next() : 0.0f; p = Random.Next(); break;
		case Pad: a = n <= 24 ? 1.0f / f : 0.0f; p = Random.Next(); break;
		case Spectral: a = (n & (n - 1)) == 0 ? 1.0f / std::sqrt(f) : 0.0f; break;
		case Grit: a = Random.Next() / std::sqrt(f); p = Random.Next(); break;
		default: break;
		}

		pAmplitude[i] = a;
		pPhase[i] = p;
	}
}

const char* CVectorCore::GetWaveName(unsigned nWave)
{
	return VectorWaveName(nWave);
}

// ---- Řady vln (Wavestation): {vlna, půltóny, délka ms, crossfade ms} ----
const CVectorCore::TSequence CVectorCore::Sequences[CVectorCore::SequenceCount] = {
	{"Glass steps", 4, 0, {{Glass1, 0, 180, 40}, {Glass2, 0, 180, 40}, {Bell, 0, 180, 40}, {Spectral, 0, 180, 40}}},
	{"Vowels", 5, 0, {{VoxA, 0, 400, 350}, {VoxE, 0, 400, 350}, {VoxI, 0, 400, 350}, {VoxO, 0, 400, 350}, {VoxU, 0, 400, 350}}},
	{"Digi arp", 4, 0, {{Saw, 0, 125, 4}, {Saw, 7, 125, 4}, {Saw, 12, 125, 4}, {Saw, 19, 125, 4}}},
	{"Organ pulse", 4, 0, {{Organ1, 0, 220, 120}, {Pulse25, 0, 220, 120}, {Organ2, 0, 220, 120}, {Square, 0, 220, 120}}},
	{"Bass seq", 6, 0, {{Bass, 0, 125, 3}, {Bass, 12, 125, 3}, {Saw, 0, 125, 3}, {Pulse25, 7, 125, 3}, {Bass, 0, 125, 3}, {Square, 10, 125, 3}}},
	{"Spectral drift", 6, 0, {{Pad, 0, 700, 650}, {Digital2, 0, 700, 650}, {Air, 0, 700, 650}, {Strings, 0, 700, 650},
	                          {Spectral, 0, 700, 650}, {Glass1, 0, 700, 650}}},
	{"Gamelan", 4, 0, {{Bell, 0, 160, 10}, {Metal, 5, 160, 10}, {Bell, 7, 160, 10}, {Glass2, 12, 160, 10}}},
	{"Pulse rhythm", 8, 0, {{Pulse10, 0, 100, 2}, {Saw, 0, 100, 2}, {Pulse10, 12, 100, 2}, {Square, 0, 100, 2},
	                        {Pulse10, 0, 100, 2}, {Clav, 7, 100, 2}, {Pulse25, 12, 100, 2}, {Comb, 0, 100, 2}}},
};

namespace
{
	using TPreset = CVectorCore::TPreset;

	constexpr int8_t NoSeq = -1;

	// Řady (index do CVectorCore::Sequences)
	enum : int8_t { SeqGlass, SeqVowels, SeqArp, SeqOrgan, SeqBass, SeqDrift, SeqGamelan, SeqRhythm };

	// Body vektoru: A vlevo (-1, 0), B nahoře (0, 1), C vpravo (1, 0), D dole (0, -1)
	// {název, osc A–D {vlna, řada, půltóny, centy}, body 0–4, časy do bodů 1–4 (s),
	//  smyčka od bodu, tam a zpět, cutoff, rezonance, obálka filtru (okt.), key track,
	//  obálka filtru ADSR, obálka VCA ADSR, velocity, LFO Hz, LFO vektor, vibrato (centy),
	//  LFO filtr (okt.), chorus}
	const TPreset VSPresets[] = {
		{"VS Pad", {{Strings, NoSeq, 0, 0}, {Pad, NoSeq, 0, 5}, {Glass1, NoSeq, 12, 0}, {VoxO, NoSeq, 0, -5}},
		 {{-1, 0}, {0, 0.6f}, {0.8f, 0}, {0, -0.6f}, {0, 0}}, {1.5f, 2, 2, 2}, 1, true,
		 0.72f, 0.15f, 1.0f, 0.3f, {0.8f, 2, 0.6f, 1.5f}, {0.6f, 1, 0.85f, 1.5f}, 0.4f, 0.3f, 0.1f, 4, 0, 0.5f},
		{"Glass Choir", {{Glass1, NoSeq, 0, 0}, {VoxA, NoSeq, 0, 4}, {Glass2, NoSeq, 12, 0}, {VoxU, NoSeq, 0, -4}},
		 {{0.8f, 0.2f}, {0, 0.8f}, {-0.8f, 0}, {0, -0.8f}, {0, 0}}, {1.2f, 1.8f, 1.8f, 2}, 1, true,
		 0.8f, 0.1f, 0.5f, 0.2f, {0.05f, 1.5f, 0.7f, 1}, {0.3f, 1, 0.8f, 2}, 0.4f, 4.5f, 0.0f, 5, 0, 0.6f},
		{"Evolution", {{Digital1, NoSeq, 0, 0}, {Spectral, NoSeq, 0, 3}, {Air, NoSeq, 12, 0}, {Pad, NoSeq, 0, -3}},
		 {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {0, 0}}, {3, 3, 3, 3}, 0, false,
		 0.65f, 0.3f, 1.5f, 0.2f, {2, 3, 0.5f, 3}, {1.5f, 2, 0.9f, 3}, 0.3f, 0.15f, 0.15f, 0, 0, 0.5f},
		{"Vox Sweep", {{VoxA, NoSeq, 0, 0}, {VoxE, NoSeq, 0, 0}, {VoxO, NoSeq, 0, 0}, {VoxI, NoSeq, 0, 0}},
		 {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {0, 0}}, {0.4f, 0.4f, 0.4f, 0.5f}, 0, true,
		 0.85f, 0.05f, 0.3f, 0.2f, {0.01f, 0.5f, 0.8f, 0.5f}, {0.15f, 0.5f, 0.9f, 0.6f}, 0.4f, 5, 0, 8, 0, 0.3f},
		{"Digital Bell", {{Bell, NoSeq, 0, 0}, {Glass2, NoSeq, 12, 0}, {Metal, NoSeq, 19, 0}, {Sine, NoSeq, 24, 0}},
		 {{0, 1}, {0.5f, 0}, {0, -0.7f}, {-0.6f, 0}, {-1, 0}}, {0.15f, 0.6f, 1.5f, 1}, -1, false,
		 0.85f, 0.1f, 0.8f, 0.3f, {0.001f, 1.5f, 0.2f, 1}, {0.002f, 3, 0, 1.5f}, 0.7f, 3, 0, 0, 0, 0.4f},
		{"VS Bass", {{Bass, NoSeq, 0, 0}, {Saw, NoSeq, 0, 0}, {Square, NoSeq, -12, 0}, {Sine, NoSeq, -12, 0}},
		 {{0, 1}, {-0.6f, 0}, {-0.8f, 0}, {-0.8f, 0}, {-0.8f, 0}}, {0.25f, 0.5f, 1, 1}, -1, false,
		 0.35f, 0.45f, 3.0f, 0.5f, {0.001f, 0.35f, 0.15f, 0.2f}, {0.001f, 1, 0.8f, 0.15f}, 0.6f, 5, 0, 0, 0, 0},
		{"Brass Vector", {{Brass, NoSeq, 0, 0}, {Saw, NoSeq, 0, 6}, {Brass, NoSeq, 0, -6}, {Reed, NoSeq, 0, 0}},
		 {{-1, 0}, {0, 0.5f}, {0.5f, 0}, {0.5f, 0}, {0.5f, 0}}, {0.3f, 0.8f, 1, 1}, -1, false,
		 0.45f, 0.15f, 2.5f, 0.4f, {0.08f, 0.6f, 0.5f, 0.3f}, {0.04f, 0.5f, 0.85f, 0.3f}, 0.6f, 5.5f, 0, 5, 0, 0.3f},
		{"Strings Vector", {{Strings, NoSeq, 0, 7}, {Saw, NoSeq, 0, -7}, {Strings, NoSeq, 12, 0}, {Pad, NoSeq, 0, 0}},
		 {{0, 0}, {0.4f, 0.4f}, {-0.4f, 0.4f}, {0, 0}, {0, 0}}, {2, 2, 2, 1}, 1, true,
		 0.62f, 0.1f, 0.8f, 0.3f, {0.5f, 1, 0.7f, 1}, {0.35f, 1, 0.9f, 1.2f}, 0.4f, 5, 0, 6, 0, 0.7f},
		{"Spin Pad", {{Organ2, NoSeq, 0, 0}, {Glass1, NoSeq, 0, 0}, {VoxO, NoSeq, 0, 0}, {Digital2, NoSeq, 0, 0}},
		 {{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}}, {0, 0, 0, 0}, -1, false,
		 0.7f, 0.2f, 0.5f, 0.2f, {0.5f, 1, 0.8f, 2}, {0.8f, 1, 0.9f, 2}, 0.3f, 0.25f, 0.9f, 0, 0, 0.5f},
		{"Organ Morph", {{Organ1, NoSeq, 0, 0}, {Organ2, NoSeq, 0, 0}, {Clarinet, NoSeq, 0, 0}, {Reed, NoSeq, 0, 0}},
		 {{-1, 0}, {-0.3f, 0}, {-0.3f, 0}, {-0.3f, 0}, {-0.3f, 0}}, {4, 1, 1, 1}, -1, false,
		 0.9f, 0.05f, 0, 0.2f, {0.001f, 0.1f, 1, 0.1f}, {0.005f, 0.1f, 1, 0.08f}, 0.2f, 6, 0, 0, 0, 0.4f},
		{"Glass Harp", {{Glass2, NoSeq, 0, 0}, {Sine, NoSeq, 12, 0}, {Glass1, NoSeq, 12, 0}, {Bell, NoSeq, 0, 0}},
		 {{1, 0}, {0, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0.5f, 1.5f, 1, 1}, -1, false,
		 0.7f, 0.1f, 1.5f, 0.3f, {0.001f, 1, 0.2f, 0.8f}, {0.001f, 2.5f, 0, 1.2f}, 0.7f, 4, 0, 3, 0, 0.5f},
		{"Metal Drift", {{Metal, NoSeq, 0, 0}, {Comb, NoSeq, 0, 0}, {Grit, NoSeq, -12, 0}, {Spectral, NoSeq, 0, 0}},
		 {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {0, 0}}, {1.5f, 1.5f, 1.5f, 1.5f}, 0, false,
		 0.6f, 0.55f, 0.5f, 0.2f, {0.5f, 2, 0.6f, 2}, {1, 1, 0.9f, 2.5f}, 0.3f, 0.2f, 0, 0, 0.5f, 0.4f},
		{"Pluck Vector", {{Clav, NoSeq, 0, 0}, {Pulse25, NoSeq, 0, 0}, {Saw, NoSeq, 0, 0}, {Triangle, NoSeq, 0, 0}},
		 {{0, 1}, {1, 0}, {0, -1}, {-1, 0}, {-1, 0}}, {0.08f, 0.2f, 0.3f, 0.3f}, -1, false,
		 0.3f, 0.3f, 4.0f, 0.5f, {0.001f, 0.3f, 0, 0.3f}, {0.001f, 0.8f, 0, 0.3f}, 0.8f, 5, 0, 0, 0, 0.2f},
		{"Air Voices", {{Air, NoSeq, 0, 0}, {VoxU, NoSeq, 0, 0}, {Air, NoSeq, 12, 0}, {VoxI, NoSeq, 0, 0}},
		 {{-0.5f, 0}, {0, 0.5f}, {0.5f, 0}, {0, -0.5f}, {0, 0}}, {2.5f, 2.5f, 2.5f, 2}, 1, true,
		 0.75f, 0.1f, 0.4f, 0.2f, {1, 2, 0.8f, 2}, {1.2f, 1, 0.9f, 2.5f}, 0.3f, 4, 0, 4, 0, 0.6f},
	};

	const TPreset WSPresets[] = {
		{"Glass Steps", {{0, SeqGlass, 0, 0}, {Sine, NoSeq, 12, 0}, {0, SeqGlass, 12, 0}, {Pad, NoSeq, 0, 0}},
		 {{-0.3f, 0}, {-0.3f, 0}, {-0.3f, 0}, {-0.3f, 0}, {-0.3f, 0}}, {0, 0, 0, 0}, -1, false,
		 0.8f, 0.1f, 0.5f, 0.3f, {0.001f, 1, 0.5f, 1}, {0.01f, 1.5f, 0.5f, 1}, 0.5f, 4, 0, 3, 0, 0.5f},
		{"Vowel Morph", {{0, SeqVowels, 0, 0}, {Pad, NoSeq, 0, 0}, {0, SeqVowels, 0, 8}, {VoxU, NoSeq, 0, 0}},
		 {{-1, 0}, {0, 0.5f}, {1, 0}, {0, -0.5f}, {0, 0}}, {2, 2, 2, 2}, 0, true,
		 0.8f, 0.05f, 0.3f, 0.2f, {0.2f, 1, 0.8f, 1}, {0.3f, 1, 0.9f, 1.2f}, 0.4f, 5, 0, 5, 0, 0.5f},
		{"Digi Arp", {{0, SeqArp, 0, 0}, {Saw, NoSeq, 0, 0}, {0, SeqArp, 12, 4}, {Square, NoSeq, -12, 0}},
		 {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0, 0, 0, 0}, -1, false,
		 0.55f, 0.35f, 1.5f, 0.4f, {0.001f, 0.2f, 0.3f, 0.2f}, {0.001f, 0.3f, 0.8f, 0.2f}, 0.6f, 5, 0, 0, 0, 0.3f},
		{"Organ Pulse", {{0, SeqOrgan, 0, 0}, {Organ1, NoSeq, 0, 0}, {0, SeqOrgan, 12, 0}, {Clarinet, NoSeq, 0, 0}},
		 {{-1, 0}, {0, 0.5f}, {0.5f, 0}, {0.5f, 0}, {0.5f, 0}}, {1.5f, 1.5f, 1, 1}, -1, false,
		 0.85f, 0.05f, 0, 0.2f, {0.001f, 0.1f, 1, 0.1f}, {0.005f, 0.1f, 1, 0.1f}, 0.2f, 6, 0, 4, 0, 0.4f},
		{"Bass Seq", {{0, SeqBass, 0, 0}, {Bass, NoSeq, 0, 0}, {0, SeqBass, -12, 0}, {Sine, NoSeq, -12, 0}},
		 {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0, 0, 0, 0}, -1, false,
		 0.4f, 0.4f, 2.5f, 0.5f, {0.001f, 0.15f, 0.2f, 0.15f}, {0.001f, 1, 0.8f, 0.15f}, 0.6f, 5, 0, 0, 0, 0},
		{"Spectral Drift", {{0, SeqDrift, 0, 0}, {Pad, NoSeq, 0, 0}, {0, SeqDrift, 7, 0}, {Air, NoSeq, 0, 0}},
		 {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {0, 0}}, {4, 4, 4, 3}, 0, true,
		 0.7f, 0.2f, 0.8f, 0.2f, {1.5f, 2, 0.7f, 3}, {1.5f, 2, 0.9f, 3}, 0.3f, 0.2f, 0.2f, 3, 0, 0.6f},
		{"Gamelan", {{0, SeqGamelan, 0, 0}, {Bell, NoSeq, 0, 0}, {0, SeqGamelan, 12, 0}, {Glass2, NoSeq, 0, 0}},
		 {{-1, 0}, {-0.3f, 0}, {-0.3f, 0}, {-0.3f, 0}, {-0.3f, 0}}, {1.5f, 1, 1, 1}, -1, false,
		 0.8f, 0.1f, 1.0f, 0.3f, {0.001f, 1, 0.3f, 1}, {0.001f, 2, 0.3f, 1.5f}, 0.6f, 4, 0, 0, 0, 0.4f},
		{"Pulse Rhythm", {{0, SeqRhythm, 0, 0}, {Pulse10, NoSeq, 0, 0}, {0, SeqRhythm, 12, 0}, {Comb, NoSeq, 0, 0}},
		 {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {0, 0}}, {0.8f, 0.8f, 0.8f, 0.5f}, 0, false,
		 0.5f, 0.4f, 2.0f, 0.4f, {0.001f, 0.1f, 0.4f, 0.2f}, {0.001f, 0.3f, 0.85f, 0.3f}, 0.5f, 0.5f, 0, 0, 0.5f, 0.3f},
	};
}

unsigned CVectorCore::GetPresetCount(TMode Mode)
{
	return Mode == TMode::VS ? sizeof(VSPresets) / sizeof(VSPresets[0]) : sizeof(WSPresets) / sizeof(WSPresets[0]);
}

const CVectorCore::TPreset& CVectorCore::GetPreset(TMode Mode, unsigned nIndex)
{
	const unsigned nCount = GetPresetCount(Mode);
	if (nIndex >= nCount)
		nIndex = 0;
	return Mode == TMode::VS ? VSPresets[nIndex] : WSPresets[nIndex];
}

const char* CVectorCore::GetModeName(TMode Mode)
{
	return Mode == TMode::VS ? "Vector VS" : "Wave sequence";
}
