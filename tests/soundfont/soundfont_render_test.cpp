// soundfont_render_test.cpp – render test enginu SoundFont (CSoundFontSynth + FluidSynth
// 2.3.1 bez glib, stejné záplaty jako kernel a Windows build) bez Circle a bez Windows.
//
// Kořen „SD:“ je složka z příkazové řádky, SoundFonty jsou v jejích podsložkách
// soundfonts/. Test pracuje s volnými SoundFonty:
//   soundfonts/VintageDreamsWaves-v2.sf2   (FluidSynth, sf2/) – melodický
//   soundfonts/HS-TR-808-Drums.sf2         (AMY, sounds/)     – bicí
// Výstup: WAV do výstupní složky a souhrn na stdout; návratový kód 1 = chyba.
// Překládá se nativně pro Linux (build_render_test.sh, spouští se v Dockeru) i MinGW
// pro Windows (build_render_test_win.sh: stejné knihovny a win/shim jako ACRSynth.exe).
//
//   soundfont_render_test <sd-root> <out-dir>
//
// Měří: ladění A4 (průchody nulou, průměr přes vibrato presetu), úroveň noty, ticho
// po note off, CC 7 / 11 / 10, pitch bend (rozsah 2 půltóny), bicí na kanálu 10,
// zátěž renderu při polyfonii 64 (poměr k reálnému času) a přepnutí SoundFontu
// (SetVariant) tam i zpět.

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <fatfs/ff.h>

#include "config.h"
#include "synth/soundfontsynth.h"
#include "zoneallocator.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	int Failures = 0;

	void Check(bool bOK, const char* pWhat)
	{
		printf("  %s  %s\n", bOK ? "OK  " : "FAIL", pWhat);
		if (!bOK)
			++Failures;
	}

	// MIDI krátká zpráva v pořadí mt32-pi (status v nejnižším bajtu)
	u32 Msg(u8 nStatus, u8 nData1, u8 nData2 = 0) { return nStatus | (nData1 << 8) | (nData2 << 16); }

	// Renderuje nFrames stereo vzorků (float, prokládané) a připojí je k Out
	void Render(CSoundFontSynth& Synth, size_t nFrames, std::vector<float>& Out)
	{
		const size_t nBlock = 256;
		float Buffer[nBlock * 2];
		while (nFrames)
		{
			const size_t n = nFrames < nBlock ? nFrames : nBlock;
			Synth.Render(Buffer, n);
			Out.insert(Out.end(), Buffer, Buffer + n * 2);
			nFrames -= n;
		}
	}

	float Seconds(float nSeconds) { return nSeconds * SampleRate; }

	// RMS levého+pravého kanálu ve frame rozsahu [nStart, nEnd) v dBFS
	double RMSdB(const std::vector<float>& S, size_t nStart, size_t nEnd)
	{
		double nSum = 0;
		size_t n = 0;
		for (size_t i = nStart * 2; i < nEnd * 2 && i < S.size(); ++i, ++n)
			nSum += static_cast<double>(S[i]) * S[i];
		return n ? 10.0 * log10(nSum / n + 1e-30) : -300.0;
	}

	double PeakdB(const std::vector<float>& S, size_t nStart, size_t nEnd)
	{
		double nPeak = 0;
		for (size_t i = nStart * 2; i < nEnd * 2 && i < S.size(); ++i)
			nPeak = std::max(nPeak, static_cast<double>(fabsf(S[i])));
		return 20.0 * log10(nPeak + 1e-30);
	}

	// RMS jednoho kanálu (0 = L, 1 = R)
	double ChannelRMSdB(const std::vector<float>& S, size_t nStart, size_t nEnd, int nChannel)
	{
		double nSum = 0;
		size_t n = 0;
		for (size_t i = nStart; i < nEnd && i * 2 + 1 < S.size(); ++i, ++n)
			nSum += static_cast<double>(S[i * 2 + nChannel]) * S[i * 2 + nChannel];
		return n ? 10.0 * log10(nSum / n + 1e-30) : -300.0;
	}

	// Průměrná frekvence mono součtu z průchodů nulou (vzestupné hrany, lineární
	// interpolace). Preset má vibrato, proto se měří přes delší okno (>= 0,8 s).
	double PitchHz(const std::vector<float>& S, size_t nStart, size_t nLength)
	{
		double nFirst = -1, nLast = -1;
		size_t nCount = 0;
		for (size_t i = nStart; i + 1 < nStart + nLength && (i + 1) * 2 + 1 < S.size(); ++i)
		{
			const double a = S[i * 2] + S[i * 2 + 1], b = S[(i + 1) * 2] + S[(i + 1) * 2 + 1];
			if (a < 0 && b >= 0)
			{
				const double t = i + (-a / (b - a));
				if (nFirst < 0)
					nFirst = t;
				nLast = t;
				++nCount;
			}
		}
		return nCount > 1 ? SampleRate * (nCount - 1) / (nLast - nFirst) : 0.0;
	}

	double Cents(double nHz, double nRef) { return 1200.0 * log2(nHz / nRef); }

	void WriteWAV(const std::string& Path, const std::vector<float>& S)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
		{
			printf("  cannot write %s\n", Path.c_str());
			return;
		}
		const u32 nData = static_cast<u32>(S.size() * 2), nRIFF = 36 + nData, nFmt = 16, nRate = SampleRate,
		          nByteRate = SampleRate * 4;
		const u16 nPCM = 1, nChannels = 2, nAlign = 4, nBits = 16;
		fwrite("RIFF", 1, 4, pFile);
		fwrite(&nRIFF, 4, 1, pFile);
		fwrite("WAVEfmt ", 1, 8, pFile);
		fwrite(&nFmt, 4, 1, pFile);
		fwrite(&nPCM, 2, 1, pFile);
		fwrite(&nChannels, 2, 1, pFile);
		fwrite(&nRate, 4, 1, pFile);
		fwrite(&nByteRate, 4, 1, pFile);
		fwrite(&nAlign, 2, 1, pFile);
		fwrite(&nBits, 2, 1, pFile);
		fwrite("data", 1, 4, pFile);
		fwrite(&nData, 4, 1, pFile);
		for (float f : S)
		{
			const s16 n = static_cast<s16>(std::max(-1.0f, std::min(1.0f, f)) * 32767.0f);
			fwrite(&n, 2, 1, pFile);
		}
		fclose(pFile);
		printf("  wrote %s\n", Path.c_str());
	}

	// Nota na kanálu, délka držení a doznění; vrací úsek v Out
	void PlayNote(CSoundFontSynth& Synth, u8 nChannel, u8 nNote, float nHold, float nTail, std::vector<float>& Out)
	{
		Synth.HandleMIDIShortMessage(Msg(0x90 | nChannel, nNote, 100));
		Render(Synth, Seconds(nHold), Out);
		Synth.HandleMIDIShortMessage(Msg(0x80 | nChannel, nNote, 0));
		Render(Synth, Seconds(nTail), Out);
	}

	size_t FindVariant(CSoundFontSynth& Synth, const char* pPrefix)
	{
		char Name[64];
		for (size_t i = 0; i < Synth.GetVariantCount(); ++i)
		{
			Synth.SetVariant(i);
			Synth.GetVariantName(Name, sizeof(Name));
			if (!strncmp(Name, pPrefix, strlen(pPrefix)))
				return i;
		}
		return static_cast<size_t>(-1);
	}
}

