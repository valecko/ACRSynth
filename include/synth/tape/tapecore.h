//
// tapecore.h
//
// ACRSynth: jádro enginu Tape – emulace Mellotronu / Chamberlinu nad vzorky
// uživatele (vlastní kód, bez Circle; host test tests/tape).
//
// CTapeSet = sada pásků: jeden vzorek (mono int16, 48 kHz) na klávesu, nota z názvu
// souboru (C3, F#4, Bb2, 060 …) nebo z bloku smpl. Klávesa bez vzorku hraje
// nejbližší vzorek transponovaný.
//
// CTapeCore = hlasy (jeden pásek na klávesu) se simulací pásku: omezená délka
// pásku (konec pásku = nota utichne), náběh hlavy (rampa a podladění na začátku),
// wow (pomalé kolísání rychlosti, společný capstan + vlastní pásek), flutter
// (rychlé kolísání), nestejné ladění kláves, saturace, šum pásku (podle počtu
// hrajících pásků), tón (dolní propust hlavy), rychlost motoru (±1 půltón),
// uvolnění (návrat pásku).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _tapecore_h
#define _tapecore_h

#include <cstddef>
#include <cstdint>
#include <vector>

class CGranularReader;

class CTapeSet
{
public:
	static constexpr unsigned StorageRate = 48000;     // vzorky jsou uložené při 48 kHz
	static constexpr unsigned MaxSeconds = 12;         // delší soubor se načte jen 12 s
	static constexpr unsigned MaxNotes = 128;

	CTapeSet();

	// Nota z názvu souboru: "C3", "F#4", "Bb2", "Fs3", "fl_g2", "Cello A#2 v1",
	// samotné číslo ("060") = číslo MIDI noty. nMiddleCOctave: oktáva noty 60
	// (4 = C4, 3 = C3). Vrací -1, když název notu neobsahuje.
	static int ParseNoteName(const char* pFileName, int nMiddleCOctave);

	// Načte jeden soubor WAV (mono / stereo se smíchá do mono, libovolný kmitočet).
	// Nota z názvu, jinak z bloku smpl (jinak 60). Při chybě false a důvod v pError.
	bool LoadFile(const char* pFileName, CGranularReader& Reader, int nMiddleCOctave, const char*& pError);

	// Přidá vzorek přímo (host test); obsazená nota se přepíše
	void AddNote(unsigned nNote, std::vector<int16_t>&& Frames);

	// Po načtení všech souborů: mapa nejbližších vzorků a společná normalizace sady
	// (nejhlasitější vzorek na -1 dB, poměry hlasitostí kláves zůstanou)
	void Finalize();

	unsigned GetNoteCount() const { return m_nNotes; }
	unsigned GetLowestNote() const { return m_nLowest; }
	unsigned GetHighestNote() const { return m_nHighest; }
	size_t GetMemorySize() const;

	// Vzorek pro klávesu (nejbližší), nSampleNote = nota vzorku; nullptr, když je sada prázdná
	const std::vector<int16_t>* GetSample(unsigned nKey, unsigned& nSampleNote) const;
	float GetScale() const { return m_nScale; }

private:
	std::vector<int16_t> m_Notes[MaxNotes];
	uint8_t m_Nearest[MaxNotes];
	unsigned m_nNotes;
	unsigned m_nLowest;
	unsigned m_nHighest;
	float m_nScale;
};

class CTapeCore
{
public:
	static constexpr unsigned MaxVoices = 35; // Mellotron M400 má 35 kláves
	static constexpr unsigned PresetCount = 12;

	// Parametry presetu 0–127 (jako CC)
	struct TPreset
	{
		const char* pName;
		uint8_t nWow;        // CC 16
		uint8_t nFlutter;    // CC 17
		uint8_t nLength;     // CC 18: 1–12 s (81 ≈ 8 s)
		uint8_t nAttack;     // CC 73: náběh hlavy 1–150 ms
		uint8_t nTone;       // CC 74: dolní propust 1,2–20 kHz (127 = otevřeno)
		uint8_t nSaturation; // CC 19
		uint8_t nNoise;      // CC 80
		uint8_t nSpeed;      // CC 81: 64 = jmenovitá rychlost, ±1 půltón
		uint8_t nRelease;    // CC 72: 10–600 ms
		uint8_t nKeyDetune;  // CC 82: nestejné ladění kláves 0–±25 centů
	};

