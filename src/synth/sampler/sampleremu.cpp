//
// sampleremu.cpp
//
// ACRSynth: engine Sampler – obrazy a banky E-mu Emulator III (EIII / EIIIX /
// ESI) a Emulator IV / EOS (E4B).
//
// Formát podle ConvertWithMoss (J. Moßgraber, LGPL-3.0; format/emu/emulator3,
// format/emu/emulator4, Emu3DiskImage, EmuLfoModulation), který vychází z emu3bm
// a simple_e4b:
//  - disk "EMU3" (CD i HD): superblok, bloky 512 B, FAT u16 (0x7FFF = konec),
//    kořenové složky -> bloky adresáře -> položky souborů (typ 0x81 = banka)
//  - banka EIII: identifikátor 16 B, tabulky presetů a vzorků, preset 142 B +
//    note zóny + zóny 48 B, vzorek = hlavička 92 B + 16bitové PCM LE
//  - banka E4B: FORM / E4B0, kusy E4P1 (presety, hlasy 284 B + zóny 22 B, BE)
//    a E3S1 (vzorek: index BE + hlavička 92 B jako EIII + PCM LE)
// Tabulky EIII (časy obálek, filtr, pan, LFO) jsou z Emulator3Constants, vzorce
// EOS (časy, mezní kmitočet, LFO) z Emulator4 / EmuLfoModulation. Obálky EOS hrají
// nativně (6 úseků), Z-plane filtry a efekty nejsou (TODO_SAMPLER.md).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/sampler/samplerlibrary.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

