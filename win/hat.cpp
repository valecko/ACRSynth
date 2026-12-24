//
// hat.cpp – ACRSynth for Windows: engine side of the emulated Raspberry Pi + MT32 hat.
//
// Uses the unchanged mt32-pi / ACRSynth classes: CConfig (mt32-pi.cfg), the engine
// wrappers (CMT32Synth, CHammondSynth, CDexedSynth, ...), CUserInterface and the
// SSD1306 OLED driver, whose I2C output is decoded here into a pixel image. The
// device logic (engine order, buttons, master volume, custom SysEx) follows
// src/mt32pi.cpp. SoundFont uses the same FluidSynth (no glib) as the kernel.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "hat.h"

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include <circle/i2cmaster.h>
#include <circle/logger.h>
#include <circle/timer.h>
#include <fatfs/ff.h>

#include "config.h"
#include "control/button.h"
#include "controllermap.h"
#include "infoscreen.h"
#include "panel.h"
#include "lcd/drivers/ssd1306.h"
#include "lcd/ui.h"
#include "midiparser.h"
#include "midiplayer.h"
#include "synth/amysynth.h"
#include "synth/physicalsynth.h"
#include "synth/epianosynth.h"
#include "synth/stksynth.h"
#include "synth/aeolussynth.h"
#include "synth/jx10synth.h"
#include "synth/obxdsynth.h"
#include "synth/pianosynth.h"
#include "synth/imfcsynth.h"
#include "synth/sc55synth.h"
#include "synth/soundscapesynth.h"
#include "synth/opl4synth.h"
#include "synth/sidsynth.h"
#include "synth/chipssynth.h"
#include "synth/thereminsynth.h"
#include "synth/samplersynth.h"
#include "synth/audiopcisynth.h"
#include "synth/fmchipssynth.h"
#include "synth/granularsynth.h"
#include "synth/vectorsynth.h"
#include "synth/faustsynth.h"
#include "synth/tapesynth.h"
#include "synth/bristolsynth.h"
#include "synth/tx81zsynth.h"
#include "synth/cz101synth.h"
#include "synth/gz70spsynth.h"
#include "synth/xgsynth.h"
#include "synth/tg100synth.h"
#include "synth/pdsynth.h"
#include "synth/combosynth.h"
#include "synth/homekeyssynth.h"
#include "synth/ensoniqsynth.h"
#include "synth/sc88synth.h"
#include "synth/guitarsynth.h"
#include "synth/csoundsynth.h"
#include "synth/awe32synth.h"
#include "synth/gussynth.h"
#include "synth/paulasynth.h"
#include "synth/linndrumsynth.h"
#include "synth/dmxsynth.h"
#include "synth/picosynth.h"
#include "synth/tr707synth.h"
#include "synth/rz1synth.h"
#include "synth/mks20synth.h"
#include "synth/midiverbsynth.h"
#include "synth/prophet5synth.h"
#include "synth/geonkicksynth.h"
#include "synth/adpcmsynth.h"
#include "synth/demoscenesynth.h"
#include "synth/speechsynth.h"
#include "synth/snessynth.h"
#include "synth/dexedsynth.h"
#include "synth/hammondsynth.h"
#include "synth/minisynthsynth.h"
#include "synth/mt32synth.h"
#include "synth/open303synth.h"
#include "synth/opl3synth.h"
#include "synth/plaitssynth.h"
#include "synth/soundfontsynth.h"
#include "synth/synth.h"
#ifdef ACRSYNTH_JV880
#include "synth/jv880synth.h"
#endif

LOGMODULE("hat");

namespace
{
	const char AppName[] = "ACRSynth for Windows";

	// ---------------------------------------------------------------------
	// SSD1306 emulation: the driver writes control byte 0x80 + command, or
	// 0x40 + the whole frame (horizontal addressing from column 0 / page 0)
	// ---------------------------------------------------------------------
	struct TOLED
	{
		std::mutex Mutex;
		unsigned nWidth = 128;
		unsigned nHeight = 32;
		u8 RAM[132 * 64 / 8] = {0};
		bool bDisplayOn = true;
	};

	TOLED OLED;

	void OLEDWrite(u8 nAddress, const u8* pData, unsigned nCount, void* pParam)
	{
		(void)nAddress;
		(void)pParam;
		if (nCount < 2)
			return;

		if (pData[0] == 0x40)
		{
			std::lock_guard<std::mutex> Lock(OLED.Mutex);
			const unsigned nBytes = Utility::Min(nCount - 1, static_cast<unsigned>(sizeof(OLED.RAM)));
			memcpy(OLED.RAM, pData + 1, nBytes);
		}
		else if (pData[0] == 0x80)
		{
			if (pData[1] == 0xAE)
				OLED.bDisplayOn = false;
			else if (pData[1] == 0xAF)
				OLED.bDisplayOn = true;
		}
	}

	// ---------------------------------------------------------------------
	// The device
	// ---------------------------------------------------------------------
	class CHat : public CMIDIParser, public CPanel::IHost, public CMIDIPlayer::IHost
	{
	public:
		bool Initialize();
		void Button(TButton Button, bool bRepeat);
		// Tlačítko 1 opačným směrem (šipka vlevo), hat ho nemá
		void ButtonBack() { m_Panel.Button(4, false, m_pCurrentSynth); }
		void Render(float* pOutBuffer, size_t nFrames);
		void UpdatePlayer() { m_Panel.UpdatePlayer(m_pCurrentSynth, CTimer::GetClockTicks()); }
		void UpdateLCD();
		void UpdateInfoScreen(u16* pPixels);
		void SetSelectMode(unsigned nMode)
		{
			m_Panel.SetSelectMode(nMode == 0 ? CPanel::TSelectMode::Engine : nMode == 1 ? CPanel::TSelectMode::Variant : CPanel::TSelectMode::Preset);
		}
		void GetCounts(unsigned& nVariants, unsigned& nPresets) const
		{
			CSynthBase* const p = m_pCurrentSynth;
			nVariants = static_cast<unsigned>(p->GetVariantCount());
			nPresets = static_cast<unsigned>(p->GetPresetCount());
		}
		const char* EngineName() const;
		const char* UnavailableReason() const
		{
			const char *pReason = nullptr, *pNeed = nullptr;
			return m_Panel.GetUnavailable(m_pCurrentSynth, pReason, pNeed) ? pReason : nullptr;
		}

