//
// imfc_wav_test.cpp
//
// Host test for CImfcCore (IBM Music Feature Card: DOSBox Staging firmware port +
// ymfm YM2164): configuration / bank / voice names; A4 tuning (SineWav voice);
// pitch bend; an 8-note chord on every ROM voice (peak, silence after release);
// polyphony and voice stealing in "single"; configurations "mono 8", "dual" and
// "split"; program change; SysEx node parameter change; sustain; portamento (YM
// timer interrupt); render time. Writes one WAV (first 8 voices of every ROM
// bank, then the 8 instruments of "mono 8").
//
// Usage: imfc_wav_test out.wav
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "synth/imfc/imfccore.h"

namespace
{
	constexpr unsigned Rate = 48000;
	constexpr unsigned SineBank = 6, SineVoice = 47; // rom5 "SineWav"

	int g_nFailures = 0;

	void Check(bool bOk, const char* pWhat)
	{
		printf("  [%s] %s\n", bOk ? "OK" : "FAIL", pWhat);
		if (!bOk)
			++g_nFailures;
	}

	void WriteWav(const char* pPath, const std::vector<float>& Samples)
	{
		FILE* f = fopen(pPath, "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2), nRiff = 36 + nData;
		const uint16_t nFormat = 1, nChannels = 2, nBits = 16, nAlign = 4;
		const uint32_t nRate = Rate, nBytes = Rate * 4, nFmt = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmt, 4, 1, f); fwrite(&nFormat, 2, 1, f); fwrite(&nChannels, 2, 1, f);
		fwrite(&nRate, 4, 1, f); fwrite(&nBytes, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
		fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		for (float s : Samples)
		{
			s = s > 1.0f ? 1.0f : (s < -1.0f ? -1.0f : s);
			const int16_t v = static_cast<int16_t>(s * 32767.0f);
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	void Send(CImfcCore& Core, uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		Core.ShortMessage(nStatus | (nData1 << 8) | (nData2 << 16));
	}

	// Renders nFrames, appends to pOut (if any), returns the peak
	float Run(CImfcCore& Core, size_t nFrames, std::vector<float>* pOut = nullptr, std::vector<float>* pMono = nullptr)
	{
		std::vector<float> Buffer(256 * 2);
		float nPeak = 0.0f;
		while (nFrames)
		{
			const size_t n = std::min<size_t>(nFrames, 256);
			Core.Render(Buffer.data(), n);
			for (size_t i = 0; i < n * 2; ++i)
				nPeak = std::max(nPeak, std::fabs(Buffer[i]));
			if (pOut)
				pOut->insert(pOut->end(), Buffer.begin(), Buffer.begin() + n * 2);
			if (pMono)
				for (size_t i = 0; i < n; ++i)
					pMono->push_back(0.5f * (Buffer[i * 2] + Buffer[i * 2 + 1]));
			nFrames -= n;
		}
		return nPeak;
	}

	double Goertzel(const std::vector<float>& Mono, double nFreq)
	{
		const double w = 2.0 * M_PI * nFreq / Rate, c = 2.0 * cos(w);
		double s1 = 0, s2 = 0;
		for (size_t i = 0; i < Mono.size(); ++i)
		{
			const double h = 0.5 - 0.5 * cos(2.0 * M_PI * i / Mono.size());
			const double s0 = Mono[i] * h + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	// Strongest frequency between 55 and 3520 Hz, in cents relative to nReference
	double DominantCents(const std::vector<float>& Mono, double nReference)
	{
		double nBest = 0, nBestCents = 0;
		for (int c = -3600; c <= 3600; c += 10)
		{
			const double e = Goertzel(Mono, nReference * pow(2.0, c / 1200.0));
			if (e > nBest)
			{
				nBest = e;
				nBestCents = c;
			}
		}
		const double nCoarse = nBestCents;
		for (int c = -100; c <= 100; ++c)
		{
			const double nCents = nCoarse + c / 10.0;
			const double e = Goertzel(Mono, nReference * pow(2.0, nCents / 1200.0));
			if (e > nBest)
			{
				nBest = e;
				nBestCents = nCents;
			}
		}
		return nBestCents;
	}

	// A held note on channel 1 (SineWav voice by default), cents relative to nReference
	double MeasureNote(CImfcCore& Core, uint8_t nNote, double nReference, uint16_t nBend = 0x2000,
	                   unsigned nBank = SineBank, unsigned nVoice = SineVoice)
	{
		// The voice first: loading a voice resets the instrument (pitch bend too)
		Core.GetFirmware().SetInstrumentVoice(0, nBank, nVoice);
		Send(Core, 0xE0, nBend & 0x7F, nBend >> 7);
		Send(Core, 0x90, nNote, 100);
		Run(Core, Rate / 5);
		std::vector<float> Mono;
		Run(Core, Rate / 2, nullptr, &Mono);
		Send(Core, 0x80, nNote, 0);
		Send(Core, 0xE0, 0x00, 0x40);
		Run(Core, Rate / 2);
		return DominantCents(Mono, nReference);
	}

	const uint8_t Chord[8] = {48, 55, 60, 64, 67, 72, 76, 79};
}

int main(int argc, char** argv)
{
	const char* pWavPath = argc > 1 ? argv[1] : "imfc_test.wav";
	std::vector<float> Wav;
	char Name[32];

	CImfcCore Core(Rate);
	CImfcFirmware& Fw = Core.GetFirmware();

	printf("IMFC host test (chip %u Hz, %u Hz output)\n", CImfcCore::ChipClock, Rate);

	// Names
	printf("Configurations:");
	for (unsigned i = 0; i < CImfcFirmware::Configurations; ++i)
	{
		Fw.GetConfigurationName(i, Name, sizeof(Name));
		printf(" %u='%s'", i, Name);
	}
	printf("\nBanks:");
	for (unsigned i = 0; i < CImfcFirmware::Banks; ++i)
	{
		Fw.GetBankName(i, Name, sizeof(Name));
		printf(" %u='%s'", i, Name);
	}
	printf("\n");
	Fw.GetConfigurationName(Fw.GetConfiguration(), Name, sizeof(Name));
	Check(Fw.GetConfiguration() == 16 && !strcmp(Name, "single"), "power-on configuration 16 'single'");
	printf("  instrument 0: notes %u, channel %u, bank %u, voice %u\n", Fw.GetInstrumentNotes(0), Fw.GetInstrumentChannel(0),
	       Fw.GetInstrumentBank(0), Fw.GetInstrumentVoice(0));
	Check(Fw.GetInstrumentNotes(0) == 8 && Fw.GetInstrumentChannel(0) == 0, "single: 8 notes on MIDI channel 1");
	Fw.GetVoiceName(2, 0, Name, sizeof(Name));
	Check(!strcmp(Name, "Brass"), "rom1 voice 1 'Brass'");
	Fw.GetVoiceName(SineBank, SineVoice, Name, sizeof(Name));
	Check(!strcmp(Name, "SineWav"), "rom5 voice 48 'SineWav'");

	// Power-on state: no pitch bend message yet
	{
		CImfcCore Fresh(Rate);
		Fresh.GetFirmware().SetInstrumentVoice(0, SineBank, SineVoice);
		Send(Fresh, 0x90, 69, 100);
		Run(Fresh, Rate / 5);
		std::vector<float> Mono;
		Run(Fresh, Rate / 2, nullptr, &Mono);
		const double nCents = DominantCents(Mono, 440.0);
		printf("  A4 after power-on: %+.1f cents\n", nCents);
		Check(std::fabs(nCents) < 5.0, "no pitch bend after power-on");
	}

	// Tuning
	printf("Tuning (SineWav, dominant frequency):\n");
	const double nA4 = MeasureNote(Core, 69, 440.0);
	printf("  A4: %+.1f cents vs 440 Hz\n", nA4);
	Check(std::fabs(nA4) < 5.0, "A4 = 440 Hz +-5 cents");
	for (uint8_t nNote : {33, 45, 57, 81, 93})
	{
		const double nRef = 440.0 * pow(2.0, (nNote - 69) / 12.0);
		printf("  note %u: %+.1f cents\n", nNote, MeasureNote(Core, nNote, nRef));
	}

	// Pitch bend: "single" combines the voice parameters, so the range comes from
	// the voice (SineWav 0 = no bend, rom1 Flute 2 semitones)
	const double nFlute = MeasureNote(Core, 69, 440.0, 0x2000, 2, 15);
	const double nBendUp = MeasureNote(Core, 69, 440.0, 0x3FFF, 2, 15) - nFlute;
	const double nBendDown = MeasureNote(Core, 69, 440.0, 0x0000, 2, 15) - nFlute;
	const double nBendSine = MeasureNote(Core, 69, 440.0, 0x3FFF);
	printf("  Flute A4 %+.1f cents, bend +8191 %+.1f, -8192 %+.1f; SineWav bend +8191 %+.1f\n", nFlute, nBendUp, nBendDown,
	       nBendSine);
	// Flute has a delayed vibrato (LFO): +-8 cents
	Check(std::fabs(nBendUp - 200.0) < 8.0 && std::fabs(nBendDown + 200.0) < 8.0, "pitch bend +-2 semitones (Flute)");
	Check(std::fabs(nBendSine) < 5.0, "no pitch bend with range 0 (SineWav)");

	// All ROM voices: 8-note chord, velocity 127
	printf("8-note chord v127 on every ROM voice (peak / after 3 s release):\n");
	float nMaxPeak = 0.0f, nMinPeak = 10.0f, nMaxTail = 0.0f, nMaxOff = 0.0f;
	unsigned nLongTails = 0;
	double nSumPeak = 0.0;
	unsigned nMaxBank = 0, nMaxVoice = 0, nMinBank = 0, nMinVoice = 0, nCount = 0;
	for (unsigned nBank = CImfcFirmware::FirstROMBank; nBank < CImfcFirmware::Banks; ++nBank)
	{
		for (unsigned nVoice = 0; nVoice < CImfcFirmware::VoicesPerBank; ++nVoice)
		{
			Fw.SetInstrumentVoice(0, nBank, nVoice);
			const bool bWav = nVoice < 8;
			for (uint8_t nNote : Chord)
				Send(Core, 0x90, nNote, 127);
			float nPeak = Run(Core, Rate, bWav ? &Wav : nullptr);
			for (uint8_t nNote : Chord)
				Send(Core, 0x80, nNote, 0);
			nPeak = std::max(nPeak, Run(Core, Rate / 2, bWav ? &Wav : nullptr));
			Run(Core, Rate * 5 / 2);
			const float nTail = Run(Core, Rate / 10);
			Core.AllSoundOff();
			Run(Core, Rate / 20);
			const float nOff = Run(Core, Rate / 20);

			Fw.GetVoiceName(nBank, nVoice, Name, sizeof(Name));
			printf("  %u:%02u %-8s %.3f%s", nBank - 1, nVoice + 1, Name, nPeak, nVoice % 4 == 3 ? "\n" : "   ");
			nSumPeak += nPeak;
			++nCount;
			if (nPeak > nMaxPeak)
				nMaxPeak = nPeak, nMaxBank = nBank, nMaxVoice = nVoice;
			if (nPeak < nMinPeak)
				nMinPeak = nPeak, nMinBank = nBank, nMinVoice = nVoice;
			nMaxTail = std::max(nMaxTail, nTail);
			nMaxOff = std::max(nMaxOff, nOff);
			if (nTail >= 0.01f)
				++nLongTails;
		}
	}
	printf("  peak max %.3f (rom%u:%u), min %.3f (rom%u:%u), mean %.3f\n", nMaxPeak, nMaxBank - 1, nMaxVoice + 1, nMinPeak,
	       nMinBank - 1, nMinVoice + 1, nSumPeak / nCount);
	printf("  3 s after release: %u voice(s) above 0.01 (long release / LFO effects), max %.3f\n", nLongTails, nMaxTail);
	Check(nMaxPeak <= 0.85f, "loudest chord peak <= ~0.8");
	Check(nMaxOff < 0.001f, "all sound off silences every voice within 50 ms");
	// Voices that stay (almost) silent for 1.5 s: held 5 s more
	for (unsigned nBank = CImfcFirmware::FirstROMBank; nBank < CImfcFirmware::Banks; ++nBank)
		for (unsigned nVoice = 0; nVoice < CImfcFirmware::VoicesPerBank; ++nVoice)
		{
			Fw.SetInstrumentVoice(0, nBank, nVoice);
			for (uint8_t nNote : Chord)
				Send(Core, 0x90, nNote, 127);
			if (Run(Core, Rate * 3 / 2) >= 0.01f)
			{
				Core.AllSoundOff();
				Run(Core, Rate / 10);
				continue;
			}
			const float nLate = Run(Core, Rate * 5);
			Core.AllSoundOff();
			Run(Core, Rate / 10);
			Fw.GetVoiceName(nBank, nVoice, Name, sizeof(Name));
			printf("  quiet voice rom%u:%u '%s': peak %.4f within 6.5 s\n", nBank - 1, nVoice + 1, Name, nLate);
		}

	// Polyphony and stealing in "single" (8 notes)
	printf("Polyphony (single):\n");
	Fw.SetInstrumentVoice(0, 2, 5); // rom1 Piano
	for (uint8_t i = 0; i < 12; ++i)
	{
		Send(Core, 0x90, 48 + i * 2, 100);
		Run(Core, Rate / 50);
	}
	printf("  12 notes held: %u YM voices keyed\n", Core.GetActiveVoices());
	Check(Core.GetActiveVoices() == 8, "12 held notes -> 8 voices (stealing)");
	for (uint8_t i = 0; i < 12; ++i)
		Send(Core, 0x80, 48 + i * 2, 0);
	Run(Core, Rate / 10);
	Check(Core.GetActiveVoices() == 0, "all keys released");

	// Sustain
	Send(Core, 0x90, 60, 100);
	Send(Core, 0xB0, 64, 127);
	Send(Core, 0x80, 60, 0);
	Run(Core, Rate / 4);
	const unsigned nSustained = Core.GetActiveVoices();
	Send(Core, 0xB0, 64, 0);
	Run(Core, Rate / 10);
	Check(nSustained == 1 && Core.GetActiveVoices() == 0, "sustain pedal holds the note, release on pedal up");

	// Program change (voice number in the instrument's bank)
	Send(Core, 0xC0, 16);
	Fw.GetVoiceName(Fw.GetInstrumentBank(0), Fw.GetInstrumentVoice(0), Name, sizeof(Name));
	printf("  program change 16 -> bank %u voice %u '%s'\n", Fw.GetInstrumentBank(0), Fw.GetInstrumentVoice(0), Name);
	Check(Fw.GetInstrumentVoice(0) == 16, "program change selects the voice");

	// SysEx node parameter change 0x22: configuration 17 ("mono 8")
	const uint8_t SysExConfig[] = {0xF0, 0x43, 0x75, 0x00, 0x10, 0x22, 17, 0xF7};
	Core.SysEx(SysExConfig, sizeof(SysExConfig));
	Fw.GetConfigurationName(Fw.GetConfiguration(), Name, sizeof(Name));
	printf("Configuration after SysEx: %u '%s'\n", Fw.GetConfiguration(), Name);
	Check(Fw.GetConfiguration() == 17, "SysEx F0 43 75 00 10 22 11 F7 selects configuration 17");

	// "mono 8": instruments 1-8 on channels 1-8, one note each
	for (unsigned i = 0; i < CImfcFirmware::Instruments; ++i)
	{
		Fw.GetVoiceName(Fw.GetInstrumentBank(i), Fw.GetInstrumentVoice(i), Name, sizeof(Name));
		printf("  instrument %u: channel %u, %u note(s), '%s'\n", i + 1, Fw.GetInstrumentChannel(i) + 1,
		       Fw.GetInstrumentNotes(i), Name);
	}
	for (uint8_t nChannel = 0; nChannel < 8; ++nChannel)
	{
		Send(Core, 0x90 | nChannel, Chord[nChannel], 110);
		Run(Core, Rate / 4, &Wav);
	}
	Run(Core, Rate, &Wav);
	printf("  8 channels: %u voices keyed\n", Core.GetActiveVoices());
	Check(Core.GetActiveVoices() == 8, "mono 8: one voice per channel 1-8");
	for (uint8_t nChannel = 0; nChannel < 8; ++nChannel)
		Send(Core, 0x80 | nChannel, Chord[nChannel], 0);
	Run(Core, Rate, &Wav);

	// "dual": two 4-note layers on channel 1 -> one key = 2 voices
	Fw.SetConfiguration(18);
	Send(Core, 0x90, 60, 100);
	Run(Core, Rate / 10);
	printf("Dual: one key -> %u voices\n", Core.GetActiveVoices());
	Check(Core.GetActiveVoices() == 2, "dual: one key plays both layers");
	Send(Core, 0x80, 60, 0);
	Run(Core, Rate / 10);

	// "split" at C4: one key -> one voice on each side
	Fw.SetConfiguration(19);
	Send(Core, 0x90, 48, 100);
	Send(Core, 0x90, 72, 100);
	Run(Core, Rate / 10);
	printf("Split: C3 + C5 -> %u voices\n", Core.GetActiveVoices());
	Check(Core.GetActiveVoices() == 2, "split: both halves sound");
	Send(Core, 0x80, 48, 0);
	Send(Core, 0x80, 72, 0);
	Run(Core, Rate / 10);

	// Portamento (YM timer A interrupt): glide A3 -> A4 in mono mode
	Fw.SetConfiguration(16);
	Fw.SetInstrumentVoice(0, SineBank, SineVoice);
	Send(Core, 0xB0, 126, 1); // mono
	Send(Core, 0x90, 57, 100);
	Run(Core, Rate / 4);
	Send(Core, 0x90, 69, 100);
	std::vector<float> Legato;
	Run(Core, Rate / 10);
	Run(Core, Rate / 4, nullptr, &Legato);
	printf("Mono A3 -> A4 (no portamento): %+.1f cents, %u voice(s)\n", DominantCents(Legato, 440.0), Core.GetActiveVoices());
	Send(Core, 0x80, 69, 0);
	Send(Core, 0x80, 57, 0);
	Run(Core, Rate / 4);
	Send(Core, 0xB0, 65, 127);
	Send(Core, 0xB0, 5, 90);
	Send(Core, 0x90, 57, 100);
	Run(Core, Rate / 2);
	Send(Core, 0x90, 69, 100);
	std::vector<float> Glide;
	Run(Core, Rate / 20);
	Run(Core, Rate / 10, nullptr, &Glide);
	const double nGlide = DominantCents(Glide, 440.0);
	Run(Core, Rate * 2);
	std::vector<float> Target;
	Run(Core, Rate / 4, nullptr, &Target);
	const double nTarget = DominantCents(Target, 440.0);
	printf("Portamento A3 -> A4: %+.0f cents after 50-150 ms, %+.1f cents after 2.4 s\n", nGlide, nTarget);
	Check(nGlide < -100.0 && std::fabs(nTarget) < 5.0, "portamento glides (timer A interrupt)");
	Send(Core, 0x80, 57, 0);
	Send(Core, 0x80, 69, 0);
	Send(Core, 0xB0, 65, 0);
	Send(Core, 0xB0, 127, 0); // poly
	Core.AllSoundOff();

	// Render time: 8-note chord, 10 s
	Fw.SetInstrumentVoice(0, 2, 4); // rom1 Strings
	for (uint8_t nNote : Chord)
		Send(Core, 0x90, nNote, 100);
	const auto Start = std::chrono::steady_clock::now();
	Run(Core, Rate * 10);
	const double nMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
	printf("Render time: %.1f ms CPU per 1 s of audio (8 voices)\n", nMs / 10.0);

	WriteWav(pWavPath, Wav);
	printf("WAV: %s (%.1f s)\n", pWavPath, Wav.size() / 2.0 / Rate);
	printf("%s (%d failure(s))\n", g_nFailures ? "FAILED" : "PASSED", g_nFailures);
	return g_nFailures ? 1 : 0;
}
