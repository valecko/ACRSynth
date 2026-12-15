//
// homekeyscore.h
//
// ACRSynth: engine Home Keys – levné domácí klávesy Casio z let 1995–2000 s CPU
// GT913 (CTK-551, CTK-601, CTK-630, CTK-530, Celviano AP-10). Emuluje se celý
// stroj z MAME (BSD-3, src/mame/casio/ctk551.cpp): CPU GT913 s firmwarem z ROM
// a 24hlasý zvuk DPCM. Zařízení GT913 je společné s enginem GZ-70SP
// (include/synth/gz70sp/gt913emu.h); modely se liší jen zapojením (velikost ROM
// a RAM, takt, porty, sériový port MIDI, přepínač režimu) a zakódováním ROM.
//
// MIDI jde jako na originálu do sériového vstupu (po bajtech, rozestup 320 µs).
// Firmware kláves přijímá MIDI na všech kanálech, program change vybírá hlas
// (tone). Klávesy ani tlačítka panelu se neemulují (jen přepínač režimu
// v poloze Normal a zapnutí).
//
// Nativní kmitočet krystal / 208 stereo (96,15 kHz při 20 MHz, 115,38 kHz při
// 24 MHz, 144,23 kHz při 30 MHz) se převádí na výstupní polyfázovým filtrem
// windowed-sinc (64 odboček, Kaiser, jako GZ-70SP).
//
// Nezávisí na Circle (host test tests/homekeys); zámky, LCD a zátěž řeší obal
// CHomeKeysSynth (src/synth/homekeyssynth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _homekeyscore_h
#define _homekeyscore_h

#include <stddef.h>
#include <stdint.h>

class CHomeKeysMachine;

class CHomeKeysCore
{
public:
	// Pořadí = pořadí variant v menu (nejnovější a nejlépe zdokumentované první)
	enum class TModel
	{
		CTK551,
		CTK601,
		CTK630,
		CTK530,
		AP10,
		PSR11,
		PSS170,
		PSR150,
		PSR110,
		PSR75,
		PSR180,
		PSR76,
		PSS12,
		PSS6,
		PSR190,
		PSR78,
		Count
	};
	static constexpr size_t ModelCount = static_cast<size_t>(TModel::Count);

	struct TModelInfo
	{
		const char* pKey;      // hodnota klíče [homekeys] model
		const char* pName;     // název pro OLED / menu (max. 8 znaků)
		const char* pRomFile;  // název ROM jako v MAME (ROM_START)
		const char* pRomFileOld; // starší název v sadách MAME (např. 0.264: ctk551.lsi2)
		uint32_t nRomSize;     // velikost souboru
		uint32_t nRomCRC32;    // CRC32 souboru podle MAME
		uint32_t nXtal;        // krystal CPU (Hz), CPU běží na polovině
		unsigned nYear;
		unsigned nPresets;     // počet hlasů (program change 0..nPresets-1)
	};

	CHomeKeysCore(unsigned nSampleRate);
	~CHomeKeysCore();

	static const TModelInfo& GetModelInfo(TModel Model);
	static const char* GetModelName(TModel Model) { return GetModelInfo(Model).pName; }

	// ROM (soubor z MAME, pořadí bajtů jako v souboru) se zkopíruje (Casio
	// navíc dekóduje), vytvoří se stroj podle modelu a firmware naběhne (Casio do
	// příjmu MIDI). false = špatná velikost, nedostatek paměti nebo firmware
	// nenaběhl.
	bool Start(TModel Model, const uint8_t* pRom, size_t nSize);
	bool IsRunning() const { return m_pMachine != nullptr; }
	TModel GetModel() const { return m_Model; }

	// Doba náběhu firmwaru v emulovaném čase (ms) při posledním Start()
	unsigned GetBootMillis() const { return m_nBootMillis; }

	// MIDI do sériového vstupu (bajty čekají ve frontě, false = fronta plná)
	bool ShortMessage(uint32_t nMessage);
	bool SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();

	// Stereo float (L, P prokládaně), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetPendingMIDIBytes() const;
	bool HasCrashed() const; // neplatná instrukce (špatná ROM)

	// Název hlasu (tone) modelu, "" mimo rozsah
	static const char* GetPresetName(TModel Model, unsigned nPreset);
	static uint32_t CRC32(const uint8_t* pData, size_t nSize);

private:
	void FillInput();

	unsigned m_nSampleRate;
	TModel m_Model;
	uint8_t* m_pRom;
	size_t m_nRomSize;
	CHomeKeysMachine* m_pMachine;
	unsigned m_nBootMillis;

	// Převzorkovač: polyfázový windowed-sinc (stereo)
	static constexpr unsigned Taps = 64;
	static constexpr unsigned Phases = 128;
	static constexpr unsigned InCap = 4096;
	static constexpr unsigned RunSamples = 64; // nativní vzorky na jeden běh CPU
	void InitResampler(double nNativeRate);
	float m_Coef[Phases + 1][Taps];
	float m_In[2][InCap];
	int16_t m_Native[2 * RunSamples]; // výstup stroje za jeden běh
	unsigned m_nFill;
	uint64_t m_nPos;  // pozice výstupu ve vstupních vzorcích, 32.32
	uint64_t m_nStep; // vstupní vzorky na výstupní, 32.32
	float m_nDCIn[2], m_nDCOut[2];
};

#endif
