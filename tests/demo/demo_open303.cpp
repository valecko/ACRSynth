//
// demo_open303.cpp - ACRSynth sound demo: Open303 (TB-303), the 6 built-in
// presets and 4 variations (slides, filter sweep, resonance, square wave).
//
// Usage: demo_open303 <out base path>
//

#include "demo_common.h"

#include "synth/open303/open303core.h"

class COpen303Demo : public IDemoSynth
{
public:
	COpen303Demo() : m_Core(DemoSampleRate) {}
	void Midi(uint32_t nMessage) override { m_Core.ShortMessage(nMessage); }
	void Render(float* pStereo, size_t nFrames) override { m_Core.Render(pStereo, nFrames); }
	const char* Name() const { return m_Core.GetPresetName(); }

private:
	COpen303Core m_Core;
};

int main(int argc, char** argv)
{
	if (argc < 2)
		return 2;
	printf("Open303\n");
	COpen303Demo Synth;
	CDemo Demo(Synth, 1.0f); // [open303] gain = 1.0

	for (unsigned nPreset = 0; nPreset < COpen303Core::PresetCount; ++nPreset)
	{
		Synth.Midi(DemoMsg(0xC0, nPreset));
		Demo.Track("Preset " + std::to_string(nPreset + 1) + " " + Synth.Name());
		Demo.BassLine(0, false);
	}

	Synth.Midi(DemoMsg(0xC0, 1));
	Demo.Track("Acid Squelch se slidy (legato)");
	Demo.BassLine(0, true);

	Synth.Midi(DemoMsg(0xC0, 0));
	Demo.Track("Classic: cutoff (CC 74) roste během linky");
	for (int nStep = 0; nStep < 4; ++nStep)
	{
		Synth.Midi(DemoMsg(0xB0, 74, nStep * 40));
		for (int n : {36, 48, 36, 43})
		{
			Synth.Midi(DemoMsg(0x90, n, n == 36 ? 127 : 85));
			Demo.Seconds(0.07f);
			Synth.Midi(DemoMsg(0x80, n));
			Demo.Seconds(0.05f);
		}
	}
	Demo.Seconds(0.8f);

	Synth.Midi(DemoMsg(0xC0, 0));
	Synth.Midi(DemoMsg(0xB0, 71, 120));
	Synth.Midi(DemoMsg(0xB0, 12, 110));
	Demo.Track("Classic: rezonance 120 (CC 71), env mod 110 (CC 12)");
	Demo.BassLine(0, true);

	Synth.Midi(DemoMsg(0xC0, 0));
	Synth.Midi(DemoMsg(0xB0, 70, 127));
	Demo.Track("Classic: čtvercová vlna (CC 70 = 127)");
	Demo.BassLine(0, false);

	return Demo.Write(argv[1]) ? 0 : 1;
}