		std::mutex m_MIDIMutex;
		// Enginy, jejichž Initialize() selhalo (chybí ROM apod.), pro selftest
		std::string m_SkippedEngines;

	protected:
		virtual void OnShortMessage(u32 nMessage) override;
		virtual void OnSysExMessage(const u8* pData, size_t nSize) override;

	private:
		template <class T> T* InitEngine(TSynth Synth, T* pSynth, const char* pName);
		bool ParseCustomSysEx(const u8* pData, size_t nSize);
		void SwitchSynth(TSynth NewSynth, CSynthBase* pPlaceholder = nullptr);
		void SetMasterVolume(int nVolume);
		CSynthBase* SynthFor(TSynth Synth) const;
		void LCDMessage(const char* pFormat, ...);

		CConfig m_Config;
		CI2CMaster m_I2C;
		CSSD1306* m_pLCD = nullptr;
		CUserInterface m_UserInterface;

		CMT32Synth* m_pMT32Synth = nullptr;
		CSoundFontSynth* m_pSoundFontSynth = nullptr;
		CHammondSynth* m_pHammondSynth = nullptr;
		CDexedSynth* m_pDexedSynth = nullptr;
		COPL3Synth* m_pOPL3Synth = nullptr;
		CMiniSynthSynth* m_pMiniSynthSynth = nullptr;
		COpen303Synth* m_pOpen303Synth = nullptr;
		CPlaitsSynth* m_pPlaitsSynth = nullptr;
		CAmySynth* m_pAmySynth = nullptr;
		CPhysicalSynth* m_pPhysicalSynth = nullptr;
		CEPianoSynth* m_pEPianoSynth = nullptr;
		CStkSynth* m_pStkSynth = nullptr;
		CAeolusSynth* m_pAeolusSynth = nullptr;
		CJX10Synth* m_pJX10Synth = nullptr;
		CObxdSynth* m_pObxdSynth = nullptr;
		CPianoSynth* m_pPianoSynth = nullptr;
		CImfcSynth* m_pImfcSynth = nullptr;
		CSC55Synth* m_pSC55Synth = nullptr;
		CSoundScapeSynth* m_pSoundScapeSynth = nullptr;
		COPL4Synth* m_pOPL4Synth = nullptr;
		CSidSynth* m_pSidSynth = nullptr;
		CChipsSynth* m_pChipsSynth = nullptr;
		CThereminSynth* m_pThereminSynth = nullptr;
		CSamplerSynth* m_pSamplerSynth = nullptr;
		CAudioPCISynth* m_pAudioPCISynth = nullptr;
		CFMChipsSynth* m_pFMChipsSynth = nullptr;
		CGranularSynth* m_pGranularSynth = nullptr;
		CVectorSynth* m_pVectorSynth = nullptr;
		CFaustSynth* m_pFaustSynth = nullptr;
		CTapeSynth* m_pTapeSynth = nullptr;
		CBristolSynth* m_pBristolSynth = nullptr;
		CTX81ZSynth* m_pTX81ZSynth = nullptr;
		CCZ101Synth* m_pCZ101Synth = nullptr;
		CGZ70SPSynth* m_pGZ70SPSynth = nullptr;
		CXGSynth* m_pXGSynth = nullptr;
		CTG100Synth* m_pTG100Synth = nullptr;
		CPdSynth* m_pPdSynth = nullptr;
		CComboSynth* m_pComboSynth = nullptr;
		CHomeKeysSynth* m_pHomeKeysSynth = nullptr;
		CEnsoniqSynth* m_pEnsoniqSynth = nullptr;
		CSC88Synth* m_pSC88Synth = nullptr;
		CGuitarSynth* m_pGuitarSynth = nullptr;
		CCsoundSynth* m_pCsoundSynth = nullptr;
		CAwe32Synth* m_pAWE32Synth = nullptr;
		CGusSynth* m_pGUSSynth = nullptr;
		CPaulaSynth* m_pPaulaSynth = nullptr;
		CLinnDrumSynth* m_pLinnDrumSynth = nullptr;
		CDmxSynth* m_pDmxSynth = nullptr;
		CPicoSynth* m_pPicoSynth = nullptr;
		CTR707Synth* m_pTR707Synth = nullptr;
		CRZ1Synth* m_pRZ1Synth = nullptr;
		CMKS20Synth* m_pMKS20Synth = nullptr;
		CMidiverbSynth* m_pMidiverbSynth = nullptr;
		CProphet5Synth* m_pProphet5Synth = nullptr;
		CGeonkickSynth* m_pGeonkickSynth = nullptr;
		CAdpcmSynth* m_pAdpcmSynth = nullptr;
		CDemosceneSynth* m_pDemosceneSynth = nullptr;
		CSpeechSynth* m_pSpeechSynth = nullptr;
		CSnesSynth* m_pSnesSynth = nullptr;
#ifdef ACRSYNTH_JV880
		CJV880Synth* m_pJV880Synth = nullptr;
#endif

		std::atomic<CSynthBase*> m_pCurrentSynth{nullptr};
		int m_nMasterVolume = 100;
		CInfoScreen m_InfoScreen;
		CControllerMap m_ControllerMap;
		CPanel m_Panel;
		CMIDIPlayer m_MIDIPlayer;
		virtual void PanelSwitchSynth(TSynth Synth, CSynthBase* pSynth) override;
		virtual void PlayerShortMessage(u32 nMessage) override;
		virtual void PlayerSysExMessage(const u8* pData, size_t nSize) override;
		TSynth CurrentSynthID() const;
		unsigned m_nLCDUpdateTime = 0;
	};

	CHat* pHat = nullptr;

	template <class T> T* CHat::InitEngine(TSynth Synth, T* pSynth, const char* pName)
	{
		LCDMessage("Init %s", pName);
		if (!pSynth->Initialize())
		{
			LOGWARN("%s init failed", pName);
			// Důvod pro zástupce v menu (CPanel), než se engine smaže
			m_Panel.SetInitError(Synth, pSynth->GetInitError());
			m_SkippedEngines += m_SkippedEngines.empty() ? pName : std::string(", ") + pName;
			delete pSynth;
			return nullptr;
		}
		pSynth->SetUserInterface(&m_UserInterface);
		return pSynth;
	}

