//
// samplerakai.cpp
//
// ACRSynth: engine Sampler – obrazy Akai S1000 / S3000 (CD, pevný disk).
//
// Formát podle ConvertWithMoss (J. Moßgraber, LGPL-3.0; format/akai/diskformat,
// format/akai/s1000), který vychází z libgig akai.cpp:
//  - oddíl: na offsetu 0 velikost v blocích po 8 KB (u16 LE), další oddíl za ním;
//    kořenový adresář na 0xCA: 100 × 16 B (název 12 znaků Akai, typ u16, blok u16),
//    typ svazku 1 = S1000, 3 / 7 = S3000; FAT na 0x70A
//  - svazek: položky souborů po 24 B v bloku adresáře (název 12, 4 B, typ u8,
//    velikost 3 B, počáteční blok u16), max. 125 (S1000) / 509 (S3000), nad 341
//    pokračují v bloku z FAT; typ 'p' = program, 's' = vzorek, +0x80 = S3000
//  - soubory se čtou souvisle od počátečního bloku (jako ConvertWithMoss a libgig)
// Převody parametrů (tabulky obálek, filtru a hlasitosti) jsou z ConvertWithMoss
// (AkaiEnvelopeTime, AkaiS1000ProgramConverter), interpolace a filtr S3000 podle
// čipu L7A1045 v CSamplerCore.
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
	constexpr uint32_t BlockSize = 0x2000;
	constexpr unsigned RootEntries = 100;
	constexpr unsigned RootOffset = 0xCA;
	constexpr unsigned FatOffset = 0x70A;
	constexpr unsigned MaxPartitions = 26;

	// Kódování znaků Akai -> ASCII
	void AkaiName(const uint8_t* pIn, char* pOut, size_t nLength)
	{
		for (size_t i = 0; i < nLength; ++i)
		{
			const uint8_t b = pIn[i];
			char c = ' ';
			if (b <= 9)
				c = static_cast<char>('0' + b);
			else if (b >= 11 && b <= 36)
				c = static_cast<char>('A' + b - 11);
			else if (b == 37)
				c = '#';
			else if (b == 38)
				c = '+';
			else if (b == 39)
				c = '-';
			else if (b == 40)
				c = '.';
			pOut[i] = c;
		}
		pOut[nLength] = '\0';
		for (size_t i = nLength; i > 0 && pOut[i - 1] == ' '; --i)
			pOut[i - 1] = '\0';
	}

	bool ValidAkaiName(const uint8_t* p)
	{
		bool bAnyChar = false;
		for (int i = 0; i < 12; ++i)
		{
			if (p[i] > 40)
				return false;
			bAnyChar |= p[i] != 10;
		}
		return bAnyChar;
	}

	inline uint16_t U16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
	inline uint32_t U32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
	inline int S8(uint8_t v) { return static_cast<int8_t>(v); }

	// Rychlosti obálek Akai (ConvertWithMoss AkaiEnvelopeTime): čas na celý rozsah
	const uint16_t EnvelopeRate[100] = {
		2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 6, 6, 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 26, 28, 31, 34, 38, 42, 46, 51,
		56, 62, 68, 75, 83, 91, 101, 111, 123, 135, 149, 165, 182, 200, 221, 244, 269, 297, 327, 361, 398, 439, 484, 534, 589,
		650, 716, 790, 872, 961, 1060, 1170, 1290, 1423, 1570, 1731, 1909, 2106, 2323, 2562, 2826, 3117, 3438, 3792, 4183, 4614,
		5089, 5613, 6191, 6828, 7532, 8307, 9163, 10106, 11147, 12295, 13562, 14958, 16499, 18198, 20072, 22139, 24419, 26934,
		29707, 32767};

	float EnvelopeSeconds(int nValue)
	{
		nValue = nValue < 0 ? 0 : nValue > 99 ? 99 : nValue;
		return 32767.0f * 128.0f / EnvelopeRate[99 - nValue] / 44100.0f;
	}

	// Parametr 0..99 -> 0..255 hardwaru (ConvertWithMoss PARAMETER_SCALE)
	const uint8_t ParameterScale[100] = {
		0, 3, 5, 8, 10, 13, 15, 18, 20, 23, 26, 28, 31, 33, 36, 38, 41, 43, 46, 48, 51, 54, 56, 59, 61,
		64, 66, 69, 71, 74, 76, 79, 82, 84, 87, 89, 92, 94, 97, 99, 102, 105, 107, 110, 112, 115, 117, 120, 122, 125,
		127, 130, 133, 135, 138, 140, 143, 145, 148, 150, 153, 156, 158, 161, 163, 166, 168, 171, 173, 176, 178, 181, 184, 186, 189,
		191, 194, 196, 199, 201, 204, 207, 209, 212, 214, 217, 219, 222, 224, 227, 229, 232, 235, 237, 240, 242, 245, 247, 250, 252};

	constexpr float DecibelPerStep = 0.2372f; // stupnice hlasitosti 60,5 dB / 255

	int Scaled(int nValue)
	{
		const int nAbs = nValue < 0 ? -nValue : nValue;
		const int nScaled = ParameterScale[nAbs > 99 ? 99 : nAbs];
		return nValue < 0 ? -nScaled : nScaled;
	}

	float LoudnessDB(int nValue) { return Scaled(nValue) * DecibelPerStep; }

	// Mezní kmitočet filtru pro nastavení 0..99 (ConvertWithMoss FILTER_CUTOFF, -3 dB
	// tří jednopólových stupňů při 44,1 kHz)
	const uint16_t FilterCutoff[100] = {
		13, 14, 15, 16, 17, 19, 20, 22, 23, 25, 27, 29, 31, 33, 36, 38, 42, 44, 48, 51, 56, 61, 64, 70, 74,
		81, 86, 94, 99, 108, 115, 125, 137, 145, 158, 167, 182, 193, 210, 223, 243, 265, 280, 306, 324, 353, 374, 408, 432, 470,
		498, 543, 592, 627, 683, 723, 788, 834, 909, 962, 1048, 1142, 1208, 1316, 1393, 1516, 1605, 1747, 1848, 2011, 2127, 2314,
		2517, 2661, 2893, 3057, 3321, 3508, 3807, 4019, 4356, 4715, 4968, 5364, 5640, 6067, 6359, 6802, 7096, 7530, 7808, 8199,
		8555, 8774, 9088, 9303, 9696, 10064, 11005, 12275};

	float CutoffHz(int nIndex) { return FilterCutoff[nIndex < 0 ? 0 : nIndex > 99 ? 99 : nIndex]; }

	// Celý rozsah 99 kroků tabulky = log2(12275 / 13) okt.
	constexpr float OctavesPerStep = 9.883f / 99.0f;

	// Modulace výšky (S3000XL manuál): půltóny pro hodnotu 0..50
	const uint8_t PitchAmounts[13] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 42, 46, 50};

	float PitchAmountSemitones(int nAmount)
	{
		const int nValue = nAmount < 0 ? (-nAmount > 50 ? 50 : -nAmount) : (nAmount > 50 ? 50 : nAmount);
		int nSemis = 0;
		while (nSemis < 11 && nValue > PitchAmounts[nSemis + 1])
			++nSemis;
		const float nResult = nSemis + (nValue - PitchAmounts[nSemis]) / static_cast<float>(PitchAmounts[nSemis + 1] - PitchAmounts[nSemis]);
		return nAmount < 0 ? -nResult : nResult;
	}

	constexpr int ModLfo1 = 7, ModLfo2 = 8, ModWheel = 1;

	struct TFileEntry
	{
		char Name[13];
		uint8_t nType;
		uint32_t nSize;
		uint16_t nStart;
	};
}

