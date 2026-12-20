//
// speechcore.h
//
// ACRSynth: engine Speech – zpívající řečové čipy (bez Circle, testuje se
// i na PC v tests/speech).
//
// Varianta = čip (SP0256-AL2, Votrax SC-01A, TMS5220, TMS5100, MEA 8000),
// preset = věta zapsaná fonémy SAM (speechphonemes.h). Věta se rozdělí na
// slabiky (mezera = hranice slova, '-' = hranice slabiky uvnitř slova);
// každá nota zazpívá další slabiku: začátek (souhlásky), držená samohláska
// (opakuje se, dokud je klávesa dole), dozvuk dvojhlásky a konec slabiky
// po puštění klávesy. Režim „speak“ (CC102 ≥ 64) řekne celou větu.
//
// Výška tónu: čip dostane periodu buzení podle noty (setPitch), zbytek do
// přesné výšky doladí převzorkování z vlastní frekvence čipu na výstup
// (to zároveň posune formanty – CC74 posun formantů).
// SP0256 a Votrax hrají vlastní fonémy z ROM; TMS5220 / 5100 a MEA 8000
// nemají fonémy (mluví z dat) – CSpeechCore z tabulky formantů za běhu
// skládá rámce LPC (TMS, odrazové koeficienty z formantů) nebo rámce
// formantů (MEA 8000).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _speechcore_h
#define _speechcore_h

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

namespace acr {
namespace sound {
class SpeechChip;
}
}

class CSpeechCore
{
public:
	enum TChip
	{
		ChipSP0256 = 0,
		ChipVotrax,
		ChipTMS5220,
		ChipTMS5100,
		ChipMEA8000,
		ChipCount
	};

	static constexpr size_t SP0256RomSize = 2048;
	static constexpr size_t VotraxRomSize = 512;
	static constexpr size_t MaxTextLength = 255;

	CSpeechCore(unsigned nSampleRate);
	~CSpeechCore();

	static const char* GetChipName(TChip Chip);
	// ROM čipu (SP0256-AL2 2048 B, SC-01A 512 B); TMS a MEA ROM nepotřebují
	void SetRom(TChip Chip, const uint8_t* pData, size_t nSize);
	bool IsChipAvailable(TChip Chip) const;
	bool SetChip(TChip Chip);
	TChip GetChip() const { return m_Chip; }

	// Presety: vestavěné věty + poslední „SysEx text“
	static size_t GetPresetCount();
	static const char* GetPresetName(size_t nIndex);
	static const char* GetPresetText(size_t nIndex);
	bool SetPreset(size_t nIndex);
	size_t GetPreset() const { return m_nPreset; }
	// Text ze SysEx (fonémy SAM); přepne na preset „SysEx text“. false = neznámý foném.
	bool SetText(const char* pText);
	const char* GetText() const { return m_Text.c_str(); }

	void SetChannel(int nChannel) { m_nChannel = nChannel; }   // -1 = všechny
	void SetPitchBendRange(int nSemitones) { m_nBendRange = nSemitones; }

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	// Stereo float (L = R), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	bool IsSounding() const;
	// Informace pro displej
	int GetNote() const { return m_nNoteCount ? m_Notes[m_nNoteCount - 1] : -1; }
	size_t GetSyllableCount() const { return m_Syllables.size(); }
	size_t GetSyllableIndex() const { return m_nLastSyllable; }
	const char* GetSyllableText() const;
	bool IsSpeakMode() const { return m_bSpeakMode; }
	float GetPitch() const { return m_nPitchHz; }

private:
	struct TSyllable
	{
		std::vector<uint8_t> Onset, Tail, Coda, Pause;
		int nHold;   // -1 = slabika bez samohlásky
		std::string Label;
	};

	bool Compile();
	void ResetVoice();
	void StartSyllable(size_t nIndex, bool bHold);
	void Release();
	void NoteOn(int nNote, int nVelocity);
	void NoteOff(int nNote);
	void ControlChange(int nCC, int nValue);
	void ResetControllers();

	void QueuePush(uint8_t nCode);
	bool QueuePop(uint8_t& nCode);
	void QueueClear() { m_nQueueHead = m_nQueueCount = 0; }

	// Obsluha čipu (jeden vzorek čipu)
	void Service();
	void ServiceTMS();
	void ServiceMEA();
	int NextFrameUnit();
	void EncodeTMSFrame(int nUnit);
	void EncodeMEAFrame(int nUnit);
	void StartPhrase();
	void WriteCode(uint8_t nCode);
	void PutBits(uint32_t nValue, int nBits);
	void FlushBits();
	void PrepareFormantTables();

	void UpdateControl(unsigned nSamples);
	void UpdateFilter(float nCutoff);

	unsigned m_nSampleRate;
	TChip m_Chip;
	acr::sound::SpeechChip* m_pChip;
	std::vector<uint8_t> m_RomSP0256, m_RomVotrax;

	// Věta
	size_t m_nPreset;
	std::string m_Text;      // fonémy aktuálního presetu
	std::string m_SysExText; // text presetu „SysEx text“
	std::vector<TSyllable> m_Syllables;
	size_t m_nNextSyllable;
	size_t m_nLastSyllable;

	// Fronta jednotek čipu (allofony / fonémy / jednotky formantů)
	static constexpr unsigned QueueSize = 512;
	uint8_t m_Queue[QueueSize];
	unsigned m_nQueueHead, m_nQueueCount;
	int m_nHold;              // držená samohláska (-1 = nic)
	bool m_bHolding;
	unsigned m_nHoldEmitted;
	std::vector<uint8_t> m_Rest;   // dozvuk + konec slabiky po puštění

	// Rámce TMS / MEA
	int m_nFrameUnit;
	int m_nFrameLeft;
	bool m_bTalking;
	bool m_bStopSent;
	uint32_t m_nBitAcc;
	int m_nBitCount;
	std::vector<uint8_t> m_Bytes;
	uint8_t m_LastMEAFrame[4];
	// Předpočítané rámce jednotek formantů pro aktuální čip
	uint8_t m_TMSEnergy[64];
	uint8_t m_TMSK[64][10];
	uint8_t m_MEAFrame[64][4];

	// MIDI
	int m_nChannel;
	int m_nBendRange;
	int m_Notes[16];
	int m_nNoteCount;
	bool m_bSustain, m_bSustained;
	int m_nVelocity;
	bool m_bSpeakMode;
	int m_nBend;
	int m_nModWheel, m_nVolume, m_nExpression;
	int m_nGlide, m_nFormant, m_nBrightness;
	int m_nVibRate, m_nVibDepth, m_nVibDelay;

	// Výška a převzorkování
	float m_nCurNote, m_nTargetNote;
	float m_nPitchHz;
	float m_nVibPhase;
	float m_nVibTime;
	double m_nPos, m_nStep;
	float m_nS0, m_nS1;
	unsigned m_nControlLeft;
	float m_nGain, m_nGainTarget;

	// DC filtr a dolní propust (biquad)
	float m_nDcX, m_nDcY, m_nDcR;
	float m_nCutoff;
	float m_B0, m_B1, m_B2, m_A1, m_A2;
	float m_X1, m_X2, m_Y1, m_Y2;

	int m_nLastWritten;   // poslední kód zapsaný do SP0256 / Votraxu
};

#endif