	bool CHat::Initialize()
	{
		if (!m_Config.Initialize("mt32-pi.cfg"))
			LOGWARN("mt32-pi.cfg not found or invalid; using defaults");

		// The same OLED as on the hat (SSD1306, I2C), shown upright on the PC
		unsigned nWidth = m_Config.LCDWidth, nHeight = m_Config.LCDHeight;
		if (!((nWidth == 128 || nWidth == 132) && (nHeight == 32 || nHeight == 64)))
		{
			nWidth = 128;
			nHeight = 32;
		}
		OLED.nWidth = nWidth;
		OLED.nHeight = nHeight;
		m_I2C.SetWriteHandler(OLEDWrite, nullptr);
		m_pLCD = new CSSD1306(&m_I2C, 0x3C, nWidth, nHeight, CSSD1306::TLCDRotation::Normal, CSSD1306::TLCDMirror::Normal);
		if (m_pLCD->Initialize())
			m_pLCD->DrawImage(TImage::MT32PiLogo, true);

		const unsigned nRate = m_Config.AudioSampleRate;
		m_ControllerMap.Configure(m_Config.MIDIControllerMap, m_Config.MIDIControllerKnobs, m_Config.MIDIControllerFaders);

		m_pMT32Synth = InitEngine(TSynth::MT32, new CMT32Synth(nRate, m_Config.MT32EmuGain, m_Config.MT32EmuReverbGain, m_Config.MT32EmuResamplerQuality), "mt32emu");
		if (m_pMT32Synth)
		{
			if (m_Config.MT32EmuMIDIChannels == CMT32Synth::TMIDIChannels::Alternate)
				m_pMT32Synth->SetMIDIChannels(m_Config.MT32EmuMIDIChannels);
			m_pMT32Synth->SetReversedStereo(m_Config.MT32EmuReversedStereo);
		}
		m_pSoundFontSynth = InitEngine(TSynth::SoundFont, new CSoundFontSynth(nRate), "SoundFont");
		m_pHammondSynth = InitEngine(TSynth::Hammond, new CHammondSynth(nRate), "setBfree");
		m_pDexedSynth = InitEngine(TSynth::Dexed, new CDexedSynth(nRate), "Synth_Dexed");
		m_pOPL3Synth = InitEngine(TSynth::OPL3, new COPL3Synth(nRate), "OPL3");
		m_pMiniSynthSynth = InitEngine(TSynth::MiniSynth, new CMiniSynthSynth(nRate), "MiniSynth");
		m_pOpen303Synth = InitEngine(TSynth::Open303, new COpen303Synth(nRate), "Open303");
		m_pPlaitsSynth = InitEngine(TSynth::Plaits, new CPlaitsSynth(nRate), "Plaits");
		m_pAmySynth = InitEngine(TSynth::Amy, new CAmySynth(nRate), "AMY");
		m_pPhysicalSynth = InitEngine(TSynth::Physical, new CPhysicalSynth(nRate), "Physical");
		m_pEPianoSynth = InitEngine(TSynth::EPiano, new CEPianoSynth(nRate), "ePiano");
		m_pStkSynth = InitEngine(TSynth::Stk, new CStkSynth(nRate), "STK");
		m_pAeolusSynth = InitEngine(TSynth::Aeolus, new CAeolusSynth(nRate), "Aeolus");
		m_pJX10Synth = InitEngine(TSynth::JX10, new CJX10Synth(nRate), "JX10");
		m_pObxdSynth = InitEngine(TSynth::Obxd, new CObxdSynth(nRate), "OB-Xd");
		m_pPianoSynth = InitEngine(TSynth::Piano, new CPianoSynth(nRate), "Piano");
		m_pImfcSynth = InitEngine(TSynth::Imfc, new CImfcSynth(nRate), "IMFC");
		m_pSC55Synth = InitEngine(TSynth::SC55, new CSC55Synth(nRate), "SC-55");
		m_pSoundScapeSynth = InitEngine(TSynth::SoundScape, new CSoundScapeSynth(nRate), "SoundScape");
		m_pOPL4Synth = InitEngine(TSynth::OPL4, new COPL4Synth(nRate), "OPL4");
		m_pSidSynth = InitEngine(TSynth::SID, new CSidSynth(nRate), "SID");
		m_pChipsSynth = InitEngine(TSynth::Chips, new CChipsSynth(nRate), "Chips");
		m_pThereminSynth = InitEngine(TSynth::Theremin, new CThereminSynth(nRate), "Theremin");
		m_pSamplerSynth = InitEngine(TSynth::Sampler, new CSamplerSynth(nRate), "Sampler");
		m_pAudioPCISynth = InitEngine(TSynth::AudioPCI, new CAudioPCISynth(nRate), "AudioPCI");
		m_pFMChipsSynth = InitEngine(TSynth::FMChips, new CFMChipsSynth(nRate), "FM Chips");
		m_pGranularSynth = InitEngine(TSynth::Granular, new CGranularSynth(nRate), "Granular");
		m_pVectorSynth = InitEngine(TSynth::Vector, new CVectorSynth(nRate), "Vector");
		m_pFaustSynth = InitEngine(TSynth::Faust, new CFaustSynth(nRate), "Faust");
		m_pTapeSynth = InitEngine(TSynth::Tape, new CTapeSynth(nRate), "Tape");
		m_pBristolSynth = InitEngine(TSynth::Bristol, new CBristolSynth(nRate), "Bristol");
		m_pTX81ZSynth = InitEngine(TSynth::TX81Z, new CTX81ZSynth(nRate), "TX81Z");
		m_pCZ101Synth = InitEngine(TSynth::CZ101, new CCZ101Synth(nRate), "CZ-101");
		m_pGZ70SPSynth = InitEngine(TSynth::GZ70SP, new CGZ70SPSynth(nRate), "GZ-70SP");
		m_pXGSynth = InitEngine(TSynth::XG, new CXGSynth(nRate), "XG");
		m_pTG100Synth = InitEngine(TSynth::TG100, new CTG100Synth(nRate), "TG100");
		m_pPdSynth = InitEngine(TSynth::Pd, new CPdSynth(nRate), "Pd");
		m_pComboSynth = InitEngine(TSynth::Combo, new CComboSynth(nRate), "Combo");
		m_pHomeKeysSynth = InitEngine(TSynth::HomeKeys, new CHomeKeysSynth(nRate), "Home Keys");
		m_pEnsoniqSynth = InitEngine(TSynth::Ensoniq, new CEnsoniqSynth(nRate), "Ensoniq");
		m_pSC88Synth = InitEngine(TSynth::SC88, new CSC88Synth(nRate), "SC-88");
		m_pGuitarSynth = InitEngine(TSynth::Guitar, new CGuitarSynth(nRate), "Guitar");
		m_pCsoundSynth = InitEngine(TSynth::Csound, new CCsoundSynth(nRate), "Csound");
		m_pAWE32Synth = InitEngine(TSynth::AWE32, new CAwe32Synth(nRate), "AWE32");
		m_pGUSSynth = InitEngine(TSynth::GUS, new CGusSynth(nRate), "GUS");
		m_pPaulaSynth = InitEngine(TSynth::Paula, new CPaulaSynth(nRate), "Paula");
		m_pLinnDrumSynth = InitEngine(TSynth::LinnDrum, new CLinnDrumSynth(nRate), "LinnDrum");
		m_pDmxSynth = InitEngine(TSynth::DMX, new CDmxSynth(nRate), "DMX");
		m_pPicoSynth = InitEngine(TSynth::Pico, new CPicoSynth(nRate), "Pico");
		m_pTR707Synth = InitEngine(TSynth::TR707, new CTR707Synth(nRate), "TR-707");
		m_pRZ1Synth = InitEngine(TSynth::RZ1, new CRZ1Synth(nRate), "RZ-1");
		m_pMKS20Synth = InitEngine(TSynth::MKS20, new CMKS20Synth(nRate), "MKS-20");
		m_pMidiverbSynth = InitEngine(TSynth::MIDIverb, new CMidiverbSynth(nRate), "MIDIverb");
		m_pProphet5Synth = InitEngine(TSynth::Prophet5, new CProphet5Synth(nRate), "Prophet-5");
		m_pGeonkickSynth = InitEngine(TSynth::Geonkick, new CGeonkickSynth(nRate), "Geonkick");
		m_pAdpcmSynth = InitEngine(TSynth::Adpcm, new CAdpcmSynth(nRate), "ADPCM");
		m_pDemosceneSynth = InitEngine(TSynth::Demoscene, new CDemosceneSynth(nRate), "Demoscene");
		m_pSpeechSynth = InitEngine(TSynth::Speech, new CSpeechSynth(nRate), "Speech");
		m_pSnesSynth = InitEngine(TSynth::SNES, new CSnesSynth(nRate), "SNES");
#ifdef ACRSYNTH_JV880
		m_pJV880Synth = InitEngine(TSynth::JV880, new CJV880Synth(nRate), "JV-880");
#endif

		// Initial engine as in mt32-pi.cfg, otherwise the first working one
		CSynthBase* pSynth = SynthFor(static_cast<TSynth>(static_cast<int>(m_Config.SystemDefaultSynth)));
		for (int i = 0; !pSynth && i <= static_cast<int>(LastSynth); ++i)
			pSynth = SynthFor(static_cast<TSynth>(i));
		if (!pSynth)
		{
			LOGERR("No engine available");
			return false;
		}

		m_pCurrentSynth = pSynth;
		SetMasterVolume(100); // as CMT32Pi (m_nMasterVolume(100))

		// Pořadí výběru enginu tlačítky 3/4 (jako na Pi)
		m_Panel.SetHost(this);
		m_MIDIPlayer.SetHost(this);
		m_Panel.SetPlayer(&m_MIDIPlayer);
		m_Panel.AddEngine(TSynth::MT32, m_pMT32Synth, "MT-32");
		if (m_pSoundFontSynth)
		{
			// Každá skupina SoundFontů (podsložka soundfonts/) je samostatná položka menu, jako na Pi
			CSoundFontManager& SoundFontManager = m_pSoundFontSynth->GetSoundFontManager();
			for (size_t i = 0; i < SoundFontManager.GetGroupCount(); ++i)
				m_Panel.AddEngine(TSynth::SoundFont, m_pSoundFontSynth, SoundFontManager.GetGroupName(i), static_cast<int>(i));
		}
		else
			m_Panel.AddEngine(TSynth::SoundFont, nullptr, "SoundFont");
		m_Panel.AddEngine(TSynth::Hammond, m_pHammondSynth, "Hammond");
		m_Panel.AddEngine(TSynth::Dexed, m_pDexedSynth, "DX7");
		m_Panel.AddEngine(TSynth::OPL3, m_pOPL3Synth, "OPL3");
		m_Panel.AddEngine(TSynth::MiniSynth, m_pMiniSynthSynth, "MiniSynth");
		m_Panel.AddEngine(TSynth::Open303, m_pOpen303Synth, "Open303");
		m_Panel.AddEngine(TSynth::Plaits, m_pPlaitsSynth, "Plaits");
		m_Panel.AddEngine(TSynth::Amy, m_pAmySynth, "AMY");
		// JV-880 má číslo 9: v menu mezi AMY (8) a Physical (10)
#ifdef ACRSYNTH_JV880
		m_Panel.AddEngine(TSynth::JV880, m_pJV880Synth, "JV-880");
#else
		m_Panel.SetInitError(TSynth::JV880, "Not in this build", "Build with JV880=1");
		m_Panel.AddEngine(TSynth::JV880, nullptr, "JV-880");
#endif
		m_Panel.AddEngine(TSynth::Physical, m_pPhysicalSynth, "Physical");
		m_Panel.AddEngine(TSynth::EPiano, m_pEPianoSynth, "ePiano");
		m_Panel.AddEngine(TSynth::Stk, m_pStkSynth, "STK");
		m_Panel.AddEngine(TSynth::Aeolus, m_pAeolusSynth, "Aeolus");
		m_Panel.AddEngine(TSynth::JX10, m_pJX10Synth, "JX10");
		m_Panel.AddEngine(TSynth::Obxd, m_pObxdSynth, "OB-Xd");
		m_Panel.AddEngine(TSynth::Piano, m_pPianoSynth, "Piano");
		m_Panel.AddEngine(TSynth::Imfc, m_pImfcSynth, "IMFC");
		m_Panel.AddEngine(TSynth::SC55, m_pSC55Synth, "SC-55");
		m_Panel.AddEngine(TSynth::SoundScape, m_pSoundScapeSynth, "SoundScape");
		m_Panel.AddEngine(TSynth::OPL4, m_pOPL4Synth, "OPL4");
		m_Panel.AddEngine(TSynth::SID, m_pSidSynth, "SID");
		m_Panel.AddEngine(TSynth::Chips, m_pChipsSynth, "Chips");
		m_Panel.AddEngine(TSynth::Theremin, m_pThereminSynth, "Theremin");
		m_Panel.AddEngine(TSynth::Sampler, m_pSamplerSynth, "Sampler");
		m_Panel.AddEngine(TSynth::AudioPCI, m_pAudioPCISynth, "AudioPCI");
		m_Panel.AddEngine(TSynth::FMChips, m_pFMChipsSynth, "FM Chips");
		m_Panel.AddEngine(TSynth::Granular, m_pGranularSynth, "Granular");
		m_Panel.AddEngine(TSynth::Vector, m_pVectorSynth, "Vector");
		m_Panel.AddEngine(TSynth::Faust, m_pFaustSynth, "Faust");
		m_Panel.AddEngine(TSynth::Tape, m_pTapeSynth, "Tape");
		m_Panel.AddEngine(TSynth::Bristol, m_pBristolSynth, "Bristol");
		m_Panel.AddEngine(TSynth::TX81Z, m_pTX81ZSynth, "TX81Z");
		m_Panel.AddEngine(TSynth::CZ101, m_pCZ101Synth, "CZ-101");
		m_Panel.AddEngine(TSynth::GZ70SP, m_pGZ70SPSynth, "GZ-70SP");
		m_Panel.AddEngine(TSynth::XG, m_pXGSynth, "XG");
		m_Panel.AddEngine(TSynth::TG100, m_pTG100Synth, "TG100");
		m_Panel.AddEngine(TSynth::Pd, m_pPdSynth, "Pd");
		m_Panel.AddEngine(TSynth::Combo, m_pComboSynth, "Combo");
		m_Panel.AddEngine(TSynth::HomeKeys, m_pHomeKeysSynth, "Home Keys");
		m_Panel.AddEngine(TSynth::Ensoniq, m_pEnsoniqSynth, "Ensoniq");
		m_Panel.AddEngine(TSynth::SC88, m_pSC88Synth, "SC-88");
		m_Panel.AddEngine(TSynth::Guitar, m_pGuitarSynth, "Guitar");
		m_Panel.AddEngine(TSynth::Csound, m_pCsoundSynth, "Csound");
		m_Panel.AddEngine(TSynth::AWE32, m_pAWE32Synth, "AWE32");
		m_Panel.AddEngine(TSynth::GUS, m_pGUSSynth, "GUS");
		m_Panel.AddEngine(TSynth::Paula, m_pPaulaSynth, "Paula");
		m_Panel.AddEngine(TSynth::LinnDrum, m_pLinnDrumSynth, "LinnDrum");
		m_Panel.AddEngine(TSynth::DMX, m_pDmxSynth, "DMX");
		m_Panel.AddEngine(TSynth::Pico, m_pPicoSynth, "Pico");
		m_Panel.AddEngine(TSynth::TR707, m_pTR707Synth, "TR-707");
		m_Panel.AddEngine(TSynth::RZ1, m_pRZ1Synth, "RZ-1");
		m_Panel.AddEngine(TSynth::MKS20, m_pMKS20Synth, "MKS-20");
		m_Panel.AddEngine(TSynth::MIDIverb, m_pMidiverbSynth, "MIDIverb");
		m_Panel.AddEngine(TSynth::Prophet5, m_pProphet5Synth, "Prophet-5");
		m_Panel.AddEngine(TSynth::Geonkick, m_pGeonkickSynth, "Geonkick");
		m_Panel.AddEngine(TSynth::Adpcm, m_pAdpcmSynth, "ADPCM");
		m_Panel.AddEngine(TSynth::Demoscene, m_pDemosceneSynth, "Demoscene");
		m_Panel.AddEngine(TSynth::Speech, m_pSpeechSynth, "Speech");
		m_Panel.AddEngine(TSynth::SNES, m_pSnesSynth, "SNES");
		m_Panel.AddPlannedEngines();
		m_UserInterface.SetPanel(&m_Panel);
		pSynth->ReportStatus();
		LOGNOTE("%s ready, engine: %s, %u Hz", AppName, EngineName(), nRate);
		return true;
	}

