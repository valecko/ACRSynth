//
// tx81zvoice.cpp
//
// ACRSynth: engine TX81Z – převod hlasů a bank SysEx Yamaha (TX81Z / DX11 / DX21 /
// DX27 / DX100, FB-01) na hodnoty registrů OPZ / OPP (popis v tx81zvoice.h) a
// vestavěné hlasy.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/tx81z/tx81zvoice.h"

#include <string.h>

namespace
{
	// Hrubá frekvence TX81Z (CRS 0-63, poměr 0,50 … 25,95) → MUL a DT2 čipu.
	// Poměr = MUL (0 = 0,5) × {1; 1,41; 1,57; 1,73}; přiřazení k tabulce poměrů
	// z manuálu (Edisyn FREQUENCY_RATIOS) nejbližší hodnotou, chyba ≤ 0,06.
	const uint8_t CoarseToMulDT2[64][2] = {
		{0, 0},  {0, 1},  {0, 2},  {0, 3},  {1, 0},  {1, 1},  {1, 2},  {1, 3},  {2, 0},  {2, 1},  {3, 0},
		{2, 2},  {2, 3},  {4, 0},  {3, 1},  {3, 2},  {5, 0},  {3, 3},  {4, 1},  {6, 0},  {4, 2},  {4, 3},
		{7, 0},  {5, 1},  {5, 2},  {8, 0},  {6, 1},  {5, 3},  {9, 0},  {6, 2},  {7, 1},  {10, 0}, {6, 3},
		{7, 2},  {11, 0}, {8, 1},  {12, 0}, {7, 3},  {8, 2},  {9, 1},  {13, 0}, {8, 3},  {14, 0}, {10, 1},
		{9, 2},  {15, 0}, {9, 3},  {11, 1}, {10, 2}, {12, 1}, {11, 2}, {10, 3}, {13, 1}, {12, 2}, {11, 3},
		{14, 1}, {13, 2}, {12, 3}, {15, 1}, {14, 2}, {13, 3}, {15, 2}, {14, 3}, {15, 3}};

	// Výstupní úroveň 0-99 → útlum TL 0-127 (stupnice DX7: pod 20 strmější,
	// nad 20 krok 0,75 dB = 1 TL)
	uint8_t OutputLevelToTL(uint8_t nLevel)
	{
		static const uint8_t Low[20] = {0, 5, 9, 13, 17, 20, 23, 25, 27, 29, 31, 33, 35, 37, 39, 41, 42, 43, 45, 46};
		if (nLevel > 99)
			nLevel = 99;
		const int nScaled = nLevel < 20 ? Low[nLevel] : nLevel + 28;
		return static_cast<uint8_t>(127 - nScaled);
	}

	// Detune TX81Z 0-6 (3 = střed) → DT1 čipu (1-3 kladné, 5-7 záporné)
	uint8_t DetuneToDT1(uint8_t nDetune)
	{
		const int n = static_cast<int>(nDetune > 6 ? 6 : nDetune) - 3;
		return static_cast<uint8_t>(n >= 0 ? n : 4 - n);
	}

	inline uint8_t Scale99(uint8_t n) { return static_cast<uint8_t>((n > 99 ? 99 : n) * 127 / 99); }

	// LFO speed 0-99 → registr LFO čipu 0-255 (registr je zhruba exponenciální)
	inline uint8_t LFOSpeedToReg(uint8_t n) { return static_cast<uint8_t>((n > 99 ? 99 : n) * 255 / 99); }

	void CopyName(char* pDest, const uint8_t* pSrc, size_t nLength)
	{
		for (size_t i = 0; i < nLength; ++i)
		{
			const uint8_t c = pSrc[i] & 0x7F;
			pDest[i] = (c >= 0x20 && c < 0x7F) ? static_cast<char>(c) : ' ';
		}
		pDest[nLength] = '\0';
		// mezery na konci pryč
		for (size_t i = nLength; i > 0 && pDest[i - 1] == ' '; --i)
			pDest[i - 1] = '\0';
	}

