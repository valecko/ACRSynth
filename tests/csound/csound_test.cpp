//
// csound_test.cpp
//
// ACRSynth: host test jádra enginu Csound (CCsoundCore nad statickou knihovnou Csound 7)
// – bez Circle, v kontejneru mt32pi-win (tests/csound/build_csound_test.sh). Spouští se
// ve složce s kopií sdcard/ a čte soubory .csd z csound/<banka>/ jako CCsoundSynth.
//
//   csound_test <out dir>
//
// - každý výchozí .csd se přeloží; s MIDI notami (akord, sekvence) zní, nemá NaN,
//   nepřebudí (|x| < 1), nekliká (detektor skoků ve 2. diferenci, viz Clicks)
// - ladění A4 = 440 Hz (subtractive, fm_epiano), pitch bend +2 půltóny
// - kanály: k1 (cutoff) mění jas subtractive, kanál "voices" = počet hlasů
// - CC 120 / 123 (AllNotesOff): po doznění ticho; přepnutí .csd = nová instance, ticho
// - chyby: text bez <CsoundSynthesizer>, chyba v orchestře -> Load() = false
// - zátěž: ms CPU na 1 s zvuku (8, 16 a 32 hlasů, minimum z 3 opakování) = % jádra PC
// - nástroje upravené ze sbírek (keys, physical, drone, další v synth a drums): zní,
//   bez klipů a kliků, ticho po doznění, zátěž
// - WAV ukázky do <out dir>/csound_<banka>_<preset>.wav
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "synth/csound/csoundcore.h"

namespace
{
	constexpr unsigned Rate = 48000;
	constexpr double Pi = 3.14159265358979;
	int nFailures = 0;
	CCsoundCore Core;

