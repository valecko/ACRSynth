//
// demo_opl3.cpp - ACRSynth sound demo: OPL3 (ymfm + built-in DMXOPL3 bank),
// 9 General MIDI instruments and the drum kit.
//
// Usage: demo_opl3 <out base path>
//

#include "demo_common.h"

#include "synth/opl3/genmidi_dmxopl3.h"
#include "synth/opl3/oplmidi.h"

class COPL3Demo : public IDemoSynth
{
public:
	COPL3Demo() : m_Opl(DemoSampleRate) { m_Opl.LoadBank(GenMidiDMXOPL3, sizeof(GenMidiDMXOPL3)); }
	void Midi(uint32_t nMessage) override { m_Opl.ShortMessage(nMessage); }
	void Render(float* pStereo, size_t nFrames) override { m_Opl.Render(pStereo, nFrames); }
	const char* Name(uint8_t nChannel) const { return m_Opl.GetProgramName(nChannel); }

private:
	COPLMidi m_Opl;
};

int main(int argc, char** argv)
{
	if (argc < 2)
		return 2;
	printf("OPL3 (ymfm)\n");
	COPL3Demo Synth;
	CDemo Demo(Synth, 1.0f); // [opl3] gain = 1.0

	// General MIDI names (some DMXOPL3 instruments have an empty name in the bank)
	struct TSound { int Program, Transpose; const char* Name; } Sounds[] = {
		{0, 0, "Acoustic Grand Piano"}, {4, 0, "Electric Piano 1"},   {16, 0, "Drawbar Organ"},
		{24, 0, "Nylon Guitar"},        {33, -24, "Finger Bass"},     {48, 0, "String Ensemble 1"},
		{61, 0, "Brass Section"},       {80, 0, "Square Lead"},       {88, 0, "New Age Pad"},
	};
	for (const TSound& s : Sounds)
	{
		Synth.Midi(DemoMsg(0xC0, s.Program));
		Demo.Track("GM " + std::to_string(s.Program + 1) + " " + s.Name);
		Demo.Phrase(0, 100, s.Transpose);
	}

	Demo.Track("Bicí (kanál 10)");
	Demo.Beat(9);

	return Demo.Write(argv[1]) ? 0 : 1;
}