	CSynthBase* CHat::SynthFor(TSynth Synth) const
	{
		switch (Synth)
		{
			case TSynth::MT32: return m_pMT32Synth;
			case TSynth::SoundFont: return m_pSoundFontSynth;
			case TSynth::Hammond: return m_pHammondSynth;
			case TSynth::Dexed: return m_pDexedSynth;
			case TSynth::OPL3: return m_pOPL3Synth;
			case TSynth::MiniSynth: return m_pMiniSynthSynth;
			case TSynth::Open303: return m_pOpen303Synth;
			case TSynth::Plaits: return m_pPlaitsSynth;
			case TSynth::Amy: return m_pAmySynth;
			case TSynth::Physical: return m_pPhysicalSynth;
			case TSynth::EPiano: return m_pEPianoSynth;
			case TSynth::Stk: return m_pStkSynth;
			case TSynth::Aeolus: return m_pAeolusSynth;
			case TSynth::JX10: return m_pJX10Synth;
			case TSynth::Obxd: return m_pObxdSynth;
			case TSynth::Piano: return m_pPianoSynth;
			case TSynth::Imfc: return m_pImfcSynth;
			case TSynth::SC55: return m_pSC55Synth;
			case TSynth::SoundScape: return m_pSoundScapeSynth;
			case TSynth::OPL4: return m_pOPL4Synth;
			case TSynth::SID: return m_pSidSynth;
			case TSynth::Chips: return m_pChipsSynth;
			case TSynth::Theremin: return m_pThereminSynth;
			case TSynth::Sampler: return m_pSamplerSynth;
			case TSynth::AudioPCI: return m_pAudioPCISynth;
			case TSynth::FMChips: return m_pFMChipsSynth;
			case TSynth::Granular: return m_pGranularSynth;
			case TSynth::Vector: return m_pVectorSynth;
			case TSynth::Faust: return m_pFaustSynth;
			case TSynth::Tape: return m_pTapeSynth;
			case TSynth::Bristol: return m_pBristolSynth;
			case TSynth::TX81Z: return m_pTX81ZSynth;
			case TSynth::CZ101: return m_pCZ101Synth;
			case TSynth::GZ70SP: return m_pGZ70SPSynth;
			case TSynth::XG: return m_pXGSynth;
			case TSynth::TG100: return m_pTG100Synth;
			case TSynth::Pd: return m_pPdSynth;
			case TSynth::Combo: return m_pComboSynth;
			case TSynth::HomeKeys: return m_pHomeKeysSynth;
			case TSynth::Ensoniq: return m_pEnsoniqSynth;
			case TSynth::SC88: return m_pSC88Synth;
			case TSynth::Guitar: return m_pGuitarSynth;
			case TSynth::Csound: return m_pCsoundSynth;
			case TSynth::AWE32: return m_pAWE32Synth;
			case TSynth::GUS: return m_pGUSSynth;
			case TSynth::Paula: return m_pPaulaSynth;
			case TSynth::LinnDrum: return m_pLinnDrumSynth;
			case TSynth::DMX: return m_pDmxSynth;
			case TSynth::Pico: return m_pPicoSynth;
			case TSynth::TR707: return m_pTR707Synth;
			case TSynth::RZ1: return m_pRZ1Synth;
			case TSynth::MKS20: return m_pMKS20Synth;
			case TSynth::MIDIverb: return m_pMidiverbSynth;
			case TSynth::Prophet5: return m_pProphet5Synth;
			case TSynth::Geonkick: return m_pGeonkickSynth;
			case TSynth::Adpcm: return m_pAdpcmSynth;
			case TSynth::Demoscene: return m_pDemosceneSynth;
			case TSynth::Speech: return m_pSpeechSynth;
			case TSynth::SNES: return m_pSnesSynth;
#ifdef ACRSYNTH_JV880
			case TSynth::JV880: return m_pJV880Synth;
#endif
			default: return nullptr;
		}
	}

