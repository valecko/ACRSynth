//
// prophet5core.h
//
// ACRSynth: engine Prophet-5 / Six-Trak – analogové hlasy Sequential Circuits
// podle ovladačů MAME (m1macrophage, BSD-3), buzené přímo z MIDI bez firmwaru.
//
//   - Prophet-5 rev 3 (MAME sequential/prophet5.cpp): 5 hlasů, každý se dvěma
//     VCO CEM3340, filtrem CEM3320 (4 póly), dvěma obálkami CEM3310 a OTA
//     CA3280 jako mix a VCA. Společné: LFO (CEM3340), šum, wheel-mod, poly-mod
//     cesty a součtové CV podle schémat. Zapojení a konstanty součástek jsou
//     převzaté z MAME (prophet5_voice_device, prophet5_audio_device).
//   - Six-Trak (MAME sequential/sixtrak.cpp): 6 hlasů s čipem CEM3394 (VCO,
//     VCF, VCA v jednom), sdílený šum. Obálky a LFO počítal firmware Z80,
//     tady je počítá engine (prophet5core.cpp).
//
//   Firmware se neemuluje: noty, obálky (Six-Trak), LFO (Six-Trak), unison,
//   glide a přidělování hlasů dělá engine sám a nastavuje CV (napětí/proudy)
//   obvodů přímo. Ladění VCO odpovídá ideálnímu autotune.
//
//   MIDI (kterýkoli kanál, engine je monotimbrální jako originál):
//     Program Change = preset aktuálního modelu
//     1 mod wheel (hloubka wheel-mod / LFO), 5 glide, 7 hlasitost, 11 expression,
//     64 sustain, 71 rezonance, 72 release (obě obálky), 73 attack (obě),
//     74 cutoff, 75 decay (obě), 76 rychlost LFO, 77 poly-mod osc B (Prophet-5)
//     / modulace filtru VCO (Six-Trak), 78 šum, 79 obálka filtru,
//     94 rozladění osc B (Prophet-5) / unison (Six-Trak), 102 unison (>= 64),
//     120 / 123 vypnutí not, 121 reset ovladačů, pitch bend +-2 půltóny
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _prophet5core_h
#define _prophet5core_h

#include <cstddef>
#include <cstdint>

class CProphet5Core
{
public:
	enum TModel
	{
		ModelProphet5,
		ModelSixTrak,
		NumModels
	};

	static constexpr unsigned MaxVoices = 6;

	// Patch Prophet-5: hodnoty knobů 0–1 (firmware je převádí DAC na 0–10 V),
	// přepínače jako na panelu
	struct TP5Patch
	{
		const char* pName;
		// Osc A: ladění v půltónech, tvary, šířka pulzu, sync na osc B
		float OscAFreq;
		bool ASaw, APulse, ASync;
		float APW;
		// Osc B: ladění (půltóny), jemné ladění (půltóny), tvary, LFO režim, klávesnice
		float OscBFreq, OscBFine;
		bool BSaw, BTri, BPulse, BLoFreq, BKbd;
		float BPW;
		// Poly-mod: zdroje (obálka filtru, osc B) a cíle
		float PmodEnv, PmodOscB;
		bool PmodFreqA, PmodPWA, PmodFilter;
		// LFO a wheel-mod (zdroj LFO <-> šum, cíle)
		float LfoFreq;
		bool LfoSaw, LfoTri, LfoSqr;
		float WmodMix;
		bool WFreqA, WFreqB, WPWA, WPWB, WFilter;
		// Mixer
		float MixA, MixB, MixNoise;
		// Filtr a obálky
		float Cutoff, Res, FEnvAmt;
		bool FKbd;
		float FA, FD, FS, FR;
		float AA, AD, AS, AR;
		float Glide;  // 0 = vypnuto
		bool Unison;
	};

	// Patch Six-Trak (parametry panelu Six-Traku, 0–1)
	struct TSTPatch
	{
		const char* pName;
		float OscFreq;      // půltóny
		bool Tri, Saw, Pulse;
		float PW;
		float Noise;        // poměr šum / VCO (mixer balance CEM3394)
		float Cutoff, Res, FEnvAmt, Kbd, FMod;  // FMod = modulace filtru trojúhelníkem VCO
		float FA, FD, FS, FR;
		float AA, AD, AS, AR;
		float LfoRate, LfoAmt;
		bool LfoSquare, LfoPitch, LfoFilter, LfoPW;
		float Glide;
		bool Unison;
		float Detune;       // rozladění hlasů v unisonu (0–1 = 0–30 centů)
	};

	CProphet5Core(unsigned nSampleRate, unsigned nOversample);
	~CProphet5Core();

	// false = nedostatek paměti pro hlasy (engine pak mlčí)
	bool IsReady() const { return m_pP5Voices && m_pSTVoices && m_pP5 && m_pST; }

	void SetModel(unsigned nModel);
	unsigned GetModel() const { return m_nModel; }
	static const char* GetModelName(unsigned nModel);
	static unsigned GetVoiceCount(unsigned nModel);

	unsigned GetPresetCount() const;
	unsigned GetPreset() const { return m_nPreset; }
	const char* GetPresetName(unsigned nPreset) const;
	void SetPreset(unsigned nPreset);

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	// Stereo (L = R) float výstup, přibližně -1..1
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetOversample() const { return m_nOversample; }

	// Pro testy: aktuální patch (lze upravit, po úpravě zavolat ApplyPatch)
	TP5Patch& P5Patch() { return m_P5; }
	TSTPatch& STPatch() { return m_ST; }
	void ApplyPatch();

private:
	struct TP5Voice;
	struct TSTVoice;
	struct TP5Common;
	struct TSTCommon;

	void NoteOn(unsigned nNote);
	void NoteOff(unsigned nNote);
	void ReleaseAll();
	void ControlChange(unsigned nCC, unsigned nValue);
	void PitchBend(int nValue);
	void StartVoice(unsigned nVoice, unsigned nNote, bool bRetrigger);
	void GateOff(unsigned nVoice);

	void UpdateP5Common();
	void UpdateSTCommon();
	void ControlTickP5();
	void ControlTickST();
	float RenderSampleP5();
	float RenderSampleST();
	float Decimate(const float* pIn);

	unsigned m_nSampleRate;
	unsigned m_nOversample;
	float m_nInternalRate;

	unsigned m_nModel;
	unsigned m_nPreset;
	TP5Patch m_P5;
	TSTPatch m_ST;

	TP5Voice* m_pP5Voices;
	TSTVoice* m_pSTVoices;
	TP5Common* m_pP5;
	TSTCommon* m_pST;

	// Přidělování hlasů
	struct TVoiceState
	{
		int nNote;          // -1 = volný
		bool bGate;
		bool bSustained;
		unsigned nAge;
	};
	TVoiceState m_Voices[MaxVoices];
	unsigned m_nAgeCounter;
	uint8_t m_NoteStack[16];  // držené klávesy (unison, poslední má přednost)
	unsigned m_nStackSize;

	// MIDI stav
	float m_nModWheel;      // 0–1
	float m_nBendSemis;
	bool m_bSustain;
	float m_nVolume, m_nExpression;

	// Řízení (control rate) a decimace
	unsigned m_nControlCounter;
	uint32_t m_nNoise;
	static constexpr unsigned DecimTaps = 31;
	float m_DecimCoef[DecimTaps];
	float m_DecimHist[DecimTaps * 2];
	unsigned m_nDecimPos;
};

#endif
