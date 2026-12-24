//
// mt32pi.h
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

#ifndef _mt32pi_h
#define _mt32pi_h

#include <circle/actled.h>
#include <circle/bcmframebuffer.h>
#include <circle/bcm54213.h>
#include <circle/bcmrandom.h>
#include <circle/cputhrottle.h>
#include <circle/devicenameservice.h>
#include <circle/gpiomanager.h>
#include <circle/i2cmaster.h>
#include <circle/interrupt.h>
#include <circle/logger.h>
#include <circle/multicore.h>
#include <circle/net/netsubsystem.h>
#include <circle/sched/scheduler.h>
#include <circle/sound/soundbasedevice.h>
#include <circle/spimaster.h>
#include <circle/timer.h>
#include <circle/types.h>
#include <circle/usb/usbhcidevice.h>
#include <circle/usb/usbmassdevice.h>
#include <circle/usb/usbmidi.h>
#include <circle/usb/usbserial.h>
#include <fatfs/ff.h>
#include <wlan/bcm4343.h>
#include <wlan/hostap/wpa_supplicant/wpasupplicant.h>

#include "config.h"
#include "control/control.h"
#include "control/mister.h"
#include "controllermap.h"
#include "event.h"
#include "infoscreen.h"
#include "panel.h"
#include "lcd/ui.h"
#include "midiparser.h"
#include "midiplayer.h"
#include "net/applemidi.h"
#include "net/ftpdaemon.h"
#include "net/udpmidi.h"
#include "pisound.h"
#include "power.h"
#include "ringbuffer.h"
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
#ifdef ACRSYNTH_JV880
#include "synth/jv880synth.h"
#endif
#include "synth/minisynthsynth.h"
#include "synth/mt32romset.h"
#include "synth/open303synth.h"
#include "synth/opl3synth.h"
#include "synth/plaitssynth.h"
#include "synth/mt32synth.h"
#include "synth/soundfontsynth.h"
#include "synth/synth.h"

//#define MONITOR_TEMPERATURE

class CMT32Pi : CMultiCoreSupport, CPower, CMIDIParser, CAppleMIDIHandler, CUDPMIDIHandler, CPanel::IHost, CMIDIPlayer::IHost
{
public:
	CMT32Pi(CI2CMaster* pI2CMaster, CSPIMaster* pSPIMaster, CInterruptSystem* pInterrupt, CGPIOManager* pGPIOManager, CSerialDevice* pSerialDevice, CUSBHCIDevice* pUSBHCI);
	virtual ~CMT32Pi() override;

	bool Initialize(bool bSerialMIDIAvailable = true);

	virtual void Run(unsigned nCore) override;

private:
	enum class TLCDLogType
	{
		Startup,
		Error,
		Warning,
		Notice,
		Spinner,
	};

	static constexpr size_t MIDIRxBufferSize = 2048;

	// CPower
	virtual void OnEnterPowerSavingMode() override;
	virtual void OnExitPowerSavingMode() override;
	virtual void OnThrottleDetected() override;
	virtual void OnUnderVoltageDetected() override;

	// CMIDIParser
	virtual void OnShortMessage(u32 nMessage) override;
	virtual void OnSysExMessage(const u8* pData, size_t nSize) override;
	virtual void OnUnexpectedStatus() override;
	virtual void OnSysExOverflow() override;

	// CAppleMIDIHandler
	virtual void OnAppleMIDIDataReceived(const u8* pData, size_t nSize) override { ParseMIDIBytes(pData, nSize); };
	virtual void OnAppleMIDIConnect(const CIPAddress* pIPAddress, const char* pName) override;
	virtual void OnAppleMIDIDisconnect(const CIPAddress* pIPAddress, const char* pName) override;

	// CUDPMIDIHandler
	virtual void OnUDPMIDIDataReceived(const u8* pData, size_t nSize) override { ParseMIDIBytes(pData, nSize); };