	uint8_t Checksum(const uint8_t* pData, size_t nSize)
	{
		unsigned nSum = 0;
		for (size_t i = 0; i < nSize; ++i)
			nSum += pData[i];
		return static_cast<uint8_t>((0x100 - (nSum & 0xFF)) & 0x7F);
	}

	// Pořadí bloků operátorů ve VMEM / VCED / ACED: OP4, OP2, OP3, OP1 = sloty 0-3
	const unsigned SlotOfTXOp[4] = {3, 1, 2, 0}; // TX OP1..OP4 → blok (slot)

	// Vestavěné hlasy (vlastní, ne tovární banky Yamaha). Pořadí operátorů OP1-OP4:
	// AR D1R D2R RR D1L LS RS KVS AME OL CRS DET FIX FIXRG FINE WAVE SHIFT
	const TX81ZBank::TTXParams Builtin[] = {
		{"E.Piano", 4, 3, 35, 0, 0, 0, 0, 2, 3, 0, 24, 2, 0, 40, 0, 0,
		 {{31, 9, 4, 7, 12, 20, 1, 2, 0, 99, 4, 3, 0, 0, 0, 0, 0},
		  {31, 14, 6, 8, 0, 30, 2, 5, 0, 62, 42, 3, 0, 0, 0, 0, 0},
		  {31, 8, 3, 7, 11, 20, 1, 2, 0, 94, 4, 4, 0, 0, 0, 0, 0},
		  {31, 11, 5, 7, 3, 20, 1, 5, 0, 74, 4, 2, 0, 0, 0, 0, 0}}},
		{"Wave Bass", 4, 5, 30, 0, 0, 0, 0, 2, 0, 0, 24, 2, 0, 0, 0, 0,
		 {{31, 10, 6, 9, 10, 0, 1, 3, 0, 99, 0, 3, 0, 0, 0, 0, 0},
		  {31, 14, 8, 9, 4, 0, 1, 4, 0, 78, 0, 3, 0, 0, 0, 6, 0},
		  {31, 8, 4, 9, 12, 0, 1, 2, 0, 90, 4, 3, 0, 0, 0, 1, 0},
		  {31, 16, 10, 9, 2, 0, 1, 5, 0, 72, 4, 3, 0, 0, 0, 0, 0}}},
		{"Brass", 3, 6, 30, 10, 0, 0, 0, 2, 3, 0, 24, 2, 0, 60, 0, 0,
		 {{18, 6, 2, 7, 13, 10, 1, 2, 0, 99, 4, 3, 0, 0, 0, 0, 0},
		  {16, 8, 2, 7, 10, 10, 1, 4, 0, 80, 4, 4, 0, 0, 0, 0, 0},
		  {15, 9, 2, 7, 9, 10, 1, 3, 0, 72, 4, 2, 0, 0, 0, 0, 0},
		  {16, 10, 3, 7, 8, 10, 1, 3, 0, 68, 4, 3, 0, 0, 0, 0, 0}}},
		{"Strings", 4, 2, 28, 20, 8, 0, 0, 2, 2, 0, 24, 2, 0, 50, 0, 0,
		 {{13, 5, 2, 6, 14, 0, 0, 1, 0, 96, 4, 2, 0, 0, 0, 0, 0},
		  {12, 4, 0, 6, 13, 0, 0, 2, 0, 70, 4, 3, 0, 0, 0, 4, 0},
		  {13, 5, 2, 6, 14, 0, 0, 1, 0, 96, 4, 4, 0, 0, 0, 0, 0},
		  {12, 4, 0, 6, 13, 0, 0, 2, 0, 68, 8, 3, 0, 0, 0, 4, 0}}},
		{"Organ", 7, 0, 40, 0, 0, 0, 0, 2, 2, 0, 24, 2, 0, 50, 0, 0,
		 {{31, 0, 0, 9, 15, 0, 0, 0, 0, 95, 4, 3, 0, 0, 0, 0, 0},
		  {31, 0, 0, 9, 15, 0, 0, 0, 0, 88, 8, 3, 0, 0, 0, 0, 0},
		  {31, 0, 0, 9, 15, 0, 0, 0, 0, 90, 0, 3, 0, 0, 0, 0, 0},
		  {31, 0, 0, 9, 15, 0, 0, 0, 0, 80, 10, 3, 0, 0, 0, 0, 0}}},
		{"Bell", 4, 2, 30, 0, 0, 0, 0, 2, 0, 0, 24, 2, 0, 0, 0, 3,
		 {{31, 5, 3, 5, 0, 10, 1, 2, 0, 99, 4, 3, 0, 0, 0, 0, 0},
		  {31, 6, 3, 5, 0, 10, 1, 4, 0, 76, 12, 3, 0, 0, 0, 0, 0},
		  {31, 4, 2, 5, 0, 10, 1, 2, 0, 88, 13, 4, 0, 0, 0, 0, 0},
		  {31, 6, 3, 5, 0, 10, 1, 4, 0, 72, 16, 3, 0, 0, 0, 0, 0}}},
		{"Clav", 2, 6, 30, 0, 0, 0, 0, 2, 0, 0, 24, 2, 0, 0, 0, 0,
		 {{31, 12, 6, 9, 9, 20, 2, 3, 0, 99, 4, 3, 0, 0, 0, 2, 0},
		  {31, 14, 8, 9, 6, 20, 2, 5, 0, 76, 10, 3, 0, 0, 0, 0, 0},
		  {31, 13, 7, 9, 5, 20, 2, 4, 0, 70, 4, 3, 0, 0, 0, 0, 0},
		  {31, 15, 9, 9, 4, 20, 2, 5, 0, 66, 4, 3, 0, 0, 0, 0, 0}}},
		{"Marimba", 4, 0, 30, 0, 0, 0, 0, 2, 0, 0, 24, 2, 0, 0, 0, 2,
		 {{31, 11, 7, 7, 0, 10, 2, 3, 0, 99, 4, 3, 0, 0, 0, 0, 0},
		  {31, 18, 12, 8, 0, 10, 2, 5, 0, 70, 12, 3, 0, 0, 0, 0, 0},
		  {31, 10, 6, 7, 0, 10, 2, 3, 0, 86, 13, 3, 0, 0, 0, 0, 0},
		  {31, 18, 12, 8, 0, 10, 2, 5, 0, 64, 4, 3, 0, 0, 0, 0, 0}}},
		{"Sync Lead", 0, 7, 32, 15, 6, 0, 0, 2, 3, 0, 24, 2, 1, 50, 0, 0,
		 {{31, 4, 0, 8, 14, 0, 1, 1, 0, 99, 4, 3, 0, 0, 0, 1, 0},
		  {31, 6, 0, 8, 12, 0, 1, 2, 0, 78, 4, 4, 0, 0, 0, 0, 0},
		  {31, 6, 0, 8, 12, 0, 1, 2, 0, 74, 8, 3, 0, 0, 0, 0, 0},
		  {31, 6, 0, 8, 12, 0, 1, 2, 0, 70, 4, 3, 0, 0, 0, 0, 0}}},
		// OP1 s pevnou frekvencí ~55 Hz (16·3 + 7), OP3 šumivá vlna, jen OPZ
		{"Fix Tom", 4, 4, 30, 0, 0, 0, 0, 2, 0, 0, 24, 2, 0, 0, 0, 0,
		 {{31, 13, 9, 12, 0, 0, 0, 3, 0, 99, 12, 3, 1, 0, 7, 0, 0},
		  {31, 18, 14, 12, 0, 0, 0, 4, 0, 74, 4, 3, 1, 1, 0, 0, 0},
		  {31, 16, 12, 12, 0, 0, 0, 3, 0, 70, 30, 3, 0, 0, 0, 7, 0},
		  {31, 20, 15, 12, 0, 0, 0, 4, 0, 80, 22, 3, 0, 0, 0, 4, 0}}},
	};
	constexpr size_t BuiltinCount = sizeof(Builtin) / sizeof(Builtin[0]);
	constexpr size_t BuiltinOPPCount = BuiltinCount - 1; // bez „Fix Tom“ (OPP nemá pevnou frekvenci)

