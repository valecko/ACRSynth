//
// awe32core.cpp
//
// ACRSynth: engine AWE32 – ovladač čipu EMU8000 a GM přehrávač, viz awe32core.h.
//
// Převody SoundFont 2 → registry EMU8000 vycházejí z popisu registrů
// v snd_emu8k.h a z toho, jak je čip 86Boxu (AWE32Emu) vykládá:
//   IP       výška: 0xE000 = vzorek 1:1 při 44,1 kHz, 4096 = oktáva
//   IFATN    útlum 0,375 dB na krok (dolní bajt), filtr (horní bajt):
//            101,81 Hz · 2^(n · 29,3843 / 1200)
//   ENVVOL/ENVVAL/LFOxVAL  zpoždění (0x8000 - n) · 32 vzorků, 0x8000 = bez
//   ATKHLDV/ATKHLD  náběh 11 878 ms / dělitel(n) (n = 0 = nikdy), držení
//            (0x7F - h) · 4096 vzorků
//   DCYSUSV  pokles/uvolnění 100 dB za 47 513 ms / dělitel(n), sustain po 0,75 dB
//   DCYSUS   sustain obálky modulace (0x7F - s) / 128 pod vrcholem
//   PEFE/FMMOD/FM2FRQ2  výška ±1 oktáva na 127 (9,45 centu na krok), filtr
//            6 oktáv (obálka) / 3 oktávy (LFO1) na 127
//   TREMFRQ  tremolo 0,09375 dB na krok, kmitočet LFO 0,01 + 0,042 · n Hz
//   PSST/CSL/CCCA  pan / chorus / Q (horní bajty) a adresy smyčky a startu;
//            adresy o 1 menší (interpolátor čte adresu + 1), jako v ovladačích.
// Pořadí zápisů při spuštění noty a uvolnění je podle ovladače Linuxu
// (sound/isa/sb/emu8000_callback.c): hlas se vypne (DCYSUSV 0x80), nastaví
// a nakonec zápis DCYSUSV zapne obálky.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/awe32/awe32core.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

extern "C"
{
#include "emu8k/emu8k_port.h"
#include "emu8k/snd_emu8k.h"
}

namespace
{
	// Porty čipu na kartě (EMU8000 na 0x620): DATA0, DATA1, DATA2, DATA3, PTR
	constexpr uint16_t PortData0 = 0x620;
	constexpr uint16_t PortData1 = 0xA20;
	constexpr uint16_t PortData2 = 0xA22;
	constexpr uint16_t PortData3 = 0xE20;
	constexpr uint16_t PortPointer = 0xE22;

	enum TPort : unsigned
	{
		Data0,
		Data1,
		Data2,
		Data3,
	};

	constexpr uint16_t Ports[] = {PortData0, PortData1, PortData2, PortData3};

	// Registry hlasu (registr, port) podle snd_emu8k.h
	struct TReg
	{
		unsigned nReg;
		TPort nPort;
	};
	constexpr TReg RegCPF{0, Data0}, RegPTRX{1, Data0}, RegCVCF{2, Data0}, RegVTFT{3, Data0}, RegZ2{4, Data0},
		RegZ1{5, Data0}, RegPSST{6, Data0}, RegCSL{7, Data0};
	constexpr TReg RegCCCA{0, Data1}, RegENVVOL{4, Data1}, RegDCYSUSV{5, Data1}, RegENVVAL{6, Data1}, RegDCYSUS{7, Data1};
	constexpr TReg RegATKHLDV{4, Data2}, RegLFO1VAL{5, Data2}, RegATKHLD{6, Data2}, RegLFO2VAL{7, Data2};
	constexpr TReg RegIP{0, Data3}, RegIFATN{1, Data3}, RegPEFE{2, Data3}, RegFMMOD{3, Data3}, RegTREMFRQ{4, Data3},
		RegFM2FRQ2{5, Data3};

	constexpr uint8_t DrumChannel = 9;
	constexpr uint16_t DrumBank = 128;

	// Výstup čipu (16 bitů) → float; součet hlasů je ve 32 bitech
	constexpr float OutputScale = 1.0f / 32768.0f;

	// Výchozí reverb a chorus ovladače AWE32 (Hall 2, Chorus 3)
	constexpr unsigned DefaultReverb = 4;
	constexpr unsigned DefaultChorus = 2;

