//
// opl3_wav_test.cpp
//
// ACRSynth host test for the OPL3 engine core (src/synth/opl3/oplmidi.cpp + ymfm,
// Nuked CQM, ESFMu): plays the same short General MIDI sequence with the built-in
// DMXOPL3 bank on each chip and writes opl3_test.wav, opl3_cqm_test.wav and
// opl3_esfm_test.wav (48 kHz stereo).
//
// Checks:
//   1. bank loads (175 instruments, names)
//   2. melodic notes (piano chord, strings with double voice) produce sound
//   3. percussion channel (kick, snare, hi-hat) produces sound
//   4. pitch bend changes the frequency (zero-crossing count)
//   5. sustain pedal holds notes; all voices silent after release + AllNotesOff
//   6. voice stealing with more than 18 notes does not crash, voice count <= 18
//   7. render time per second of audio (host speed, for reference)
//   8. no NaN / Inf in the output
//   9. switching the chip keeps the channel program and plays on the new chip
//
// Build: tests/opl3/build_opl3_test.sh (g++ in the mt32pi-build Docker image)
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "synth/opl3/genmidi_dmxopl3.h"
#include "synth/opl3/oplmidi.h"

static constexpr unsigned SampleRate = 48000;

struct TStats
{
	float Peak = 0;
	double SumSq = 0;
	size_t Frames = 0;
	size_t ZeroCrossings = 0;
	float Last = 0;
};

static std::vector<int16_t> Wav;
static double RenderSeconds = 0, RenderedAudio = 0;
static bool NonFinite = false;

static TStats Render(COPLMidi& Opl, float nSeconds)
{
	TStats S;
	const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
	std::vector<float> Buffer(nFrames * 2);

	const auto t0 = std::chrono::steady_clock::now();
	Opl.Render(Buffer.data(), nFrames);
	RenderSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	RenderedAudio += nSeconds;

	for (size_t i = 0; i < nFrames; ++i)
	{
		const float l = Buffer[i * 2], r = Buffer[i * 2 + 1];
		if (!std::isfinite(l) || !std::isfinite(r))
			NonFinite = true;
		S.Peak = std::fmax(S.Peak, std::fmax(std::fabs(l), std::fabs(r)));
		S.SumSq += l * l;
		if ((l >= 0) != (S.Last >= 0))
			++S.ZeroCrossings;
		S.Last = l;
		for (float s : {l, r})
		{
			const float c = s > 1 ? 1 : (s < -1 ? -1 : s);
			Wav.push_back(static_cast<int16_t>(c * 32767));
		}
	}
	S.Frames = nFrames;
	return S;
}

static uint32_t Msg(uint8_t s, uint8_t d1, uint8_t d2 = 0) { return s | (d1 << 8) | (d2 << 16); }

static int Failures = 0;
static void Check(bool bOk, const char* pWhat)
{
	printf("   %s: %s\n", pWhat, bOk ? "ok" : "FAIL");
	if (!bOk)
		++Failures;
}