	const char* CHat::EngineName() const
	{
		const CSynthBase* p = m_pCurrentSynth;
		if (p == m_pMT32Synth) return "MT-32";
		if (p == m_pSoundFontSynth) return "SoundFont";
		if (p == m_pHammondSynth) return "Hammond";
		if (p == m_pDexedSynth) return "DX7";
		if (p == m_pOPL3Synth) return "OPL3";
		if (p == m_pMiniSynthSynth) return "MiniSynth";
		if (p == m_pOpen303Synth) return "Open303";
		if (p == m_pPlaitsSynth) return "Plaits";
		if (p == m_pAmySynth) return "AMY";
		if (p == m_pPhysicalSynth) return "Physical";
		if (p == m_pEPianoSynth) return "ePiano";
		if (p == m_pStkSynth) return "STK";
		if (p == m_pAeolusSynth) return "Aeolus";
		if (p == m_pJX10Synth) return "JX10";
		if (p == m_pObxdSynth) return "OB-Xd";
		if (p == m_pPianoSynth) return "Piano";
		if (p == m_pImfcSynth) return "IMFC";
		if (p == m_pSC55Synth) return "SC-55";
		if (p == m_pSoundScapeSynth) return "SoundScape";
		if (p == m_pOPL4Synth) return "OPL4";
		if (p == m_pSidSynth) return "SID";
		if (p == m_pChipsSynth) return "Chips";
		if (p == m_pThereminSynth) return "Theremin";
		if (p == m_pSamplerSynth) return "Sampler";
		if (p == m_pAudioPCISynth) return "AudioPCI";
		if (p == m_pFMChipsSynth) return "FM Chips";
		if (p == m_pGranularSynth) return "Granular";
		if (p == m_pVectorSynth) return "Vector";
		if (p == m_pFaustSynth) return "Faust";
		if (p == m_pTapeSynth) return "Tape";
		if (p == m_pBristolSynth) return "Bristol";
		if (p == m_pTX81ZSynth) return "TX81Z";
		if (p == m_pCZ101Synth) return "CZ-101";
		if (p == m_pGZ70SPSynth) return "GZ-70SP";
		if (p == m_pXGSynth) return "XG";
		if (p == m_pTG100Synth) return "TG100";
		if (p == m_pPdSynth) return "Pd";
		if (p == m_pComboSynth) return "Combo";
		if (p == m_pHomeKeysSynth) return "Home Keys";
		if (p == m_pEnsoniqSynth) return "Ensoniq";
		if (p == m_pSC88Synth) return "SC-88";
		if (p == m_pGuitarSynth) return "Guitar";
		if (p == m_pCsoundSynth) return "Csound";
		if (p == m_pAWE32Synth) return "AWE32";
		if (p == m_pGUSSynth) return "GUS";
		if (p == m_pPaulaSynth) return "Paula";
		if (p == m_pLinnDrumSynth) return "LinnDrum";
		if (p == m_pDmxSynth) return "DMX";
		if (p == m_pPicoSynth) return "Pico";
		if (p == m_pTR707Synth) return "TR-707";
		if (p == m_pRZ1Synth) return "RZ-1";
		if (p == m_pMKS20Synth) return "MKS-20";
		if (p == m_pMidiverbSynth) return "MIDIverb";
		if (p == m_pProphet5Synth) return "Prophet-5";
		if (p == m_pGeonkickSynth) return "Geonkick";
		if (p == m_pAdpcmSynth) return "ADPCM";
		if (p == m_pDemosceneSynth) return "Demoscene";
		if (p == m_pSpeechSynth) return "Speech";
		if (p == m_pSnesSynth) return "SNES";
#ifdef ACRSYNTH_JV880
		if (p == m_pJV880Synth) return "JV-880";
#endif
		return m_Panel.GetEngineName(p); // zástupce nedostupného enginu
	}