	// Parametry reverbu (snd_emu8k.h: 28 registrů zapsaných v tomto pořadí, kód
	// 0xRPVV = registr R, port P (2 = DATA1, 6 = DATA2 ... po 2 B), hlas VV)
	constexpr uint16_t ReverbRegisters[28] = {
		0x2403, 0x2405, 0x361F, 0x2407, 0x2614, 0x2616, 0x240F, 0x2417, 0x241F, 0x2607, 0x260F, 0x2617, 0x261D, 0x261F,
		0x3401, 0x3403, 0x2409, 0x240B, 0x2411, 0x2413, 0x2419, 0x241B, 0x2601, 0x2603, 0x2609, 0x260B, 0x2611, 0x2613,
	};
	constexpr uint16_t ReverbParameters[8][28] = {
		{0xB488, 0xA450, 0x9550, 0x84B5, 0x383A, 0x3EB5, 0x72F4, 0x72A4, 0x7254, 0x7204, 0x7204, 0x7204, 0x4416, 0x4516,
		 0xA490, 0xA590, 0x842A, 0x852A, 0x842A, 0x852A, 0x8429, 0x8529, 0x8429, 0x8529, 0x8428, 0x8528, 0x8428, 0x8528},
		{0xB488, 0xA458, 0x9558, 0x84B5, 0x383A, 0x3EB5, 0x7284, 0x7254, 0x7224, 0x7224, 0x7254, 0x7284, 0x4448, 0x4548,
		 0xA440, 0xA540, 0x842A, 0x852A, 0x842A, 0x852A, 0x8429, 0x8529, 0x8429, 0x8529, 0x8428, 0x8528, 0x8428, 0x8528},
		{0xB488, 0xA460, 0x9560, 0x84B5, 0x383A, 0x3EB5, 0x7284, 0x7254, 0x7224, 0x7224, 0x7254, 0x7284, 0x4416, 0x4516,
		 0xA490, 0xA590, 0x842C, 0x852C, 0x842C, 0x852C, 0x842B, 0x852B, 0x842B, 0x852B, 0x842A, 0x852A, 0x842A, 0x852A},
		{0xB488, 0xA470, 0x9570, 0x84B5, 0x383A, 0x3EB5, 0x7284, 0x7254, 0x7224, 0x7224, 0x7254, 0x7284, 0x4448, 0x4548,
		 0xA440, 0xA540, 0x842B, 0x852B, 0x842B, 0x852B, 0x842A, 0x852A, 0x842A, 0x852A, 0x8429, 0x8529, 0x8429, 0x8529},
		{0xB488, 0xA470, 0x9570, 0x84B5, 0x383A, 0x3EB5, 0x7254, 0x7234, 0x7224, 0x7254, 0x7264, 0x7294, 0x44C3, 0x45C3,
		 0xA404, 0xA504, 0x842A, 0x852A, 0x842A, 0x852A, 0x8429, 0x8529, 0x8429, 0x8529, 0x8428, 0x8528, 0x8428, 0x8528},
		{0xB4FF, 0xA470, 0x9570, 0x84B5, 0x383A, 0x3EB5, 0x7234, 0x7234, 0x7234, 0x7234, 0x7234, 0x7234, 0x4448, 0x4548,
		 0xA440, 0xA540, 0x842A, 0x852A, 0x842A, 0x852A, 0x8429, 0x8529, 0x8429, 0x8529, 0x8428, 0x8528, 0x8428, 0x8528},
		{0xB4FF, 0xA470, 0x9500, 0x84B5, 0x333A, 0x39B5, 0x7204, 0x7204, 0x7204, 0x7204, 0x7204, 0x72F4, 0x4400, 0x4500,
		 0xA4FF, 0xA5FF, 0x8420, 0x8520, 0x8420, 0x8520, 0x8420, 0x8520, 0x8420, 0x8520, 0x8420, 0x8520, 0x8420, 0x8520},
		{0xB4FF, 0xA490, 0x9590, 0x8474, 0x333A, 0x39B5, 0x7204, 0x7204, 0x7204, 0x7204, 0x7204, 0x72F4, 0x4400, 0x4500,
		 0xA4FF, 0xA5FF, 0x8420, 0x8520, 0x8420, 0x8520, 0x8420, 0x8520, 0x8420, 0x8520, 0x8420, 0x8520, 0x8420, 0x8520},
	};

	// Parametry chorusu (snd_emu8k.h): zpětná vazba, zpoždění, hloubka LFO,
	// pravé zpoždění (32 b), kmitočet LFO (32 b)
	struct TChorus
	{
		uint16_t nFeedback, nDelay, nLfoDepth;
		uint32_t nDelayR, nLfoFreq;
	};
	constexpr TChorus ChorusParameters[8] = {
		{0xE600, 0x03F6, 0xBC2C, 0x00000000, 0x0000006D}, {0xE608, 0x031A, 0xBC6E, 0x00000000, 0x0000017C},
		{0xE610, 0x031A, 0xBC84, 0x00000000, 0x00000083}, {0xE620, 0x0269, 0xBC6E, 0x00000000, 0x0000017C},
		{0xE680, 0x04D3, 0xBCA6, 0x00000000, 0x0000005B}, {0xE6E0, 0x044E, 0xBC37, 0x00000000, 0x00000026},
		{0xE600, 0x0B06, 0xBC00, 0x0000E000, 0x00000083}, {0xE6C0, 0x0B06, 0xBC00, 0x0000E000, 0x00000083},
	};

	template <typename T> inline T Clamp(T nValue, T nMin, T nMax)
	{
		return nValue < nMin ? nMin : nValue > nMax ? nMax : nValue;
	}

	// Dělitel rychlosti náběhu, poklesu a uvolnění (emu8k_rate_divisor v snd_emu8k.c)
	inline unsigned RateDivisor(unsigned nRate)
	{
		if (nRate <= 16)
			return nRate;
		const unsigned nCode = nRate - 1;
		return ((nCode & 15) + 17) << ((nCode >> 4) - 1);
	}

	// Kód rychlosti 1..127 s dělitelem nejblíže cíli (logaritmicky)
	unsigned RateFromDivisor(double nDivisor)
	{
		unsigned nBest = 1;
		double nBestDiff = 1e30;
		for (unsigned nRate = 1; nRate < 128; ++nRate)
		{
			const double nDiff = std::fabs(std::log(RateDivisor(nRate) / nDivisor));
			if (nDiff < nBestDiff)
			{
				nBestDiff = nDiff;
				nBest = nRate;
			}
		}
		return nBest;
	}

	// Časové centy → sekundy (-12000 a méně = 0)
	inline double TimecentsToSeconds(int nTimecents)
	{
		return nTimecents <= -12000 ? 0.0 : std::pow(2.0, nTimecents / 1200.0);
	}

	// Zpoždění (ENVVOL, ENVVAL, LFOxVAL): 0x8000 - vzorky / 32
	uint16_t DelayRegister(int nTimecents)
	{
		const double nSamples = TimecentsToSeconds(nTimecents) * CAwe32Core::ChipSampleRate;
		const int nUnits = static_cast<int>(nSamples / 32.0 + 0.5);
		return static_cast<uint16_t>(nUnits <= 0 ? 0x8000 : 0x8000 - Clamp(nUnits, 1, 0x7FFF));
	}

	// Náběh: 11 878 ms / dělitel; nejkratší náběh čipu je ~6 ms
	unsigned AttackRate(int nTimecents)
	{
		const double nMs = TimecentsToSeconds(nTimecents) * 1000.0;
		return nMs <= 0.0 ? 127 : RateFromDivisor(11878.0 / nMs);
	}

	// Držení: (0x7F - h) · 4096 vzorků
	unsigned HoldValue(int nTimecents)
	{
		const double nSamples = TimecentsToSeconds(nTimecents) * CAwe32Core::ChipSampleRate;
		return 0x7F - Clamp(static_cast<int>(nSamples / 4096.0 + 0.5), 0, 0x7E);
	}

