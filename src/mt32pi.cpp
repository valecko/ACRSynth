//
// mt32pi.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// mt32-pi is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
// FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
// details.
//
// You should have received a copy of the GNU General Public License along with
// mt32-pi. If not, see <http://www.gnu.org/licenses/>.
//

#include <circle/memory.h>
#include <circle/serial.h>
#include <circle/sound/hdmisoundbasedevice.h>
#include <circle/sound/i2ssoundbasedevice.h>
#include <circle/sound/pwmsoundbasedevice.h>

#include <cstdarg>

#include "lcd/drivers/hd44780.h"
#include "lcd/drivers/ssd1306.h"
#include "lcd/ui.h"
#include "mt32pi.h"

#define MT32_PI_NAME "mt32-pi"
LOGMODULE(MT32_PI_NAME);
const char MT32PiFullName[] = MT32_PI_NAME " " MT32_PI_VERSION;

const char WLANFirmwarePath[] = "SD:firmware/";
const char WLANConfigFile[]   = "SD:wpa_supplicant.conf";

constexpr u32 LCDUpdatePeriodMillis                = 16;
constexpr u32 MisterUpdatePeriodMillis             = 50;
constexpr u32 LEDTimeoutMillis                     = 50;
constexpr u32 ActiveSenseTimeoutMillis             = 330;

constexpr float Sample24BitMax = (1 << 24 - 1) - 1;

enum class TCustomSysExCommand : u8
{
	Reboot                = 0x00,
	SwitchMT32ROMSet      = 0x01,
	SwitchSoundFont       = 0x02,
	SwitchSynth           = 0x03,
	SetMT32ReversedStereo = 0x04,
};

CMT32Pi* CMT32Pi::s_pThis = nullptr;

CMT32Pi::CMT32Pi(CI2CMaster* pI2CMaster, CSPIMaster* pSPIMaster, CInterruptSystem* pInterrupt, CGPIOManager* pGPIOManager, CSerialDevice* pSerialDevice, CUSBHCIDevice* pUSBHCI)
	: CMultiCoreSupport(CMemorySystem::Get()),
	  CMIDIParser(),

	  m_pConfig(CConfig::Get()),

	  m_pTimer(CTimer::Get()),
	  m_pActLED(CActLED::Get()),

	  m_pI2CMaster(pI2CMaster),
	  m_pSPIMaster(pSPIMaster),
	  m_pInterrupt(pInterrupt),
	  m_pGPIOManager(pGPIOManager),
	  m_pSerial(pSerialDevice),
	  m_pUSBHCI(pUSBHCI),
	  m_USBFileSystem{},
	  m_bUSBAvailable(false),

	  m_pNet(nullptr),
	  m_pNetDevice(nullptr),
	  m_WLAN(WLANFirmwarePath),
	  m_WPASupplicant(WLANConfigFile),
	  m_bNetworkReady(false),
	  m_pAppleMIDIParticipant(nullptr),
	  m_pUDPMIDIReceiver(nullptr),
	  m_pFTPDaemon(nullptr),

	  m_pLCD(nullptr),
	  m_nLCDUpdateTime(0),
	  m_pInfoScreen(nullptr),
	  m_pInfoFrameBuffer(nullptr),
	  m_pInfoPixels(nullptr),
	  m_nInfoUpdateTime(0),
	  m_nInfoTempTime(0),
	  m_nInfoTemperature(-1),
#ifdef MONITOR_TEMPERATURE
	  m_nTempUpdateTime(0),
#endif

	  m_pControl(nullptr),
	  m_MisterControl(pI2CMaster, m_EventQueue),
	  m_nMisterUpdateTime(0),

	  m_bDeferredSoundFontSwitchFlag(false),
	  m_nDeferredSoundFontSwitchIndex(0),
	  m_nDeferredSoundFontSwitchTime(0),

	  m_bSerialMIDIAvailable(false),
	  m_bSerialMIDIEnabled(false),
	  m_pUSBMIDIDevice(nullptr),
	  m_pUSBSerialDevice(nullptr),
	  m_pUSBMassStorageDevice(nullptr),

	  m_bActiveSenseFlag(false),
	  m_nActiveSenseTime(0),

	  m_bRunning(true),
	  m_bUITaskDone(false),
	  m_bLEDOn(false),
	  m_nLEDOnTime(0),

	  m_pSound(nullptr),
	  m_pPisound(nullptr),

	  m_nMasterVolume(100),
	  m_pCurrentSynth(nullptr),
	  m_pMT32Synth(nullptr),
	  m_pSoundFontSynth(nullptr),
	  m_pHammondSynth(nullptr),
	  m_pDexedSynth(nullptr),
	  m_pOPL3Synth(nullptr),
	  m_pMiniSynthSynth(nullptr),
	  m_pOpen303Synth(nullptr),
	  m_pPlaitsSynth(nullptr),
	  m_pAmySynth(nullptr),
	  m_pPhysicalSynth(nullptr),
	  m_pEPianoSynth(nullptr),
	  m_pStkSynth(nullptr),
	  m_pAeolusSynth(nullptr),
	  m_pJX10Synth(nullptr),
	  m_pObxdSynth(nullptr),
	  m_pPianoSynth(nullptr),
	  m_pImfcSynth(nullptr),
	  m_pSC55Synth(nullptr),
	  m_pSoundScapeSynth(nullptr),
	  m_pOPL4Synth(nullptr),
	  m_pSidSynth(nullptr),
	  m_pChipsSynth(nullptr),
	  m_pThereminSynth(nullptr),
	  m_pSamplerSynth(nullptr),
	  m_pAudioPCISynth(nullptr),
	  m_pFMChipsSynth(nullptr),
	  m_pGranularSynth(nullptr),
	  m_pVectorSynth(nullptr),
	  m_pFaustSynth(nullptr),
	  m_pTapeSynth(nullptr),
	  m_pBristolSynth(nullptr),
	  m_pTX81ZSynth(nullptr),
	  m_pCZ101Synth(nullptr),
	  m_pGZ70SPSynth(nullptr),
	  m_pXGSynth(nullptr),
	  m_pTG100Synth(nullptr),
	  m_pPdSynth(nullptr),
	  m_pComboSynth(nullptr),
	  m_pHomeKeysSynth(nullptr),
	  m_pEnsoniqSynth(nullptr),
	  m_pSC88Synth(nullptr),
	  m_pGuitarSynth(nullptr),
	  m_pCsoundSynth(nullptr),
	  m_pAWE32Synth(nullptr),
	  m_pGUSSynth(nullptr),
	  m_pPaulaSynth(nullptr),
	  m_pLinnDrumSynth(nullptr),
	  m_pDmxSynth(nullptr),
	  m_pPicoSynth(nullptr),
	  m_pTR707Synth(nullptr),
	  m_pRZ1Synth(nullptr),
	  m_pMKS20Synth(nullptr),
	  m_pMidiverbSynth(nullptr),
	  m_pProphet5Synth(nullptr),
	  m_pGeonkickSynth(nullptr),
	  m_pAdpcmSynth(nullptr),
	  m_pDemosceneSynth(nullptr),
	  m_pSpeechSynth(nullptr),
	  m_pSnesSynth(nullptr)
#ifdef ACRSYNTH_JV880
	  ,
	  m_pJV880Synth(nullptr)
#endif
{
	s_pThis = this;
}

CMT32Pi::~CMT32Pi()
{
}

