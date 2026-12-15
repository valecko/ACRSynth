//
// csoundcore.h
//
// ACRSynth: jádro enginu Csound – obal knihovny Csound 7 (LGPL 2.1+) bez Circle, aby
// šel přeložit i v host testu (tests/csound). Jedna instance Csoundu na jeden soubor
// .csd: Load() starou instanci zruší a vytvoří novou (csoundCreate, volby, překlad
// textu .csd, csoundStart).
//
// - Csound běží bez zvukových a MIDI zařízení (-n, MIDI přes externí callbacky):
//   ShortMessage() ukládá bajty do fronty, kterou si Csound čte při každém k-cyklu.
// - Render(): stereo výstup (spout) po blocích ksmps, škálovaný na 0dbfs = 1.
// - SetChannel() / GetChannel(): řídicí kanály (chnget / chnset v .csd).
// - Výpisy Csoundu jdou do kruhové fronty, kterou čte PopLog().
//
// Volající (CCsoundSynth) drží svůj zámek kolem všech metod.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _csoundcore_h
#define _csoundcore_h

#include <cstddef>
#include <cstdint>

class CCsoundCore
{
public:
	static constexpr unsigned Channels = 2;
	static constexpr unsigned MaxBlock = 4096; // ksmps * nchnls

	CCsoundCore();
	~CCsoundCore();

	bool Initialize(unsigned nSampleRate);

	// Přeloží a spustí text .csd (pName jen pro výpisy). Při chybě vrátí false a
	// krátký důvod v GetError(); podrobnosti jsou ve výpisech (PopLog).
	bool Load(const char* pText, size_t nSize, const char* pName);
	void Close();
	bool IsLoaded() const { return m_pCsound != nullptr; }
	const char* GetError() const { return m_pError; }

	// Text vypadá jako soubor .csd (obsahuje <CsoundSynthesizer>)
	static bool IsCsdText(const char* pText, size_t nSize);

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();

	void SetChannel(const char* pName, float nValue);
	// Hodnota řídicího kanálu; bNotFound = kanál v .csd neexistuje
	float GetChannel(const char* pName, bool* pNotFound = nullptr);

	// Počet hlasů = kanál "voices" (chnset active(1) v .csd), jinak 0
	unsigned GetVoices();
	unsigned GetKsmps() const { return m_nKsmps; }
	// Csound skončil (konec partitury nebo chyba při běhu) – výstup je ticho
	bool IsFinished() const { return m_bFinished; }

	// Prokládané stereo float
	void Render(float* pOut, size_t nFrames);

	// Výpisy Csoundu (bez konce řádku); false = fronta je prázdná
	bool PopLog(char* pBuffer, size_t nSize);

	// Pro callbacky Csoundu (statické funkce v csoundcore.cpp)
	void Message(const char* pText);
	int ReadMIDI(uint8_t* pBuffer, int nBytes);

private:
	bool PerformBlock();
	static void BlankOptions(char* pText);

	static constexpr unsigned LogLines = 16;
	static constexpr unsigned LogLineSize = 120;
	static constexpr unsigned MIDIQueueSize = 1024;

	void* m_pCsound;
	const char* m_pError;
	unsigned m_nSampleRate;
	unsigned m_nKsmps;
	unsigned m_nOutChannels;
	float m_nScale;
	bool m_bFinished;

	float m_Out[MaxBlock];
	unsigned m_nOutFrames;
	unsigned m_nOutPos;

	uint8_t m_MIDIQueue[MIDIQueueSize];
	unsigned m_nMIDIRead;
	unsigned m_nMIDIWrite;

	char m_LogPartial[LogLineSize];
	unsigned m_nLogPartial;
	char m_Log[LogLines][LogLineSize];
	unsigned m_nLogRead;
	unsigned m_nLogWrite;
};

#endif