	void CHat::LCDMessage(const char* pFormat, ...)
	{
		char Buffer[256];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Buffer, sizeof(Buffer), pFormat, Args);
		va_end(Args);
		m_UserInterface.ShowSystemMessage(Buffer);
	}

	void CHat::SwitchSynth(TSynth NewSynth, CSynthBase* pPlaceholder)
	{
		CSynthBase* pNewSynth = SynthFor(NewSynth);
		// Nedostupný engine: tichý zástupce z panelu (OLED ukáže důvod)
		if (!pNewSynth)
			pNewSynth = pPlaceholder ? pPlaceholder : m_Panel.GetEngine(NewSynth);
		if (!pNewSynth)
		{
			LCDMessage("Synth unavailable!");
			return;
		}
		if (pNewSynth == m_pCurrentSynth)
		{
			LCDMessage("Already active!");
			return;
		}

		m_pCurrentSynth.load()->AllSoundOff();
		m_pCurrentSynth = pNewSynth;
		LOGNOTE("Switching to %s mode", EngineName());
		if (pNewSynth->IsUnavailable())
			LCDMessage("Engine not available");
		else
			LCDMessage("%s mode", EngineName());
	}

	void CHat::SetMasterVolume(int nVolume)
	{
		m_nMasterVolume = Utility::Clamp(nVolume, 0, 100);
		CSynthBase* const All[] = {m_pMT32Synth, m_pSoundFontSynth, m_pHammondSynth, m_pDexedSynth, m_pOPL3Synth, m_pMiniSynthSynth,
		                           m_pOpen303Synth, m_pPlaitsSynth, m_pAmySynth, m_pPhysicalSynth, m_pEPianoSynth, m_pStkSynth,
		                           m_pAeolusSynth, m_pJX10Synth, m_pObxdSynth, m_pPianoSynth, m_pImfcSynth,
		                           m_pSC55Synth, m_pSoundScapeSynth, m_pOPL4Synth, m_pSidSynth, m_pChipsSynth, m_pThereminSynth, m_pSamplerSynth, m_pAudioPCISynth, m_pFMChipsSynth, m_pGranularSynth, m_pVectorSynth, m_pFaustSynth, m_pTapeSynth, m_pBristolSynth, m_pTX81ZSynth, m_pCZ101Synth, m_pGZ70SPSynth, m_pXGSynth, m_pTG100Synth, m_pPdSynth, m_pComboSynth, m_pHomeKeysSynth, m_pEnsoniqSynth, m_pSC88Synth, m_pGuitarSynth, m_pCsoundSynth, m_pAWE32Synth, m_pGUSSynth, m_pPaulaSynth, m_pLinnDrumSynth, m_pDmxSynth, m_pPicoSynth, m_pTR707Synth, m_pRZ1Synth, m_pMKS20Synth, m_pMidiverbSynth, m_pProphet5Synth, m_pGeonkickSynth, m_pAdpcmSynth, m_pDemosceneSynth, m_pSpeechSynth, m_pSnesSynth
#ifdef ACRSYNTH_JV880
		                           , m_pJV880Synth
#endif
		};
		for (CSynthBase* p : All)
			if (p)
				p->SetMasterVolume(m_nMasterVolume);

		if (m_pCurrentSynth != m_pMT32Synth)
			LCDMessage("Volume: %d", m_nMasterVolume);
	}

	// Tlačítka jako CMT32Pi::ProcessButtonEvent: výběr přes CPanel
	void CHat::Button(TButton Button, bool bRepeat)
	{
		const unsigned nIndex = Button == TButton::Button1 ? 0 : Button == TButton::Button2 ? 1 : Button == TButton::Button3 ? 2 : 3;
		m_Panel.Button(nIndex, bRepeat, m_pCurrentSynth);
	}

	void CHat::PanelSwitchSynth(TSynth Synth, CSynthBase* pSynth)
	{
		SwitchSynth(Synth, pSynth);
	}

	// Události MIDI souboru přímo do enginu (jako CMT32Pi: bez CControllerMap a F0 7D)
	void CHat::PlayerShortMessage(u32 nMessage)
	{
		m_InfoScreen.OnShortMessage(nMessage);
		m_Panel.OnShortMessage(nMessage);
		m_pCurrentSynth.load()->HandleMIDIShortMessage(nMessage);
	}

	void CHat::PlayerSysExMessage(const u8* pData, size_t nSize)
	{
		m_InfoScreen.OnSysExMessage(pData, nSize);
		m_pCurrentSynth.load()->HandleMIDISysExMessage(pData, nSize);
	}

	void CHat::OnShortMessage(u32 nMessage)
	{
		if (nMessage == 0xFE) // active sensing
			return;
		m_InfoScreen.OnShortMessage(nMessage);
		m_Panel.OnShortMessage(nMessage);

		// Knoby a táhla klávesnice -> parametry aktuálního enginu
		if (!m_ControllerMap.Translate(CurrentSynthID(), nMessage, m_pCurrentSynth.load()->GetControllerProfile()))
			return;
		m_pCurrentSynth.load()->HandleMIDIShortMessage(nMessage);
	}

	void CHat::OnSysExMessage(const u8* pData, size_t nSize)
	{
		m_InfoScreen.OnSysExMessage(pData, nSize);
		if (!ParseCustomSysEx(pData, nSize))
			m_pCurrentSynth.load()->HandleMIDISysExMessage(pData, nSize);
	}

	// Same commands as CMT32Pi::ParseCustomSysEx (F0 7D cc [xx] F7)
	bool CHat::ParseCustomSysEx(const u8* pData, size_t nSize)
	{
		if (nSize < 4 || pData[1] != 0x7D)
			return false;
		if (nSize == 4 && pData[2] == 0x00)
		{
			LOGNOTE("Reboot command ignored on Windows");
			return true;
		}
		if (nSize != 5)
			return false;

		const u8 nParameter = pData[3];
		switch (pData[2])
		{
			case 0x01: // MT-32 ROM set
				if (m_pMT32Synth && static_cast<TMT32ROMSet>(nParameter) < TMT32ROMSet::Any &&
				    m_pMT32Synth->SwitchROMSet(static_cast<TMT32ROMSet>(nParameter)) && m_pCurrentSynth == m_pMT32Synth)
					m_pMT32Synth->ReportStatus();
				return true;
			case 0x02: // SoundFont (as CMT32Pi::SwitchSoundFont)
				if (m_pSoundFontSynth && m_pSoundFontSynth->SwitchSoundFont(nParameter) && m_pCurrentSynth == m_pSoundFontSynth)
					m_pSoundFontSynth->ReportStatus();
				return true;
			case 0x03: // switch synth
				SwitchSynth(static_cast<TSynth>(nParameter));
				return true;
			case 0x04: // MT-32 reversed stereo
				if (m_pMT32Synth)
					m_pMT32Synth->SetReversedStereo(nParameter);
				return true;
			default:
				return false;
		}
	}

	void CHat::Render(float* pOutBuffer, size_t nFrames)
	{
		const auto Start = std::chrono::steady_clock::now();
		m_pCurrentSynth.load()->Render(pOutBuffer, nFrames);
		const double nSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();

		// Informační displej: výstupní úroveň a zátěž (doba renderu / doba bufferu)
		m_InfoScreen.OnAudio(pOutBuffer, nFrames);
		m_InfoScreen.SetRenderLoad(static_cast<float>(nSeconds * m_Config.AudioSampleRate / nFrames));
	}

	TSynth CHat::CurrentSynthID() const
	{
		for (int i = 0; i <= static_cast<int>(LastSynth); ++i)
			if (SynthFor(static_cast<TSynth>(i)) == m_pCurrentSynth)
				return static_cast<TSynth>(i);
		return m_Panel.GetEngineID(m_pCurrentSynth);
	}

	void CHat::UpdateInfoScreen(u16* pPixels)
	{
		// Číslo enginu = hodnota TSynth (jako v SysEx F0 7D 03 xx F7)
		const unsigned nEngine = static_cast<unsigned>(CurrentSynthID());

		u8 OLEDCopy[sizeof(OLED.RAM)];
		CInfoScreen::TStatus Status;
		{
			std::lock_guard<std::mutex> Lock(OLED.Mutex);
			memcpy(OLEDCopy, OLED.RAM, sizeof(OLEDCopy));
			Status.nOLEDWidth = OLED.nWidth;
			Status.nOLEDHeight = OLED.nHeight;
			Status.bOLEDOn = OLED.bDisplayOn;
		}
		Status.pEngineName = EngineName();
		Status.nEngineNumber = nEngine;
		Status.nSampleRate = m_Config.AudioSampleRate;
		Status.nMasterVolume = m_nMasterVolume;
		Status.pOLED = OLEDCopy;
		Status.pVersion = "Windows";
		Status.pControlName = m_ControllerMap.LastDescription();
		Status.nControl = m_ControllerMap.LastControl();
		Status.nControlValue = m_ControllerMap.LastValue();

		// Varianta a preset (indexy vynulují maximum úrovně při změně)
		char Variant[40] = "", Preset[48] = "";
		CSynthBase* const pCurrent = m_pCurrentSynth;
		if (pCurrent->GetVariantCount() > 0)
		{
			pCurrent->GetVariantName(Variant, sizeof(Variant));
			Status.nVariantIndex = static_cast<int>(pCurrent->GetVariantIndex());
		}
		if (pCurrent->GetPresetCount() > 0)
		{
			m_Panel.FormatPreset(Preset, sizeof(Preset), pCurrent);
			Status.nPresetIndex = static_cast<int>(pCurrent->GetPresetIndex());
		}
		Status.pVariant = Variant;
		Status.pPreset = Preset;
		m_Panel.GetUnavailable(pCurrent, Status.pUnavailableReason, Status.pUnavailableNeed);
		Status.pOptionalRomNote = pCurrent->GetOptionalRomNote(Status.pOptionalRomNeed);
		m_InfoScreen.Render(pPixels, CInfoScreen::Width, Status, CTimer::GetClockTicks());
	}

	void CHat::UpdateLCD()
	{
		// 60 Hz like LCDUpdatePeriodMillis on the Pi
		const unsigned nTicks = CTimer::GetClockTicks();
		if (nTicks - m_nLCDUpdateTime < Utility::MillisToTicks(16u))
			return;
		m_nLCDUpdateTime = nTicks;
		m_UserInterface.Update(*m_pLCD, *m_pCurrentSynth.load(), nTicks);
	}
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

