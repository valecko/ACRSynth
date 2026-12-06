//
// demo_plaits.cpp - ACRSynth sound demo: Plaits, 12 of the 24 synthesis models
// (4 voices, like [plaits] polyphony = 4).
//
// Usage: demo_plaits <out base path>
//

#include "demo_common.h"

#include "synth/plaits/plaitscore.h"

class CPlaitsDemo : public IDemoSynth
{
public:
	CPlaitsDemo() { m_Core.Initialize(4); }
	void Midi(uint32_t nMessage) override { m_Core.ShortMessage(nMessage); }
	void Render(float* pStereo, size_t nFrames) override { m_Core.Render(pStereo, nFrames); }

private:
	CPlaitsCore m_Core;
};

int main(int argc, char** argv)
{
	if (argc < 2)
		return 2;
	printf("Plaits\n");
	CPlaitsDemo Synth;
	CDemo Demo(Synth, 1.0f); // [plaits] gain = 1.0

	struct TSound { int Model, Harmonics, Timbre, Morph, Transpose; } Sounds[] = {
		{0, 64, 70, 60, 0},   // VA + VCF
		{1, 50, 80, 40, 0},   // phase distortion
		{2, 20, 64, 64, 0},   // six-op FM bank 1
		{5, 64, 64, 80, 0},   // wave terrain
		{6, 40, 64, 64, 0},   // string machine
		{7, 30, 64, 64, 0},   // chiptune
		{9, 64, 90, 64, 0},   // waveshaping
		{11, 64, 64, 64, 0},  // granular
		{14, 64, 64, 64, -12}, // chords
		{15, 30, 64, 40, -12}, // speech
		{19, 64, 64, 80, 0},  // string (Karplus-Strong)
		{20, 64, 64, 64, 0},  // modal resonator
	};

	for (const TSound& s : Sounds)
	{
		Synth.Midi(DemoMsg(0xC0, s.Model));
		Synth.Midi(DemoMsg(0xB0, 70, s.Harmonics));
		Synth.Midi(DemoMsg(0xB0, 74, s.Timbre));
		Synth.Midi(DemoMsg(0xB0, 71, s.Morph));
		Synth.Midi(DemoMsg(0xB0, 72, 80)); // decay / release
		Demo.Track("Model " + std::to_string(s.Model + 1) + " " + CPlaitsCore::GetEngineName(s.Model));
		Demo.Phrase(0, 100, s.Transpose);
	}

	// Drum models one after another (the model is shared by all voices, so it is
	// not switched while a previous hit still rings)
	Demo.Track("Modely 22-24: kick, snare, hi-hat (velocity střídavě 120 / 70)");
	const int DrumNotes[3] = {36, 50, 72};
	for (int nModel = 21; nModel <= 23; ++nModel)
	{
		Synth.Midi(DemoMsg(0xC0, nModel));
		for (int nHit = 0; nHit < 8; ++nHit)
		{
			const int nNote = DrumNotes[nModel - 21];
			Synth.Midi(DemoMsg(0x90, nNote, nHit % 2 ? 70 : 120));
			Demo.Seconds(0.15f);
			Synth.Midi(DemoMsg(0x80, nNote));
		}
		Demo.Seconds(0.5f);
	}

	return Demo.Write(argv[1]) ? 0 : 1;
}