	// Pokles / uvolnění: 100 dB za 47 513 ms / dělitel
	unsigned DecayRate(int nTimecents)
	{
		const double nMs = TimecentsToSeconds(nTimecents) * 1000.0;
		return nMs <= 0.0 ? 127 : RateFromDivisor(47513.0 / nMs);
	}

	// Centy → kroky výšky obálky / LFO (127 = 1 oktáva)
	inline int PitchUnits(int nCents) { return Clamp(static_cast<int>(lround(nCents * 127.0 / 1200.0)), -128, 127); }

	inline uint16_t Pack(int nHigh, int nLow)
	{
		return static_cast<uint16_t>(((nHigh & 0xFF) << 8) | (nLow & 0xFF));
	}

	// Kmitočet LFO (absolutní centy) → 0,01 + 0,042 · n Hz
	unsigned LfoFrequency(int nCents)
	{
		const double nHz = 8.176 * std::pow(2.0, nCents / 1200.0);
		return static_cast<unsigned>(Clamp(static_cast<int>(lround((nHz - 0.01) / 0.042)), 0, 255));
	}

	// Útlum v cB pro hodnotu 0..127 (velocity, CC 7, CC 11): 40 · log10(v / 127) dB
	inline int ValueToCentibels(unsigned nValue)
	{
		if (nValue == 0)
			return 1440;
		return static_cast<int>(lround(-400.0 * std::log10(nValue / 127.0)));
	}

	// Stavy filtrů (Chamberlin, double) a reverbu doznívají do denormálních čísel,
	// která jsou velmi pomalá (Circle nechává FPCR.FZ vypnuté) – flush-to-zero
	// na vlákně / jádru renderu
	inline void EnableFlushToZero()
	{
#if defined(__aarch64__)
		uint64_t nFPCR;
		asm volatile("mrs %0, fpcr" : "=r"(nFPCR));
		if (!(nFPCR & (1u << 24)))
			asm volatile("msr fpcr, %0" : : "r"(nFPCR | (1u << 24)));
#elif defined(__SSE__) || defined(__x86_64__)
		const unsigned nCSR = _mm_getcsr();
		if ((nCSR & 0x8040) != 0x8040)
			_mm_setcsr(nCSR | 0x8040); // FTZ | DAZ
#endif
	}

	// Názvy programů General MIDI (pro OLED a menu presetů)
	const char* const GMProgramNames[CAwe32Core::ProgramCount] = {
		"Acoustic Grand", "Bright Acoustic", "Electric Grand", "Honky-tonk", "E.Piano 1", "E.Piano 2", "Harpsichord", "Clavi",
		"Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
		"Drawbar Organ", "Perc. Organ", "Rock Organ", "Church Organ", "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
		"Nylon Guitar", "Steel Guitar", "Jazz Guitar", "Clean Guitar", "Muted Guitar", "Overdrive Guitar", "Distortion Gtr", "Gtr Harmonics",
		"Acoustic Bass", "Finger Bass", "Pick Bass", "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
		"Violin", "Viola", "Cello", "Contrabass", "Tremolo Strings", "Pizzicato Str.", "Orchestral Harp", "Timpani",
		"String Ens. 1", "String Ens. 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
		"Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
		"Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon", "Clarinet",
		"Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
		"Square Lead", "Saw Lead", "Calliope Lead", "Chiff Lead", "Charang Lead", "Voice Lead", "Fifths Lead", "Bass + Lead",
		"New Age Pad", "Warm Pad", "Polysynth Pad", "Choir Pad", "Bowed Pad", "Metallic Pad", "Halo Pad", "Sweep Pad",
		"Rain", "Soundtrack", "Crystal", "Atmosphere", "Brightness", "Goblins", "Echoes", "Sci-fi",
		"Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shanai",
		"Tinkle Bell", "Agogo", "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
		"Gtr Fret Noise", "Breath Noise", "Seashore", "Bird Tweet", "Telephone Ring", "Helicopter", "Applause", "Gunshot",
	};
}

CAwe32Core::CAwe32Core(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : ChipSampleRate),
	  m_nStep(static_cast<double>(ChipSampleRate) / m_nSampleRate),
	  m_nPhase(1.0),
	  m_Prev{},
	  m_Next{},
	  m_pChip(nullptr),
	  m_nClock(0),
	  m_pRom(nullptr),
	  m_nRamKB(0),
	  m_pBank(nullptr),
	  m_nReverbType(DefaultReverb),
	  m_nChorusType(DefaultChorus),
	  m_ChipBuffer{},
	  m_nChipPos(ChipBlock),
	  m_nMasterVolume(1.0f),
	  m_nAgeCounter(0)
{
	memset(m_Voices, 0, sizeof(m_Voices));
	ResetChannels();
}

CAwe32Core::~CAwe32Core()
{
	if (m_pChip)
	{
		emu8k_close(m_pChip);
		free(m_pChip->empty);
		free(m_pChip);
	}
	delete[] m_pRom;
}

const char* CAwe32Core::GetProgramName(unsigned nProgram)
{
	return nProgram < ProgramCount ? GMProgramNames[nProgram] : "";
}

bool CAwe32Core::SetRom(const uint8_t* pRom, size_t nSize)
{
	// Výpis bez prvního slova AWE-DUMP (1 048 574 B) se čte od začátku jako
	// v emu8k_init; poslední slovo zůstane nulové
	if (nSize != RomSize && nSize != RomSize - 2)
		return false;

	uint16_t* pWords = new (std::nothrow) uint16_t[RomSize / 2];
	if (!pWords)
		return false;
	memset(pWords, 0, RomSize);
	memcpy(pWords, pRom, nSize);
	// Obraz AWE-DUMP posunutý o 2 B (podpis "1MGM" o slovo dál): zpět na začátek
	if (pWords[3] == 0x314D && pWords[4] == 0x474D)
	{
		memmove(pWords, pWords + 1, RomSize - 2);
		pWords[RomSize / 2 - 1] = 0;
	}

	delete[] m_pRom;
	m_pRom = pWords;
	return true;
}

