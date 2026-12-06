//
// demo_minisynth.cpp - ACRSynth sound demo: MiniSynth (MiniSynth Pi modules),
// the 6 example patches, the default patch and 3 controller variations.
//
// Usage: demo_minisynth <out base path> <patch directory>
//

#include "demo_common.h"

#include "synth/minisynth/minisynthcore.h"

class CMiniSynthDemo : public IDemoSynth
{
public:
	bool Init(const char* pDir) { return m_Core.Initialize(8, pDir, nullptr); }

	void Midi(uint32_t nMessage) override
	{
		const uint8_t s = nMessage & 0xF0, d1 = (nMessage >> 8) & 0x7F, d2 = (nMessage >> 16) & 0x7F;
		if (s == 0x90)
			m_Core.NoteOn(d1, d2);
		else if (s == 0x80)
			m_Core.NoteOff(d1);
		else if (s == 0xB0)
			m_Core.ControlChange(d1, d2);
		else if (s == 0xC0)
			m_Core.ProgramChange(d1);
	}

	void Render(float* pStereo, size_t nFrames) override { m_Core.Render(pStereo, nFrames); }
	const char* Name() const { return m_Core.GetPatchName(); }

private:
	CMiniSynthCore m_Core;
};

int main(int argc, char** argv)
{
	if (argc < 3)
		return 2;
	printf("MiniSynth (MiniSynth Pi)\n");
	CMiniSynthDemo Synth;
	if (!Synth.Init(argv[2]))
		return 1;
	CDemo Demo(Synth, 0.5f); // [minisynth] gain = 0.5

	for (int nPatch : {0, 2, 3, 4, 5, 6, 1})
	{
		Synth.Midi(DemoMsg(0xC0, nPatch));
		const char* pName = Synth.Name();
		Demo.Track("P" + std::to_string(nPatch) + " " + (*pName ? pName : "(výchozí parametry)"));
		Demo.Phrase(0, 100, 0);
	}

	// Controller variations on the example patches
	Synth.Midi(DemoMsg(0xC0, 2));
	Synth.Midi(DemoMsg(0xB0, 74, 30));
	Synth.Midi(DemoMsg(0xB0, 71, 110));
	Demo.Track("P2 CHIPTUNE80 + CC 74 cutoff 30, CC 71 rezonance 110");
	Demo.Phrase(0, 100, -12);

	Synth.Midi(DemoMsg(0xC0, 5));
	Synth.Midi(DemoMsg(0xB0, 94, 127));
	Demo.Track("P5 STRNG-MACH + CC 94 rozladění 127");
	Demo.Phrase(0, 100, 0);

	Synth.Midi(DemoMsg(0xC0, 3));
	Synth.Midi(DemoMsg(0xB0, 91, 100));
	Demo.Track("P3 POLY-BRASS + CC 91 dozvuk 100");
	Demo.Phrase(0, 100, 0);
	Demo.Seconds(1.5f);

	return Demo.Write(argv[1]) ? 0 : 1;
}