bool Hat::Initialize(const char* pRootDirectory)
{
	ACR_SetRootDirectory(pRootDirectory);
	pHat = new CHat;
	return pHat->Initialize();
}

void Hat::Shutdown()
{
	// The engines are released with the process
}

unsigned Hat::GetSampleRate()
{
	return CConfig::Get() ? CConfig::Get()->AudioSampleRate : 48000;
}

void Hat::ParseMIDIBytes(const uint8_t* pData, size_t nSize)
{
	std::lock_guard<std::mutex> Lock(pHat->m_MIDIMutex);
	pHat->ParseMIDIBytes(pData, nSize);
}

void Hat::Button(unsigned nIndex, bool bRepeat)
{
	static const TButton Buttons[] = {TButton::Button1, TButton::Button2, TButton::Button3, TButton::Button4};
	std::lock_guard<std::mutex> Lock(pHat->m_MIDIMutex);
	if (nIndex < 4)
		pHat->Button(Buttons[nIndex], bRepeat);
	else if (nIndex == 4)
		pHat->ButtonBack();
}

void Hat::UpdatePlayer()
{
	std::lock_guard<std::mutex> Lock(pHat->m_MIDIMutex);
	pHat->UpdatePlayer();
}

void Hat::Render(float* pOutBuffer, size_t nFrames)
{
	pHat->Render(pOutBuffer, nFrames);
}