static bool WriteWav(const char* pPath)
{
	FILE* f = fopen(pPath, "wb");
	if (!f)
		return false;
	const uint32_t nData = static_cast<uint32_t>(Wav.size() * 2), nRiff = 36 + nData, nFmt = 16, nRate = SampleRate, nByteRate = SampleRate * 4;
	const uint16_t nPcm = 1, nCh = 2, nAlign = 4, nBits = 16;
	fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
	fwrite(&nFmt, 4, 1, f); fwrite(&nPcm, 2, 1, f); fwrite(&nCh, 2, 1, f); fwrite(&nRate, 4, 1, f);
	fwrite(&nByteRate, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
	fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
	fwrite(Wav.data(), 2, Wav.size(), f);
	fclose(f);
	return true;
}

// One run of the GM sequence on the selected chip; returns the CPU time per second of audio
static double RunSequence(COPLMidi::TChip Chip, const char* pOut)
{
	Wav.clear();
	RenderSeconds = RenderedAudio = 0;
	NonFinite = false;

	COPLMidi Opl(SampleRate);
	Check(Opl.SetChip(Chip), "chip selected");

	printf("1. bank\n");
	Check(Opl.LoadBank(GenMidiDMXOPL3, sizeof(GenMidiDMXOPL3)), "DMXOPL3 GENMIDI.op2 loads");
	Opl.ShortMessage(Msg(0xC0, 0));
	printf("   program 1: '%s'\n", Opl.GetProgramName(0));
	Opl.ShortMessage(Msg(0xC1, 48));
	printf("   program 49: '%s'\n", Opl.GetProgramName(1));

	printf("2. melodic\n");
	for (uint8_t n : {60, 64, 67})
		Opl.ShortMessage(Msg(0x90, n, 100));
	TStats Piano = Render(Opl, 1.0f);
	printf("   piano chord: peak %.3f, rms %.4f, voices %u\n", Piano.Peak, std::sqrt(Piano.SumSq / Piano.Frames), Opl.GetActiveVoices());
	Check(Piano.Peak > 0.02f && Piano.Peak < 1.0f, "piano audible, no clipping");
	for (uint8_t n : {60, 64, 67})
		Opl.ShortMessage(Msg(0x80, n, 0));
	Render(Opl, 0.5f);

	for (uint8_t n : {55, 60, 64})
		Opl.ShortMessage(Msg(0x91, n, 100));
	TStats Strings = Render(Opl, 1.5f);
	printf("   strings: peak %.3f, voices %u\n", Strings.Peak, Opl.GetActiveVoices());
	Check(Strings.Peak > 0.02f && Strings.Peak < 1.0f, "strings audible, no clipping");
	for (uint8_t n : {55, 60, 64})
		Opl.ShortMessage(Msg(0x81, n, 0));
	Render(Opl, 1.0f);

	printf("3. percussion\n");
	float nDrumPeak = 0;
	for (int nBeat = 0; nBeat < 8; ++nBeat)
	{
		Opl.ShortMessage(Msg(0x99, 42, 90)); // closed hi-hat
		if (nBeat % 4 == 0)
			Opl.ShortMessage(Msg(0x99, 36, 120)); // kick
		if (nBeat % 4 == 2)
			Opl.ShortMessage(Msg(0x99, 38, 110)); // snare
		TStats Beat = Render(Opl, 0.25f);
		nDrumPeak = std::fmax(nDrumPeak, Beat.Peak);
		Opl.ShortMessage(Msg(0x89, 42, 0));
		Opl.ShortMessage(Msg(0x89, 36, 0));
		Opl.ShortMessage(Msg(0x89, 38, 0));
	}
	printf("   drums peak %.3f\n", nDrumPeak);
	Check(nDrumPeak > 0.02f && nDrumPeak < 1.0f, "drums audible, no clipping");
	Render(Opl, 0.5f);

	printf("4. pitch bend\n");
	Opl.ShortMessage(Msg(0xC2, 80)); // square lead
	Opl.ShortMessage(Msg(0x92, 69, 100));
	Render(Opl, 0.2f);
	TStats NoBend = Render(Opl, 0.5f);
	Opl.ShortMessage(Msg(0xE2, 0x7F, 0x7F)); // +2 semitones
	TStats Bend = Render(Opl, 0.5f);
	const float nRatio = static_cast<float>(Bend.ZeroCrossings) / NoBend.ZeroCrossings;
	printf("   zero crossings %zu -> %zu (ratio %.3f, expected ~1.122)\n", NoBend.ZeroCrossings, Bend.ZeroCrossings, nRatio);
	Check(nRatio > 1.08f && nRatio < 1.16f, "bend +2 semitones");
	Opl.ShortMessage(Msg(0xE2, 0x00, 0x40));
	Opl.ShortMessage(Msg(0x82, 69, 0));
	Render(Opl, 0.5f);

	printf("5. sustain and release\n");
	Opl.ShortMessage(Msg(0xB0, 64, 127));
	Opl.ShortMessage(Msg(0x90, 72, 100));
	Opl.ShortMessage(Msg(0x80, 72, 0));
	Render(Opl, 0.3f);
	Check(Opl.GetActiveVoices() > 0, "note held by sustain pedal");
	Opl.ShortMessage(Msg(0xB0, 64, 0));
	Check(Opl.GetActiveVoices() == 0, "pedal up releases note");
	Render(Opl, 2.0f);
	Opl.AllNotesOff(true);
	TStats Tail = Render(Opl, 0.3f);
	printf("   tail peak %.5f\n", Tail.Peak);
	Check(Tail.Peak < 0.001f, "silence after release");

	printf("6. voice stealing\n");
	for (uint8_t n = 40; n < 70; ++n)
		Opl.ShortMessage(Msg(0x90, n, 80));
	TStats Many = Render(Opl, 0.5f);
	printf("   30 notes: voices %u, peak %.3f\n", Opl.GetActiveVoices(), Many.Peak);
	Check(Opl.GetActiveVoices() <= COPLMidi::Voices, "at most 18 voices");
	Opl.AllNotesOff(false);
	Render(Opl, 1.0f);

	const double nSpeed = RenderSeconds / RenderedAudio;
	printf("7. speed: %.4f s CPU per s of audio (host)\n", nSpeed);

	printf("8. output\n");
	Check(!NonFinite, "no NaN / Inf");

	if (!WriteWav(pOut))
		Check(false, "WAV written");
	else
		printf("   wrote %s (%.1f s)\n", pOut, Wav.size() / 2.0 / SampleRate);
	return nSpeed;
}

int main(int argc, char** argv)
{
	const char* pDir = argc > 1 ? argv[1] : ".";
	const COPLMidi::TChip Chips[] = {COPLMidi::TChip::YMF262, COPLMidi::TChip::CQM, COPLMidi::TChip::ESFM};
	const char* const Files[] = {"opl3_test.wav", "opl3_cqm_test.wav", "opl3_esfm_test.wav"};
	double Speed[3];

	for (unsigned c = 0; c < 3; ++c)
	{
		printf("=== chip %s ===\n", COPLMidi::GetChipName(Chips[c]));
		char Path[512];
		snprintf(Path, sizeof(Path), "%s/%s", pDir, Files[c]);
		Speed[c] = RunSequence(Chips[c], Path);
	}

	printf("=== 9. chip switch ===\n");
	{
		COPLMidi Opl(SampleRate);
		Opl.LoadBank(GenMidiDMXOPL3, sizeof(GenMidiDMXOPL3));
		Opl.ShortMessage(Msg(0xC0, 19)); // church organ
		Opl.ShortMessage(Msg(0x90, 60, 100));
		Render(Opl, 0.2f);
		Check(Opl.SetChip(COPLMidi::TChip::ESFM), "switch to ESFM");
		Check(Opl.GetActiveVoices() == 0 && Opl.GetProgram(0) == 19, "voices stopped, program kept");
		Opl.ShortMessage(Msg(0x90, 60, 100));
		TStats S = Render(Opl, 0.3f);
		Check(S.Peak > 0.02f && S.Peak < 1.0f, "note plays after the switch");
		Check(Opl.SetChip(COPLMidi::TChip::CQM) && Opl.GetChip() == COPLMidi::TChip::CQM, "switch to CQM");
		Opl.ShortMessage(Msg(0x90, 64, 100));
		S = Render(Opl, 0.3f);
		Check(S.Peak > 0.02f && S.Peak < 1.0f, "note plays after the second switch");
	}

	printf("Speed relative to ymfm OPL3: CQM %.2fx, ESFM %.2fx\n", Speed[1] / Speed[0], Speed[2] / Speed[0]);
	printf("%s (%d failures)\n", Failures ? "CHYBA" : "OK", Failures);
	return Failures ? 1 : 0;
}
