//
// enginehost.h
//
// ACRMidiPlayer: vytváří a inicializuje vždy jen JEDEN z enginů pro General MIDI
// (ACRSynth je vytváří všechny najednou, win/hat.cpp) a umí ho vyměnit za jiný.
// Engine, který se nepodařilo inicializovat (chybí ROM, banka), zůstává v seznamu:
// GetSynth() vrací nullptr a GetError() / GetNeed() říkají proč a co nahrát.
// Bez závislosti na platformě (Circle nahrazuje win/shim, soubory FatFs shim).
//
// Vše se volá z jednoho vlákna (stejného jako CMIDIPlayer a Render).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _player_enginehost_h
#define _player_enginehost_h

#include <circle/types.h>

#include "config.h"
#include "synth/synth.h"

class CSynthBase;

class CEngineHost
{
public:
	CEngineHost();
	~CEngineHost();
	CEngineHost(const CEngineHost&) = delete;
	CEngineHost& operator=(const CEngineHost&) = delete;

	// Načte mt32-pi.cfg z kořenové složky (ACR_SetRootDirectory); bez souboru
	// platí výchozí hodnoty. Engine se vytvoří až v Select().
	void Initialize();

	static unsigned GetCount();
	static const char* GetName(unsigned nIndex);
	static TSynth GetID(unsigned nIndex);

	// Zruší aktuální engine a vytvoří jiný; false = není dostupný (GetError)
	bool Select(unsigned nIndex);
	unsigned GetIndex() const { return m_nIndex; }
	CSynthBase* GetSynth() const { return m_pSynth; }
	const char* GetName() const { return GetName(m_nIndex); }
	const char* GetError() const { return m_pError; } // nullptr = engine běží
	const char* GetNeed() const { return m_pNeed; }   // co a kam nahrát

	// Další / předchozí varianta enginu (banka, SoundFont, sada ROM); u enginu se
	// skupinami (SoundFont: podsložky soundfonts/) po poslední variantě další
	// skupina. false = engine varianty nemá nebo se nic nezměnilo.
	bool StepVariant(int nDelta);

	unsigned GetSampleRate() const { return m_Config.AudioSampleRate; }
	void SetMasterVolume(int nVolume); // 0-100
	int GetMasterVolume() const { return m_nMasterVolume; }

private:
	CSynthBase* Create(TSynth Synth) const;

	CConfig m_Config;
	CSynthBase* m_pSynth;
	unsigned m_nIndex;
	const char* m_pError;
	const char* m_pNeed;
	int m_nMasterVolume;
};

#endif
