//
// snesbank.cpp
//
// ACRSynth: engine SNES – sestavení obsahu ARAM (vzorky BRR, adresář,
// nástroje) ze SoundFontu nebo z vestavěné sady, viz snesbank.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/snes/snesbank.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "synth/awe32/sf2bank.h"
#include "synth/snes/brr.h"

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double DspRate = 32000.0;

	// Perioda čítačů obálky (vzorky při 32 kHz) pro rychlost 0-31 (0 = nikdy)
	const unsigned RatePeriods[32] = {0,   2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80,
	                                  64,  48,   40,   32,   24,   20,  16,  12,  10,  8,   6,   5,   4,   3,   2,  1};

	// Zástupce skupiny GM (program, jehož vzorek skupina sdílí) a nota, pro
	// kterou se v SoundFontu vybere oblast (vzorek)
	const struct
	{
		uint8_t nProgram;
		uint8_t nNote;
	} Families[CSnesBank::FamilyCount] = {
		{0, 60},   // piano
		{11, 72},  // chromatické perkuse: vibrafon
		{16, 60},  // varhany
		{25, 60},  // kytara: ocelové struny
		{33, 40},  // baskytara: prstová
		{40, 69},  // smyčce: housle
		{48, 60},  // soubor: smyčcový
		{61, 60},  // žestě: sekce
		{65, 65},  // plátky: alt saxofon
		{73, 79},  // flétny
		{81, 72},  // syntetické sólo: pila
		{89, 60},  // plochy: teplá
		{99, 60},  // efekty: atmosféra
		{104, 60}, // etnické: sitár
		{114, 72}, // perkusní: ocelové bubny
		{122, 60}, // zvukové efekty: příboj
	};

	// Skupiny bicích: zástupná nota (vzorek) a vlastnosti
	const struct
	{
		uint8_t nNote;
		uint8_t nExclusive;
		bool bTuned; // nota mění výšku (tomy), jinak hraje výšku zástupné noty
	} DrumGroups[CSnesBank::DrumGroupCount] = {
		{36, 0, false}, // kopák
		{38, 0, false}, // virbl
		{37, 0, false}, // rimshot
		{39, 0, false}, // tlesknutí
		{45, 0, true},  // tom
		{42, 1, false}, // hi-hat zavřený
		{46, 1, false}, // hi-hat otevřený
		{49, 0, false}, // crash
		{51, 0, false}, // ride
		{54, 0, false}, // tamburína
		{56, 0, false}, // kravský zvonec
	};

	// Nota bicí sady GM -> skupina (-1 = nehraje)
	int DrumGroupOf(unsigned nNote)
	{
		switch (nNote)
		{
			case 35: case 36: return 0;
			case 38: case 40: return 1;
			case 37: return 2;
			case 39: return 3;
			case 41: case 43: case 45: case 47: case 48: case 50: return 4;
			case 60: case 61: case 62: case 63: case 64: case 65: case 66: return 4; // bonga, konga, timbales
			case 42: case 44: return 5;
			case 46: return 6;
			case 49: case 52: case 55: case 57: return 7;
			case 51: case 53: case 59: return 8;
			case 54: case 69: case 70: case 82: return 9;
			case 56: case 67: case 68: case 75: case 76: case 77: return 10;
			default: return -1;
		}
	}

	// Názvy programů General MIDI (vestavěná sada, chybějící presety)
	const char* const GMProgramNames[CSnesBank::ProgramCount] = {
		"Acoustic Grand", "Bright Acoustic", "Electric Grand", "Honky-tonk", "E.Piano 1", "E.Piano 2", "Harpsichord", "Clavi",
		"Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
		"Drawbar Organ", "Perc. Organ", "Rock Organ", "Church Organ", "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
		"Nylon Guitar", "Steel Guitar", "Jazz Guitar", "Clean Guitar", "Muted Guitar", "Overdrive Guitar", "Distortion Gtr", "Gtr Harmonics",
		"Acoustic Bass", "Finger Bass", "Pick Bass", "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
		"Violin", "Viola", "Cello", "Contrabass", "Tremolo Strings", "Pizzicato Str.", "Orchestral Harp", "Timpani",
		"String Ens. 1", "String Ens. 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
		"Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
		"Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon", "Clarinet",
		"Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
		"Square Lead", "Saw Lead", "Calliope Lead", "Chiff Lead", "Charang Lead", "Voice Lead", "Fifths Lead", "Bass + Lead",
		"New Age Pad", "Warm Pad", "Polysynth Pad", "Choir Pad", "Bowed Pad", "Metallic Pad", "Halo Pad", "Sweep Pad",
		"Rain", "Soundtrack", "Crystal", "Atmosphere", "Brightness", "Goblins", "Echoes", "Sci-fi",
		"Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shanai",
		"Tinkle Bell", "Agogo", "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
		"Gtr Fret Noise", "Breath Noise", "Seashore", "Bird Tweet", "Telephone Ring", "Helicopter", "Applause", "Gunshot",
	};

	inline double Log2(double n) { return std::log(n) / std::log(2.0); }

	// Rychlost čítače (z rozsahu nFirst..nLast, krok nStep), jejíž perioda je
	// nejblíž ideální (v logaritmu)
	unsigned NearestRate(double nPeriod, unsigned nFirst, unsigned nLast, unsigned nStep)
	{
		unsigned nBest = nFirst;
		double nBestDiff = 1e30;
		for (unsigned r = nFirst; r <= nLast; r += nStep)
		{
			const double nDiff = std::fabs(std::log(RatePeriods[r] / nPeriod));
			if (nDiff < nBestDiff)
			{
				nBestDiff = nDiff;
				nBest = r;
			}
		}
		return nBest;
	}

	// Exponenciální pokles čipu (env -= env >> 8 po krocích) je ~1087 / perioda dB/s;
	// časy SoundFontu jsou pro pokles o 96 dB
	inline double DecayPeriod(double nSeconds) { return 1087.0 * nSeconds / 96.0; }

	// Obálka podle časů (s) a úrovně držení (lineárně 0-1) -> ADSR a GAIN uvolnění
	void MakeEnvelope(TSnesInstrument& Inst, double nAttack, double nDecay, double nSustain, double nRelease)
	{
		// Útok: lineárně 64 kroků; AR n má rychlost 2n+1, AR 15 je okamžitý
		unsigned nAR = 15;
		if (nAttack >= 0.003)
			nAR = (NearestRate(nAttack * DspRate / 64.0, 1, 29, 2) - 1) / 2;

		unsigned nDR = 7, nSL = 7, nSR = 0;
		if (nSustain >= 0.12)
		{
			// Pokles na úroveň držení (SL po osminách), pak drží
			nSL = static_cast<unsigned>(std::floor(nSustain * 8.0 + 0.5));
			nSL = nSL < 1 ? 0 : nSL > 8 ? 7 : nSL - 1;
			nDR = (NearestRate(DecayPeriod(nDecay), 16, 30, 2) - 16) / 2;
		}
		else if (nDecay < 30.0)
			// Doznívající zvuk: bez fáze poklesu (SL 7), celý pokles rychlostí SR
			nSR = NearestRate(DecayPeriod(nDecay), 1, 31, 1);

		Inst.nAdsr1 = static_cast<uint8_t>(0x80 | (nDR << 4) | nAR);
		Inst.nAdsr2 = static_cast<uint8_t>((nSL << 5) | nSR);

		// Uvolnění: KOFF čipu trvá 8 ms (lineárně), delší přes GAIN (exponenciální pokles)
		Inst.nReleaseGain = nRelease < 0.02 ? 0 : static_cast<uint8_t>(0xA0 | NearestRate(DecayPeriod(nRelease), 1, 31, 1));
	}

	inline double Timecents(int nValue) { return nValue <= -12000 ? 0.0 : std::pow(2.0, nValue / 1200.0); }

	// Šum (deterministický, LCG)
	struct CNoise
	{
		uint32_t nState = 0x12345678;
		double Next()
		{
			nState = nState * 1664525u + 1013904223u;
			return static_cast<int32_t>(nState) / 2147483648.0;
		}
	};

	// Vlna jedné periody z harmonických (pásmově omezená)
	void MakeWave(CSnesBank::TSource& Source, const double* pAmp, unsigned nHarmonics)
	{
		constexpr unsigned Length = 64;
		double Wave[Length], nPeak = 0.0;
		for (unsigned i = 0; i < Length; ++i)
		{
			double n = 0.0;
			for (unsigned k = 1; k <= nHarmonics; ++k)
				n += pAmp[k - 1] * std::sin(2.0 * Pi * k * i / Length);
			Wave[i] = n;
			nPeak = std::fabs(n) > nPeak ? std::fabs(n) : nPeak;
		}
		Source.Pcm.resize(Length);
		for (unsigned i = 0; i < Length; ++i)
			Source.Pcm[i] = static_cast<int16_t>(Wave[i] / nPeak * 24000.0);
		Source.nRate = DspRate;
		Source.nRootFreq = DspRate / Length;
		Source.nLoopStart = 0;
		Source.nLoopEnd = Length;
		Source.bDrum = false;
	}

	// Syntetický bicí nástroj skupiny nGroup (16 kHz, bez smyčky)
	void MakeDrum(CSnesBank::TSource& Source, unsigned nGroup)
	{
		constexpr double Rate = 16000.0;
		static const double Lengths[CSnesBank::DrumGroupCount] = {0.35, 0.25, 0.06, 0.2, 0.4, 0.08, 0.4, 1.0, 0.8, 0.15, 0.3};
		const unsigned nLength = static_cast<unsigned>(Lengths[nGroup] * Rate);
		Source.Pcm.resize(nLength);
		Source.nRate = Rate;
		Source.nRootFreq = 0.0;
		Source.nLoopStart = Source.nLoopEnd = -1;
		Source.bDrum = true;

		CNoise Noise;
		double nPhase = 0.0, nLast = 0.0;
		for (unsigned i = 0; i < nLength; ++i)
		{
			const double t = i / Rate;
			const double nWhite = Noise.Next();
			const double nHigh = nWhite - nLast; // jednoduchá horní propust
			nLast = nWhite;
			double n = 0.0;
			switch (nGroup)
			{
				case 0: // kopák: sinus s klesající výškou
					nPhase += 2.0 * Pi * (45.0 + 90.0 * std::exp(-t / 0.03)) / Rate;
					n = std::sin(nPhase) * std::exp(-t / 0.12) + 0.3 * nWhite * std::exp(-t / 0.003);
					break;
				case 1: // virbl: šum + tón
					nPhase += 2.0 * Pi * 185.0 / Rate;
					n = 0.6 * nWhite * std::exp(-t / 0.06) + 0.5 * std::sin(nPhase) * std::exp(-t / 0.04);
					break;
				case 2: // rimshot
					nPhase += 2.0 * Pi * 820.0 / Rate;
					n = std::sin(nPhase) * std::exp(-t / 0.012) + 0.4 * nWhite * std::exp(-t / 0.008);
					break;
				case 3: // tlesknutí: tři záblesky šumu
					n = nWhite * (t < 0.03 ? std::exp(-std::fmod(t, 0.01) / 0.003) : std::exp(-(t - 0.03) / 0.05));
					break;
				case 4: // tom
					nPhase += 2.0 * Pi * (110.0 + 50.0 * std::exp(-t / 0.05)) / Rate;
					n = std::sin(nPhase) * std::exp(-t / 0.15);
					break;
				case 5: n = nHigh * std::exp(-t / 0.02); break;  // hi-hat zavřený
				case 6: n = nHigh * std::exp(-t / 0.12); break;  // hi-hat otevřený
				case 7: n = nHigh * std::exp(-t / 0.35); break;  // crash
				case 8: // ride: šum + zvonek
					n = 0.4 * nHigh * std::exp(-t / 0.4) +
					    0.3 * (std::sin(2.0 * Pi * 3100.0 * t) + std::sin(2.0 * Pi * 4650.0 * t)) * std::exp(-t / 0.25);
					break;
				case 9: // tamburína
					n = nHigh * std::exp(-std::fmod(t, 0.05) / 0.012) * std::exp(-t / 0.08);
					break;
				default: // kravský zvonec
					n = ((std::sin(2.0 * Pi * 560.0 * t) > 0 ? 0.5 : -0.5) + (std::sin(2.0 * Pi * 845.0 * t) > 0 ? 0.5 : -0.5)) *
					    std::exp(-t / 0.07);
					break;
			}
			const double nValue = n * 26000.0;
			Source.Pcm[i] = static_cast<int16_t>(nValue > 32000 ? 32000 : nValue < -32000 ? -32000 : nValue);
		}
	}

	// Vestavěné vlny skupin GM (index do Waves) a obálka
	enum TWave
	{
		WaveSaw,
		WaveSquare,
		WavePulse,
		WaveTriangle,
		WaveSine,
		WaveOrgan,
		WaveBrass,
		WaveReed,
		WaveFlute,
		WaveBass,
		WaveCount
	};

	const struct
	{
		uint8_t nWave; // WaveCount = šum
		float nAttack, nDecay, nSustain, nRelease, nGain;
	} BuiltinFamilies[CSnesBank::FamilyCount] = {
		{WavePulse, 0.0f, 2.5f, 0.0f, 0.25f, 0.9f},    // piano
		{WaveSine, 0.0f, 1.2f, 0.0f, 0.4f, 0.9f},      // chromatické perkuse
		{WaveOrgan, 0.0f, 1.0f, 1.0f, 0.05f, 0.7f},    // varhany
		{WaveSaw, 0.0f, 1.8f, 0.0f, 0.2f, 0.8f},       // kytara
		{WaveBass, 0.0f, 2.0f, 0.0f, 0.1f, 1.0f},      // baskytara
		{WaveSaw, 0.08f, 1.0f, 1.0f, 0.3f, 0.7f},      // smyčce
		{WaveSaw, 0.15f, 1.0f, 1.0f, 0.4f, 0.7f},      // soubor
		{WaveBrass, 0.03f, 0.6f, 0.75f, 0.15f, 0.75f}, // žestě
		{WaveReed, 0.02f, 1.0f, 0.9f, 0.1f, 0.75f},    // plátky
		{WaveFlute, 0.04f, 1.0f, 0.9f, 0.15f, 0.9f},   // flétny
		{WaveSquare, 0.0f, 1.0f, 1.0f, 0.1f, 0.6f},    // sólo
		{WaveTriangle, 0.4f, 1.0f, 1.0f, 0.8f, 0.8f},  // plochy
		{WaveSine, 0.0f, 2.0f, 0.0f, 0.8f, 0.8f},      // efekty
		{WavePulse, 0.0f, 1.0f, 0.0f, 0.2f, 0.8f},     // etnické
		{WaveSine, 0.0f, 0.5f, 0.0f, 0.15f, 0.9f},     // perkusní
		{WaveCount, 0.05f, 1.0f, 1.0f, 0.3f, 0.6f},    // zvukové efekty: šum čipu
	};

	void MakeBuiltinWave(CSnesBank::TSource& Source, unsigned nWave)
	{
		double Amp[16] = {};
		unsigned nCount = 16;
		for (unsigned k = 1; k <= 16; ++k)
		{
			double& a = Amp[k - 1];
			switch (nWave)
			{
				case WaveSaw: a = 1.0 / k; break;
				case WaveSquare: a = (k & 1) ? 1.0 / k : 0.0; break;
				case WavePulse: a = std::sin(Pi * k * 0.25) / k; break;
				case WaveTriangle: a = (k & 1) ? ((k / 2) & 1 ? -1.0 : 1.0) / (k * k) : 0.0; break;
				case WaveSine: a = k == 1 ? 1.0 : 0.0; break;
				case WaveOrgan: a = k == 1 ? 1.0 : k == 2 ? 0.6 : k == 3 ? 0.5 : k == 4 ? 0.35 : k == 6 ? 0.25 : k == 8 ? 0.2 : 0.0; break;
				case WaveBrass: a = 1.0 / std::pow(k, 1.3); break;
				case WaveReed: a = (k & 1) ? 1.0 / k : (k == 2 ? 0.15 : 0.0); break;
				case WaveFlute: a = k == 1 ? 1.0 : k == 2 ? 0.2 : k == 3 ? 0.08 : 0.0; break;
				default: a = 1.0 / (k * k); break; // baskytara
			}
		}
		MakeWave(Source, Amp, nCount);
	}

	// Oblast presetu pro notu a velocity (nebo nejbližší podle noty)
	const TSf2Region* FindRegion(const CSf2Bank& Bank, const TSf2Preset* pPreset, unsigned nNote, unsigned nVelocity)
	{
		if (!pPreset)
			return nullptr;
		const TSf2Region* pBest = nullptr;
		int nBestScore = 1 << 30;
		for (uint32_t r = 0; r < pPreset->nRegions; ++r)
		{
			const TSf2Region& Region = Bank.GetRegion(pPreset->nFirstRegion + r);
			if (Bank.GetSample(Region.nSample).bRom)
				continue;
			const int nKeyDist = nNote < Region.nKeyLo ? Region.nKeyLo - nNote : nNote > Region.nKeyHi ? nNote - Region.nKeyHi : 0;
			const int nVelDist =
				nVelocity < Region.nVelLo ? Region.nVelLo - nVelocity : nVelocity > Region.nVelHi ? nVelocity - Region.nVelHi : 0;
			const int nScore = nKeyDist * 256 + nVelDist;
			if (nScore < nBestScore)
			{
				nBestScore = nScore;
				pBest = &Region;
			}
		}
		return pBest;
	}

	const TSf2Preset* FindProgram(const CSf2Bank& Bank, unsigned nProgram)
	{
		if (const TSf2Preset* pPreset = Bank.FindPreset(0, static_cast<uint8_t>(nProgram)))
			return pPreset;
		for (size_t i = 0; i < Bank.GetPresetCount(); ++i)
			if (Bank.GetPreset(i).nProgram == nProgram && Bank.GetPreset(i).nBank < 128)
				return &Bank.GetPreset(i);
		return nullptr;
	}

	const TSf2Preset* FindDrumKit(const CSf2Bank& Bank)
	{
		if (const TSf2Preset* pPreset = Bank.FindPreset(128, 0))
			return pPreset;
		for (size_t i = 0; i < Bank.GetPresetCount(); ++i)
			if (Bank.GetPreset(i).nBank == 128)
				return &Bank.GetPreset(i);
		return nullptr;
	}

	// Rozsah vzorku oblasti (adresy s posuny generátorů)
	struct TRange
	{
		long nStart, nEnd, nLoopStart, nLoopEnd;
		bool bLoop;
	};

	bool RegionRange(const CSf2Bank& Bank, const TSf2Region& Region, TRange& Range)
	{
		const TSf2Sample& Sample = Bank.GetSample(Region.nSample);
		const int16_t* g = Region.Gen;
		const long nWords = static_cast<long>(Bank.GetSampleWords());
		Range.nStart = static_cast<long>(Sample.nStart) + g[GenStartAddrsOffset] + 32768L * g[GenStartAddrsCoarseOffset];
		Range.nEnd = static_cast<long>(Sample.nEnd) + g[GenEndAddrsOffset] + 32768L * g[GenEndAddrsCoarseOffset];
		Range.nLoopStart =
			static_cast<long>(Sample.nLoopStart) + g[GenStartloopAddrsOffset] + 32768L * g[GenStartloopAddrsCoarseOffset];
		Range.nLoopEnd = static_cast<long>(Sample.nLoopEnd) + g[GenEndloopAddrsOffset] + 32768L * g[GenEndloopAddrsCoarseOffset];
		if (Range.nStart < 0)
			Range.nStart = 0;
		if (Range.nEnd > nWords)
			Range.nEnd = nWords;
		if (Range.nEnd - Range.nStart < 16)
			return false;
		const int nModes = g[GenSampleModes] & 3;
		Range.bLoop = (nModes == 1 || nModes == 3) && Range.nLoopStart >= Range.nStart && Range.nLoopEnd <= Range.nEnd &&
		              Range.nLoopEnd - Range.nLoopStart >= 4;
		return true;
	}

	// Nota, při které oblast hraje vzorek původní rychlostí (výškový posun 0)
	// pro klávesu nKey: (scale * (klávesa - kořen) + ladění) / 100 = 0
	double RegionRootNote(const CSf2Bank& Bank, const TSf2Region& Region, unsigned nKey, bool bKeyTracking)
	{
		const TSf2Sample& Sample = Bank.GetSample(Region.nSample);
		const int16_t* g = Region.Gen;
		const int nRoot = g[GenOverridingRootKey] >= 0 ? g[GenOverridingRootKey] : (Sample.nOriginalPitch <= 127 ? Sample.nOriginalPitch : 60);
		const double nTune = g[GenCoarseTune] * 100.0 + g[GenFineTune] + Sample.nPitchCorrection;
		if (bKeyTracking)
			return nRoot - nTune / 100.0;
		// Bicí: výška při klávese nKey (i se scaleTuning), převedená na notu
		return nKey - (g[GenScaleTuning] * (static_cast<double>(nKey) - nRoot) + nTune) / 100.0;
	}

	void RegionEnvelope(const TSf2Region& Region, TSnesInstrument& Inst)
	{
		const int16_t* g = Region.Gen;
		const double nSustain = std::pow(10.0, -(g[GenSustainVolEnv] < 0 ? 0 : g[GenSustainVolEnv]) / 200.0);
		MakeEnvelope(Inst, Timecents(g[GenAttackVolEnv]), Timecents(g[GenDecayVolEnv]), nSustain, Timecents(g[GenReleaseVolEnv]));
		// Útlum jako FluidSynth (0,4 cB na jednotku)
		const double nAttenuation = g[GenInitialAttenuation] < 0 ? 0 : g[GenInitialAttenuation];
		Inst.nGain = static_cast<float>(std::pow(10.0, -0.4 * nAttenuation / 200.0));
	}

	// Plán převodu jednoho vzorku
	struct TPlan
	{
		double nRate;
		long nLength;    // vzorky obsahu (bez zarovnání)
		long nLoopStart; // v obsahu, < 0 = bez smyčky
		long nPad;       // nuly před obsahem (smyčka na hranici bloku)
		long nTotal;     // vzorky celkem (násobek 16)
		bool bNewLoop;   // smyčka vytvořená znovu (prolnutí)
	};

	TPlan MakePlan(const CSnesBank::TSource& Source, const CSnesBank::TLimits& Limits)
	{
		TPlan Plan{};
		const long nSourceLength = static_cast<long>(Source.Pcm.size());
		double nRate = Source.nRate < Limits.nMaxRate ? Source.nRate : Limits.nMaxRate;

		if (Source.nLoopStart >= 0)
		{
			const double nLoop = static_cast<double>(Source.nLoopEnd - Source.nLoopStart);
			const double nRatio = nRate / Source.nRate;
			if (Source.nLoopStart * nRatio <= Limits.nMaxPreLoop * nRate && nLoop * nRatio <= Limits.nMaxLoop * nRate)
			{
				// Původní smyčka: délka na násobek 16, kmitočet podle ní
				long nLoop16 = static_cast<long>(std::floor(nLoop * nRatio / 16.0 + 0.5)) * 16;
				if (nLoop16 < 16)
					nLoop16 = 16;
				Plan.nRate = nLoop16 * Source.nRate / nLoop;
				Plan.nLoopStart = static_cast<long>(std::floor(Source.nLoopStart * Plan.nRate / Source.nRate + 0.5));
				Plan.nLength = Plan.nLoopStart + nLoop16;
			}
			else
			{
				// Nová smyčka: celý počet period základního tónu (asi 40 ms) na konci zkrácené části
				long nLoop16;
				const double nTarget = 0.04 < Limits.nMaxLoop ? 0.04 : Limits.nMaxLoop;
				if (Source.nRootFreq > 0.0)
				{
					const double nPeriod = nRate / Source.nRootFreq;
					double nCycles = std::floor(nTarget * nRate / nPeriod + 0.5);
					if (nCycles < 1.0)
						nCycles = 1.0;
					nLoop16 = static_cast<long>(std::floor(nCycles * nPeriod / 16.0 + 0.5)) * 16;
					if (nLoop16 < 16)
						nLoop16 = 16;
					nRate = nLoop16 * Source.nRootFreq / nCycles;
				}
				else
				{
					nLoop16 = static_cast<long>(std::floor(nTarget * nRate / 16.0 + 0.5)) * 16;
					if (nLoop16 < 16)
						nLoop16 = 16;
				}
				long nPre = static_cast<long>(Limits.nMaxPreLoop * nRate);
				if (nPre < nLoop16)
					nPre = nLoop16;
				Plan.nRate = nRate;
				Plan.nLoopStart = nPre;
				Plan.nLength = nPre + nLoop16;
				Plan.bNewLoop = true;
			}
			Plan.nPad = (16 - Plan.nLoopStart % 16) % 16;
			Plan.nTotal = Plan.nPad + Plan.nLength;
			return Plan;
		}

		// Bez smyčky: zkrátit, zarovnat a přidat tichý koncový blok
		Plan.nRate = nRate;
		long nLength = static_cast<long>(nSourceLength * nRate / Source.nRate);
		const long nMax = static_cast<long>(Limits.nMaxOneShot * nRate);
		if (nLength > nMax)
			nLength = nMax;
		if (nLength < 16)
			nLength = 16;
		Plan.nLength = nLength;
		Plan.nLoopStart = -1;
		Plan.nTotal = (nLength + 15) / 16 * 16 + 16;
		return Plan;
	}

	// Vzorek zdroje (smyčka se opakuje, mimo vzorek ticho)
	inline double SourceAt(const CSnesBank::TSource& Source, long nIndex)
	{
		if (nIndex < 0)
			return 0.0;
		const long nLength = static_cast<long>(Source.Pcm.size());
		if (Source.nLoopStart >= 0 && nIndex >= Source.nLoopEnd)
			nIndex = Source.nLoopStart + (nIndex - Source.nLoopStart) % (Source.nLoopEnd - Source.nLoopStart);
		return nIndex < nLength ? Source.Pcm[static_cast<size_t>(nIndex)] : 0.0;
	}
}