	// VCED (93 B): operátor 13 B v pořadí OP4, OP2, OP3, OP1, pak společné parametry
	void VCEDToVMEM(const uint8_t* v, uint8_t* m)
	{
		memset(m, 0, TX81ZBank::VMEMVoiceSize);
		for (unsigned k = 0; k < 4; ++k)
		{
			const uint8_t* o = v + 13 * k;
			uint8_t* p = m + 10 * k;
			p[0] = o[0];                                                      // AR
			p[1] = o[1];                                                      // D1R
			p[2] = o[2];                                                      // D2R
			p[3] = o[3];                                                      // RR
			p[4] = o[4];                                                      // D1L
			p[5] = o[5];                                                      // LS
			p[6] = static_cast<uint8_t>((o[8] & 1) << 6 | (o[7] & 7) << 3 | (o[9] & 7)); // AME, EBS, KVS
			p[7] = o[10];                                                     // OL
			p[8] = o[11];                                                     // CRS
			p[9] = static_cast<uint8_t>((o[6] & 3) << 3 | (o[12] & 7));       // RS, DET
		}
		m[40] = static_cast<uint8_t>((v[58] & 1) << 6 | (v[53] & 7) << 3 | (v[52] & 7));
		m[41] = v[54];
		m[42] = v[55];
		m[43] = v[56];
		m[44] = v[57];
		m[45] = static_cast<uint8_t>((v[60] & 7) << 4 | (v[61] & 3) << 2 | (v[59] & 3));
		m[46] = v[62];
		m[47] = v[64];
		m[48] = static_cast<uint8_t>((v[63] & 1) << 3);
		m[49] = v[66];
		m[50] = v[67];
		m[51] = v[71];
		m[52] = v[72];
		memcpy(m + 57, v + 77, 10);
	}
}