namespace
{
	inline uint16_t U16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
	inline uint32_t U32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
	inline uint16_t B16(const uint8_t* p) { return static_cast<uint16_t>(p[0] << 8 | p[1]); }
	inline uint32_t B32(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
	inline int S8(uint8_t v) { return static_cast<int8_t>(v); }
	inline float Clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

	void EmuName(const uint8_t* p, char* pOut, size_t nOut)
	{
		size_t n = 0;
		for (size_t i = 0; i < 16 && n + 1 < nOut; ++i)
		{
			if (p[i] == 0)
				break;
			pOut[n++] = p[i] >= 32 && p[i] < 127 ? static_cast<char>(p[i]) : ' ';
		}
		while (n > 0 && pOut[n - 1] == ' ')
			--n;
		pOut[n] = '\0';
	}

	// --- Emulator III ----------------------------------------------------------

	struct TE3Format
	{
		const char* pId;
		uint32_t nPresetTable, nSampleTable, nPresetArea, nBias;
		unsigned nMaxPresets, nMaxSamples;
		uint16_t nIndexMask;
		bool bEsi;
	};

	const TE3Format E3Formats[] = {
		{"EMULATOR 3X    ", 0x17CA, 0x1BD2, 0x2B72, 0, 256, 999, 0x3FFF, false},
		{"EMU SI-32 v3   ", 0x17CA, 0x1BD2, 0x2B72, 0, 256, 999, 0x3FFF, true},
		{"EMULATOR THREE ", 0x006C, 0x0204, 0x074A, 0x1A6FE, 100, 99, 0x00FF, false},
	};

	const TE3Format* FindE3Format(const uint8_t* p)
	{
		for (const TE3Format& Format : E3Formats)
			if (memcmp(p, Format.pId, 15) == 0 && p[15] == 0)
				return &Format;
		return nullptr;
	}

	const float E3EnvelopeTime[128] = {
		0.00f, 0.01f, 0.02f, 0.03f, 0.04f, 0.05f, 0.06f, 0.07f, 0.08f, 0.09f, 0.10f, 0.11f, 0.12f, 0.13f, 0.14f, 0.15f,
		0.16f, 0.17f, 0.18f, 0.19f, 0.20f, 0.21f, 0.22f, 0.23f, 0.25f, 0.26f, 0.28f, 0.29f, 0.32f, 0.34f, 0.36f, 0.38f,
		0.41f, 0.43f, 0.46f, 0.49f, 0.52f, 0.55f, 0.58f, 0.62f, 0.65f, 0.70f, 0.74f, 0.79f, 0.83f, 0.88f, 0.93f, 0.98f,
		1.04f, 1.10f, 1.17f, 1.24f, 1.31f, 1.39f, 1.47f, 1.56f, 1.65f, 1.74f, 1.84f, 1.95f, 2.06f, 2.18f, 2.31f, 2.44f,
		2.59f, 2.73f, 2.89f, 3.06f, 3.23f, 3.42f, 3.62f, 3.82f, 4.04f, 4.28f, 4.52f, 4.78f, 5.05f, 5.34f, 5.64f, 5.97f,
		6.32f, 6.67f, 7.06f, 7.46f, 7.90f, 8.35f, 8.83f, 9.34f, 9.87f, 10.45f, 11.06f, 11.70f, 12.38f, 13.11f, 13.88f, 14.70f,
		15.56f, 16.49f, 17.48f, 18.53f, 19.65f, 20.85f, 22.13f, 23.50f, 24.97f, 26.54f, 28.24f, 30.06f, 32.02f, 34.15f, 36.44f, 38.93f,
		41.64f, 44.60f, 47.84f, 51.41f, 55.34f, 59.70f, 64.56f, 70.03f, 76.22f, 83.28f, 91.40f, 100.87f, 112.09f, 125.65f, 142.36f, 163.69f};

	const uint32_t E3Cutoff[256] = {
		26, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 39, 40, 41,
		42, 44, 45, 47, 48, 50, 51, 53, 55, 56, 58, 60, 62, 64, 66, 68,
		70, 72, 75, 77, 80, 82, 85, 87, 90, 93, 96, 99, 102, 106, 109, 112,
		116, 120, 124, 128, 132, 136, 140, 145, 149, 154, 159, 164, 169, 175, 180, 186,
		192, 198, 204, 211, 217, 224, 231, 239, 246, 254, 262, 271, 279, 288, 297, 307,
		316, 327, 337, 348, 359, 370, 382, 394, 407, 419, 433, 447, 461, 475, 491, 506,
		522, 539, 556, 574, 592, 611, 630, 650, 671, 692, 714, 737, 760, 784, 809, 835,
		861, 889, 917, 946, 976, 1007, 1039, 1072, 1106, 1141, 1178, 1215, 1254, 1294, 1335, 1377,
		1421, 1466, 1512, 1560, 1610, 1661, 1714, 1768, 1825, 1882, 1942, 2004, 2068, 2133, 2201, 2271,
		2343, 2417, 2494, 2573, 2655, 2739, 2826, 2916, 3009, 3104, 3203, 3304, 3409, 3518, 3629, 3744,
		3863, 3986, 4112, 4243, 4378, 4517, 4660, 4808, 4960, 5118, 5280, 5448, 5621, 5799, 5983, 6173,
		6368, 6570, 6779, 6994, 7216, 7444, 7680, 7924, 8175, 8434, 8702, 8978, 9262, 9556, 9859, 10171,
		10493, 10826, 11169, 11522, 11887, 12264, 12652, 13053, 13466, 13892, 14332, 14785, 15253, 15736, 16233, 16747,
		17276, 17823, 18386, 18967, 19566, 20185, 20822, 21480, 22158, 22858, 23580, 24324, 25091, 25883, 26699, 27541,
		28409, 29305, 30228, 31181, 32163, 33176, 34220, 35297, 36407, 37553, 38734, 39951, 41207, 42502, 43836, 45213,
		46632, 48095, 49604, 51160, 52763, 54417, 56121, 57879, 59691, 61559, 63484, 65469, 67515, 69625, 71799, 74040};

	const int8_t E3Pan[128] = {
		-100, -99, -97, -96, -94, -93, -91, -90, -88, -86, -85, -83, -82, -80, -79, -77,
		-75, -74, -72, -71, -69, -68, -66, -65, -63, -61, -60, -58, -57, -55, -54, -52,
		-50, -49, -47, -46, -44, -43, -41, -40, -38, -36, -35, -33, -32, -30, -29, -27,
		-25, -24, -22, -21, -19, -18, -16, -15, -13, -11, -10, -8, -7, -5, -4, -2,
		0, 1, 3, 4, 6, 7, 9, 11, 12, 14, 15, 17, 19, 20, 22, 23,
		25, 26, 28, 30, 31, 33, 34, 36, 38, 39, 41, 42, 44, 46, 47, 49,
		50, 52, 53, 55, 57, 58, 60, 61, 63, 65, 66, 68, 69, 71, 73, 74,
		76, 77, 79, 80, 82, 84, 85, 87, 88, 90, 92, 93, 95, 96, 98, 100};

	const float E3LfoRate[128] = {
		0.08f, 0.11f, 0.15f, 0.18f, 0.21f, 0.25f, 0.28f, 0.32f, 0.35f, 0.39f, 0.42f, 0.46f, 0.50f, 0.54f, 0.58f, 0.63f,
		0.67f, 0.71f, 0.76f, 0.80f, 0.85f, 0.90f, 0.94f, 0.99f, 1.04f, 1.10f, 1.15f, 1.20f, 1.25f, 1.31f, 1.37f, 1.42f,
		1.48f, 1.54f, 1.60f, 1.67f, 1.73f, 1.79f, 1.86f, 1.93f, 2.00f, 2.07f, 2.14f, 2.21f, 2.29f, 2.36f, 2.44f, 2.52f,
		2.60f, 2.68f, 2.77f, 2.85f, 2.94f, 3.03f, 3.12f, 3.21f, 3.31f, 3.40f, 3.50f, 3.60f, 3.70f, 3.81f, 3.91f, 4.02f,
		4.13f, 4.25f, 4.36f, 4.48f, 4.60f, 4.72f, 4.84f, 4.97f, 5.10f, 5.23f, 5.37f, 5.51f, 5.65f, 5.79f, 5.94f, 6.08f,
		6.24f, 6.39f, 6.55f, 6.71f, 6.88f, 7.04f, 7.21f, 7.39f, 7.57f, 7.75f, 7.93f, 8.12f, 8.32f, 8.51f, 8.71f, 8.92f,
		9.13f, 9.34f, 9.56f, 9.78f, 10.00f, 10.23f, 10.47f, 10.71f, 10.95f, 11.20f, 11.46f, 11.71f, 11.98f, 12.25f, 12.52f, 12.80f,
		13.09f, 13.38f, 13.68f, 13.99f, 14.30f, 14.61f, 14.93f, 15.26f, 15.60f, 15.94f, 16.29f, 16.65f, 17.01f, 17.38f, 17.76f, 18.14f};

	const float E3LfoDelay[128] = {
		0.00f, 0.01f, 0.02f, 0.03f, 0.04f, 0.05f, 0.06f, 0.07f, 0.08f, 0.09f, 0.10f, 0.11f, 0.12f, 0.13f, 0.14f, 0.15f,
		0.16f, 0.17f, 0.18f, 0.19f, 0.20f, 0.21f, 0.22f, 0.23f, 0.24f, 0.25f, 0.26f, 0.28f, 0.30f, 0.32f, 0.34f, 0.36f,
		0.38f, 0.40f, 0.42f, 0.44f, 0.47f, 0.49f, 0.52f, 0.54f, 0.57f, 0.60f, 0.63f, 0.66f, 0.69f, 0.73f, 0.76f, 0.80f,
		0.84f, 0.87f, 0.92f, 0.96f, 1.00f, 1.05f, 1.10f, 1.15f, 1.20f, 1.25f, 1.31f, 1.37f, 1.43f, 1.49f, 1.56f, 1.63f,
		1.70f, 1.77f, 1.84f, 1.92f, 2.01f, 2.09f, 2.18f, 2.27f, 2.37f, 2.47f, 2.58f, 2.69f, 2.80f, 2.92f, 3.04f, 3.17f,
		3.30f, 3.44f, 3.59f, 3.73f, 3.89f, 4.05f, 4.22f, 4.40f, 4.58f, 4.77f, 4.96f, 5.17f, 5.38f, 5.60f, 5.83f, 6.07f,
		6.32f, 6.58f, 6.85f, 7.13f, 7.42f, 7.72f, 8.04f, 8.37f, 8.71f, 9.06f, 9.43f, 9.81f, 10.21f, 10.63f, 11.06f, 11.51f,
		11.97f, 12.46f, 12.96f, 13.49f, 14.03f, 14.60f, 15.19f, 15.81f, 16.44f, 17.11f, 17.80f, 18.52f, 19.26f, 20.04f, 20.85f, 21.69f};

	// Obálka EIII (5 B: attack, hold, decay, sustain, release) -> úseky s dobou trvání
	void E3Envelope(const uint8_t* E, TSamplerEnvelope& Env)
	{
		Env.nStages = 4;
		Env.nHoldStage = 3;
		Env.bDuration = true;
		Env.Level[0] = 1.0f;
		Env.Time[0] = E3EnvelopeTime[E[0] & 0x7F];
		Env.Level[1] = 1.0f;
		Env.Time[1] = E3EnvelopeTime[E[1] & 0x7F];
		Env.Level[2] = Clamp(S8(E[3]) / 127.0f, 0.0f, 1.0f);
		Env.Time[2] = E3EnvelopeTime[E[2] & 0x7F];
		Env.Level[3] = 0.0f;
		Env.Time[3] = E3EnvelopeTime[E[4] & 0x7F];
	}

	// --- Emulator IV / EOS -------------------------------------------------------

	float EosTime(int nRate) { return nRate <= 0 ? 0.0f : 0.0310f * std::exp(0.0581f * (nRate > 127 ? 127 : nRate)); }
	float EosCutoff(int nValue) { return 57.0f * std::pow(20000.0f / 57.0f, (nValue < 0 ? 0 : nValue > 255 ? 255 : nValue) / 255.0f); }
	float EosLfoRate(int v) { return Clamp(1.64054f * std::pow(1.01973f, static_cast<float>(v)) - 1.57702f, 0.08f, 18.01f); }
	float EosLfoDelay(int v)
	{
		const float t = 0.149998f * std::pow(1.04f, static_cast<float>(v)) - 0.150012f;
		return t > 0.0f ? t : 0.0f;
	}
	constexpr float EosCutoffOctaves = 8.455f; // log2(20000 / 57)

	// 6 úseků EOS (Atk1, Atk2, Dcy1, Dcy2 | Rls1, Rls2): rychlost + úroveň s8
	void EosEnvelope(const uint8_t* E, TSamplerEnvelope& Env)
	{
		Env.nStages = 6;
		Env.nHoldStage = 4;
		Env.bDuration = true;
		for (unsigned i = 0; i < 6; ++i)
		{
			Env.Time[i] = EosTime(E[2 * i]);
			Env.Level[i] = Clamp(S8(E[2 * i + 1]) / 127.0f, 0.0f, 1.0f);
		}
	}

	TSamplerLfoShape EosLfoShape(uint8_t v)
	{
		switch (v)
		{
			case 1: case 14: return TSamplerLfoShape::Sine;
			case 2: return TSamplerLfoShape::SawDown;
			case 3: case 4: case 5: case 6: case 7: return TSamplerLfoShape::Square;
			case 255: return TSamplerLfoShape::Random;
			default: return TSamplerLfoShape::Triangle;
		}
	}

	// Informace o vzorku (hlavička 92 B, offsety relativně k hlavičce)
	struct TEmuSample
	{
		uint64_t nLeft, nRight; // offset dat v bance
		uint32_t nFrames;
		uint32_t nRate;
		bool bStereo;
		bool bLoop;
		bool bLoopInRelease;
		uint32_t nLoopStart, nLoopEnd; // nLoopEnd exkluzivně
		float nTuneDev;          // půltóny (E3S1 pitch offset)
		int16_t* pData[2];       // načtená data (kanál L / R) v programu
		uint16_t nIndex[2];      // index v TSamplerProgram::Samples
		bool bUsed[2];
	};

	bool ParseEmuSampleHeader(const uint8_t* H, uint64_t nHeader, uint64_t nAvail, bool bE4, TEmuSample& Sample)
	{
		memset(&Sample, 0, sizeof(Sample));
		const uint16_t nOpt = U16(H + 0x3A);
		const bool bLeft = nOpt & 0x20;
		Sample.bStereo = (nOpt & 0x60) == 0x60;
		const uint32_t nStart = U32(H + (bLeft ? 0x14 : 0x18));
		const uint32_t nEnd = U32(H + (bLeft ? 0x1C : 0x20));
		Sample.nRate = U32(H + 0x34);
		if (Sample.nRate < 4000 || Sample.nRate > 200000)
			Sample.nRate = 44100;

		bool bValid = nStart >= 92 && nEnd >= nStart && nEnd + 2 <= nAvail;
		if (bValid)
			Sample.nFrames = (nEnd + 2 - nStart) / 2;
		else if (bE4)
		{
			// E3S1: zbytek kusu jako mono (jako ConvertWithMoss)
			Sample.bStereo = false;
			Sample.nFrames = static_cast<uint32_t>((nAvail - 92) / 2);
			bValid = Sample.nFrames > 0;
		}
		if (!bValid || Sample.nFrames == 0)
			return false;
		const uint32_t nDataStart = bValid && nStart >= 92 && nEnd >= nStart ? nStart : 92;
		Sample.nLeft = nHeader + nDataStart;

		if (Sample.bStereo)
		{
			const uint32_t nStartR = U32(H + 0x18), nEndR = U32(H + 0x20);
			if (nStartR >= 92 && nEndR >= nStartR && nEndR + 2 <= nAvail)
			{
				const uint32_t nFramesR = (nEndR + 2 - nStartR) / 2;
				Sample.nFrames = Sample.nFrames < nFramesR ? Sample.nFrames : nFramesR;
				Sample.nRight = nHeader + nStartR;
			}
			else
				Sample.bStereo = false;
		}

		const unsigned nLoopType = bE4 ? (nOpt & 1) : (nOpt & 3);
		if (nLoopType)
		{
			const uint32_t ls = U32(H + (bLeft ? 0x24 : 0x28)), le = U32(H + (bLeft ? 0x2C : 0x30));
			if (ls >= nDataStart && le > ls)
			{
				uint32_t nLoopStart = (ls - nDataStart) / 2;
				uint32_t nLoopEnd = (le - nDataStart) / 2;
				if (nLoopEnd >= Sample.nFrames)
					nLoopEnd = Sample.nFrames - 1;
				if (nLoopStart < nLoopEnd)
				{
					Sample.bLoop = true;
					Sample.nLoopStart = nLoopStart;
					Sample.nLoopEnd = nLoopEnd + 1;
				}
			}
			Sample.bLoopInRelease = nOpt & 0x08;
		}

		if (bE4)
		{
			const int nPitch = static_cast<int16_t>(U16(H + 0x38));
			const float nDev = (nPitch - std::round(768.0f * std::log2(Sample.nRate / 44100.0f))) / 64.0f;
			Sample.nTuneDev = std::fabs(nDev) > 1.0f ? 0.0f : nDev;
		}
		return true;
	}
}

// --- Banka jako souvislý soubor ----------------------------------------------------

bool CSamplerLibrary::OpenBank(const TVariant& Variant)
{
	m_Bank.clear();
	m_nBankSize = 0;
	if (!OpenImage(Variant.nImage))
		return false;

	if (!(Variant.nFlags & 1))
	{
		// Samostatný soubor banky
		m_Bank.push_back({0, m_nImageSize});
		m_nBankSize = m_nImageSize;
		return true;
	}

	uint8_t Super[512];
	if (!ReadAt(0, Super, sizeof(Super)))
		return false;
	const uint32_t nFatStart = U32(Super + 0x18), nFatBlocks = U32(Super + 0x1C), nDataStart = U32(Super + 0x20);
	const uint64_t nCluster = 1ull << (15 + Super[0x28]);
	const uint64_t nBlocksPerCluster = nCluster / 512;

	std::vector<uint8_t> Fat(nFatBlocks * 512);
	if (Fat.empty() || !ReadAt(static_cast<uint64_t>(nFatStart) * 512, Fat.data(), Fat.size()))
		return false;
	const size_t nFatEntries = Fat.size() / 2;

	uint32_t c = Variant.nLocation;
	uint64_t nLeft = Variant.nSize;
	std::vector<bool> Visited(nFatEntries, false);
	for (uint32_t i = 0; i < Variant.nExtra && nLeft > 0; ++i)
	{
		if (c < 1 || c >= nFatEntries || Visited[c])
			return false;
		Visited[c] = true;
		const uint64_t nOffset = (nDataStart + (c - 1) * nBlocksPerCluster) * 512;
		const uint64_t nLength = nLeft < nCluster ? nLeft : nCluster;
		if (!m_Bank.empty() && m_Bank.back().nImageOffset + m_Bank.back().nLength == nOffset)
			m_Bank.back().nLength += nLength;
		else
			m_Bank.push_back({nOffset, nLength});
		nLeft -= nLength;
		m_nBankSize += nLength;
		const uint16_t nNext = U16(Fat.data() + c * 2);
		c = nNext == 0x7FFF ? 0 : nNext;
	}
	return nLeft == 0;
}

bool CSamplerLibrary::ReadBank(uint64_t nOffset, void* pBuffer, size_t nSize)
{
	if (nOffset + nSize > m_nBankSize)
		return false;
	uint8_t* p = static_cast<uint8_t*>(pBuffer);
	uint64_t nBase = 0;
	for (const TExtent& Extent : m_Bank)
	{
		if (nSize == 0)
			break;
		if (nOffset < nBase + Extent.nLength)
		{
			const uint64_t nInside = nOffset - nBase;
			const uint64_t nAvail = Extent.nLength - nInside;
			const size_t nCount = nSize < nAvail ? nSize : static_cast<size_t>(nAvail);
			if (!ReadAt(Extent.nImageOffset + nInside, p, nCount))
				return false;
			p += nCount;
			nOffset += nCount;
			nSize -= nCount;
		}
		nBase += Extent.nLength;
	}
	return nSize == 0;
}

// --- Skenování -----------------------------------------------------------------------

void CSamplerLibrary::ScanEmu(uint16_t nImage)
{
	uint8_t Head[16];
	if (!ReadAt(0, Head, sizeof(Head)))
		return;

	auto TryBank = [&](TVariant& Variant) {
		uint8_t Id[32];
		if (!OpenBank(Variant) || !ReadBank(0, Id, sizeof(Id)))
			return;
		if (memcmp(Id, "FORM", 4) == 0 && memcmp(Id + 8, "E4B0", 4) == 0)
			Variant.Format = TSamplerFormat::Emu4;
		else if (FindE3Format(Id))
		{
			Variant.Format = TSamplerFormat::Emu3;
			char Name[20];
			EmuName(Id + 16, Name, sizeof(Name));
			if (Name[0])
				snprintf(Variant.Name, sizeof(Variant.Name), "%s", Name);
		}
		else
			return;
		m_Presets.clear();
		if (ListEmu(Variant) && !m_Presets.empty())
			AddVariant(Variant);
		m_Presets.clear();
	};

	if (memcmp(Head, "EMU3", 4) != 0)
	{
		TVariant Variant = {};
		Variant.nImage = nImage;
		snprintf(Variant.Name, sizeof(Variant.Name), "%s", m_Images[nImage].Stem.c_str());
		TryBank(Variant);
		return;
	}

	uint8_t Super[512];
	if (!ReadAt(0, Super, sizeof(Super)))
		return;
	const uint32_t nRootStart = U32(Super + 8), nRootBlocks = U32(Super + 12);
	const uint64_t nTotalBlocks = m_nImageSize / 512;
	if (nRootStart == 0 || nRootBlocks < 1 || nRootBlocks > 64 || nRootStart + nRootBlocks > nTotalBlocks || Super[0x28] < 1 ||
	    Super[0x28] > 12)
		return;
	const uint64_t nCluster = 1ull << (15 + Super[0x28]);

	std::vector<uint8_t> Root(nRootBlocks * 512);
	if (!ReadAt(static_cast<uint64_t>(nRootStart) * 512, Root.data(), Root.size()))
		return;

	for (size_t f = 0; f < Root.size(); f += 32)
	{
		const uint8_t* R = Root.data() + f;
		if (R[17] != 0x40 && R[17] != 0x80)
			continue;
		for (int d = 0; d < 7; ++d)
		{
			const uint16_t nBlock = U16(R + 18 + d * 2);
			if (nBlock == 0 || nBlock == 0xFFFF || nBlock >= nTotalBlocks)
				continue;
			uint8_t Dir[512];
			if (!ReadAt(static_cast<uint64_t>(nBlock) * 512, Dir, sizeof(Dir)))
				continue;
			for (int e = 0; e < 16; ++e)
			{
				const uint8_t* E = Dir + e * 32;
				const uint16_t nStart = U16(E + 18), nClusters = U16(E + 20), nLastBlocks = U16(E + 22);
				const uint16_t nLastBytes = U16(E + 24);
				if (E[26] != 0x81 || nStart < 1 || nClusters < 1 || (nLastBlocks < 1 && nLastBytes == 0))
					continue;
				uint64_t nLastCluster = (nLastBlocks ? nLastBlocks - 1 : 0) * 512ull + (nLastBytes ? nLastBytes : 512);
				if (nLastCluster > nCluster)
					nLastCluster = nCluster;

				TVariant Variant = {};
				Variant.nImage = nImage;
				Variant.nFlags = 1;
				Variant.nLocation = nStart;
				Variant.nExtra = nClusters;
				Variant.nSize = (nClusters - 1) * nCluster + nLastCluster;
				EmuName(E, Variant.Name, sizeof(Variant.Name));
				TryBank(Variant);
			}
		}
	}
}

// --- Seznam presetů ------------------------------------------------------------------

bool CSamplerLibrary::ListEmu(const TVariant& Variant)
{
	if (!OpenBank(Variant))
		return false;

	if (Variant.Format == TSamplerFormat::Emu4)
	{
		uint64_t nPos = 12;
		uint8_t Chunk[8 + 18];
		while (nPos + 8 <= m_nBankSize)
		{
			if (!ReadBank(nPos, Chunk, 8))
				break;
			const uint32_t nSize = B32(Chunk + 4);
			if (nPos + 8 + nSize > m_nBankSize)
				break;
			if (memcmp(Chunk, "E4P1", 4) == 0 && nSize >= 82 && ReadBank(nPos + 8, Chunk + 8, 18))
			{
				TPreset Preset = {};
				Preset.nOffset = nPos + 8;
				Preset.nSize = nSize;
				EmuName(Chunk + 10, Preset.Name, sizeof(Preset.Name));
				if (!Preset.Name[0])
					snprintf(Preset.Name, sizeof(Preset.Name), "Preset %u", B16(Chunk + 8));
				m_Presets.push_back(Preset);
			}
			nPos += 8 + nSize + (nSize & 1);
		}
		return true;
	}

	uint8_t Id[16];
	if (!ReadBank(0, Id, sizeof(Id)))
		return false;
	const TE3Format* pFormat = FindE3Format(Id);
	if (!pFormat)
		return false;

	std::vector<uint8_t> Table((pFormat->nMaxPresets + 1) * 4);
	if (!ReadBank(pFormat->nPresetTable, Table.data(), Table.size()))
		return false;

	// Cíle odkazů (vrstvené presety) se samostatně nevypisují
	std::vector<bool> LinkTarget(pFormat->nMaxPresets, false);
	std::vector<bool> Present(pFormat->nMaxPresets, false);
	for (unsigned i = 0; i < pFormat->nMaxPresets; ++i)
	{
		const uint32_t a = U32(Table.data() + i * 4), b = U32(Table.data() + (i + 1) * 4);
		if (a == b || a < pFormat->nBias)
			continue;
		uint8_t P[0x36];
		const uint64_t nOffset = pFormat->nPresetArea + a - pFormat->nBias;
		if (!ReadBank(nOffset, P, sizeof(P)))
			continue;
		Present[i] = P[0x35] != 0; // bez note zón = "štítek" (název disku / sekce)
		if (P[0x31] && P[0x31] - 1u != i && P[0x31] - 1u < pFormat->nMaxPresets)
			LinkTarget[P[0x31] - 1] = true;
	}
	for (unsigned i = 0; i < pFormat->nMaxPresets; ++i)
	{
		if (!Present[i] || LinkTarget[i])
			continue;
		uint8_t Name[16];
		const uint64_t nOffset = pFormat->nPresetArea + U32(Table.data() + i * 4) - pFormat->nBias;
		if (!ReadBank(nOffset, Name, sizeof(Name)))
			continue;
		TPreset Preset = {};
		Preset.nOffset = nOffset;
		Preset.nExtra = i;
		EmuName(Name, Preset.Name, sizeof(Preset.Name));
		if (!Preset.Name[0])
			snprintf(Preset.Name, sizeof(Preset.Name), "Preset %u", i + 1);
		m_Presets.push_back(Preset);
	}
	return true;
}

// --- Načtení presetu -------------------------------------------------------------

namespace
{
	// Zóna čekající na data vzorku (index do seznamu vzorků banky)
	struct TPendingZone
	{
		TSamplerZone Zone;
		uint32_t nSample;  // klíč vzorku (index E3S1 / slot EIII)
		int nChannel;      // -1 = podle vzorku (stereo = obě zóny), 0 = L, 1 = R
		int nLayer;        // EIII: primární / sekundární vrstva
	};
}

TSamplerProgram* CSamplerLibrary::LoadEmu(const TVariant& Variant, const TPreset& Preset, size_t nMaxBytes, const char*& pError)
{
	if (!OpenBank(Variant))
	{
		pError = "Cannot read bank";
		return nullptr;
	}

	TSamplerProgram* pProgram = new (std::nothrow) TSamplerProgram;
	if (!pProgram)
	{
		pError = "Out of memory";
		return nullptr;
	}
	TSamplerProgram& Program = *pProgram;
	snprintf(Program.Name, sizeof(Program.Name), "%s", Preset.Name);
	Program.nPolyphony = 32;

	std::vector<TPendingZone> Pending;
	std::vector<uint32_t> SampleKeys;     // klíče vzorků
	std::vector<TEmuSample> SampleInfo;
	const bool bE4 = Variant.Format == TSamplerFormat::Emu4;

	auto SampleSlot = [&](uint32_t nKey) -> int {
		for (size_t i = 0; i < SampleKeys.size(); ++i)
			if (SampleKeys[i] == nKey)
				return static_cast<int>(i);
		return -1;
	};

	if (bE4)
	{
		// Mapa vzorků E3S1 (index -> offset hlavičky a velikost)
		std::vector<uint32_t> E3S1Index;
		std::vector<uint64_t> E3S1Offset;
		std::vector<uint32_t> E3S1Size;
		uint64_t nPos = 12;
		uint8_t Chunk[10];
		while (nPos + 8 <= m_nBankSize && ReadBank(nPos, Chunk, sizeof(Chunk)))
		{
			const uint32_t nSize = B32(Chunk + 4);
			if (nPos + 8 + nSize > m_nBankSize)
				break;
			if (memcmp(Chunk, "E3S1", 4) == 0 && nSize > 94)
			{
				E3S1Index.push_back(B16(Chunk + 8));
				E3S1Offset.push_back(nPos + 10);
				E3S1Size.push_back(nSize - 2);
			}
			nPos += 8 + nSize + (nSize & 1);
		}

		std::vector<uint8_t> Body(Preset.nSize);
		if (!ReadBank(Preset.nOffset, Body.data(), Body.size()))
		{
			pError = "Cannot read preset";
			delete pProgram;
			return nullptr;
		}
		const unsigned nVoices = B16(Body.data() + 20);
		size_t nOff = 82;
		bool bFirstVoice = true;
		for (unsigned v = 0; v < nVoices && nOff + 284 <= Body.size(); ++v)
		{
			const uint8_t* V = Body.data() + nOff;
			const unsigned nTableEnd = B16(V + 2);
			if (nTableEnd < 284 || (nTableEnd - 284) % 22 || nOff + nTableEnd > Body.size())
				break;
			const unsigned nZones = (nTableEnd - 284) / 22;

			TSamplerVoiceParams Params;
			const uint8_t* Z = V + 110; // primární tabulka (obálky, LFO)
			EosEnvelope(Z, Params.AmpEnv);
			EosEnvelope(Z + 14, Params.ModEnv);
			EosEnvelope(Z + 28, Params.AuxEnv);

			// Filtr
			switch (V[58])
			{
				case 0x00: Params.Filter = TSamplerFilter::Lp4; break;
				case 0x01: Params.Filter = TSamplerFilter::Svf2; break;
				case 0x02: Params.Filter = TSamplerFilter::Lp4; break;
				case 0x08: case 0x09: Params.Filter = TSamplerFilter::Hp2; break;
				case 0x10: case 0x11: case 0x12: Params.Filter = TSamplerFilter::Bp2; break;
				default: Params.Filter = TSamplerFilter::Lp4; break; // Z-plane: náhrada LP4 (TODO)
			}
			Params.nCutoff = EosCutoff(V[60]);
			Params.nResonance = (V[61] & 0x7F) / 127.0f * 0.9f;

			// LFO programu podle prvního hlasu
			if (bFirstVoice)
				for (int l = 0; l < 2; ++l)
				{
					const uint8_t* L = Z + 42 + l * 8;
					Program.Lfo[l].nRate = EosLfoRate(L[0]);
					Program.Lfo[l].Shape = EosLfoShape(L[1]);
					Program.Lfo[l].nDelay = EosLfoDelay(L[2]);
					Program.Lfo[l].bKeySync = L[4] == 0;
					Program.Lfo[l].nDepth = 1.0f;
				}

			// Modulační kabely
			float CordAmount[20], CordWheel[20] = {};
			for (int c = 0; c < 20; ++c)
				CordAmount[c] = S8(V[190 + c * 4 + 2]) / 127.0f;
			for (int c = 0; c < 20; ++c)
			{
				const uint8_t nSrc = V[190 + c * 4], nDst = V[190 + c * 4 + 1];
				if (nDst >= 0xA8 && nDst < 0xA8 + 20)
				{
					if (nSrc == 0x11)
						CordWheel[nDst - 0xA8] += CordAmount[c];
					else if (nSrc == 0xA0)
						CordAmount[nDst - 0xA8] += CordAmount[c];
				}
			}
			float LfoWheel[2] = {}, LfoFixed[2] = {};
			for (int c = 0; c < 20; ++c)
			{
				const uint8_t nSrc = V[190 + c * 4], nDst = V[190 + c * 4 + 1];
				const float a = CordAmount[c];
				if (nSrc >= 0x0A && nSrc <= 0x0C && nDst == 0x40 && a != 0.0f)
					Params.nVelToGain = 20.0f * std::log10(Clamp(1.0f - std::fabs(a), 0.01f, 1.0f));
				else if (nSrc == 0x50 && nDst == 0x38)
					Params.nFilterEnv = a * EosCutoffOctaves;
				else if (nSrc == 0x08 && nDst == 0x38)
					Params.nFilterKey = a * 0.713f;
				else if (nSrc == 0x09 && nDst == 0x38)
					Params.nFilterKey = a * 2.0f * 0.713f;
				else if (nSrc >= 0x0A && nSrc <= 0x0C && nDst == 0x38)
					Params.nFilterVel = a * EosCutoffOctaves * 0.5f;
				else if (nSrc == 0x10 && nDst == 0x30 && a != 0.0f)
					Program.nBendRange = std::round(std::fabs(a) * 32.0f);
				else if (nSrc >= 0x58 && nSrc <= 0x5A && nDst == 0x30)
					Params.nPitchEnv = (nSrc == 0x5A ? -a : a) * 32.0f;
				else if (nSrc == 0x60 || nSrc == 0x61 || nSrc == 0x68 || nSrc == 0x69)
				{
					const int l = nSrc >= 0x68;
					const float nScale = (nSrc & 1) ? 0.5f : 1.0f;
					const float nTotal = (a + CordWheel[c]) * nScale;
					LfoFixed[l] += std::fabs(a);
					LfoWheel[l] += std::fabs(CordWheel[c]);
					if (nDst == 0x30)
						Params.nLfoPitch[l] += nTotal * 32.0f;
					else if (nDst == 0x2F)
						Params.nLfoPitch[l] += nTotal;
					else if (nDst == 0x38)
						Params.nLfoFilter[l] += nTotal * 9055.1f / 1200.0f;
					else if (nDst == 0x40)
						Params.nLfoGain[l] += nTotal * 12.0f;
				}
			}
			if (bFirstVoice)
				for (int l = 0; l < 2; ++l)
					if (LfoFixed[l] + LfoWheel[l] > 0.0f)
					{
						Program.Lfo[l].nDepth = LfoFixed[l] / (LfoFixed[l] + LfoWheel[l]);
						Program.Lfo[l].nWheelDepth = LfoWheel[l] / (LfoFixed[l] + LfoWheel[l]);
					}
			bFirstVoice = false;

			const uint16_t nParams = static_cast<uint16_t>(Program.Params.size());
			Program.Params.push_back(Params);

			const bool bMulti = nZones > 1;
			for (unsigned z = 0; z < nZones; ++z)
			{
				const uint8_t* E = V + 284 + z * 22;
				const unsigned nIndex = B16(E + 10);
				if (nIndex == 0)
					continue;
				size_t nE3 = 0;
				while (nE3 < E3S1Index.size() && E3S1Index[nE3] != nIndex)
					++nE3;
				if (nE3 == E3S1Index.size())
					continue;

				TPendingZone P;
				P.nSample = nIndex;
				P.nChannel = -1;
				P.nLayer = 0;
				TSamplerZone& Zone = P.Zone;
				const unsigned nKeyLo = E[2] > V[14] ? E[2] : V[14], nKeyHi = E[5] < V[17] ? E[5] : V[17];
				if (nKeyLo > nKeyHi || nKeyHi > 127)
					continue;
				Zone.nLowKey = static_cast<uint8_t>(nKeyLo);
				Zone.nHighKey = static_cast<uint8_t>(nKeyHi);
				const unsigned nVelLo = E[6] > V[18] ? E[6] : V[18], nVelHi = E[9] < V[21] ? E[9] : V[21];
				if (nVelLo <= nVelHi && nVelHi > 0)
				{
					Zone.nLowVel = static_cast<uint8_t>(nVelLo < 1 ? 1 : nVelLo);
					Zone.nHighVel = static_cast<uint8_t>(nVelHi > 127 ? 127 : nVelHi);
				}
				Zone.nParams = nParams;
				Zone.nRootKey = E[14] && E[14] < 128 ? E[14] : 60;
				Zone.nTune = S8(V[34]) + S8(V[35]) + (bMulti ? static_cast<int16_t>(B16(E + 12)) / 64.0f : S8(V[36]) / 64.0f);
				Zone.bKeyTrack = V[38] != 1;
				Zone.nGain = bMulti ? S8(E[15]) : S8(V[54]);
				Zone.nPan = Clamp((bMulti ? S8(E[16]) : S8(V[55])) / 64.0f, -1.0f, 1.0f);
				Zone.LoopMode = TSamplerLoopMode::Sustain; // podle vzorku níže

				if (SampleSlot(nIndex) < 0)
				{
					uint8_t H[92];
					TEmuSample Info;
					if (!ReadBank(E3S1Offset[nE3], H, sizeof(H)) ||
					    !ParseEmuSampleHeader(H, E3S1Offset[nE3], E3S1Size[nE3], true, Info))
						continue;
					SampleKeys.push_back(nIndex);
					SampleInfo.push_back(Info);
				}
				Pending.push_back(P);
			}
			nOff += nTableEnd;
		}
	}
	else
	{
		// Emulator III
		uint8_t Id[16];
		const TE3Format* pFormat = ReadBank(0, Id, sizeof(Id)) ? FindE3Format(Id) : nullptr;
		if (!pFormat)
		{
			pError = "Not an EIII bank";
			delete pProgram;
			return nullptr;
		}
		std::vector<uint8_t> PresetTable((pFormat->nMaxPresets + 1) * 4), SampleTable((pFormat->nMaxSamples + 1) * 4);
		if (!ReadBank(pFormat->nPresetTable, PresetTable.data(), PresetTable.size()) ||
		    !ReadBank(pFormat->nSampleTable, SampleTable.data(), SampleTable.size()))
		{
			pError = "Cannot read bank";
			delete pProgram;
			return nullptr;
		}
		const uint64_t nPresetAreaSize = U32(PresetTable.data() + pFormat->nMaxPresets * 4) - pFormat->nBias;
		const uint64_t nSampleArea = pFormat->nPresetArea + 1 + nPresetAreaSize;

		std::vector<bool> Visited(pFormat->nMaxPresets, false);
		unsigned nPreset = Preset.nExtra;
		bool bFirst = true;
		while (nPreset < pFormat->nMaxPresets && !Visited[nPreset])
		{
			Visited[nPreset] = true;
			const uint32_t a = U32(PresetTable.data() + nPreset * 4), b = U32(PresetTable.data() + (nPreset + 1) * 4);
			if (a == b || a < pFormat->nBias)
				break;
			const uint64_t nOffset = pFormat->nPresetArea + a - pFormat->nBias;
			uint8_t P[0x8E];
			if (!ReadBank(nOffset, P, sizeof(P)))
				break;
			const unsigned nNoteZones = P[0x35];
			std::vector<uint8_t> NoteZones(nNoteZones * 4);
			if (nNoteZones && !ReadBank(nOffset + 0x8E, NoteZones.data(), NoteZones.size()))
				break;
			if (bFirst && S8(P[0x2C]) > 0)
				Program.nBendRange = S8(P[0x2C]);

			// Vrstvy: primární a sekundární, okna rychlosti jen pokud existují obě
			const size_t nFirstPending = Pending.size();
			bool bLayer[2] = {false, false};
			for (int nLayer = 0; nLayer < 2; ++nLayer)
				for (unsigned n = 0; n < nNoteZones; ++n)
				{
					const unsigned nZone = NoteZones[n * 4 + 2 + nLayer];
					if (nZone == 0xFF)
						continue;
					int nLow = -1, nHigh = -1;
					for (int k = 0; k < 88; ++k)
						if (P[0x36 + k] == n)
						{
							if (nLow < 0)
								nLow = k;
							nHigh = k;
						}
					if (nLow < 0)
						continue;

					uint8_t Z[48];
					if (!ReadBank(nOffset + 0x8E + nNoteZones * 4 + nZone * 48, Z, sizeof(Z)))
						continue;
					const uint32_t nSlot = U16(Z + 1) & pFormat->nIndexMask;
					if (nSlot == 0 || nSlot > pFormat->nMaxSamples)
						continue;
					const uint32_t nEntry = U32(SampleTable.data() + (nSlot - 1) * 4);
					if (nEntry < 0x400000)
						continue;

					if (SampleSlot(nSlot) < 0)
					{
						const uint64_t nHeader = nSampleArea + nEntry - 0x400000;
						uint8_t H[92];
						TEmuSample Info;
						if (nHeader >= m_nBankSize || !ReadBank(nHeader, H, sizeof(H)) ||
						    !ParseEmuSampleHeader(H, nHeader, m_nBankSize - nHeader, false, Info))
							continue;
						SampleKeys.push_back(nSlot);
						SampleInfo.push_back(Info);
					}

					TSamplerVoiceParams Params;
					E3Envelope(Z + 4, Params.AmpEnv);
					E3Envelope(Z + 15, Params.ModEnv);
					E3Envelope(Z + 20, Params.AuxEnv);
					const unsigned nFilterIndex = pFormat->bEsi ? Z[45] >> 3 : 1;
					Params.Filter = nFilterIndex == 0 ? TSamplerFilter::Svf2
					                : nFilterIndex <= 2 ? TSamplerFilter::Lp4
					                : nFilterIndex <= 4 ? TSamplerFilter::Hp2
					                : nFilterIndex <= 7 ? TSamplerFilter::Bp2
					                                    : TSamplerFilter::None;
					Params.nCutoff = E3Cutoff[Z[12]];
					Params.nResonance = (Z[13] & 0x7F) / 127.0f * 0.9f;
					Params.nFilterEnv = S8(Z[14]) / 127.0f * 8.0f;
					Params.nFilterVel = S8(Z[32]) / 127.0f * 4.0f;
					Params.nFilterKey = Clamp(S8(Z[42]) / 127.0f * 2.0f, 0.0f, 1.0f);
					if (Z[26] == 1 && S8(Z[25]))
						Params.nPitchEnv = S8(Z[25]) / 127.0f * 120.0f;
					else
						Params.AuxEnv.nStages = 0;
					Params.nVelToGain = 20.0f * std::log10(Clamp(1.0f - std::fabs(S8(Z[28]) / 127.0f), 0.01f, 1.0f));

					// LFO (sdílené pro výšku / filtr / hlasitost); mod wheel podle preset[0x10+]
					bool bWheel = false;
					const float Full[3] = {1.0f, 5100.0f / 1200.0f, 24.0f};
					float Amount[3];
					for (int d = 0; d < 3; ++d)
					{
						const int nDest = 4 + d;
						const bool bW = P[0x10 + nDest - 1] == 2 && (Z[46] & (1 << (nDest - 1)));
						bWheel |= bW;
						Amount[d] = (bW ? 1.0f : S8(Z[36 + d]) / 127.0f) * Full[d];
					}
					Params.nLfoPitch[0] = Amount[0];
					Params.nLfoFilter[0] = Amount[1];
					Params.nLfoGain[0] = Amount[2];
					if (bFirst && Pending.size() == nFirstPending)
					{
						const TSamplerLfoShape Shapes[4] = {TSamplerLfoShape::Triangle, TSamplerLfoShape::Sine, TSamplerLfoShape::SawUp,
						                                    TSamplerLfoShape::Square};
						Program.Lfo[0].nRate = E3LfoRate[Z[9] & 0x7F];
						Program.Lfo[0].nDelay = E3LfoDelay[Z[10] & 0x7F];
						Program.Lfo[0].Shape = Shapes[Z[45] & 3];
						Program.Lfo[0].nDepth = bWheel ? 0.0f : 1.0f;
						Program.Lfo[0].nWheelDepth = bWheel ? 1.0f : 0.0f;
					}

					const uint16_t nParams = static_cast<uint16_t>(Program.Params.size());
					Program.Params.push_back(Params);

					TPendingZone PZ;
					PZ.nSample = nSlot;
					PZ.nChannel = -1;
					PZ.nLayer = nLayer;
					if (Z[47] & 0x40)
						PZ.nChannel = 1;
					else if (Z[47] & 0x80)
						PZ.nChannel = 0;
					TSamplerZone& Zone = PZ.Zone;
					Zone.nLowKey = static_cast<uint8_t>(nLow + 21);
					Zone.nHighKey = static_cast<uint8_t>(nHigh + 21);
					Zone.nParams = nParams;
					Zone.nRootKey = Z[0] + 21.0f;
					Zone.nTune = S8(Z[41]) / 64.0f;
					Zone.bKeyTrack = !(Z[47] & 0x02);
					Zone.nGain = S8(Z[40]) > 0 ? 20.0f * std::log10(S8(Z[40]) / 127.0f) : -96.0f;
					Zone.nPan = E3Pan[Z[44] & 0x7F] / 100.0f;
					Zone.LoopMode = (Z[47] & 0x20) ? TSamplerLoopMode::None : TSamplerLoopMode::Sustain;
					Pending.push_back(PZ);
					bLayer[nLayer] = true;
				}

			// Okna rychlosti vrstev
			for (size_t i = nFirstPending; i < Pending.size(); ++i)
			{
				TSamplerZone& Zone = Pending[i].Zone;
				const int nLayer = Pending[i].nLayer;
				if (bLayer[0] && bLayer[1])
				{
					const uint8_t nLo = P[0x2D + nLayer * 2], nHi = P[0x2E + nLayer * 2];
					if (nHi != 0 && nHi <= 127 && nLo <= nHi)
					{
						Zone.nLowVel = nLo < 1 ? 1 : nLo;
						Zone.nHighVel = nHi;
					}
				}
			}

			bFirst = false;
			const unsigned nLink = P[0x31];
			if (nLink == 0)
				break;
			nPreset = nLink - 1;
		}
	}

	// Vzorky -> kanály programu, zóny (stereo = dvě zóny L / R)
	size_t nBytes = 0;
	for (TPendingZone& P : Pending)
	{
		const int nSlot = SampleSlot(P.nSample);
		TEmuSample& Info = SampleInfo[nSlot];
		// Stereo vzorek: obě zóny, nebo jen kanál, který zóna neztlumila (EIII)
		const bool bStereo = Info.bStereo && P.nChannel < 0;
		const int nOnly = Info.bStereo && P.nChannel > 0 ? 1 : 0;
		for (int c = 0; c < 2; ++c)
		{
			if (!bStereo && c != nOnly)
				continue;
			if (!Info.bUsed[c])
			{
				TSamplerSample Sample;
				Sample.nFrames = Info.nFrames;
				Sample.nRate = Info.nRate;
				Sample.bLoop = Info.bLoop;
				Sample.nLoopStart = Info.nLoopStart;
				Sample.nLoopEnd = Info.nLoopEnd;
				Info.nIndex[c] = static_cast<uint16_t>(Program.Samples.size());
				Info.bUsed[c] = true;
				Program.Samples.push_back(Sample);
				nBytes += static_cast<size_t>(Info.nFrames) * 2;
			}
			TSamplerZone Zone = P.Zone;
			Zone.nSample = Info.nIndex[c];
			Zone.nTune += Info.nTuneDev;
			if (Zone.LoopMode == TSamplerLoopMode::Sustain && Info.bLoopInRelease)
				Zone.LoopMode = TSamplerLoopMode::Forever;
			if (bStereo)
				Zone.nPan = Clamp(Zone.nPan + (c ? 1.0f : -1.0f), -1.0f, 1.0f);
			Program.Zones.push_back(Zone);
		}
	}

	if (Program.Zones.empty())
	{
		pError = "No samples found";
		delete pProgram;
		return nullptr;
	}
	Program.nMemoryBytes = nBytes;
	m_nLastRequired = nBytes;
	if (nBytes > nMaxBytes)
	{
		pError = "Program too large";
		delete pProgram;
		return nullptr;
	}

	for (TEmuSample& Info : SampleInfo)
		for (int c = 0; c < 2; ++c)
		{
			if (!Info.bUsed[c])
				continue;
			TSamplerSample& Sample = Program.Samples[Info.nIndex[c]];
			Sample.pData = new (std::nothrow) int16_t[Sample.nFrames];
			if (!Sample.pData)
			{
				pError = "Out of memory";
				delete pProgram;
				return nullptr;
			}
			if (!ReadBank(c ? Info.nRight : Info.nLeft, Sample.pData, static_cast<size_t>(Sample.nFrames) * 2))
			{
				pError = "Sample data truncated";
				delete pProgram;
				return nullptr;
			}
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
			for (uint32_t i = 0; i < Sample.nFrames; ++i)
				Sample.pData[i] = static_cast<int16_t>(__builtin_bswap16(static_cast<uint16_t>(Sample.pData[i])));
#endif
		}

	return pProgram;
}