void CSamplerLibrary::ScanAkai(uint16_t nImage)
{
	uint64_t nOffset = 0;
	for (unsigned nPartition = 0; nPartition < MaxPartitions && nOffset + FatOffset < m_nImageSize; ++nPartition)
	{
		uint8_t Header[RootOffset + RootEntries * 16];
		if (!ReadAt(nOffset, Header, sizeof(Header)))
			break;

		for (unsigned i = 0; i < RootEntries; ++i)
		{
			const uint8_t* p = Header + RootOffset + i * 16;
			const uint16_t nType = U16(p + 12);
			const uint16_t nStart = U16(p + 14);
			if ((nType != 1 && nType != 3 && nType != 7) || nStart == 0 || !ValidAkaiName(p))
				continue;
			if (nOffset + static_cast<uint64_t>(nStart) * BlockSize >= m_nImageSize)
				continue;

			TVariant Variant = {};
			Variant.nImage = nImage;
			Variant.Format = TSamplerFormat::Akai;
			Variant.nFlags = nType == 1 ? 0 : 1; // 1 = svazek S3000
			Variant.nBase = nOffset;
			Variant.nLocation = nStart;
			char Name[13];
			AkaiName(p, Name, 12);
			snprintf(Variant.Name, sizeof(Variant.Name), "%c:%s", 'A' + nPartition, Name);

			// Jen svazky s alespoň jedním programem
			m_Presets.clear();
			if (ListAkai(Variant) && !m_Presets.empty())
				AddVariant(Variant);
		}
		m_Presets.clear();

		const uint16_t nSize = U16(Header);
		if (nSize == 0 || nSize == 0x8000 || nSize == 0x0FFF || nSize == 0xFFFF || nSize >= 30720)
			break;
		nOffset += static_cast<uint64_t>(nSize) * BlockSize;
	}
}