uint8_t TX81ZBank::CarrierMask(uint8_t nAlgorithm)
{
	// bity: 0 = M1 (OP4), 1 = M2 (OP2), 2 = C1 (OP3), 3 = C2 (OP1)
	static const uint8_t Mask[8] = {0x8, 0x8, 0x8, 0x8, 0xC, 0xE, 0xE, 0xF};
	return Mask[nAlgorithm & 7];
}

void TX81ZBank::ParseVMEMVoice(const uint8_t* m, TTX81ZVoice& Voice)
{
	memset(&Voice, 0, sizeof(Voice));
	for (unsigned k = 0; k < 4; ++k)
	{
		const uint8_t* p = m + 10 * k;
		const uint8_t* x = m + 73 + 2 * k;
		TTX81ZOperator& Op = Voice.Op[k];
		Op.nAR = p[0] & 31;
		Op.nD1R = p[1] & 31;
		Op.nD2R = p[2] & 31;
		Op.nRR = p[3] & 15;
		Op.nSL = static_cast<uint8_t>(15 - (p[4] & 15));
		Op.nLevelScale = p[5] > 99 ? 99 : p[5];
		Op.nVelSens = p[6] & 7;
		Op.nAME = (p[6] >> 6) & 1;
		Op.nTL = OutputLevelToTL(p[7] & 127);
		const uint8_t nCoarse = p[8] & 63;
		Op.nMul = CoarseToMulDT2[nCoarse][0];
		Op.nDT2 = CoarseToMulDT2[nCoarse][1];
		Op.nFixFreq = static_cast<uint8_t>(nCoarse >> 2);
		Op.nDT1 = DetuneToDT1(p[9] & 7);
		Op.nKSR = (p[9] >> 3) & 3;
		// ACED (TX81Z); u DX21/27/100 nuly = sinus, bez pevné frekvence
		Op.nFix = (x[0] >> 3) & 1;
		Op.nFixRange = x[0] & 7;
		Op.nEGShift = (x[0] >> 4) & 3;
		Op.nFine = x[1] & 15;
		Op.nWave = (x[1] >> 4) & 7;
	}
	Voice.nAlgorithm = m[40] & 7;
	Voice.nFeedback = (m[40] >> 3) & 7;
	Voice.nLFOSync = (m[40] >> 6) & 1;
	Voice.nLFOSpeed = LFOSpeedToReg(m[41] & 127);
	Voice.nPMD = Scale99(m[43] & 127);
	Voice.nAMD = Scale99(m[44] & 127);
	Voice.nLFOWave = m[45] & 3;
	Voice.nAMS = (m[45] >> 2) & 3;
	Voice.nPMS = (m[45] >> 4) & 7;
	Voice.nTranspose = static_cast<int8_t>((m[46] > 48 ? 48 : m[46]) - 24);
	Voice.nPBRange = m[47] > 12 ? 12 : m[47];
	Voice.nMono = (m[48] >> 3) & 1;
	Voice.nMWPitch = Scale99(m[51] & 127);
	Voice.nMWAmp = Scale99(m[52] & 127);
	Voice.nReverb = m[81] & 7;
	CopyName(Voice.Name, m + 57, 10);
}