	CTapeCore(unsigned nSampleRate);

	bool Initialize(unsigned nVoices);

	// Sada pásků (vlastní ji volající, musí žít, dokud ji jádro používá); nullptr = ticho
	void SetTapeSet(const CTapeSet* pSet);
	const CTapeSet* GetTapeSet() const { return m_pSet; }

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();
	void SetPitchBendRange(unsigned nSemitones) { m_nBendRange = static_cast<float>(nSemitones); }

	void SetPreset(unsigned nIndex);
	unsigned GetPresetIndex() const { return m_nPreset; }
	static const TPreset& GetPreset(unsigned nIndex);

	// Rendruje prokládané stereo float (mono pásky do obou kanálů)
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	float GetTapeLengthSeconds() const;
	// Nejdelší zbývající čas pásku mezi drženými klávesami (s), 0 = nic nehraje
	float GetRemainingSeconds() const;

private:
	enum class TStage : uint8_t
	{
		Off,
		Playing,
		Release,
		Fade, // rychlé dohrání (konec pásku, ukradený hlas)
	};

	struct TVoice
	{
		TStage Stage;
		uint8_t nKey;
		bool bHeld;      // klávesa dole
		bool bSustained; // puštěná, drží ji pedál
		const std::vector<int16_t>* pSample;
		float nNoteOffset;  // půltóny vůči vzorku (transpozice + ladění klávesy)
		uint64_t nPosition; // 32.32 pozice ve vzorku (48 kHz)
		float nVelocityGain;
		float nLevel;   // obálka (náběh, uvolnění)
		float nTime;    // s od stisku
		float nWowPhase;
		float nFlutterNoise; // vlastní flutter pásku (filtrovaný šum)
		uint32_t nAge;
	};

	void NoteOn(unsigned nKey, unsigned nVelocity);
	void NoteOff(unsigned nKey);
	void ControlChange(unsigned nController, unsigned nValue);
	void ApplyParameter(unsigned nController, unsigned nValue);
	void UpdateDerived();
	float Random();          // -1..1
	float KeyDetuneCents(unsigned nKey) const;

	unsigned m_nSampleRate;
	unsigned m_nVoices;
	TVoice m_Voices[MaxVoices];
	const CTapeSet* m_pSet;
	unsigned m_nPreset;
	uint32_t m_nAgeCounter;
	uint32_t m_nRandom;

	// Parametry 0–127
	uint8_t m_nWow, m_nFlutter, m_nLength, m_nAttack, m_nTone, m_nSaturation, m_nNoise, m_nSpeed, m_nRelease, m_nKeyDetune;

	// Odvozené hodnoty
	float m_nWowDepth;      // relativní odchylka rychlosti
	float m_nFlutterDepth;
	float m_nLengthSeconds;
	float m_nAttackSeconds;
	float m_nReleaseCoeff;  // na vzorek
	float m_nToneCoeff;     // SVF g
	bool m_bToneOpen;
	float m_nDrive;
	float m_nNoiseLevel;
	float m_nSpeedRatio;
	float m_nDetuneCents;

	// Společný capstan
	float m_nWowPhase;
	float m_nWowDrift, m_nWowDriftTarget;
	float m_nFlutterPhase;
	float m_nFlutterNoise;

	// Výstup
	float m_nBend;       // půltóny
	float m_nBendRange;
	float m_nVolume;     // CC 7
	float m_nExpression; // CC 11
	bool m_bSustain;
	float m_nToneLow, m_nToneBand; // stav SVF
	float m_nHissHP;               // stav horní propusti šumu
	float m_nHissLevel;            // vyhlazená úroveň šumu podle hrajících pásků
};

#endif