const char* CAwe32Core::SetBank(const CSf2Bank* pBank)
{
	if (!pBank)
		return "no bank";
	if (pBank->UsesRom() && !m_pRom)
		return "bank needs AWE32.RAW";

	// RAM čipu: vzorky banky + rezerva, zaokrouhleno na bloky 128 kB
	size_t nRamBytes = 0;
	if (pBank->UsesRam())
		nRamBytes = (pBank->GetSampleWords() * 2 + 1024 + 0x1FFFF) & ~static_cast<size_t>(0x1FFFF);
	if (nRamBytes > MaxRamBytes)
		return "bank over 28 MB";

	AllSoundOff();
	if (m_pChip)
	{
		emu8k_close(m_pChip);
		free(m_pChip->empty);
		free(m_pChip);
		m_pChip = nullptr;
	}
	m_pBank = nullptr;
	m_nRamKB = 0;

	emu8k_t* pChip = static_cast<emu8k_t*>(calloc(1, sizeof(emu8k_t)));
	if (!pChip)
		return "out of memory";
	const int nRamKB = static_cast<int>(nRamBytes >> 10);
	emu8k_init(pChip, 0, nRamKB);
	if (!pChip->rom || !pChip->empty || (nRamKB && !pChip->ram))
	{
		emu8k_close(pChip);
		free(pChip->empty);
		free(pChip);
		return "out of memory";
	}
	pChip->clock = &m_nClock;

	if (m_pRom)
		memcpy(pChip->rom, m_pRom, RomSize);
	if (nRamKB)
		memcpy(pChip->ram, pBank->GetSampleData(), pBank->GetSampleWords() * 2);

	m_pChip = pChip;
	m_pBank = pBank;
	m_nRamKB = static_cast<unsigned>(nRamKB);
	InitChip();
	return nullptr;
}

void CAwe32Core::WriteReg16(unsigned nReg, unsigned nVoice, unsigned nPort, uint16_t nValue)
{
	emu8k_outw(PortPointer, static_cast<uint16_t>((nReg << 5) | nVoice), m_pChip);
	emu8k_outw(Ports[nPort], nValue, m_pChip);
}

void CAwe32Core::WriteReg32(unsigned nReg, unsigned nVoice, unsigned nPort, uint32_t nValue)
{
	// Dvojslovo: dolní slovo na port, horní na port + 2 (DATA1 → DATA2)
	emu8k_outw(PortPointer, static_cast<uint16_t>((nReg << 5) | nVoice), m_pChip);
	emu8k_outw(Ports[nPort], static_cast<uint16_t>(nValue & 0xFFFF), m_pChip);
	emu8k_outw(static_cast<uint16_t>(Ports[nPort] + 2), static_cast<uint16_t>(nValue >> 16), m_pChip);
}

void CAwe32Core::InitChip()
{
	m_nClock = 0;
	m_pChip->pos = 0;

	// Konfigurace (HWCF1-3, HWCF3 = 4: výstup zapnutý) jako ovladač
	WriteReg16(1, 29, Data1, 0x0059);
	WriteReg16(1, 30, Data1, 0x0020);
	WriteReg16(1, 31, Data1, 0x0004);

	// Hlasy: obálky vypnout, registry vynulovat (snd_emu8000_init_hw)
	for (unsigned nVoice = 0; nVoice < Voices; ++nVoice)
		WriteReg16(RegDCYSUSV.nReg, nVoice, RegDCYSUSV.nPort, 0x0080);
	for (unsigned nVoice = 0; nVoice < Voices; ++nVoice)
	{
		for (const TReg& Reg : {RegENVVOL, RegENVVAL, RegDCYSUS, RegATKHLDV, RegLFO1VAL, RegATKHLD, RegLFO2VAL, RegIP,
		                        RegIFATN, RegPEFE, RegFMMOD, RegTREMFRQ, RegFM2FRQ2})
			WriteReg16(Reg.nReg, nVoice, Reg.nPort, 0);
		for (const TReg& Reg : {RegPTRX, RegVTFT, RegPSST, RegCSL, RegCCCA, RegCPF, RegCVCF})
			WriteReg32(Reg.nReg, nVoice, Reg.nPort, 0);
	}

	SetReverbType(m_nReverbType);
	SetChorusType(m_nChorusType);

	memset(m_Voices, 0, sizeof(m_Voices));
	m_nChipPos = ChipBlock;
	m_nPhase = 1.0;
	m_Prev[0] = m_Prev[1] = m_Next[0] = m_Next[1] = 0.0f;
}

void CAwe32Core::SetReverbType(unsigned nType)
{
	m_nReverbType = nType & 7;
	if (!m_pChip)
		return;
	for (unsigned i = 0; i < 28; ++i)
	{
		const uint16_t nCode = ReverbRegisters[i];
		const unsigned nPort = ((nCode >> 8) & 0xF) == 4 ? Data1 : Data2;
		WriteReg16(nCode >> 12, nCode & 0xFF, nPort, ReverbParameters[m_nReverbType][i]);
	}
}

void CAwe32Core::SetChorusType(unsigned nType)
{
	m_nChorusType = nType & 7;
	if (!m_pChip)
		return;
	const TChorus& Chorus = ChorusParameters[m_nChorusType];
	WriteReg16(3, 9, Data1, Chorus.nFeedback);
	WriteReg16(3, 12, Data1, Chorus.nDelay);
	WriteReg16(3, 3, Data2, Chorus.nLfoDepth);
	WriteReg32(1, 9, Data1, Chorus.nDelayR);
	WriteReg32(1, 10, Data1, Chorus.nLfoFreq);
	WriteReg32(1, 13, Data1, 0x8000);
	WriteReg32(1, 14, Data1, 0x0000);
}

void CAwe32Core::ResetControllers(TChannel& Channel)
{
	Channel.nModulation = 0;
	Channel.nExpression = 127;
	Channel.bSustain = false;
	Channel.nPitchBend = 8192;
	Channel.nRPN = 0x3FFF;
}

void CAwe32Core::ResetChannels()
{
	for (TChannel& Channel : m_Channels)
	{
		Channel.nProgram = 0;
		Channel.nBank = 0;
		Channel.nVolume = 100;
		Channel.nPan = 64;
		Channel.nReverb = 40;
		Channel.nChorus = 0;
		Channel.nBendRange = 2;
		Channel.nFineTune = 0;
		Channel.nCoarseTune = 0;
		ResetControllers(Channel);
	}
	m_nMasterVolume = 1.0f;
}

