//
// mks20core.h
//
// ACRSynth: jádro enginu MKS-20 – Roland MKS-20 / RD-1000 a Rhodes MK-80
// (syntéza SA, 1986) nad emulátorem librdpiano (giulioz/rdpiano, GPL-3):
// procesor HD63701 s firmwarem CPU-B a zvukový čip SA (16 hlasů po 10 částech)
// z originálních ROM, chorus SpaceD (BBD chorus podle rdpiano), tremolo,
// středový EQ a převzorkování z 20 / 32 kHz na výstupní kmitočet.
//
// Nezávislé na Circle (používá ho i host test tests/mks20). ROM dodává volající,
// buffery musí platit po celou dobu života jádra.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _mks20core_h
#define _mks20core_h

#include <cstddef>
#include <cstdint>

class Mcu;
class SpaceD;

class CMKS20Core
{
public:
	enum TModel
	{
		ModelMKS20 = 0,
		ModelMK80,
		ModelCount
	};

	static constexpr unsigned ToneCount = 8;
	static constexpr size_t ProgramRomSize = 0x2000;  // RD200_B.bin (CPU-B)
	static constexpr size_t WaveRomSize = 0x20000;    // IC5 / IC6 / IC7
	static constexpr size_t ParamsRomSize = 0x20000;  // IC18

	// Wave[sada][čip]: sada 0 = A, 1 = B (MK-80 má jen jednu, B = A); čip 0 = IC5, 1 = IC6, 2 = IC7
	struct TRoms
	{
		const uint8_t* pProgram;
		const uint8_t* pWave[2][3];
		const uint8_t* pParams;
	};

	explicit CMKS20Core(unsigned nOutputRate);
	~CMKS20Core();

	// Spustí emulaci modelu s danými ROM a zvukem (false = málo paměti)
	bool Start(TModel Model, const TRoms& Roms, unsigned nTone);
	bool IsStarted() const { return m_pMcu != nullptr; }

	static const char* GetModelName(TModel Model);
	static const char* GetToneName(TModel Model, unsigned nTone);

	TModel GetModel() const { return m_Model; }
	unsigned GetTone() const { return m_nTone; }
	void SetTone(unsigned nTone);
	unsigned GetSourceRate() const;

	// MIDI (všechny kanály): noty, sustain, program change 0-7 = zvuk a CC efektů
	// (viz README_MKS20.md): 7 hlasitost, 11 expression, 74 jas, 76 / 93 chorus
	// rychlost / hloubka (93 = 0 vypne), 77 / 92 tremolo rychlost / hloubka
	// (92 = 0 vypne), 102 volba zvuku, 120 / 123 ticho
	void ShortMessage(uint8_t nStatus, uint8_t nData1, uint8_t nData2);
	void AllSoundOff();

	// Výchozí efekty z konfigurace: rychlost a hloubka 0-14 jako na panelu rdpiano
	void SetChorus(bool bOn, unsigned nRate, unsigned nDepth);
	void SetTremolo(bool bOn, unsigned nRate, unsigned nDepth);
	void SetBrightness(uint8_t nValue);
	bool GetChorusOn() const { return m_bChorus; }
	bool GetTremoloOn() const { return m_bTremolo; }

	// Prokládané stereo, float -1..1 (bez limiteru)
	void Render(float* pOut, size_t nFrames);

	// Počet znějících not (podle MIDI, ne podle hlasů firmwaru)
	unsigned GetHeldNotes() const;

private:
	float NextSourceSample(float& nRight);
	void UpdateFilters();
	void SendNoteOffs();

	unsigned m_nOutputRate;
	TModel m_Model;
	TRoms m_Roms;
	unsigned m_nTone;

	Mcu* m_pMcu;
	SpaceD* m_pChorus;

	// Efekty
	bool m_bChorus;
	unsigned m_nChorusRate, m_nChorusDepth;
	bool m_bTremolo;
	unsigned m_nTremoloRate, m_nTremoloDepth;
	float m_nTremoloPhase;
	float m_nVolume, m_nExpression;
	uint8_t m_nBrightness;

	// Převzorkování (Hermite, 4 vzorky historie na kanál)
	double m_nPosition;
	float m_HistoryL[4], m_HistoryR[4];

	// Biquad: dolní propust proti zrcadlení (0,45 × zdrojový kmitočet),
	// středový EQ (350 Hz, +8 dB jako rdpiano) a jas (dolní propust 1. řádu)
	struct TBiquad
	{
		float b0, b1, b2, a1, a2;
		float z1[2], z2[2];
		float Process(float x, unsigned nChannel);
	};
	TBiquad m_AntiImage, m_MidEQ;
	float m_nBrightCoef;
	float m_BrightState[2];

	// Držené noty (pro AllSoundOff a OLED)
	uint8_t m_NoteOn[128];
	bool m_bSustain;
};

// Sada ROM jednoho modelu: názvy souborů podle rdpiano, načtení přes funkci
// volajícího (FatFs na Pi a ve Windows, stdio v host testu)
class CMKS20RomSet
{
public:
	// Přečte celý soubor pName přesně o velikosti nSize (false = chybí nebo jiná velikost)
	typedef bool (*TReadFile)(const char* pName, uint8_t* pBuffer, size_t nSize, void* pContext);

	CMKS20RomSet();
	~CMKS20RomSet();

	bool Load(CMKS20Core::TModel Model, TReadFile pReadFile, void* pContext);
	const CMKS20Core::TRoms& GetRoms() const { return m_Roms; }
	// První chybějící soubor po neúspěšném Load()
	const char* GetMissing() const { return m_pMissing; }

	static constexpr unsigned FileCount = 8;
	// Soubor i modelu (nullptr = model ho nemá); i: 0 program, 1-3 vlny A (IC5-7), 4-6 vlny B, 7 IC18
	static const char* GetFileName(CMKS20Core::TModel Model, unsigned nIndex);
	static size_t GetFileSize(unsigned nIndex);

private:
	void Free();

	uint8_t* m_pData[FileCount];
	CMKS20Core::TRoms m_Roms;
	const char* m_pMissing;
};

#endif