bool CMT32Pi::Initialize(bool bSerialMIDIAvailable)
{
	m_bSerialMIDIAvailable = bSerialMIDIAvailable;
	m_bSerialMIDIEnabled = bSerialMIDIAvailable;

	switch (m_pConfig->LCDType)
	{
		case CConfig::TLCDType::HD44780FourBit:
			m_pLCD = new CHD44780FourBit(m_pConfig->LCDWidth, m_pConfig->LCDHeight);
			break;

		case CConfig::TLCDType::HD44780I2C:
			m_pLCD = new CHD44780I2C(m_pI2CMaster, m_pConfig->LCDI2CLCDAddress, m_pConfig->LCDWidth, m_pConfig->LCDHeight);
			break;

		case CConfig::TLCDType::SH1106I2C:
			m_pLCD = new CSH1106(m_pI2CMaster, m_pConfig->LCDI2CLCDAddress, m_pConfig->LCDWidth, m_pConfig->LCDHeight, m_pConfig->LCDRotation);
			break;

		case CConfig::TLCDType::SSD1306I2C:
			m_pLCD = new CSSD1306(m_pI2CMaster, m_pConfig->LCDI2CLCDAddress, m_pConfig->LCDWidth, m_pConfig->LCDHeight, m_pConfig->LCDRotation, m_pConfig->LCDMirror);
			break;

		default:
			break;
	}

	if (m_pLCD)
	{
		if (m_pLCD->Initialize())
		{
			CLogger::Get()->RegisterPanicHandler(PanicHandler);

			// Splash screen
			if (m_pLCD->GetType() == CLCD::TType::Graphical && !m_pConfig->SystemVerbose)
				m_pLCD->DrawImage(TImage::MT32PiLogo, true);
			else
			{
				const u8 nOffsetX = CUserInterface::CenterMessageOffset(*m_pLCD, MT32PiFullName);
				m_pLCD->Print(MT32PiFullName, nOffsetX, 0, false, true);
			}
		}
		else
		{
			LOGWARN("LCD init failed; invalid dimensions?");
			delete m_pLCD;
			m_pLCD = nullptr;
		}
	}

	m_ControllerMap.Configure(m_pConfig->MIDIControllerMap, m_pConfig->MIDIControllerKnobs, m_pConfig->MIDIControllerFaders);

#ifndef HDMI_CONSOLE
	// ACRSynth: informační displej 320 x 240 v RGB565 na video výstupu; GPU obraz
	// zvětší na rozlišení připojeného displeje (HDMI, s enable_tvout=1 kompozit)
	if (m_pConfig->LCDInfoScreen)
	{
		m_pInfoFrameBuffer = new CBcmFrameBuffer(CInfoScreen::Width, CInfoScreen::Height, 16);
		if (m_pInfoFrameBuffer->Initialize() && m_pInfoFrameBuffer->GetDepth() == 16)
		{
			m_pInfoScreen = new CInfoScreen;
			m_pInfoPixels = new u16[CInfoScreen::Width * CInfoScreen::Height];
			LOGNOTE("Info screen %ux%u on video output", m_pInfoFrameBuffer->GetWidth(), m_pInfoFrameBuffer->GetHeight());
		}
		else
		{
			LOGWARN("Info screen: framebuffer init failed");
			delete m_pInfoFrameBuffer;
			m_pInfoFrameBuffer = nullptr;
		}
	}
#endif

#if !defined(__aarch64__) || !defined(LEAVE_QEMU_ON_HALT)
	// The USB driver is not supported under 64-bit QEMU, so
	// the initialization must be skipped in this case, or an
	// exit happens here under 64-bit QEMU.
	LCDLog(TLCDLogType::Startup, "Init USB");
	if (m_pConfig->SystemUSB && m_pUSBHCI->Initialize())
	{
		m_bUSBAvailable = true;

		// Perform an initial Plug and Play update to initialize devices early
		UpdateUSB(true);
	}
#endif

	LCDLog(TLCDLogType::Startup, "Init Network");
	InitNetwork();

	// Check for Blokas Pisound, but only when not using 4-bit HD44780 (GPIO pin conflict)
	if (m_pConfig->LCDType != CConfig::TLCDType::HD44780FourBit)
	{
		m_pPisound = new CPisound(m_pSPIMaster, m_pGPIOManager, m_pConfig->AudioSampleRate);
		if (m_pPisound->Initialize())
		{
			LOGWARN("Blokas Pisound detected");
			m_pPisound->RegisterMIDIReceiveHandler(IRQMIDIReceiveHandler);
			m_bSerialMIDIEnabled = false;
		}
		else
		{
			delete m_pPisound;
			m_pPisound = nullptr;
		}
	}

	// Queue size of just one chunk
	unsigned int nQueueSize = m_pConfig->AudioChunkSize;
	TSoundFormat Format = TSoundFormat::SoundFormatSigned24;

	switch (m_pConfig->AudioOutputDevice)
	{
		case CConfig::TAudioOutputDevice::PWM:
			LCDLog(TLCDLogType::Startup, "Init audio (PWM)");
			m_pSound = new CPWMSoundBaseDevice(m_pInterrupt, m_pConfig->AudioSampleRate, m_pConfig->AudioChunkSize);
			break;

		case CConfig::TAudioOutputDevice::HDMI:
		{
			LCDLog(TLCDLogType::Startup, "Init audio (HDMI)");

			// Chunk size must be a multiple of 384
			const unsigned int nChunkSize = Utility::RoundToNearestMultiple(m_pConfig->AudioChunkSize, IEC958_SUBFRAMES_PER_BLOCK);
			nQueueSize = nChunkSize;

			m_pSound = new CHDMISoundBaseDevice(m_pInterrupt, m_pConfig->AudioSampleRate, nChunkSize);
			break;
		}

		case CConfig::TAudioOutputDevice::I2S:
		{
			LCDLog(TLCDLogType::Startup, "Init audio (I2S)");

			// Pisound provides clock
			const bool bSlave = m_pPisound != nullptr;

			// Don't probe if using Pisound
			CI2CMaster* const pI2CMaster = bSlave ? nullptr : m_pI2CMaster;

			m_pSound = new CI2SSoundBaseDevice(m_pInterrupt, m_pConfig->AudioSampleRate, m_pConfig->AudioChunkSize, bSlave, pI2CMaster);
			Format = TSoundFormat::SoundFormatSigned24_32;

			break;
		}
	}

	m_pSound->SetWriteFormat(Format);
	if (!m_pSound->AllocateQueueFrames(nQueueSize))
		LOGPANIC("Failed to allocate sound queue");

	LCDLog(TLCDLogType::Startup, "Init controls");
	if (m_pConfig->ControlScheme == CConfig::TControlScheme::SimpleButtons)
		m_pControl = new CControlSimpleButtons(m_EventQueue);
	else if (m_pConfig->ControlScheme == CConfig::TControlScheme::SimpleEncoder)
		m_pControl = new CControlSimpleEncoder(m_EventQueue, m_pConfig->ControlEncoderType, m_pConfig->ControlEncoderReversed);

	if (m_pControl && !m_pControl->Initialize())
	{
		LOGWARN("Control init failed");
		delete m_pControl;
		m_pControl = nullptr;
	}

	LCDLog(TLCDLogType::Startup, "Init mt32emu");
	InitMT32Synth();

	LCDLog(TLCDLogType::Startup, "Init FluidSynth");
	InitSoundFontSynth();

	LCDLog(TLCDLogType::Startup, "Init setBfree");
	InitHammondSynth();

	LCDLog(TLCDLogType::Startup, "Init Synth_Dexed");
	InitDexedSynth();

	LCDLog(TLCDLogType::Startup, "Init OPL3");
	InitOPL3Synth();

	LCDLog(TLCDLogType::Startup, "Init MiniSynth");
	InitMiniSynthSynth();

	LCDLog(TLCDLogType::Startup, "Init Open303");
	InitOpen303Synth();

	LCDLog(TLCDLogType::Startup, "Init Plaits");
	InitPlaitsSynth();

	LCDLog(TLCDLogType::Startup, "Init AMY");
	InitAmySynth();

	LCDLog(TLCDLogType::Startup, "Init Physical");
	InitPhysicalSynth();

	LCDLog(TLCDLogType::Startup, "Init ePiano");
	InitEPianoSynth();

	LCDLog(TLCDLogType::Startup, "Init STK");
	InitStkSynth();

	LCDLog(TLCDLogType::Startup, "Init Aeolus");
	InitAeolusSynth();

	LCDLog(TLCDLogType::Startup, "Init JX10");
	InitJX10Synth();

	LCDLog(TLCDLogType::Startup, "Init OB-Xd");
	InitObxdSynth();

	LCDLog(TLCDLogType::Startup, "Init Piano");
	InitPianoSynth();

	LCDLog(TLCDLogType::Startup, "Init IMFC");
	InitImfcSynth();

	LCDLog(TLCDLogType::Startup, "Init SC-55");
	InitSC55Synth();

	LCDLog(TLCDLogType::Startup, "Init SoundScape");
	InitSoundScapeSynth();

	LCDLog(TLCDLogType::Startup, "Init OPL4");
	InitOPL4Synth();

	LCDLog(TLCDLogType::Startup, "Init SID");
	InitSidSynth();
	LCDLog(TLCDLogType::Startup, "Init Chips");
	InitChipsSynth();
	LCDLog(TLCDLogType::Startup, "Init Theremin");
	InitThereminSynth();
	LCDLog(TLCDLogType::Startup, "Init Sampler");
	InitSamplerSynth();
	LCDLog(TLCDLogType::Startup, "Init AudioPCI");
	InitAudioPCISynth();

	LCDLog(TLCDLogType::Startup, "Init FM Chips");
	InitFMChipsSynth();

	LCDLog(TLCDLogType::Startup, "Init Granular");
	InitGranularSynth();

	LCDLog(TLCDLogType::Startup, "Init Vector");
	InitVectorSynth();

	LCDLog(TLCDLogType::Startup, "Init Faust");
	InitFaustSynth();
	LCDLog(TLCDLogType::Startup, "Init Tape");
	InitTapeSynth();
	LCDLog(TLCDLogType::Startup, "Init Bristol");
	InitBristolSynth();

	LCDLog(TLCDLogType::Startup, "Init TX81Z");
	InitTX81ZSynth();

	LCDLog(TLCDLogType::Startup, "Init CZ-101");
	InitCZ101Synth();

	LCDLog(TLCDLogType::Startup, "Init GZ-70SP");
	InitGZ70SPSynth();

	LCDLog(TLCDLogType::Startup, "Init XG");
	InitXGSynth();

	LCDLog(TLCDLogType::Startup, "Init TG100");
	InitTG100Synth();

	LCDLog(TLCDLogType::Startup, "Init Pd");
	InitPdSynth();

	LCDLog(TLCDLogType::Startup, "Init Combo");
	InitComboSynth();

	LCDLog(TLCDLogType::Startup, "Init Home Keys");
	InitHomeKeysSynth();
	LCDLog(TLCDLogType::Startup, "Init Ensoniq");
	InitEnsoniqSynth();
	LCDLog(TLCDLogType::Startup, "Init Guitar");
	InitGuitarSynth();
	LCDLog(TLCDLogType::Startup, "Init Csound");
	InitCsoundSynth();
	LCDLog(TLCDLogType::Startup, "Init AWE32");
	InitAWE32Synth();
	LCDLog(TLCDLogType::Startup, "Init GUS");
	InitGUSSynth();
	LCDLog(TLCDLogType::Startup, "Init Paula");
	InitPaulaSynth();
	LCDLog(TLCDLogType::Startup, "Init LinnDrum");
	InitLinnDrumSynth();
	LCDLog(TLCDLogType::Startup, "Init DMX");
	InitDmxSynth();
	LCDLog(TLCDLogType::Startup, "Init Pico");
	InitPicoSynth();
	LCDLog(TLCDLogType::Startup, "Init TR-707");
	InitTR707Synth();
	LCDLog(TLCDLogType::Startup, "Init RZ-1");
	InitRZ1Synth();
	LCDLog(TLCDLogType::Startup, "Init MKS-20");
	InitMKS20Synth();
	LCDLog(TLCDLogType::Startup, "Init MIDIverb");
	InitMidiverbSynth();
	LCDLog(TLCDLogType::Startup, "Init Prophet-5");
	InitProphet5Synth();
	LCDLog(TLCDLogType::Startup, "Init Geonkick");
	InitGeonkickSynth();
	LCDLog(TLCDLogType::Startup, "Init ADPCM");
	InitAdpcmSynth();
	LCDLog(TLCDLogType::Startup, "Init Demoscene");
	InitDemosceneSynth();
	LCDLog(TLCDLogType::Startup, "Init Speech");
	InitSpeechSynth();
	LCDLog(TLCDLogType::Startup, "Init SNES");
	InitSnesSynth();

	LCDLog(TLCDLogType::Startup, "Init SC-88");
	InitSC88Synth();

#ifdef ACRSYNTH_JV880
	LCDLog(TLCDLogType::Startup, "Init JV-880");
	InitJV880Synth();
#endif

	// ACRSynth: pořadí výběru enginu tlačítky 3/4 a hlavní stránka OLED (CPanel)
	m_Panel.SetHost(this);
	m_MIDIPlayer.SetHost(this);
	m_Panel.SetPlayer(&m_MIDIPlayer);
	m_Panel.AddEngine(TSynth::MT32, m_pMT32Synth, "MT-32");
	if (m_pSoundFontSynth)
	{
		// ACRSynth: každá skupina SoundFontů (podsložka soundfonts/) je samostatná položka menu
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
	// Bez JV880=1 je engine v menu jako nedostupný s návodem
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

	// Set initial synthesizer
	if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::MT32)
		m_pCurrentSynth = m_pMT32Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::SoundFont)
		m_pCurrentSynth = m_pSoundFontSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Hammond)
		m_pCurrentSynth = m_pHammondSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Dexed)
		m_pCurrentSynth = m_pDexedSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::OPL3)
		m_pCurrentSynth = m_pOPL3Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::MiniSynth)
		m_pCurrentSynth = m_pMiniSynthSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Open303)
		m_pCurrentSynth = m_pOpen303Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Plaits)
		m_pCurrentSynth = m_pPlaitsSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Amy)
		m_pCurrentSynth = m_pAmySynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Physical)
		m_pCurrentSynth = m_pPhysicalSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::EPiano)
		m_pCurrentSynth = m_pEPianoSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Stk)
		m_pCurrentSynth = m_pStkSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Aeolus)
		m_pCurrentSynth = m_pAeolusSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::JX10)
		m_pCurrentSynth = m_pJX10Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Obxd)
		m_pCurrentSynth = m_pObxdSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Piano)
		m_pCurrentSynth = m_pPianoSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Imfc)
		m_pCurrentSynth = m_pImfcSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::SC55)
		m_pCurrentSynth = m_pSC55Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::SoundScape)
		m_pCurrentSynth = m_pSoundScapeSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::OPL4)
		m_pCurrentSynth = m_pOPL4Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::SID)
		m_pCurrentSynth = m_pSidSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Chips)
		m_pCurrentSynth = m_pChipsSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Theremin)
		m_pCurrentSynth = m_pThereminSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Sampler)
		m_pCurrentSynth = m_pSamplerSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::AudioPCI)
		m_pCurrentSynth = m_pAudioPCISynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::FMChips)
		m_pCurrentSynth = m_pFMChipsSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Granular)
		m_pCurrentSynth = m_pGranularSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Vector)
		m_pCurrentSynth = m_pVectorSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Faust)
		m_pCurrentSynth = m_pFaustSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Tape)
		m_pCurrentSynth = m_pTapeSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Bristol)
		m_pCurrentSynth = m_pBristolSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::TX81Z)
		m_pCurrentSynth = m_pTX81ZSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::CZ101)
		m_pCurrentSynth = m_pCZ101Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::GZ70SP)
		m_pCurrentSynth = m_pGZ70SPSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::XG)
		m_pCurrentSynth = m_pXGSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::TG100)
		m_pCurrentSynth = m_pTG100Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Pd)
		m_pCurrentSynth = m_pPdSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Combo)
		m_pCurrentSynth = m_pComboSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::HomeKeys)
		m_pCurrentSynth = m_pHomeKeysSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Ensoniq)
		m_pCurrentSynth = m_pEnsoniqSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::SC88)
		m_pCurrentSynth = m_pSC88Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Guitar)
		m_pCurrentSynth = m_pGuitarSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Csound)
		m_pCurrentSynth = m_pCsoundSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::AWE32)
		m_pCurrentSynth = m_pAWE32Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::GUS)
		m_pCurrentSynth = m_pGUSSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Paula)
		m_pCurrentSynth = m_pPaulaSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::LinnDrum)
		m_pCurrentSynth = m_pLinnDrumSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::DMX)
		m_pCurrentSynth = m_pDmxSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Pico)
		m_pCurrentSynth = m_pPicoSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::TR707)
		m_pCurrentSynth = m_pTR707Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::RZ1)
		m_pCurrentSynth = m_pRZ1Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::MKS20)
		m_pCurrentSynth = m_pMKS20Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::MIDIverb)
		m_pCurrentSynth = m_pMidiverbSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Prophet5)
		m_pCurrentSynth = m_pProphet5Synth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Geonkick)
		m_pCurrentSynth = m_pGeonkickSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Adpcm)
		m_pCurrentSynth = m_pAdpcmSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Demoscene)
		m_pCurrentSynth = m_pDemosceneSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::Speech)
		m_pCurrentSynth = m_pSpeechSynth;
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::SNES)
		m_pCurrentSynth = m_pSnesSynth;
#ifdef ACRSYNTH_JV880
	else if (m_pConfig->SystemDefaultSynth == CConfig::TSystemDefaultSynth::JV880)
		m_pCurrentSynth = m_pJV880Synth;
#endif

	if (!m_pCurrentSynth)
	{
		LOGERR("Preferred synth failed to initialize successfully");

		// Activate any working synth
		if (m_pMT32Synth)
			m_pCurrentSynth = m_pMT32Synth;
		else if (m_pSoundFontSynth)
			m_pCurrentSynth = m_pSoundFontSynth;
		else if (m_pHammondSynth)
			m_pCurrentSynth = m_pHammondSynth;
		else if (m_pDexedSynth)
			m_pCurrentSynth = m_pDexedSynth;
		else if (m_pOPL3Synth)
			m_pCurrentSynth = m_pOPL3Synth;
		else if (m_pMiniSynthSynth)
			m_pCurrentSynth = m_pMiniSynthSynth;
		else if (m_pOpen303Synth)
			m_pCurrentSynth = m_pOpen303Synth;
		else if (m_pPlaitsSynth)
			m_pCurrentSynth = m_pPlaitsSynth;
		else if (m_pAmySynth)
			m_pCurrentSynth = m_pAmySynth;
		else if (m_pPhysicalSynth)
			m_pCurrentSynth = m_pPhysicalSynth;
		else if (m_pEPianoSynth)
			m_pCurrentSynth = m_pEPianoSynth;
		else if (m_pStkSynth)
			m_pCurrentSynth = m_pStkSynth;
		else if (m_pAeolusSynth)
			m_pCurrentSynth = m_pAeolusSynth;
		else if (m_pJX10Synth)
			m_pCurrentSynth = m_pJX10Synth;
		else if (m_pObxdSynth)
			m_pCurrentSynth = m_pObxdSynth;
		else if (m_pPianoSynth)
			m_pCurrentSynth = m_pPianoSynth;
		else if (m_pImfcSynth)
			m_pCurrentSynth = m_pImfcSynth;
		else if (m_pSC55Synth)
			m_pCurrentSynth = m_pSC55Synth;
		else if (m_pSoundScapeSynth)
			m_pCurrentSynth = m_pSoundScapeSynth;
		else if (m_pOPL4Synth)
			m_pCurrentSynth = m_pOPL4Synth;
		else if (m_pSidSynth)
			m_pCurrentSynth = m_pSidSynth;
		else if (m_pChipsSynth)
			m_pCurrentSynth = m_pChipsSynth;
		else if (m_pThereminSynth)
			m_pCurrentSynth = m_pThereminSynth;
		else if (m_pSamplerSynth)
			m_pCurrentSynth = m_pSamplerSynth;
		else if (m_pAudioPCISynth)
			m_pCurrentSynth = m_pAudioPCISynth;
		else if (m_pFMChipsSynth)
			m_pCurrentSynth = m_pFMChipsSynth;
		else if (m_pGranularSynth)
			m_pCurrentSynth = m_pGranularSynth;
		else if (m_pVectorSynth)
			m_pCurrentSynth = m_pVectorSynth;
		else if (m_pFaustSynth)
			m_pCurrentSynth = m_pFaustSynth;
		else if (m_pTapeSynth)
			m_pCurrentSynth = m_pTapeSynth;
		else if (m_pBristolSynth)
			m_pCurrentSynth = m_pBristolSynth;
		else if (m_pTX81ZSynth)
			m_pCurrentSynth = m_pTX81ZSynth;
		else if (m_pCZ101Synth)
			m_pCurrentSynth = m_pCZ101Synth;
		else if (m_pGZ70SPSynth)
			m_pCurrentSynth = m_pGZ70SPSynth;
		else if (m_pXGSynth)
			m_pCurrentSynth = m_pXGSynth;
		else if (m_pTG100Synth)
			m_pCurrentSynth = m_pTG100Synth;
		else if (m_pPdSynth)
			m_pCurrentSynth = m_pPdSynth;
		else if (m_pComboSynth)
			m_pCurrentSynth = m_pComboSynth;
		else if (m_pHomeKeysSynth)
			m_pCurrentSynth = m_pHomeKeysSynth;
		else if (m_pEnsoniqSynth)
			m_pCurrentSynth = m_pEnsoniqSynth;
		else if (m_pSC88Synth)
			m_pCurrentSynth = m_pSC88Synth;
		else if (m_pGuitarSynth)
			m_pCurrentSynth = m_pGuitarSynth;
		else if (m_pCsoundSynth)
			m_pCurrentSynth = m_pCsoundSynth;
		else if (m_pAWE32Synth)
			m_pCurrentSynth = m_pAWE32Synth;
		else if (m_pGUSSynth)
			m_pCurrentSynth = m_pGUSSynth;
		else if (m_pPaulaSynth)
			m_pCurrentSynth = m_pPaulaSynth;
		else if (m_pLinnDrumSynth)
			m_pCurrentSynth = m_pLinnDrumSynth;
		else if (m_pDmxSynth)
			m_pCurrentSynth = m_pDmxSynth;
		else if (m_pPicoSynth)
			m_pCurrentSynth = m_pPicoSynth;
		else if (m_pTR707Synth)
			m_pCurrentSynth = m_pTR707Synth;
		else if (m_pRZ1Synth)
			m_pCurrentSynth = m_pRZ1Synth;
		else if (m_pMKS20Synth)
			m_pCurrentSynth = m_pMKS20Synth;
		else if (m_pMidiverbSynth)
			m_pCurrentSynth = m_pMidiverbSynth;
		else if (m_pProphet5Synth)
			m_pCurrentSynth = m_pProphet5Synth;
		else if (m_pGeonkickSynth)
			m_pCurrentSynth = m_pGeonkickSynth;
		else if (m_pAdpcmSynth)
			m_pCurrentSynth = m_pAdpcmSynth;
		else if (m_pDemosceneSynth)
			m_pCurrentSynth = m_pDemosceneSynth;
		else if (m_pSpeechSynth)
			m_pCurrentSynth = m_pSpeechSynth;
		else if (m_pSnesSynth)
			m_pCurrentSynth = m_pSnesSynth;
#ifdef ACRSYNTH_JV880
		else if (m_pJV880Synth)
			m_pCurrentSynth = m_pJV880Synth;
#endif
		else
		{
			LOGPANIC("No synths available; ROMs/SoundFonts not found");
			return false;
		}
	}

	if (m_pPisound)
		LOGNOTE("Using Pisound MIDI interface");
	else if (m_bSerialMIDIEnabled)
		LOGNOTE("Using serial MIDI interface");

	CCPUThrottle::Get()->DumpStatus();
	SetPowerSaveTimeout(m_pConfig->SystemPowerSaveTimeout);

	// Clear LCD
	if (m_pLCD)
		m_pLCD->Clear();

	// Start audio
	m_pSound->Start();

	// Start other cores
	if (!CMultiCoreSupport::Initialize())
		return false;

	return true;
}

