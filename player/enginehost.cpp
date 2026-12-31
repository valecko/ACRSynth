//
// enginehost.cpp
//
// ACRMidiPlayer: jeden engine pro General MIDI najednou (viz enginehost.h).
// Vytváření enginů a jejich nastavení z mt32-pi.cfg odpovídá win/hat.cpp.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "enginehost.h"

#include <circle/logger.h>

#include "synth/amysynth.h"
#include "synth/audiopcisynth.h"
#include "synth/awe32synth.h"
#include "synth/gussynth.h"
#include "synth/gz70spsynth.h"
#include "synth/mt32synth.h"
#include "synth/opl3synth.h"
#include "synth/opl4synth.h"
#include "synth/sc55synth.h"
#include "synth/sc88synth.h"
#include "synth/snessynth.h"
#include "synth/soundfontsynth.h"
#include "synth/soundscapesynth.h"
#include "synth/synthbase.h"
#include "synth/tg100synth.h"
#include "synth/xgsynth.h"
#ifdef ACRSYNTH_JV880
#include "synth/jv880synth.h"
#endif

LOGMODULE("enginehost");

namespace
{
	struct TEngine
	{
		TSynth ID;
		const char* pName;
		const char* pNeed; // co nahrát, když Initialize() selže
	};

	// Pořadí výběru klávesou E: nejdřív General MIDI / GS / XG, pak enginy navíc
	const TEngine Engines[] = {
		{TSynth::SoundFont, "SoundFont", "copy .sf2 files to soundfonts/"},
		{TSynth::OPL3, "OPL3", "see ACRMidiPlayer.log"},
		{TSynth::OPL4, "OPL4", "copy yrw801.rom to opl4/"},
		{TSynth::SC55, "SC-55", "copy SC-55 ROMs to sc55/"},
		{TSynth::SC88, "SC-88", "copy SC-88 ROMs to sc88/"},
		{TSynth::XG, "XG", "copy XG ROMs to xg/"},
		{TSynth::TG100, "TG100", "copy TG100 ROMs to tg100/"},
		{TSynth::AWE32, "AWE32", "copy .sf2 or AWE32.RAW to awe32/"},
		{TSynth::GUS, "GUS", "copy .pat files and the .cfg to gus/"},
		{TSynth::AudioPCI, "AudioPCI", "copy .ecw banks to audiopci/"},
		{TSynth::GZ70SP, "GZ-70SP", "copy romsxgm.bin to gz70sp/"},
		{TSynth::SoundScape, "SoundScape", "copy the ROM to soundscape/"},
		{TSynth::SNES, "SNES", "copy .sf2 files to snes/"},
		{TSynth::MT32, "MT-32", "copy MT-32 ROMs to mt32/"},
		{TSynth::Amy, "AMY", "see ACRMidiPlayer.log"},
		{TSynth::JV880, "JV-880", "copy JV-880 ROMs to jv880/"},
	};
	constexpr unsigned EngineCount = sizeof(Engines) / sizeof(Engines[0]);
}

CEngineHost::CEngineHost()
	: m_pSynth(nullptr),
	  m_nIndex(0),
	  m_pError("No engine selected"),
	  m_pNeed(nullptr),
	  m_nMasterVolume(100)
{
}

CEngineHost::~CEngineHost()
{
	delete m_pSynth;
}

void CEngineHost::Initialize()
{
	if (!m_Config.Initialize("mt32-pi.cfg"))
		LOGWARN("mt32-pi.cfg not found or invalid; using defaults");
}

unsigned CEngineHost::GetCount()
{
	return EngineCount;
}

const char* CEngineHost::GetName(unsigned nIndex)
{
	return nIndex < EngineCount ? Engines[nIndex].pName : "";
}

TSynth CEngineHost::GetID(unsigned nIndex)
{
	return Engines[nIndex < EngineCount ? nIndex : 0].ID;
}