CSnesBank::CSnesBank()
	: m_pRam(new (std::nothrow) uint8_t[RamSize]),
	  m_nEchoAddress(RamSize),
	  m_nEchoDelay(0),
	  m_bNames(false),
	  m_nSources(0),
	  m_nSampleBytes(0),
	  m_nMaxRate(0),
	  m_Name{}
{
	Reset(0);
}

CSnesBank::~CSnesBank()
{
	delete[] m_pRam;
}

const char* CSnesBank::GetProgramName(unsigned nProgram) const
{
	nProgram &= 0x7F;
	return m_bNames && m_ProgramNames[nProgram][0] ? m_ProgramNames[nProgram] : GMProgramNames[nProgram];
}

void CSnesBank::Reset(unsigned nEchoDelay)
{
	if (m_pRam)
		memset(m_pRam, 0, RamSize);
	m_nEchoDelay = nEchoDelay > MaxEchoDelay ? MaxEchoDelay : nEchoDelay;
	// EDL 0 používá 4 bajty, adresa echa je po stránkách (256 B)
	m_nEchoAddress = RamSize - (m_nEchoDelay ? m_nEchoDelay * 0x800 : 0x100);
	const TSnesInstrument Empty{NoSource, 0x8F, 0xE0, 0, 0xFF, 0, false, 60.0f, 1.0f, 0.0f};
	for (unsigned i = 0; i < ProgramCount; ++i)
	{
		m_Programs[i] = Empty;
		m_Drums[i] = Empty;
		m_ProgramOffset[i] = 0.0f;
		m_DrumOffset[i] = 0.0f;
		m_ProgramNames[i][0] = '\0';
	}
	m_bNames = false;
	m_nSources = m_nSampleBytes = m_nMaxRate = 0;
	m_Name[0] = '\0';
}

