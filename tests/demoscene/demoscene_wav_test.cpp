//
// demoscene_wav_test.cpp
//
// ACRSynth: host test jádra enginu Demoscene (CDemosceneCore) bez Circle.
//
// Pro každý syntezátor (Falcon, Slaughter, Tunefish 4) a každý preset:
//   - ne-ticho (špička > -60 dB), NaN / Inf, přebuzení (špička > 1),
//   - odhad f0 (autokorelace) noty C4 a odchylka od nejbližšího půltónu,
//   - zátěž: 1 s renderu při plné polyfonii (akord do stropu hlasů).
// Ladění: Falcon "SUB", Slaughter "Sqr Flt Bass", Tunefish "Saaaaw" na
// notách C3, C4, C5 (odchylka < 5 centů od noty nebo celé oktávy; Tunefish
// < 20 centů kvůli náhodnému "slopu" patche +-1 Hz).
// Kalibrace (--calibrate): úroveň presetů bez zisku -> demoscenegain.inc
// (zkopírovat do src/synth/demoscene/).
// Ovládání: knoby (CC 102-109), pitch bend, sustain, program change + bank select.
//
// Výstup: <out>/demoscene_<syntezátor>.wav (všechny presety za sebou),
//         <out>/demoscene_demo_<syntezátor>.wav (krátká fráze s akordy),
//         <out>/demoscene_presets.csv
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "controllermap.h"
#include "synth/demoscene/demoscenecore.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	int g_nErrors = 0;

	void Check(bool bOk, const char* pWhat)
	{
		if (!bOk)
		{
			printf("  CHYBA: %s\n", pWhat);
			++g_nErrors;
		}
	}

	struct CWav
	{
		std::vector<int16_t> Data;
		void Add(const float* p, size_t nFrames)
		{
			for (size_t i = 0; i < nFrames * 2; ++i)
			{
				float v = p[i];
				if (!std::isfinite(v)) v = 0.0f;
				v = v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v);
				Data.push_back(static_cast<int16_t>(v * 32767.0f));
			}
		}
		bool Write(const std::string& Path) const
		{
			FILE* f = fopen(Path.c_str(), "wb");
			if (!f) return false;
			const uint32_t nBytes = static_cast<uint32_t>(Data.size() * 2);
			auto W32 = [f](uint32_t v) { fwrite(&v, 4, 1, f); };
			auto W16 = [f](uint16_t v) { fwrite(&v, 2, 1, f); };
			fwrite("RIFF", 1, 4, f); W32(36 + nBytes); fwrite("WAVEfmt ", 1, 8, f);
			W32(16); W16(1); W16(2); W32(SampleRate); W32(SampleRate * 4); W16(4); W16(16);
			fwrite("data", 1, 4, f); W32(nBytes);
			fwrite(Data.data(), 2, Data.size(), f);
			fclose(f);
			return true;
		}
	};

	struct TStats
	{
		float nPeak = 0.0f;
		double nSumSq = 0.0;
		size_t nCount = 0;
		size_t nBad = 0;
		void Add(const float* p, size_t nFrames)
		{
			for (size_t i = 0; i < nFrames * 2; ++i)
			{
				if (!std::isfinite(p[i])) { ++nBad; continue; }
				nPeak = std::fmax(nPeak, std::fabs(p[i]));
				nSumSq += p[i] * p[i];
				++nCount;
			}
		}
		float Rms() const { return nCount ? static_cast<float>(std::sqrt(nSumSq / nCount)) : 0.0f; }
	};

	void Msg(CDemosceneCore& Core, uint32_t n)
	{
		const CDemosceneCore::TRequest R = Core.ShortMessage(n);
		if (R.bSelect)
			Core.Select(R.nVariant, R.nPreset);
	}
	void NoteOn(CDemosceneCore& Core, unsigned nNote, unsigned nVel = 100) { Msg(Core, 0x90 | (nNote << 8) | (nVel << 16)); }
	void NoteOff(CDemosceneCore& Core, unsigned nNote) { Msg(Core, 0x80 | (nNote << 8)); }
	void CC(CDemosceneCore& Core, unsigned nCC, unsigned nVal) { Msg(Core, 0xB0 | (nCC << 8) | (nVal << 16)); }

	std::vector<float> RenderMono(CDemosceneCore& Core, size_t nFrames, CWav* pWav = nullptr, TStats* pStats = nullptr)
	{
		std::vector<float> Buf(nFrames * 2), Mono(nFrames);
		for (size_t nDone = 0; nDone < nFrames; nDone += 128)
		{
			const size_t n = nFrames - nDone < 128 ? nFrames - nDone : 128;
			Core.Render(&Buf[nDone * 2], n);
		}
		for (size_t i = 0; i < nFrames; ++i)
			Mono[i] = 0.5f * (Buf[i * 2] + Buf[i * 2 + 1]);
		if (pWav) pWav->Add(Buf.data(), nFrames);
		if (pStats) pStats->Add(Buf.data(), nFrames);
		return Mono;
	}

	// f0 autokorelací (normalizovanou) v rozsahu 30–4000 Hz, parabolická interpolace
	float EstimateF0(const std::vector<float>& x, size_t nStart, size_t nLen)
	{
		if (nStart + nLen + 2000 > x.size()) return 0.0f;
		const unsigned nMinLag = SampleRate / 4000, nMaxLag = SampleRate / 30;
		std::vector<double> r(nMaxLag + 2, 0.0);
		double e0 = 0.0;
		for (size_t i = 0; i < nLen; ++i) e0 += x[nStart + i] * x[nStart + i];
		if (e0 < 1e-9) return 0.0f;
		for (unsigned lag = nMinLag; lag <= nMaxLag + 1; ++lag)
		{
			double s = 0.0, e1 = 0.0;
			for (size_t i = 0; i < nLen; ++i)
			{
				s += x[nStart + i] * x[nStart + i + lag];
				e1 += x[nStart + i + lag] * x[nStart + i + lag];
			}
			r[lag] = s / std::sqrt(e0 * e1 + 1e-20);
		}
		// první výrazné maximum (>= 0.9 globálního maxima) – potlačí oktávové chyby
		double nMax = 0.0;
		for (unsigned lag = nMinLag + 1; lag <= nMaxLag; ++lag) nMax = std::fmax(nMax, r[lag]);
		if (nMax < 0.5) return 0.0f;
		for (unsigned lag = nMinLag + 1; lag <= nMaxLag; ++lag)
		{
			if (r[lag] >= 0.9 * nMax && r[lag] >= r[lag - 1] && r[lag] >= r[lag + 1])
			{
				const double a = r[lag - 1], b = r[lag], c = r[lag + 1];
				const double d = (a - c) / (2.0 * (a - 2.0 * b + c) + 1e-20);
				return static_cast<float>(SampleRate / (lag + d));
			}
		}
		return 0.0f;
	}

	float Cents(float f, float fRef) { return 1200.0f * std::log2(f / fRef); }
	float NoteFreq(unsigned n) { return 440.0f * std::pow(2.0f, (static_cast<int>(n) - 69) / 12.0f); }

	unsigned FindPreset(unsigned nVariant, const char* pName)
	{
		for (unsigned p = 0; p < CDemosceneCore::GetPresetCount(nVariant); ++p)
			if (!strcmp(CDemosceneCore::GetPresetName(nVariant, p), pName))
				return p;
		printf("  CHYBA: preset %s nenalezen\n", pName);
		++g_nErrors;
		return 0;
	}

	// Ladění: noty C3, C4, C5 musí sedět na < 5 centů (patch může znít o oktávy výš / níž)
	// nTolerance: Tunefish přidává k frekvenci náhodný "slop" patche (Saaaaw: +-1 Hz)
	void TestTuning(CDemosceneCore& Core, unsigned nVariant, const char* pLabel, float nTolerance = 5.0f)
	{
		Core.Select(nVariant, FindPreset(nVariant, pLabel));
		for (unsigned nNote : {48u, 60u, 72u})
		{
			Core.AllSoundOff();
			RenderMono(Core, SampleRate / 10);
			NoteOn(Core, nNote, 110);
			std::vector<float> x = RenderMono(Core, SampleRate);
			NoteOff(Core, nNote);
			const float f = EstimateF0(x, SampleRate / 2, 4096);
			float c = f > 0 ? Cents(f, NoteFreq(nNote)) : 9999.0f;
			if (f > 0)
				c -= 1200.0f * std::round(c / 1200.0f);
			printf("  ladeni %-10s nota %2u: %8.2f Hz (ocekavano %8.2f) %+6.1f c\n", pLabel, nNote, f, NoteFreq(nNote), c);
			Check(std::fabs(c) < nTolerance, "ladeni mimo toleranci");
		}
		RenderMono(Core, SampleRate / 2);
	}
}