#ifndef _WIN32
void HostFS_SetRoot(const char* pPath); // hostfs_posix.cpp
#endif

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		printf("usage: soundfont_render_test <sd-root> <out-dir>\n");
		return 2;
	}
#ifdef _WIN32
	ACR_SetRootDirectory(argv[1]); // win/shim/winshim.cpp (FatFs nad Win32 jako ACRSynth.exe)
#else
	HostFS_SetRoot(argv[1]);
#endif
	const std::string OutDir = argv[2];

	CZoneAllocator Allocator; // fluid_alloc() jako v kernelu (zde halda C)
	CConfig Config; // výchozí hodnoty z config.def (polyphony 200, gain 0.2, reverb, chorus)
	Config.FluidSynthPolyphony = 64;
	CSoundFontSynth Synth(SampleRate);

	printf("== Initialize\n");
	Check(Synth.Initialize(), "Initialize() with soundfonts/ in the SD root");
	Synth.SetMasterVolume(100);
	char Name[64];
	printf("  variants (SoundFonts): %zu\n", Synth.GetVariantCount());
	Check(Synth.GetVariantCount() == 2, "2 SoundFonts found");

	// --- melodický SoundFont ------------------------------------------------
	const size_t nMelodic = FindVariant(Synth, "Vintage Dreams");
	Check(nMelodic != static_cast<size_t>(-1), "SetVariant(): VintageDreamsWaves-v2 selected");
	Synth.GetVariantName(Name, sizeof(Name));
	printf("  variant: %s, presets: %zu\n", Name, Synth.GetPresetCount());
	// Program 16 „Triangle Simple“: harmonický tón pro měření ladění (program 0 jsou zvony)
	Check(Synth.SetPreset(16), "SetPreset(16)");
	Synth.GetPresetName(Name, sizeof(Name));
	printf("  preset 16: \"%s\"\n", Name);
	Check(!strcmp(Name, "Triangle Simple"), "preset name of program 16 on channel 1");

	// Bez efektů pro měření ladění a ticha (reverb by prodloužil doznění)
	std::vector<float> Tune;
	Synth.HandleMIDIShortMessage(Msg(0xB0, 91, 0)); // reverb send
	Synth.HandleMIDIShortMessage(Msg(0xB0, 93, 0)); // chorus send
	Render(Synth, Seconds(0.1f), Tune);
	const size_t nTuneStart = Tune.size() / 2;
	PlayNote(Synth, 0, 69, 1.0f, 3.0f, Tune);

	printf("== Tuning, level, silence (program 16, A4, CC 91/93 = 0)\n");
	const double nA4 = PitchHz(Tune, nTuneStart + Seconds(0.2f), Seconds(0.8f));
	printf("  A4: %.2f Hz (%+.1f cents)\n", nA4, Cents(nA4, 440.0));
	Check(fabs(Cents(nA4, 440.0)) < 10.0, "A4 = 440 Hz within 10 cents");
	const double nNoteRMS = RMSdB(Tune, nTuneStart + Seconds(0.2f), nTuneStart + Seconds(0.9f));
	const double nNotePeak = PeakdB(Tune, nTuneStart, nTuneStart + Seconds(1.0f));
	printf("  note: RMS %.1f dBFS, peak %.1f dBFS\n", nNoteRMS, nNotePeak);
	Check(nNoteRMS > -40.0 && nNotePeak < 0.0, "note audible (RMS > -40 dBFS), no clipping");
	const double nTailRMS = RMSdB(Tune, nTuneStart + Seconds(3.5f), nTuneStart + Seconds(4.0f));
	printf("  2.5-3.0 s after note off: %.1f dBFS, active: %d\n", nTailRMS, Synth.IsActive());
	Check(nTailRMS < -90.0, "silence after note off (< -90 dBFS)");
	Check(!Synth.IsActive(), "no active voice after the release");
	WriteWAV(OutDir + "/soundfont_a4.wav", Tune);

	// --- CC a pitch bend -----------------------------------------------------
	printf("== CC 7 / 11 / 10, pitch bend\n");
	auto NoteRMS = [&](float* pPitch = nullptr, double* pLeft = nullptr, double* pRight = nullptr) {
		std::vector<float> S;
		PlayNote(Synth, 0, 69, 0.8f, 0.0f, S);
		Synth.AllSoundOff();
		std::vector<float> Flush;
		Render(Synth, Seconds(0.5f), Flush);
		if (pPitch)
			*pPitch = static_cast<float>(PitchHz(S, Seconds(0.2f), Seconds(0.8f)));
		if (pLeft)
			*pLeft = ChannelRMSdB(S, Seconds(0.2f), Seconds(0.8f), 0);
		if (pRight)
			*pRight = ChannelRMSdB(S, Seconds(0.2f), Seconds(0.8f), 1);
		return RMSdB(S, Seconds(0.2f), Seconds(0.8f));
	};
	const double nRef = NoteRMS();
	Synth.HandleMIDIShortMessage(Msg(0xB0, 7, 50));
	const double nVol50 = NoteRMS();
	Synth.HandleMIDIShortMessage(Msg(0xB0, 7, 100));
	Synth.HandleMIDIShortMessage(Msg(0xB0, 11, 64));
	const double nExpr64 = NoteRMS();
	Synth.HandleMIDIShortMessage(Msg(0xB0, 11, 127));
	printf("  CC7 100 -> 50: %+.1f dB, CC11 127 -> 64: %+.1f dB\n", nVol50 - nRef, nExpr64 - nRef);
	Check(nVol50 - nRef < -6.0 && nVol50 - nRef > -18.0, "CC 7 = 50 attenuates (GM curve, about -12 dB)");
	Check(nExpr64 - nRef < -3.0, "CC 11 = 64 attenuates");
	float nBent = 0;
	Synth.HandleMIDIShortMessage(Msg(0xE0, 0x00, 0x60)); // +2 půltóny * (0x3000 / 0x2000) = +1 půltón
	NoteRMS(&nBent);
	Synth.HandleMIDIShortMessage(Msg(0xE0, 0x00, 0x40));
	printf("  pitch bend 0x3000: %.2f Hz (%+.1f cents vs. A4)\n", nBent, Cents(nBent, nA4));
	Check(fabs(Cents(nBent, nA4) - 100.0) < 15.0, "pitch bend 0x3000 = +1 semitone (range 2)");

	// --- polyfonie a zátěž --------------------------------------------------
	printf("== Polyphony and load ([soundfont] polyphony = %d)\n", Config.FluidSynthPolyphony);
	Synth.HandleMIDIShortMessage(Msg(0xB0, 91, 40));
	Synth.HandleMIDIShortMessage(Msg(0xB0, 93, 0));
	for (u8 nChannel = 0; nChannel < 16; ++nChannel)
		if (nChannel != 9)
			Synth.HandleMIDIShortMessage(Msg(0xC0 | nChannel, static_cast<u8>(nChannel * 8)));
	std::vector<float> Load;
	const auto Start = std::chrono::steady_clock::now();
	for (int nStep = 0; nStep < 10; ++nStep)
	{
		for (u8 nChannel = 0; nChannel < 16; ++nChannel)
			if (nChannel != 9)
				for (u8 i = 0; i < 6; ++i)
					Synth.HandleMIDIShortMessage(Msg(0x90 | nChannel, static_cast<u8>(36 + nChannel * 2 + i * 7), 90));
		Render(Synth, Seconds(1.0f), Load);
	}
	const double nRenderSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
	Synth.AllSoundOff();
	printf("  10 s with up to 90 note-ons per second: %.3f s render (%.1f %% of real time)\n", nRenderSeconds,
	       nRenderSeconds * 10.0);
	Check(nRenderSeconds < 10.0, "renders faster than real time");
	printf("  peak %.1f dBFS (15 channels, gain 0.2, no limiter)\n", PeakdB(Load, 0, Load.size() / 2));
	WriteWAV(OutDir + "/soundfont_load.wav", Load);
	for (u8 nChannel = 0; nChannel < 16; ++nChannel)
		Synth.HandleMIDIShortMessage(Msg(0xB0 | nChannel, 121, 0)); // reset all controllers
	Synth.HandleMIDIShortMessage(Msg(0xC0, 16));

	// --- přepnutí SoundFontu a bicí -----------------------------------------
	printf("== SoundFont switch and drums on channel 10\n");
	const size_t nDrums = FindVariant(Synth, "TR-808");
	Check(nDrums != static_cast<size_t>(-1) && Synth.GetVariantIndex() == nDrums, "SetVariant(): HS-TR-808-Drums selected");
	Synth.GetVariantName(Name, sizeof(Name));
	printf("  variant: %s\n", Name);
	std::vector<float> Drums;
	const u8 Notes[] = {36, 38, 42, 46, 39, 49};
	for (u8 nNote : Notes)
		PlayNote(Synth, 9, nNote, 0.25f, 0.25f, Drums);
	Render(Synth, Seconds(1.0f), Drums);
	const double nDrumRMS = RMSdB(Drums, 0, Drums.size() / 2);
	printf("  drums: RMS %.1f dBFS, peak %.1f dBFS\n", nDrumRMS, PeakdB(Drums, 0, Drums.size() / 2));
	Check(nDrumRMS > -50.0, "drum kit on channel 10 audible after the switch");
	WriteWAV(OutDir + "/soundfont_drums.wav", Drums);

	// Panoráma na mono nástroji (melodický preset má stereo vzorky, CC 10 je posouvá jen částečně)
	Synth.HandleMIDIShortMessage(Msg(0xB9, 10, 0));
	std::vector<float> Pan;
	PlayNote(Synth, 9, 36, 0.3f, 0.0f, Pan);
	Synth.HandleMIDIShortMessage(Msg(0xB9, 10, 64));
	const double nLeft = ChannelRMSdB(Pan, 0, Pan.size() / 2, 0), nRight = ChannelRMSdB(Pan, 0, Pan.size() / 2, 1);
	printf("  kick, CC10 = 0: L %.1f dB, R %.1f dB\n", nLeft, nRight);
	Check(nLeft - nRight > 20.0, "CC 10 = 0 pans left (channel 10)");
	Render(Synth, Seconds(1.0f), Pan);

	// Zpět na melodický SoundFont: stejné ladění jako před přepnutím
	Synth.SetVariant(nMelodic);
	Synth.SetPreset(16);
	std::vector<float> Back;
	Synth.HandleMIDIShortMessage(Msg(0xB0, 91, 0));
	Synth.HandleMIDIShortMessage(Msg(0xB0, 93, 0));
	PlayNote(Synth, 0, 69, 1.0f, 0.5f, Back);
	const double nBack = PitchHz(Back, Seconds(0.2f), Seconds(0.8f));
	printf("  back to VintageDreamsWaves: A4 %.2f Hz\n", nBack);
	Check(fabs(Cents(nBack, nA4)) < 3.0, "switch back: same A4 (within 3 cents, vibrato)");

	printf("%s (%d failures)\n", Failures ? "FAILED" : "ALL OK", Failures);
	return Failures ? 1 : 0;
}
