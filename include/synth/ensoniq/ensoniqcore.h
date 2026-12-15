//
// ensoniqcore.h
//
// ACRSynth: engine Ensoniq – syntezátory Ensoniq VFX (1989), VFX-SD, SD-1 a
// SD-1 32 Voice. Emuluje se celý stroj z MAME (ensoniq/esq5505.cpp, BSD-3):
// CPU 68000 (Musashi z 86Boxu, MIT) s originálním firmwarem, zvukový čip ES5505
// OTIS (21 / 32 hlasů), efektový DSP ES5510 ESP, DUART MC68681 (MIDI a panel)
// a panel s displejem VFD 2×40 znaků (include/synth/ensoniq/esqemu.h). Firmware
// a vlnové ROM nejsou volně šiřitelné, načítají se ze SD karty (ensoniq/<model>/).
//
// MIDI jde jako na originálu do kanálu A DUARTu (po bajtech s rozestupem 320 µs).
// Nativní kmitočet je clock / (16 × hlasů): VFX 10 MHz / 336 = 29 762 Hz, SD-1 32
// 15,24 MHz / 512 = 29 762 Hz; převádí se na výstupní polyfázovým windowed-sinc
// filtrem (jako TG100).
//
// Musashi má globální stav: najednou smí běžet jen jedna instance CEnsoniqCore.
// Nezávisí na Circle (host test tests/ensoniq); zámky a zátěž řeší obal
// CEnsoniqSynth (src/synth/ensoniqsynth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _ensoniqcore_h
#define _ensoniqcore_h

#include <stddef.h>
#include <stdint.h>

namespace EnsoniqEmu
{
	struct TMachine;
}

class CEnsoniqCore
{
public:
	enum TModel
	{
		ModelVFX = 0,
		ModelVFXSD,
		ModelSD1,
		ModelSD132,
		ModelCount
	};

	// Obsah ROM tak, jak jsou soubory ve výpisu MAME (názvy viz GetRomName)
	struct TRoms
	{
		const uint8_t* pOSHigh = nullptr; // sudé bajty firmwaru (…high / …upper / …_hi)
		size_t nOSHighSize = 0;
		const uint8_t* pOSLow = nullptr;  // liché bajty firmwaru (…low / …lower / …_lo)
		size_t nOSLowSize = 0;
		const uint8_t* pWave0 = nullptr;  // horních 8 bitů vzorků, banka 0 dolní půlka (u14 / u57 / u34)
		const uint8_t* pWave1 = nullptr;  // banka 0 horní půlka (u15 / u58 / u35)
		const uint8_t* pNibbles = nullptr; // dolní 4 bity obou půlek (u16 / u60 / u36)
		const uint8_t* pWave2A = nullptr; // SD-1: banka 1, 16bitové vzorky (u38)
		const uint8_t* pWave2B = nullptr; // SD-1: banka 1 druhý megabajt (u37)
	};

	// Názvy souborů ROM podle MAME (firmware: první nalezená verze)
	struct TRomNames
	{
		const char* pOSHigh[2];
		const char* pOSLow[2];
		const char* pWave0;
		const char* pWave1;
		const char* pNibbles;
		const char* pWave2A; // nullptr = model banku 1 nemá
		const char* pWave2B;
	};
	static const TRomNames& GetRomNames(TModel Model);

	static constexpr size_t WaveSize = 0x80000;   // u14, u15, u16
	static constexpr size_t Wave2Size = 0x100000; // u37, u38
	static constexpr unsigned DisplayCols = 40;

	CEnsoniqCore(unsigned nSampleRate);
	~CEnsoniqCore();

	// ROM se zkopírují, firmware naběhne do příjmu MIDI. false = chybí ROM,
	// špatná velikost, nedostatek paměti, běží jiná instance nebo firmware MIDI nezapnul.
	bool Start(TModel Model, const TRoms& Roms);
	bool IsRunning() const { return m_pMachine != nullptr; }
	TModel GetModel() const { return m_Model; }
	unsigned GetBootMillis() const { return m_nBootMillis; }

	// Efekty ESP: vypnuté = ESP neběží, výstup je prostý součet kanálů OTIS
	void SetEffects(bool bOn);
	bool GetEffects() const { return m_bEffects; }

	// MIDI do kanálu A DUARTu (bajty čekají ve frontě, false = fronta plná)
	bool ShortMessage(uint32_t nMessage);
	bool SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();

	// Tlačítko panelu (stisk a puštění, VFX čísla tlačítek z esqpanel.cpp)
	bool PressButton(uint8_t nButton);

	// Stereo float (L, P prokládaně), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	double GetNativeRate() const;
	unsigned GetVoices() const;        // hlasy OTIS (21 / 32)
	unsigned GetActiveVoices() const;  // znějící hlasy
	unsigned GetPendingMIDIBytes() const;
	unsigned GetMIDIOverruns() const;
	unsigned GetESPProgramLength() const; // instrukce ESP na vzorek (0 = ESP stojí)
	unsigned GetUnmappedAccesses() const;
	uint32_t GetLastUnmappedAddress() const;
	uint32_t GetPC() const;

	// Řádek displeje VFD (0 nebo 1), 40 znaků ASCII zakončených nulou
	const char* GetDisplayRow(unsigned nRow) const;
	// Atribut znaku VFD: 0x02 podtržení, 0x04 blikání (vybraný program)
	uint8_t GetDisplayAttr(unsigned nRow, unsigned nCol) const;

	// Programy INT0–INT9 (6 v bance): názvy přečtené z VFD při startu
	static constexpr unsigned PresetCount = 60;
	static constexpr unsigned NameLength = 11;
	const char* GetPresetName(unsigned nPreset) const;
	// Název podtrženého (vybraného) programu na VFD; false = obrazovka výběru není vidět
	bool GetSelectedName(char* pName) const;

	static const char* GetModelName(TModel Model);  // "VFX", "VFX-SD", "SD-1", "SD-1 32"
	static const char* GetModelDir(TModel Model);   // "vfx", "vfxsd", "sd1", "sd132"
	static uint32_t CRC32(const uint8_t* pData, size_t nSize);

private:
	bool QueueByte(uint8_t nByte);
	void ReadSlotName(unsigned nSlot, char* pName) const;
	void FillInput();

	unsigned m_nSampleRate;
	TModel m_Model;
	EnsoniqEmu::TMachine* m_pMachine;
	unsigned m_nBootMillis;
	bool m_bEffects;
	char m_PresetNames[PresetCount][NameLength + 1];

	// Převzorkovač: polyfázový windowed-sinc (stereo)
	static constexpr unsigned Taps = 64;
	static constexpr unsigned Phases = 128;
	static constexpr unsigned InCap = 4096;
	static constexpr unsigned RunSamples = 64; // nativní vzorky na jeden běh
	void InitResampler(double nNativeRate);
	float m_Coef[Phases + 1][Taps];
	float m_In[2][InCap];
	unsigned m_nFill;
	uint64_t m_nPos;  // pozice výstupu ve vstupních vzorcích, 32.32
	uint64_t m_nStep; // vstupní vzorky na výstupní, 32.32
	double m_nStepRate; // nativní kmitočet, pro který platí m_nStep
	float m_nDCIn[2], m_nDCOut[2];
};

#endif