void TX81ZBank::PackVMEMVoice(const TTXParams& P, uint8_t* m)
{
	memset(m, 0, VMEMVoiceSize);
	for (unsigned n = 0; n < 4; ++n)
	{
		const uint8_t* o = P.Op[n];
		const unsigned k = SlotOfTXOp[n];
		uint8_t* p = m + 10 * k;
		uint8_t* x = m + 73 + 2 * k;
		// AR D1R D2R RR D1L LS RS KVS AME OL CRS DET FIX FIXRG FINE WAVE SHIFT
		p[0] = o[0];
		p[1] = o[1];
		p[2] = o[2];
		p[3] = o[3];
		p[4] = o[4];
		p[5] = o[5];
		p[6] = static_cast<uint8_t>((o[8] & 1) << 6 | (o[7] & 7));
		p[7] = o[9];
		p[8] = o[10];
		p[9] = static_cast<uint8_t>((o[6] & 3) << 3 | (o[11] & 7));
		x[0] = static_cast<uint8_t>((o[16] & 3) << 4 | (o[12] & 1) << 3 | (o[13] & 7));
		x[1] = static_cast<uint8_t>((o[15] & 7) << 4 | (o[14] & 15));
	}
	m[40] = static_cast<uint8_t>((P.nSync & 1) << 6 | (P.nFB & 7) << 3 | (P.nAlg & 7));
	m[41] = P.nLFS;
	m[42] = P.nLFD;
	m[43] = P.nPMD;
	m[44] = P.nAMD;
	m[45] = static_cast<uint8_t>((P.nPMS & 7) << 4 | (P.nAMS & 3) << 2 | (P.nLFW & 3));
	m[46] = P.nTRPS;
	m[47] = P.nPBR;
	m[48] = static_cast<uint8_t>((P.nMono & 1) << 3);
	m[51] = P.nMWP;
	m[52] = P.nMWA;
	const size_t nName = strlen(P.pName);
	for (size_t i = 0; i < 10; ++i)
		m[57 + i] = static_cast<uint8_t>(i < nName ? P.pName[i] : ' ');
	m[81] = P.nRev;
}

