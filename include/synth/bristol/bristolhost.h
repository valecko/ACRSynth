//
// bristolhost.h
//
// ACRSynth: engine Bristol – C rozhraní mezi C++ jádrem (CBristolCore) a převzatým
// kódem Bristolu (Nick Copeland, GPLv3+). Hostitel nahrazuje audio a MIDI vlákna
// Bristolu (audiothread.c, midithread.c, midihandlers.c, bristolsystem.c) a GUI
// brighton (bristolgui.c) – vše běží v jednom vlákně pod zámkem enginu.
//
// Hlavičky Bristolu nejdou vložit do C++ (pole "operator" ve strukturách), proto je
// rozhraní neprůhledné: emulace se vybírá číslem TBristolEmulation.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _bristolhost_h
#define _bristolhost_h

#ifdef __cplusplus
extern "C" {
#endif

// Emulace Bristolu (pořadí = varianty enginu)
enum
{
	BristolEmulationMini,
	BristolEmulationExplorer,
	BristolEmulationProphet,
	BristolEmulationOBX,
	BristolEmulationJuno,
	BristolEmulationOdyssey,
	BristolEmulationCount
};

// Hostitel enginu (bristolhost.c)

// Paleta operátorů, tabulky frekvencí, hlasy; nBlockFrames musí být násobek 8
int BristolHostInit(int nSampleRate, int nBlockFrames, int nMaxVoices);
// Vytvoří instanci emulace (algoritmus + lokální proměnné hlasů), jen při startu
int BristolHostCreate(int nEmulation, int nVoices);
// Aktivní emulace (jediná v seznamu audiolist), uvolní všechny hlasy
void BristolHostSelect(int nEmulation);
int BristolHostGetSelected(void);
void BristolHostSetVoices(int nEmulation, int nVoices);
int BristolHostGetVoices(int nEmulation);

// Zprávy jako z GUI: operátor (zvuk emulace nebo globální), parametr, hodnota 0–16383
void BristolHostParam(int nOperator, int nController, int nValue);
// NRP / RP Bristolu (zisk, ladění, glide, pitch bend…), hodnota 0–16383
void BristolHostNRP(int nNRP, int nValue);
// RP 0 = rozsah pitch bendu v půltónech, NRP detune (BRISTOL_NRP_DETUNE)
#define BristolRPPitchBend 0
#define BristolNRPDetune 16381

// MIDI (kanál filtruje volající)
void BristolHostNoteOn(int nKey, int nVelocity);
void BristolHostNoteOff(int nKey, int nVelocity);
void BristolHostController(int nController, int nValue);
void BristolHostPitchBend(int nValue);
void BristolHostChannelPressure(int nValue);
void BristolHostAllNotesOff(void);

// Jeden blok nBlockFrames prokládaného sterea v rozsahu Bristolu (±32767)
void BristolHostRender(float* pStereo);
int BristolHostGetActiveVoices(void);
// Bajty alokované přes bristolmalloc / brightonmalloc (test: po startu se nemění)
unsigned long BristolHostGetAllocatedBytes(void);

// Bezhlavé GUI brighton (bristolgui.c): originální soubory brighton<Synth>.c
// převádějí ovladače panelu a paměti (presety) na parametry enginu.

int BristolGuiInit(int nEmulation);
int BristolGuiGetPresetCount(int nEmulation);
int BristolGuiGetPresetLocation(int nEmulation, int nPreset);
// Načte paměť (preset) – pošle enginu všechny ovladače panelu
int BristolGuiLoadPreset(int nEmulation, int nPreset);
// Ovladač panelu (index v tabulce locations[]) jako pohyb knobem, hodnota 0–1
void BristolGuiSetControl(int nEmulation, int nIndex, float nValue);
float BristolGuiGetControl(int nEmulation, int nIndex);
float BristolGuiGetControlRange(int nEmulation, int nIndex);
const char* BristolGuiGetControlName(int nEmulation, int nIndex);
int BristolGuiGetControlCount(int nEmulation);
const char* BristolGuiGetAlgoName(int nEmulation);

#ifdef __cplusplus
}
#endif

#endif