	void Check(bool bCondition, const char* pFormat, ...) __attribute__((format(printf, 2, 3)));
	void Check(bool bCondition, const char* pFormat, ...)
	{
		char Text[256];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Text, sizeof(Text), pFormat, Args);
		va_end(Args);
		printf("  [%s] %s\n", bCondition ? "OK" : "FAIL", Text);
		fflush(stdout);
		if (!bCondition)
			++nFailures;
	}

	void DrainLog(bool bPrint = true)
	{
		char Line[160];
		while (Core.PopLog(Line, sizeof(Line)))
			if (bPrint)
				printf("    csound: %s\n", Line);
	}

	uint32_t Msg(unsigned nStatus, unsigned nData1, unsigned nData2 = 0) { return nStatus | (nData1 << 8) | (nData2 << 16); }

	std::string ReadFile(const std::string& Path)
	{
		std::string Text;
		FILE* pFile = fopen(Path.c_str(), "rb");
		if (!pFile)
			return Text;
		char Buffer[4096];
		size_t n;
		while ((n = fread(Buffer, 1, sizeof(Buffer), pFile)) > 0)
			Text.append(Buffer, n);
		fclose(pFile);
		return Text;
	}

	bool LoadText(const std::string& Text, const char* pName, bool bPrintLog = true)
	{
		const bool bOk = Core.Load(Text.data(), Text.size(), pName);
		DrainLog(bPrintLog || !bOk || getenv("CSTEST_LOG"));
		return bOk;
	}

	bool LoadCsd(const std::string& Bank, const std::string& Preset)
	{
		const std::string Text = ReadFile("csound/" + Bank + "/" + Preset + ".csd");
		const bool bOk = !Text.empty() && CCsoundCore::IsCsdText(Text.data(), Text.size()) && LoadText(Text, Preset.c_str(), false);
		Check(bOk, "%s/%s.csd compiles (ksmps %u)%s", Bank.c_str(), Preset.c_str(), Core.GetKsmps(),
		      bOk ? "" : Core.GetError() ? Core.GetError() : "");
		return bOk;
	}

	std::vector<float> Render(double nSeconds)
	{
		std::vector<float> Buffer(static_cast<size_t>(nSeconds * Rate) * 2);
		// Nepravidelné bloky jako z ovladače zvuku
		size_t nPos = 0;
		const size_t Blocks[] = {128, 37, 256, 100};
		for (unsigned i = 0; nPos < Buffer.size() / 2; ++i)
		{
			const size_t nCount = std::min(Blocks[i % 4], Buffer.size() / 2 - nPos);
			Core.Render(&Buffer[nPos * 2], nCount);
			nPos += nCount;
		}
		return Buffer;
	}

	double Rms(const std::vector<float>& Buffer, size_t nFrom = 0)
	{
		double nSum = 0.0;
		size_t n = 0;
		for (size_t i = nFrom * 2; i < Buffer.size(); ++i, ++n)
			nSum += Buffer[i] * Buffer[i];
		return n ? std::sqrt(nSum / n) : 0.0;
	}

	float Peak(const std::vector<float>& Buffer)
	{
		float nPeak = 0.0f;
		for (float n : Buffer)
			nPeak = std::max(nPeak, std::fabs(std::isfinite(n) ? n : 1e9f));
		return nPeak;
	}

	// Kmitočet s největším výkonem v pásmu (Goertzel, krok 0,05 Hz), levý kanál
	double PeakFrequency(const std::vector<float>& Buffer, size_t nFrom, double nLow, double nHigh)
	{
		double nBest = 0.0, nBestPower = -1.0;
		const size_t nFrames = Buffer.size() / 2 - nFrom;
		for (double f = nLow; f <= nHigh; f += 0.05)
		{
			const double w = 2.0 * Pi * f / Rate, c = 2.0 * std::cos(w);
			double s1 = 0.0, s2 = 0.0;
			for (size_t i = 0; i < nFrames; ++i)
			{
				const double win = 0.5 - 0.5 * std::cos(2.0 * Pi * i / (nFrames - 1));
				const double s0 = (Buffer[(nFrom + i) * 2] + Buffer[(nFrom + i) * 2 + 1]) * win + c * s1 - s2;
				s2 = s1;
				s1 = s0;
			}
			const double nPower = s1 * s1 + s2 * s2 - c * s1 * s2;
			if (nPower > nBestPower)
			{
				nBestPower = nPower;
				nBest = f;
			}
		}
		return nBest;
	}

	// Podíl energie vysokých kmitočtů (rozdíl sousedních vzorků vůči signálu)
	double Brightness(const std::vector<float>& Buffer, size_t nFrom)
	{
		double nDiff = 0.0, nSum = 0.0;
		for (size_t i = (nFrom + 1) * 2; i < Buffer.size(); i += 2)
		{
			const double d = Buffer[i] - Buffer[i - 2];
			nDiff += d * d;
			nSum += Buffer[i] * Buffer[i];
		}
		return nSum > 0.0 ? nDiff / nSum : 0.0;
	}

	// Kliky: skok ve 2. diferenci (|x[n] - 2x[n-1] + x[n-2]|) v okně 1 ms, který je
	// mnohem větší než medián okolních oken (±40 ms, poměr > 25) a zároveň slyšitelný
	// (> 0,02). Práh 25: hrany tří pilových oscilátorů ve fázi při otevírání filtru
	// (subtractive, náběh akordu) dávají poměr až ~20, náhle utnutý sinus stovky
	// (samokontrola v main).
	// Vrací počet podezřelých oken, největší poměr a časy prvních podezřelých oken (ms).
	unsigned Clicks(const std::vector<float>& Buffer, double* pWorstRatio, std::string* pWhere = nullptr)
	{
		const size_t nFrames = Buffer.size() / 2;
		const size_t nWin = Rate / 1000;
		const size_t nWindows = nFrames / nWin;
		std::vector<float> Max(nWindows, 0.0f);
		for (unsigned ch = 0; ch < 2; ++ch)
			for (size_t i = 2; i < nWindows * nWin; ++i)
			{
				const float d2 = std::fabs(Buffer[i * 2 + ch] - 2.0f * Buffer[(i - 1) * 2 + ch] + Buffer[(i - 2) * 2 + ch]);
				Max[i / nWin] = std::max(Max[i / nWin], d2);
			}
		unsigned nClicks = 0;
		double nWorst = 0.0;
		std::vector<float> Around;
		for (size_t w = 0; w < nWindows; ++w)
		{
			Around.clear();
			for (size_t v = w >= 40 ? w - 40 : 0; v < std::min(nWindows, w + 41); ++v)
				if (v != w)
					Around.push_back(Max[v]);
			if (Around.empty())
				continue;
			std::nth_element(Around.begin(), Around.begin() + Around.size() / 2, Around.end());
			const double nMedian = std::max(Around[Around.size() / 2], 1e-4f);
			const double nRatio = Max[w] / nMedian;
			if (Max[w] > 0.02f)
				nWorst = std::max(nWorst, nRatio);
			if (Max[w] > 0.02f && nRatio > 25.0)
			{
				if (pWhere && nClicks < 8)
					*pWhere += " " + std::to_string(w);
				++nClicks;
			}
		}
		if (pWorstRatio)
			*pWorstRatio = nWorst;
		return nClicks;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		auto U32 = [&](uint32_t n) { fwrite(&n, 4, 1, pFile); };
		auto U16 = [&](uint16_t n) { fwrite(&n, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		U32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		U32(16);
		U16(1);
		U16(2);
		U32(Rate);
		U32(Rate * 4);
		U16(4);
		U16(16);
		fwrite("data", 1, 4, pFile);
		U32(nData);
		for (float n : Buffer)
		{
			const int16_t s = static_cast<int16_t>(std::max(-1.0f, std::min(1.0f, n)) * 32767.0f);
			fwrite(&s, 2, 1, pFile);
		}
		fclose(pFile);
	}

	void Append(std::vector<float>& Wav, const std::vector<float>& Part) { Wav.insert(Wav.end(), Part.begin(), Part.end()); }

	// Melodická ukázka: akordy a rychlá sekvence s různou dynamikou, pak doznění
	std::vector<float> PlayDemo()
	{
		std::vector<float> Wav;
		const unsigned Chords[4][3] = {{48, 55, 64}, {45, 52, 60}, {41, 48, 57}, {43, 50, 59}};
		for (unsigned c = 0; c < 4; ++c)
		{
			for (unsigned n : Chords[c])
				Core.ShortMessage(Msg(0x90, n, 70 + c * 15));
			Append(Wav, Render(0.6));
			for (unsigned n : Chords[c])
				Core.ShortMessage(Msg(0x80, n, 0));
		}
		const unsigned Melody[] = {72, 74, 76, 79, 76, 74, 72, 67};
		for (unsigned i = 0; i < 8; ++i)
		{
			Core.ShortMessage(Msg(0x90, Melody[i], 50 + (i * 9) % 70));
			Append(Wav, Render(0.15));
			Core.ShortMessage(Msg(0x80, Melody[i], 0));
		}
		Append(Wav, Render(2.5));
		return Wav;
	}

	std::vector<float> PlayDrums()
	{
		std::vector<float> Wav;
		const unsigned Pattern[16] = {36, 42, 38, 42, 36, 36, 38, 46, 36, 42, 38, 42, 36, 44, 39, 46};
		for (unsigned nBar = 0; nBar < 2; ++nBar)
			for (unsigned i = 0; i < 16; ++i)
			{
				Core.ShortMessage(Msg(0x99, Pattern[i], 70 + (i % 4 == 0 ? 50 : 20)));
				if (nBar == 1 && i == 0)
					Core.ShortMessage(Msg(0x99, 49, 110));
				if (nBar == 1 && i >= 12)
					Core.ShortMessage(Msg(0x99, 41 + (i - 12) * 2, 100));
				Append(Wav, Render(0.125));
				Core.ShortMessage(Msg(0x89, Pattern[i], 0));
			}
		Append(Wav, Render(2.0));
		return Wav;
	}

	// ms CPU na 1 s zvuku, minimum z 3 opakování
	double Load()
	{
		double nBest = 1e9;
		for (unsigned nRepeat = 0; nRepeat < 3; ++nRepeat)
		{
			const auto Start = std::chrono::steady_clock::now();
			Render(1.0);
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			nBest = std::min(nBest, ms);
		}
		return nBest;
	}

	void MeasureLoad(const char* pName)
	{
		const double nIdle = Load();
		printf("  load %-14s idle: %6.1f ms CPU per 1 s (%.1f %% of one core)\n", pName, nIdle, nIdle / 10.0);
		const unsigned Counts[] = {8, 16, 32};
		unsigned nHeld = 0;
		for (unsigned nCount : Counts)
		{
			for (; nHeld < nCount; ++nHeld)
				Core.ShortMessage(Msg(0x90 | (nHeld / 16), 36 + (nHeld * 5) % 48, 90));
			Render(0.05);
			const unsigned nVoices = Core.GetVoices();
			const double ms = Load();
			printf("  load %-14s %2u notes (%2u voices): %6.1f ms CPU per 1 s (%.1f %% of one core)\n", pName, nCount, nVoices,
			       ms, ms / 10.0);
		}
		Core.AllNotesOff();
		Render(3.0);
	}

	// Ukázka jednoho .csd: zní, bez klipů a kliků, WAV
	void CheckDemo(const std::string& Bank, const std::string& Preset, const std::string& OutDir, bool bDrums)
	{
		const std::vector<float> Wav = bDrums ? PlayDrums() : PlayDemo();
		WriteWav(OutDir + "/csound_" + Bank + "_" + Preset + ".wav", Wav);
		double nWorst = 0.0;
		std::string Where;
		const unsigned nClicks = Clicks(Wav, &nWorst, &Where);
		Check(Rms(Wav) > 0.01, "%s sounds (rms %.4f)", Preset.c_str(), Rms(Wav));
		Check(Peak(Wav) < 1.0f, "%s no clipping (peak %.3f)", Preset.c_str(), Peak(Wav));
		// Bicí mají ostré náběhy z principu, detektor kliků je u nich jen informativní
		if (bDrums)
			printf("  drums: %u sharp ms (attacks, not checked), worst ratio %.1f\n", nClicks, nWorst);
		else
			Check(nClicks == 0, "%s no clicks (%u suspicious ms, worst ratio %.1f)%s%s", Preset.c_str(), nClicks, nWorst,
			      nClicks ? " at ms" : "", Where.c_str());
		Check(Rms(Render(1.0)) < 1e-3, "%s silent after the tail", Preset.c_str());
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";

	printf("== click detector\n");
	{
		// Sinus 440 Hz 0,3 utnutý uprostřed periody musí detektor najít, plynulý ne
		std::vector<float> Sine(Rate * 2, 0.0f);
		for (size_t i = 0; i < Sine.size() / 2; ++i)
			Sine[i * 2] = Sine[i * 2 + 1] = i < Rate / 2 + 37 ? 0.3f * static_cast<float>(std::sin(2.0 * Pi * 440.0 * i / Rate)) : 0.0f;
		double nWorst = 0.0;
		const unsigned nCut = Clicks(Sine, &nWorst);
		Check(nCut > 0, "abrupt sine cut is a click (ratio %.1f)", nWorst);
		for (size_t i = 0; i < Sine.size() / 2; ++i)
			Sine[i * 2] = Sine[i * 2 + 1] = 0.3f * static_cast<float>(std::sin(2.0 * Pi * 440.0 * i / Rate));
		Check(Clicks(Sine, &nWorst) == 0, "steady sine has no clicks");
	}

	printf("== init\n");
	Check(Core.Initialize(Rate), "Csound initialized");

	printf("== errors\n");
	Check(!CCsoundCore::IsCsdText("hello world", 11), "text without <CsoundSynthesizer> is not a .csd");
	Check(!LoadText("<CsoundSynthesizer>\n<CsInstruments>\ninstr 1\n a1 nosuchopcode 1\nendin\n</CsInstruments>\n"
	                "<CsScore>\n</CsScore>\n</CsoundSynthesizer>\n",
	                "bad"),
	      "unknown opcode -> compile error (%s)", Core.GetError() ? Core.GetError() : "");
	Check(!Core.IsLoaded(), "no instance after a failed compile");
	{
		std::vector<float> Silence = Render(0.1);
		Check(Peak(Silence) == 0.0f, "render without instance = silence");
	}

	printf("== subtractive\n");
	if (LoadCsd("synth", "subtractive"))
	{
		Core.SetChannel("k6", 0.0f); // detune 0
		Core.SetChannel("k1", 0.5f);
		Core.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> A4 = Render(1.5);
		const double f = PeakFrequency(A4, Rate / 2, 420.0, 460.0);
		Check(std::fabs(f - 440.0) < 0.3, "A4 = %.2f Hz", f);
		Check(Core.GetVoices() == 1, "channel voices = %u (1 note)", Core.GetVoices());

		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F)); // pitch bend max = +2 půltóny
		std::vector<float> Bend = Render(1.0);
		const double fb = PeakFrequency(Bend, Rate / 4, 470.0, 510.0);
		const double fbExpected = 440.0 * std::pow(2.0, 2.0 / 12.0);
		Check(std::fabs(fb - fbExpected) < 1.5, "pitch bend +2 = %.2f Hz (%.2f)", fb, fbExpected);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));

		Core.SetChannel("k1", 0.1f); // cutoff nízko
		const double nDark = Brightness(Render(1.0), Rate / 4);
		Core.SetChannel("k1", 0.95f); // cutoff vysoko
		const double nBright = Brightness(Render(1.0), Rate / 4);
		Check(nBright > nDark * 4.0, "channel k1 reaches the .csd: brightness %.5f -> %.5f", nDark, nBright);
		Core.SetChannel("k1", 0.55f);
		Core.SetChannel("k6", 0.3f);

		Core.ShortMessage(Msg(0xB0, 123, 0));
		std::vector<float> Off = Render(2.0);
		Check(Rms(Off, Rate) < 1e-4, "silence after CC 123 (rms %.6f)", Rms(Off, Rate));
		Check(Core.GetVoices() == 0, "no voices after CC 123 (%u)", Core.GetVoices());

		// Sustain pedál drží notu po note off
		Core.ShortMessage(Msg(0xB0, 64, 127));
		Core.ShortMessage(Msg(0x90, 60, 100));
		Render(0.2);
		Core.ShortMessage(Msg(0x80, 60, 0));
		const double nHeld = Rms(Render(0.5), Rate / 4);
		Core.ShortMessage(Msg(0xB0, 64, 0));
		const double nReleased = Rms(Render(2.0), Rate);
		Check(nHeld > 0.01 && nReleased < 1e-4, "CC 64 sustains (rms %.4f held, %.6f released)", nHeld, nReleased);

		MeasureLoad("subtractive");
		CheckDemo("synth", "subtractive", OutDir, false);
	}

	printf("== fm_epiano\n");
	if (LoadCsd("synth", "fm_epiano"))
	{
		Core.SetChannel("k8", 0.0f);
		Core.SetChannel("k6", 0.0f);
		Core.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> A4 = Render(1.0);
		const double f = PeakFrequency(A4, Rate / 8, 420.0, 460.0);
		Check(std::fabs(f - 440.0) < 0.3, "A4 = %.2f Hz", f);
		Core.SetChannel("k8", 0.2f);
		Core.SetChannel("k6", 0.25f);
		Core.AllNotesOff();
		Check(Rms(Render(2.0), Rate) < 1e-4, "silence after AllNotesOff");
		MeasureLoad("fm_epiano");
		CheckDemo("synth", "fm_epiano", OutDir, false);
	}

	printf("== pluck_guitar\n");
	if (LoadCsd("synth", "pluck_guitar"))
	{
		// Ladění struny bez rezonancí těla (110 / 210 Hz posunou špičku spektra doznívajícího tónu)
		Core.SetChannel("k4", 0.0f);
		Core.ShortMessage(Msg(0x90, 57, 110));
		std::vector<float> A3 = Render(1.0);
		const double f = PeakFrequency(A3, Rate / 8, 210.0, 230.0);
		Check(std::fabs(f - 220.0) < 1.0, "A3 = %.2f Hz", f);
		Core.ShortMessage(Msg(0x80, 57, 0));
		Check(Rms(Render(2.0), Rate) < 1e-4, "string damped after note off");
		Core.SetChannel("k4", 0.5f);
		MeasureLoad("pluck_guitar");
		CheckDemo("synth", "pluck_guitar", OutDir, false);
	}

	printf("== pad_strings\n");
	if (LoadCsd("synth", "pad_strings"))
	{
		Core.ShortMessage(Msg(0x90, 60, 100));
		const std::vector<float> On = Render(2.0);
		Core.ShortMessage(Msg(0x80, 60, 0));
		const std::vector<float> Tail = Render(4.0);
		Check(Rms(On, Rate) > 0.01, "pad sounds (rms %.4f)", Rms(On, Rate));
		Check(Peak(Tail) < 1.0f, "no clipping in tail (peak %.3f)", Peak(Tail));
		const std::vector<float> Late = Render(10.0);
		Check(Rms(Late, Rate * 9) < 1e-3, "reverb tail decays (rms of 16th second %.6f)", Rms(Late, Rate * 9));
		MeasureLoad("pad_strings");
		Render(8.0);
		CheckDemo("synth", "pad_strings", OutDir, false);
	}

	printf("== drum_kit\n");
	if (LoadCsd("drums", "drum_kit"))
	{
		Core.ShortMessage(Msg(0x99, 36, 120));
		const std::vector<float> Kick = Render(0.5);
		Core.ShortMessage(Msg(0x89, 36, 0));
		Core.ShortMessage(Msg(0x99, 42, 120));
		const std::vector<float> Hat = Render(0.5);
		Core.ShortMessage(Msg(0x89, 42, 0));
		Core.ShortMessage(Msg(0x99, 38, 120));
		const std::vector<float> Snare = Render(0.5);
		Core.ShortMessage(Msg(0x89, 38, 0));
		Check(Rms(Kick) > 0.01 && Rms(Hat) > 0.002 && Rms(Snare) > 0.01, "kick %.4f, hihat %.4f, snare %.4f rms", Rms(Kick),
		      Rms(Hat), Rms(Snare));
		Check(Brightness(Hat, 0) > Brightness(Kick, 0) * 20.0, "hihat brighter than kick (%.4f vs %.5f)",
		      Brightness(Hat, 0), Brightness(Kick, 0));
		// Otevřený hihat utlumí zavřený
		Core.ShortMessage(Msg(0x99, 46, 120));
		const double nOpen = Rms(Render(0.2));
		Core.ShortMessage(Msg(0x99, 42, 120));
		Render(0.2);
		Core.ShortMessage(Msg(0x89, 42, 0));
		Core.ShortMessage(Msg(0x89, 46, 0));
		const double nAfter = Rms(Render(0.3), Rate / 10);
		Check(nOpen > 0.002 && nAfter < nOpen * 0.1, "closed hihat chokes the open one (rms %.4f -> %.5f)", nOpen, nAfter);
		Render(3.0);
		CheckDemo("drums", "drum_kit", OutDir, true);
		printf("  load drums (16th notes): ");
		const auto Start = std::chrono::steady_clock::now();
		PlayDrums();
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
		printf("%.1f ms CPU per 1 s\n", ms / 6.0);
	}

	// Nástroje upravené ze sbírek (archive/banks/csound, README_CSOUND.md): zní, bez klipů
	// a kliků (u bicích jen informativně), ticho po doznění, zátěž
	const char* const Adapted[][2] = {{"synth", "moog_2osc"},     {"synth", "wavetable_bass"}, {"keys", "fm_rhodes"},
	                                  {"physical", "bowed_string"}, {"drone", "audrey_ii"},       {"drums", "three_kicks"},
	                                  {"drums", "phisem_shakers"}};
	for (const auto& Item : Adapted)
	{
		printf("== %s/%s\n", Item[0], Item[1]);
		if (!LoadCsd(Item[0], Item[1]))
			continue;
		const bool bDrums = strcmp(Item[0], "drums") == 0;
		CheckDemo(Item[0], Item[1], OutDir, bDrums);
		if (!bDrums)
			MeasureLoad(Item[1]);
	}

	printf("== switch preset (program change)\n");
	if (LoadCsd("synth", "subtractive"))
	{
		Core.ShortMessage(Msg(0x90, 60, 100));
		Render(0.5);
		Check(Core.GetVoices() == 1, "1 voice before switch");
		const auto Start = std::chrono::steady_clock::now();
		const bool bOk = LoadCsd("synth", "pad_strings");
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
		printf("  compile pad_strings: %.1f ms\n", ms);
		Check(bOk && Core.GetVoices() == 0, "switch drops all voices");
		Check(Rms(Render(1.0)) < 1e-4, "new preset is silent without notes");
	}

	DrainLog();
	Core.Close();
	printf("%s (%d failure(s))\n", nFailures ? "FAILED" : "ALL OK", nFailures);
	return nFailures ? 1 : 0;
}