void CAwe32Core::AllSoundOff()
{
	for (unsigned i = 0; i < Voices; ++i)
		if (m_Voices[i].bActive)
			StopVoice(i);
}

unsigned CAwe32Core::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (const TVoice& Voice : m_Voices)
		nCount += Voice.bActive;
	return nCount;
}

void CAwe32Core::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;
	const uint8_t nChannel = nStatus & 0x0F;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}

	switch (nStatus & 0xF0)
	{
		case 0x80: NoteOff(nChannel, nData1); break;
		case 0x90:
			if (nData2)
				NoteOn(nChannel, nData1, nData2);
			else
				NoteOff(nChannel, nData1);
			break;
		case 0xB0: ControlChange(nChannel, nData1, nData2); break;
		case 0xC0: m_Channels[nChannel].nProgram = nData1; break;
		case 0xE0:
			m_Channels[nChannel].nPitchBend = static_cast<uint16_t>(nData1 | (nData2 << 7));
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePitch(i);
			break;
		default: break;
	}
}

void CAwe32Core::SysEx(const uint8_t* pData, size_t nSize)
{
	// GM System On: F0 7E <dev> 09 01 F7
	if (nSize >= 6 && pData[1] == 0x7E && pData[3] == 0x09 && pData[4] == 0x01)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}
	// GS reset: F0 41 <dev> 42 12 40 00 7F 00 41 F7
	if (nSize >= 11 && pData[1] == 0x41 && pData[3] == 0x42 && pData[4] == 0x12 && pData[5] == 0x40 && pData[6] == 0x00 &&
	    pData[7] == 0x7F)
	{
		AllSoundOff();
		ResetChannels();
		return;
	}
	// Master volume: F0 7F <dev> 04 01 <lsb> <msb> F7
	if (nSize >= 8 && pData[1] == 0x7F && pData[3] == 0x04 && pData[4] == 0x01)
	{
		const unsigned nValue = (pData[5] & 0x7F) | ((pData[6] & 0x7F) << 7);
		m_nMasterVolume = nValue / 16383.0f;
	}
}

void CAwe32Core::ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue)
{
	TChannel& Channel = m_Channels[nChannel];
	switch (nController)
	{
		case 0: Channel.nBank = nValue; break;
		case 1:
			Channel.nModulation = nValue;
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdateVibrato(i);
			break;
		case 7:
		case 11:
			(nController == 7 ? Channel.nVolume : Channel.nExpression) = nValue;
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdateVolume(i);
			break;
		case 10:
			Channel.nPan = nValue;
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePan(i);
			break;
		// Efekty: úroveň platí pro nové noty (jako ovladač AWE32)
		case 91: Channel.nReverb = nValue; break;
		case 93: Channel.nChorus = nValue; break;

		case 64:
			Channel.bSustain = nValue >= 64;
			if (!Channel.bSustain)
				for (unsigned i = 0; i < Voices; ++i)
					if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel && m_Voices[i].bSustained)
					{
						m_Voices[i].bSustained = false;
						ReleaseVoice(i);
					}
			break;

		// RPN: 0 = rozsah pitch bendu, 1 = jemné ladění, 2 = hrubé ladění
		case 101: Channel.nRPN = static_cast<uint16_t>((Channel.nRPN & 0x7F) | (nValue << 7)); break;
		case 100: Channel.nRPN = static_cast<uint16_t>((Channel.nRPN & 0x3F80) | nValue); break;
		case 98:
		case 99: Channel.nRPN = 0x3FFF; break;
		case 6:
			if (Channel.nRPN == 0)
				Channel.nBendRange = nValue > 24 ? 24 : nValue;
			else if (Channel.nRPN == 1)
				Channel.nFineTune = (static_cast<int>(nValue) - 64) * 100 / 64;
			else if (Channel.nRPN == 2)
				Channel.nCoarseTune = static_cast<int>(nValue) - 64;
			else
				break;
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					UpdatePitch(i);
			break;

		case 120: // All sound off
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel)
					StopVoice(i);
			break;
		case 121: ResetControllers(Channel); break;
		case 123: // All notes off
			for (unsigned i = 0; i < Voices; ++i)
				if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel && (m_Voices[i].bKeyDown || m_Voices[i].bSustained))
				{
					m_Voices[i].bSustained = false;
					ReleaseVoice(i);
				}
			break;

		default: break;
	}
}

void CAwe32Core::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	if (!m_pBank || !m_pChip)
		return;

	const TChannel& Channel = m_Channels[nChannel];
	const TSf2Preset* pPreset = nullptr;
	if (nChannel == DrumChannel)
	{
		// Bicí: banka 128, program = sada (nenalezená → standardní sada 0)
		pPreset = m_pBank->FindPreset(DrumBank, Channel.nProgram);
		if (!pPreset)
			pPreset = m_pBank->FindPreset(DrumBank, 0);
	}
	else
	{
		// Banka z CC 0 (variace GS), jinak GM banka 0
		pPreset = m_pBank->FindPreset(Channel.nBank, Channel.nProgram);
		if (!pPreset)
			pPreset = m_pBank->FindPreset(0, Channel.nProgram);
	}
	if (!pPreset)
		return;

	++m_nAgeCounter;
	for (uint32_t i = 0; i < pPreset->nRegions; ++i)
	{
		const TSf2Region& Region = m_pBank->GetRegion(pPreset->nFirstRegion + i);
		if (nNote >= Region.nKeyLo && nNote <= Region.nKeyHi && nVelocity >= Region.nVelLo && nVelocity <= Region.nVelHi)
			StartRegion(nChannel, nNote, nVelocity, Region);
	}
}

void CAwe32Core::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	const bool bSustain = m_Channels[nChannel].bSustain;
	for (unsigned i = 0; i < Voices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (Voice.bActive && Voice.bKeyDown && Voice.nChannel == nChannel && Voice.nNote == nNote)
		{
			if (bSustain)
			{
				Voice.bKeyDown = false;
				Voice.bSustained = true;
			}
			else
				ReleaseVoice(i);
		}
	}
}