bool CMT32Pi::InitNetwork()
{
	assert(m_pNet == nullptr);

	TNetDeviceType NetDeviceType = NetDeviceTypeUnknown;

	if (m_pConfig->NetworkMode == CConfig::TNetworkMode::WiFi)
	{
		LOGNOTE("Initializing Wi-Fi");

		if (m_WLAN.Initialize() && m_WPASupplicant.Initialize())
			NetDeviceType = NetDeviceTypeWLAN;
		else
			LOGERR("Failed to initialize Wi-Fi");
	}
	else if (m_pConfig->NetworkMode == CConfig::TNetworkMode::Ethernet)
	{
		LOGNOTE("Initializing Ethernet");
		NetDeviceType = NetDeviceTypeEthernet;
	}

	if (NetDeviceType != NetDeviceTypeUnknown)
	{
		if (m_pConfig->NetworkDHCP)
			m_pNet = new CNetSubSystem(0, 0, 0, 0, m_pConfig->NetworkHostname, NetDeviceType);
		else
			m_pNet = new CNetSubSystem(
				m_pConfig->NetworkIPAddress.Get(),
				m_pConfig->NetworkSubnetMask.Get(),
				m_pConfig->NetworkDefaultGateway.Get(),
				m_pConfig->NetworkDNSServer.Get(),
				m_pConfig->NetworkHostname,
				NetDeviceType
			);

		if (!m_pNet->Initialize(false))
		{
			LOGERR("Failed to initialize network subsystem");
			delete m_pNet;
			m_pNet = nullptr;
		}

		m_pNetDevice = CNetDevice::GetNetDevice(NetDeviceType);
	}

	return m_pNet != nullptr;
}

