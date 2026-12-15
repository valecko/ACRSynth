//
// ensoniq_test.cpp
//
// ACRSynth: host test jádra enginu Ensoniq (CEnsoniqCore: Musashi 68000 + ES5505
// OTIS + ES5510 ESP + MC68681 z MAME) – bez Circle, v kontejneru mt32pi-build
// (tests/ensoniq/build_ensoniq_test.sh).
//
//   ensoniq_test <out dir> [<model>=<rom dir> ...]     model: vfx, vfxsd, sd1, sd132
//
// Kontroly:
// - bez ROM: Start() odmítne chybějící ROM (obal pak hlásí chybu, engine zůstane v menu)
// - s ROM: CRC32 souborů (výpis), náběh firmwaru do příjmu MIDI, text VFD
// - nota A4 (69) z MIDI: úroveň (špička, RMS), základní kmitočet (Goertzel 50–2000 Hz),
//   WAV <out>/ensoniq_<model>.wav
// - zátěž: doba emulace / reálný čas s efekty ESP a bez nich
// Návratový kód: 0 = vše prošlo, 1 = chyba, 2 = bez ROM (prošly jen kontroly bez ROM)
//

#include "synth/ensoniq/ensoniqcore.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>
#include <vector>

static const unsigned SampleRate = 48000;
static int s_nFailures = 0;

static void Check(bool bOk, const char* pWhat)
{
	printf("%s: %s\n", bOk ? "OK  " : "FAIL", pWhat);
	if (!bOk)
		++s_nFailures;
}

static double Now()
{
	timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec * 1e-9;
}

static bool LoadFile(const std::string& Path, std::vector<uint8_t>& Data)
{
	FILE* f = fopen(Path.c_str(), "rb");
	if (!f)
		return false;
	fseek(f, 0, SEEK_END);
	const long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	Data.resize(n > 0 ? static_cast<size_t>(n) : 0);
	const bool bOk = n > 0 && fread(Data.data(), 1, Data.size(), f) == Data.size();
	fclose(f);
	return bOk;
}

static void WriteWav(const std::string& Path, const std::vector<float>& Samples)
{
	FILE* f = fopen(Path.c_str(), "wb");
	if (!f)
		return;
	const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2);
	auto W32 = [f](uint32_t v) { fwrite(&v, 4, 1, f); };
	auto W16 = [f](uint16_t v) { fwrite(&v, 2, 1, f); };
	fwrite("RIFF", 1, 4, f); W32(36 + nData); fwrite("WAVEfmt ", 1, 8, f);
	W32(16); W16(1); W16(2); W32(SampleRate); W32(SampleRate * 4); W16(4); W16(16);
	fwrite("data", 1, 4, f); W32(nData);
	for (float s : Samples)
	{
		float v = s * 32767.0f;
		v = v > 32767.0f ? 32767.0f : (v < -32768.0f ? -32768.0f : v);
		W16(static_cast<uint16_t>(static_cast<int16_t>(lrintf(v))));
	}
	fclose(f);
}

static double Goertzel(const float* p, size_t n, double nFreq)
{
	const double w = 2.0 * M_PI * nFreq / SampleRate, c = 2.0 * cos(w);
	double s1 = 0, s2 = 0;
	for (size_t i = 0; i < n; ++i)
	{
		const double s = p[i] + c * s1 - s2;
		s2 = s1;
		s1 = s;
	}
	return s1 * s1 + s2 * s2 - c * s1 * s2;
}

// Nejsilnější kmitočet (krok 1 Hz, pak zpřesnění 0,1 Hz)
static double Strongest(const std::vector<float>& Mono)
{
	double nBest = 0, nBestF = 0;
	for (double f = 50; f <= 2000; f += 1.0)
	{
		const double e = Goertzel(Mono.data(), Mono.size(), f);
		if (e > nBest) { nBest = e; nBestF = f; }
	}
	const double f0 = nBestF;
	for (double f = f0 - 1.0; f <= f0 + 1.0; f += 0.1)
	{
		const double e = Goertzel(Mono.data(), Mono.size(), f);
		if (e > nBest) { nBest = e; nBestF = f; }
	}
	return nBestF;
}

