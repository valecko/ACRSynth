//
// demo_hammond.cpp - ACRSynth sound demo: Hammond (setBfree), 10 registrations
// from sdcard/hammond/default.pgm with the CC mapping of sdcard/hammond/default.cfg,
// set up like CHammondSynth (src/synth/hammondsynth.cpp).
//
// Usage: demo_hammond <out base path> <default.cfg> <default.pgm>
//

#include "demo_common.h"

#include <cstdlib>

extern "C"
{
#include "global_inst.h"
#include "cfgParser.h"
#include "main.h"
#include "midi.h"
#include "overdrive.h"
#include "pgmParser.h"
#include "program.h"
#include "reverb.h"
#include "state.h"
#include "tonegen.h"
#include "vibrato.h"
#include "whirl.h"

double SampleRateD = 48000.0;
int mainConfig(ConfigContext* cfg) { return 0; }
const ConfigDoc* mainDoc() { return nullptr; }
}

class CHammondDemo : public IDemoSynth
{
public:
	CHammondDemo(const char* pCfg, const char* pPgm)
	{
		b_instance* p = m_pInst = static_cast<b_instance*>(calloc(1, sizeof(b_instance)));
		p->state = allocRunningConfig();
		p->progs = allocProgs();
		p->reverb = allocReverb();
		p->whirl = allocWhirl();
		p->midicfg = allocMidiCfg(p->state);
		p->synth = allocTonegen();
		p->preamp = allocPreamp();
		initControllerTable(p->midicfg);
		midiPrimeControllerMapping(p->midicfg);
		evaluateConfigKeyValue(p, "midi.upper.channel", "1");
		evaluateConfigKeyValue(p, "midi.lower.channel", "2");
		evaluateConfigKeyValue(p, "midi.pedals.channel", "3");
		if (parseConfigurationFile(p, pCfg))
			printf("  warning: errors in %s\n", pCfg);
		if (loadProgrammeFile(p->progs, const_cast<char*>(pPgm)))
			printf("  warning: errors in %s\n", pPgm);
		initToneGenerator(p->synth, p->midicfg);
		initVibrato(p->synth, p->midicfg);
		initPreamp(p->preamp, p->midicfg);
		initReverb(p->reverb, p->midicfg, SampleRateD);
		initWhirl(p->whirl, p->midicfg, SampleRateD);
		initRunningConfig(p->state, p->midicfg);
		initMidiTables(p->midicfg);
		unsigned int Drawbars[9] = {8, 8, 6, 0, 0, 0, 0, 0, 0};
		setDrawBars(p, 0, Drawbars);
	}

	void Midi(uint32_t nMessage) override
	{
		uint8_t m[3] = {uint8_t(nMessage), uint8_t(nMessage >> 8), uint8_t(nMessage >> 16)};
		parse_raw_midi_data(m_pInst, m, (m[0] & 0xF0) == 0xC0 ? 2 : 3);
	}

	void Render(float* pStereo, size_t nFrames) override
	{
		for (size_t i = 0; i < nFrames; ++i)
		{
			if (m_nPos >= BUFFER_SIZE_SAMPLES)
			{
				oscGenerateFragment(m_pInst->synth, m_A, BUFFER_SIZE_SAMPLES);
				preamp(m_pInst->preamp, m_A, m_B, BUFFER_SIZE_SAMPLES);
				reverb(m_pInst->reverb, m_B, m_C, BUFFER_SIZE_SAMPLES);
				whirlProc3(m_pInst->whirl, m_C, m_L, m_R, m_D[0], m_D[1], BUFFER_SIZE_SAMPLES);
				m_nPos = 0;
			}
			pStereo[i * 2] = m_L[m_nPos];
			pStereo[i * 2 + 1] = m_R[m_nPos];
			++m_nPos;
		}
	}

private:
	b_instance* m_pInst;
	float m_A[BUFFER_SIZE_SAMPLES], m_B[BUFFER_SIZE_SAMPLES], m_C[BUFFER_SIZE_SAMPLES];
	float m_L[BUFFER_SIZE_SAMPLES], m_R[BUFFER_SIZE_SAMPLES], m_D[2][BUFFER_SIZE_SAMPLES];
	size_t m_nPos = BUFFER_SIZE_SAMPLES;
};

int main(int argc, char** argv)
{
	if (argc < 4)
		return 2;
	printf("Hammond (setBfree)\n");
	CHammondDemo Synth(argv[2], argv[3]);
	CDemo Demo(Synth, 0.5f); // [hammond] gain = 0.5

	struct TSound { int Program; bool LeslieFast; const char* Name; } Sounds[] = {
		{1, false, "Jazz 1 all (888, perkuse 3rd, vibrato C3, overdrive)"},
		{5, false, "Standard B (88 8000 000)"},
		{7, false, "Gospel (88 8000 008)"},
		{9, false, "Blues 2 (88 5324 588)"},
		{11, false, "Brian Auger (perkuse 3rd, vibrato C3)"},
		{15, false, "Booker T Jones (perkuse 2nd)"},
		{17, false, "Procol Harum (80 0808 000)"},
		{19, true, "Steve Winwood (84 8848 448), Leslie rychle (CC 1)"},
		{104, true, "Jimmy Smith, Leslie rychle (CC 1)"},
		{108, false, "Paul Shaffer (plná táhla, Leslie tremolo)"},
	};

	for (const TSound& s : Sounds)
	{
		Demo.Midi(DemoMsg(0xB0, 1, s.LeslieFast ? 127 : 0)); // Leslie slow / fast
		Demo.Midi(DemoMsg(0xC0, s.Program - 1));             // program change 0 = programme 1
		Demo.Track(std::to_string(s.Program) + " " + s.Name);
		Demo.Phrase(0, 100, 0);
	}
	return Demo.Write(argv[1]) ? 0 : 1;
}
