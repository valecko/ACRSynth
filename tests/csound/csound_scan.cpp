//
// csound_scan.cpp
//
// ACRSynth: hromadná zkouška kandidátů .csd přes CCsoundCore (jako engine na Pi).
// Každý soubor běží v samostatném procesu (fork, limit 20 s): načte se, 0,5 s
// bez not (zvuk = .csd hraje sám ze skóre), pak nota 60 a akord 48+64+67
// (velocity 100) po 1 s, note off a 2 s doznění. Vypíše řádek CSV a WAV ukázku.
//   csound_scan <výstupní složka> <soubor.csd>...
//
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/csound/csoundcore.h"

namespace
{
	constexpr unsigned Rate = 48000;

	void WriteWav(const std::string& Path, const std::vector<float>& Samples)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2);
		const uint32_t nHeader[] = {0x46464952, 36 + nData, 0x45564157, 0x20746d66, 16, 0x00020001, Rate, Rate * 4, 0x00100004, 0x61746164, nData};
		fwrite(nHeader, 1, sizeof(nHeader), pFile);
		for (float s : Samples)
		{
			const float c = s > 1.0f ? 1.0f : (s < -1.0f ? -1.0f : s);
			const int16_t v = static_cast<int16_t>(c * 32767.0f);
			fwrite(&v, 2, 1, pFile);
		}
		fclose(pFile);
	}

	double Rms(const std::vector<float>& S, size_t nFrom, size_t nTo)
	{
		double Sum = 0;
		for (size_t i = nFrom * 2; i < nTo * 2 && i < S.size(); ++i)
			Sum += S[i] * S[i];
		return std::sqrt(Sum / std::max<size_t>(1, (nTo - nFrom) * 2));
	}

	int Scan(const char* pOut, const char* pPath)
	{
		std::string Text;
		FILE* pFile = fopen(pPath, "rb");
		if (!pFile)
			return 2;
		char Buffer[4096];
		size_t n;
		while ((n = fread(Buffer, 1, sizeof(Buffer), pFile)) > 0)
			Text.append(Buffer, n);
		fclose(pFile);

		const char* pName = strrchr(pPath, '/') ? strrchr(pPath, '/') + 1 : pPath;
		static CCsoundCore Core;
		char Line[160];
		std::string FirstError;
		Core.Initialize(Rate);
		const bool bOk = Core.Load(Text.data(), Text.size(), pName);
		while (Core.PopLog(Line, sizeof(Line)))
			if (FirstError.empty() && (strstr(Line, "rror") || strstr(Line, "not found") || strstr(Line, "nknown")))
				FirstError = Line;
		for (char& c : FirstError)
			if (c == ',' || c == '"' || c == '\n')
				c = ' ';
		if (!bOk)
		{
			printf("%s,FAIL,%s,,,,,,,%s\n", pName, Core.GetError() ? Core.GetError() : "", FirstError.c_str());
			return 0;
		}

		// Úseky po 0,5 s: 0 ticho, 1-2 nota 60, 3-4 akord, 5-8 doznění
		std::vector<float> S;
		static float Block[Rate / 2 * 2];
		const auto Start = std::chrono::steady_clock::now();
		unsigned nMaxVoices = 0;
		for (int nPart = 0; nPart < 9; ++nPart)
		{
			if (nPart == 1)
				Core.ShortMessage(0x90 | (60 << 8) | (100 << 16));
			if (nPart == 3)
			{
				Core.ShortMessage(0x80 | (60 << 8));
				for (unsigned nNote : {48u, 64u, 67u})
					Core.ShortMessage(0x90 | (nNote << 8) | (100 << 16));
			}
			if (nPart == 5)
				for (unsigned nNote : {48u, 64u, 67u})
					Core.ShortMessage(0x80 | (nNote << 8));
			Core.Render(Block, Rate / 2);
			S.insert(S.end(), Block, Block + Rate);
			nMaxVoices = std::max(nMaxVoices, Core.GetVoices());
			while (Core.PopLog(Line, sizeof(Line)))
			{
			}
		}
		const double nMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
		float nPeak = 0;
		bool bNan = false;
		for (float s : S)
		{
			if (!std::isfinite(s))
				bNan = true;
			else
				nPeak = std::max(nPeak, std::fabs(s));
		}
		const size_t H = Rate / 2;
		// název, stav, chyba, ticho před notou, nota, akord, konec doznění, špička, CPU ms / 1 s, hlasy
		printf("%s,OK,%s,%.5f,%.5f,%.5f,%.5f,%.3f,%.1f,%u\n", pName, bNan ? "NaN" : (Core.IsFinished() ? "finished" : ""),
		       Rms(S, 0, H), Rms(S, H, 3 * H), Rms(S, 3 * H, 5 * H), Rms(S, 8 * H, 9 * H), nPeak, nMs / 4.5, nMaxVoices);
		std::string Wav = std::string(pOut) + "/" + pName;
		Wav.replace(Wav.size() - 4, 4, ".wav");
		WriteWav(Wav, S);
		return 0;
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
		return 2;
	printf("file,load,error,rms_idle,rms_note,rms_chord,rms_tail,peak,cpu_ms_per_s,voices\n");
	fflush(stdout);
	for (int i = 2; i < argc; ++i)
	{
		const pid_t nPid = fork();
		if (nPid == 0)
		{
			alarm(20);
			const rlim_t nMem = 1024ull * 1024 * 1024;
			const rlimit Limit = {nMem, nMem};
			setrlimit(RLIMIT_AS, &Limit);
			const int nResult = Scan(argv[1], argv[i]);
			fflush(stdout); // _exit() buffery nevyprázdní
			_exit(nResult);
		}
		int nStatus = 0;
		waitpid(nPid, &nStatus, 0);
		if (!WIFEXITED(nStatus))
			printf("%s,CRASH,signal %d,,,,,,,\n", strrchr(argv[i], '/') ? strrchr(argv[i], '/') + 1 : argv[i],
			       WIFSIGNALED(nStatus) ? WTERMSIG(nStatus) : 0);
		fflush(stdout);
	}
	return 0;
}