void Hat::UpdateDisplay(uint8_t* pPixels, unsigned& nWidth, unsigned& nHeight)
{
	pHat->UpdateLCD();

	std::lock_guard<std::mutex> Lock(OLED.Mutex);
	nWidth = OLED.nWidth;
	nHeight = OLED.nHeight;
	for (unsigned y = 0; y < nHeight; ++y)
		for (unsigned x = 0; x < nWidth; ++x)
			pPixels[y * nWidth + x] = OLED.bDisplayOn && (OLED.RAM[(y / 8) * nWidth + x] >> (y % 8)) & 1;
}

void Hat::SetSelectMode(unsigned nMode)
{
	std::lock_guard<std::mutex> Lock(pHat->m_MIDIMutex);
	pHat->SetSelectMode(nMode);
}

void Hat::GetCounts(unsigned& nVariants, unsigned& nPresets)
{
	std::lock_guard<std::mutex> Lock(pHat->m_MIDIMutex);
	pHat->GetCounts(nVariants, nPresets);
}

void Hat::UpdateInfoScreen(uint16_t* pPixels)
{
	std::lock_guard<std::mutex> Lock(pHat->m_MIDIMutex);
	pHat->UpdateInfoScreen(pPixels);
}

const char* Hat::GetSkippedEngines()
{
	return pHat ? pHat->m_SkippedEngines.c_str() : "";
}

const char* Hat::GetUnavailableReason()
{
	return pHat ? pHat->UnavailableReason() : nullptr;
}

const char* Hat::GetEngineName()
{
	return pHat ? pHat->EngineName() : "";
}