	// Initialization
	bool InitNetwork();
	bool InitMT32Synth();
	bool InitSoundFontSynth();
	bool InitHammondSynth();
	bool InitDexedSynth();
	bool InitOPL3Synth();
	bool InitMiniSynthSynth();
	bool InitOpen303Synth();
	bool InitPlaitsSynth();
	bool InitAmySynth();
	bool InitPhysicalSynth();
	bool InitEPianoSynth();
	bool InitStkSynth();
	bool InitAeolusSynth();
	bool InitJX10Synth();
	bool InitObxdSynth();
	bool InitPianoSynth();
	bool InitImfcSynth();
	bool InitSC55Synth();
	bool InitSoundScapeSynth();
	bool InitOPL4Synth();
	bool InitSidSynth();
	bool InitChipsSynth();
	bool InitThereminSynth();
	bool InitSamplerSynth();
	bool InitAudioPCISynth();
	bool InitFMChipsSynth();
	bool InitGranularSynth();
	bool InitVectorSynth();
	bool InitFaustSynth();
	bool InitTapeSynth();
	bool InitBristolSynth();
	bool InitTX81ZSynth();
	bool InitCZ101Synth();
	bool InitGZ70SPSynth();
	bool InitXGSynth();
	bool InitTG100Synth();
	bool InitPdSynth();
	bool InitComboSynth();
	bool InitHomeKeysSynth();
	bool InitEnsoniqSynth();
	bool InitSC88Synth();
	bool InitGuitarSynth();
	bool InitCsoundSynth();
	bool InitAWE32Synth();
	bool InitGUSSynth();
	bool InitPaulaSynth();
	bool InitLinnDrumSynth();
	bool InitDmxSynth();
	bool InitPicoSynth();
	bool InitTR707Synth();
	bool InitRZ1Synth();
	bool InitMKS20Synth();
	bool InitMidiverbSynth();
	bool InitProphet5Synth();
	bool InitGeonkickSynth();
	bool InitAdpcmSynth();
	bool InitDemosceneSynth();
	bool InitSpeechSynth();
	bool InitSnesSynth();
#ifdef ACRSYNTH_JV880
	bool InitJV880Synth();
#endif

	// Tasks for specific CPU cores
	void MainTask();
	void UITask();
	void UpdateInfoScreen(unsigned nTicks);
	const char* CurrentEngineName(unsigned& nNumber) const;
	TSynth CurrentSynthID() const;
	virtual void PanelSwitchSynth(TSynth Synth, CSynthBase* pSynth) override;
	virtual void PlayerShortMessage(u32 nMessage) override;
	virtual void PlayerSysExMessage(const u8* pData, size_t nSize) override;
	void AudioTask();

	void UpdateUSB(bool bStartup = false);
	void UpdateNetwork();
	void UpdateMIDI();
	void PurgeMIDIBuffers();
	size_t ReceiveSerialMIDI(u8* pOutData, size_t nSize);
	bool ParseCustomSysEx(const u8* pData, size_t nSize);

	void ProcessEventQueue();
	void ProcessButtonEvent(const TButtonEvent& Event);

	// Actions that can be triggered via events
	void SwitchSynth(TSynth Synth, CSynthBase* pPlaceholder = nullptr);
	void SwitchMT32ROMSet(TMT32ROMSet ROMSet);
	void NextMT32ROMSet();
	void SwitchSoundFont(size_t nIndex);
	void DeferSwitchSoundFont(size_t nIndex);
	void SetMasterVolume(s32 nVolume);

	const char* GetNetworkDeviceShortName() const;
	void LEDOn();
	void LCDLog(TLCDLogType Type, const char* pFormat...);

	CConfig* volatile m_pConfig;

	CTimer* m_pTimer;
	CActLED* m_pActLED;

	CI2CMaster* m_pI2CMaster;
	CSPIMaster* m_pSPIMaster;
	CInterruptSystem* m_pInterrupt;
	CGPIOManager* m_pGPIOManager;
	CSerialDevice* m_pSerial;
	CUSBHCIDevice* m_pUSBHCI;
	FATFS m_USBFileSystem;
	bool m_bUSBAvailable;

	// Networking
	CNetSubSystem* m_pNet;
	CNetDevice* m_pNetDevice;
	CBcm4343Device m_WLAN;
	CWPASupplicant m_WPASupplicant;
	bool m_bNetworkReady;
	CAppleMIDIParticipant* m_pAppleMIDIParticipant;
	CUDPMIDIReceiver* m_pUDPMIDIReceiver;
	CFTPDaemon* m_pFTPDaemon;

	CBcmRandomNumberGenerator m_Random;

	CLCD* m_pLCD;
	unsigned m_nLCDUpdateTime;
	CUserInterface m_UserInterface;

	// ACRSynth: velký informační displej na video výstupu ([lcd] info_screen)
	CInfoScreen* m_pInfoScreen;
	CControllerMap m_ControllerMap;
	CPanel m_Panel;
	CMIDIPlayer m_MIDIPlayer; // ACRSynth: MIDI files from midi/ (button 2)
	CBcmFrameBuffer* m_pInfoFrameBuffer;
	u16* m_pInfoPixels;
	unsigned m_nInfoUpdateTime;
	unsigned m_nInfoTempTime;
	int m_nInfoTemperature;
#ifdef MONITOR_TEMPERATURE
	unsigned m_nTempUpdateTime;
#endif

	CControl* m_pControl;

	// MiSTer control interface
	CMisterControl m_MisterControl;
	unsigned m_nMisterUpdateTime;

	// Deferred SoundFont switch
	bool m_bDeferredSoundFontSwitchFlag;
	size_t m_nDeferredSoundFontSwitchIndex;
	unsigned m_nDeferredSoundFontSwitchTime;