namespace
{
	// Položky svazku (programy i vzorky)
	bool ReadAkaiEntries(CSamplerLibrary& Library, const CSamplerLibrary::TVariant& Variant, std::vector<TFileEntry>& Entries)
	{
		const unsigned nMax = Variant.nFlags ? 509 : 125;
		std::vector<uint8_t> Block(BlockSize);
		if (!Library.ReadAt(Variant.nBase + static_cast<uint64_t>(Variant.nLocation) * BlockSize, Block.data(), BlockSize))
			return false;

		std::vector<uint8_t> Next;
		for (unsigned i = 0; i < nMax; ++i)
		{
			const uint8_t* p;
			if (i < 341)
				p = Block.data() + i * 24;
			else
			{
				if (Next.empty())
				{
					uint8_t Fat[2];
					if (!Library.ReadAt(Variant.nBase + FatOffset + Variant.nLocation * 2, Fat, 2))
						break;
					const uint16_t nNext = U16(Fat) & 0x3FFF;
					Next.resize(BlockSize);
					if (nNext == 0 || !Library.ReadAt(Variant.nBase + static_cast<uint64_t>(nNext) * BlockSize, Next.data(), BlockSize))
						break;
				}
				p = Next.data() + (i - 341) * 24;
			}

			if (p[16] == 0 || !ValidAkaiName(p))
				continue;
			TFileEntry Entry;
			AkaiName(p, Entry.Name, 12);
			Entry.nType = p[16];
			Entry.nSize = p[17] | p[18] << 8 | p[19] << 16;
			Entry.nStart = U16(p + 20);
			Entries.push_back(Entry);
		}
		return true;
	}
}

bool CSamplerLibrary::ListAkai(const TVariant& Variant)
{
	std::vector<TFileEntry> Entries;
	if (!ReadAkaiEntries(*this, Variant, Entries))
		return false;

	for (const TFileEntry& Entry : Entries)
	{
		if ((Entry.nType & 0x7F) != 'p' || Entry.nStart == 0)
			continue;
		TPreset Preset = {};
		Preset.nOffset = Variant.nBase + static_cast<uint64_t>(Entry.nStart) * BlockSize;
		Preset.nSize = Entry.nSize;
		Preset.nExtra = Entry.nType;
		snprintf(Preset.Name, sizeof(Preset.Name), "%s", Entry.Name);
		m_Presets.push_back(Preset);
	}
	return true;
}