size_t CSnesBank::PlanSource(const TSource& Source, const TLimits& Limits, double* pRate)
{
	const TPlan Plan = MakePlan(Source, Limits);
	if (pRate)
		*pRate = Plan.nRate;
	return static_cast<size_t>(Plan.nTotal);
}

void CSnesBank::PrepareSource(const TSource& Source, const TLimits& Limits, TPrepared& Out)
{
	const TPlan Plan = MakePlan(Source, Limits);
	Out.nRate = Plan.nRate;

	// Převzorkování oknovaným sinc (Hann), pro podvzorkování s nižší mezní frekvencí
	const double nStep = Source.nRate / Plan.nRate; // vzorky zdroje na výstupní vzorek
	const double nCutoff = (nStep > 1.0 ? 1.0 / nStep : 1.0) * 0.92;
	const int nHalf = static_cast<int>(std::ceil(8.0 / nCutoff));
	std::vector<double> Content(static_cast<size_t>(Plan.nLength));
	for (long j = 0; j < Plan.nLength; ++j)
	{
		const double x = j * nStep;
		const long nCenter = static_cast<long>(std::floor(x));
		if (nStep == 1.0 && x == nCenter)
		{
			Content[static_cast<size_t>(j)] = SourceAt(Source, nCenter);
			continue;
		}
		double nSum = 0.0, nWeights = 0.0;
		for (long i = nCenter - nHalf + 1; i <= nCenter + nHalf; ++i)
		{
			const double t = i - x;
			const double nArg = Pi * nCutoff * t;
			const double nSinc = std::fabs(nArg) < 1e-9 ? 1.0 : std::sin(nArg) / nArg;
			const double nWindow = 0.5 + 0.5 * std::cos(Pi * t / nHalf);
			const double w = nSinc * nWindow;
			nSum += w * SourceAt(Source, i);
			nWeights += w;
		}
		Content[static_cast<size_t>(j)] = nWeights != 0.0 ? nSum / nWeights : 0.0;
	}

	if (Plan.nLoopStart >= 0 && Plan.bNewLoop)
	{
		// Prolnutí konce smyčky s úsekem před jejím začátkem: po skoku navazuje
		const long nLoop = Plan.nLength - Plan.nLoopStart;
		long nFade = nLoop < Plan.nLoopStart ? nLoop : Plan.nLoopStart;
		for (long i = 0; i < nFade; ++i)
		{
			const double a = (i + 1.0) / nFade;
			double& n = Content[static_cast<size_t>(Plan.nLength - nFade + i)];
			n = n * (1.0 - a) + Content[static_cast<size_t>(Plan.nLoopStart - nFade + i)] * a;
		}
	}
	else if (Plan.nLoopStart < 0 && Plan.nLength < static_cast<long>(Source.Pcm.size() * Plan.nRate / Source.nRate))
	{
		// Zkrácený vzorek bez smyčky: dozní posledních 20 %
		const long nFade = Plan.nLength / 5 > 16 ? Plan.nLength / 5 : 16;
		for (long i = 0; i < nFade && i < Plan.nLength; ++i)
			Content[static_cast<size_t>(Plan.nLength - 1 - i)] *= static_cast<double>(i) / nFade;
	}

	Out.Pcm.assign(static_cast<size_t>(Plan.nTotal), 0);
	for (long j = 0; j < Plan.nLength; ++j)
	{
		const double n = Content[static_cast<size_t>(j)];
		Out.Pcm[static_cast<size_t>(Plan.nPad + j)] = static_cast<int16_t>(n > 32000.0 ? 32000 : n < -32000.0 ? -32000 : n);
	}
	Out.nLoopStart = Plan.nLoopStart >= 0 ? Plan.nPad + Plan.nLoopStart : -1;
}

