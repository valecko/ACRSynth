//
// pd_test.cpp
//
// ACRSynth: host test jádra enginu Pd (CPdCore nad libpd) – bez Circle, v kontejneru
// mt32pi-build (tests/pd/build_pd_test.sh). Spouští se ve složce s kopií sdcard/, patche
// se otevírají relativní cestou "pd/<banka>" jako na Pi (FatFs, disk 0).
//
//   pd_test <out dir>
//
// - všechny demo patche (pd/synth, pd/drums) se otevřou bez chyb objektů, abstrakce
//   z banky (_subvoice, _fmvoice přes clone) i ze sdílené pd/lib (rev3~) se najdou
// - ladění: A4 (nota 69) = 440 Hz v poly_saw (detune 0) a fm_bell, pitch bend +2 půltóny
// - CC dojde do patche: CC 20 (cutoff) mění jas poly_saw
// - přepnutí patche (jako program change v CPdSynth) změní zvuk, žádný únik hlasů
// - bicí: kick a hihat znějí, hihat má víc výšek
// - AllNotesOff / CC 123: po uvolnění ticho
// - chybějící složka / soubor = chyba, text bez "#N canvas" není patch, neznámý objekt
//   se započítá do GetCreateErrors()
// - zátěž: ms CPU na 1 s zvuku (8 hlasů, minimum z 5 opakování)
// - WAV ukázky do <out dir>/pd_<patch>.wav
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/pd/pdcore.h"

namespace
{
	constexpr unsigned Rate = 48000;
	constexpr double Pi = 3.14159265358979;
	int nFailures = 0;
	CPdCore Core;