int main(int argc, char** argv)
{
	const std::string Out = argc > 1 ? argv[1] : ".";
	const bool bCalibrate = argc > 2 && !strcmp(argv[2], "--calibrate");
	if (bCalibrate)
		CDemosceneCore::EnablePresetGain(false);
	CDemosceneCore Core(SampleRate);
	Check(Core.IsReady(), "jadro neni pripraveno");
	if (!Core.IsReady())
		return 1;

	printf("Demoscene: %u varianty\n", static_cast<unsigned>(CDemosceneCore::VariantCount));
	for (unsigned v = 0; v < CDemosceneCore::VariantCount; ++v)
		printf("  %-10s %3u presetu\n", CDemosceneCore::GetVariantName(v), CDemosceneCore::GetPresetCount(v));

	// --- Ladění -------------------------------------------------------------
	TestTuning(Core, CDemosceneCore::Falcon, "SUB");
	TestTuning(Core, CDemosceneCore::Slaughter, "Sqr Flt Bass");
	TestTuning(Core, CDemosceneCore::Tunefish, "Saaaaw", 20.0f);

	// Profil knobů v controllermap.cpp musí mít stejné CC a názvy jako jádro
	for (unsigned v = 0; v < CDemosceneCore::VariantCount; ++v)
	{
		const CControllerMap::TProfile* pProfile = CControllerMap::GetProfile(TSynth::Demoscene, static_cast<int>(v));
		Check(pProfile && pProfile->nVariant == static_cast<int>(v), "chybi profil knobu v controllermap.cpp");
		for (unsigned k = 0; pProfile && k < CDemosceneCore::KnobCount; ++k)
			Check(pProfile->Knobs[k].nCC == CDemosceneCore::FirstKnobCC + k && pProfile->Knobs[k].pName &&
			          !strcmp(pProfile->Knobs[k].pName, CDemosceneCore::GetKnobName(v, k)),
			      "knob v controllermap.cpp se lisi od jadra");
	}

	// Tabulka zisků musí odpovídat presetům (jinak kalibrovat znovu)
	for (unsigned v = 0; v < CDemosceneCore::VariantCount && !bCalibrate; ++v)
		Check(CDemosceneCore::GetPresetGainCount(v) == CDemosceneCore::GetPresetCount(v),
		      "demoscenegain.inc neodpovida presetum (spustit --calibrate)");
	std::vector<float> Gains[CDemosceneCore::VariantCount];

	FILE* pCsv = fopen((Out + "/demoscene_presets.csv").c_str(), "w");
	if (pCsv)
		fprintf(pCsv, "variant;preset;name;peak;rms;f0_c4_hz;cents_to_semitone;cpu_full_poly_percent;voices\n");

	double nWorstCpu[CDemosceneCore::VariantCount] = {};
	double nSumCpu[CDemosceneCore::VariantCount] = {};
	float nMaxPeak[CDemosceneCore::VariantCount] = {};
	double nSumRms[CDemosceneCore::VariantCount] = {};
	unsigned nTuned[CDemosceneCore::VariantCount] = {}, nPitched[CDemosceneCore::VariantCount] = {};

	for (unsigned v = 0; v < CDemosceneCore::VariantCount; ++v)
	{
		CWav Wav;
		const unsigned nPresets = CDemosceneCore::GetPresetCount(v);
		printf("\n== %s ==\n", CDemosceneCore::GetVariantName(v));
		for (unsigned p = 0; p < nPresets; ++p)
		{
			Check(Core.Select(v, p), "Select");
			TStats Stats;
			// Nota C4 0,8 s + doznění 0,6 s
			NoteOn(Core, 60, 100);
			std::vector<float> x = RenderMono(Core, SampleRate * 8 / 10, &Wav, &Stats);
			NoteOff(Core, 60);
			RenderMono(Core, SampleRate * 6 / 10, &Wav, &Stats);

			const float f0 = EstimateF0(x, SampleRate / 4, 4096);
			float nCents = 0.0f;
			if (f0 > 0.0f)
			{
				const float nSemis = 12.0f * std::log2(f0 / NoteFreq(60));
				nCents = 100.0f * (nSemis - std::round(nSemis));
				++nPitched[v];
				if (std::fabs(nCents) < 10.0f)
					++nTuned[v];
			}

			// Zátěž: akord do stropu hlasů, 1 s
			Core.AllSoundOff();
			RenderMono(Core, 4800);
			const unsigned nLimit = Core.GetVoiceLimit(v);
			for (unsigned i = 0; i < nLimit; ++i)
				NoteOn(Core, 36 + (i * 7) % 60, 100);
			const auto t0 = std::chrono::steady_clock::now();
			TStats Load;
			RenderMono(Core, SampleRate, nullptr, &Load);
			const double nSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			const unsigned nVoices = Core.GetActiveVoices();
			Core.AllSoundOff();
			RenderMono(Core, 4800);

			const double nCpu = nSec * 100.0;
			nWorstCpu[v] = std::fmax(nWorstCpu[v], nCpu);
			nSumCpu[v] += nCpu;
			nMaxPeak[v] = std::fmax(nMaxPeak[v], Stats.nPeak);
			nSumRms[v] += Stats.Rms();

			printf("  %3u %-22s peak %6.3f rms %6.4f f0 %8.2f (%+5.1f c) cpu %5.2f %% (%u hl.)%s%s\n", p,
			       CDemosceneCore::GetPresetName(v, p), Stats.nPeak, Stats.Rms(), f0, nCents, nCpu, nVoices,
			       Stats.nBad || Load.nBad ? " NaN!" : "", Stats.nPeak > 1.0f ? " >1" : "");
			if (pCsv)
				fprintf(pCsv, "%s;%u;%s;%.4f;%.5f;%.2f;%.1f;%.3f;%u\n", CDemosceneCore::GetVariantName(v), p,
				        CDemosceneCore::GetPresetName(v, p), Stats.nPeak, Stats.Rms(), f0, nCents, nCpu, nVoices);

			Check(Stats.nPeak > 0.0001f, "preset je ticho (spicka < -80 dB)");
			Check(Stats.nBad == 0 && Load.nBad == 0, "NaN / Inf na vystupu");
			if (!bCalibrate)
				Check(Stats.nPeak <= 1.0f, "spicka noty C4 > 0 dBFS (kalibrace zisku)");

			// Kalibrace: RMS -20 dBFS nebo špička -6 dBFS (co je níž), zisk 1/64 .. 16
			float nGain = 1.0f;
			if (Stats.nPeak > 0.0f)
				nGain = std::fmin(0.1f / std::fmax(Stats.Rms(), 1e-6f), 0.5f / Stats.nPeak);
			Gains[v].push_back(std::fmax(1.0f / 64.0f, std::fmin(16.0f, nGain)));
		}
		Wav.Write(Out + "/demoscene_" + CDemosceneCore::GetVariantName(v) + ".wav");
	}
	if (pCsv)
		fclose(pCsv);

	if (bCalibrate)
	{
		FILE* f = fopen((Out + "/demoscenegain.inc").c_str(), "w");
		if (f)
		{
			fprintf(f, "// Generated by tests/demoscene/demoscene_wav_test --calibrate - do not edit.\n");
			fprintf(f, "// Gain per preset: RMS of note C4 (0.8 s + 0.6 s release) to -20 dBFS,\n");
			fprintf(f, "// peak at most -6 dBFS, limited to 1/64 .. 16.\n");
			static const char* const Names[] = {"FalconGain", "SlaughterGain", "TunefishGain"};
			for (unsigned v = 0; v < CDemosceneCore::VariantCount; ++v)
			{
				fprintf(f, "static const float %s[] = {", Names[v]);
				for (size_t i = 0; i < Gains[v].size(); ++i)
					fprintf(f, "%s%s%.4ff", i ? ", " : "", i && i % 8 == 0 ? "\n\t" : "", Gains[v][i]);
				fprintf(f, "};\n");
			}
			fclose(f);
			printf("\nKalibrace zapsana: %s/demoscenegain.inc\n", Out.c_str());
		}
		return g_nErrors ? 1 : 0;
	}

	printf("\nSouhrn (zatez = 1 s renderu na jednom jadre PC, plna polyfonie):\n");
	for (unsigned v = 0; v < CDemosceneCore::VariantCount; ++v)
	{
		const unsigned n = CDemosceneCore::GetPresetCount(v);
		printf("  %-10s strop %2u hl., zatez prumer %5.2f %% max %5.2f %%, max spicka %.3f, prumer RMS %.4f, laden %u/%u\n",
		       CDemosceneCore::GetVariantName(v), Core.GetVoiceLimit(v), nSumCpu[v] / n, nWorstCpu[v], nMaxPeak[v],
		       nSumRms[v] / n, nTuned[v], nPitched[v]);
	}

	// --- Ovládání -----------------------------------------------------------
	printf("\nOvladani:\n");
	{
		// Bank select + program change
		CC(Core, 0, 1);
		Msg(Core, 0xC0 | (3 << 8));
		Check(Core.GetVariant() == CDemosceneCore::Slaughter && Core.GetPreset() == 3, "bank select + program change");
		CC(Core, 0, 2);
		Msg(Core, 0xC0 | (5 << 8));
		Check(Core.GetVariant() == CDemosceneCore::Tunefish && Core.GetPreset() == 5, "program change Tunefish");
		printf("  program change: %s / %s\n", CDemosceneCore::GetVariantName(Core.GetVariant()),
		       CDemosceneCore::GetPresetName(Core.GetVariant(), Core.GetPreset()));

		// Pitch bend (+2 půltóny) na Slaughteru a Tunefishi: f0 se zvýší
		for (unsigned v : {static_cast<unsigned>(CDemosceneCore::Slaughter), static_cast<unsigned>(CDemosceneCore::Tunefish)})
		{
			Core.Select(v, 0);
			unsigned nPreset = 0;
			// první laděný preset
			for (unsigned p = 0; p < CDemosceneCore::GetPresetCount(v); ++p)
			{
				Core.Select(v, p);
				NoteOn(Core, 60);
				std::vector<float> x = RenderMono(Core, SampleRate / 2);
				NoteOff(Core, 60);
				Core.AllSoundOff();
				RenderMono(Core, 4800);
				if (EstimateF0(x, SampleRate / 5, 4096) > 0.0f) { nPreset = p; break; }
			}
			Core.Select(v, nPreset);
			NoteOn(Core, 60);
			std::vector<float> a = RenderMono(Core, SampleRate / 2);
			Msg(Core, 0xE0 | (0x7F << 8) | (0x7F << 16));	// max nahoru
			std::vector<float> b = RenderMono(Core, SampleRate / 2);
			Msg(Core, 0xE0 | (0x00 << 8) | (0x40 << 16));	// střed
			NoteOff(Core, 60);
			Core.AllSoundOff();
			RenderMono(Core, 4800);
			const float fa = EstimateF0(a, SampleRate / 5, 4096), fb = EstimateF0(b, SampleRate / 5, 4096);
			printf("  pitch bend %-10s (%s): %.2f -> %.2f Hz (%+.0f c)\n", CDemosceneCore::GetVariantName(v),
			       CDemosceneCore::GetPresetName(v, nPreset), fa, fb, fa > 0 && fb > 0 ? Cents(fb, fa) : 0.0f);
			Check(fa > 0 && fb > 0 && Cents(fb, fa) > 50.0f, "pitch bend nezvysil ton");
		}

		// Knob (Slaughter cutoff) mění spektrum: RMS derivace (jas) klesne
		Core.Select(CDemosceneCore::Slaughter, FindPreset(CDemosceneCore::Slaughter, "Sqr Flt Bass"));
		auto Brightness = [&](unsigned nCutoff)
		{
			CC(Core, 104, 64);	// K3 filter env = 0
			CC(Core, 102, nCutoff);
			NoteOn(Core, 48);
			std::vector<float> x = RenderMono(Core, SampleRate / 2);
			NoteOff(Core, 48);
			Core.AllSoundOff();
			RenderMono(Core, 9600);
			double d = 0.0, e = 0.0;
			for (size_t i = SampleRate / 5 + 1; i < x.size(); ++i)
			{
				d += (x[i] - x[i - 1]) * (x[i] - x[i - 1]);
				e += x[i] * x[i];
			}
			return e > 0 ? std::sqrt(d / e) : 0.0;
		};
		const double nBright = Brightness(127), nDark = Brightness(10);
		printf("  knob K1 Slaughter cutoff: jas 127 = %.4f, 10 = %.4f\n", nBright, nDark);
		Check(nDark < nBright * 0.7, "knob cutoff nema vliv");

		// Sustain: nota drží po note off, po uvolnění pedálu doznívá
		Core.Select(CDemosceneCore::Tunefish, 0);
		CC(Core, 64, 127);
		NoteOn(Core, 60);
		RenderMono(Core, SampleRate / 4);
		NoteOff(Core, 60);
		TStats Held;
		RenderMono(Core, SampleRate / 2, nullptr, &Held);
		CC(Core, 64, 0);
		RenderMono(Core, SampleRate * 3);
		TStats After;
		RenderMono(Core, SampleRate / 4, nullptr, &After);
		printf("  sustain: drzeno rms %.4f, po uvolneni %.5f\n", Held.Rms(), After.Rms());
		Check(Held.Rms() > 0.005f && After.Rms() < Held.Rms() * 0.1f, "sustain");
	}

	// --- Ukázkové fráze (poslech) ------------------------------------------
	for (unsigned v = 0; v < CDemosceneCore::VariantCount; ++v)
	{
		CWav Wav;
		const unsigned nPresets = CDemosceneCore::GetPresetCount(v);
		for (unsigned k = 0; k < 6; ++k)
		{
			const unsigned p = (k * nPresets) / 6;
			Core.Select(v, p);
			static const unsigned Chord[3][3] = {{57, 60, 64}, {53, 57, 60}, {55, 59, 62}};
			for (unsigned c = 0; c < 3; ++c)
			{
				for (unsigned n : Chord[c]) NoteOn(Core, n, 100);
				RenderMono(Core, SampleRate * 4 / 10, &Wav);
				for (unsigned n : Chord[c]) NoteOff(Core, n);
				RenderMono(Core, SampleRate / 10, &Wav);
			}
			RenderMono(Core, SampleRate / 2, &Wav);
			Core.AllSoundOff();
		}
		Wav.Write(Out + "/demoscene_demo_" + CDemosceneCore::GetVariantName(v) + ".wav");
	}

	printf("\n%s (%d chyb)\n", g_nErrors ? "CHYBA" : "OK", g_nErrors);
	return g_nErrors ? 1 : 0;
}
