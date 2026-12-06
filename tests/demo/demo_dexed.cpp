//
// demo_dexed.cpp - ACRSynth sound demo: DX7 (Synth_Dexed), 10 voices from the
// factory banks in Synth_Dexed's Banks example (local demo only: the banks are
// not distributed with ACRSynth), loaded like CDexedSynth::SelectVoice.
//
// Usage: demo_dexed <out base path>
//

#include "demo_common.h"

#include "dexed.h"

#define PROGMEM
#include "banks.h"

class CDexedEngine : public Dexed
{
public:
	CDexedEngine() : Dexed(16, DemoSampleRate) {}
	using Dexed::getSamples;
	void LoadVoice(uint8_t* pData)
	{
		loadVoiceParameters(pData);
		lfo.reset(data + 137);
		refreshVoice = false;
	}
};

class CDexedDemo : public IDemoSynth
{
public:
	CDexedDemo()
	{
		m_Dx.setEngineType(MKI);
		m_Dx.setPBController(2, 0);
		m_Dx.setMWController(99, 1, 0);
		m_Dx.setTranspose(24);
		m_Dx.setGain(1.0f);
		m_Dx.setCompressor(false);
		m_Dx.activate();
	}

	void Select(int nBank, int nVoice)
	{
		uint8_t Unpacked[156];
		m_Dx.decodeVoice(Unpacked, progmem_bank[nBank][nVoice]);
		m_Dx.LoadVoice(Unpacked);
		m_Dx.setOPAll(0x3F);
	}

	void Midi(uint32_t nMessage) override
	{
		const uint8_t s = nMessage & 0xF0, d1 = (nMessage >> 8) & 0x7F, d2 = (nMessage >> 16) & 0x7F;
		if (s == 0x90 && d2)
			m_Dx.keydown(d1, d2);
		else if (s == 0x80 || s == 0x90)
			m_Dx.keyup(d1);
	}

	void Render(float* pStereo, size_t nFrames) override
	{
		for (size_t i = 0; i < nFrames; ++i)
		{
			if (m_nPos >= 128)
			{
				m_Dx.getSamples(m_Buffer, 128);
				m_nPos = 0;
			}
			pStereo[i * 2] = pStereo[i * 2 + 1] = m_Buffer[m_nPos++];
		}
	}

private:
	CDexedEngine m_Dx;
	float m_Buffer[128];
	size_t m_nPos = 128;
};

int main(int argc, char** argv)
{
	if (argc < 2)
		return 2;
	printf("DX7 (Synth_Dexed)\n");
	CDexedDemo Synth;
	CDemo Demo(Synth, 0.5f); // [dexed] gain = 0.5

	// Banks in banks.h: 0 RitCh1, 1 RitCh2, 2 rom1a, 3 rom1b, 4 rom2a, 5 rom2b, ...
	struct TSound { int Bank, Voice, Transpose; const char* Name; } Sounds[] = {
		{2, 10, 0, "E.PIANO 1 (rom1a 11)"},     {2, 0, 0, "BRASS 1 (rom1a 1)"},      {2, 14, -24, "BASS 1 (rom1a 15)"},
		{2, 25, 0, "TUB BELLS (rom1a 26)"},     {2, 21, 0, "MARIMBA (rom1a 22)"},    {4, 3, 0, "CLARINET (rom2a 4)"},
		{2, 3, 0, "STRINGS 1 (rom1a 4)"},       {5, 0, 0, "SYN-LEAD 2 (rom2b 1)"},   {2, 16, 0, "E.ORGAN 1 (rom1a 17)"},
		{0, 0, 0, "FM-Rhodes (RitCh1 1)"},
	};

	for (const TSound& s : Sounds)
	{
		Synth.Select(s.Bank, s.Voice);
		Demo.Track(s.Name);
		Demo.Phrase(0, 100, s.Transpose);
	}
	return Demo.Write(argv[1]) ? 0 : 1;
}