CAwe32Core::TVoice* CAwe32Core::AllocateVoice()
{
	for (TVoice& Voice : m_Voices)
		if (!Voice.bActive)
			return &Voice;

	// Krádež: nejtišší uvolněný hlas, jinak nejtišší, při shodě nejstarší
	TVoice* pBest = nullptr;
	unsigned nBestVolume = 0;
	bool bBestReleased = false;
	for (unsigned i = 0; i < Voices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		const bool bReleased = Voice.bReleased;
		const unsigned nVolume = m_pChip->voice[i].cvcf_curr_volume;
		bool bBetter = !pBest;
		if (!bBetter && bReleased != bBestReleased)
			bBetter = bReleased;
		else if (!bBetter)
			bBetter = nVolume < nBestVolume ||
			          (nVolume == nBestVolume && static_cast<int32_t>(Voice.nAge - pBest->nAge) < 0);
		if (bBetter)
		{
			pBest = &Voice;
			nBestVolume = nVolume;
			bBestReleased = bReleased;
		}
	}
	return pBest;
}

void CAwe32Core::StartRegion(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity, const TSf2Region& Region)
{
	const TSf2Sample& Sample = m_pBank->GetSample(Region.nSample);
	const int16_t* const pGen = Region.Gen;

	// Exkluzivní třída (hi-hat): ostatní hlasy třídy na kanálu ztišit
	const uint8_t nClass = static_cast<uint8_t>(pGen[GenExclusiveClass]);
	if (nClass)
		for (unsigned i = 0; i < Voices; ++i)
			if (m_Voices[i].bActive && m_Voices[i].nChannel == nChannel && m_Voices[i].nExclusiveClass == nClass)
				StopVoice(i);

	TVoice* const pVoice = AllocateVoice();
	const unsigned nVoice = static_cast<unsigned>(pVoice - m_Voices);

	// Vypnout hlas (obálky stop, nulová hlasitost a výška)
	WriteReg16(RegDCYSUSV.nReg, nVoice, RegDCYSUSV.nPort, 0x0080);
	WriteReg32(RegVTFT.nReg, nVoice, RegVTFT.nPort, 0x0000FFFF);
	WriteReg32(RegCVCF.nReg, nVoice, RegCVCF.nPort, 0x0000FFFF);
	WriteReg32(RegPTRX.nReg, nVoice, RegPTRX.nPort, 0);
	WriteReg32(RegCPF.nReg, nVoice, RegCPF.nPort, 0);

	// Adresy v čipu: ROM od 0, RAM od 0x200000 (slova)
	const uint32_t nBase = Sample.bRom ? 0 : EMU8K_RAM_MEM_START;
	const int32_t nStart = static_cast<int32_t>(Sample.nStart) + pGen[GenStartAddrsOffset] + 32768 * pGen[GenStartAddrsCoarseOffset];
	const int32_t nEnd = static_cast<int32_t>(Sample.nEnd) + pGen[GenEndAddrsOffset] + 32768 * pGen[GenEndAddrsCoarseOffset];
	int32_t nLoopStart = static_cast<int32_t>(Sample.nLoopStart) + pGen[GenStartloopAddrsOffset] +
	                     32768 * pGen[GenStartloopAddrsCoarseOffset];
	int32_t nLoopEnd = static_cast<int32_t>(Sample.nLoopEnd) + pGen[GenEndloopAddrsOffset] +
	                   32768 * pGen[GenEndloopAddrsCoarseOffset];
	const unsigned nModes = pGen[GenSampleModes] & 3;
	// Režim 3 (smyčka do uvolnění) hraje jako smyčka: čip neumí smyčku za běhu opustit
	const bool bLoop = (nModes == 1 || nModes == 3) && nLoopEnd > nLoopStart + 1;
	if (!bLoop)
	{
		// Bez smyčky: smyčka v nulách za koncem vzorku (SoundFont jich má 46)
		nLoopStart = nEnd;
		nLoopEnd = nEnd + 32;
	}

	// Výška: centy vůči přehrání 1:1 při 44,1 kHz
	const int nKey = pGen[GenKeynum] >= 0 ? pGen[GenKeynum] : nNote;
	const int nRoot = pGen[GenOverridingRootKey] >= 0 ? pGen[GenOverridingRootKey] : Sample.nOriginalPitch;
	double nCents = (nKey - nRoot) * pGen[GenScaleTuning] + pGen[GenCoarseTune] * 100 + pGen[GenFineTune] +
	                Sample.nPitchCorrection;
	if (Sample.nSampleRate)
		nCents += 1200.0 * log2(static_cast<double>(Sample.nSampleRate) / ChipSampleRate);

	// Útlum: oblast + velocity (40 · log), CC 7/11 přidá UpdateVolume
	const unsigned nVel = pGen[GenVelocity] >= 0 ? static_cast<unsigned>(pGen[GenVelocity]) : nVelocity;
	const int nAttenuation = Clamp<int>(pGen[GenInitialAttenuation], 0, 1440) + ValueToCentibels(nVel);

	// Filtr: absolutní centy → bajt (101,81 Hz · 2^(n · 29,3843 / 1200)), Q po 1,5 dB
	const int nFilter = Clamp(static_cast<int>(lround((pGen[GenInitialFilterFc] - 4366) / 29.3843)), 0, 255);
	const unsigned nQ = static_cast<unsigned>(Clamp(pGen[GenInitialFilterQ] / 15, 0, 15));

	// Obálka hlasitosti; časy držení a poklesu podle noty
	const int nVolHold = pGen[GenHoldVolEnv] + (60 - nKey) * pGen[GenKeynumToVolEnvHold];
	const int nVolDecay = pGen[GenDecayVolEnv] + (60 - nKey) * pGen[GenKeynumToVolEnvDecay];
	const unsigned nVolSustain = 0x7F - Clamp(static_cast<int>(lround(pGen[GenSustainVolEnv] / 7.5)), 0, 0x7F);
	const uint16_t nVolAtkHld = Pack(HoldValue(nVolHold), AttackRate(pGen[GenAttackVolEnv]));
	const uint16_t nVolDcySus = Pack(nVolSustain, DecayRate(nVolDecay)) & 0x7F7F;

	// Obálka modulace (výška, filtr)
	const int nModHold = pGen[GenHoldModEnv] + (60 - nKey) * pGen[GenKeynumToModEnvHold];
	const int nModDecay = pGen[GenDecayModEnv] + (60 - nKey) * pGen[GenKeynumToModEnvDecay];
	const unsigned nModSustain = 0x7F - Clamp(static_cast<int>(lround(pGen[GenSustainModEnv] * 128 / 1000.0)), 0, 0x7F);
	const uint16_t nModAtkHld = Pack(HoldValue(nModHold), AttackRate(pGen[GenAttackModEnv]));
	const uint16_t nModDcySus = Pack(nModSustain, DecayRate(nModDecay)) & 0x7F7F;

	TVoice& Voice = *pVoice;
	Voice.bActive = true;
	Voice.bKeyDown = true;
	Voice.bSustained = false;
	Voice.bReleased = false;
	Voice.bLoop = bLoop;
	Voice.nChannel = nChannel;
	Voice.nNote = nNote;
	Voice.nVelocity = nVelocity;
	Voice.nExclusiveClass = nClass;
	Voice.nAge = m_nAgeCounter;
	Voice.pRegion = &Region;
	Voice.nEnd = nBase + static_cast<uint32_t>(nEnd);
	Voice.nPitchCents = static_cast<int>(lround(nCents));
	Voice.nAttenuation = nAttenuation;
	Voice.nFilter = nFilter;
	Voice.nPanGen = pGen[GenPan];
	Voice.nVolRelease = static_cast<uint16_t>(0x8000 | DecayRate(pGen[GenReleaseVolEnv]));
	Voice.nModRelease = static_cast<uint16_t>(0x8000 | DecayRate(pGen[GenReleaseModEnv]));

	// Obálky, LFO a modulace (obálky zatím vypnuté)
	WriteReg16(RegENVVAL.nReg, nVoice, RegENVVAL.nPort, DelayRegister(pGen[GenDelayModEnv]));
	WriteReg16(RegATKHLD.nReg, nVoice, RegATKHLD.nPort, nModAtkHld);
	WriteReg16(RegDCYSUS.nReg, nVoice, RegDCYSUS.nPort, nModDcySus);
	WriteReg16(RegENVVOL.nReg, nVoice, RegENVVOL.nPort, DelayRegister(pGen[GenDelayVolEnv]));
	WriteReg16(RegATKHLDV.nReg, nVoice, RegATKHLDV.nPort, nVolAtkHld);
	UpdateVolume(nVoice);
	WriteReg16(RegPEFE.nReg, nVoice, RegPEFE.nPort,
	           Pack(PitchUnits(pGen[GenModEnvToPitch]),
	                Clamp(static_cast<int>(lround(pGen[GenModEnvToFilterFc] * 127.0 / 7200.0)), -128, 127)));
	WriteReg16(RegLFO1VAL.nReg, nVoice, RegLFO1VAL.nPort, DelayRegister(pGen[GenDelayModLFO]));
	WriteReg16(RegLFO2VAL.nReg, nVoice, RegLFO2VAL.nPort, DelayRegister(pGen[GenDelayVibLFO]));
	WriteReg16(RegFMMOD.nReg, nVoice, RegFMMOD.nPort,
	           Pack(PitchUnits(pGen[GenModLfoToPitch]),
	                Clamp(static_cast<int>(lround(pGen[GenModLfoToFilterFc] * 127.0 / 3600.0)), -128, 127)));
	WriteReg16(RegTREMFRQ.nReg, nVoice, RegTREMFRQ.nPort,
	           Pack(Clamp(static_cast<int>(lround(pGen[GenModLfoToVolume] / 0.9375)), -128, 127),
	                LfoFrequency(pGen[GenFreqModLFO])));
	UpdateVibrato(nVoice);
	UpdatePitch(nVoice);
	UpdatePan(nVoice); // PSST: pan a začátek smyčky

	const TChannel& Channel = m_Channels[nChannel];
	const unsigned nChorus = Clamp(pGen[GenChorusEffectsSend] * 255 / 1000 + Channel.nChorus * 2, 0, 255);
	const unsigned nReverb = Clamp(pGen[GenReverbEffectsSend] * 255 / 1000 + Channel.nReverb * 2, 0, 255);
	WriteReg32(RegCSL.nReg, nVoice, RegCSL.nPort, (nChorus << 24) | ((nBase + nLoopEnd - 1) & 0xFFFFFF));
	WriteReg32(RegCCCA.nReg, nVoice, RegCCCA.nPort, (nQ << 28) | ((nBase + nStart - 1) & 0xFFFFFF));
	WriteReg32(RegZ2.nReg, nVoice, RegZ2.nPort, 0);
	WriteReg32(RegZ1.nReg, nVoice, RegZ1.nPort, 0);

	// Smyčka pro PSST (UpdatePan ji čte z registru): zapsat znovu s pravou adresou
	m_pChip->voice[nVoice].psst = (m_pChip->voice[nVoice].psst & 0xFF000000) | ((nBase + nLoopStart - 1) & 0xFFFFFF);
	WriteReg32(RegPSST.nReg, nVoice, RegPSST.nPort, m_pChip->voice[nVoice].psst);

	// Spuštění: cílová výška a reverb, pak DCYSUSV zapne obálky
	const uint32_t nPitchTarget = m_pChip->voice[nVoice].ptrx_pit_target;
	WriteReg32(RegPTRX.nReg, nVoice, RegPTRX.nPort, (nPitchTarget << 16) | (nReverb << 8));
	WriteReg32(RegCPF.nReg, nVoice, RegCPF.nPort, nPitchTarget << 16);
	WriteReg16(RegDCYSUSV.nReg, nVoice, RegDCYSUSV.nPort, nVolDcySus);
}