	void Check(bool bCondition, const char* pFormat, ...) __attribute__((format(printf, 2, 3)));
	void Check(bool bCondition, const char* pFormat, ...)
	{
		char Text[256];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Text, sizeof(Text), pFormat, Args);
		va_end(Args);
		printf("  [%s] %s\n", bCondition ? "OK" : "FAIL", Text);
		if (!bCondition)
			++nFailures;
	}

	void DrainLog()
	{
		char Line[128];
		while (Core.PopLog(Line, sizeof(Line)))
			printf("    pd: %s\n", Line);
	}

	uint32_t Msg(unsigned nStatus, unsigned nData1, unsigned nData2 = 0) { return nStatus | (nData1 << 8) | (nData2 << 16); }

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
		for (size_t i = nFrom * 2; i < Buffer.size(); i += 2, ++n)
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
				// Hannovo okno
				const double win = 0.5 - 0.5 * std::cos(2.0 * Pi * i / (nFrames - 1));
				const double s0 = Buffer[(nFrom + i) * 2] * win + c * s1 - s2;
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

	bool Open(const char* pFile, const char* pDir)
	{
		const bool bOk = Core.Open(pFile, pDir);
		DrainLog();
		return bOk;
	}

	// Patch: otevřít, bez chyb objektů
	bool OpenDemo(const char* pFile, const char* pDir)
	{
		const bool bOk = Open(pFile, pDir);
		Check(bOk && Core.GetCreateErrors() == 0, "%s/%s opens, %u object errors", pDir, pFile, Core.GetCreateErrors());
		return bOk;
	}

	void Demo(const char* pName, const std::string& OutDir, const std::vector<uint32_t>& Notes)
	{
		std::vector<float> Wav;
		for (unsigned nStep = 0; nStep < 8; ++nStep)
		{
			for (uint32_t n : Notes)
				Core.ShortMessage(Msg(0x90, n + (nStep % 4) * 2, 100));
			std::vector<float> Part = Render(0.4);
			for (uint32_t n : Notes)
				Core.ShortMessage(Msg(0x80, n + (nStep % 4) * 2, 0));
			Wav.insert(Wav.end(), Part.begin(), Part.end());
		}
		std::vector<float> Tail = Render(1.5);
		Wav.insert(Wav.end(), Tail.begin(), Tail.end());
		WriteWav(OutDir + "/pd_" + pName + ".wav", Wav);
	}

	// ms CPU na 1 s zvuku, minimum z 5 opakování
	double Load()
	{
		double nBest = 1e9;
		for (unsigned nRepeat = 0; nRepeat < 5; ++nRepeat)
		{
			const auto Start = std::chrono::steady_clock::now();
			Render(1.0);
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			nBest = std::min(nBest, ms);
		}
		return nBest;
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";

	printf("== init\n");
	Check(Core.Initialize(Rate), "libpd initialized");
	Core.AddSearchPath("pd/lib");
	DrainLog();

	printf("== errors\n");
	bool bOpened = Open("poly_saw.pd", "pd/missing");
	Check(!bOpened, "missing folder -> error (%s)", Core.GetError());
	bOpened = Open("nothing.pd", "pd/synth");
	Check(!bOpened, "missing file -> error (%s)", Core.GetError());
	Check(!CPdCore::IsPatchText("hello world", 11), "text without #N canvas is not a patch");
	Check(!CPdCore::IsPatchText("", 0), "empty file is not a patch");
	Check(CPdCore::IsPatchText("\xEF\xBB\xBF\n#N canvas 0 0 100 100 12;", 30), "#N canvas (BOM, newline) is a patch");
	{
		FILE* pFile = fopen("pd/bad_test.pd", "w");
		fputs("#N canvas 0 50 450 300 12;\n#X obj 10 10 no_such_object_xyz;\n#X obj 10 40 osc~ 440;\n", pFile);
		fclose(pFile);
	}
	bOpened = Open("bad_test.pd", "pd");
	Check(bOpened && Core.GetCreateErrors() == 1, "unknown object -> patch opens, %u object error(s)", Core.GetCreateErrors());
	remove("pd/bad_test.pd");

	printf("== poly_saw\n");
	if (OpenDemo("poly_saw.pd", "pd/synth"))
	{
		Core.ShortMessage(Msg(0xB0, 24, 0)); // detune 0
		Core.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> A4 = Render(1.5);
		const double f = PeakFrequency(A4, Rate / 2, 420.0, 460.0);
		Check(std::fabs(f - 440.0) < 0.3, "A4 = %.2f Hz", f);
		Check(Peak(A4) > 0.02 && Peak(A4) < 1.0, "level %.3f (peak)", Peak(A4));

		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F)); // pitch bend max = +2 půltóny
		std::vector<float> Bend = Render(1.0);
		const double fb = PeakFrequency(Bend, Rate / 4, 470.0, 510.0);
		Check(std::fabs(fb - 440.0 * std::pow(2.0, 8191.0 / 8192.0 * 2.0 / 12.0)) < 0.5, "pitch bend +2 = %.2f Hz", fb);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));

		Core.ShortMessage(Msg(0xB0, 20, 10)); // cutoff nízko
		const double nDark = Brightness(Render(1.0), Rate / 4);
		Core.ShortMessage(Msg(0xB0, 20, 120)); // cutoff vysoko
		const double nBright = Brightness(Render(1.0), Rate / 4);
		Check(nBright > nDark * 4.0, "CC 20 reaches the patch: brightness %.5f -> %.5f", nDark, nBright);

		Core.ShortMessage(Msg(0xB0, 123, 0));
		Check(Core.GetHeldNotes() == 0, "CC 123 releases held notes");
		std::vector<float> Off = Render(1.5);
		Check(Rms(Off, Rate) < 1e-4, "silence after CC 123 (rms %.6f)", Rms(Off, Rate));

		Core.ShortMessage(Msg(0xB0, 24, 20));
		for (unsigned n = 0; n < 8; ++n)
			Core.ShortMessage(Msg(0x90, 48 + n * 3, 100));
		printf("  load poly_saw 8 voices: %.1f ms CPU per 1 s\n", Load());
		Core.AllNotesOff();
		Render(1.0);
		Demo("poly_saw", OutDir, {48, 55, 60, 64});
	}

	printf("== fm_bell\n");
	if (OpenDemo("fm_bell.pd", "pd/synth"))
	{
		Core.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> A4 = Render(1.0);
		const double f = PeakFrequency(A4, Rate / 4, 420.0, 460.0);
		Check(std::fabs(f - 440.0) < 0.3, "A4 = %.2f Hz", f);
		Core.AllNotesOff();
		Check(Rms(Render(1.5), Rate) < 1e-4, "silence after AllNotesOff");
		for (unsigned n = 0; n < 8; ++n)
			Core.ShortMessage(Msg(0x90, 48 + n * 3, 100));
		printf("  load fm_bell 8 voices: %.1f ms CPU per 1 s\n", Load());
		Core.AllNotesOff();
		Render(1.0);
		Demo("fm_bell", OutDir, {60, 67, 72});
	}

	printf("== pad_reverb\n");
	if (OpenDemo("pad_reverb.pd", "pd/synth"))
	{
		Core.ShortMessage(Msg(0x90, 60, 100));
		const std::vector<float> On = Render(2.0);
		Core.ShortMessage(Msg(0x80, 60, 0));
		const std::vector<float> Tail = Render(4.0);
		Check(Rms(On, Rate) > 0.01, "pad sounds (rms %.4f)", Rms(On, Rate));
		Check(Peak(Tail) < 1.0, "no clipping in tail (peak %.3f)", Peak(Tail));
		const std::vector<float> Late = Render(8.0);
		Check(Rms(Late, Rate * 7) < 1e-3, "reverb tail decays (rms of 12th second %.6f)", Rms(Late, Rate * 7));
		for (unsigned n = 0; n < 8; ++n)
			Core.ShortMessage(Msg(0x90, 48 + n * 3, 100));
		printf("  load pad_reverb 8 voices + rev3~: %.1f ms CPU per 1 s\n", Load());
		Core.AllNotesOff();
		Render(1.0);
		Demo("pad_reverb", OutDir, {48, 55, 60, 64});
	}

	printf("== switch patch (program change)\n");
	if (OpenDemo("poly_saw.pd", "pd/synth"))
	{
		Core.ShortMessage(Msg(0x90, 60, 100));
		Render(0.5);
		Check(Core.GetHeldNotes() == 1, "1 held note before switch");
		Check(OpenDemo("fm_bell.pd", "pd/synth"), "switch to fm_bell");
		Check(Core.GetHeldNotes() == 0, "switch releases held notes");
		Check(Rms(Render(1.0)) < 1e-4, "new patch is silent without notes");
	}

	printf("== drums\n");
	if (OpenDemo("drums.pd", "pd/drums"))
	{
		Core.ShortMessage(Msg(0x99, 36, 120));
		const std::vector<float> Kick = Render(0.5);
		Core.ShortMessage(Msg(0x99, 42, 120));
		const std::vector<float> Hat = Render(0.5);
		Core.ShortMessage(Msg(0x99, 38, 120));
		const std::vector<float> Snare = Render(0.5);
		Check(Rms(Kick) > 0.01 && Rms(Hat) > 0.003 && Rms(Snare) > 0.01, "kick %.4f, hihat %.4f, snare %.4f rms", Rms(Kick),
		      Rms(Hat), Rms(Snare));
		Check(Brightness(Hat, 0) > Brightness(Kick, 0) * 20.0, "hihat brighter than kick (%.4f vs %.5f)",
		      Brightness(Hat, 0), Brightness(Kick, 0));
		Check(Peak(Kick) < 1.0 && Peak(Snare) < 1.0, "no clipping");
		std::vector<float> Wav;
		const unsigned Pattern[16] = {36, 42, 38, 42, 36, 36, 38, 46, 36, 42, 38, 42, 36, 44, 38, 46};
		for (unsigned nBar = 0; nBar < 2; ++nBar)
			for (unsigned n : Pattern)
			{
				Core.ShortMessage(Msg(0x99, n, 110));
				std::vector<float> Step = Render(0.125);
				Core.ShortMessage(Msg(0x89, n, 0));
				Wav.insert(Wav.end(), Step.begin(), Step.end());
			}
		WriteWav(OutDir + "/pd_drums.wav", Wav);
		printf("  load drums (16th notes): %.1f ms CPU per 1 s\n", Load());
	}

	DrainLog();
	Core.Close();
	printf("%s (%d failure(s))\n", nFailures ? "FAILED" : "ALL OK", nFailures);
	return nFailures ? 1 : 0;
}
