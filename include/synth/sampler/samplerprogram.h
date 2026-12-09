//
// samplerprogram.h
//
// ACRSynth: engine Sampler – obecný model načteného programu (Akai S1000/S3000,
// E-mu EIII / EIV). Parsery obrazů převádějí parametry přístroje na fyzikální
// jednotky (sekundy, Hz, dB, půltóny), přehrávač (CSamplerCore) už formát nezná.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _samplerprogram_h
#define _samplerprogram_h

#include <cstddef>
#include <cstdint>
#include <vector>

// Jeden kanál vzorku (stereo vzorky se rozdělí na dva mono vzorky a dvě zóny)
struct TSamplerSample
{
	int16_t* pData = nullptr;  // vlastní ho TSamplerProgram
	uint32_t nFrames = 0;
	uint32_t nRate = 44100;     // Hz
	uint32_t nLoopStart = 0;    // první vzorek smyčky
	uint32_t nLoopEnd = 0;      // za posledním vzorkem smyčky (exkluzivně)
	uint32_t nLoopFraction = 0; // zlomek délky smyčky (1/2^32 vzorku, Akai FINE)
	bool bLoop = false;         // vzorek má platnou smyčku
};

// Obálka: úseky se stejnou "rychlostí" (čas na celý rozsah 0 -> 1)
// Úseky 0 .. nHoldStage-1 běží po stisku, pak drží úroveň posledního z nich
// (sustain), po uvolnění běží úseky nHoldStage .. nStages-1.
struct TSamplerEnvelope
{
	static constexpr unsigned MaxStages = 6;
	unsigned nStages = 0;
	unsigned nHoldStage = 0;
	float Level[MaxStages] = {};   // cílová úroveň 0..1
	float Time[MaxStages] = {};    // s na celý rozsah (doba úseku = |rozdíl| * Time)
	// Úroveň v logaritmické oblasti (Akai: index tabulky hlasitosti, lineární v dB):
	// zisk = 10^((L - 1) * nRangeDB / 20), L = 0 je ticho. Jinak lineární zisk.
	bool bLogDomain = false;
	float nRangeDB = 60.5f;
	// Time[] = doba úseku v s (E-mu: úsek vede z výchozí úrovně do cílové za tuto
	// dobu, stejná úroveň = výdrž); jinak čas na celý rozsah (Akai)
	bool bDuration = false;
	// Citlivost časů: násobek času = 2^(nVelToAttack * (vel - 64) / 63) pro úsek 0,
	// 2^(nKeyToDecay * (note - 60) / 12) pro ostatní úseky,
	// 2^(nVelToRelease * (vel - 64) / 63) pro úseky po uvolnění
	float nVelToAttack = 0.0f;
	float nVelToRelease = 0.0f;
	float nKeyToDecay = 0.0f;
};

enum class TSamplerFilter : uint8_t
{
	None,
	OnePole3, // Akai S1000: tři jednopólové dolní propusti za sebou (18 dB/okt.)
	Svf2,     // Akai S3000 (L7A1045): Chamberlinův stavový filtr, dolní propust 12 dB/okt.
	Lp4,      // E-mu: dolní propust 24 dB/okt. (dvě SVF), náhrada Z-plane
	Hp2,      // E-mu: horní propust 12 dB/okt.
	Bp2,      // E-mu: pásmová propust
};

enum class TSamplerLoopMode : uint8_t
{
	None,     // hraje do konce vzorku nebo do konce obálky
	Sustain,  // smyčka, dokud je klávesa držena (Akai LOOP UNTIL REL), pak do konce
	Forever,  // smyčka i v uvolnění (Akai LOOP IN REL, E-mu)
	OneShot,  // celý vzorek bez ohledu na note off (Akai PLAY TO END)
};

enum class TSamplerLfoShape : uint8_t
{
	Triangle,
	Sine,
	SawUp,
	SawDown,
	Square,
	Random,
};

struct TSamplerLfo
{
	TSamplerLfoShape Shape = TSamplerLfoShape::Triangle;
	float nRate = 5.0f;       // Hz
	float nDelay = 0.0f;      // s (náběh hloubky od stisku)
	float nDepth = 0.0f;      // pevná hloubka 0..1
	float nWheelDepth = 0.0f; // hloubka přidaná mod wheel (CC 1) 0..1
	bool bKeySync = false;    // fáze od stisku (jinak společná pro všechny hlasy)
};

// Parametry hlasu sdílené zónami jedné keygroupy (Akai) / jednoho hlasu (E-mu)
struct TSamplerVoiceParams
{
	TSamplerEnvelope AmpEnv;
	TSamplerEnvelope ModEnv; // Akai ENV2, E-mu filtrová obálka
	TSamplerEnvelope AuxEnv; // E-mu pomocná obálka -> výška (bez úseků = výšku řídí ModEnv)

	TSamplerFilter Filter = TSamplerFilter::None;
	float nCutoff = 20000.0f;  // Hz
	float nResonance = 0.0f;   // 0..1 (1 = na hranici samooscilace)
	float nFilterEnv = 0.0f;   // okt. při plné ModEnv
	float nFilterVel = 0.0f;   // okt. při rychlosti 127 (lineárně od 0)
	float nFilterKey = 0.0f;   // okt. na okt. od noty 60
	float nPitchEnv = 0.0f;    // půltóny při plné AuxEnv (nebo ModEnv, když AuxEnv nemá úseky)

	// Hlasitost: dB pro rychlost 0 proti 127 (lineárně mezi), dB na okt. od noty 60
	float nVelToGain = 0.0f;
	float nKeyToGain = 0.0f;

	// Modulace z LFO 1/2 při plné hloubce LFO
	float nLfoPitch[2] = {};  // půltóny
	float nLfoFilter[2] = {}; // okt.
	float nLfoGain[2] = {};   // dB
	float nLfoPan[2] = {};    // -1..1
};

struct TSamplerZone
{
	uint8_t nLowKey = 0, nHighKey = 127;
	uint8_t nLowVel = 0, nHighVel = 127;
	uint16_t nSample = 0;   // index do TSamplerProgram::Samples
	uint16_t nParams = 0;   // index do TSamplerProgram::Params
	float nRootKey = 60.0f; // nota, na které vzorek hraje původní výšku
	float nTune = 0.0f;     // půltóny (i zlomek)
	bool bKeyTrack = true;  // false = pevná výška
	float nGain = 0.0f;     // dB
	float nPan = 0.0f;      // -1 (vlevo) .. +1
	float nFilterOffset = 0.0f; // okt. k nCutoff
	TSamplerLoopMode LoopMode = TSamplerLoopMode::None;
	uint8_t nExclusive = 0;  // E-mu: skupina (0 = žádná), nový hlas ukončí starý
};

struct TSamplerProgram
{
	char Name[24] = {};
	std::vector<TSamplerSample> Samples;
	std::vector<TSamplerVoiceParams> Params;
	std::vector<TSamplerZone> Zones;
	TSamplerLfo Lfo[2];
	unsigned nPolyphony = 32;
	float nBendRange = 2.0f;  // půltóny
	float nGain = 0.0f;       // dB
	float nPan = 0.0f;        // -1..1
	int nTranspose = 0;       // půltóny (Akai OCTAVE, transpozice E-mu)
	size_t nMemoryBytes = 0;  // součet dat vzorků

	TSamplerProgram() = default;
	TSamplerProgram(const TSamplerProgram&) = delete;
	TSamplerProgram& operator=(const TSamplerProgram&) = delete;
	~TSamplerProgram()
	{
		for (TSamplerSample& Sample : Samples)
			delete[] Sample.pData;
	}
};

#endif