bool CSnesBank::Layout(std::vector<TPending>& Pending)
{
	if (!m_pRam || Pending.size() > MaxSources)
		return false;

	// Limity se zmenšují, dokud se všechny vzorky nevejdou
	const unsigned nSpace = m_nEchoAddress - SampleAddress;
	TLimits Limits{DspRate, 1.0, 0.5, 1.0};
	for (unsigned nTry = 0;; ++nTry)
	{
		size_t nBytes = 0;
		for (const TPending& Entry : Pending)
			nBytes += SnesBrr::EncodedSize(PlanSource(Entry.Source, Limits));
		if (nBytes <= nSpace)
			break;
		if (nTry >= 100)
			return false;
		Limits.nMaxRate = Limits.nMaxRate * 0.94 > 4000.0 ? Limits.nMaxRate * 0.94 : 4000.0;
		Limits.nMaxPreLoop = Limits.nMaxPreLoop * 0.9 > 0.02 ? Limits.nMaxPreLoop * 0.9 : 0.02;
		Limits.nMaxOneShot = Limits.nMaxOneShot * 0.9 > 0.03 ? Limits.nMaxOneShot * 0.9 : 0.03;
		Limits.nMaxLoop = Limits.nMaxLoop * 0.9 > 0.01 ? Limits.nMaxLoop * 0.9 : 0.01;
	}

	std::vector<double> Rates(Pending.size());
	unsigned nAddress = SampleAddress;
	double nMaxRate = 0.0;
	for (size_t i = 0; i < Pending.size(); ++i)
	{
		TPrepared Prepared;
		PrepareSource(Pending[i].Source, Limits, Prepared);
		const size_t nBytes = SnesBrr::Encode(Prepared.Pcm.data(), Prepared.Pcm.size(), Prepared.nLoopStart, m_pRam + nAddress);
		const unsigned nLoop = Prepared.nLoopStart >= 0 ? nAddress + static_cast<unsigned>(Prepared.nLoopStart / 16) * 9 : nAddress;
		uint8_t* pEntry = m_pRam + DirAddress + i * 4;
		pEntry[0] = nAddress & 0xFF;
		pEntry[1] = nAddress >> 8;
		pEntry[2] = nLoop & 0xFF;
		pEntry[3] = nLoop >> 8;
		nAddress += static_cast<unsigned>(nBytes);
		Rates[i] = Prepared.nRate;
		nMaxRate = Prepared.nRate > nMaxRate ? Prepared.nRate : nMaxRate;
	}

	// Výška: nota, při které je registr výšky 0x1000 (vzorek hraje 32 kHz)
	auto Finish = [&](TSnesInstrument& Inst, float nOffset) {
		if (Inst.nSource == NoSource || Inst.nSource >= Pending.size())
		{
			Inst.nSource = NoSource;
			return;
		}
		Inst.nBaseNote = static_cast<float>(Pending[Inst.nSource].nRootNote + nOffset - 12.0 * Log2(Rates[Inst.nSource] / DspRate));
	};
	for (unsigned i = 0; i < ProgramCount; ++i)
	{
		Finish(m_Programs[i], m_ProgramOffset[i]);
		Finish(m_Drums[i], m_DrumOffset[i]);
	}

	m_nSources = static_cast<unsigned>(Pending.size());
	m_nSampleBytes = nAddress - SampleAddress;
	m_nMaxRate = static_cast<unsigned>(nMaxRate + 0.5);
	return true;
}

