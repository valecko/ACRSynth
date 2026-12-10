//
// trace_alloc.cpp
//
// ACRSynth: diagnostika enginu Bristol – kdo alokuje paměť po Initialize().
// Překládá tests/bristol/trace_alloc.sh: kopie bristolhost.c, ve které bristolmalloc()
// vypíše velikost a návratovou adresu, když je nastavené hostTrace. Skript adresy
// převede addr2line na soubor a řádek převzatého kódu.
//
// Projde všechny varianty a presety (nota, render, all notes off). Prázdný výpis =
// engine po startu nealokuje (totéž hlídá bristol_test, jen bez místa původu).
//

#include <cstdio>

#include "synth/bristol/bristolcore.h"

extern "C" int hostTrace;

int main()
{
	CBristolCore Core(48000);
	Core.Initialize(8);
	hostTrace = 1;

	static float Buffer[256 * 2];
	for (unsigned v = 0; v < Core.GetVariantCount(); ++v)
	{
		Core.SetVariant(v);
		for (unsigned p = 0; p < Core.GetPresetCount(); ++p)
		{
			Core.SetPreset(p);
			for (unsigned n = 0; n < 8; ++n)
				Core.ShortMessage(0x640090 | ((48 + n * 5) << 8));
			for (unsigned i = 0; i < 20; ++i)
				Core.Render(Buffer, 256);
			Core.AllNotesOff();
			for (unsigned i = 0; i < 5; ++i)
				Core.Render(Buffer, 256);
		}
	}
	return 0;
}