void TX81ZBank::ParseFB01Voice(const uint8_t* d, TTX81ZVoice& Voice)
{
	memset(&Voice, 0, sizeof(Voice));
	CopyName(Voice.Name, d, 7);
	Voice.nLFOSpeed = d[8];
	Voice.nAMD = d[9] & 127;
	Voice.nPMD = d[10] & 127;
	Voice.nLFOSync = (d[10] >> 7) & 1;
	const uint8_t nEnable = d[11];
	Voice.nFeedback = (d[12] >> 3) & 7;
	Voice.nAlgorithm = d[12] & 7;
	Voice.nPMS = (d[13] >> 4) & 7;
	Voice.nAMS = d[13] & 3;
	Voice.nLFOWave = (d[14] >> 5) & 3;
	Voice.nTranspose = static_cast<int8_t>(d[15]);
	if (Voice.nTranspose < -24 || Voice.nTranspose > 24)
		Voice.nTranspose = 0;
	// Operátory jsou obraz registrů OPM v pořadí slotů (OP4, OP3, OP2, OP1 podle FB-01)
	for (unsigned k = 0; k < 4; ++k)
	{
		const uint8_t* b = d + 16 + 8 * k;
		TTX81ZOperator& Op = Voice.Op[k];
		Op.nTL = b[0] & 127;
		Op.nVelSens = (b[1] >> 4) & 7;
		Op.nLevelScale = static_cast<uint8_t>(((b[2] >> 4) & 15) * 99 / 15);
		Op.nDT1 = (b[3] >> 4) & 7;
		Op.nMul = b[3] & 15;
		Op.nKSR = (b[4] >> 6) & 3;
		Op.nAR = b[4] & 31;
		Op.nAME = (b[5] >> 7) & 1;
		Op.nD1R = b[5] & 31;
		Op.nDT2 = (b[6] >> 6) & 3;
		Op.nD2R = b[6] & 31;
		Op.nSL = (b[7] >> 4) & 15;
		Op.nRR = b[7] & 15;
		// vypnutý operátor (bit 6 = OP1 … bit 3 = OP4; slot k = OP 4-k) ztichne
		if (!(nEnable & (1 << (3 + k))))
			Op.nTL = 127;
	}
	Voice.nMono = (d[58] >> 7) & 1;
	Voice.nPBRange = d[59] & 15;
	if (Voice.nPBRange > 12)
		Voice.nPBRange = 12;
	// FB-01 nemá hloubku kolečka v hlasu: kolečko přidává vibrato
	Voice.nMWPitch = 64;
}

void TX81ZBank::CopyAced(const TTX81ZVoice& From, TTX81ZVoice& To)
{
	for (unsigned k = 0; k < 4; ++k)
	{
		To.Op[k].nFix = From.Op[k].nFix;
		To.Op[k].nFixRange = From.Op[k].nFixRange;
		To.Op[k].nFine = From.Op[k].nFine;
		To.Op[k].nWave = From.Op[k].nWave;
		To.Op[k].nEGShift = From.Op[k].nEGShift;
	}
	To.nReverb = From.nReverb;
}