bool CSnesBank::BuildBuiltin(unsigned nEchoDelay)
{
	Reset(nEchoDelay);
	if (!m_pRam)
		return false;
	snprintf(m_Name, sizeof(m_Name), "Built-in");

	std::vector<TPending> Pending;
	uint8_t WaveSource[WaveCount];
	for (unsigned w = 0; w < WaveCount; ++w)
	{
		TPending Entry;
		MakeBuiltinWave(Entry.Source, w);
		Entry.nRootNote = 69.0 + 12.0 * Log2(Entry.Source.nRootFreq / 440.0);
		WaveSource[w] = static_cast<uint8_t>(Pending.size());
		Pending.push_back(std::move(Entry));
	}
	for (unsigned p = 0; p < ProgramCount; ++p)
	{
		const auto& Family = BuiltinFamilies[p / 8];
		TSnesInstrument& Inst = m_Programs[p];
		MakeEnvelope(Inst, Family.nAttack, Family.nDecay, Family.nSustain, Family.nRelease);
		Inst.nGain = Family.nGain;
		Inst.bNoise = Family.nWave == WaveCount;
		Inst.nSource = Inst.bNoise ? WaveSource[WaveSine] : WaveSource[Family.nWave];
	}

	uint8_t DrumSource[DrumGroupCount];
	for (unsigned g = 0; g < DrumGroupCount; ++g)
	{
		TPending Entry;
		MakeDrum(Entry.Source, g);
		Entry.nRootNote = DrumGroups[g].nNote;
		DrumSource[g] = static_cast<uint8_t>(Pending.size());
		Pending.push_back(std::move(Entry));
	}
	for (unsigned n = 0; n < ProgramCount; ++n)
	{
		const int nGroup = DrumGroupOf(n);
		if (nGroup < 0)
			continue;
		TSnesInstrument& Inst = m_Drums[n];
		MakeEnvelope(Inst, 0.0, 100.0, 1.0, 0.3);
		Inst.nSource = DrumSource[nGroup];
		Inst.nPlayNote = DrumGroups[nGroup].bTuned ? static_cast<uint8_t>(n < 60 ? n : n - 15) : DrumGroups[nGroup].nNote;
		Inst.nExclusive = DrumGroups[nGroup].nExclusive;
		Inst.nGain = 0.9f;
	}

	return Layout(Pending);
}