bool CMT32Pi::InitMT32Synth()
{
	assert(m_pMT32Synth == nullptr);

	m_pMT32Synth = new CMT32Synth(m_pConfig->AudioSampleRate, m_pConfig->MT32EmuGain, m_pConfig->MT32EmuReverbGain, m_pConfig->MT32EmuResamplerQuality);
	if (!m_pMT32Synth->Initialize())
	{
		LOGWARN("mt32emu init failed; no ROMs present?");
		m_Panel.SetInitError(TSynth::MT32, m_pMT32Synth->GetInitError());
		delete m_pMT32Synth;
		m_pMT32Synth = nullptr;
		return false;
	}

	// Set initial MT-32 channel assignment from config
	if (m_pConfig->MT32EmuMIDIChannels == CMT32Synth::TMIDIChannels::Alternate)
		m_pMT32Synth->SetMIDIChannels(m_pConfig->MT32EmuMIDIChannels);

	// Set MT-32 reversed stereo option from config
	m_pMT32Synth->SetReversedStereo(m_pConfig->MT32EmuReversedStereo);

	m_pMT32Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitSoundFontSynth()
{
	assert(m_pSoundFontSynth == nullptr);

	m_pSoundFontSynth = new CSoundFontSynth(m_pConfig->AudioSampleRate);
	if (!m_pSoundFontSynth->Initialize())
	{
		LOGWARN("FluidSynth init failed; no SoundFonts present?");
		m_Panel.SetInitError(TSynth::SoundFont, m_pSoundFontSynth->GetInitError());
		delete m_pSoundFontSynth;
		m_pSoundFontSynth = nullptr;
		return false;
	}

	m_pSoundFontSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitHammondSynth()
{
	assert(m_pHammondSynth == nullptr);

	m_pHammondSynth = new CHammondSynth(m_pConfig->AudioSampleRate);
	if (!m_pHammondSynth->Initialize())
	{
		LOGWARN("setBfree init failed");
		m_Panel.SetInitError(TSynth::Hammond, m_pHammondSynth->GetInitError());
		delete m_pHammondSynth;
		m_pHammondSynth = nullptr;
		return false;
	}

	m_pHammondSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitDexedSynth()
{
	assert(m_pDexedSynth == nullptr);

	m_pDexedSynth = new CDexedSynth(m_pConfig->AudioSampleRate);
	if (!m_pDexedSynth->Initialize())
	{
		LOGWARN("Synth_Dexed init failed");
		m_Panel.SetInitError(TSynth::Dexed, m_pDexedSynth->GetInitError());
		delete m_pDexedSynth;
		m_pDexedSynth = nullptr;
		return false;
	}

	m_pDexedSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitOPL3Synth()
{
	assert(m_pOPL3Synth == nullptr);

	m_pOPL3Synth = new COPL3Synth(m_pConfig->AudioSampleRate);
	if (!m_pOPL3Synth->Initialize())
	{
		LOGWARN("OPL3 init failed");
		m_Panel.SetInitError(TSynth::OPL3, m_pOPL3Synth->GetInitError());
		delete m_pOPL3Synth;
		m_pOPL3Synth = nullptr;
		return false;
	}

	m_pOPL3Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitMiniSynthSynth()
{
	assert(m_pMiniSynthSynth == nullptr);

	m_pMiniSynthSynth = new CMiniSynthSynth(m_pConfig->AudioSampleRate);
	if (!m_pMiniSynthSynth->Initialize())
	{
		LOGWARN("MiniSynth init failed");
		m_Panel.SetInitError(TSynth::MiniSynth, m_pMiniSynthSynth->GetInitError());
		delete m_pMiniSynthSynth;
		m_pMiniSynthSynth = nullptr;
		return false;
	}

	m_pMiniSynthSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitOpen303Synth()
{
	assert(m_pOpen303Synth == nullptr);

	m_pOpen303Synth = new COpen303Synth(m_pConfig->AudioSampleRate);
	if (!m_pOpen303Synth->Initialize())
	{
		LOGWARN("Open303 init failed");
		m_Panel.SetInitError(TSynth::Open303, m_pOpen303Synth->GetInitError());
		delete m_pOpen303Synth;
		m_pOpen303Synth = nullptr;
		return false;
	}

	m_pOpen303Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitPlaitsSynth()
{
	assert(m_pPlaitsSynth == nullptr);

	m_pPlaitsSynth = new CPlaitsSynth(m_pConfig->AudioSampleRate);
	if (!m_pPlaitsSynth->Initialize())
	{
		LOGWARN("Plaits init failed");
		m_Panel.SetInitError(TSynth::Plaits, m_pPlaitsSynth->GetInitError());
		delete m_pPlaitsSynth;
		m_pPlaitsSynth = nullptr;
		return false;
	}

	m_pPlaitsSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitAmySynth()
{
	assert(m_pAmySynth == nullptr);

	m_pAmySynth = new CAmySynth(m_pConfig->AudioSampleRate);
	if (!m_pAmySynth->Initialize())
	{
		LOGWARN("AMY init failed");
		m_Panel.SetInitError(TSynth::Amy, m_pAmySynth->GetInitError());
		delete m_pAmySynth;
		m_pAmySynth = nullptr;
		return false;
	}

	m_pAmySynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitPhysicalSynth()
{
	assert(m_pPhysicalSynth == nullptr);

	m_pPhysicalSynth = new CPhysicalSynth(m_pConfig->AudioSampleRate);
	if (!m_pPhysicalSynth->Initialize())
	{
		LOGWARN("Physical init failed");
		m_Panel.SetInitError(TSynth::Physical, m_pPhysicalSynth->GetInitError());
		delete m_pPhysicalSynth;
		m_pPhysicalSynth = nullptr;
		return false;
	}

	m_pPhysicalSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitEPianoSynth()
{
	assert(m_pEPianoSynth == nullptr);

	m_pEPianoSynth = new CEPianoSynth(m_pConfig->AudioSampleRate);
	if (!m_pEPianoSynth->Initialize())
	{
		LOGWARN("ePiano init failed");
		m_Panel.SetInitError(TSynth::EPiano, m_pEPianoSynth->GetInitError());
		delete m_pEPianoSynth;
		m_pEPianoSynth = nullptr;
		return false;
	}

	m_pEPianoSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitStkSynth()
{
	assert(m_pStkSynth == nullptr);

	m_pStkSynth = new CStkSynth(m_pConfig->AudioSampleRate);
	if (!m_pStkSynth->Initialize())
	{
		LOGWARN("STK init failed");
		m_Panel.SetInitError(TSynth::Stk, m_pStkSynth->GetInitError());
		delete m_pStkSynth;
		m_pStkSynth = nullptr;
		return false;
	}

	m_pStkSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitAeolusSynth()
{
	assert(m_pAeolusSynth == nullptr);

	m_pAeolusSynth = new CAeolusSynth(m_pConfig->AudioSampleRate);
	if (!m_pAeolusSynth->Initialize())
	{
		LOGWARN("Aeolus init failed");
		m_Panel.SetInitError(TSynth::Aeolus, m_pAeolusSynth->GetInitError());
		delete m_pAeolusSynth;
		m_pAeolusSynth = nullptr;
		return false;
	}

	m_pAeolusSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitJX10Synth()
{
	assert(m_pJX10Synth == nullptr);

	m_pJX10Synth = new CJX10Synth(m_pConfig->AudioSampleRate);
	if (!m_pJX10Synth->Initialize())
	{
		LOGWARN("JX10 init failed");
		m_Panel.SetInitError(TSynth::JX10, m_pJX10Synth->GetInitError());
		delete m_pJX10Synth;
		m_pJX10Synth = nullptr;
		return false;
	}

	m_pJX10Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitObxdSynth()
{
	assert(m_pObxdSynth == nullptr);

	m_pObxdSynth = new CObxdSynth(m_pConfig->AudioSampleRate);
	if (!m_pObxdSynth->Initialize())
	{
		LOGWARN("OB-Xd init failed");
		m_Panel.SetInitError(TSynth::Obxd, m_pObxdSynth->GetInitError());
		delete m_pObxdSynth;
		m_pObxdSynth = nullptr;
		return false;
	}

	m_pObxdSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitPianoSynth()
{
	assert(m_pPianoSynth == nullptr);

	m_pPianoSynth = new CPianoSynth(m_pConfig->AudioSampleRate);
	if (!m_pPianoSynth->Initialize())
	{
		LOGWARN("Piano init failed");
		m_Panel.SetInitError(TSynth::Piano, m_pPianoSynth->GetInitError());
		delete m_pPianoSynth;
		m_pPianoSynth = nullptr;
		return false;
	}

	m_pPianoSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitImfcSynth()
{
	assert(m_pImfcSynth == nullptr);

	m_pImfcSynth = new CImfcSynth(m_pConfig->AudioSampleRate);
	if (!m_pImfcSynth->Initialize())
	{
		LOGWARN("IMFC init failed");
		m_Panel.SetInitError(TSynth::Imfc, m_pImfcSynth->GetInitError());
		delete m_pImfcSynth;
		m_pImfcSynth = nullptr;
		return false;
	}

	m_pImfcSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitSoundScapeSynth()
{
	assert(m_pSoundScapeSynth == nullptr);

	m_pSoundScapeSynth = new CSoundScapeSynth(m_pConfig->AudioSampleRate);
	if (!m_pSoundScapeSynth->Initialize())
	{
		LOGWARN("SoundScape init failed (ROM / firmware missing?)");
		m_Panel.SetInitError(TSynth::SoundScape, m_pSoundScapeSynth->GetInitError());
		delete m_pSoundScapeSynth;
		m_pSoundScapeSynth = nullptr;
		return false;
	}

	m_pSoundScapeSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitOPL4Synth()
{
	assert(m_pOPL4Synth == nullptr);

	m_pOPL4Synth = new COPL4Synth(m_pConfig->AudioSampleRate);
	if (!m_pOPL4Synth->Initialize())
	{
		LOGWARN("OPL4 init failed (YRW801 ROM missing?)");
		m_Panel.SetInitError(TSynth::OPL4, m_pOPL4Synth->GetInitError());
		delete m_pOPL4Synth;
		m_pOPL4Synth = nullptr;
		return false;
	}

	m_pOPL4Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitSidSynth()
{
	assert(m_pSidSynth == nullptr);

	m_pSidSynth = new CSidSynth(m_pConfig->AudioSampleRate);
	if (!m_pSidSynth->Initialize())
	{
		LOGWARN("SID init failed");
		m_Panel.SetInitError(TSynth::SID, m_pSidSynth->GetInitError());
		delete m_pSidSynth;
		m_pSidSynth = nullptr;
		return false;
	}

	m_pSidSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitChipsSynth()
{
	assert(m_pChipsSynth == nullptr);

	m_pChipsSynth = new CChipsSynth(m_pConfig->AudioSampleRate);
	if (!m_pChipsSynth->Initialize())
	{
		LOGWARN("Chips init failed");
		m_Panel.SetInitError(TSynth::Chips, m_pChipsSynth->GetInitError());
		delete m_pChipsSynth;
		m_pChipsSynth = nullptr;
		return false;
	}

	m_pChipsSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitThereminSynth()
{
	assert(m_pThereminSynth == nullptr);

	m_pThereminSynth = new CThereminSynth(m_pConfig->AudioSampleRate);
	if (!m_pThereminSynth->Initialize())
	{
		LOGWARN("Theremin init failed");
		m_Panel.SetInitError(TSynth::Theremin, m_pThereminSynth->GetInitError());
		delete m_pThereminSynth;
		m_pThereminSynth = nullptr;
		return false;
	}

	m_pThereminSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitSamplerSynth()
{
	assert(m_pSamplerSynth == nullptr);

	m_pSamplerSynth = new CSamplerSynth(m_pConfig->AudioSampleRate);
	if (!m_pSamplerSynth->Initialize())
	{
		LOGWARN("Sampler init failed (no Akai / E-mu images?)");
		m_Panel.SetInitError(TSynth::Sampler, m_pSamplerSynth->GetInitError());
		delete m_pSamplerSynth;
		m_pSamplerSynth = nullptr;
		return false;
	}

	m_pSamplerSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitAudioPCISynth()
{
	assert(m_pAudioPCISynth == nullptr);

	m_pAudioPCISynth = new CAudioPCISynth(m_pConfig->AudioSampleRate);
	if (!m_pAudioPCISynth->Initialize())
	{
		LOGWARN("AudioPCI init failed (no eapci*.ecw banks?)");
		m_Panel.SetInitError(TSynth::AudioPCI, m_pAudioPCISynth->GetInitError());
		delete m_pAudioPCISynth;
		m_pAudioPCISynth = nullptr;
		return false;
	}

	m_pAudioPCISynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitFMChipsSynth()
{
	assert(m_pFMChipsSynth == nullptr);

	m_pFMChipsSynth = new CFMChipsSynth(m_pConfig->AudioSampleRate);
	if (!m_pFMChipsSynth->Initialize())
	{
		LOGWARN("FM Chips init failed");
		m_Panel.SetInitError(TSynth::FMChips, m_pFMChipsSynth->GetInitError());
		delete m_pFMChipsSynth;
		m_pFMChipsSynth = nullptr;
		return false;
	}

	m_pFMChipsSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitGranularSynth()
{
	assert(m_pGranularSynth == nullptr);

	m_pGranularSynth = new CGranularSynth(m_pConfig->AudioSampleRate);
	if (!m_pGranularSynth->Initialize())
	{
		LOGWARN("Granular init failed");
		m_Panel.SetInitError(TSynth::Granular, m_pGranularSynth->GetInitError());
		delete m_pGranularSynth;
		m_pGranularSynth = nullptr;
		return false;
	}

	m_pGranularSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitVectorSynth()
{
	assert(m_pVectorSynth == nullptr);

	m_pVectorSynth = new CVectorSynth(m_pConfig->AudioSampleRate);
	if (!m_pVectorSynth->Initialize())
	{
		LOGWARN("Vector init failed");
		m_Panel.SetInitError(TSynth::Vector, m_pVectorSynth->GetInitError());
		delete m_pVectorSynth;
		m_pVectorSynth = nullptr;
		return false;
	}

	m_pVectorSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitFaustSynth()
{
	assert(m_pFaustSynth == nullptr);

	m_pFaustSynth = new CFaustSynth(m_pConfig->AudioSampleRate);
	if (!m_pFaustSynth->Initialize())
	{
		LOGWARN("Faust init failed");
		m_Panel.SetInitError(TSynth::Faust, m_pFaustSynth->GetInitError());
		delete m_pFaustSynth;
		m_pFaustSynth = nullptr;
		return false;
	}

	m_pFaustSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitTapeSynth()
{
	assert(m_pTapeSynth == nullptr);

	m_pTapeSynth = new CTapeSynth(m_pConfig->AudioSampleRate);
	if (!m_pTapeSynth->Initialize())
	{
		LOGWARN("Tape init failed");
		m_Panel.SetInitError(TSynth::Tape, m_pTapeSynth->GetInitError());
		delete m_pTapeSynth;
		m_pTapeSynth = nullptr;
		return false;
	}

	m_pTapeSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitBristolSynth()
{
	assert(m_pBristolSynth == nullptr);

	m_pBristolSynth = new CBristolSynth(m_pConfig->AudioSampleRate);
	if (!m_pBristolSynth->Initialize())
	{
		LOGWARN("Bristol init failed");
		m_Panel.SetInitError(TSynth::Bristol, m_pBristolSynth->GetInitError());
		delete m_pBristolSynth;
		m_pBristolSynth = nullptr;
		return false;
	}

	m_pBristolSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitTX81ZSynth()
{
	assert(m_pTX81ZSynth == nullptr);

	m_pTX81ZSynth = new CTX81ZSynth(m_pConfig->AudioSampleRate);
	if (!m_pTX81ZSynth->Initialize())
	{
		LOGWARN("TX81Z init failed");
		m_Panel.SetInitError(TSynth::TX81Z, m_pTX81ZSynth->GetInitError());
		delete m_pTX81ZSynth;
		m_pTX81ZSynth = nullptr;
		return false;
	}

	m_pTX81ZSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitCZ101Synth()
{
	assert(m_pCZ101Synth == nullptr);

	m_pCZ101Synth = new CCZ101Synth(m_pConfig->AudioSampleRate);
	if (!m_pCZ101Synth->Initialize())
	{
		LOGWARN("CZ-101 init failed");
		m_Panel.SetInitError(TSynth::CZ101, m_pCZ101Synth->GetInitError());
		delete m_pCZ101Synth;
		m_pCZ101Synth = nullptr;
		return false;
	}

	m_pCZ101Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitGZ70SPSynth()
{
	assert(m_pGZ70SPSynth == nullptr);

	m_pGZ70SPSynth = new CGZ70SPSynth(m_pConfig->AudioSampleRate);
	if (!m_pGZ70SPSynth->Initialize())
	{
		LOGWARN("GZ-70SP init failed");
		m_Panel.SetInitError(TSynth::GZ70SP, m_pGZ70SPSynth->GetInitError());
		delete m_pGZ70SPSynth;
		m_pGZ70SPSynth = nullptr;
		return false;
	}

	m_pGZ70SPSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitXGSynth()
{
	assert(m_pXGSynth == nullptr);

	m_pXGSynth = new CXGSynth(m_pConfig->AudioSampleRate);
	if (!m_pXGSynth->Initialize())
	{
		LOGWARN("XG init failed");
		m_Panel.SetInitError(TSynth::XG, m_pXGSynth->GetInitError());
		delete m_pXGSynth;
		m_pXGSynth = nullptr;
		return false;
	}

	m_pXGSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitTG100Synth()
{
	assert(m_pTG100Synth == nullptr);

	m_pTG100Synth = new CTG100Synth(m_pConfig->AudioSampleRate);
	if (!m_pTG100Synth->Initialize())
	{
		LOGWARN("TG100 init failed");
		m_Panel.SetInitError(TSynth::TG100, m_pTG100Synth->GetInitError());
		delete m_pTG100Synth;
		m_pTG100Synth = nullptr;
		return false;
	}

	m_pTG100Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitPdSynth()
{
	assert(m_pPdSynth == nullptr);

	m_pPdSynth = new CPdSynth(m_pConfig->AudioSampleRate);
	if (!m_pPdSynth->Initialize())
	{
		LOGWARN("Pd init failed");
		m_Panel.SetInitError(TSynth::Pd, m_pPdSynth->GetInitError());
		delete m_pPdSynth;
		m_pPdSynth = nullptr;
		return false;
	}

	m_pPdSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitComboSynth()
{
	assert(m_pComboSynth == nullptr);

	m_pComboSynth = new CComboSynth(m_pConfig->AudioSampleRate);
	if (!m_pComboSynth->Initialize())
	{
		LOGWARN("Combo init failed");
		m_Panel.SetInitError(TSynth::Combo, m_pComboSynth->GetInitError());
		delete m_pComboSynth;
		m_pComboSynth = nullptr;
		return false;
	}

	m_pComboSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitHomeKeysSynth()
{
	assert(m_pHomeKeysSynth == nullptr);

	m_pHomeKeysSynth = new CHomeKeysSynth(m_pConfig->AudioSampleRate);
	if (!m_pHomeKeysSynth->Initialize())
	{
		LOGWARN("Home Keys init failed");
		m_Panel.SetInitError(TSynth::HomeKeys, m_pHomeKeysSynth->GetInitError());
		delete m_pHomeKeysSynth;
		m_pHomeKeysSynth = nullptr;
		return false;
	}

	m_pHomeKeysSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitEnsoniqSynth()
{
	assert(m_pEnsoniqSynth == nullptr);

	m_pEnsoniqSynth = new CEnsoniqSynth(m_pConfig->AudioSampleRate);
	if (!m_pEnsoniqSynth->Initialize())
	{
		LOGWARN("Ensoniq init failed");
		m_Panel.SetInitError(TSynth::Ensoniq, m_pEnsoniqSynth->GetInitError());
		delete m_pEnsoniqSynth;
		m_pEnsoniqSynth = nullptr;
		return false;
	}

	m_pEnsoniqSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitSC88Synth()
{
	assert(m_pSC88Synth == nullptr);

	m_pSC88Synth = new CSC88Synth(m_pConfig->AudioSampleRate);
	if (!m_pSC88Synth->Initialize())
	{
		LOGWARN("SC-88 init failed");
		m_Panel.SetInitError(TSynth::SC88, m_pSC88Synth->GetInitError());
		delete m_pSC88Synth;
		m_pSC88Synth = nullptr;
		return false;
	}

	m_pSC88Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitGuitarSynth()
{
	assert(m_pGuitarSynth == nullptr);

	m_pGuitarSynth = new CGuitarSynth(m_pConfig->AudioSampleRate);
	if (!m_pGuitarSynth->Initialize())
	{
		LOGWARN("Guitar init failed");
		m_Panel.SetInitError(TSynth::Guitar, m_pGuitarSynth->GetInitError());
		delete m_pGuitarSynth;
		m_pGuitarSynth = nullptr;
		return false;
	}

	m_pGuitarSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitCsoundSynth()
{
	assert(m_pCsoundSynth == nullptr);

	m_pCsoundSynth = new CCsoundSynth(m_pConfig->AudioSampleRate);
	if (!m_pCsoundSynth->Initialize())
	{
		LOGWARN("Csound init failed");
		m_Panel.SetInitError(TSynth::Csound, m_pCsoundSynth->GetInitError());
		delete m_pCsoundSynth;
		m_pCsoundSynth = nullptr;
		return false;
	}

	m_pCsoundSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitAWE32Synth()
{
	assert(m_pAWE32Synth == nullptr);

	m_pAWE32Synth = new CAwe32Synth(m_pConfig->AudioSampleRate);
	if (!m_pAWE32Synth->Initialize())
	{
		LOGWARN("AWE32 init failed");
		m_Panel.SetInitError(TSynth::AWE32, m_pAWE32Synth->GetInitError());
		delete m_pAWE32Synth;
		m_pAWE32Synth = nullptr;
		return false;
	}

	m_pAWE32Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitGUSSynth()
{
	assert(m_pGUSSynth == nullptr);

	m_pGUSSynth = new CGusSynth(m_pConfig->AudioSampleRate);
	if (!m_pGUSSynth->Initialize())
	{
		LOGWARN("GUS init failed");
		m_Panel.SetInitError(TSynth::GUS, m_pGUSSynth->GetInitError());
		delete m_pGUSSynth;
		m_pGUSSynth = nullptr;
		return false;
	}

	m_pGUSSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitPaulaSynth()
{
	assert(m_pPaulaSynth == nullptr);

	m_pPaulaSynth = new CPaulaSynth(m_pConfig->AudioSampleRate);
	if (!m_pPaulaSynth->Initialize())
	{
		LOGWARN("Paula init failed");
		m_Panel.SetInitError(TSynth::Paula, m_pPaulaSynth->GetInitError());
		delete m_pPaulaSynth;
		m_pPaulaSynth = nullptr;
		return false;
	}

	m_pPaulaSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitLinnDrumSynth()
{
	assert(m_pLinnDrumSynth == nullptr);

	m_pLinnDrumSynth = new CLinnDrumSynth(m_pConfig->AudioSampleRate);
	if (!m_pLinnDrumSynth->Initialize())
	{
		LOGWARN("LinnDrum init failed");
		m_Panel.SetInitError(TSynth::LinnDrum, m_pLinnDrumSynth->GetInitError());
		delete m_pLinnDrumSynth;
		m_pLinnDrumSynth = nullptr;
		return false;
	}

	m_pLinnDrumSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitDmxSynth()
{
	assert(m_pDmxSynth == nullptr);

	m_pDmxSynth = new CDmxSynth(m_pConfig->AudioSampleRate);
	if (!m_pDmxSynth->Initialize())
	{
		LOGWARN("DMX init failed");
		m_Panel.SetInitError(TSynth::DMX, m_pDmxSynth->GetInitError());
		delete m_pDmxSynth;
		m_pDmxSynth = nullptr;
		return false;
	}

	m_pDmxSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitPicoSynth()
{
	assert(m_pPicoSynth == nullptr);

	m_pPicoSynth = new CPicoSynth(m_pConfig->AudioSampleRate);
	if (!m_pPicoSynth->Initialize())
	{
		LOGWARN("Pico init failed");
		m_Panel.SetInitError(TSynth::Pico, m_pPicoSynth->GetInitError());
		delete m_pPicoSynth;
		m_pPicoSynth = nullptr;
		return false;
	}

	m_pPicoSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitTR707Synth()
{
	assert(m_pTR707Synth == nullptr);

	m_pTR707Synth = new CTR707Synth(m_pConfig->AudioSampleRate);
	if (!m_pTR707Synth->Initialize())
	{
		LOGWARN("TR-707 init failed");
		m_Panel.SetInitError(TSynth::TR707, m_pTR707Synth->GetInitError());
		delete m_pTR707Synth;
		m_pTR707Synth = nullptr;
		return false;
	}

	m_pTR707Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitRZ1Synth()
{
	assert(m_pRZ1Synth == nullptr);

	m_pRZ1Synth = new CRZ1Synth(m_pConfig->AudioSampleRate);
	if (!m_pRZ1Synth->Initialize())
	{
		LOGWARN("RZ-1 init failed");
		m_Panel.SetInitError(TSynth::RZ1, m_pRZ1Synth->GetInitError());
		delete m_pRZ1Synth;
		m_pRZ1Synth = nullptr;
		return false;
	}

	m_pRZ1Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitMKS20Synth()
{
	assert(m_pMKS20Synth == nullptr);

	m_pMKS20Synth = new CMKS20Synth(m_pConfig->AudioSampleRate);
	if (!m_pMKS20Synth->Initialize())
	{
		LOGWARN("MKS-20 init failed");
		m_Panel.SetInitError(TSynth::MKS20, m_pMKS20Synth->GetInitError());
		delete m_pMKS20Synth;
		m_pMKS20Synth = nullptr;
		return false;
	}

	m_pMKS20Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitMidiverbSynth()
{
	assert(m_pMidiverbSynth == nullptr);

	m_pMidiverbSynth = new CMidiverbSynth(m_pConfig->AudioSampleRate);
	if (!m_pMidiverbSynth->Initialize())
	{
		LOGWARN("MIDIverb init failed");
		m_Panel.SetInitError(TSynth::MIDIverb, m_pMidiverbSynth->GetInitError());
		delete m_pMidiverbSynth;
		m_pMidiverbSynth = nullptr;
		return false;
	}

	m_pMidiverbSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitProphet5Synth()
{
	assert(m_pProphet5Synth == nullptr);

	m_pProphet5Synth = new CProphet5Synth(m_pConfig->AudioSampleRate);
	if (!m_pProphet5Synth->Initialize())
	{
		LOGWARN("Prophet-5 init failed");
		m_Panel.SetInitError(TSynth::Prophet5, m_pProphet5Synth->GetInitError());
		delete m_pProphet5Synth;
		m_pProphet5Synth = nullptr;
		return false;
	}

	m_pProphet5Synth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitGeonkickSynth()
{
	assert(m_pGeonkickSynth == nullptr);

	m_pGeonkickSynth = new CGeonkickSynth(m_pConfig->AudioSampleRate);
	if (!m_pGeonkickSynth->Initialize())
	{
		LOGWARN("Geonkick init failed");
		m_Panel.SetInitError(TSynth::Geonkick, m_pGeonkickSynth->GetInitError());
		delete m_pGeonkickSynth;
		m_pGeonkickSynth = nullptr;
		return false;
	}

	m_pGeonkickSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitAdpcmSynth()
{
	assert(m_pAdpcmSynth == nullptr);

	m_pAdpcmSynth = new CAdpcmSynth(m_pConfig->AudioSampleRate);
	if (!m_pAdpcmSynth->Initialize())
	{
		LOGWARN("ADPCM init failed");
		m_Panel.SetInitError(TSynth::Adpcm, m_pAdpcmSynth->GetInitError());
		delete m_pAdpcmSynth;
		m_pAdpcmSynth = nullptr;
		return false;
	}

	m_pAdpcmSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitDemosceneSynth()
{
	assert(m_pDemosceneSynth == nullptr);

	m_pDemosceneSynth = new CDemosceneSynth(m_pConfig->AudioSampleRate);
	if (!m_pDemosceneSynth->Initialize())
	{
		LOGWARN("Demoscene init failed");
		m_Panel.SetInitError(TSynth::Demoscene, m_pDemosceneSynth->GetInitError());
		delete m_pDemosceneSynth;
		m_pDemosceneSynth = nullptr;
		return false;
	}

	m_pDemosceneSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitSpeechSynth()
{
	assert(m_pSpeechSynth == nullptr);

	m_pSpeechSynth = new CSpeechSynth(m_pConfig->AudioSampleRate);
	if (!m_pSpeechSynth->Initialize())
	{
		LOGWARN("Speech init failed");
		m_Panel.SetInitError(TSynth::Speech, m_pSpeechSynth->GetInitError());
		delete m_pSpeechSynth;
		m_pSpeechSynth = nullptr;
		return false;
	}

	m_pSpeechSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitSnesSynth()
{
	assert(m_pSnesSynth == nullptr);

	m_pSnesSynth = new CSnesSynth(m_pConfig->AudioSampleRate);
	if (!m_pSnesSynth->Initialize())
	{
		LOGWARN("SNES init failed");
		m_Panel.SetInitError(TSynth::SNES, m_pSnesSynth->GetInitError());
		delete m_pSnesSynth;
		m_pSnesSynth = nullptr;
		return false;
	}

	m_pSnesSynth->SetUserInterface(&m_UserInterface);

	return true;
}

bool CMT32Pi::InitSC55Synth()
{
	assert(m_pSC55Synth == nullptr);

	m_pSC55Synth = new CSC55Synth(m_pConfig->AudioSampleRate);
	if (!m_pSC55Synth->Initialize())
	{
		LOGWARN("SC-55 init failed (ROMs missing?)");
		m_Panel.SetInitError(TSynth::SC55, m_pSC55Synth->GetInitError());
		delete m_pSC55Synth;
		m_pSC55Synth = nullptr;
		return false;
	}

	m_pSC55Synth->SetUserInterface(&m_UserInterface);

	return true;
}

#ifdef ACRSYNTH_JV880
bool CMT32Pi::InitJV880Synth()
{
	assert(m_pJV880Synth == nullptr);

	m_pJV880Synth = new CJV880Synth(m_pConfig->AudioSampleRate);
	if (!m_pJV880Synth->Initialize())
	{
		LOGWARN("JV-880 init failed");
		m_Panel.SetInitError(TSynth::JV880, m_pJV880Synth->GetInitError());
		delete m_pJV880Synth;
		m_pJV880Synth = nullptr;
		return false;
	}

	m_pJV880Synth->SetUserInterface(&m_UserInterface);

	return true;
}
#endif

void CMT32Pi::MainTask()
{
	CScheduler* const pScheduler = CScheduler::Get();

	LOGNOTE("Main task on Core 0 starting up");

	Awaken();

	while (m_bRunning)
	{
		// Process MIDI data
		UpdateMIDI();

		// Process network packets
		UpdateNetwork();

		// Update controls
		if (m_pControl)
			m_pControl->Update();

		// Process events
		ProcessEventQueue();

		// ACRSynth: MIDI file player
		m_Panel.UpdatePlayer(m_pCurrentSynth, CTimer::GetClockTicks());

		const unsigned int nTicks = m_pTimer->GetTicks();

		// Update activity LED
		if (m_bLEDOn && (nTicks - m_nLEDOnTime) >= MSEC2HZ(LEDTimeoutMillis))
		{
			m_pActLED->Off();
			m_bLEDOn = false;
		}

		// Check for active sensing timeout
		if (m_bActiveSenseFlag && (nTicks > m_nActiveSenseTime) && (nTicks - m_nActiveSenseTime) >= MSEC2HZ(ActiveSenseTimeoutMillis))
		{
			m_pCurrentSynth->AllSoundOff();
			m_bActiveSenseFlag = false;
			LOGNOTE("Active sense timeout - turning notes off");
		}

		// Update power management
		if (m_pCurrentSynth->IsActive())
			Awaken();

#ifdef MONITOR_TEMPERATURE
		if (nTicks - m_nTempUpdateTime >= MSEC2HZ(5000))
		{
			const unsigned int nTemp = CCPUThrottle::Get()->GetTemperature();
			LOGDBG("Temperature: %dC", nTemp);
			LCDLog(TLCDLogType::Notice, "Temp: %dC", nTemp);
			m_nTempUpdateTime = nTicks;
		}
#endif

		CPower::Update();

		// Check for deferred SoundFont switch
		if (m_bDeferredSoundFontSwitchFlag)
		{
			// Delay switch if scrolling a long SoundFont name
			if (m_UserInterface.IsScrolling())
				m_nDeferredSoundFontSwitchTime = nTicks;
			else if ((nTicks - m_nDeferredSoundFontSwitchTime) >= static_cast<unsigned int>(m_pConfig->ControlSwitchTimeout) * HZ)
			{
				SwitchSoundFont(m_nDeferredSoundFontSwitchIndex);
				m_bDeferredSoundFontSwitchFlag = false;

				// Trigger an awaken so we don't immediately go to sleep
				Awaken();
			}
		}

		// Check for USB PnP events
		UpdateUSB();

		// Allow other tasks to run
		pScheduler->Yield();
	}


	// Stop audio
	m_pSound->Cancel();

	// Wait for UI task to finish
	while (!m_bUITaskDone)
		;
}

void CMT32Pi::UITask()
{
	LOGNOTE("UI task on Core 1 starting up");

	const bool bMisterEnabled = m_pConfig->ControlMister;

	// Nothing for this core to do; bail out
	if (!(m_pLCD || bMisterEnabled || m_pInfoScreen))
	{
		m_bUITaskDone = true;
		return;
	}

	// Display current MT-32 ROM version/SoundFont
	m_pCurrentSynth->ReportStatus();

	while (m_bRunning)
	{
		const unsigned int nTicks = CTimer::GetClockTicks();

		// Update LCD
		if (m_pLCD && (nTicks - m_nLCDUpdateTime) >= Utility::MillisToTicks(LCDUpdatePeriodMillis))
		{
			m_UserInterface.Update(*m_pLCD, *m_pCurrentSynth, nTicks);
			m_nLCDUpdateTime = nTicks;
		}

		// Informační displej ~25 Hz
		if (m_pInfoScreen && (nTicks - m_nInfoUpdateTime) >= Utility::MillisToTicks(40u))
		{
			UpdateInfoScreen(nTicks);
			m_nInfoUpdateTime = nTicks;
		}

		// Poll MiSTer interface
		if (bMisterEnabled && (nTicks - m_nMisterUpdateTime) >= Utility::MillisToTicks(MisterUpdatePeriodMillis))
		{
			TMisterStatus Status{TMisterSynth::Unknown, 0xFF, 0xFF};

			if (m_pCurrentSynth == m_pMT32Synth)
				Status.Synth = TMisterSynth::MT32;
			else if (m_pCurrentSynth == m_pSoundFontSynth)
				Status.Synth = TMisterSynth::SoundFont;

			if (m_pMT32Synth)
				Status.MT32ROMSet = static_cast<u8>(m_pMT32Synth->GetROMSet());

			if (m_pSoundFontSynth)
				Status.SoundFontIndex = m_pSoundFontSynth->GetSoundFontIndex();

			m_MisterControl.Update(Status);
			m_nMisterUpdateTime = nTicks;
		}
	}

	// Clear screen
	if (m_pLCD)
		m_pLCD->Clear();

	m_bUITaskDone = true;
}

// ACRSynth: číslo (TSynth, jako v SysEx F0 7D 03 xx F7) a název aktuálního enginu
const char* CMT32Pi::CurrentEngineName(unsigned& nNumber) const
{
	const struct
	{
		const CSynthBase* pSynth;
		TSynth Synth;
		const char* pName;
	} Engines[] = {
		// SoundFont tu schválně není: název je položka aktuální skupiny (CPanel níže)
		{m_pMT32Synth, TSynth::MT32, "MT-32"},
		{m_pHammondSynth, TSynth::Hammond, "Hammond"}, {m_pDexedSynth, TSynth::Dexed, "DX7"},
		{m_pOPL3Synth, TSynth::OPL3, "OPL3"}, {m_pMiniSynthSynth, TSynth::MiniSynth, "MiniSynth"},
		{m_pOpen303Synth, TSynth::Open303, "Open303"}, {m_pPlaitsSynth, TSynth::Plaits, "Plaits"},
		{m_pAmySynth, TSynth::Amy, "AMY"}, {m_pPhysicalSynth, TSynth::Physical, "Physical"},
		{m_pEPianoSynth, TSynth::EPiano, "ePiano"}, {m_pStkSynth, TSynth::Stk, "STK"},
		{m_pAeolusSynth, TSynth::Aeolus, "Aeolus"}, {m_pJX10Synth, TSynth::JX10, "JX10"},
		{m_pObxdSynth, TSynth::Obxd, "OB-Xd"}, {m_pPianoSynth, TSynth::Piano, "Piano"},
		{m_pImfcSynth, TSynth::Imfc, "IMFC"}, {m_pSC55Synth, TSynth::SC55, "SC-55"},
		{m_pSoundScapeSynth, TSynth::SoundScape, "SoundScape"},
		{m_pOPL4Synth, TSynth::OPL4, "OPL4"},
		{m_pSidSynth, TSynth::SID, "SID"},
		{m_pChipsSynth, TSynth::Chips, "Chips"},
		{m_pThereminSynth, TSynth::Theremin, "Theremin"},
		{m_pSamplerSynth, TSynth::Sampler, "Sampler"},
		{m_pAudioPCISynth, TSynth::AudioPCI, "AudioPCI"},
		{m_pFMChipsSynth, TSynth::FMChips, "FM Chips"},
		{m_pGranularSynth, TSynth::Granular, "Granular"},
		{m_pVectorSynth, TSynth::Vector, "Vector"},
		{m_pFaustSynth, TSynth::Faust, "Faust"},
		{m_pTapeSynth, TSynth::Tape, "Tape"},
		{m_pBristolSynth, TSynth::Bristol, "Bristol"},
		{m_pTX81ZSynth, TSynth::TX81Z, "TX81Z"},
		{m_pCZ101Synth, TSynth::CZ101, "CZ-101"},
		{m_pGZ70SPSynth, TSynth::GZ70SP, "GZ-70SP"},
		{m_pXGSynth, TSynth::XG, "XG"},
		{m_pTG100Synth, TSynth::TG100, "TG100"},
		{m_pPdSynth, TSynth::Pd, "Pd"},
		{m_pComboSynth, TSynth::Combo, "Combo"},
		{m_pHomeKeysSynth, TSynth::HomeKeys, "Home Keys"},
		{m_pEnsoniqSynth, TSynth::Ensoniq, "Ensoniq"},
		{m_pSC88Synth, TSynth::SC88, "SC-88"},
		{m_pGuitarSynth, TSynth::Guitar, "Guitar"},
		{m_pCsoundSynth, TSynth::Csound, "Csound"},
		{m_pAWE32Synth, TSynth::AWE32, "AWE32"},
		{m_pGUSSynth, TSynth::GUS, "GUS"},
		{m_pPaulaSynth, TSynth::Paula, "Paula"},
		{m_pLinnDrumSynth, TSynth::LinnDrum, "LinnDrum"},
		{m_pDmxSynth, TSynth::DMX, "DMX"},
		{m_pPicoSynth, TSynth::Pico, "Pico"},
		{m_pTR707Synth, TSynth::TR707, "TR-707"},
		{m_pRZ1Synth, TSynth::RZ1, "RZ-1"},
		{m_pMKS20Synth, TSynth::MKS20, "MKS-20"},
		{m_pMidiverbSynth, TSynth::MIDIverb, "MIDIverb"},
		{m_pProphet5Synth, TSynth::Prophet5, "Prophet-5"},
		{m_pGeonkickSynth, TSynth::Geonkick, "Geonkick"},
		{m_pAdpcmSynth, TSynth::Adpcm, "ADPCM"},
		{m_pDemosceneSynth, TSynth::Demoscene, "Demoscene"},
		{m_pSpeechSynth, TSynth::Speech, "Speech"},
		{m_pSnesSynth, TSynth::SNES, "SNES"},
#ifdef ACRSYNTH_JV880
		{m_pJV880Synth, TSynth::JV880, "JV-880"},
#endif
	};

	for (const auto& Engine : Engines)
		if (Engine.pSynth && Engine.pSynth == m_pCurrentSynth)
		{
			nNumber = static_cast<unsigned>(Engine.Synth);
			return Engine.pName;
		}

	// Zástupce nedostupného enginu (CPanel)
	nNumber = static_cast<unsigned>(m_Panel.GetEngineID(m_pCurrentSynth));
	return m_Panel.GetEngineName(m_pCurrentSynth);
}

void CMT32Pi::PanelSwitchSynth(TSynth Synth, CSynthBase* pSynth)
{
	SwitchSynth(Synth, pSynth);
}

// ACRSynth: události MIDI souboru. Jdou přímo do enginu: CC 20-27 a 70-78 v
// souboru nejsou knoby klávesnice a F0 7D ze souboru nesmí přepínat ani restartovat.
void CMT32Pi::PlayerShortMessage(u32 nMessage)
{
	LEDOn();
	if (m_pInfoScreen)
		m_pInfoScreen->OnShortMessage(nMessage);
	m_Panel.OnShortMessage(nMessage);
	m_pCurrentSynth->HandleMIDIShortMessage(nMessage);
	Awaken();
}

void CMT32Pi::PlayerSysExMessage(const u8* pData, size_t nSize)
{
	LEDOn();
	if (m_pInfoScreen)
		m_pInfoScreen->OnSysExMessage(pData, nSize);
	m_pCurrentSynth->HandleMIDISysExMessage(pData, nSize);
	Awaken();
}

TSynth CMT32Pi::CurrentSynthID() const
{
	unsigned nNumber;
	CurrentEngineName(nNumber);
	return static_cast<TSynth>(nNumber);
}

// ACRSynth: nakreslí informační displej a zkopíruje ho do framebufferu (UI jádro)
void CMT32Pi::UpdateInfoScreen(unsigned nTicks)
{
	// Teplota jednou za 5 s (dotaz na firmware přes mailbox)
	if (m_nInfoTemperature < 0 || (nTicks - m_nInfoTempTime) >= Utility::MillisToTicks(5000u))
	{
		m_nInfoTemperature = static_cast<int>(CCPUThrottle::Get()->GetTemperature());
		m_nInfoTempTime = nTicks;
	}

	CInfoScreen::TStatus Status;
	Status.pEngineName = CurrentEngineName(Status.nEngineNumber);
	Status.nSampleRate = m_pConfig->AudioSampleRate;
	Status.nMasterVolume = m_nMasterVolume;
	Status.pVersion = MT32_PI_VERSION;
	Status.nTemperature = m_nInfoTemperature;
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

	// Obsah OLED (jen grafické SSD1306 / SH1106; znakové LCD se nezrcadlí)
	if (m_pLCD && m_pLCD->GetType() == CLCD::TType::Graphical)
	{
		const CSSD1306* pOLED = static_cast<const CSSD1306*>(m_pLCD);
		Status.pOLED = pOLED->GetShownFrame();
		Status.nOLEDWidth = m_pLCD->Width();
		Status.nOLEDHeight = m_pLCD->Height();
		Status.bOLEDOn = m_pLCD->GetBacklightState();
	}

	m_pInfoScreen->Render(m_pInfoPixels, CInfoScreen::Width, Status, nTicks);

	// Kopie do framebufferu po řádcích (pitch v bajtech)
	u8* pFrameBuffer = reinterpret_cast<u8*>(static_cast<uintptr>(m_pInfoFrameBuffer->GetBuffer()));
	const unsigned nPitch = m_pInfoFrameBuffer->GetPitch();
	for (unsigned y = 0; y < CInfoScreen::Height; ++y)
		memcpy(pFrameBuffer + y * nPitch, m_pInfoPixels + y * CInfoScreen::Width, CInfoScreen::Width * sizeof(u16));
}

void CMT32Pi::AudioTask()
{
	LOGNOTE("Audio task on Core 2 starting up");

	constexpr u8 nChannels = 2;

	// Circle's "fast path" for I2S 24-bit really expects 32-bit samples
	const bool bI2S = m_pConfig->AudioOutputDevice == CConfig::TAudioOutputDevice::I2S;
	const bool bReversedStereo = m_pConfig->AudioReversedStereo;
	const u8 nBytesPerSample = bI2S ? sizeof(s32) : (sizeof(s8) * 3);
	const u8 nBytesPerFrame = 2 * nBytesPerSample;

	const size_t nQueueSizeFrames = m_pSound->GetQueueSizeFrames();

	// Extra byte so that we can write to the 24-bit buffer with overlapping 32-bit writes (efficiency)
	float FloatBuffer[nQueueSizeFrames * nChannels];
	s8 IntBuffer[nQueueSizeFrames * nBytesPerFrame + bI2S ? 0 : 1];

	while (m_bRunning)
	{
		const size_t nFrames = nQueueSizeFrames - m_pSound->GetQueueFramesAvail();
		const size_t nWriteBytes = nFrames * nBytesPerFrame;

		if (m_pInfoScreen && nFrames)
		{
			// Zátěž = doba renderu / doba zvuku v bufferu; úroveň pro měřáky
			const unsigned nStart = CTimer::GetClockTicks();
			m_pCurrentSynth->Render(FloatBuffer, nFrames);
			const unsigned nElapsed = CTimer::GetClockTicks() - nStart;
			m_pInfoScreen->SetRenderLoad(static_cast<float>(nElapsed) * m_pConfig->AudioSampleRate / (static_cast<float>(nFrames) * CLOCKHZ));
			m_pInfoScreen->OnAudio(FloatBuffer, nFrames);
		}
		else
			m_pCurrentSynth->Render(FloatBuffer, nFrames);

		if (bReversedStereo)
		{
			// Convert to signed 24-bit integers with channel swap
			for (size_t i = 0; i < nFrames * nChannels; i += nChannels)
			{
				s32* const pLeftSample = reinterpret_cast<s32*>(IntBuffer + i * nBytesPerSample);
				s32* const pRightSample = reinterpret_cast<s32*>(IntBuffer + (i + 1) * nBytesPerSample);
				*pLeftSample = FloatBuffer[i + 1] * Sample24BitMax;
				*pRightSample = FloatBuffer[i] * Sample24BitMax;
			}
		}
		else
		{
			// Convert to signed 24-bit integers
			for (size_t i = 0; i < nFrames * nChannels; ++i)
			{
				s32* const pSample = reinterpret_cast<s32*>(IntBuffer + i * nBytesPerSample);
				*pSample = FloatBuffer[i] * Sample24BitMax;
			}
		}

		const int nResult = m_pSound->Write(IntBuffer, nWriteBytes);
		if (nResult != static_cast<int>(nWriteBytes))
			LOGERR("Sound data dropped");
	}
}

void CMT32Pi::Run(unsigned nCore)
{
	// Assign tasks to different CPU cores
	switch (nCore)
	{
		case 0:
			return MainTask();

		case 1:
			return UITask();

		case 2:
			return AudioTask();

		default:
			break;
	}
}

void CMT32Pi::OnEnterPowerSavingMode()
{
	CPower::OnEnterPowerSavingMode();
	m_pSound->Cancel();
	m_UserInterface.EnterPowerSavingMode();
}

void CMT32Pi::OnExitPowerSavingMode()
{
	CPower::OnExitPowerSavingMode();
	m_pSound->Start();
	m_UserInterface.ExitPowerSavingMode();
}

void CMT32Pi::OnThrottleDetected()
{
	CPower::OnThrottleDetected();
	LCDLog(TLCDLogType::Warning, "CPU throttl! Chk PSU");
}

void CMT32Pi::OnUnderVoltageDetected()
{
	CPower::OnUnderVoltageDetected();
	LCDLog(TLCDLogType::Warning, "Low voltage! Chk PSU");
}

void CMT32Pi::OnShortMessage(u32 nMessage)
{
	// Active sensing
	if (nMessage == 0xFE)
	{
		m_bActiveSenseFlag = true;
		return;
	}

	// Flash LED for channel messages
	if ((nMessage & 0xFF) < 0xF0)
		LEDOn();

	if (m_pInfoScreen)
		m_pInfoScreen->OnShortMessage(nMessage);
	m_Panel.OnShortMessage(nMessage);

	// ACRSynth: knoby a táhla klávesnice -> parametry aktuálního enginu
	if (!m_ControllerMap.Translate(CurrentSynthID(), nMessage, m_pCurrentSynth->GetControllerProfile()))
		return;

	m_pCurrentSynth->HandleMIDIShortMessage(nMessage);

	// Wake from power saving mode if necessary
	Awaken();
}

void CMT32Pi::OnSysExMessage(const u8* pData, size_t nSize)
{
	// Flash LED
	LEDOn();

	if (m_pInfoScreen)
		m_pInfoScreen->OnSysExMessage(pData, nSize);

	// If we don't consume the SysEx message, forward it to the synthesizer
	if (!ParseCustomSysEx(pData, nSize))
		m_pCurrentSynth->HandleMIDISysExMessage(pData, nSize);

	// Wake from power saving mode if necessary
	Awaken();
}

void CMT32Pi::OnUnexpectedStatus()
{
	CMIDIParser::OnUnexpectedStatus();
	if (m_pConfig->SystemVerbose)
		LCDLog(TLCDLogType::Warning, "Unexp. MIDI status!");
}

void CMT32Pi::OnSysExOverflow()
{
	CMIDIParser::OnSysExOverflow();
	LCDLog(TLCDLogType::Error, "SysEx overflow!");
}

void CMT32Pi::OnAppleMIDIConnect(const CIPAddress* pIPAddress, const char* pName)
{
	if (!m_pLCD)
		return;

	LCDLog(TLCDLogType::Notice, "%s connected!", pName);
}

void CMT32Pi::OnAppleMIDIDisconnect(const CIPAddress* pIPAddress, const char* pName)
{
	if (!m_pLCD)
		return;

	LCDLog(TLCDLogType::Notice, "%s disconnected!", pName);
}

bool CMT32Pi::ParseCustomSysEx(const u8* pData, size_t nSize)
{
	if (nSize < 4)
		return false;

	// 'Educational' manufacturer
	if (pData[1] != 0x7D)
		return false;

	const auto Command = static_cast<TCustomSysExCommand>(pData[2]);

	// Reboot (F0 7D 00 F7)
	if (nSize == 4 && Command == TCustomSysExCommand::Reboot)
	{
		LOGNOTE("Reboot command received");
		m_bRunning = false;
		return true;
	}

	if (nSize != 5)
		return false;

	const u8 nParameter = pData[3];
	switch (Command)
	{
		// Switch MT-32 ROM set (F0 7D 01 xx F7)
		case TCustomSysExCommand::SwitchMT32ROMSet:
		{
			const TMT32ROMSet NewROMSet = static_cast<TMT32ROMSet>(nParameter);
			if (NewROMSet < TMT32ROMSet::Any)
				SwitchMT32ROMSet(NewROMSet);
			return true;
		}

		// Switch SoundFont (F0 7D 02 xx F7)
		case TCustomSysExCommand::SwitchSoundFont:
			SwitchSoundFont(nParameter);
			return true;

		// Switch synthesizer (F0 7D 03 xx F7)
		case TCustomSysExCommand::SwitchSynth:
		{
			SwitchSynth(static_cast<TSynth>(nParameter));
			return true;
		}

		// Swap MT-32 stereo channels (F0 7D 04 xx F7)
		case TCustomSysExCommand::SetMT32ReversedStereo:
		{
			if (m_pMT32Synth)
				m_pMT32Synth->SetReversedStereo(nParameter);
			return true;
		}

		default:
			return false;
	}
}

void CMT32Pi::UpdateUSB(bool bStartup)
{
	if (!m_bUSBAvailable || !m_pUSBHCI->UpdatePlugAndPlay())
		return;

	Awaken();

	CUSBBulkOnlyMassStorageDevice* pUSBMassStorageDevice = static_cast<CUSBBulkOnlyMassStorageDevice*>(CDeviceNameService::Get()->GetDevice("umsd1", TRUE));

	if (!m_pUSBMassStorageDevice && pUSBMassStorageDevice)
	{
		// USB disk was attached
		LOGNOTE("USB mass storage device attached");

		if (f_mount(&m_USBFileSystem, "USB:", 1) != FR_OK)
			LOGERR("Failed to mount USB mass storage device");
		else
		{
			if (!bStartup)
			{
				LCDLog(TLCDLogType::Spinner, "MT-32 ROM rescan");
				if (m_pMT32Synth)
					m_pMT32Synth->GetROMManager().ScanROMs();
				else
					InitMT32Synth();

				LCDLog(TLCDLogType::Spinner, "SoundFont rescan");
				if (m_pSoundFontSynth)
					m_pSoundFontSynth->GetSoundFontManager().ScanSoundFonts();
				else
					InitSoundFontSynth();

				if (m_pSoundFontSynth)
					LCDLog(TLCDLogType::Notice, "%d SoundFonts avail", m_pSoundFontSynth->GetSoundFontManager().GetSoundFontCount());
			}
		}
	}
	else if (m_pUSBMassStorageDevice && !pUSBMassStorageDevice)
	{
		// USB disk was removed
		LOGNOTE("USB mass storage device removed");

		f_unmount("USB:");

		// Only need to rescan SoundFonts on storage removal; MT-32 ROMs are kept in memory
		if (m_pSoundFontSynth)
		{
			LCDLog(TLCDLogType::Spinner, "SoundFont rescan");
			m_pSoundFontSynth->GetSoundFontManager().ScanSoundFonts();
			LCDLog(TLCDLogType::Notice, "%d SoundFonts avail", m_pSoundFontSynth->GetSoundFontManager().GetSoundFontCount());
		}
	}
	m_pUSBMassStorageDevice = pUSBMassStorageDevice;

	if (!m_pUSBMIDIDevice && (m_pUSBMIDIDevice = static_cast<CUSBMIDIDevice*>(CDeviceNameService::Get()->GetDevice("umidi1", FALSE))))
	{
		m_pUSBMIDIDevice->RegisterRemovedHandler(USBMIDIDeviceRemovedHandler, &m_pUSBMIDIDevice);
		m_pUSBMIDIDevice->RegisterPacketHandler(USBMIDIPacketHandler);
		LOGNOTE("Using USB MIDI interface");
		m_bSerialMIDIEnabled = false;
	}

	if (!m_pUSBSerialDevice && (m_pUSBSerialDevice = static_cast<CUSBSerialDevice*>(CDeviceNameService::Get()->GetDevice("utty1", FALSE))))
	{
		m_pUSBSerialDevice->SetBaudRate(m_pConfig->MIDIUSBSerialBaudRate);
		m_pUSBSerialDevice->RegisterRemovedHandler(USBMIDIDeviceRemovedHandler, &m_pUSBSerialDevice);
		LOGNOTE("Using USB serial interface");
		m_bSerialMIDIEnabled = false;
	}
}

void CMT32Pi::UpdateNetwork()
{
	if (!m_pNet)
		return;

	bool bNetIsRunning = m_pNet->IsRunning();
	if (m_pConfig->NetworkMode == CConfig::TNetworkMode::Ethernet)
		bNetIsRunning &= m_pNetDevice->IsLinkUp();
	else if (m_pConfig->NetworkMode == CConfig::TNetworkMode::WiFi)
		bNetIsRunning &= m_WPASupplicant.IsConnected();

	if (!m_bNetworkReady && bNetIsRunning)
	{
		m_bNetworkReady = true;

		CString IPString;
		m_pNet->GetConfig()->GetIPAddress()->Format(&IPString);

		LOGNOTE("Network up and running at: %s", static_cast<const char *>(IPString));
		LCDLog(TLCDLogType::Notice, "%s: %s", GetNetworkDeviceShortName(), static_cast<const char*>(IPString));

		if (m_pConfig->NetworkRTPMIDI && !m_pAppleMIDIParticipant)
		{
			m_pAppleMIDIParticipant = new CAppleMIDIParticipant(&m_Random, this);
			if (!m_pAppleMIDIParticipant->Initialize())
			{
				LOGERR("Failed to init AppleMIDI receiver");
				delete m_pAppleMIDIParticipant;
				m_pAppleMIDIParticipant = nullptr;
			}
			else
				LOGNOTE("AppleMIDI receiver initialized");
		}

		if (m_pConfig->NetworkUDPMIDI && !m_pUDPMIDIReceiver)
		{
			m_pUDPMIDIReceiver = new CUDPMIDIReceiver(this);
			if (!m_pUDPMIDIReceiver->Initialize())
			{
				LOGERR("Failed to init UDP MIDI receiver");
				delete m_pUDPMIDIReceiver;
				m_pUDPMIDIReceiver = nullptr;
			}
			else
				LOGNOTE("UDP MIDI receiver initialized");
		}

		if (m_pConfig->NetworkFTPServer && !m_pFTPDaemon)
		{
			m_pFTPDaemon = new CFTPDaemon(m_pConfig->NetworkFTPUsername, m_pConfig->NetworkFTPPassword);
			if (!m_pFTPDaemon->Initialize())
			{
				LOGERR("Failed to init FTP daemon");
				delete m_pFTPDaemon;
				m_pFTPDaemon = nullptr;
			}
			else
				LOGNOTE("FTP daemon initialized");
		}
	}
	else if (m_bNetworkReady && !bNetIsRunning)
	{
		m_bNetworkReady = false;
		LOGNOTE("Network disconnected.");
		LCDLog(TLCDLogType::Notice, "%s disconnected!", GetNetworkDeviceShortName());

	}
}

void CMT32Pi::UpdateMIDI()
{
	size_t nBytes;
	u8 Buffer[MIDIRxBufferSize];

	// Read MIDI messages from serial device or ring buffer
	if (m_bSerialMIDIEnabled)
		nBytes = ReceiveSerialMIDI(Buffer, sizeof(Buffer));
	else if (m_pUSBSerialDevice)
	{
		const int nResult = m_pUSBSerialDevice->Read(Buffer, sizeof(Buffer));
		nBytes = nResult > 0 ? static_cast<size_t>(nResult) : 0;
	}
	else
		nBytes = m_MIDIRxBuffer.Dequeue(Buffer, sizeof(Buffer));

	if (nBytes == 0)
		return;

	// Process MIDI messages
	ParseMIDIBytes(Buffer, nBytes);

	// Reset the Active Sense timer
	s_pThis->m_nActiveSenseTime = s_pThis->m_pTimer->GetTicks();
}

void CMT32Pi::PurgeMIDIBuffers()
{
	size_t nBytes;
	u8 Buffer[MIDIRxBufferSize];

	// Process MIDI messages from all devices/ring buffers, but ignore note-ons
	while (m_bSerialMIDIEnabled && (nBytes = ReceiveSerialMIDI(Buffer, sizeof(Buffer))) > 0)
		ParseMIDIBytes(Buffer, nBytes, true);

	while (m_pUSBSerialDevice && (nBytes = m_pUSBSerialDevice->Read(Buffer, sizeof(Buffer))) > 0)
		ParseMIDIBytes(Buffer, nBytes, true);

	while ((nBytes = m_MIDIRxBuffer.Dequeue(Buffer, sizeof(Buffer))) > 0)
		ParseMIDIBytes(Buffer, nBytes, true);
}

size_t CMT32Pi::ReceiveSerialMIDI(u8* pOutData, size_t nSize)
{
	// Read serial MIDI data
	int nResult = m_pSerial->Read(pOutData, nSize);

	// No data
	if (nResult == 0)
		return 0;

	// Error
	if (nResult < 0)
	{
		if (m_pConfig->SystemVerbose)
		{
			const char* pErrorString;
			switch (nResult)
			{
				case -SERIAL_ERROR_BREAK:
					pErrorString = "UART break error!";
					break;

				case -SERIAL_ERROR_OVERRUN:
					pErrorString = "UART overrun error!";
					break;

				case -SERIAL_ERROR_FRAMING:
					pErrorString = "UART framing error!";
					break;

				default:
					pErrorString = "Unknown UART error!";
					break;
			}

			LOGWARN(pErrorString);
			LCDLog(TLCDLogType::Warning, pErrorString);
		}

		return 0;
	}

	// Replay received MIDI data out via the serial port ('software thru')
	if (m_pConfig->MIDIGPIOThru)
	{
		int nSendResult = m_pSerial->Write(pOutData, nResult);
		if (nSendResult != nResult)
		{
			LOGERR("received %d bytes, but only sent %d bytes", nResult, nSendResult);
			LCDLog(TLCDLogType::Error, "UART TX error!");
		}
	}

	return static_cast<size_t>(nResult);
}

void CMT32Pi::ProcessEventQueue()
{
	TEvent Buffer[EventQueueSize];
	const size_t nEvents = m_EventQueue.Dequeue(Buffer, sizeof(Buffer));

	// We got some events, wake up
	if (nEvents > 0)
		Awaken();

	for (size_t i = 0; i < nEvents; ++i)
	{
		const TEvent& Event = Buffer[i];

		switch (Event.Type)
		{
			case TEventType::Button:
				ProcessButtonEvent(Event.Button);
				break;

			case TEventType::SwitchSynth:
				SwitchSynth(Event.SwitchSynth.Synth);
				break;

			case TEventType::SwitchMT32ROMSet:
				SwitchMT32ROMSet(Event.SwitchMT32ROMSet.ROMSet);
				break;

			case TEventType::SwitchSoundFont:
				DeferSwitchSoundFont(Event.SwitchSoundFont.Index);
				break;

			case TEventType::AllSoundOff:
				if (m_pMT32Synth)
					m_pMT32Synth->AllSoundOff();
				if (m_pSoundFontSynth)
					m_pSoundFontSynth->AllSoundOff();
				if (m_pHammondSynth)
					m_pHammondSynth->AllSoundOff();
				if (m_pDexedSynth)
					m_pDexedSynth->AllSoundOff();
				if (m_pOPL3Synth)
					m_pOPL3Synth->AllSoundOff();
				if (m_pMiniSynthSynth)
					m_pMiniSynthSynth->AllSoundOff();
				if (m_pOpen303Synth)
					m_pOpen303Synth->AllSoundOff();
				if (m_pPlaitsSynth)
					m_pPlaitsSynth->AllSoundOff();
				if (m_pAmySynth)
					m_pAmySynth->AllSoundOff();
				if (m_pPhysicalSynth)
					m_pPhysicalSynth->AllSoundOff();
				if (m_pEPianoSynth)
					m_pEPianoSynth->AllSoundOff();
				if (m_pStkSynth)
					m_pStkSynth->AllSoundOff();
				if (m_pAeolusSynth)
					m_pAeolusSynth->AllSoundOff();
				if (m_pJX10Synth)
					m_pJX10Synth->AllSoundOff();
				if (m_pObxdSynth)
					m_pObxdSynth->AllSoundOff();
				if (m_pPianoSynth)
					m_pPianoSynth->AllSoundOff();
				if (m_pImfcSynth)
					m_pImfcSynth->AllSoundOff();
				if (m_pSC55Synth)
					m_pSC55Synth->AllSoundOff();
				if (m_pSoundScapeSynth)
					m_pSoundScapeSynth->AllSoundOff();
				if (m_pOPL4Synth)
					m_pOPL4Synth->AllSoundOff();
				if (m_pSidSynth)
					m_pSidSynth->AllSoundOff();
				if (m_pChipsSynth)
					m_pChipsSynth->AllSoundOff();
				if (m_pThereminSynth)
					m_pThereminSynth->AllSoundOff();
				if (m_pSamplerSynth)
					m_pSamplerSynth->AllSoundOff();
				if (m_pAudioPCISynth)
					m_pAudioPCISynth->AllSoundOff();
				if (m_pFMChipsSynth)
					m_pFMChipsSynth->AllSoundOff();
				if (m_pGranularSynth)
					m_pGranularSynth->AllSoundOff();
				if (m_pVectorSynth)
					m_pVectorSynth->AllSoundOff();
				if (m_pFaustSynth)
					m_pFaustSynth->AllSoundOff();
				if (m_pTapeSynth)
					m_pTapeSynth->AllSoundOff();
				if (m_pBristolSynth)
					m_pBristolSynth->AllSoundOff();
				if (m_pTX81ZSynth)
					m_pTX81ZSynth->AllSoundOff();
				if (m_pCZ101Synth)
					m_pCZ101Synth->AllSoundOff();
				if (m_pGZ70SPSynth)
					m_pGZ70SPSynth->AllSoundOff();
				if (m_pXGSynth)
					m_pXGSynth->AllSoundOff();
				if (m_pTG100Synth)
					m_pTG100Synth->AllSoundOff();
				if (m_pPdSynth)
					m_pPdSynth->AllSoundOff();
				if (m_pComboSynth)
					m_pComboSynth->AllSoundOff();
				if (m_pHomeKeysSynth)
					m_pHomeKeysSynth->AllSoundOff();
				if (m_pEnsoniqSynth)
					m_pEnsoniqSynth->AllSoundOff();
				if (m_pSC88Synth)
					m_pSC88Synth->AllSoundOff();
				if (m_pGuitarSynth)
					m_pGuitarSynth->AllSoundOff();
				if (m_pCsoundSynth)
					m_pCsoundSynth->AllSoundOff();
				if (m_pAWE32Synth)
					m_pAWE32Synth->AllSoundOff();
				if (m_pGUSSynth)
					m_pGUSSynth->AllSoundOff();
				if (m_pPaulaSynth)
					m_pPaulaSynth->AllSoundOff();
				if (m_pLinnDrumSynth)
					m_pLinnDrumSynth->AllSoundOff();
				if (m_pDmxSynth)
					m_pDmxSynth->AllSoundOff();
				if (m_pPicoSynth)
					m_pPicoSynth->AllSoundOff();
				if (m_pTR707Synth)
					m_pTR707Synth->AllSoundOff();
				if (m_pRZ1Synth)
					m_pRZ1Synth->AllSoundOff();
				if (m_pMKS20Synth)
					m_pMKS20Synth->AllSoundOff();
				if (m_pMidiverbSynth)
					m_pMidiverbSynth->AllSoundOff();
				if (m_pProphet5Synth)
					m_pProphet5Synth->AllSoundOff();
				if (m_pGeonkickSynth)
					m_pGeonkickSynth->AllSoundOff();
				if (m_pAdpcmSynth)
					m_pAdpcmSynth->AllSoundOff();
				if (m_pDemosceneSynth)
					m_pDemosceneSynth->AllSoundOff();
				if (m_pSpeechSynth)
					m_pSpeechSynth->AllSoundOff();
				if (m_pSnesSynth)
					m_pSnesSynth->AllSoundOff();
#ifdef ACRSYNTH_JV880
				if (m_pJV880Synth)
					m_pJV880Synth->AllSoundOff();
#endif
				break;

			case TEventType::DisplayImage:
				m_UserInterface.DisplayImage(Event.DisplayImage.Image);
				break;

			case TEventType::Encoder:
				SetMasterVolume(m_nMasterVolume + Event.Encoder.nDelta);
				break;
		}
	}
}

void CMT32Pi::ProcessButtonEvent(const TButtonEvent& Event)
{
	if (Event.Button == TButton::EncoderButton)
	{
		LCDLog(TLCDLogType::Notice, "Enc. button %s", Event.bPressed ? "PRESSED" : "RELEASED");
		return;
	}

	if (!Event.bPressed)
		return;

	// ACRSynth: 1 = co se vybírá (engine / varianta / preset), 2 = přehrávač MIDI souborů,
	// 3 / 4 = dolů / nahoru (CPanel); hlasitost už tlačítka nemění (enkodér ano)
	const unsigned nIndex = Event.Button == TButton::Button1   ? 0
	                        : Event.Button == TButton::Button2 ? 1
	                        : Event.Button == TButton::Button3 ? 2
	                        : Event.Button == TButton::Button4 ? 3
	                                                           : 4;
	if (nIndex < 4)
		m_Panel.Button(nIndex, Event.bRepeat, m_pCurrentSynth);
}

void CMT32Pi::SwitchSynth(TSynth NewSynth, CSynthBase* pPlaceholder)
{
	CSynthBase* pNewSynth = nullptr;

	if (NewSynth == TSynth::MT32)
		pNewSynth = m_pMT32Synth;
	else if (NewSynth == TSynth::SoundFont)
		pNewSynth = m_pSoundFontSynth;
	else if (NewSynth == TSynth::Hammond)
		pNewSynth = m_pHammondSynth;
	else if (NewSynth == TSynth::Dexed)
		pNewSynth = m_pDexedSynth;
	else if (NewSynth == TSynth::OPL3)
		pNewSynth = m_pOPL3Synth;
	else if (NewSynth == TSynth::MiniSynth)
		pNewSynth = m_pMiniSynthSynth;
	else if (NewSynth == TSynth::Open303)
		pNewSynth = m_pOpen303Synth;
	else if (NewSynth == TSynth::Plaits)
		pNewSynth = m_pPlaitsSynth;
	else if (NewSynth == TSynth::Amy)
		pNewSynth = m_pAmySynth;
	else if (NewSynth == TSynth::Physical)
		pNewSynth = m_pPhysicalSynth;
	else if (NewSynth == TSynth::EPiano)
		pNewSynth = m_pEPianoSynth;
	else if (NewSynth == TSynth::Stk)
		pNewSynth = m_pStkSynth;
	else if (NewSynth == TSynth::Aeolus)
		pNewSynth = m_pAeolusSynth;
	else if (NewSynth == TSynth::JX10)
		pNewSynth = m_pJX10Synth;
	else if (NewSynth == TSynth::Obxd)
		pNewSynth = m_pObxdSynth;
	else if (NewSynth == TSynth::Piano)
		pNewSynth = m_pPianoSynth;
	else if (NewSynth == TSynth::Imfc)
		pNewSynth = m_pImfcSynth;
	else if (NewSynth == TSynth::SC55)
		pNewSynth = m_pSC55Synth;
	else if (NewSynth == TSynth::SoundScape)
		pNewSynth = m_pSoundScapeSynth;
	else if (NewSynth == TSynth::OPL4)
		pNewSynth = m_pOPL4Synth;
	else if (NewSynth == TSynth::SID)
		pNewSynth = m_pSidSynth;
	else if (NewSynth == TSynth::Chips)
		pNewSynth = m_pChipsSynth;
	else if (NewSynth == TSynth::Theremin)
		pNewSynth = m_pThereminSynth;
	else if (NewSynth == TSynth::Sampler)
		pNewSynth = m_pSamplerSynth;
	else if (NewSynth == TSynth::AudioPCI)
		pNewSynth = m_pAudioPCISynth;
	else if (NewSynth == TSynth::FMChips)
		pNewSynth = m_pFMChipsSynth;
	else if (NewSynth == TSynth::Granular)
		pNewSynth = m_pGranularSynth;
	else if (NewSynth == TSynth::Vector)
		pNewSynth = m_pVectorSynth;
	else if (NewSynth == TSynth::Faust)
		pNewSynth = m_pFaustSynth;
	else if (NewSynth == TSynth::Tape)
		pNewSynth = m_pTapeSynth;
	else if (NewSynth == TSynth::Bristol)
		pNewSynth = m_pBristolSynth;
	else if (NewSynth == TSynth::TX81Z)
		pNewSynth = m_pTX81ZSynth;
	else if (NewSynth == TSynth::CZ101)
		pNewSynth = m_pCZ101Synth;
	else if (NewSynth == TSynth::GZ70SP)
		pNewSynth = m_pGZ70SPSynth;
	else if (NewSynth == TSynth::XG)
		pNewSynth = m_pXGSynth;
	else if (NewSynth == TSynth::TG100)
		pNewSynth = m_pTG100Synth;
	else if (NewSynth == TSynth::Pd)
		pNewSynth = m_pPdSynth;
	else if (NewSynth == TSynth::Combo)
		pNewSynth = m_pComboSynth;
	else if (NewSynth == TSynth::HomeKeys)
		pNewSynth = m_pHomeKeysSynth;
	else if (NewSynth == TSynth::Ensoniq)
		pNewSynth = m_pEnsoniqSynth;
	else if (NewSynth == TSynth::SC88)
		pNewSynth = m_pSC88Synth;
	else if (NewSynth == TSynth::Guitar)
		pNewSynth = m_pGuitarSynth;
	else if (NewSynth == TSynth::Csound)
		pNewSynth = m_pCsoundSynth;
	else if (NewSynth == TSynth::AWE32)
		pNewSynth = m_pAWE32Synth;
	else if (NewSynth == TSynth::GUS)
		pNewSynth = m_pGUSSynth;
	else if (NewSynth == TSynth::Paula)
		pNewSynth = m_pPaulaSynth;
	else if (NewSynth == TSynth::LinnDrum)
		pNewSynth = m_pLinnDrumSynth;
	else if (NewSynth == TSynth::DMX)
		pNewSynth = m_pDmxSynth;
	else if (NewSynth == TSynth::Pico)
		pNewSynth = m_pPicoSynth;
	else if (NewSynth == TSynth::TR707)
		pNewSynth = m_pTR707Synth;
	else if (NewSynth == TSynth::RZ1)
		pNewSynth = m_pRZ1Synth;
	else if (NewSynth == TSynth::MKS20)
		pNewSynth = m_pMKS20Synth;
	else if (NewSynth == TSynth::MIDIverb)
		pNewSynth = m_pMidiverbSynth;
	else if (NewSynth == TSynth::Prophet5)
		pNewSynth = m_pProphet5Synth;
	else if (NewSynth == TSynth::Geonkick)
		pNewSynth = m_pGeonkickSynth;
	else if (NewSynth == TSynth::Adpcm)
		pNewSynth = m_pAdpcmSynth;
	else if (NewSynth == TSynth::Demoscene)
		pNewSynth = m_pDemosceneSynth;
	else if (NewSynth == TSynth::Speech)
		pNewSynth = m_pSpeechSynth;
	else if (NewSynth == TSynth::SNES)
		pNewSynth = m_pSnesSynth;
#ifdef ACRSYNTH_JV880
	else if (NewSynth == TSynth::JV880)
		pNewSynth = m_pJV880Synth;
#endif

	// ACRSynth: engine, který se nenainicializoval, jde vybrat jako tichý
	// zástupce; OLED ukáže důvod a co je potřeba (CPanel)
	if (pNewSynth == nullptr)
		pNewSynth = pPlaceholder ? pPlaceholder : m_Panel.GetEngine(NewSynth);

	if (pNewSynth == nullptr)
	{
		LCDLog(TLCDLogType::Warning, "Synth unavailable!");
		return;
	}

	if (pNewSynth == m_pCurrentSynth)
	{
		LCDLog(TLCDLogType::Warning, "Already active!");
		return;
	}

	m_pCurrentSynth->AllSoundOff();
	m_pCurrentSynth = pNewSynth;
	const char* pMode = NewSynth == TSynth::MT32        ? "MT-32 mode"
	                    : NewSynth == TSynth::SoundFont ? "SoundFont mode"
	                    : NewSynth == TSynth::Hammond   ? "Hammond mode"
	                    : NewSynth == TSynth::Dexed     ? "DX7 mode"
	                    : NewSynth == TSynth::OPL3      ? "OPL3 mode"
	                    : NewSynth == TSynth::MiniSynth ? "MiniSynth mode"
	                    : NewSynth == TSynth::Open303   ? "Open303 mode"
	                    : NewSynth == TSynth::Plaits    ? "Plaits mode"
	                    : NewSynth == TSynth::Amy       ? "AMY mode"
	                    : NewSynth == TSynth::Physical  ? "Physical mode"
	                    : NewSynth == TSynth::EPiano    ? "ePiano mode"
	                    : NewSynth == TSynth::Stk       ? "STK mode"
	                    : NewSynth == TSynth::Aeolus    ? "Aeolus mode"
	                    : NewSynth == TSynth::JX10      ? "JX10 mode"
	                    : NewSynth == TSynth::Obxd      ? "OB-Xd mode"
	                    : NewSynth == TSynth::Piano     ? "Piano mode"
	                    : NewSynth == TSynth::Imfc      ? "IMFC mode"
	                    : NewSynth == TSynth::SC55      ? "SC-55 mode"
	                    : NewSynth == TSynth::SoundScape ? "SoundScape mode"
	                    : NewSynth == TSynth::OPL4      ? "OPL4 mode"
	                    : NewSynth == TSynth::SID       ? "SID mode"
	                    : NewSynth == TSynth::Chips     ? "Chips mode"
	                    : NewSynth == TSynth::Theremin  ? "Theremin mode"
	                    : NewSynth == TSynth::Sampler   ? "Sampler mode"
	                    : NewSynth == TSynth::AudioPCI  ? "AudioPCI mode"
	                    : NewSynth == TSynth::FMChips   ? "FM Chips mode"
	                    : NewSynth == TSynth::Granular  ? "Granular mode"
	                    : NewSynth == TSynth::Vector    ? "Vector mode"
	                    : NewSynth == TSynth::Faust     ? "Faust mode"
	                    : NewSynth == TSynth::Tape      ? "Tape mode"
	                    : NewSynth == TSynth::Bristol   ? "Bristol mode"
	                    : NewSynth == TSynth::TX81Z     ? "TX81Z mode"
	                    : NewSynth == TSynth::CZ101     ? "CZ-101 mode"
	                    : NewSynth == TSynth::GZ70SP    ? "GZ-70SP mode"
	                    : NewSynth == TSynth::XG        ? "XG mode"
	                    : NewSynth == TSynth::TG100     ? "TG100 mode"
	                    : NewSynth == TSynth::Pd        ? "Pd mode"
	                    : NewSynth == TSynth::Combo     ? "Combo mode"
	                    : NewSynth == TSynth::HomeKeys  ? "Home Keys mode"
	                    : NewSynth == TSynth::Ensoniq   ? "Ensoniq mode"
	                    : NewSynth == TSynth::SC88      ? "SC-88 mode"
	                    : NewSynth == TSynth::Guitar    ? "Guitar mode"
	                    : NewSynth == TSynth::Csound    ? "Csound mode"
	                    : NewSynth == TSynth::AWE32     ? "AWE32 mode"
	                    : NewSynth == TSynth::GUS       ? "GUS mode"
	                    : NewSynth == TSynth::Paula     ? "Paula mode"
	                    : NewSynth == TSynth::LinnDrum  ? "LinnDrum mode"
	                    : NewSynth == TSynth::DMX       ? "DMX mode"
	                    : NewSynth == TSynth::Pico      ? "Pico mode"
	                    : NewSynth == TSynth::TR707     ? "TR-707 mode"
	                    : NewSynth == TSynth::RZ1       ? "RZ-1 mode"
	                    : NewSynth == TSynth::MKS20     ? "MKS-20 mode"
	                    : NewSynth == TSynth::MIDIverb  ? "MIDIverb mode"
	                    : NewSynth == TSynth::Prophet5  ? "Prophet-5 mode"
	                    : NewSynth == TSynth::Geonkick  ? "Geonkick mode"
	                    : NewSynth == TSynth::Adpcm     ? "ADPCM mode"
	                    : NewSynth == TSynth::Demoscene ? "Demoscene mode"
	                    : NewSynth == TSynth::Speech    ? "Speech mode"
	                    : NewSynth == TSynth::SNES      ? "SNES mode"
	                                                    : "JV-880 mode";
	if (pNewSynth->IsUnavailable())
		pMode = "Engine not available";
	LOGNOTE("Switching to %s", pMode);
	LCDLog(TLCDLogType::Notice, pMode);
}

void CMT32Pi::SwitchMT32ROMSet(TMT32ROMSet ROMSet)
{
	if (m_pMT32Synth == nullptr)
		return;

	LOGNOTE("Switching to ROM set %d", static_cast<u8>(ROMSet));
	if (m_pMT32Synth->SwitchROMSet(ROMSet) && m_pCurrentSynth == m_pMT32Synth)
		m_pMT32Synth->ReportStatus();
}

void CMT32Pi::NextMT32ROMSet()
{
	if (m_pMT32Synth == nullptr)
		return;

	LOGNOTE("Switching to next ROM set");

	if (m_pMT32Synth->NextROMSet() && m_pCurrentSynth == m_pMT32Synth)
		m_pMT32Synth->ReportStatus();
}

void CMT32Pi::SwitchSoundFont(size_t nIndex)
{
	if (m_pSoundFontSynth == nullptr)
		return;

	LOGNOTE("Switching to SoundFont %d", nIndex);
	if (m_pSoundFontSynth->SwitchSoundFont(nIndex))
	{
		// Handle any MIDI data that has been queued up while busy
		PurgeMIDIBuffers();

		if (m_pCurrentSynth == m_pSoundFontSynth)
			m_pSoundFontSynth->ReportStatus();
	}
}

void CMT32Pi::DeferSwitchSoundFont(size_t nIndex)
{
	if (m_pSoundFontSynth == nullptr)
		return;

	const char* pName = m_pSoundFontSynth->GetSoundFontManager().GetSoundFontName(nIndex);
	LCDLog(TLCDLogType::Notice, "SF %ld: %s", nIndex, pName ? pName : "- N/A -");
	m_nDeferredSoundFontSwitchIndex = nIndex;
	m_nDeferredSoundFontSwitchTime  = CTimer::Get()->GetTicks();
	m_bDeferredSoundFontSwitchFlag  = true;
}

void CMT32Pi::SetMasterVolume(s32 nVolume)
{
	m_nMasterVolume = Utility::Clamp(nVolume, 0, 100);

	if (m_pMT32Synth)
		m_pMT32Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pSoundFontSynth)
		m_pSoundFontSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pHammondSynth)
		m_pHammondSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pDexedSynth)
		m_pDexedSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pOPL3Synth)
		m_pOPL3Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pMiniSynthSynth)
		m_pMiniSynthSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pOpen303Synth)
		m_pOpen303Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pPlaitsSynth)
		m_pPlaitsSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pAmySynth)
		m_pAmySynth->SetMasterVolume(m_nMasterVolume);
	if (m_pPhysicalSynth)
		m_pPhysicalSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pEPianoSynth)
		m_pEPianoSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pStkSynth)
		m_pStkSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pAeolusSynth)
		m_pAeolusSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pJX10Synth)
		m_pJX10Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pObxdSynth)
		m_pObxdSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pPianoSynth)
		m_pPianoSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pImfcSynth)
		m_pImfcSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pSC55Synth)
		m_pSC55Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pSoundScapeSynth)
		m_pSoundScapeSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pOPL4Synth)
		m_pOPL4Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pSidSynth)
		m_pSidSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pChipsSynth)
		m_pChipsSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pThereminSynth)
		m_pThereminSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pSamplerSynth)
		m_pSamplerSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pAudioPCISynth)
		m_pAudioPCISynth->SetMasterVolume(m_nMasterVolume);
	if (m_pFMChipsSynth)
		m_pFMChipsSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pGranularSynth)
		m_pGranularSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pVectorSynth)
		m_pVectorSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pFaustSynth)
		m_pFaustSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pTapeSynth)
		m_pTapeSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pBristolSynth)
		m_pBristolSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pTX81ZSynth)
		m_pTX81ZSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pCZ101Synth)
		m_pCZ101Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pGZ70SPSynth)
		m_pGZ70SPSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pXGSynth)
		m_pXGSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pTG100Synth)
		m_pTG100Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pPdSynth)
		m_pPdSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pComboSynth)
		m_pComboSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pHomeKeysSynth)
		m_pHomeKeysSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pEnsoniqSynth)
		m_pEnsoniqSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pSC88Synth)
		m_pSC88Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pGuitarSynth)
		m_pGuitarSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pCsoundSynth)
		m_pCsoundSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pAWE32Synth)
		m_pAWE32Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pGUSSynth)
		m_pGUSSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pPaulaSynth)
		m_pPaulaSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pLinnDrumSynth)
		m_pLinnDrumSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pDmxSynth)
		m_pDmxSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pPicoSynth)
		m_pPicoSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pTR707Synth)
		m_pTR707Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pRZ1Synth)
		m_pRZ1Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pMKS20Synth)
		m_pMKS20Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pMidiverbSynth)
		m_pMidiverbSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pProphet5Synth)
		m_pProphet5Synth->SetMasterVolume(m_nMasterVolume);
	if (m_pGeonkickSynth)
		m_pGeonkickSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pAdpcmSynth)
		m_pAdpcmSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pDemosceneSynth)
		m_pDemosceneSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pSpeechSynth)
		m_pSpeechSynth->SetMasterVolume(m_nMasterVolume);
	if (m_pSnesSynth)
		m_pSnesSynth->SetMasterVolume(m_nMasterVolume);
#ifdef ACRSYNTH_JV880
	if (m_pJV880Synth)
		m_pJV880Synth->SetMasterVolume(m_nMasterVolume);
#endif

	if (m_pCurrentSynth != m_pMT32Synth)
		LCDLog(TLCDLogType::Notice, "Volume: %d", m_nMasterVolume);
}

void CMT32Pi::LEDOn()
{
	m_pActLED->On();
	m_nLEDOnTime = m_pTimer->GetTicks();
	m_bLEDOn = true;
}

void CMT32Pi::LCDLog(TLCDLogType Type, const char* pFormat...)
{
	if (!m_pLCD)
		return;

	char Buffer[256];

	va_list Args;
	va_start(Args, pFormat);
	vsnprintf(Buffer, sizeof(Buffer), pFormat, Args);
	va_end(Args);

	// LCD task hasn't started yet; print directly
	if (Type == TLCDLogType::Startup)
	{
		if (m_pLCD->GetType() == CLCD::TType::Graphical && !m_pConfig->SystemVerbose)
			return;

		u8 nOffsetX = CUserInterface::CenterMessageOffset(*m_pLCD, Buffer);
		m_pLCD->Print(Buffer, nOffsetX, 1, true, true);
	}

	// Let LCD task pick up the message in its next update
	else
		m_UserInterface.ShowSystemMessage(Buffer, Type == TLCDLogType::Spinner);
}

const char* CMT32Pi::GetNetworkDeviceShortName() const
{
	switch (m_pConfig->NetworkMode)
	{
		case CConfig::TNetworkMode::Ethernet:	return "Ether";
		case CConfig::TNetworkMode::WiFi:	return "WiFi";
		default:				return "None";
	}
}

void CMT32Pi::EventHandler(const TEvent& Event)
{
	assert(s_pThis != nullptr);

	// Enqueue event
	s_pThis->m_EventQueue.Enqueue(Event);
}

void CMT32Pi::USBMIDIDeviceRemovedHandler(CDevice* pDevice, void* pContext)
{
	assert(s_pThis != nullptr);

	void** pDevicePointer = reinterpret_cast<void**>(pContext);
	*pDevicePointer = nullptr;

	// Re-enable serial MIDI if not in-use by logger and no other MIDI devices available
	if (s_pThis->m_bSerialMIDIAvailable && !(s_pThis->m_pUSBMIDIDevice || s_pThis->m_pUSBSerialDevice || s_pThis->m_pPisound))
	{
		LOGNOTE("Using serial MIDI interface");
		s_pThis->m_bSerialMIDIEnabled = true;
	}
}

// The following handlers are called from interrupt context, enqueue into ring buffer for main thread
void CMT32Pi::USBMIDIPacketHandler(unsigned nCable, u8* pPacket, unsigned nLength)
{
	IRQMIDIReceiveHandler(pPacket, nLength);
}

void CMT32Pi::IRQMIDIReceiveHandler(const u8* pData, size_t nSize)
{
	assert(s_pThis != nullptr);

	// Enqueue data into ring buffer
	if (s_pThis->m_MIDIRxBuffer.Enqueue(pData, nSize) != nSize)
	{
		static const char* pErrorString = "MIDI overrun error!";
		LOGWARN(pErrorString);
		s_pThis->LCDLog(TLCDLogType::Error, pErrorString);
	}
}

void CMT32Pi::PanicHandler()
{
	if (!s_pThis || !s_pThis->m_pLCD)
		return;

	// Kill UI task
	s_pThis->m_bRunning = false;
	while (!s_pThis->m_bUITaskDone)
		;

	const char* pGuru = "Guru Meditation:";
	u8 nOffsetX = CUserInterface::CenterMessageOffset(*s_pThis->m_pLCD, pGuru);
	s_pThis->m_pLCD->Clear(true);
	s_pThis->m_pLCD->Print(pGuru, nOffsetX, 0, true, true);

	char Buffer[LOGGER_BUFSIZE];
	CLogger::Get()->Read(Buffer, sizeof(Buffer), false);

	// Find last newline
	char* pMessageStart = strrchr(Buffer, '\n');
	if (!pMessageStart)
		return;
	*pMessageStart = '\0';

	// Find second-last newline
	pMessageStart = strrchr(Buffer, '\n');
	if (!pMessageStart)
		return;

	// Skip past timestamp and log source, kill color control characters
	pMessageStart = strstr(pMessageStart, ": ") + 2;
	char* pMessageEnd = strstr(pMessageStart, "\x1B[0m");
	*pMessageEnd = '\0';

	const size_t nMessageLength = strlen(pMessageStart);
	size_t nCurrentScrollOffset = 0;
	const char* pGuruFlash = pGuru;
	bool bFlash = false;

	unsigned int nTicks = CTimer::GetClockTicks();
	unsigned int nPanicStart = nTicks;
	unsigned int nFlashTime = nTicks;
	unsigned int nScrollTime = nTicks;

	const u8 nWidth = s_pThis->m_pLCD->Width();
	const u8 nHeight = s_pThis->m_pLCD->Height();

	// TODO: API for getting width in pixels/characters for a string
	const bool bGraphical = s_pThis->m_pLCD->GetType() == CLCD::TType::Graphical;
	const size_t nCharWidth = bGraphical ? 20 : nWidth;

	while (true)
	{
		s_pThis->m_pLCD->Clear(false);
		nTicks = CTimer::GetClockTicks();

		if (Utility::TicksToMillis(nTicks - nFlashTime) > 1000)
		{
			bFlash = !bFlash;
			nFlashTime = nTicks;
		}

		if (nMessageLength > nCharWidth)
		{
			if (nMessageLength - nCurrentScrollOffset > nCharWidth)
			{
				const unsigned int nTimeout = nCurrentScrollOffset == 0 ? 1500 : 175;
				if (Utility::TicksToMillis(nTicks - nScrollTime) >= nTimeout)
				{
					++nCurrentScrollOffset;
					nScrollTime = nTicks;
				}
			}
			else if (Utility::TicksToMillis(nTicks - nScrollTime) >= 3000)
			{
				nCurrentScrollOffset = 0;
				nScrollTime = nTicks;
			}
		}

		if (Utility::TicksToMillis(nTicks - nPanicStart) > 2 * 60 * 1000)
			break;

		if (!bGraphical)
			pGuruFlash = bFlash ? "" : pGuru;

		u8 nOffsetX = CUserInterface::CenterMessageOffset(*s_pThis->m_pLCD, pGuruFlash);
		s_pThis->m_pLCD->Print(pGuruFlash, nOffsetX, 0, true, false);
		s_pThis->m_pLCD->Print(pMessageStart + nCurrentScrollOffset, 0, 1, true, false);

		if (bGraphical && bFlash)
		{
			s_pThis->m_pLCD->DrawFilledRect(0, 0, nWidth - 1, 1);
			s_pThis->m_pLCD->DrawFilledRect(0, nHeight - 1, nWidth - 1, nHeight - 2);
			s_pThis->m_pLCD->DrawFilledRect(0, 0, 1, nHeight - 1);
			s_pThis->m_pLCD->DrawFilledRect(nWidth - 1, 0, nWidth - 2, nHeight - 1);
		}

		s_pThis->m_pLCD->Flip();
	}

	s_pThis->m_pLCD->Clear(true);
	const char* pMessage = "System halted";
	nOffsetX = CUserInterface::CenterMessageOffset(*s_pThis->m_pLCD, pMessage);
	s_pThis->m_pLCD->Print(pMessage, nOffsetX, 0, true, true);
	pMessage = "Please reboot";
	nOffsetX = CUserInterface::CenterMessageOffset(*s_pThis->m_pLCD, pMessage);
	s_pThis->m_pLCD->Print(pMessage, nOffsetX, 1, true, true);
}