static void Render(CEnsoniqCore& Core, double nSeconds, std::vector<float>& Out, double& nWall)
{
	const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
	const size_t nOld = Out.size();
	Out.resize(nOld + 2 * nFrames);
	const double t0 = Now();
	for (size_t f = 0; f < nFrames; f += 256)
	{
		const size_t n = nFrames - f < 256 ? nFrames - f : 256;
		Core.Render(&Out[nOld + 2 * f], n);
	}
	nWall += Now() - t0;
}

static void Levels(const std::vector<float>& S, size_t nFrom, size_t nTo, float& nPeak, double& nRMS)
{
	nPeak = 0;
	double nSum = 0;
	for (size_t i = nFrom; i < nTo; ++i)
	{
		nPeak = fabsf(S[i]) > nPeak ? fabsf(S[i]) : nPeak;
		nSum += S[i] * S[i];
	}
	nRMS = nTo > nFrom ? sqrt(nSum / (nTo - nFrom)) : 0;
}

static void PrintDisplay(const CEnsoniqCore& Core)
{
	printf("     VFD |%s|\n         |%s|\n", Core.GetDisplayRow(0), Core.GetDisplayRow(1));
	for (unsigned r = 0; r < 2; ++r)
	{
		char Line[CEnsoniqCore::DisplayCols + 1];
		for (unsigned c = 0; c < CEnsoniqCore::DisplayCols; ++c)
			Line[c] = "._U?B?b?"[Core.GetDisplayAttr(r, c) & 7];
		Line[CEnsoniqCore::DisplayCols] = '\0';
		printf("    attr |%s|\n", Line);
	}
}

