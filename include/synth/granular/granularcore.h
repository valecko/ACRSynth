//
// granularcore.h
//
// ACRSynth: jádro enginu Granular – granulární syntéza z bloků Mutable Instruments
// Beads (https://github.com/pichenettes/eurorack, MIT): zpožďovací linka
// (beads::DelayLine), přehrávače zrn (beads::DelayGranularPlayer, WavetableGrain),
// generátor spouštění zrn (beads::TriggerGenerator), reverb a limitery.
//
// Bez Circle (host test tests/granular). Zdroj zrn:
// - buffer: WAV ze SD karty nebo vestavěný generovaný zvuk, smyčka zapisovaná do
//   jedné společné zpožďovací linky (freeze = zápis stojí), z níž čtou zrna všech hlasů
// - wavetable: vestavěné vlny Beads (12 bank po 16 vlnách, banka = knob feedback)
//
// Hlas = granulátor (vlastní generátor spouštění a 32 zrn) s výškou noty, obálkou
// a suchou cestou (výška noty: přehrávání zdroje, resp. oscilátor vln Beads).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _granularcore_h
#define _granularcore_h

#include <cstddef>
#include <cstdint>
#include <vector>

struct TGranularVoice;
class CGranularWavePlayer;
struct TGranularMix;

class CGranularCore
{
public:
	static constexpr unsigned SampleRate = 48000;
	static constexpr unsigned MaxVoices = 4;
	static constexpr unsigned MaxSourceSeconds = 10;
	static constexpr size_t MaxSourceFrames = MaxSourceSeconds * SampleRate;
	static constexpr unsigned WavetableBanks = 12;
	static constexpr unsigned WavetableRootNote = 48; // vlny Beads: 130,81 Hz = C3

	// MIDI CC enginu (knoby a táhla přes CControllerMap, README_ACRSynth.md)
	static constexpr uint8_t CCPosition = 70;
	static constexpr uint8_t CCSize = 71;
	static constexpr uint8_t CCDensity = 72;
	static constexpr uint8_t CCTexture = 73;
	static constexpr uint8_t CCPitch = 74;
	static constexpr uint8_t CCSpread = 75;
	static constexpr uint8_t CCFeedback = 76;
	static constexpr uint8_t CCDryWet = 77;
	static constexpr uint8_t CCAttack = 78;
	static constexpr uint8_t CCRelease = 79;
	static constexpr uint8_t CCFreeze = 69;
	static constexpr uint8_t CCReverb = 91;

	// Sada nastavení (hodnoty 0..1 jako knoby, pitch v půltónech, časy v s)
	struct TPreset
	{
		const char* pName;
		float nPosition;   // 0 = začátek zdroje
		float nSize;       // 0 = krátká zrna, 1 = dlouhá (až 4 s)
		float nDensity;    // 0 = řídká, 1 = nejhustší
		float nTexture;    // tvar obálky zrna (Beads shape)
		float nPitch;      // posun výšky zrn v půltónech
		float nSpread;     // náhodnost pozice / velikosti a šířka sterea
		float nFeedback;   // zpětná vazba do bufferu (wavetable: volba banky)
		float nReverb;
		float nDryWet;     // 0 = jen suchý zvuk (zdroj s výškou noty), 1 = jen zrna
		float nAttack;     // s
		float nRelease;    // s
		float nPitchJitter; // attenuverter výšky Beads (> 0 náhodná procházka, < 0 skoky)
		bool bRandom;      // náhodné (true) nebo pravidelné spouštění zrn
		bool bReverse;     // zrna pozpátku
		bool bFreeze;      // výchozí freeze (buffer se nepřepisuje)
	};

	static constexpr unsigned PresetCount = 9;
	static const TPreset Presets[PresetCount];

	// Vestavěné zdroje bez souborů (generované do bufferu) a vlny Beads
	static constexpr unsigned BuiltinCount = 4;
	static const char* GetBuiltinName(unsigned nIndex);
	static bool IsBuiltinWavetable(unsigned nIndex) { return nIndex == BuiltinCount - 1; }
	// Vyrobí vestavěný zdroj (stereo int16 prokládaně, 48 kHz) a jeho kořenovou notu
	static bool GenerateBuiltin(unsigned nIndex, std::vector<int16_t>& Frames, unsigned& nRootNote);

	CGranularCore();
	~CGranularCore();

	bool Initialize(unsigned nVoices);

	// Zdroj: buffer (data převezme, prokládané stereo int16, 48 kHz, max.
	// MaxSourceFrames) nebo vlny Beads. Volat pod zámkem audia.
	void SetBufferSource(std::vector<int16_t>& Frames, unsigned nRootNote);
	void SetWavetableSource();
	bool IsWavetableSource() const { return m_bWavetable; }
	size_t GetSourceFrames() const { return m_Source.size() / 2; }
	unsigned GetRootNote() const { return m_nRootNote; }

	void SetPreset(unsigned nIndex);
	unsigned GetPreset() const { return m_nPreset; }
	const TPreset& GetParameters() const { return m_Params; }
	bool IsFrozen() const { return m_bFreeze; }

	void SetPitchBendRange(unsigned nSemitones) { m_nPitchBendRange = nSemitones; }

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();

	// Prokládané stereo float, libovolný počet vzorků
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetActiveGrains() const;

private:
	static constexpr size_t BlockSize = 32;

	void RenderBlock(float* pOut, size_t nFrames);
	void UpdateMix();
	void PrefillDelayLine();
	unsigned AllocateVoice(uint8_t nNote);
	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	void ReleaseSustained();

	unsigned m_nVoices;
	TGranularVoice* m_pVoices;
	TGranularMix* m_pMix;          // zpožďovací linka, reverb, limitery (Beads)
	uint8_t* m_pDelayMemory;
	uint16_t* m_pReverbMemory;

	std::vector<int16_t> m_Source; // smyčka zdroje (prokládané stereo)
	size_t m_nSourcePos;           // čtecí pozice smyčky zapisované do linky
	unsigned m_nRootNote;
	bool m_bWavetable;

	TPreset m_Params;
	unsigned m_nPreset;
	bool m_bFreeze;
	bool m_bSustain;
	float m_nPitchBend;            // půltóny
	unsigned m_nPitchBendRange;
	float m_nVolume;               // CC 7 × CC 11
	uint8_t m_nCC7, m_nCC11;
	unsigned m_nAge;

	float m_nDry, m_nWet;          // plynulé dry/wet (Beads ParameterInterpolator)
	float m_FeedbackLP[2];         // výstup zrn pro zpětnou vazbu (jako Beads)
	int m_nBank;                   // banka vln Beads (hystereze)
};

#endif