const char* CSnesBank::BuildFromSf2(const uint8_t* pData, size_t nSize, unsigned nEchoDelay)
{
	Reset(nEchoDelay);
	if (!m_pRam)
		return "out of memory";

	CSf2Bank* pSf2 = new (std::nothrow) CSf2Bank();
	if (!pSf2)
		return "out of memory";
	if (const char* pError = pSf2->Load(pData, nSize))
	{
		delete pSf2;
		return pError;
	}
	if (!pSf2->UsesRam())
	{
		delete pSf2;
		return "no samples in file";
	}
	const CSf2Bank& Sf2 = *pSf2;
	snprintf(m_Name, sizeof(m_Name), "%.*s", static_cast<int>(sizeof(m_Name) - 1), Sf2.GetName());

	// Vzorky se sdílejí podle vzorku SoundFontu a rozsahu
	struct TKey
	{
		uint16_t nSample;
		long nStart, nEnd;
	};
	std::vector<TKey> Keys;
	std::vector<TPending> Pending;
	auto AddSource = [&](const TSf2Region& Region, double nRootNote, bool bDrum, float& nOffset) -> uint8_t {
		TRange Range;
		if (!RegionRange(Sf2, Region, Range))
			return NoSource;
		const long nEnd = Range.bLoop ? Range.nLoopEnd : Range.nEnd;
		for (size_t i = 0; i < Keys.size(); ++i)
			if (Keys[i].nSample == Region.nSample && Keys[i].nStart == Range.nStart && Keys[i].nEnd == nEnd)
			{
				nOffset = static_cast<float>(nRootNote - Pending[i].nRootNote);
				return static_cast<uint8_t>(i);
			}
		if (Pending.size() >= MaxSources)
			return NoSource;

		const TSf2Sample& Sample = Sf2.GetSample(Region.nSample);
		TPending Entry;
		TSource& Source = Entry.Source;
		Source.nRate = Sample.nSampleRate >= 4000 ? Sample.nSampleRate : 44100;
		// Bez smyčky stačí začátek (vzorek se stejně zkrátí nejvýš na 1 s)
		long nCopy = nEnd - Range.nStart;
		if (!Range.bLoop && nCopy > static_cast<long>(3.0 * Source.nRate))
			nCopy = static_cast<long>(3.0 * Source.nRate);
		Source.Pcm.resize(static_cast<size_t>(nCopy));
		const uint8_t* pSmpl = Sf2.GetSampleData() + Range.nStart * 2;
		for (long i = 0; i < nCopy; ++i)
			Source.Pcm[static_cast<size_t>(i)] = static_cast<int16_t>(pSmpl[i * 2] | (pSmpl[i * 2 + 1] << 8));
		Source.nLoopStart = Range.bLoop ? Range.nLoopStart - Range.nStart : -1;
		Source.nLoopEnd = Range.bLoop ? Range.nLoopEnd - Range.nStart : -1;
		const int nRoot = Region.Gen[GenOverridingRootKey] >= 0 ? Region.Gen[GenOverridingRootKey]
		                                                         : (Sample.nOriginalPitch <= 127 ? Sample.nOriginalPitch : 60);
		Source.nRootFreq = bDrum ? 0.0 : 440.0 * std::pow(2.0, (nRoot - Sample.nPitchCorrection / 100.0 - 69.0) / 12.0);
		Source.bDrum = bDrum;
		Entry.nRootNote = nRootNote;
		nOffset = 0.0f;

		Keys.push_back({Region.nSample, Range.nStart, nEnd});
		Pending.push_back(std::move(Entry));
		return static_cast<uint8_t>(Pending.size() - 1);
	};

	// Skupiny GM: vzorek zástupce (nebo prvního programu skupiny, který v souboru je)
	uint8_t FamilySource[FamilyCount];
	double FamilyRoot[FamilyCount];
	for (unsigned f = 0; f < FamilyCount; ++f)
	{
		FamilySource[f] = NoSource;
		const TSf2Region* pRegion = FindRegion(Sf2, FindProgram(Sf2, Families[f].nProgram), Families[f].nNote, 100);
		for (unsigned p = f * 8; !pRegion && p < f * 8 + 8; ++p)
			pRegion = FindRegion(Sf2, FindProgram(Sf2, p), Families[f].nNote, 100);
		if (!pRegion)
			continue;
		float nOffset = 0.0f;
		FamilyRoot[f] = RegionRootNote(Sf2, *pRegion, Families[f].nNote, true);
		FamilySource[f] = AddSource(*pRegion, FamilyRoot[f], false, nOffset);
	}

	for (unsigned p = 0; p < ProgramCount; ++p)
	{
		// Skupina bez vzorku si půjčí vzorek nejbližší skupiny
		unsigned f = p / 8;
		for (unsigned d = 1; FamilySource[f] == NoSource && d < FamilyCount; ++d)
			f = FamilySource[(p / 8 + d) % FamilyCount] != NoSource ? (p / 8 + d) % FamilyCount : f;
		if (FamilySource[f] == NoSource)
			break;

		TSnesInstrument& Inst = m_Programs[p];
		const TSf2Preset* pPreset = FindProgram(Sf2, p);
		const TSf2Region* pRegion = FindRegion(Sf2, pPreset, Families[f].nNote, 100);
		if (!pRegion)
			pRegion = FindRegion(Sf2, FindProgram(Sf2, Families[f].nProgram), Families[f].nNote, 100);
		if (pRegion)
			RegionEnvelope(*pRegion, Inst);
		Inst.nSource = FamilySource[f];
		m_ProgramOffset[p] = static_cast<float>(FamilyRoot[f] - Pending[FamilySource[f]].nRootNote);
		if (pPreset)
			snprintf(m_ProgramNames[p], sizeof(m_ProgramNames[p]), "%.*s", static_cast<int>(sizeof(m_ProgramNames[p]) - 1), pPreset->Name);
	}
	m_bNames = true;

	// Bicí sada (bank 128); chybějící skupina dostane syntetický vzorek
	const TSf2Preset* pKit = FindDrumKit(Sf2);
	uint8_t DrumSource[DrumGroupCount];
	double DrumRoot[DrumGroupCount];
	const TSf2Region* DrumRegion[DrumGroupCount];
	for (unsigned g = 0; g < DrumGroupCount; ++g)
	{
		const unsigned nNote = DrumGroups[g].nNote;
		const TSf2Region* pRegion = FindRegion(Sf2, pKit, nNote, 100);
		if (pRegion && (pRegion->nKeyLo > nNote || pRegion->nKeyHi < nNote))
			pRegion = nullptr; // jen oblast přímo pro tuto notu
		DrumRegion[g] = pRegion;
		float nOffset = 0.0f;
		DrumSource[g] = NoSource;
		if (pRegion)
		{
			DrumRoot[g] = RegionRootNote(Sf2, *pRegion, nNote, false);
			DrumSource[g] = AddSource(*pRegion, DrumRoot[g], true, nOffset);
		}
		if (DrumSource[g] == NoSource && Pending.size() < MaxSources)
		{
			TPending Entry;
			MakeDrum(Entry.Source, g);
			Entry.nRootNote = nNote;
			DrumRoot[g] = nNote;
			DrumRegion[g] = nullptr;
			Pending.push_back(std::move(Entry));
			DrumSource[g] = static_cast<uint8_t>(Pending.size() - 1);
		}
	}
	for (unsigned n = 0; n < ProgramCount; ++n)
	{
		const int nGroup = DrumGroupOf(n);
		if (nGroup < 0 || DrumSource[nGroup] == NoSource)
			continue;
		TSnesInstrument& Inst = m_Drums[n];
		if (DrumRegion[nGroup])
		{
			RegionEnvelope(*DrumRegion[nGroup], Inst);
			Inst.nPan = DrumRegion[nGroup]->Gen[GenPan] / 1000.0f;
		}
		else
		{
			MakeEnvelope(Inst, 0.0, 100.0, 1.0, 0.3);
			Inst.nGain = 0.9f;
		}
		Inst.nSource = DrumSource[nGroup];
		Inst.nPlayNote = DrumGroups[nGroup].bTuned ? static_cast<uint8_t>(n < 60 ? n : n - 15) : DrumGroups[nGroup].nNote;
		Inst.nExclusive = DrumGroups[nGroup].nExclusive;
		m_DrumOffset[n] = static_cast<float>(DrumRoot[nGroup] - Pending[DrumSource[nGroup]].nRootNote);
	}

	delete pSf2;
	if (Pending.empty())
		return "no usable samples";
	if (!Layout(Pending))
		return "samples do not fit";
	return nullptr;
}