void CAwe32Core::ReleaseVoice(unsigned nVoice)
{
	TVoice& Voice = m_Voices[nVoice];
	Voice.bKeyDown = false;
	Voice.bSustained = false;
	if (Voice.bReleased)
		return;
	Voice.bReleased = true;
	WriteReg16(RegDCYSUS.nReg, nVoice, RegDCYSUS.nPort, Voice.nModRelease);
	WriteReg16(RegDCYSUSV.nReg, nVoice, RegDCYSUSV.nPort, Voice.nVolRelease);
}

void CAwe32Core::StopVoice(unsigned nVoice)
{
	// Nejrychlejší uvolnění; hlas se uvolní, až čip ztiší
	TVoice& Voice = m_Voices[nVoice];
	Voice.bKeyDown = false;
	Voice.bSustained = false;
	Voice.bReleased = true;
	Voice.nExclusiveClass = 0;
	WriteReg16(RegDCYSUSV.nReg, nVoice, RegDCYSUSV.nPort, 0x807F);
}

void CAwe32Core::UpdatePitch(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TChannel& Channel = m_Channels[Voice.nChannel];
	const int nBend = (static_cast<int>(Channel.nPitchBend) - 8192) * Channel.nBendRange * 100 / 8192;
	const int nCents = Voice.nPitchCents + nBend + Channel.nFineTune + Channel.nCoarseTune * 100;
	const long nPitch = 0xE000 + lround(nCents * 4096.0 / 1200.0);
	const uint16_t nIP = static_cast<uint16_t>(Clamp<long>(nPitch, 0, 0xFFFF));
	WriteReg16(RegIP.nReg, nVoice, RegIP.nPort, nIP);
	// Cíl výšky pro PTRX/CPF při spuštění (lineárně, 0x4000 = 1:1)
	const double nRatio = std::pow(2.0, (static_cast<int>(nIP) - 0xE000) / 4096.0) * 0x4000;
	m_pChip->voice[nVoice].ptrx_pit_target = static_cast<uint16_t>(Clamp(nRatio, 0.0, 65535.0));
}