	// Serial GPIO MIDI
	bool m_bSerialMIDIAvailable;
	bool m_bSerialMIDIEnabled;

	// USB devices
	CUSBMIDIDevice* m_pUSBMIDIDevice;
	CUSBSerialDevice* m_pUSBSerialDevice;
	CUSBBulkOnlyMassStorageDevice* volatile m_pUSBMassStorageDevice;

	bool m_bActiveSenseFlag;
	unsigned m_nActiveSenseTime;

	volatile bool m_bRunning;
	volatile bool m_bUITaskDone;
	bool m_bLEDOn;
	unsigned m_nLEDOnTime;

	// Audio output
	CSoundBaseDevice* m_pSound;

	// Extra devices
	CPisound* m_pPisound;

	// Synthesizers
	u8 m_nMasterVolume;
	CSynthBase* m_pCurrentSynth;
	CMT32Synth* m_pMT32Synth;
	CSoundFontSynth* m_pSoundFontSynth;
	CHammondSynth* m_pHammondSynth;
	CDexedSynth* m_pDexedSynth;
	COPL3Synth* m_pOPL3Synth;
	CMiniSynthSynth* m_pMiniSynthSynth;
	COpen303Synth* m_pOpen303Synth;
	CPlaitsSynth* m_pPlaitsSynth;
	CAmySynth* m_pAmySynth;
	CPhysicalSynth* m_pPhysicalSynth;
	CEPianoSynth* m_pEPianoSynth;
	CStkSynth* m_pStkSynth;
	CAeolusSynth* m_pAeolusSynth;
	CJX10Synth* m_pJX10Synth;
	CObxdSynth* m_pObxdSynth;
	CPianoSynth* m_pPianoSynth;
	CImfcSynth* m_pImfcSynth;
	CSC55Synth* m_pSC55Synth;
	CSoundScapeSynth* m_pSoundScapeSynth;
	COPL4Synth* m_pOPL4Synth;
	CSidSynth* m_pSidSynth;
	CChipsSynth* m_pChipsSynth;
	CThereminSynth* m_pThereminSynth;
	CSamplerSynth* m_pSamplerSynth;
	CAudioPCISynth* m_pAudioPCISynth;
	CFMChipsSynth* m_pFMChipsSynth;
	CGranularSynth* m_pGranularSynth;
	CVectorSynth* m_pVectorSynth;
	CFaustSynth* m_pFaustSynth;
	CTapeSynth* m_pTapeSynth;
	CBristolSynth* m_pBristolSynth;
	CTX81ZSynth* m_pTX81ZSynth;
	CCZ101Synth* m_pCZ101Synth;
	CGZ70SPSynth* m_pGZ70SPSynth;
	CXGSynth* m_pXGSynth;
	CTG100Synth* m_pTG100Synth;
	CPdSynth* m_pPdSynth;
	CComboSynth* m_pComboSynth;
	CHomeKeysSynth* m_pHomeKeysSynth;
	CEnsoniqSynth* m_pEnsoniqSynth;
	CSC88Synth* m_pSC88Synth;
	CGuitarSynth* m_pGuitarSynth;
	CCsoundSynth* m_pCsoundSynth;
	CAwe32Synth* m_pAWE32Synth;
	CGusSynth* m_pGUSSynth;
	CPaulaSynth* m_pPaulaSynth;
	CLinnDrumSynth* m_pLinnDrumSynth;
	CDmxSynth* m_pDmxSynth;
	CPicoSynth* m_pPicoSynth;
	CTR707Synth* m_pTR707Synth;
	CRZ1Synth* m_pRZ1Synth;
	CMKS20Synth* m_pMKS20Synth;
	CMidiverbSynth* m_pMidiverbSynth;
	CProphet5Synth* m_pProphet5Synth;
	CGeonkickSynth* m_pGeonkickSynth;
	CAdpcmSynth* m_pAdpcmSynth;
	CDemosceneSynth* m_pDemosceneSynth;
	CSpeechSynth* m_pSpeechSynth;
	CSnesSynth* m_pSnesSynth;
#ifdef ACRSYNTH_JV880
	CJV880Synth* m_pJV880Synth;
#endif

	// MIDI receive buffer
	CRingBuffer<u8, MIDIRxBufferSize> m_MIDIRxBuffer;

	// Event handling
	TEventQueue m_EventQueue;

	static void EventHandler(const TEvent& Event);
	static void USBMIDIDeviceRemovedHandler(CDevice* pDevice, void* pContext);
	static void USBMIDIPacketHandler(unsigned nCable, u8* pPacket, unsigned nLength);
	static void IRQMIDIReceiveHandler(const u8* pData, size_t nSize);

	static void PanicHandler();

	static CMT32Pi* s_pThis;
};

#endif
