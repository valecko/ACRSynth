//
// pdcore.h
//
// ACRSynth: jádro enginu Pd – obal knihovny libpd (Pure Data, BSD-3-Clause) bez
// Circle, aby šel přeložit i v host testu (tests/pd). Pd má globální stav, proto
// existuje jen jedna instance jádra (libpd_init jde volat jen jednou za běh).
//
// - Open(): otevře patch (.pd) ze složky; Pd čte soubor i abstrakce sám přes
//   open()/read() – na Pi newlib z circle-stdlib nad FatFs, ve Windows a v testu
//   souborový systém hosta.
// - ShortMessage(): MIDI do patche – notein / ctlin / bendin / touchin / polytouchin
//   / pgmin (strukturovaně) a midiin (syrové bajty).
// - Render(): stereo výstup dac~ (kanály 1 a 2) po blocích 64 vzorků Pd.
// - Výpisy Pd (print, chyby) jdou do kruhové fronty, kterou čte PopLog().
//
// Volající (CPdSynth) drží svůj zámek kolem všech metod: Pd není vícevláknové.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _pdcore_h
#define _pdcore_h

#include <cstddef>
#include <cstdint>

class CPdCore
{
public:
	static constexpr unsigned BlockSize = 64; // DEFDACBLKSIZE
	static constexpr unsigned Channels = 2;

	CPdCore();
	~CPdCore();

	// Inicializace libpd (jen poprvé) a zvuku pro danou vzorkovací frekvenci
	bool Initialize(unsigned nSampleRate);

	// Složka s abstrakcemi pro všechny patche (např. pd/lib s rev3~.pd)
	void AddSearchPath(const char* pDir);

	// Otevře patch pFile ve složce pDir (zavře předchozí). Při chybě vrátí false a
	// krátký důvod v GetError(); patch s objekty, které nejde vytvořit, se otevře
	// (GetCreateErrors() > 0).
	bool Open(const char* pFile, const char* pDir);
	void Close();
	bool IsOpen() const { return m_pPatch != nullptr; }
	const char* GetError() const { return m_pError; }
	unsigned GetCreateErrors() const { return m_nCreateErrors; }

	// Text vypadá jako patch Pd ("#N canvas" na začátku)
	static bool IsPatchText(const char* pText, size_t nSize);

	void ShortMessage(uint32_t nMessage);
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();
	unsigned GetHeldNotes() const { return m_nHeldNotes; }

	// Prokládané stereo float
	void Render(float* pOut, size_t nFrames);

	// Výpisy Pd (bez konce řádku); false = fronta je prázdná
	bool PopLog(char* pBuffer, size_t nSize);

	// Pro tisk z libpd (statický hook)
	void Print(const char* pText);

private:
	void NoteOn(unsigned nChannel, unsigned nNote, unsigned nVelocity);

	static constexpr unsigned LogLines = 16;
	static constexpr unsigned LogLineSize = 96;

	void* m_pPatch;
	const char* m_pError;
	unsigned m_nCreateErrors;

	float m_Out[BlockSize * Channels];
	unsigned m_nOutPos;

	uint8_t m_Held[16][128];
	unsigned m_nHeldNotes;

	char m_Log[LogLines][LogLineSize];
	unsigned m_nLogRead;
	unsigned m_nLogWrite;
};

#endif