size_t TX81ZBank::Parse(const uint8_t* pData, size_t nSize, TTX81ZVoice* pVoices, size_t nMaxVoices, TTX81ZChip& Chip,
                        bool* pAced)
{
	if (pAced)
		*pAced = false;
	if (nSize < 8 || pData[0] != 0xF0 || pData[1] != 0x43 || pData[nSize - 1] != 0xF7 || !nMaxVoices)
		return 0;

	// TX81Z / DX: banka VMEM F0 43 0n 04 20 00 <4096> cs F7
	if (nSize == VMEMSize && (pData[2] & 0xF0) == 0 && pData[3] == 0x04 && pData[4] == 0x20 && pData[5] == 0x00)
	{
		if (Checksum(pData + 6, 4096) != pData[4102])
			return 0;
		Chip = TTX81ZChip::OPZ;
		const size_t nCount = nMaxVoices < VMEMVoices ? nMaxVoices : VMEMVoices;
		for (size_t i = 0; i < nCount; ++i)
			ParseVMEMVoice(pData + 6 + VMEMVoiceSize * i, pVoices[i]);
		return nCount;
	}

	// VCED F0 43 0n 03 00 5D <93> cs F7
	if (nSize == 101 && (pData[2] & 0xF0) == 0 && pData[3] == 0x03 && pData[4] == 0x00 && pData[5] == 0x5D)
	{
		if (Checksum(pData + 6, 93) != pData[99])
			return 0;
		uint8_t Packed[VMEMVoiceSize];
		VCEDToVMEM(pData + 6, Packed);
		Chip = TTX81ZChip::OPZ;
		ParseVMEMVoice(Packed, pVoices[0]);
		return 1;
	}

	// ACED F0 43 0n 7E 00 21 "LM  8976AE" <23> cs F7
	if (nSize == 41 && (pData[2] & 0xF0) == 0 && pData[3] == 0x7E && memcmp(pData + 6, "LM  8976AE", 10) == 0)
	{
		if (Checksum(pData + 6, 33) != pData[39])
			return 0;
		const uint8_t* a = pData + 16;
		for (unsigned k = 0; k < 4; ++k)
		{
			TTX81ZOperator& Op = pVoices[0].Op[k];
			Op.nFix = a[5 * k] & 1;
			Op.nFixRange = a[5 * k + 1] & 7;
			Op.nFine = a[5 * k + 2] & 15;
			Op.nWave = a[5 * k + 3] & 7;
			Op.nEGShift = a[5 * k + 4] & 3;
		}
		pVoices[0].nReverb = a[20] & 7;
		if (pAced)
			*pAced = true;
		return 0;
	}

	// FB-01: F0 43 75 0n …
	if (pData[2] == 0x75)
	{
		// jeden hlas: F0 43 75 0n 08 00 00 01 00 <128 nibblů> cs F7
		if (nSize == 139 && pData[7] == 0x01 && pData[8] == 0x00)
		{
			uint8_t Voice[FB01VoiceSize];
			for (size_t i = 0; i < FB01VoiceSize; ++i)
				Voice[i] = static_cast<uint8_t>((pData[9 + 2 * i] & 15) | (pData[10 + 2 * i] & 15) << 4);
			Chip = TTX81ZChip::OPP;
			ParseFB01Voice(Voice, pVoices[0]);
			return 1;
		}
		// banka: F0 43 75 0n 00 00 0m 00 40 <64 nibblů hlavičky> cs, pak 48× [01 00 <128 nibblů> cs]
		if (nSize == 6363)
		{
			Chip = TTX81ZChip::OPP;
			const size_t nCount = nMaxVoices < FB01Voices ? nMaxVoices : FB01Voices;
			for (size_t v = 0; v < nCount; ++v)
			{
				const uint8_t* p = pData + 74 + 131 * v;
				if (p[0] != 0x01 || p[1] != 0x00)
					return 0;
				uint8_t Voice[FB01VoiceSize];
				for (size_t i = 0; i < FB01VoiceSize; ++i)
					Voice[i] = static_cast<uint8_t>((p[2 + 2 * i] & 15) | (p[3 + 2 * i] & 15) << 4);
				ParseFB01Voice(Voice, pVoices[v]);
			}
			return nCount;
		}
		return 0;
	}

	// FB-01 banka ve formě bez 0x75: F0 43 0n 0C 00 40 <64 nibblů> cs, 48 bloků (6360 B)
	if (nSize == 6360 && (pData[2] & 0xF0) == 0 && pData[3] == 0x0C)
	{
		Chip = TTX81ZChip::OPP;
		const size_t nCount = nMaxVoices < FB01Voices ? nMaxVoices : FB01Voices;
		for (size_t v = 0; v < nCount; ++v)
		{
			const uint8_t* p = pData + 71 + 131 * v;
			if (p[0] != 0x01 || p[1] != 0x00)
				return 0;
			uint8_t Voice[FB01VoiceSize];
			for (size_t i = 0; i < FB01VoiceSize; ++i)
				Voice[i] = static_cast<uint8_t>((p[2 + 2 * i] & 15) | (p[3 + 2 * i] & 15) << 4);
			ParseFB01Voice(Voice, pVoices[v]);
		}
		return nCount;
	}

	return 0;
}

size_t TX81ZBank::GetBuiltinCount(TTX81ZChip Chip)
{
	return Chip == TTX81ZChip::OPZ ? BuiltinCount : BuiltinOPPCount;
}

void TX81ZBank::GetBuiltin(TTX81ZChip Chip, size_t nIndex, TTX81ZVoice& Voice)
{
	uint8_t Packed[VMEMVoiceSize];
	PackVMEMVoice(Builtin[nIndex % GetBuiltinCount(Chip)], Packed);
	ParseVMEMVoice(Packed, Voice);
}