static bool TestModel(CEnsoniqCore::TModel Model, const std::string& Dir, const std::string& OutDir)
{
	const char* pName = CEnsoniqCore::GetModelName(Model);
	printf("\n=== %s (%s)\n", pName, Dir.c_str());
	const CEnsoniqCore::TRomNames& N = CEnsoniqCore::GetRomNames(Model);

	std::vector<uint8_t> OSH, OSL, W0, W1, Nib, W2A, W2B;
	bool bOS = false;
	for (int v = 0; v < 2 && !bOS; ++v)
		if (N.pOSHigh[v] && LoadFile(Dir + "/" + N.pOSHigh[v], OSH) && LoadFile(Dir + "/" + N.pOSLow[v], OSL))
		{
			bOS = true;
			printf("     OS %s %08x / %s %08x\n", N.pOSHigh[v], CEnsoniqCore::CRC32(OSH.data(), OSH.size()),
			       N.pOSLow[v], CEnsoniqCore::CRC32(OSL.data(), OSL.size()));
		}
	bool bWave = LoadFile(Dir + "/" + N.pWave0, W0) && LoadFile(Dir + "/" + N.pWave1, W1) && LoadFile(Dir + "/" + N.pNibbles, Nib);
	bWave = bWave && W0.size() == CEnsoniqCore::WaveSize && W1.size() == CEnsoniqCore::WaveSize && Nib.size() == CEnsoniqCore::WaveSize;
	if (bWave && N.pWave2A)
		bWave = LoadFile(Dir + "/" + N.pWave2A, W2A) && LoadFile(Dir + "/" + N.pWave2B, W2B) &&
		        W2A.size() == CEnsoniqCore::Wave2Size && W2B.size() == CEnsoniqCore::Wave2Size;
	if (!bOS || !bWave)
	{
		printf("     ROM missing, skipped\n");
		return false;
	}
	printf("     wave %08x %08x %08x", CEnsoniqCore::CRC32(W0.data(), W0.size()), CEnsoniqCore::CRC32(W1.data(), W1.size()),
	       CEnsoniqCore::CRC32(Nib.data(), Nib.size()));
	if (N.pWave2A)
		printf(" %08x %08x", CEnsoniqCore::CRC32(W2A.data(), W2A.size()), CEnsoniqCore::CRC32(W2B.data(), W2B.size()));
	printf("\n");

	CEnsoniqCore::TRoms R;
	R.pOSHigh = OSH.data(); R.nOSHighSize = OSH.size();
	R.pOSLow = OSL.data(); R.nOSLowSize = OSL.size();
	R.pWave0 = W0.data(); R.pWave1 = W1.data(); R.pNibbles = Nib.data();
	if (N.pWave2A) { R.pWave2A = W2A.data(); R.pWave2B = W2B.data(); }

	CEnsoniqCore Core(SampleRate);
	const double t0 = Now();
	const bool bStarted = Core.Start(Model, R);
	printf("     boot %u ms emulated, %.2f s wall, PC %06x, unmapped %u (last %06x)\n", Core.GetBootMillis(), Now() - t0,
	       Core.GetPC(), Core.GetUnmappedAccesses(), Core.GetLastUnmappedAddress());
	Check(bStarted, (std::string(pName) + ": firmware boots to MIDI receive").c_str());
	if (!bStarted)
		return true;
	PrintDisplay(Core);
	printf("     voices %u, native rate %.2f Hz, ESP program %u instr\n", Core.GetVoices(), Core.GetNativeRate(),
	       Core.GetESPProgramLength());

	std::vector<float> S;
	double nWall = 0;
	Render(Core, 2.0, S, nWall); // dojezd náběhu
	PrintDisplay(Core);

	// Program change 5 (šestý program banky INT0): VFD ukáže jeho jméno
	Core.ShortMessage(0x05C0);
	std::vector<float> Tmp;
	double nTmp = 0;
	Render(Core, 1.0, Tmp, nTmp);
	printf("     after program change 5:\n");
	PrintDisplay(Core);
	char Sel[CEnsoniqCore::NameLength + 1] = "";
	Core.GetSelectedName(Sel);
	printf("     selected '%s', presets:", Sel);
	for (unsigned i = 0; i < CEnsoniqCore::PresetCount; ++i)
		printf("%s%s", i % 6 ? " | " : "\n       ", Core.GetPresetName(i));
	printf("\n");
	Check(strcmp(Sel, Core.GetPresetName(5)) == 0 && Sel[0], (std::string(pName) + ": program change 5 selects preset 5").c_str());
	bool bNames = true;
	for (unsigned i = 0; i < CEnsoniqCore::PresetCount; ++i)
		bNames = bNames && Core.GetPresetName(i)[0];
	Check(bNames, (std::string(pName) + ": all 60 preset names read").c_str());

	// Ladění bez ESP (chorus / detune efektu by posunul nejsilnější složku)
	Core.SetEffects(false);
	const size_t nSilenceEnd = S.size();
	Core.ShortMessage(0x644590); // nota A4, síla 100
	Render(Core, 2.0, S, nWall);
	const size_t nNoteEnd = S.size();
	const unsigned nVoices = Core.GetActiveVoices();
	Core.ShortMessage(0x004580);
	Render(Core, 1.5, S, nWall);
	Core.SetEffects(true);
	const double nSeconds = S.size() / 2.0 / SampleRate;

	float nPeakSilence, nPeakNote;
	double nRMSSilence, nRMSNote;
	Levels(S, nSilenceEnd - SampleRate, nSilenceEnd, nPeakSilence, nRMSSilence);
	Levels(S, nSilenceEnd + SampleRate / 2, nNoteEnd, nPeakNote, nRMSNote);
	std::vector<float> Mono;
	for (size_t i = nSilenceEnd + SampleRate / 2; i + 1 < nNoteEnd; i += 2)
		Mono.push_back(0.5f * (S[i] + S[i + 1]));
	const double nFreq = Strongest(Mono);
	printf("     ESP off: silence peak %.5f, note peak %.4f rms %.4f, voices %u, strongest %.1f Hz\n",
	       nPeakSilence, nPeakNote, nRMSNote, nVoices, nFreq);

	Check(nPeakNote > 0.01f, (std::string(pName) + ": A4 note is audible").c_str());
	Check(nPeakNote < 1.0f, (std::string(pName) + ": no clipping").c_str());
	// A4 = 440 Hz nebo harmonická / oktáva (patch může mít oktávový posun)
	const double nRatio = nFreq / 440.0;
	const double nOct = log2(nRatio);
	const bool bTuned = fabs(nOct - lround(nOct)) * 1200.0 < 15.0 ||
	                    fabs(nRatio - lround(nRatio)) / nRatio < 0.01;
	Check(bTuned, (std::string(pName) + ": strongest partial is a harmonic of 440 Hz (+-15 cent)").c_str());

	// Úroveň s ESP (efekty patche)
	std::vector<float> S1;
	double nWall1 = 0;
	Core.ShortMessage(0x644590);
	Render(Core, 2.0, S1, nWall1);
	Core.ShortMessage(0x004580);
	Render(Core, 1.0, S1, nWall1);
	float nPeak1;
	double nRMS1;
	Levels(S1, SampleRate, 4 * SampleRate, nPeak1, nRMS1);
	printf("     ESP on: note peak %.4f rms %.4f, ESP program %u instr\n", nPeak1, nRMS1, Core.GetESPProgramLength());
	Check(nPeak1 > 0.01f && nPeak1 < 1.0f, (std::string(pName) + ": A4 with ESP audible, no clipping").c_str());
	S.insert(S.end(), S1.begin(), S1.end());
	WriteWav(OutDir + "/ensoniq_" + CEnsoniqCore::GetModelDir(Model) + ".wav", S);

	// Zátěž: 1 nota a akord 8 not, s ESP a bez něj
	const uint8_t Notes[] = {48, 52, 55, 60, 64, 67, 72, 76};
	for (int nESP = 1; nESP >= 0; --nESP)
	{
		Core.SetEffects(nESP != 0);
		std::vector<float> S2;
		double nWall2 = 0;
		Core.ShortMessage(0x644590);
		Render(Core, 2.0, S2, nWall2);
		Core.ShortMessage(0x004580);
		const double nLoad1 = 100.0 * nWall2 / 2.0;
		S2.clear();
		nWall2 = 0;
		for (uint8_t n : Notes)
			Core.ShortMessage(0x640090u | (static_cast<uint32_t>(n) << 8));
		Render(Core, 2.0, S2, nWall2);
		const unsigned nChordVoices = Core.GetActiveVoices();
		Core.AllNotesOff();
		Render(Core, 1.0, S2, nTmp);
		printf("     load ESP %s: 1 note %.1f %%, 8-note chord %.1f %% of real time (voices %u)\n",
		       nESP ? "on " : "off", nLoad1, 100.0 * nWall2 / 2.0, nChordVoices);
	}
	printf("     MIDI overruns %u, unmapped %u, total %.1f s rendered\n", Core.GetMIDIOverruns(),
	       Core.GetUnmappedAccesses(), nSeconds);
	return true;
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";

	// Bez ROM
	{
		CEnsoniqCore Core(SampleRate);
		CEnsoniqCore::TRoms R;
		Check(!Core.Start(CEnsoniqCore::ModelVFX, R), "no ROM: Start() fails");
		Check(!Core.IsRunning(), "no ROM: core not running");
		std::vector<float> Buf(2 * 512, 1.0f);
		Core.Render(Buf.data(), 512);
		bool bSilent = true;
		for (float v : Buf)
			bSilent = bSilent && v == 0.0f;
		Check(bSilent, "no ROM: Render() outputs silence");
	}

	bool bAny = false;
	for (int i = 2; i < argc; ++i)
	{
		const char* pEq = strchr(argv[i], '=');
		if (!pEq)
			continue;
		const std::string Key(argv[i], pEq - argv[i]);
		for (int m = 0; m < CEnsoniqCore::ModelCount; ++m)
			if (Key == CEnsoniqCore::GetModelDir(static_cast<CEnsoniqCore::TModel>(m)))
				bAny = TestModel(static_cast<CEnsoniqCore::TModel>(m), pEq + 1, OutDir) || bAny;
	}

	printf("\n%d failure(s)\n", s_nFailures);
	if (s_nFailures)
		return 1;
	return bAny ? 0 : 2;
}