CSynthBase* CEngineHost::Create(TSynth Synth) const
{
	const unsigned nRate = m_Config.AudioSampleRate;
	switch (Synth)
	{
		case TSynth::MT32:
		{
			CMT32Synth* const pSynth = new CMT32Synth(nRate, m_Config.MT32EmuGain, m_Config.MT32EmuReverbGain, m_Config.MT32EmuResamplerQuality);
			return pSynth;
		}
		case TSynth::SoundFont: return new CSoundFontSynth(nRate);
		case TSynth::OPL3: return new COPL3Synth(nRate);
		case TSynth::OPL4: return new COPL4Synth(nRate);
		case TSynth::SC55: return new CSC55Synth(nRate);
		case TSynth::SC88: return new CSC88Synth(nRate);
		case TSynth::XG: return new CXGSynth(nRate);
		case TSynth::TG100: return new CTG100Synth(nRate);
		case TSynth::AWE32: return new CAwe32Synth(nRate);
		case TSynth::GUS: return new CGusSynth(nRate);
		case TSynth::AudioPCI: return new CAudioPCISynth(nRate);
		case TSynth::GZ70SP: return new CGZ70SPSynth(nRate);
		case TSynth::SoundScape: return new CSoundScapeSynth(nRate);
		case TSynth::SNES: return new CSnesSynth(nRate);
		case TSynth::Amy: return new CAmySynth(nRate);
#ifdef ACRSYNTH_JV880
		case TSynth::JV880: return new CJV880Synth(nRate);
#endif
		default: return nullptr;
	}
}

bool CEngineHost::Select(unsigned nIndex)
{
	if (nIndex >= EngineCount)
		return false;

	// Starý engine pryč dřív, než nový alokuje paměť (emulace přístrojů mají
	// desítky MB)
	delete m_pSynth;
	m_pSynth = nullptr;
	m_nIndex = nIndex;
	m_pError = nullptr;
	m_pNeed = nullptr;

	const TEngine& Engine = Engines[nIndex];
	CSynthBase* const pSynth = Create(Engine.ID);
	if (!pSynth)
	{
		m_pError = "Not in this build";
		m_pNeed = "needs a build with JV880=1";
		return false;
	}

	LOGNOTE("Initializing %s", Engine.pName);
	if (!pSynth->Initialize())
	{
		LOGWARN("%s init failed", Engine.pName);
		// Důvod je řetězcový literál enginu: platí i po jeho smazání
		m_pError = pSynth->GetInitError() ? pSynth->GetInitError() : "Initialization failed";
		m_pNeed = Engine.pNeed;
		delete pSynth;
		return false;
	}

	if (Engine.ID == TSynth::MT32)
	{
		CMT32Synth* const pMT32 = static_cast<CMT32Synth*>(pSynth);
		if (m_Config.MT32EmuMIDIChannels == CMT32Synth::TMIDIChannels::Alternate)
			pMT32->SetMIDIChannels(m_Config.MT32EmuMIDIChannels);
		pMT32->SetReversedStereo(m_Config.MT32EmuReversedStereo);
	}

	pSynth->SetMasterVolume(static_cast<u8>(m_nMasterVolume));
	m_pSynth = pSynth;
	return true;
}

bool CEngineHost::StepVariant(int nDelta)
{
	if (!m_pSynth)
		return false;

	const size_t nCount = m_pSynth->GetVariantCount();
	const size_t nIndex = m_pSynth->GetVariantIndex();
	const int nGroup = m_pSynth->GetGroupIndex();
	if (nCount == 0)
		return false;

	if (nDelta > 0 && nIndex + 1 < nCount)
		return m_pSynth->SetVariant(nIndex + 1);
	if (nDelta < 0 && nIndex > 0)
		return m_pSynth->SetVariant(nIndex - 1);

	// Konec seznamu: další skupina (za poslední zase první), bez skupin dokola
	if (nDelta > 0 && nGroup >= 0)
	{
		if (m_pSynth->SetGroup(static_cast<size_t>(nGroup) + 1))
			return true;
		if (nGroup > 0)
			return m_pSynth->SetGroup(0) && (m_pSynth->GetVariantIndex() == 0 || m_pSynth->SetVariant(0));
	}
	if (nCount < 2)
		return false;
	return m_pSynth->SetVariant(nDelta > 0 ? 0 : nCount - 1);
}

void CEngineHost::SetMasterVolume(int nVolume)
{
	m_nMasterVolume = nVolume < 0 ? 0 : nVolume > 100 ? 100 : nVolume;
	if (m_pSynth)
		m_pSynth->SetMasterVolume(static_cast<u8>(m_nMasterVolume));
}
