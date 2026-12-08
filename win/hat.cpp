//
// hat.cpp – ACRSynth for Windows: engine side of the emulated Raspberry Pi + MT32 hat.
//
// Uses the unchanged mt32-pi / ACRSynth classes: CConfig (mt32-pi.cfg), the engine
// wrappers (CMT32Synth, CHammondSynth, CDexedSynth, ...), CUserInterface and the
// SSD1306 OLED driver, whose I2C output is decoded here into a pixel image. The
// device logic (engine order, buttons, master volume, custom SysEx) follows
// src/mt32pi.cpp; SoundFont (FluidSynth) is not available on Windows yet.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "hat.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#include <circle/i2cmaster.h>
#include <circle/logger.h>
#include <circle/timer.h>
#include <fatfs/ff.h>

#include "config.h"
#include "control/button.h"
#include "lcd/drivers/ssd1306.h"
#include "lcd/ui.h"
#include "midiparser.h"
#include "synth/amysynth.h"
#include "synth/physicalsynth.h"
#include "synth/epianosynth.h"
#include "synth/stksynth.h"
#include "synth/aeolussynth.h"
#include "synth/jx10synth.h"
#include "synth/obxdsynth.h"
#include "synth/dexedsynth.h"
#include "synth/hammondsynth.h"
#include "synth/minisynthsynth.h"
#include "synth/mt32synth.h"
#include "synth/open303synth.h"
#include "synth/opl3synth.h"
#include "synth/plaitssynth.h"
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
	class CHat : public CMIDIParser
	{
	public:
		bool Initialize();
		void Button(TButton Button, bool bRepeat);
		void Render(float* pOutBuffer, size_t nFrames);
		void UpdateLCD();
		const char* EngineName() const;

		std::mutex m_MIDIMutex;

	protected:
		virtual void OnShortMessage(u32 nMessage) override;
		virtual void OnSysExMessage(const u8* pData, size_t nSize) override;

	private:
		template <class T> T* InitEngine(T* pSynth, const char* pName);
		bool ParseCustomSysEx(const u8* pData, size_t nSize);
		void SwitchSynth(TSynth NewSynth);
		void SetMasterVolume(int nVolume);
		CSynthBase* SynthFor(TSynth Synth) const;
		void LCDMessage(const char* pFormat, ...);

		CConfig m_Config;
		CI2CMaster m_I2C;
		CSSD1306* m_pLCD = nullptr;
		CUserInterface m_UserInterface;

		CMT32Synth* m_pMT32Synth = nullptr;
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
#ifdef ACRSYNTH_JV880
		CJV880Synth* m_pJV880Synth = nullptr;
#endif

		std::atomic<CSynthBase*> m_pCurrentSynth{nullptr};
		int m_nMasterVolume = 100;
		unsigned m_nLCDUpdateTime = 0;
	};

	CHat* pHat = nullptr;

	template <class T> T* CHat::InitEngine(T* pSynth, const char* pName)
	{
		LCDMessage("Init %s", pName);
		if (!pSynth->Initialize())
		{
			LOGWARN("%s init failed", pName);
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

		m_pMT32Synth = InitEngine(new CMT32Synth(nRate, m_Config.MT32EmuGain, m_Config.MT32EmuReverbGain, m_Config.MT32EmuResamplerQuality), "mt32emu");
		if (m_pMT32Synth)
		{
			if (m_Config.MT32EmuMIDIChannels == CMT32Synth::TMIDIChannels::Alternate)
				m_pMT32Synth->SetMIDIChannels(m_Config.MT32EmuMIDIChannels);
			m_pMT32Synth->SetReversedStereo(m_Config.MT32EmuReversedStereo);
		}
		m_pHammondSynth = InitEngine(new CHammondSynth(nRate), "setBfree");
		m_pDexedSynth = InitEngine(new CDexedSynth(nRate), "Synth_Dexed");
		m_pOPL3Synth = InitEngine(new COPL3Synth(nRate), "OPL3");
		m_pMiniSynthSynth = InitEngine(new CMiniSynthSynth(nRate), "MiniSynth");
		m_pOpen303Synth = InitEngine(new COpen303Synth(nRate), "Open303");
		m_pPlaitsSynth = InitEngine(new CPlaitsSynth(nRate), "Plaits");
		m_pAmySynth = InitEngine(new CAmySynth(nRate), "AMY");
		m_pPhysicalSynth = InitEngine(new CPhysicalSynth(nRate), "Physical");
		m_pEPianoSynth = InitEngine(new CEPianoSynth(nRate), "ePiano");
		m_pStkSynth = InitEngine(new CStkSynth(nRate), "STK");
		m_pAeolusSynth = InitEngine(new CAeolusSynth(nRate), "Aeolus");
		m_pJX10Synth = InitEngine(new CJX10Synth(nRate), "JX10");
		m_pObxdSynth = InitEngine(new CObxdSynth(nRate), "OB-Xd");
#ifdef ACRSYNTH_JV880
		m_pJV880Synth = InitEngine(new CJV880Synth(nRate), "JV-880");
#endif

		// Initial engine as in mt32-pi.cfg, otherwise the first working one
		CSynthBase* pSynth = SynthFor(static_cast<TSynth>(static_cast<int>(m_Config.SystemDefaultSynth)));
		const TSynth Order[] = {TSynth::MT32, TSynth::Hammond, TSynth::Dexed, TSynth::OPL3, TSynth::MiniSynth,
		                        TSynth::Open303, TSynth::Plaits, TSynth::Amy, TSynth::Physical, TSynth::EPiano, TSynth::Stk, TSynth::Aeolus, TSynth::JX10, TSynth::Obxd, TSynth::JV880};
		for (size_t i = 0; !pSynth && i < Utility::ArraySize(Order); ++i)
			pSynth = SynthFor(Order[i]);
		if (!pSynth)
		{
			LOGERR("No engine available");
			return false;
		}

		m_pCurrentSynth = pSynth;
		SetMasterVolume(100); // as CMT32Pi (m_nMasterVolume(100))
		pSynth->ReportStatus();
		LOGNOTE("%s ready, engine: %s, %u Hz", AppName, EngineName(), nRate);
		return true;
	}

	CSynthBase* CHat::SynthFor(TSynth Synth) const
	{
		switch (Synth)
		{
			case TSynth::MT32: return m_pMT32Synth;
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
#ifdef ACRSYNTH_JV880
			case TSynth::JV880: return m_pJV880Synth;
#endif
			default: return nullptr; // SoundFont: not on Windows yet
		}
	}

	const char* CHat::EngineName() const
	{
		const CSynthBase* p = m_pCurrentSynth;
		if (p == m_pMT32Synth) return "MT-32";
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
#ifdef ACRSYNTH_JV880
		if (p == m_pJV880Synth) return "JV-880";
#endif
		return "?";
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

	void CHat::SwitchSynth(TSynth NewSynth)
	{
		CSynthBase* pNewSynth = SynthFor(NewSynth);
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
		LCDMessage("%s mode", EngineName());
	}

	void CHat::SetMasterVolume(int nVolume)
	{
		m_nMasterVolume = Utility::Clamp(nVolume, 0, 100);
		CSynthBase* const All[] = {m_pMT32Synth, m_pHammondSynth, m_pDexedSynth, m_pOPL3Synth, m_pMiniSynthSynth,
		                           m_pOpen303Synth, m_pPlaitsSynth, m_pAmySynth, m_pPhysicalSynth, m_pEPianoSynth, m_pStkSynth,
		                           m_pAeolusSynth, m_pJX10Synth, m_pObxdSynth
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

	// Same behaviour as CMT32Pi::ProcessButtonEvent
	void CHat::Button(TButton Button, bool bRepeat)
	{
		if (Button == TButton::Button1 && !bRepeat)
		{
			CSynthBase* const Order[] = {m_pMT32Synth, m_pHammondSynth, m_pDexedSynth, m_pOPL3Synth, m_pMiniSynthSynth,
			                             m_pOpen303Synth, m_pPlaitsSynth, m_pAmySynth, m_pPhysicalSynth, m_pEPianoSynth, m_pStkSynth,
			                             m_pAeolusSynth, m_pJX10Synth, m_pObxdSynth
#ifdef ACRSYNTH_JV880
			                             , m_pJV880Synth
#endif
			};
			const TSynth OrderIDs[] = {TSynth::MT32, TSynth::Hammond, TSynth::Dexed, TSynth::OPL3, TSynth::MiniSynth,
			                           TSynth::Open303, TSynth::Plaits, TSynth::Amy, TSynth::Physical, TSynth::EPiano, TSynth::Stk,
			                           TSynth::Aeolus, TSynth::JX10, TSynth::Obxd
#ifdef ACRSYNTH_JV880
			                           , TSynth::JV880
#endif
			};
			size_t nCurrent = 0;
			for (size_t i = 0; i < Utility::ArraySize(Order); ++i)
				if (Order[i] == m_pCurrentSynth)
					nCurrent = i;
			for (size_t i = 1; i < Utility::ArraySize(Order); ++i)
			{
				const size_t nNext = (nCurrent + i) % Utility::ArraySize(Order);
				if (Order[nNext])
				{
					SwitchSynth(OrderIDs[nNext]);
					break;
				}
			}
		}
		else if (Button == TButton::Button2 && !bRepeat)
		{
			CSynthBase* const p = m_pCurrentSynth;
			if (p == m_pMT32Synth)
			{
				if (m_pMT32Synth->NextROMSet())
					m_pMT32Synth->ReportStatus();
			}
			else if (p == m_pDexedSynth)
				m_pDexedSynth->NextBank();
			else if (p == m_pOPL3Synth)
				m_pOPL3Synth->NextBank();
			else if (p == m_pMiniSynthSynth)
				m_pMiniSynthSynth->NextPatch();
			else if (p == m_pOpen303Synth)
				m_pOpen303Synth->NextPreset();
			else if (p == m_pPlaitsSynth)
				m_pPlaitsSynth->NextModel();
			else if (p == m_pPhysicalSynth)
				m_pPhysicalSynth->NextModel();
			else if (p == m_pEPianoSynth)
				m_pEPianoSynth->NextProgram();
			else if (p == m_pStkSynth)
				m_pStkSynth->NextProgram();
			else if (p == m_pAeolusSynth)
				m_pAeolusSynth->NextRegistration();
			else if (p == m_pJX10Synth)
				m_pJX10Synth->NextProgram();
			else if (p == m_pObxdSynth)
				m_pObxdSynth->NextProgram();
#ifdef ACRSYNTH_JV880
			else if (p == m_pJV880Synth)
				m_pJV880Synth->TogglePatchPerform();
#endif
			else if (p)
				p->ReportStatus(); // Hammond, AMY
		}
		else if (Button == TButton::Button3)
			SetMasterVolume(m_nMasterVolume - 1);
		else if (Button == TButton::Button4)
			SetMasterVolume(m_nMasterVolume + 1);
	}

	void CHat::OnShortMessage(u32 nMessage)
	{
		if (nMessage == 0xFE) // active sensing
			return;
		m_pCurrentSynth.load()->HandleMIDIShortMessage(nMessage);
	}

	void CHat::OnSysExMessage(const u8* pData, size_t nSize)
	{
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
			case 0x02: // SoundFont
				LCDMessage("No SoundFont on Windows");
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
		m_pCurrentSynth.load()->Render(pOutBuffer, nFrames);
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
	if (nIndex < 4)
	{
		std::lock_guard<std::mutex> Lock(pHat->m_MIDIMutex);
		pHat->Button(Buttons[nIndex], bRepeat);
	}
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

const char* Hat::GetEngineName()
{
	return pHat ? pHat->EngineName() : "";
}
