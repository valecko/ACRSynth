//
// faustdsp.h
//
// ACRSynth: minimální rozhraní pro C++ generovaný kompilátorem Faust (bez
// architektury Faustu): základní třída CFaustDsp (přepínač -scn), UI pro nalezení
// parametrů podle názvu a Meta. Generované třídy jsou v src/synth/faust/gen/
// (tests/faust/generate.sh), jejich továrny v faustgen.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _faustdsp_h
#define _faustdsp_h

#ifndef FAUSTFLOAT
#define FAUSTFLOAT float
#endif

class CFaustUI;
class CFaustMeta;

class CFaustDsp
{
public:
	virtual ~CFaustDsp() = default;

	virtual int getNumInputs() = 0;
	virtual int getNumOutputs() = 0;
	virtual void buildUserInterface(CFaustUI* pUI) = 0;
	virtual void init(int nSampleRate) = 0;
	virtual void instanceClear() = 0;
	virtual void compute(int nCount, FAUSTFLOAT** ppInputs, FAUSTFLOAT** ppOutputs) = 0;
};

// Sběr prvků UI: generovaný kód volá add…(label, zone, …); potomek si zapamatuje
// ukazatele na hodnoty (zone) podle názvu
class CFaustUI
{
public:
	virtual ~CFaustUI() = default;

	// Prvky s hodnotou: tlačítko, přepínač, posuvníky, číselné pole
	virtual void AddZone(const char* pLabel, FAUSTFLOAT* pZone, FAUSTFLOAT nInit, FAUSTFLOAT nMin, FAUSTFLOAT nMax) = 0;

	// Rozhraní generovaného kódu (Faust UI)
	void openTabBox(const char*) {}
	void openHorizontalBox(const char*) {}
	void openVerticalBox(const char*) {}
	void closeBox() {}
	void addButton(const char* pLabel, FAUSTFLOAT* pZone) { AddZone(pLabel, pZone, 0, 0, 1); }
	void addCheckButton(const char* pLabel, FAUSTFLOAT* pZone) { AddZone(pLabel, pZone, 0, 0, 1); }
	void addVerticalSlider(const char* pLabel, FAUSTFLOAT* pZone, FAUSTFLOAT nInit, FAUSTFLOAT nMin, FAUSTFLOAT nMax, FAUSTFLOAT)
	{
		AddZone(pLabel, pZone, nInit, nMin, nMax);
	}
	void addHorizontalSlider(const char* pLabel, FAUSTFLOAT* pZone, FAUSTFLOAT nInit, FAUSTFLOAT nMin, FAUSTFLOAT nMax, FAUSTFLOAT)
	{
		AddZone(pLabel, pZone, nInit, nMin, nMax);
	}
	void addNumEntry(const char* pLabel, FAUSTFLOAT* pZone, FAUSTFLOAT nInit, FAUSTFLOAT nMin, FAUSTFLOAT nMax, FAUSTFLOAT)
	{
		AddZone(pLabel, pZone, nInit, nMin, nMax);
	}
	void addHorizontalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) {}
	void addVerticalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) {}
	void declare(FAUSTFLOAT*, const char*, const char*) {}
};

// Metadata (name, license, …) se nepoužívají
class CFaustMeta
{
public:
	void declare(const char*, const char*) {}
};

#endif