namespace
{
	struct TAkaiSample
	{
		char Name[13];
		uint64_t nOffset;  // hlavička
		uint32_t nSize;
		bool bLoaded;
		uint16_t nIndex;    // v TSamplerProgram::Samples
		uint8_t nRoot;
		float nTune;        // půltóny
		uint8_t nLoopMode;  // 0 v uvolnění, 1 do uvolnění, 2 bez smyčky, 3 do konce
	};
}

TSamplerProgram* CSamplerLibrary::LoadAkai(const TVariant& Variant, const TPreset& Preset, size_t nMaxBytes, const char*& pError)
{
	// Hlavička programu (S1000 150 B, S3000 192 B; keygroupy stejně dlouhé)
	uint8_t Head[192];
	if (!ReadAt(Preset.nOffset, Head, sizeof(Head)) || Head[0] != 1)
	{
		pError = "Not an Akai program";
		return nullptr;
	}
	const unsigned nKeygroups = Head[42];
	unsigned nRecord = Preset.nExtra & 0x80 ? 192 : 150;
	if (nKeygroups && Preset.nSize && Preset.nSize % (nKeygroups + 1) == 0 &&
	    (Preset.nSize / (nKeygroups + 1) == 150 || Preset.nSize / (nKeygroups + 1) == 192))
		nRecord = Preset.nSize / (nKeygroups + 1);
	const bool bS3000 = nRecord == 192;
	if (nKeygroups == 0 || nKeygroups > 99)
	{
		pError = "Program has no keygroups";
		return nullptr;
	}

	std::vector<uint8_t> Data(nRecord * (nKeygroups + 1));
	if (!ReadAt(Preset.nOffset, Data.data(), Data.size()))
	{
		pError = "Cannot read program";
		return nullptr;
	}
	const uint8_t* P = Data.data();

	// Vzorky svazku podle názvu
	std::vector<TFileEntry> Entries;
	ReadAkaiEntries(*this, Variant, Entries);
	std::vector<TAkaiSample> Samples;
	for (const TFileEntry& Entry : Entries)
		if ((Entry.nType & 0x7F) == 's' && Entry.nStart)
		{
			TAkaiSample Sample = {};
			memcpy(Sample.Name, Entry.Name, sizeof(Sample.Name));
			Sample.nOffset = Variant.nBase + static_cast<uint64_t>(Entry.nStart) * BlockSize;
			Sample.nSize = Entry.nSize;
			Samples.push_back(Sample);
		}

	TSamplerProgram* pProgram = new (std::nothrow) TSamplerProgram;
	if (!pProgram)
	{
		pError = "Out of memory";
		return nullptr;
	}
	TSamplerProgram& Program = *pProgram;
	AkaiName(P + 3, Program.Name, 12);

	// Program
	Program.nPolyphony = P[17] ? (P[17] > 32 ? 32 : P[17]) : 32;
	Program.nTranspose = (S8(P[21]) < -2 ? -2 : S8(P[21]) > 2 ? 2 : S8(P[21])) * 12;
	Program.nGain = LoudnessDB(P[25]) - 255 * DecibelPerStep + LoudnessDB(P[23]) - 255 * DecibelPerStep;
	Program.nPan = S8(P[24]) / 50.0f;
	Program.nBendRange = P[39] <= 24 ? P[39] : 2;
	const float nVelToGain = -LoudnessDB(S8(P[26]));
	const float nKeyToGain = LoudnessDB(S8(P[27])) / 5.0f;

	// LFO 1 (vibrato) a LFO 2 (S1000: pan LFO)
	TSamplerLfo& Lfo1 = Program.Lfo[0];
	Lfo1.nRate = 5.0f * std::pow(5.0f, (P[33] > 99 ? 99 : P[33]) / 49.0f - 50.0f / 49.0f);
	Lfo1.nDepth = (P[34] > 99 ? 99 : P[34]) / 99.0f;
	Lfo1.nDelay = P[35] ? EnvelopeSeconds(P[35]) : 0.0f;
	Lfo1.nWheelDepth = (P[36] > 99 ? 99 : P[36]) / 99.0f;
	Lfo1.bKeySync = P[59] != 0;
	TSamplerLfo& Lfo2 = Program.Lfo[1];
	Lfo2.nRate = 5.0f * std::pow(5.0f, (P[29] > 99 ? 99 : P[29]) / 49.0f - 50.0f / 49.0f);
	Lfo2.nDepth = (P[30] > 99 ? 99 : P[30]) / 99.0f;
	Lfo2.nDelay = P[31] ? EnvelopeSeconds(P[31]) : 0.0f;

	int LoudSource[3] = {}, FilterSource[3] = {}, PanSource[3] = {}, LoudAmount[2] = {}, PanAmount[3] = {};
	int nPitchSource = 0;
	if (bS3000)
	{
		const TSamplerLfoShape Shapes[4] = {TSamplerLfoShape::Triangle, TSamplerLfoShape::SawUp, TSamplerLfoShape::Square,
		                                    TSamplerLfoShape::Random};
		Lfo1.Shape = Shapes[P[97] & 3];
		Lfo2.Shape = Shapes[P[98] & 3];
		Lfo2.bKeySync = P[102] != 0;
		for (int i = 0; i < 3; ++i)
		{
			PanSource[i] = P[76 + i];
			FilterSource[i] = P[84 + i];
			PanAmount[i] = S8(P[89 + i]);
		}
		LoudSource[0] = P[79];
		LoudSource[1] = P[80];
		LoudSource[2] = P[88];
		LoudAmount[0] = S8(P[92]);
		LoudAmount[1] = S8(P[93]);
		nPitchSource = P[87];
		if (P[82] == ModWheel)
			Lfo1.nWheelDepth += S8(P[95]) / 50.0f;
	}

	// Keygroupy -> parametry hlasu + zóny (až 4 velocity vrstvy)
	for (unsigned k = 0; k < nKeygroups; ++k)
	{
		const uint8_t* K = P + nRecord * (k + 1);
		if (K[0] != 2)
			continue;

		TSamplerVoiceParams Params;
		const int nFilter = K[7] > 99 ? 99 : K[7];

		// Obálka 1 = hlasitost (logaritmická: stupnice 60,5 dB), obálka 2 = filtr / výška
		for (int e = 0; e < 2; ++e)
		{
			const uint8_t* E = K + 12 + e * 8;
			TSamplerEnvelope& Env = e ? Params.ModEnv : Params.AmpEnv;
			Env.nStages = 3;
			Env.nHoldStage = 2;
			Env.bLogDomain = e == 0;
			Env.nRangeDB = 255 * DecibelPerStep;
			Env.Level[0] = 1.0f;
			Env.Time[0] = EnvelopeSeconds(E[0]);
			Env.Level[1] = e == 0 ? Scaled(E[2] > 99 ? 99 : E[2]) / 255.0f : (E[2] > 99 ? 99 : E[2]) / 99.0f;
			Env.Time[1] = EnvelopeSeconds(E[1]);
			Env.Level[2] = 0.0f;
			Env.Time[2] = EnvelopeSeconds(E[3]);
			// Kladná citlivost prodlužuje časy (ConvertWithMoss)
			Env.nVelToAttack = S8(E[4]) / 25.0f;
			Env.nVelToRelease = S8(E[5]) / 25.0f;
			Env.nKeyToDecay = S8(E[7]) / 100.0f;
		}

		Params.Filter = bS3000 ? TSamplerFilter::Svf2 : TSamplerFilter::OnePole3;
		Params.nCutoff = CutoffHz(nFilter);
		if (bS3000)
		{
			const int nResonance = K[149];
			Params.nResonance = (nResonance <= 15 ? nResonance : nResonance * 15 / 99) / 16.0f;
		}
		Params.nFilterKey = (K[8] > 24 ? 24 : K[8]) / 12.0f;
		Params.nFilterVel = S8(K[9]) * 99.0f / 50.0f * OctavesPerStep;
		Params.nFilterEnv = S8(K[11]) * 99.0f / 50.0f * OctavesPerStep;
		Params.nPitchEnv = PitchAmountSemitones(S8(K[29]));
		Params.nVelToGain = nVelToGain;
		Params.nKeyToGain = nKeyToGain;

		// LFO: S1000 vždy LFO 1 -> výška (hloubka 50 = 1 okt.), pan LFO -> pan
		const int nLfo1ToPitch = bS3000 ? S8(K[150]) : 50;
		Params.nLfoPitch[0] = PitchAmountSemitones(nLfo1ToPitch);
		if (!bS3000)
			Params.nLfoPan[1] = 1.0f;
		else
		{
			const int nPitchAmount = S8(K[154]);
			if (nPitchSource == ModLfo1 || nPitchSource == ModLfo2)
				Params.nLfoPitch[nPitchSource - ModLfo1] += PitchAmountSemitones(nPitchAmount);
			const int LoudAmounts[3] = {LoudAmount[0], LoudAmount[1], S8(K[155])};
			for (int i = 0; i < 3; ++i)
			{
				if (LoudSource[i] == ModLfo1 || LoudSource[i] == ModLfo2)
					Params.nLfoGain[LoudSource[i] - ModLfo1] += LoudAmounts[i] / 50.0f * 12.0f;
				if (FilterSource[i] == ModLfo1 || FilterSource[i] == ModLfo2)
					Params.nLfoFilter[FilterSource[i] - ModLfo1] += S8(K[151 + i]) / 50.0f * 4.0f;
				if (PanSource[i] == ModLfo1 || PanSource[i] == ModLfo2)
					Params.nLfoPan[PanSource[i] - ModLfo1] += PanAmount[i] / 50.0f;
			}
		}

		const uint16_t nParams = static_cast<uint16_t>(Program.Params.size());
		Program.Params.push_back(Params);

		const float nKeygroupTune = S8(K[6]) + K[5] / 256.0f;
		for (int z = 0; z < 4; ++z)
		{
			const uint8_t* Z = K + 34 + z * 24;
			char Name[13];
			AkaiName(Z, Name, 12);
			if (!Name[0] || Z[13] == 0)
				continue;

			TAkaiSample* pSample = nullptr;
			for (TAkaiSample& Sample : Samples)
				if (strcmp(Sample.Name, Name) == 0)
				{
					pSample = &Sample;
					break;
				}
			if (!pSample)
				continue;

			// Hlavička vzorku poprvé
			if (!pSample->bLoaded)
			{
				uint8_t H[192];
				if (!ReadAt(pSample->nOffset, H, sizeof(H)) || H[0] != 3)
					continue;
				const uint32_t nFrames = U32(H + 26);
				// Data za hlavičkou: velikost souboru - 2 * počet vzorků (150 nebo 192 B)
				uint32_t nHeader = 150;
				if (pSample->nSize >= nFrames * 2 && (pSample->nSize - nFrames * 2 == 150 || pSample->nSize - nFrames * 2 == 192))
					nHeader = pSample->nSize - nFrames * 2;
				const uint32_t nStartMark = U32(H + 30);
				uint32_t nEndMark = U32(H + 34);
				if (nEndMark == 0 || nEndMark >= nFrames)
					nEndMark = nFrames ? nFrames - 1 : 0;
				const uint32_t nFirst = nStartMark < nEndMark ? nStartMark : 0;
				const uint32_t nCount = nFrames ? nEndMark + 1 - nFirst : 0;

				TSamplerSample Sample;
				Sample.nFrames = nCount;
				Sample.nRate = U16(H + 138) ? U16(H + 138) : (H[1] == 0 ? 22050 : 44100);
				const unsigned nActiveLoops = H[16];
				const unsigned nLoop = H[17] < 8 ? H[17] : 0;
				const uint8_t* L = H + 38 + nLoop * 12;
				const uint32_t nMarker = U32(L);
				const uint32_t nFine = U16(L + 4);
				const uint32_t nCoarse = U32(L + 6);
				if (nActiveLoops > 0 && nCoarse > 0 && nMarker >= nFirst + nCoarse && nMarker <= nFirst + nCount)
				{
					Sample.bLoop = true;
					Sample.nLoopEnd = nMarker - nFirst;
					Sample.nLoopStart = Sample.nLoopEnd - nCoarse;
					Sample.nLoopFraction = nFine << 16;
				}
				Program.nMemoryBytes += static_cast<size_t>(nCount) * 2;
				pSample->nIndex = static_cast<uint16_t>(Program.Samples.size());
				pSample->nRoot = H[2];
				pSample->nTune = S8(H[21]) + S8(H[20]) / 100.0f;
				pSample->nLoopMode = H[19] & 3;
				pSample->bLoaded = true;
				Program.Samples.push_back(Sample);
				// Dále už offset dat vzorku (ne hlavičky)
				pSample->nOffset += nHeader + static_cast<uint64_t>(nFirst) * 2;
			}

			TSamplerZone Zone;
			Zone.nLowKey = K[3];
			Zone.nHighKey = K[4];
			Zone.nLowVel = Z[12];
			Zone.nHighVel = Z[13];
			Zone.nSample = pSample->nIndex;
			Zone.nParams = nParams;
			Zone.nRootKey = pSample->nRoot;
			Zone.nTune = nKeygroupTune + S8(Z[15]) + Z[14] / 256.0f + pSample->nTune;
			Zone.bKeyTrack = K[132 + z] == 0;
			Zone.nGain = LoudnessDB(S8(Z[16]));
			Zone.nPan = (S8(Z[18]) < -50 ? -50 : S8(Z[18]) > 50 ? 50 : S8(Z[18])) / 50.0f;
			const int nZoneFilter = nFilter + S8(Z[17]);
			Zone.nFilterOffset = std::log2(CutoffHz(nZoneFilter) / CutoffHz(nFilter));
			const unsigned nMode = Z[19] == 0 ? pSample->nLoopMode : (Z[19] - 1) & 3;
			Zone.LoopMode = nMode == 0 ? TSamplerLoopMode::Forever
			                : nMode == 1 ? TSamplerLoopMode::Sustain
			                : nMode == 2 ? TSamplerLoopMode::None
			                             : TSamplerLoopMode::OneShot;
			Program.Zones.push_back(Zone);
		}
	}

	if (Program.Zones.empty())
	{
		pError = "No samples found";
		delete pProgram;
		return nullptr;
	}

	m_nLastRequired = Program.nMemoryBytes;
	if (Program.nMemoryBytes > nMaxBytes)
	{
		pError = "Program too large";
		delete pProgram;
		return nullptr;
	}

	// Data vzorků (16 bitů LE, souvisle za hlavičkou)
	for (const TAkaiSample& Info : Samples)
	{
		if (!Info.bLoaded)
			continue;
		TSamplerSample& Sample = Program.Samples[Info.nIndex];
		Sample.pData = new (std::nothrow) int16_t[Sample.nFrames ? Sample.nFrames : 1];
		if (!Sample.pData)
		{
			pError = "Out of memory";
			delete pProgram;
			return nullptr;
		}
		if (!ReadAt(Info.nOffset, Sample.pData, static_cast<size_t>(Sample.nFrames) * 2))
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