void CAwe32Core::UpdateVolume(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TChannel& Channel = m_Channels[Voice.nChannel];
	const int nCentibels = Voice.nAttenuation + ValueToCentibels(Channel.nVolume) + ValueToCentibels(Channel.nExpression);
	// 0,375 dB = 3,75 cB na krok
	const unsigned nAtten = static_cast<unsigned>(Clamp(static_cast<int>(lround(nCentibels / 3.75)), 0, 255));
	WriteReg16(RegIFATN.nReg, nVoice, RegIFATN.nPort, Pack(Voice.nFilter, nAtten));
}

void CAwe32Core::UpdatePan(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TChannel& Channel = m_Channels[Voice.nChannel];
	// -500 (vlevo) .. +500 (vpravo); čip: bajt = hlasitost vlevo, 255 - bajt vpravo
	const int nPan = Clamp(Voice.nPanGen + (static_cast<int>(Channel.nPan) - 64) * 500 / 64, -500, 500);
	const uint32_t nByte = static_cast<uint32_t>(Clamp(static_cast<int>(lround((500 - nPan) * 255 / 1000.0)), 0, 255));
	const uint32_t nPsst = (nByte << 24) | (m_pChip->voice[nVoice].psst & 0xFFFFFF);
	WriteReg32(RegPSST.nReg, nVoice, RegPSST.nPort, nPsst);
}

void CAwe32Core::UpdateVibrato(unsigned nVoice)
{
	const TVoice& Voice = m_Voices[nVoice];
	const TChannel& Channel = m_Channels[Voice.nChannel];
	// LFO2 = vibrato oblasti + kolečko modulace (výchozí modulátor SF2: 50 centů)
	const int nCents = Voice.pRegion->Gen[GenVibLfoToPitch] + Channel.nModulation * 50 / 127;
	WriteReg16(RegFM2FRQ2.nReg, nVoice, RegFM2FRQ2.nPort,
	           Pack(PitchUnits(nCents), LfoFrequency(Voice.pRegion->Gen[GenFreqVibLFO])));
}

void CAwe32Core::UpdateVoices()
{
	// Uvolněné hlasy, které čip ztišil, jsou volné; vzorek bez smyčky skončí na konci
	for (unsigned i = 0; i < Voices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (!Voice.bActive)
			continue;
		const emu8k_voice_t& Chip = m_pChip->voice[i];
		if (!Voice.bLoop && Chip.addr.int_address + 1 >= Voice.nEnd)
		{
			if (!Voice.bReleased)
				StopVoice(i);
			if (Chip.cvcf_curr_volume == 0 || Chip.addr.int_address >= Voice.nEnd + 16)
				Voice.bActive = false;
		}
		if (Voice.bReleased && Chip.cvcf_curr_volume == 0 && Chip.vtft_vol_target == 0)
			Voice.bActive = false;
	}
}

void CAwe32Core::RenderChipBlock()
{
	// Blok čipu od pozice 0 (bez mazání celého bufferu jako emu8k_reset_buffer)
	m_pChip->pos = 0;
	memset(m_pChip->buffer, 0, sizeof(int32_t) * 2 * ChipBlock);
	memset(m_pChip->chorus_in_buffer, 0, sizeof(int32_t) * ChipBlock);
	memset(m_pChip->reverb_in_buffer, 0, sizeof(int32_t) * ChipBlock);
	m_nClock = ChipBlock;
	emu8k_update(m_pChip);
	m_nClock = 0;
	m_pChip->pos = 0;

	const float nScale = OutputScale * m_nMasterVolume;
	for (unsigned i = 0; i < ChipBlock * 2; ++i)
		m_ChipBuffer[i] = static_cast<float>(m_pChip->buffer[i]) * nScale;
	m_nChipPos = 0;

	UpdateVoices();
}

void CAwe32Core::Render(float* pOutBuffer, size_t nFrames)
{
	if (!m_pChip)
	{
		memset(pOutBuffer, 0, sizeof(float) * 2 * nFrames);
		return;
	}

	EnableFlushToZero();

	for (size_t i = 0; i < nFrames; ++i)
	{
		while (m_nPhase >= 1.0)
		{
			if (m_nChipPos >= ChipBlock)
				RenderChipBlock();
			m_Prev[0] = m_Next[0];
			m_Prev[1] = m_Next[1];
			m_Next[0] = m_ChipBuffer[m_nChipPos * 2];
			m_Next[1] = m_ChipBuffer[m_nChipPos * 2 + 1];
			++m_nChipPos;
			m_nPhase -= 1.0;
		}
		const float nFrac = static_cast<float>(m_nPhase);
		pOutBuffer[i * 2] = m_Prev[0] + (m_Next[0] - m_Prev[0]) * nFrac;
		pOutBuffer[i * 2 + 1] = m_Prev[1] + (m_Next[1] - m_Prev[1]) * nFrac;
		m_nPhase += m_nStep;
	}
}
