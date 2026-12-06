//
// demo_amy.cpp - ACRSynth sound demo: AMY, 5 Juno-6 patches (channel 1),
// 4 DX7 patches (channel 2) and the GM drums (channel 10).
//
// Usage: demo_amy <out base path>
//

#include "demo_common.h"

#include "synth/amy/amycore.h"

class CAmyDemo : public IDemoSynth
{
public:
	CAmyDemo() : m_Core(DemoSampleRate) { m_Core.Initialize(6, 6); }
	void Midi(uint32_t nMessage) override { m_Core.ShortMessage(nMessage); }
	void Render(float* pStereo, size_t nFrames) override { m_Core.Render(pStereo, nFrames); }

private:
	CAmyCore m_Core;
};

int main(int argc, char** argv)
{
	if (argc < 2)
		return 2;
	printf("AMY\n");
	CAmyDemo Synth;
	CDemo Demo(Synth, 1.0f); // [amy] gain = 1.0
	Demo.Seconds(0.2f);

	for (int nPatch : {0, 5, 10, 20, 50})
	{
		Synth.Midi(DemoMsg(0xC0, nPatch));
		Demo.Seconds(0.15f); // AMY loads the patch before notes are heard
		Demo.Track("Juno-6 patch " + std::to_string(nPatch) + " (kanál 1)");
		Demo.Phrase(0, 100, 0);
	}

	for (int nPatch : {0, 5, 10, 20})
	{
		Synth.Midi(DemoMsg(0xC1, nPatch));
		Demo.Seconds(0.15f);
		Demo.Track("DX7 patch " + std::to_string(nPatch) + " (kanál 2)");
		Demo.Phrase(1, 100, 0);
	}

	Demo.Track("GM bicí (kanál 10)");
	Demo.Beat(9);

	return Demo.Write(argv[1]) ? 0 : 1;
}
